"""Stromy z architektury: skladba (vrstva, modul, soubor, typ, funkce a polozka) a zavislosti modulu.

Vstupem jsou zdroje "design" (navrh) a "code" (vycteno z kodu) ve tvaru architecture.parse. Kazdy uzel
dostane stav:
    built    je v kodu (a v navrhu, pokud navrh to misto popisuje)
    planned  jen v navrhu
    extra    v kodu navic: navrh to misto popisuje a tohle v nem neni
Kde navrh neni (cely zdroj, nebo typy modulu), nic se za "navic" nepovazuje.

Uzel skladby: {key, label, kind, state, purpose, children, signature?, file?, design_purpose?}.

@component orchestrator
@purpose Spojeni navrhu a architektury z kodu do stromu skladby a zavislosti.
@depends -
"""

import json
import os.path
import re
from pathlib import Path

FREE_KINDS = ("file", "module")
METHOD_NAME = re.compile(r"(~?[A-Za-z_]\w*)\s*\(")


def method_name(signature):
    match = METHOD_NAME.search(re.sub(r"<[^<>]*>", "", signature))
    return match.group(1) if match else signature


def read_catalog(path):
    """Katalog klicu z JSON: {"keys": {jmeno: {type?, purpose|help|description?}}} nebo {"keys": [{name, ...}]}."""
    try:
        raw = json.loads(Path(path).read_text(encoding="utf-8-sig"))["keys"]
        items = raw.items() if isinstance(raw, dict) else [(item["name"], item) for item in raw]
        result = {}
        for name, item in items:
            item = item if isinstance(item, dict) else {}
            purpose = next((item[k] for k in ("purpose", "help", "description") if item.get(k)), "")
            result[str(name)] = {"type": str(item.get("type", "")), "purpose": str(purpose)}
        return result
    except (OSError, KeyError, TypeError) as exc:
        raise ValueError(f"{path}: katalog klicu nejde nacist ({type(exc).__name__}: {exc})")


def _node(key, label, kind, state, purpose="", **extra):
    node = {"key": key, "label": label, "kind": kind, "state": state, "purpose": purpose, "children": []}
    node.update({name: value for name, value in extra.items() if value})
    return node


def _pick(code, design):
    """Popis uzlu: z kodu, jinak z navrhu; lisi-li se, navrhovy se ulozi zvlast."""
    return code or design, design if code and design and code != design else ""


class _Members:
    """Sberac potomku jednoho uzlu s jedinecnymi klici (pretizene funkce)."""

    def __init__(self, parent):
        self.parent, self.seen = parent, {}

    def add(self, label, kind, state, purpose="", **extra):
        count = self.seen[label] = self.seen.get(label, 0) + 1
        key = f"{self.parent['key']}/{label}" + (f"#{count}" if count > 1 else "")
        node = _node(key, label, kind, state, purpose, **extra)
        self.parent["children"].append(node)
        return node


