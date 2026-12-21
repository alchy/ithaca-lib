"""Generator: ktere casti knihovny (ithaca-lib) pouzivaji moduly projektu.

Cte skutecne #include a jednoduchym skenem identifikatoru hleda pouzite tridy a funkce z hlavicek
knihovny. Komponentu hlavicky bere z jeji hlavicky @component, vrstvu (napr. L6) z @purpose a poradi
z docs/layers.json knihovny. Modul souboru: nejdelsi prefix z repo_tree architektury s module_id,
jinak @component souboru. Rozdil proti rucnim @depends souboru se vypise (pro nalezy).

Volby rozdilu proti @depends:
  --exclude <cesta>      vynecha adresar projektu (relativne ke koreni, opakovatelne), napr. deps;
                         koren knihovny a datova slozka se vynechavaji vzdy
  --depends-mode transitive
                         deklarovana komponenta neni "extra", kdyz ji includovane komponenty potrebuji
                         tranzitivne podle docs/layers.json knihovny (konvence: @depends uvadi i
                         tranzitivni zavislosti); vychozi direct = jen prime includy
  --extra-separate       soubory jen s "extra" jdou do depends_extra, depends_mismatch nese jen "chybi"
Zavislost v @depends se smi psat s prefixem (ithaca:core); prefix pred poslednim ':' se odstrani,
kdyz zbytek je komponenta knihovny.

Spusteni (vystup do datove slozky webu, cte ho server na /api/library):
    python3 orchestrator/library_usage.py --library deps/ithaca-lib --project . --data-dir .project-web

@component orchestrator
@purpose Generator pouziti knihovny moduly projektu (includy, symboly, rozdil proti @depends).
@depends -
"""

import argparse
import json
import os
import re
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import architecture  # noqa: E402
import repository  # noqa: E402

SOURCE_SUFFIXES = {".c", ".cc", ".cpp", ".cxx", ".h", ".hpp", ".mm", ".m"}
HEADER_SUFFIXES = {".h", ".hpp"}
INCLUDE = re.compile(r'^\s*#\s*include\s*[<"]([^>"]+)[>"]', re.M)
TAG = re.compile(r"^\s*(?://|#|\*)?\s*@(component|purpose|depends)\s+(.*)$", re.M)
LAYER = re.compile(r"\bL(\d+)\b")
# Deklarace v hlavicce: tridy, struktury, vycty a volne funkce/metody (hruby odhad, staci pro hledani).
DECLARED_TYPE = re.compile(r"^\s*(?:template\s*<[^>]*>\s*)?(?:class|struct|enum(?:\s+class)?)\s+(?:\[\[[^\]]*\]\]\s*)?([A-Z]\w*)", re.M)
DECLARED_FUNCTION = re.compile(r"^\s*(?:[\w:<>,\*&\s]+?)\s+([a-zA-Z_]\w*)\s*\([^;{]*\)\s*(?:const)?\s*(?:noexcept)?\s*;", re.M)
IGNORED_FUNCTIONS = {"operator", "if", "for", "while", "switch", "return", "sizeof", "static_assert", "decltype"}
# Obecna jmena funkci by se shodovala s cimkoli; hledaji se jen v kvalifikovane podobe (Trida::jmeno).
COMMON_NAMES = {"open", "close", "send", "receive", "connect", "disconnect", "read", "write", "size", "data", "get",
                "set", "reset", "start", "stop", "run", "wait", "clear", "init", "logger", "value", "error", "name"}
FILE_HEAD_LINES = 40


def read_head(path):
    """Uvodni radky souboru (hlavicka @component, @purpose, @depends)."""
    with open(path, encoding="utf-8", errors="replace") as handle:
        return "".join(line for _index, line in zip(range(FILE_HEAD_LINES), handle))


def tags(text):
    found = {}
    for name, value in TAG.findall(text):
        found.setdefault(name, value.strip())
    return found


def depends_list(value):
    return [part.strip() for part in value.replace(";", ",").split(",") if part.strip() and part.strip() != "-"]


def library_component(name, components):
    """Jmeno z @depends -> komponenta knihovny ("ithaca:core" -> "core"), jinak None."""
    if name in components:
        return name
    if ":" in name:
        short = name.rsplit(":", 1)[1]
        if short in components:
            return short
    return None


