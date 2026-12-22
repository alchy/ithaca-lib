"""Plachty (mapy zavislosti) projektu podle standardu: prehled, segmenty, legenda, porušeni.

Pouziti: python3 sails.py --project project.json --data-dir DATA [--dot /opt/homebrew/bin/dot]

Zdroj: architektura v <data-dir>/architecture/ (kod, kdyz je, jinak navrh) a library-usage.json.
Vystup (generovany, nikdy rucne):
  - <data-dir>/diagrams/sails/00-prehled.svg: jen useky jako bloky, hrany s poctem zavislosti,
  - <data-dir>/diagrams/sails/<usek>.svg: moduly useku po vrstvach; sousede mimo usek jen jako
    portove uzly; navic segment za kazdou hranici modulu (pole boundary, napr. totp-enclave),
  - <data-dir>/sails.json: segmenty, porušeni (cykly, zakazane hrany, drift @depends) a tabulka
    "zavisi na / pouzivaji ho" ke kazdemu modulu.
Hrany jsou tranzitivne redukovane (A->B->C nekresli A->C); kazdy obrazek ma uplnou legendu.

@component orchestrator
@purpose Generator segmentovanych plachet zavislosti s legendou a seznamem porušeni.
@depends -
"""

import argparse
import json
import shutil
import subprocess
import sys
import time
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))

import architecture  # noqa: E402
import project as project_config  # noqa: E402

DIRECTORY = "sails"
INDEX_FILE = "sails.json"
LIBRARY_FILE = "library-usage.json"
LIBRARY_NODE = "ithaca-lib"
FONT = 'fontname="Helvetica", fontsize=14'
FONT_STATEMENT = 'fontname="Helvetica"; fontsize=14;'
EDGE = "závisí na →"
LEGEND_NODES = [
    ("box", "filled", "#dfe9f5", "modul tohoto segmentu"),
    ("ellipse", "dashed", "#ffffff", "soused mimo segment (port)"),
    ("component", "filled", "#f3e6d6", "část knihovny ithaca-lib"),
]
LEGEND_EDGES = [
    ("solid", "#333333", EDGE + " (uvnitř segmentu)"),
    ("dashed", "#777777", EDGE + " (přes hranici segmentu)"),
    ("bold", "#c0392b", "porušení: cyklus nebo zakázaný směr vrstev"),
]


class SailsError(Exception):
    """Plachty nelze vygenerovat."""


def log(message):
    print(message, file=sys.stderr)


def quote(text):
    return '"' + str(text).replace("\\", "\\\\").replace('"', '\\"') + '"'


def module_section(module, sections):
    if module["section"] in sections:
        return module["section"]
    return module["id"] if module["id"] in sections else ""


def reachable(graph, start, skip_edge):
    """Uzly dosazitelne ze start bez primeho pouziti hrany skip_edge."""
    seen, stack = set(), [n for n in graph.get(start, ()) if (start, n) != skip_edge]
    while stack:
        node = stack.pop()
        if node in seen:
            continue
        seen.add(node)
        stack += graph.get(node, ())
    return seen


def transitive_reduction(edges, keep=frozenset()):
    """Vynecha hranu A->C, kdyz vede jina cesta A->...->C; hrany v keep (porušeni) zustanou."""
    graph = {}
    for source, target in edges:
        graph.setdefault(source, set()).add(target)
    return [edge for edge in sorted(edges) if edge in keep or edge[1] not in reachable(graph, edge[0], edge)]


def cycles(graph):
    """Silne souvisle komponenty s vice uzly (Tarjan, iterativne)."""
    index, low, on_stack, stack, result = {}, {}, set(), [], []
    counter = 0
    for root in sorted(graph):
        if root in index:
            continue
        index[root] = low[root] = counter
        counter += 1
        stack.append(root)
        on_stack.add(root)
        work = [(root, iter(sorted(graph.get(root, ()))))]
        while work:
            node, children = work[-1]
            child = next(children, None)
            if child is not None:
                if child not in index:
                    index[child] = low[child] = counter
                    counter += 1
                    stack.append(child)
                    on_stack.add(child)
                    work.append((child, iter(sorted(graph.get(child, ())))))
                elif child in on_stack:
                    low[node] = min(low[node], index[child])
                continue
            work.pop()
            if work:
                low[work[-1][0]] = min(low[work[-1][0]], low[node])
            if low[node] == index[node]:
                component = []
                while True:
                    member = stack.pop()
                    on_stack.discard(member)
                    component.append(member)
                    if member == node:
                        break
                if len(component) > 1:
                    result.append(sorted(component))
    return result