def _module_members(module_node, design, code, mode):
    """Soubory, typy a clenove jednoho modulu. mode: stav modulu ("built", "planned", "extra")."""
    design_types = design["types"] if design else []
    code_types = code["types"] if code else []
    compare = mode == "built" and bool(design_types) and code is not None

    by_name = {t["name"]: t for t in design_types}
    functions = {}  # jmeno -> navrhove metody typu, ktery v kodu pod svym jmenem neni
    code_names = {t["name"] for t in code_types}
    for item in design_types:
        if item["name"] not in code_names:
            for method in item["methods"]:
                functions.setdefault(method_name(method["signature"]), []).append((item["name"], method))
    used = set()  # (jmeno navrhoveho typu, jmeno metody nebo polozky)

    paths = [f["path"] for f in (code or {}).get("files", [])] + [t["file"] for t in code_types + design_types if t["file"]]
    prefix = os.path.commonpath([os.path.dirname(p) for p in paths]) if paths else ""
    file_purpose = {f["path"]: f["purpose"] for f in (code or {}).get("files", [])}
    files = {}
    top = _Members(module_node)

    def file_node(path):
        if not path:
            return module_node, top
        if path not in files:
            label = path[len(prefix):].lstrip("/") if prefix else path
            state = mode if path in file_purpose or mode != "built" else "planned"
            node = top.add(label, "file", state, file_purpose.get(path, ""), file=path)
            files[path] = (node, _Members(node))
        return files[path]

    def state_of(found):
        if mode != "built":
            return mode
        return "built" if found or not compare else "extra"

    for path in file_purpose:
        file_node(path)
    for item in code_types:
        parent, members = file_node(item["file"])
        design_type = by_name.get(item["name"])
        free = item["kind"] in FREE_KINDS
        if not free:
            purpose, other = _pick(item["responsibility"], design_type["responsibility"] if design_type else "")
            node = members.add(item["name"], item["kind"], state_of(design_type), purpose, design_purpose=other,
                               file=item["file"])
            members = _Members(node)
        for method in item["methods"]:
            name = method_name(method["signature"])
            match = None
            if design_type:
                match = next((m for m in design_type["methods"] if method_name(m["signature"]) == name), None)
                if match:
                    used.add((design_type["name"], name))
            if not match and free and name in functions:
                owner, match = functions[name][0]
                used.add((owner, name))
            purpose, other = _pick(method["purpose"], match["purpose"] if match else "")
            members.add(name + "()", "function" if free else "method", state_of(match), purpose,
                        design_purpose=other, signature=method["signature"], file=item["file"])
        known = {f["name"]: f for f in design_type["fields"]} if design_type else {}
        for field in item["fields"]:
            match = known.get(field["name"])
            if match:
                used.add((design_type["name"], field["name"]))
            purpose, other = _pick(field["purpose"], match["purpose"] if match else "")
            # polozky se porovnavaji, jen kdyz je navrh u typu vyjmenovava
            state = state_of(match or not known)
            members.add(field["name"], "field", state, purpose, design_purpose=other, file=item["file"])

    # zbytek navrhu, ktery v kodu neni
    nodes = {n["label"]: n for parent, _ in [(module_node, top)] + list(files.values()) for n in parent["children"]}
    for item in design_types:
        methods = [m for m in item["methods"] if (item["name"], method_name(m["signature"])) not in used]
        fields = [f for f in item["fields"] if (item["name"], f["name"]) not in used]
        in_code = item["name"] in code_names
        if not methods and not fields and (in_code or item["methods"] or item["fields"]):
            continue
        state = "extra" if mode == "extra" else "planned"
        existing = nodes.get(item["name"]) if in_code else None
        if existing is None:
            _, members = file_node(item["file"])
            existing = members.add(item["name"], item["kind"] or "class", state, item["responsibility"], file=item["file"])
        members = _Members(existing)
        members.seen = {c["label"]: 1 for c in existing["children"]}
        for method in methods:
            members.add(method_name(method["signature"]) + "()", "method", state, method["purpose"],
                        signature=method["signature"])
        for field in fields:
            members.add(field["name"], "field", state, field["purpose"])


def _module_state(design, code, loaded, support):
    if "design" not in loaded:
        return "built"
    if "code" not in loaded:
        return "planned"
    if design and code:
        return "built"
    if design:
        return "planned"
    return "built" if code["id"] in support else "extra"


STATE_WORDS = {"planned": "navrzeno", "extra": "v kodu navic"}
LEAVES = ("method", "function", "field", "class", "struct", "union", "interface", "key", "route", "command")
GROUPS = (("route", "REST"), ("command", "příkazy"))


def _line(node, depth):
    marks = [STATE_WORDS[node["state"]]] if node["state"] in STATE_WORDS else []
    if not node["purpose"] and node["kind"] in LEAVES:
        marks.append("bez popisu")
    purpose = node["purpose"] if len(node["purpose"]) <= 100 else node["purpose"][:99] + "…"
    text = "  " * depth + node["label"]
    if marks:
        text += " [" + ", ".join(marks) + "]"
    return text + (" - " + purpose if purpose else "")