def library_layers(library_root):
    """docs/layers.json knihovny jako {komponenta: [zavislosti]} (jiny tvar = prazdna mapa)."""
    path = Path(library_root) / "docs" / "layers.json"
    try:
        data = json.loads(path.read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError):
        return {}
    return {k: list(v) for k, v in data.items() if isinstance(v, list)} if isinstance(data, dict) else {}


def closure(names, graph):
    """Komponenty a vse, co tranzitivne potrebuji podle graph."""
    seen, stack = set(), list(names)
    while stack:
        name = stack.pop()
        if name not in seen:
            seen.add(name)
            stack += graph.get(name, [])
    return seen


def index_library(library_root, errors):
    """Hlavicky knihovny: include cesta -> {component, symbols}; komponenty -> {layer, order, headers}."""
    include_root = library_root / "include"
    headers, components = {}, {}
    layers_file = library_root / "docs" / "layers.json"
    order = {}
    if layers_file.is_file():
        try:
            order = {name: index for index, name in enumerate(json.loads(layers_file.read_text(encoding="utf-8")))}
        except (OSError, json.JSONDecodeError) as exc:
            errors.append(f"layers.json nelze precist: {exc}")
    else:
        errors.append(f"chybi {layers_file}")
    for path in sorted(include_root.rglob("*")):
        if path.suffix not in HEADER_SUFFIXES or not path.is_file():
            continue
        try:
            text = path.read_text(encoding="utf-8", errors="replace")
        except OSError as exc:
            errors.append(f"nelze cist {path}: {exc}")
            continue
        info = tags(text[:4000])
        component = info.get("component", "")
        if not component:
            errors.append(f"hlavicka bez @component: {path.relative_to(include_root)}")
            component = "(bez komponenty)"
        symbols = set(DECLARED_TYPE.findall(text))
        symbols |= {name for name in DECLARED_FUNCTION.findall(text) if name not in IGNORED_FUNCTIONS and len(name) > 2}
        relative = path.relative_to(include_root).as_posix()
        headers[relative] = {"component": component, "symbols": sorted(symbols)}
        entry = components.setdefault(component, {"layer": "", "order": order.get(component, len(order)), "headers": 0})
        entry["headers"] += 1
        layer = LAYER.search(info.get("purpose", ""))
        if layer and not entry["layer"]:
            entry["layer"] = "L" + layer.group(1)
    return headers, components


def module_of(relative, head_component, tree):
    """Modul souboru: nejdelsi zamysleny adresar s module_id, jinak @component souboru."""
    best = ""
    for path, module_id in tree.items():
        if (relative == path or relative.startswith(path + "/")) and len(path) > len(best):
            best = path
    if best:
        return tree[best]
    return head_component or "(bez modulu) " + relative.split("/")[0]