def legend(overview):
    """Uplna legenda jako cluster; ma ji kazdy obrazek."""
    lines = ["  subgraph cluster_legend {", '    label="Legenda"; style="rounded"; color="#999999";', f"    {FONT_STATEMENT}"]
    if overview:
        lines.append(f'    legend_n0 [label="úsek (počet modulů)", shape=box, style="rounded,filled", fillcolor="#dfe9f5", {FONT}];')
        lines.append(f'    legend_n1 [label="knihovna ithaca-lib", shape=component, style=filled, fillcolor="#f3e6d6", {FONT}];')
        lines.append(f'    legend_note [label="číslo u hrany = počet závislostí modulů mezi úseky", shape=plaintext, {FONT}];')
    else:
        for index, (shape, style, fill, text) in enumerate(LEGEND_NODES):
            lines.append(f'    legend_n{index} [label={quote(text)}, shape={shape}, style="{style}", fillcolor="{fill}", {FONT}];')
    for index, (style, color, text) in enumerate(LEGEND_EDGES):
        if overview and index == 1:
            continue
        lines.append(f'    legend_a{index} [label="A", shape=plaintext, {FONT}]; legend_b{index} [label="B", shape=plaintext, {FONT}];')
        lines.append(f'    legend_a{index} -> legend_b{index} [label={quote(text)}, style={style}, color="{color}", {FONT}];')
    lines.append("  }")
    return lines


def overview_dot(title, sections, modules, section_of, edges, library_counts, bad):
    lines = ["digraph prehled {",
             f'  graph [rankdir=LR, label={quote(title + " – přehled úseků (směr šipky: " + EDGE + ")")}, labelloc=t, {FONT}];',
             f"  node [{FONT}]; edge [{FONT}];"]
    counts = {}
    for source, target in edges:
        key = (section_of[source], section_of[target])
        if key[0] and key[1] and key[0] != key[1]:
            counts[key] = counts.get(key, 0) + 1
    for (source, _component), count in library_counts.items():
        if source:
            counts[(source, LIBRARY_NODE)] = counts.get((source, LIBRARY_NODE), 0) + count
    for section in sections:
        size = sum(1 for m in modules if section_of[m["id"]] == section)
        lines.append(f'  {quote(section)} [label={quote(f"{section} ({size})")}, shape=box, style="rounded,filled", fillcolor="#dfe9f5"];')
    if any(key[1] == LIBRARY_NODE for key in counts) and LIBRARY_NODE not in sections:
        lines.append(f'  {quote(LIBRARY_NODE)} [label="ithaca-lib (knihovna)", shape=component, style=filled, fillcolor="#f3e6d6"];')
    for (source, target), count in sorted(counts.items()):
        color = ', color="#c0392b", style=bold' if (source, target) in bad else ""
        lines.append(f"  {quote(source)} -> {quote(target)} [label={quote(count)}{color}];")
    lines += legend(overview=True)
    lines.append("}")
    return "\n".join(lines)


def segment_dot(title, members, modules_by_id, section_of, layers, edges, bad_edges, library):
    lines = ["digraph segment {",
             f'  graph [rankdir=LR, label={quote(title + " – segment (směr šipky: " + EDGE + ")")}, labelloc=t, {FONT}];',
             f"  node [{FONT}]; edge [{FONT}];",
             '  back [label="← zpět: přehled úseků (sails/00-prehled)", shape=note];']
    inside = set(members)
    by_layer = {}
    for module_id in members:
        by_layer.setdefault(modules_by_id[module_id]["layer"], []).append(module_id)
    ordered = sorted(by_layer, key=lambda name: layers.index(name) if name in layers else len(layers))
    for index, layer in enumerate(ordered):
        lines.append(f'  subgraph cluster_layer{index} {{ label={quote("vrstva " + layer)}; style="rounded"; color="#bbbbbb"; {FONT_STATEMENT}')
        for module_id in sorted(by_layer[layer]):
            lines.append(f'    {quote(module_id)} [shape=box, style=filled, fillcolor="#dfe9f5"];')
        lines.append("  }")
    ports = set()
    for source, target in edges:
        if source not in inside and target not in inside:
            continue
        for node in (source, target):
            if node not in inside and node not in ports:
                ports.add(node)
                where = section_of.get(node) or "bez úseku"
                lines.append(f'  {quote(node)} [label={quote(node + chr(10) + "(úsek " + where + ")")}, shape=ellipse, style=dashed];')
        if (source, target) in bad_edges:
            style = 'color="#c0392b", style=bold'
        elif source not in inside or target not in inside:
            style = 'style=dashed, color="#777777"'
        else:
            style = 'color="#333333"'
        lines.append(f"  {quote(source)} -> {quote(target)} [{style}];")
    for module_id in sorted(inside):
        for component in sorted(library.get(module_id, {})):
            node = "lib:" + component
            if node not in ports:
                ports.add(node)
                lines.append(f'  {quote(node)} [label={quote("ithaca-lib: " + component)}, shape=component, style=filled, fillcolor="#f3e6d6"];')
            lines.append(f'  {quote(module_id)} -> {quote(node)} [style=dashed, color="#777777"];')
    lines += legend(overview=False)
    lines.append("}")
    return "\n".join(lines)