def _differs(node):
    return node["state"] != "built" or (not node["purpose"] and node["kind"] in LEAVES)


def _walk(node, depth, diff, out):
    below = []
    for child in node["children"]:
        _walk(child, depth + 1, diff, below)
    if not diff or below or _differs(node):
        out.append(_line(node, depth))
        out.extend(below)


def _data_tree(root, catalogs):
    """Data: struktury s polozkami po vrstvach a modulech (uzly skladby) a katalogy klicu."""
    def keep(node):
        """Typ s polozkami (jen s polozkami), nebo None; soubory se preskoci."""
        fields = [c for c in node["children"] if c["kind"] == "field"]
        return dict(node, children=fields) if fields else None

    def types_of(node):
        for child in node["children"]:
            if child["kind"] == "file":
                yield from types_of(child)
            else:
                found = keep(child)
                if found:
                    yield found

    layers = []
    for layer in root["children"]:
        modules = [dict(m, children=found) for m in layer["children"] for found in [list(types_of(m))] if found]
        if modules:
            layers.append(dict(layer, children=modules))
    return dict(root, key="data", children=layers + [_key_tree(name, keys) for name, keys in catalogs.items()])


def _key_tree(name, keys):
    """Klice s teckami jako strom casti jmena: case.status -> case / status."""
    catalog = _node("k:" + name, "klíče: " + name, "catalog", "built")
    nodes = {(): catalog}
    for full in sorted(keys):
        parts = tuple(full.split("."))
        for end in range(1, len(parts) + 1):
            if parts[:end] not in nodes:
                node = _node(f"k:{name}/" + ".".join(parts[:end]), parts[end - 1], "group", "built")
                nodes[parts[:end - 1]]["children"].append(node)
                nodes[parts[:end]] = node
        info = keys[full]
        nodes[parts].update(kind="key", purpose=info.get("purpose", ""))
        if info.get("type"):
            nodes[parts]["signature"] = f"{full}: {info['type']}"
    return catalog


def _interface_nodes(module_id, design, code, mode):
    """Skupiny REST a prikazy jednoho modulu se stavem proti navrhu."""
    declared = {(i["kind"], i["name"]): i["purpose"] for i in (design or {}).get("interfaces", [])}
    found = {(i["kind"], i["name"]): i["purpose"] for i in (code or {}).get("interfaces", [])}
    compare = mode == "built" and bool(declared) and code is not None
    groups = {}
    for kind, name in list(dict.fromkeys(list(declared) + list(found))):
        state = mode
        if compare:
            state = "planned" if (kind, name) not in found else "built" if (kind, name) in declared else "extra"
        purpose, other = _pick(found.get((kind, name), ""), declared.get((kind, name), ""))
        label = dict(GROUPS).get(kind, kind)
        group = groups.setdefault(label, _node(f"m:{module_id}/@{kind}", label, "group", state))
        if group["state"] != state:
            group["state"] = "built"
        group["children"].append(_node(f"m:{module_id}/@{kind}/{name}", name, kind, state, purpose,
                                       design_purpose=other, module=module_id))
    return list(groups.values())


