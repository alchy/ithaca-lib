"""Architektura projektu: moduly, typy (tridy) a metody ze souboru JSON.

Soubory lezi v <data-dir>/architecture/<zdroj>/<jmeno>.json (a pro zpetnou kompatibilitu
<data-dir>/architecture/<zdroj>.json); zdroj "design" = navrh architektury, "code" = stejny tvar
vygenerovany z kodu (codemap.py --emit-architecture). Obe verze lze porovnat.
Soubory jednoho zdroje se sloucí. Je-li jmeno souboru usek projektu, patri vsechny jeho moduly a
adresare do tohoto useku: chybejici "section" se doplni, cizi usek je chyba (agent meni jen svuj usek).

Tvar souboru:
  {"layers": ["core", ...]?,                                  # volitelne poradi vrstev
   "modules": [{"id", "layer", "language", "responsibility", "depends_on": [id],  # id nebo externi "knihovna:modul"
                "section"?,                                    # usek projektu (nalezy, testy, roadmapa)
                "types": [{"name", "kind", "file", "responsibility",
                           "methods": [{"signature", "purpose", "errors", "thread"}],
                           "fields"?: [{"name", "purpose"}], "invariants", "replaces_old"}],
                "tests": [text nebo objekt],
                "interfaces": [{"kind": "route" | "command", "name", "purpose"}]?,  # rozhrani ven
                "invariant_checks": [text]?}],                 # body checklistu primarniho invariantu
   "repo_tree": [{"path", "purpose", "section"?, "module_id"?}]}  # volitelne: zamyslena struktura repa
Dalsi klice se tolerují (format se vyviji), chybi-li povinne, soubor se odmitne.

@component orchestrator
@purpose Nacteni a kontrola souboru architektury (moduly, typy, metody).
@depends -
"""

import json
import re
from pathlib import Path

SOURCES = ["design", "code"]
DIRECTORY_NAME = "architecture"
MODULE_ID = re.compile(r"^[A-Za-z0-9][A-Za-z0-9_.:/-]{0,127}$")
MAX_FILE = 16 * 1024 * 1024


class ArchitectureError(Exception):
    """Soubor architektury nema ocekavany tvar."""


def _text(value, where):
    if value is None:
        return ""
    if isinstance(value, (list, tuple)):
        return "\n".join(_text(item, where) for item in value)
    if not isinstance(value, (str, int, float)):
        raise ArchitectureError(f"{where}: ocekavam text")
    return str(value)


def _require(item, key, where):
    if not isinstance(item, dict):
        raise ArchitectureError(f"{where}: ocekavam objekt")
    value = item.get(key)
    if not isinstance(value, str) or not value.strip():
        raise ArchitectureError(f"{where}: chybi '{key}'")
    return value.strip()


def _method(raw, where):
    if isinstance(raw, str):
        raw = {"signature": raw}
    return {
        "signature": _require(raw, "signature", where),
        "purpose": _text(raw.get("purpose"), where + ".purpose"),
        "errors": _text(raw.get("errors"), where + ".errors"),
        "thread": _text(raw.get("thread"), where + ".thread"),
    }


def _type(raw, where):
    name = _require(raw, "name", where)
    methods = raw.get("methods", [])
    fields = raw.get("fields", [])
    if not isinstance(methods, list) or not isinstance(fields, list):
        raise ArchitectureError(f"{where}: 'methods' i 'fields' musi byt seznamy")
    return {
        "name": name,
        "kind": _text(raw.get("kind"), where + ".kind"),
        "file": _text(raw.get("file"), where + ".file"),
        "responsibility": _text(raw.get("responsibility"), where + ".responsibility"),
        "methods": [_method(m, f"{where}.methods[{i}]") for i, m in enumerate(methods)],
        "fields": [_field(f, f"{where}.fields[{i}]") for i, f in enumerate(fields)],
        "invariants": _text(raw.get("invariants"), where + ".invariants"),
        "replaces_old": _text(raw.get("replaces_old"), where + ".replaces_old"),
    }


def _field(raw, where):
    if isinstance(raw, str):
        raw = {"name": raw}
    return {"name": _require(raw, "name", where), "purpose": _text(raw.get("purpose"), where + ".purpose")}


def _interface(raw, where):
    if isinstance(raw, str):
        raw = {"name": raw}
    name = " ".join(_require(raw, "name", where).split())
    return {"kind": _text(raw.get("kind"), where + ".kind") or "command", "name": name,
            "purpose": _text(raw.get("purpose"), where + ".purpose")}