def scan(library_root, project_root, data_dir, exclude=(), depends_mode="direct", extra_separate=False):
    if depends_mode not in ("direct", "transitive"):
        raise ValueError(f"neznamy depends_mode: {depends_mode}")
    library_root, project_root = Path(library_root).resolve(), Path(project_root).resolve()
    errors = []
    headers, components = index_library(library_root, errors)
    graph = library_layers(library_root) if depends_mode == "transitive" else {}
    loaded, load_errors = architecture.load_all(data_dir)
    errors += [f"architektura {source}: {message}" for source, message in load_errors.items()]
    tree = {}
    for source in reversed(architecture.SOURCES):  # navrh ma prednost pred kodem
        for item in loaded.get(source, {}).get("repo_tree", []):
            if item["module_id"]:
                tree[item["path"]] = item["module_id"]
    ignored = {library_root, Path(data_dir).resolve()} | {(project_root / e).resolve() for e in exclude}
    modules, reverse = {}, {}
    for folder, dirs, names in os.walk(project_root, onerror=lambda exc: errors.append(f"nelze cist: {exc}")):
        current = Path(folder)
        dirs[:] = sorted(d for d in dirs if not d.startswith(".") and not repository.is_ignored(d)
                         and (current / d).resolve() not in ignored)
        for name in sorted(names):
            path = current / name
            if path.suffix not in SOURCE_SUFFIXES:
                continue
            try:
                text = path.read_text(encoding="utf-8", errors="replace")
            except OSError as exc:
                errors.append(f"nelze cist {path}: {exc}")
                continue
            relative = path.relative_to(project_root).as_posix()
            info = tags(text[:4000])
            used = [include for include in INCLUDE.findall(text) if include in headers]
            module_id = module_of(relative, info.get("component", ""), tree)
            module = modules.setdefault(module_id, {"files": 0, "components": {}, "depends_mismatch": []})
            if extra_separate:
                module.setdefault("depends_extra", [])
            module["files"] += 1
            included_components = set()
            for include in used:
                header = headers[include]
                component = header["component"]
                included_components.add(component)
                symbols = sorted(s for s in header["symbols"]
                                 if s not in COMMON_NAMES and re.search(r"\b" + re.escape(s) + r"\b", text))
                qualified = sorted(set(re.findall(r"\b((?:" + "|".join(map(re.escape, header["symbols"])) + r")::\w+)", text))) if header["symbols"] else []
                bucket = module["components"].setdefault(component, {})
                known = set(bucket.get(include, []))
                bucket[include] = sorted(known | set(symbols) | set(qualified))
                reverse.setdefault(component, {}).setdefault(module_id, set()).add(include)
            declared = {c for c in (library_component(d, components) for d in depends_list(info.get("depends", ""))) if c}
            needed = closure(included_components, graph) if graph else included_components
            missing, extra = sorted(included_components - declared), sorted(declared - needed)
            if "depends" not in info:
                continue
            if extra_separate:
                if missing:
                    module["depends_mismatch"].append({"file": relative, "missing": missing, "extra": []})
                if extra:
                    module["depends_extra"].append({"file": relative, "extra": extra})
            elif missing or extra:
                module["depends_mismatch"].append({"file": relative, "missing": missing, "extra": extra})
    return {
        "generated_at": time.strftime("%Y-%m-%d %H:%M:%S"),
        "library_root": str(library_root),
        "project_root": str(project_root),
        "components": components,
        "modules": modules,
        "reverse": {c: {m: sorted(h) for m, h in users.items()} for c, users in reverse.items()},
        "errors": errors,
        "options": {"exclude": sorted(exclude), "depends_mode": depends_mode, "extra_separate": extra_separate},
    }


def main():
    parser = argparse.ArgumentParser(description="Pouziti knihovny moduly projektu")
    parser.add_argument("--library", required=True, help="koren knihovny (include/, docs/layers.json)")
    parser.add_argument("--project", required=True, help="koren projektu, ktery se skenuje")
    parser.add_argument("--data-dir", required=True, help="datova slozka webu (architektura, vystup)")
    parser.add_argument("--exclude", action="append", default=[],
                        help="adresar projektu (relativne), ktery se neskenuje; opakovatelne (napr. deps)")
    parser.add_argument("--depends-mode", choices=["direct", "transitive"], default="direct",
                        help="transitive: @depends smi uvadet i tranzitivni zavislosti includovanych komponent")
    parser.add_argument("--extra-separate", action="store_true",
                        help="soubory jen s nadbytecnymi @depends do depends_extra, depends_mismatch jen s chybejicimi")
    args = parser.parse_args()
    result = scan(args.library, args.project, args.data_dir, exclude=args.exclude,
                  depends_mode=args.depends_mode, extra_separate=args.extra_separate)
    target = Path(args.data_dir) / "library-usage.json"
    temporary = target.with_suffix(".tmp")
    temporary.write_text(json.dumps(result, ensure_ascii=False, indent=1), encoding="utf-8")
    temporary.replace(target)
    for message in result["errors"]:
        print("POZOR: " + message, file=sys.stderr)
    mismatches = sum(len(m["depends_mismatch"]) for m in result["modules"].values())
    extras = sum(len(m.get("depends_extra", [])) for m in result["modules"].values())
    print(f"pouziti knihovny: {len(result['modules'])} modulu, {len(result['reverse'])} komponent knihovny, "
          f"{mismatches} souboru s rozdilem proti @depends"
          + (f", {extras} jen s nadbytecnymi @depends" if args.extra_separate else "") + f" -> {target}")


if __name__ == "__main__":
    main()