def render(dot_binary, source, target):
    """DOT -> SVG; chyba nastroje se hlasi i s jeho vystupem."""
    target.parent.mkdir(parents=True, exist_ok=True)
    temporary = target.with_suffix(".tmp")
    result = subprocess.run([dot_binary, "-Tsvg", "-o", str(temporary)], input=source, text=True,
                            capture_output=True, timeout=120)
    if result.returncode != 0:
        raise SailsError(f"dot selhal pro {target.name}: {result.stderr.strip()[:500]}")
    temporary.replace(target)


def library_usage(data_dir):
    usage, drift, _extra = library_usage_full(data_dir)
    return usage, drift


def library_usage_full(data_dir):
    """Jako library_usage, navic soubory jen s nadbytecnymi @depends (library_usage.py --extra-separate)."""
    path = Path(data_dir) / LIBRARY_FILE
    if not path.is_file():
        return {}, [], []
    try:
        data = json.loads(path.read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError) as exc:
        raise SailsError(f"{path}: nelze precist: {exc}")
    modules = data.get("modules", {})
    usage = {name: info.get("components", {}) for name, info in modules.items()}
    drift = [dict(item, module=name) for name, info in modules.items() for item in info.get("depends_mismatch", [])]
    extra = [dict(item, module=name) for name, info in modules.items() for item in info.get("depends_extra", [])]
    return usage, drift, extra