def _file(raw, where):
    return {"path": _require(raw, "path", where), "purpose": _text(raw.get("purpose"), where + ".purpose")}


def _test(raw, where):
    if isinstance(raw, str):
        return {"name": raw, "text": ""}
    name = _require(raw, "name", where)
    rest = {k: v for k, v in raw.items() if k != "name"}
    return {"name": name, "text": json.dumps(rest, ensure_ascii=False) if rest else ""}


def _directory(raw, where):
    path = _require(raw, "path", where).strip("/")
    parts = path.split("/")
    if path.startswith("~") or any(part in ("", ".", "..") for part in parts):
        raise ArchitectureError(f"{where}: cesta '{path}' musi byt relativni bez '..'")
    return {
        "path": path,
        "purpose": _text(raw.get("purpose"), where + ".purpose"),
        "section": _text(raw.get("section"), where + ".section"),
        "module_id": _text(raw.get("module_id"), where + ".module_id"),
    }


def is_external(module_id):
    """Externi zavislost: '<knihovna>:<modul>' s neprazdnymi obema castmi (napr. 'ithaca:core')."""
    library, colon, name = module_id.partition(":")
    return bool(colon and library and name)


def parse(raw):
    """Zkontroluje a znormalizuje obsah souboru; vraci {layers, modules, repo_tree, warnings}.

    Kazdy modul dostane navic "external_depends_on": zavislosti "knihovna:modul" mimo projekt
    (nevaruji se; neznama interni id varuji dal).
    """
    if not isinstance(raw, dict) or not isinstance(raw.get("modules"), list):
        raise ArchitectureError("soubor musi byt objekt s polem 'modules'")
    modules, seen = [], set()
    for index, item in enumerate(raw["modules"]):
        where = f"modules[{index}]"
        module_id = _require(item, "id", where)
        if not MODULE_ID.match(module_id):
            raise ArchitectureError(f"{where}: neplatne id '{module_id}'")
        if module_id in seen:
            raise ArchitectureError(f"{where}: id '{module_id}' se opakuje")
        seen.add(module_id)
        depends = item.get("depends_on", [])
        if not isinstance(depends, list) or not all(isinstance(d, str) for d in depends):
            raise ArchitectureError(f"{where}.depends_on: ocekavam seznam id")
        types = item.get("types", [])
        tests = item.get("tests", [])
        checks = item.get("invariant_checks", [])
        files = item.get("files", [])
        faces = item.get("interfaces", [])
        if not all(isinstance(value, list) for value in (types, tests, checks, files, faces)):
            raise ArchitectureError(f"{where}: 'types', 'tests', 'invariant_checks', 'files' i 'interfaces' musi byt seznamy")
        modules.append({
            "id": module_id,
            "layer": _require(item, "layer", where),
            "language": _text(item.get("language"), where + ".language"),
            "responsibility": _text(item.get("responsibility"), where + ".responsibility"),
            "depends_on": list(depends),
            "section": _text(item.get("section"), where + ".section"),
            # Volitelna hranice (napr. "totp-enclave"): vlastni segment plachet pres useky.
            "boundary": _text(item.get("boundary"), where + ".boundary"),
            "types": [_type(t, f"{where}.types[{i}]") for i, t in enumerate(types)],
            # Volitelne: soubory modulu a jejich ucel (pise je generator z kodu).
            "files": [_file(f, f"{where}.files[{i}]") for i, f in enumerate(files)],
            # Volitelne: rozhrani ven (prikazy a REST cesty); v kodu je znaci @command a @route.
            "interfaces": [_interface(x, f"{where}.interfaces[{i}]") for i, x in enumerate(faces)],
            "tests": [_test(t, f"{where}.tests[{i}]") for i, t in enumerate(tests)],
            "invariant_checks": [_text(c, f"{where}.invariant_checks[{i}]") for i, c in enumerate(checks)],
        })
    # Zavislost "<knihovna>:<modul>" (napr. ithaca:core) mimo tento projekt je externi, ne neznama.
    for m in modules:
        m["external_depends_on"] = [d for d in m["depends_on"] if d not in seen and is_external(d)]
    warnings = [
        f"modul '{m['id']}' zavisi na neznamem modulu '{d}'"
        for m in modules for d in m["depends_on"] if d not in seen and not is_external(d)
    ]
    layers = raw.get("layers")
    if layers is None:
        layers = list(dict.fromkeys(m["layer"] for m in modules))
    elif not isinstance(layers, list) or not all(isinstance(x, str) for x in layers):
        raise ArchitectureError("'layers' musi byt seznam jmen vrstev")
    else:
        layers = list(layers) + [m["layer"] for m in modules if m["layer"] not in layers]
        layers = list(dict.fromkeys(layers))
    tree = raw.get("repo_tree", [])
    if not isinstance(tree, list):
        raise ArchitectureError("'repo_tree' musi byt seznam adresaru")
    directories = [_directory(item, f"repo_tree[{i}]") for i, item in enumerate(tree)]
    warnings += [
        f"adresar '{d['path']}' odkazuje na neznamy modul '{d['module_id']}'"
        for d in directories if d["module_id"] and d["module_id"] not in seen
    ]
    # Komponenty kodu, ktere nejsou moduly navrhu (testy, skripty): klic "lint_extra".
    extra = raw.get("lint_extra", {})
    return {"layers": layers, "modules": modules, "repo_tree": directories, "warnings": warnings,
            "support": sorted(extra) if isinstance(extra, dict) else []}