def text(data, module="", diff=False, view=""):
    """Strom jako odsazeny text pro agenta. Bez modulu prehled modulu, s modulem jeho obsah a vazby.

    view: "" skladba, "data" struktury a klice, "api" rozhrani ven.
    diff=True vypise jen to, co neni hotove: navrzene, v kodu navic a bez popisu. Vraci None pro neznamy modul.
    """
    modules = {m["id"]: m for m in data["modules"]}
    tree = data[{"": "tree", "data": "data_tree", "api": "interface_tree"}[view]]
    nodes = {n["label"]: n for layer in tree["children"] if layer["kind"] == "layer" for n in layer["children"]}
    if module and module not in modules:
        return None

    def edges(items):
        return ", ".join(e["id"] + (f" [{STATE_WORDS[e['state']]}]" if e["state"] in STATE_WORDS else "")
                         for e in items) or "nic"

    out = []
    if view:
        for node in [nodes[module]] if module in nodes else [] if module else tree["children"]:
            _walk(node, 0, diff, out)
        empty = "bez rozdilu" if diff else "zadna data" if view == "data" else "zadne rozhrani ven"
        return "\n".join(out) if out else empty
    if module:
        info = modules[module]
        out += [f"modul {module} (vrstva {info['layer']})",
                "potrebuje: " + edges(info["depends_on"]), "pouzivaji ho: " + edges(info["used_by"]), ""]
        _walk(nodes[module], 0, diff, out)
    elif diff:
        for layer in data["tree"]["children"]:
            for node in layer["children"]:
                _walk(node, 0, diff, out)
    else:
        for layer in data["tree"]["children"]:
            out.append("vrstva " + layer["label"])
            for node in layer["children"]:
                out.append(_line(node, 1))
                out.append("      potrebuje: " + edges(modules[node["label"]]["depends_on"]))
    return "\n".join(out) if out else "bez rozdilu"


def build(loaded, title, section_of, catalogs=None):
    """loaded = {"design"?: data, "code"?: data}, catalogs = {jmeno: {klic: {type, purpose}}}.

    Vraci {tree, data_tree, interface_tree, modules, layers, sources}."""
    sources = {name: {m["id"]: m for m in data["modules"]} for name, data in loaded.items()}
    design_modules, code_modules = sources.get("design", {}), sources.get("code", {})
    support = set(loaded.get("design", {}).get("support", []))
    layers = []
    for name in ("design", "code"):
        layers += [layer for layer in loaded.get(name, {}).get("layers", []) if layer not in layers]
    ids = list(dict.fromkeys(list(design_modules) + list(code_modules)))
    modules, nodes, faces = [], {}, {}
    for module_id in ids:
        design, code = design_modules.get(module_id), code_modules.get(module_id)
        main = design or code
        state = _module_state(design, code, loaded, support)
        purpose, other = _pick((design or {}).get("responsibility", ""), (code or {}).get("responsibility", ""))
        node = _node("m:" + module_id, module_id, "module", state, purpose, module=module_id)
        _module_members(node, design, code, state)
        nodes[module_id] = node
        groups = _interface_nodes(module_id, design, code, state)
        if groups:
            faces[module_id] = dict(node, children=groups)
        edges = []
        design_depends = set(design["depends_on"]) if design else set()
        code_depends = set(code["depends_on"]) if code else set()
        for target in dict.fromkeys((design["depends_on"] if design else []) + (code["depends_on"] if code else [])):
            if "code" not in loaded or (target in design_depends and target not in code_depends):
                edge = "planned"
            elif design and code and target not in design_depends:
                edge = "extra"
            else:
                edge = "built"
            edges.append({"id": target, "state": edge})
        modules.append({"id": module_id, "layer": main["layer"], "section": section_of(main), "state": state,
                        "purpose": purpose, "depends_on": edges, "used_by": []})
    by_id = {m["id"]: m for m in modules}
    for module in modules:
        for edge in module["depends_on"]:
            if edge["id"] in by_id:
                by_id[edge["id"]]["used_by"].append({"id": module["id"], "state": edge["state"]})
    layers += [m["layer"] for m in modules if m["layer"] not in layers]
    root = _node("root", title, "project", "built" if "code" in loaded else "planned")
    for layer in layers:
        inside = [m for m in modules if m["layer"] == layer]
        if not inside:
            continue
        states = {m["state"] for m in inside}
        group = _node("l:" + layer, layer, "layer", "built" if "built" in states else sorted(states)[0])
        group["children"] = [nodes[m["id"]] for m in inside]
        root["children"].append(group)
    outside = [dict(layer, children=[faces[m["module"]] for m in layer["children"] if m["module"] in faces])
               for layer in root["children"]]
    return {"tree": root, "data_tree": _data_tree(root, catalogs or {}),
            "interface_tree": dict(root, key="api", children=[layer for layer in outside if layer["children"]]),
            "modules": modules, "layers": layers, "sources": list(loaded)}