def build(config, data_dir, dot_binary):
    """Vygeneruje plachty a index; vraci index."""
    loaded, errors = architecture.load_all(data_dir, config["sections"])
    source = "code" if "code" in loaded else "design" if "design" in loaded else None
    if source is None:
        raise SailsError("chybi architektura (architecture/design nebo code) " + "; ".join(errors.values()))
    data = loaded[source]
    modules = data["modules"]
    modules_by_id = {m["id"]: m for m in modules}
    sections = config["sections"]
    section_of = {m["id"]: module_section(m, sections) for m in modules}
    edges = sorted({(m["id"], d) for m in modules for d in m["depends_on"] if d in modules_by_id and d != m["id"]})
    graph = {}
    for a, b in edges:
        graph.setdefault(a, set()).add(b)
    found_cycles = cycles(graph)
    in_cycle = {(a, b) for group in found_cycles for a in group for b in graph.get(a, ()) if b in group}
    layers = data["layers"]
    rank = {layer: index for index, layer in enumerate(layers)}
    # Zakazany smer: zavislost na modulu vyssi vrstvy (vrstvy jsou v poradi zdola nahoru).
    forbidden = [(a, b) for a, b in edges if rank.get(modules_by_id[b]["layer"], 0) > rank.get(modules_by_id[a]["layer"], 0)]
    bad = set(forbidden) | in_cycle
    usage, drift, depends_extra = library_usage_full(data_dir)
    if "design" in loaded and "code" in loaded:
        # Porovnavaji se jen hrany mezi moduly projektu: drift zavislosti na knihovne (ithaca:core...)
        # hlasi pouziti knihovny (library_usage) ze skutecnych includu, ne z hlavicek @depends.
        project_ids = {m["id"] for m in loaded["design"]["modules"]} | {m["id"] for m in loaded["code"]["modules"]}
        design = {m["id"]: set(m["depends_on"]) & project_ids for m in loaded["design"]["modules"]}
        for m in loaded["code"]["modules"]:
            code_deps = set(m["depends_on"]) & project_ids
            if m["id"] in design and code_deps != design[m["id"]]:
                drift.append({"module": m["id"], "file": "architektura: navrh vs. kod",
                              "missing": sorted(code_deps - design[m["id"]]),
                              "extra": sorted(design[m["id"]] - code_deps)})
    reduced = transitive_reduction(edges, keep=frozenset(bad))
    library_counts = {}
    for module_id, components in usage.items():
        for component in components:
            key = (section_of.get(module_id, ""), component)
            library_counts[key] = library_counts.get(key, 0) + 1
    bad_sections = {(section_of[a], section_of[b]) for a, b in bad}

    target_dir = Path(data_dir) / "diagrams" / DIRECTORY
    if target_dir.is_dir():
        shutil.rmtree(target_dir)  # jen generovany vystup tohoto skriptu
    title = config["title"]
    render(dot_binary, overview_dot(title, sections, modules, section_of, edges, library_counts, bad_sections),
           target_dir / "00-prehled.svg")
    segments = [{"name": "00-prehled", "title": "Přehled úseků", "file": f"{DIRECTORY}/00-prehled.svg", "modules": []}]
    groups = [(s, f"úsek {s}", [m["id"] for m in modules if section_of[m["id"]] == s]) for s in sections]
    for boundary in sorted({m["boundary"] for m in modules if m["boundary"]}):
        groups.append((f"hranice-{boundary}", f"hranice {boundary}", [m["id"] for m in modules if m["boundary"] == boundary]))
    for name, label, members in groups:
        if not members:
            continue
        dot = segment_dot(f"{title} – {label}", members, modules_by_id, section_of, layers, reduced, bad,
                          {m: usage.get(m, {}) for m in members})
        render(dot_binary, dot, target_dir / f"{name}.svg")
        segments.append({"name": name, "title": label, "file": f"{DIRECTORY}/{name}.svg", "modules": sorted(members)})
    used_by = {}
    for a, b in edges:
        used_by.setdefault(b, []).append(a)
    nodes = [{"id": m["id"], "section": section_of[m["id"]], "layer": m["layer"], "boundary": m["boundary"],
              "depends_on": sorted(m["depends_on"]), "used_by": sorted(used_by.get(m["id"], [])),
              "library": sorted(usage.get(m["id"], {}))} for m in modules]
    index = {
        "generated_at": time.strftime("%Y-%m-%d %H:%M:%S"), "source": source, "errors": errors,
        "segments": segments, "nodes": nodes, "reduced_edges": len(edges) - len(reduced),
        "violations": {
            "cycles": found_cycles,
            "forbidden": [{"from": a, "to": b, "from_layer": modules_by_id[a]["layer"], "to_layer": modules_by_id[b]["layer"],
                           "segment": section_of[a]} for a, b in forbidden],
            "drift": drift,
            "depends_extra": depends_extra,
        },
    }
    temporary = Path(data_dir) / (INDEX_FILE + ".tmp")
    temporary.write_text(json.dumps(index, ensure_ascii=False, indent=1) + "\n", encoding="utf-8")
    temporary.replace(Path(data_dir) / INDEX_FILE)
    return index


def main():
    parser = argparse.ArgumentParser(description="Segmentovane plachty zavislosti projektu")
    parser.add_argument("--project", required=True, type=Path)
    parser.add_argument("--data-dir", required=True, type=Path)
    parser.add_argument("--dot", default=shutil.which("dot") or "/opt/homebrew/bin/dot")
    args = parser.parse_args()
    try:
        config = project_config.load_project(args.project)
        index = build(config, args.data_dir, args.dot)
    except (project_config.ProjectError, SailsError, OSError, subprocess.SubprocessError) as exc:
        log(f"CHYBA: {exc}")
        return 1
    violations = index["violations"]
    log(f"plachty: {len(index['segments'])} obrazku, {len(index['nodes'])} modulu (zdroj {index['source']}), "
        f"tranzitivne vynechano {index['reduced_edges']} hran; cykly {len(violations['cycles'])}, "
        f"zakazane hrany {len(violations['forbidden'])}, drift {len(violations['drift'])}"
        + (f", jen nadbytecne @depends {len(violations['depends_extra'])}" if violations["depends_extra"] else ""))
    return 0


if __name__ == "__main__":
    sys.exit(main())