def read_raw(path):
    """Nacte JSON souboru architektury (bez kontroly tvaru)."""
    path = Path(path)
    try:
        if path.stat().st_size > MAX_FILE:
            raise ArchitectureError(f"{path}: soubor je prilis velky")
        return json.loads(path.read_text(encoding="utf-8"))
    except OSError as exc:
        raise ArchitectureError(f"{path}: nelze precist: {exc}")
    except json.JSONDecodeError as exc:
        raise ArchitectureError(f"{path}: neplatny JSON: {exc}")


def load(path):
    """Nacte a zkontroluje jeden soubor architektury."""
    return parse(read_raw(path))


def assign_section(raw, section, where):
    """Moduly a adresare souboru useku: doplni section, cizi usek je chyba."""
    for key in ("modules", "repo_tree"):
        for item in raw.get(key, []) if isinstance(raw, dict) else []:
            if not isinstance(item, dict):
                continue
            current = item.get("section") or section
            if current != section:
                name = item.get("id") or item.get("path")
                raise ArchitectureError(f"{where}: '{name}' patri do useku '{current}', ne '{section}'")
            item["section"] = section


def merge_files(files, sections=()):
    """Slouci soubory jednoho zdroje; vraci (data, chyby). Vadny soubor se preskoci a nahlasi."""
    merged = {"layers": [], "modules": [], "repo_tree": [], "lint_extra": {}}
    errors, seen = [], {}
    for target in files:
        try:
            raw = read_raw(target)
            if not isinstance(raw, dict) or not isinstance(raw.get("modules", []), list):
                raise ArchitectureError(f"{target}: soubor musi byt objekt s polem 'modules'")
            if target.stem in sections:
                assign_section(raw, target.stem, str(target))
            parse(dict(raw, modules=raw.get("modules", [])))  # kontrola tvaru jednoho souboru
        except ArchitectureError as exc:
            errors.append(str(exc))
            continue
        for module in raw.get("modules", []):
            if module["id"] in seen:
                errors.append(f"{target}: modul '{module['id']}' uz je v {seen[module['id']]}; preskocen")
                continue
            seen[module["id"]] = target.name
            merged["modules"].append(module)
        merged["repo_tree"] += raw.get("repo_tree", [])
        if isinstance(raw.get("lint_extra"), dict):
            merged["lint_extra"].update(raw["lint_extra"])
        merged["layers"] += [layer for layer in raw.get("layers", []) if layer not in merged["layers"]]
    if not files or (errors and not merged["modules"] and not merged["repo_tree"]):
        return None, errors
    return parse(merged), errors


def source_files(data_dir, source):
    """Soubory jednoho zdroje: <data-dir>/architecture/<zdroj>.json a <zdroj>/*.json (serazene)."""
    folder = Path(data_dir) / DIRECTORY_NAME
    files = [folder / f"{source}.json"] if (folder / f"{source}.json").is_file() else []
    if (folder / source).is_dir():
        files += sorted(p for p in (folder / source).glob("*.json") if p.is_file())
    return files


def load_all(data_dir, sections=()):
    """Vsechny zdroje v <data-dir>/architecture/: {zdroj: data}, {zdroj: chyby oddelene '; '}."""
    loaded, errors = {}, {}
    for source in SOURCES:
        files = source_files(data_dir, source)
        if not files:
            continue
        try:
            data, problems = merge_files(files, sections)
        except ArchitectureError as exc:
            data, problems = None, [str(exc)]
        if data is not None:
            loaded[source] = data
        if problems:
            errors[source] = "; ".join(problems)
    return loaded, errors
