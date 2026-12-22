"""Zalozeni a udrzba projektoveho portalu v cizim repozitari (jen standardni knihovna).

    python3 orchestrator/provision.py init --target <repo> --title "<nazev>" --port <port> [--sections a,b,c]
    python3 orchestrator/provision.py check --project <repo>/project-web/project.json
    python3 orchestrator/provision.py layers --project <repo>/project-web/project.json
    python3 orchestrator/provision.py import --project <...>/project.json --data-dir <data> [--library <ithaca-lib>]
    python3 orchestrator/provision.py backup --project <...>/project.json --data-dir <data> [cil]
    python3 orchestrator/provision.py junit --project <...>/project.json --run "<beh>" --section <usek> <xml nebo slozka>
    python3 orchestrator/provision.py doctor

init   zalozi konfiguraci portalu a kostru rizeni projektu ze sablon (templates/*.tmpl). Existujici
       soubor nikdy neprepise; vypise, co vytvoril a co ponechal.
check  nacte konfiguraci a vsechny dokumenty kostry stejnymi parsery jako server; kazde varovani
       je chyba (navratovy kod 1). Pouzitelne jako brana pred commitem. Radky "DOPLNIT" jen pripominaji
       mista, ktera v sablonach zustala nevyplnena; navratovy kod nemeni.
layers vygeneruje docs/layers.json (mapa povolenych zavislosti pro lint kodu) z navrhu architektury:
       kazdy modul -> jeho depends_on; komponenty mimo navrh (testy, skripty) z klice "lint_extra".
import nahraje navrh architektury z repa do datove slozky, vygeneruje architekturu z kodu, pouziti
       knihovny a plachty a zapise faze z docs/roadmap.json. Kazdy krok hlasi ok / vynechano / CHYBA.
backup konzistentni kopie databaze (sqlite backup + integrity_check) a nahledu.
junit  generator vysledku testu: z JUnit XML zapise do portalu test-results a branu "tests". Nula
       vykonanych testu neni uspech (fail), preskocene testy davaji partial.
       Generatory (import fazi, junit) zapisuji vzdy pod jmenem "generator", at je ITHACA_ORCH_ACTOR jakkoli.
doctor vypise, ktere nastroje na stroji chybi.

Po zalozeni se portal ovlada skriptem <repo>/project-web/run.sh, ktery tyto prikazy vola.

@component orchestrator
@purpose Zalozeni portalu a kostry projektu ze sablon, kontrola kostry, import navrhu a zaloha dat.
@depends -
"""

import argparse
import datetime
import json
import re
import shutil
import sqlite3
import subprocess
import sys
import time
import xml.etree.ElementTree as ElementTree
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import architecture  # noqa: E402
import checkmeta  # noqa: E402
import client  # noqa: E402
import features  # noqa: E402
import glossary  # noqa: E402
import project  # noqa: E402
import rules  # noqa: E402

TEMPLATES = HERE / "templates"
MIN_PYTHON = (3, 9)
DESIGN_DIR = Path("docs") / "architecture" / "design"
LAYERS_FILE = Path("docs") / "layers.json"
LIBRARIES_FILE = Path("docs") / "libraries.md"
ROADMAP_FILE = Path("docs") / "roadmap.json"
STREAM_STATUSES = ("planned", "active", "waiting", "done")
# Generatory zapisuji pod vestavenym jmenem s roli generator; jmeno z prostredi (agenta, ktery je spustil) se nepouziva.
GENERATOR_ACTOR = project.GENERATOR_ACTOR
# Klic souboru navrhu s komponentami mimo moduly (testy, skripty): komponenta -> povolene zavislosti.
LINT_EXTRA_KEY = "lint_extra"
# Slozky, ktere se pri lintu a cteni architektury z kodu preskakuji (jmeno kterekoli casti cesty):
# cizi kod, vystupy sestaveni, dokumentace; k nim slozka portalu a deps (knihovna jako submodul).
CODE_EXCLUDE = ["3rd-party", "vendor", ".git", ".venv", "logs", "node_modules", "__pycache__", "docs", "deps"]


def code_exclude(web_name):
    """Seznam pro tools/codemap.py --exclude: spolecne slozky a slozka portalu projektu."""
    return ",".join(CODE_EXCLUDE + [web_name])
# Sablona -> cilova cesta v repozitari ("WEB" = slozka portalu, vychozi project-web).
DOCUMENTS = [
    ("features.md.tmpl", "docs/features.md"),
    ("glossary.md.tmpl", "docs/glossary.md"),
    ("rules.md.tmpl", "docs/rules.md"),
    ("lessons.md.tmpl", "docs/lessons.md"),
    ("libraries.md.tmpl", "docs/libraries.md"),
    ("bootstrap.md.tmpl", "docs/bootstrap.md"),
    ("portal-agents.md.tmpl", "docs/portal-agents.md"),
    ("checks.md.tmpl", "docs/checks.md"),
    ("review-manifest.md.tmpl", "docs/review-manifest.md"),
    ("audit.md.tmpl", "docs/audit.md"),
    ("wip.md.tmpl", "docs/wip.md"),
    ("deviations.md.tmpl", "docs/deviations.md"),
    ("handoff-README.md.tmpl", "docs/handoff/README.md"),
    ("handoff-coordinator.md.tmpl", "docs/handoff/coordinator.md"),
    ("roadmap.json.tmpl", "docs/roadmap.json"),
    ("run.sh.tmpl", "WEB/run.sh"),
    ("gitignore.tmpl", "WEB/.gitignore"),
]
# Vlastni stranky portalu: (klic, popisek, dokument, prefix ulohy v deniku).
PAGES = [
    ("guide", "Návod pro agenty", "docs/portal-agents.md", ""),
    ("bootstrap", "Postup a principy", "docs/bootstrap.md", ""),
    ("wip", "Rozpracováno", "docs/wip.md", "wip"),
    ("checks", "Kontroly", "docs/checks.md", ""),
    ("review", "Revize", "docs/review-manifest.md", "review-"),
    ("audit", "Audit", "docs/audit.md", "audit-"),
    ("deviations", "Odchylky", "docs/deviations.md", ""),
    ("libraries", "Knihovny", "docs/libraries.md", ""),
]


class ProvisionError(Exception):
    """Chyba zadani nebo prostredi; prikaz skonci kodem 1 s touto zpravou."""


def log(text):
    print(text, flush=True)


# --- init -----------------------------------------------------------------

def render(text, values):
    """Dosadi {{KLIC}}; neznamy klic v sablone je chyba sablony."""
    def replace(match):
        key = match.group(1)
        if key not in values:
            raise ProvisionError(f"sablona pouziva neznamy klic {{{{{key}}}}}")
        return values[key]
    return re.sub(r"\{\{([A-Z_]+)\}\}", replace, text)


def project_config(title, sections, port, web_dir):
    """Obsah project.json: cesty relativne ke slozce portalu."""
    up = "/".join([".."] * len(Path(web_dir).parts))
    owners = {section: ("koordinator" if index == 0 else f"agent-{section}") for index, section in enumerate(sections)}
    return {
        "title": title,
        "sections": sections,
        "default_section": sections[0],
        "owners": owners,
        "actors": {},
        "port": port,
        "repository_root": up,
        "data_dir": ".data",
        "document_roots": {"docs": f"{up}/docs"},
        "glossary": f"{up}/docs/glossary.md",
        "features": f"{up}/docs/features.md",
        "rules": f"{up}/docs/rules.md",
        "lessons": f"{up}/docs/lessons.md",
        "pages": [dict({"key": key, "label": label, "path": f"{up}/{path}"},
                       **({"journal_task_prefix": prefix} if prefix else {}))
                  for key, label, path, prefix in PAGES],
    }


def init(target, title, sections, port, web_dir="project-web", layers=()):
    """Zalozi kostru v repozitari target; vraci (vytvorene, ponechane) cesty relativne k target."""
    target = Path(target).expanduser().resolve()
    if not target.is_dir():
        raise ProvisionError(f"cilova slozka neexistuje: {target}")
    if not title.strip():
        raise ProvisionError("--title nesmi byt prazdny")
    if not sections or len(set(sections)) != len(sections):
        raise ProvisionError("--sections musi byt neprazdny seznam ruznych jmen")
    for name in list(sections) + list(layers):
        if not project.NAME_PATTERN.match(name):
            raise ProvisionError(f"jmeno '{name}' musi byt kratke jmeno z [a-z0-9_-]")
    if not 1024 <= port <= 65535:
        raise ProvisionError("--port musi byt cislo 1024..65535")
    web = Path(web_dir)
    if web.is_absolute() or ".." in web.parts or not web.parts:
        raise ProvisionError("--web-dir musi byt relativni cesta uvnitr repozitare")

    config = project_config(title.strip(), list(sections), port, web)
    values = {
        "TITLE": title.strip(),
        "PORT": str(port),
        "WEB_DIR": web.as_posix(),
        "WEB_TO_ROOT": config["repository_root"],
        "DEFAULT_SECTION": sections[0],
        "COORDINATOR": config["owners"][sections[0]],
        "OWNERS": ", ".join(f"`{section}` → `{owner}`" for section, owner in config["owners"].items()),
        "LINT_EXCLUDE": code_exclude(web.name),
    }
    planned = [(web / "project.json", json.dumps(config, ensure_ascii=False, indent=2) + "\n")]
    for template, destination in DOCUMENTS:
        text = render((TEMPLATES / template).read_text(encoding="utf-8"), values)
        planned.append((web / destination[4:] if destination.startswith("WEB/") else Path(destination), text))
    design = {"layers": list(layers), "modules": []}
    for section in sections:
        planned.append((DESIGN_DIR / f"{section}.json", json.dumps(design, ensure_ascii=False, indent=2) + "\n"))
    # Mapa pro lint odpovida prazdnemu navrhu; po zmene navrhu ji prepise prikaz layers.
    planned.append((LAYERS_FILE, layers_text({})))
    # Mistni cesta ke knihovne pro run.sh (neni v gitu); zbytecna, kdyz je knihovna submodulem projektu.
    library = HERE.parent
    if library != target / "deps" / "ithaca-lib":
        planned.append((web / ".ithaca-lib", f"{library}\n"))

    created, kept = [], []
    for relative, text in planned:
        path = target / relative
        if path.exists():
            kept.append(relative.as_posix())
            continue
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(text, encoding="utf-8")
        if path.suffix == ".sh":
            path.chmod(0o755)
        created.append(relative.as_posix())
    return created, kept


# --- check ----------------------------------------------------------------

def repository_root(config):
    return config["repository_root"] or config["path"].parent.parent


def library_prefixes(path):
    """Prefixy knihoven z prvniho sloupce tabulek v libraries.md (hodnota v obracenych apostrofech)."""
    if not path.is_file():
        return None
    found = set()
    for line in path.read_text(encoding="utf-8").splitlines():
        match = re.match(r"^\|\s*`([a-z0-9][a-z0-9_.-]*)`\s*\|", line)
        if match:
            found.add(match.group(1))
    return found


def design_problems(config, root):
    """Navrh architektury v repu: chyby tvaru, nezname zavislosti, vrstvy a prefixy knihoven."""
    folder = root / DESIGN_DIR
    files = sorted(folder.glob("*.json")) if folder.is_dir() else []
    if not files:
        return [], files
    problems = [f"{path}: soubor se nejmenuje podle zadneho useku" for path in files if path.stem not in config["sections"]]
    merged, errors = architecture.merge_files(files, config["sections"])
    problems += errors
    if merged is None:
        return problems, files
    ids = {module["id"] for module in merged["modules"]}
    prefixes = library_prefixes(root / LIBRARIES_FILE)
    # Vyhlasene vrstvy se ctou primo ze souboru: nacteni architektury doplnuje i vrstvy pouzite jen moduly.
    # Seznam vrstev je jeden pro cely projekt: soubory, ktere ho uvadeji, ho musi uvadet stejne.
    declared, declared_in = [], None
    for path in files:
        try:
            own = list(architecture.read_raw(path).get("layers", []))
        except (architecture.ArchitectureError, AttributeError):
            continue
        if not own:
            continue
        if declared_in is None:
            declared, declared_in = own, path
        elif own != declared:
            problems.append(f"{path}: seznam 'layers' se lisi od {declared_in.name} (vrstvy jsou jedny pro cely projekt)")
    for module in merged["modules"]:
        if declared and module["layer"] not in declared:
            problems.append(f"modul '{module['id']}': vrstva '{module['layer']}' neni v seznamu 'layers'")
        for dependency in module.get("depends_on", []):
            if dependency in ids:
                continue
            if architecture.is_external(dependency):
                prefix = dependency.split(":", 1)[0]
                if prefixes is not None and prefix not in prefixes:
                    problems.append(f"modul '{module['id']}': knihovna '{prefix}' neni v {LIBRARIES_FILE}")
            else:
                problems.append(f"modul '{module['id']}': neznama zavislost '{dependency}'")
    return problems, files


def lint_extra(files):
    """Komponenty mimo navrh modulu z klice 'lint_extra' vsech souboru navrhu: ({komponenta: zavislosti}, problemy)."""
    merged, problems, origin = {}, [], {}
    for path in files:
        try:
            raw = architecture.read_raw(path)
        except architecture.ArchitectureError:
            continue  # necitelny soubor hlasi kontrola navrhu
        extra = raw.get(LINT_EXTRA_KEY, {}) if isinstance(raw, dict) else {}
        if not isinstance(extra, dict):
            problems.append(f"{path}: '{LINT_EXTRA_KEY}' musi byt objekt komponenta -> seznam povolenych zavislosti")
            continue
        for name, allowed in extra.items():
            if not isinstance(allowed, list) or not all(isinstance(item, str) and item for item in allowed):
                problems.append(f"{path}: '{LINT_EXTRA_KEY}.{name}' musi byt seznam jmen komponent")
            elif name in merged:
                problems.append(f"{path}: komponenta '{name}' v '{LINT_EXTRA_KEY}' uz je v {origin[name].name}")
            else:
                merged[name], origin[name] = sorted(set(allowed)), path
    return merged, problems


def layers_map(config, root):
    """Mapa pro lint z navrhu: (mapa, problemy). Mapa je None, kdyz navrh nejde nacist.

    Kazdy modul -> serazene depends_on presne tak, jak je v navrhu (externi 'knihovna:cast' doslova);
    k tomu komponenty z 'lint_extra' (testy, skripty), ktere moduly navrhu nejsou.
    """
    folder = root / DESIGN_DIR
    files = sorted(folder.glob("*.json")) if folder.is_dir() else []
    merged, errors = architecture.merge_files(files, config["sections"]) if files else ({"modules": []}, [])
    if merged is None or errors:
        return None, list(errors)
    extra, problems = lint_extra(files)
    result = {module["id"]: sorted(set(module.get("depends_on", []))) for module in merged["modules"]}
    for name, allowed in extra.items():
        if name in result:
            problems.append(f"komponenta '{name}' v '{LINT_EXTRA_KEY}' je modul navrhu; jeho zavislosti patri do 'depends_on'")
        else:
            result[name] = allowed
    return result, problems


def layers_text(mapping):
    """Obsah docs/layers.json: jedna komponenta na radek, serazeno; prazdna mapa je presne '{}'."""
    if not mapping:
        return "{}\n"
    lines = [f"  {json.dumps(name, ensure_ascii=False)}: {json.dumps(mapping[name], ensure_ascii=False)}" for name in sorted(mapping)]
    return "{\n" + ",\n".join(lines) + "\n}\n"


def layers_problems(config, root, web_name="project-web"):
    """Rozdil mezi docs/layers.json a mapou vygenerovanou z navrhu (prazdny seznam = shoda)."""
    wanted, problems = layers_map(config, root)
    if wanted is None:
        return []  # chyby navrhu hlasi kontrola navrhu; bez nej neni s cim porovnat
    path = root / LAYERS_FILE
    try:
        stored = json.loads(path.read_text(encoding="utf-8")) if path.is_file() else {}
    except (OSError, json.JSONDecodeError) as exc:
        return problems + [f"{LAYERS_FILE}: nelze precist: {exc}; vygeneruj ho znovu: {web_name}/run.sh layers"]
    if stored != wanted:
        problems.append(f"{LAYERS_FILE} neodpovida navrhu architektury; vygeneruj ho znovu: {web_name}/run.sh layers")
    return problems


def write_layers(project_path):
    """Prikaz layers: zapise docs/layers.json z navrhu; vraci (cesta, pocet komponent, zmeneno)."""
    config = project.load_project(project_path)
    root = repository_root(config)
    design, _files = design_problems(config, root)
    wanted, problems = layers_map(config, root)
    if wanted is None or design or problems:
        found = list(dict.fromkeys(design + problems))  # tataz chyba navrhu z obou kontrol jen jednou
        raise ProvisionError("navrh architektury ma chyby, mapa pro lint se nezapsala: " + "; ".join(found)
                             + f" (oprav navrh, kontrola: {config['path'].parent.name}/run.sh check)")
    path, text = root / LAYERS_FILE, layers_text(wanted)
    changed = not path.is_file() or path.read_text(encoding="utf-8") != text
    if changed:
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(text, encoding="utf-8")
    return path, len(wanted), changed


def roadmap_phases(path):
    """Faze z roadmap.json: [{key, title, status, progress, text}] v poradi souboru; chyba = ProvisionError."""
    try:
        raw = json.loads(path.read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError) as exc:
        raise ProvisionError(f"{path}: {exc}")
    phases = raw.get("phases") if isinstance(raw, dict) else None
    if not isinstance(phases, list):
        raise ProvisionError(f"{path}: ocekavam objekt s polem 'phases'")
    result, seen = [], set()
    for index, item in enumerate(phases):
        where = f"{path}: phases[{index}]"
        if not isinstance(item, dict) or set(item) - {"key", "title", "status", "progress", "text"}:
            raise ProvisionError(f"{where} musi byt objekt s klici key, title, status, progress, text")
        key, title = str(item.get("key", "")).strip(), str(item.get("title", "")).strip()
        if not key or not title or "·" in key or key in seen:
            raise ProvisionError(f"{where}: 'key' musi byt jedinecny a neprazdny (bez znaku ·), 'title' neprazdny")
        status, progress = item.get("status", "planned"), item.get("progress", 0)
        if status not in STREAM_STATUSES:
            raise ProvisionError(f"{where}: 'status' musi byt jedno z {', '.join(STREAM_STATUSES)}")
        if isinstance(progress, bool) or not isinstance(progress, int) or not 0 <= progress <= 100:
            raise ProvisionError(f"{where}: 'progress' musi byt cele cislo 0..100")
        seen.add(key)
        result.append({"key": key, "title": title, "status": status, "progress": progress, "text": str(item.get("text", ""))})
    return result


TODO_MARK = re.compile(r"<doplň>|\*\*[^*\n]+\.\*\* Doplň\b")


def unfilled(project_path):
    """Mista, ktera ma koordinator jeste doplnit: [(soubor, pocet)]. Neni to chyba, jen pripominka."""
    try:
        config = project.load_project(project_path)
    except project.ProjectError:
        return []
    paths = [config[key] for key in ("features", "rules") if config[key]] + [page["path"] for page in config["pages"]]
    # Vsechny dokumenty v korenech dokumentace (napr. predavaci listy), ne jen stranky portalu.
    for root in config["document_roots"].values():
        if root.is_dir():
            paths += sorted(item for item in root.rglob("*.md") if not any(part.startswith(".") for part in item.parts))
        elif root.is_file():
            paths.append(root)
    base = repository_root(config)
    result, seen = [], set()
    for path in paths:
        path = path.resolve()
        if path in seen:
            continue
        seen.add(path)
        try:
            count = len(TODO_MARK.findall(path.read_text(encoding="utf-8")))
        except (OSError, UnicodeDecodeError):
            continue
        if count:
            try:
                name = path.relative_to(base / "docs").as_posix()
            except ValueError:
                name = path.name
            result.append((name, count))
    return result


def check(project_path):
    """Vsechny problemy kostry jako seznam textu; prazdny seznam = v poradku."""
    try:
        config = project.load_project(project_path)
    except project.ProjectError as exc:
        return [f"project.json: {exc}"]
    problems = []
    if not config["port"]:
        problems.append("project.json: chybi 'port' (spoustec ho vyzaduje)")
    root = repository_root(config)
    for key, loader in (("features", features.load), ("glossary", glossary.load)):
        if config[key] is None:
            continue
        try:
            _items, warnings = loader(config[key])
            problems += [f"{config[key].name}: {warning}" for warning in warnings]
        except (features.FeaturesError, glossary.GlossaryError) as exc:
            problems.append(str(exc))
    for key in ("rules", "lessons"):
        if config[key] is None:
            continue
        try:
            rules.load(config[key])
        except rules.RulesError as exc:
            problems.append(str(exc))
    for page in config["pages"]:
        if not page["path"].is_file():
            problems.append(f"stranka '{page['key']}': soubor neexistuje: {page['path']}")
    for name, path in config["document_roots"].items():
        if not path.exists():
            problems.append(f"koren dokumentace '{name}' neexistuje: {path}")
    design, _files = design_problems(config, root)
    problems += design
    # Mapa pro lint se generuje z navrhu; rozdil znamena, ze po zmene navrhu nikdo nespustil prikaz layers.
    problems += layers_problems(config, root, config["path"].parent.name)
    if (root / ROADMAP_FILE).is_file():
        try:
            roadmap_phases(root / ROADMAP_FILE)
        except ProvisionError as exc:
            problems.append(str(exc))
    return problems


# --- import ---------------------------------------------------------------

def run_tool(arguments):
    """Spusti generator; vraci (ok, posledni radek vystupu)."""
    done = subprocess.run([sys.executable] + [str(a) for a in arguments], capture_output=True, text=True)
    lines = [line for line in (done.stdout + done.stderr).splitlines() if line.strip()]
    return done.returncode == 0, (lines[-1] if lines else f"navratovy kod {done.returncode}")


def import_design(config, root, data_dir):
    problems, files = design_problems(config, root)
    if problems:
        return "CHYBA", "; ".join(problems)
    if not files:
        return "vynechano", f"zadny soubor v {DESIGN_DIR}"
    target = Path(data_dir) / architecture.DIRECTORY_NAME / "design"
    target.mkdir(parents=True, exist_ok=True)
    names = {path.name for path in files}
    for stale in target.glob("*.json"):
        if stale.name not in names:
            stale.unlink()
    for path in files:
        shutil.copyfile(path, target / path.name)
    return "ok", f"{len(files)} souboru"


def import_code(root, data_dir, library, web_name="project-web"):
    layers = root / LAYERS_FILE
    try:
        has_layers = bool(json.loads(layers.read_text(encoding="utf-8"))) if layers.is_file() else False
    except json.JSONDecodeError as exc:
        return "CHYBA", f"{layers}: {exc}"
    if not has_layers:
        return "vynechano", f"{LAYERS_FILE} je prazdny (navrh jeste nema moduly; mapu generuje prikaz layers)"
    tool = Path(library or "") / "tools" / "codemap.py"
    if not library or not tool.is_file():
        return "vynechano", "neni zadana knihovna s nastrojem mapy kodu (--library)"
    output = Path(data_dir) / architecture.DIRECTORY_NAME / "code" / "code.json"
    output.parent.mkdir(parents=True, exist_ok=True)
    ok, line = run_tool([tool, "--root", root, "--emit-architecture", output, "--layers", layers,
                         "--exclude", code_exclude(web_name)])
    if not ok:
        return "CHYBA", line
    # Mapa vrstev vznika uz s navrhem, kod az pozdeji: prazdna architektura z kodu by v portalu
    # zastinila navrh (plachty berou kod, je-li k dispozici), proto se bez zdrojovych souboru neuklada.
    try:
        empty = not json.loads(output.read_text(encoding="utf-8")).get("modules")
    except (OSError, json.JSONDecodeError, AttributeError) as exc:
        return "CHYBA", f"{output}: {exc}"
    if empty:
        output.unlink()
        return "vynechano", "v repozitari zatim neni zadny zdrojovy soubor s hlavickou"
    return "ok", line


def import_library(root, data_dir, library):
    if not library or not (Path(library) / "include").is_dir():
        return "vynechano", "neni zadana knihovna s hlavickami (--library)"
    ok, line = run_tool([HERE / "library_usage.py", "--library", library, "--project", root,
                         "--data-dir", data_dir, "--exclude", "deps"])
    return ("ok" if ok else "CHYBA"), line


def import_sails(config, data_dir):
    if not architecture.source_files(data_dir, "design") and not architecture.source_files(data_dir, "code"):
        return "vynechano", "v datove slozce neni zadna architektura"
    dot = shutil.which("dot")
    if not dot:
        return "vynechano", "chybi graphviz (prikaz dot); plachty se negeneruji"
    ok, line = run_tool([HERE / "sails.py", "--project", config["path"], "--data-dir", data_dir, "--dot", dot])
    return ("ok" if ok else "CHYBA"), line


def import_roadmap(config, root):
    """Zapise faze z roadmap.json jako streamy vychoziho useku (shoda podle predpony '<key> · ').

    Zapisuje generator (vestavene jmeno), ne ten, kdo import spustil.
    """
    actor = GENERATOR_ACTOR
    path = root / ROADMAP_FILE
    if not path.is_file():
        return "vynechano", f"{ROADMAP_FILE} neexistuje"
    try:
        phases = roadmap_phases(path)
    except ProvisionError as exc:
        return "CHYBA", str(exc)
    url = f"http://127.0.0.1:{config['port']}"
    status, meta = client.http("GET", url + "/api/meta")
    if status == 0:
        return "vynechano", f"portal na {url} nebezi; faze se zapisi pri pristim importu"
    if status != 200 or (meta.get("project") or {}).get("title") != config["title"]:
        return "CHYBA", f"na {url} nebezi portal projektu '{config['title']}'; nic nezapsano"
    section = config["default_section"]
    status, rows = client.http("GET", f"{url}/api/streams?limit=1000&section={section}")
    if status != 200:
        return "CHYBA", f"nelze nacist faze: {rows}"
    existing = {row["title"].split(" · ", 1)[0]: row for row in rows if " · " in row["title"]}
    created = changed = 0
    for position, phase in enumerate(phases, start=1):
        wanted = {"section": section, "title": f"{phase['key']} · {phase['title']}", "text": phase["text"],
                  "status": phase["status"], "progress": phase["progress"], "position": position}
        row = existing.get(phase["key"])
        if row is None:
            status, answer = client.http("POST", url + "/api/streams", wanted, actor)
            created += 1
        else:
            diff = {key: value for key, value in wanted.items() if row.get(key) != value}
            if not diff:
                continue
            status, answer = client.http("PATCH", f"{url}/api/streams/{row['id']}", diff, actor)
            changed += 1
        if not 200 <= status < 300:
            return "CHYBA", f"faze '{phase['key']}': {answer}"
    return "ok", f"{len(phases)} fazi (novych {created}, zmenenych {changed})"


def import_all(project_path, data_dir, library=None):
    """Vsechny kroky importu; vraci [(krok, stav, podrobnost)]. Stav: ok, vynechano, CHYBA."""
    config = project.load_project(project_path)
    root = repository_root(config)
    data_dir = Path(data_dir).expanduser().resolve()
    data_dir.mkdir(parents=True, exist_ok=True)
    return [
        ("navrh architektury", *import_design(config, root, data_dir)),
        ("architektura z kodu", *import_code(root, data_dir, library, config["path"].parent.name)),
        ("pouziti knihovny", *import_library(root, data_dir, library)),
        ("plachty", *import_sails(config, data_dir)),
        ("faze", *import_roadmap(config, root)),
    ]


# --- junit ----------------------------------------------------------------

def junit_suites(path):
    """Sady z JUnit XML (soubor, nebo slozka se soubory *.xml): [{name, tests, failures, errors, skipped, file}]."""
    path = Path(path).expanduser()
    files = sorted(path.glob("*.xml")) if path.is_dir() else [path]
    if not files or not all(item.is_file() for item in files):
        raise ProvisionError(f"zadny soubor JUnit XML: {path}")
    suites = []
    for item in files:
        try:
            root = ElementTree.parse(item).getroot()
        except (ElementTree.ParseError, OSError) as exc:
            raise ProvisionError(f"{item}: neni platne XML: {exc}")
        nodes = [root] if root.tag == "testsuite" else list(root.iter("testsuite"))
        if root.tag not in ("testsuite", "testsuites"):
            raise ProvisionError(f"{item}: koren musi byt <testsuite> nebo <testsuites>")
        for node in nodes:
            def count(name):
                try:
                    return int(node.get(name, "0") or 0)
                except ValueError:
                    raise ProvisionError(f"{item}: atribut {name} neni cislo")
            suites.append({"name": node.get("name") or item.stem, "tests": count("tests"), "failures": count("failures"),
                           "errors": count("errors"), "skipped": count("skipped") + count("disabled"), "file": item})
    return suites


def suite_status(suite):
    """fail = selhani, chyba nebo zadny vykonany test; partial = neco preskoceno; jinak pass."""
    executed = suite["tests"] - suite["skipped"]
    if suite["failures"] or suite["errors"] or executed <= 0:
        return "fail"
    return "partial" if suite["skipped"] else "pass"


def import_junit(project_path, run, section, path, feature_id="", platform="", command=""):
    """Zapise vysledky testu a branu 'tests' do portalu projektu; vraci (stav brany, pocet sad).

    Zapisuje generator (vestavene jmeno), ne ten, kdo prikaz spustil: vysledky testu rucne zapsat nejde.
    """
    actor = GENERATOR_ACTOR
    config = project.load_project(project_path)
    if section not in config["sections"]:
        raise ProvisionError(f"usek '{section}' neni v project.json")
    suites = junit_suites(path)
    if not suites:
        raise ProvisionError(f"{path}: XML neobsahuje zadnou sadu <testsuite>")
    url = f"http://127.0.0.1:{config['port']}"
    status, meta = client.http("GET", url + "/api/meta")
    if status != 200 or (meta.get("project") or {}).get("title") != config["title"]:
        raise ProvisionError(f"na {url} nebezi portal projektu '{config['title']}'; nic nezapsano")
    info = checkmeta.git_info(repository_root(config))
    commit = f"{info['branch'] or '-'} @ {info['commit'] or '-'}"
    worst, order = "pass", {"pass": 0, "partial": 1, "fail": 2}
    for suite in suites:
        state = suite_status(suite)
        worst = state if order[state] > order[worst] else worst
        changed = datetime.datetime.fromtimestamp(suite["file"].stat().st_mtime).strftime("%Y-%m-%d %H:%M:%S")
        executed = suite["tests"] - suite["skipped"]
        note = "ZADNY VYKONANY TEST; " if executed <= 0 else ""
        row = {"run": run, "section": section, "target": suite["name"], "command": command, "status": state,
               "metrics": f"testu {suite['tests']}, vykonano {max(executed, 0)}, selhalo {suite['failures']}, "
                          f"chyb {suite['errors']}, preskoceno {suite['skipped']}",
               "text": f"{note}commit {commit}", "source": f"{suite['file'].name} @ {changed}", "author": actor}
        if feature_id:
            row.update(feature_id=feature_id, platform=platform)
        status, answer = client.http("POST", url + "/api/test-results", row, actor)
        if status != 201:
            raise ProvisionError(f"sada '{suite['name']}': {answer}")
    gate = {"section": section, "scope": "project", "gate": "tests", "status": worst, "author": actor,
            "text": f"{run}: {len(suites)} sad, commit {commit}", "source": f"{Path(path).name} (junit)"}
    if feature_id:
        gate.update(feature_id=feature_id, platform=platform)
    status, answer = client.http("POST", url + "/api/gates", gate, actor)
    if status != 201:
        raise ProvisionError(f"brana tests: {answer}")
    return worst, len(suites)


# --- backup a doctor --------------------------------------------------------

def backup(project_path, data_dir, destination=None):
    """Konzistentni kopie databaze a nahledu; vraci cilovou slozku."""
    config = project.load_project(project_path)
    source = Path(data_dir).expanduser().resolve() / "orchestrator.db"
    if not source.is_file():
        raise ProvisionError(f"databaze neexistuje: {source}")
    if destination is None:
        slug = re.sub(r"[^a-z0-9]+", "-", config["title"].lower()).strip("-") or "projekt"
        destination = Path.home() / "Backups" / f"{slug}-portal" / time.strftime("%Y%m%d-%H%M%S")
    destination = Path(destination).expanduser().resolve()
    destination.mkdir(parents=True, exist_ok=True)
    target = destination / "orchestrator.db"
    if target.exists():
        raise ProvisionError(f"cil uz obsahuje zalohu: {target}")
    original, copy = sqlite3.connect(source), sqlite3.connect(target)
    try:
        original.backup(copy)
        verdict = copy.execute("PRAGMA integrity_check").fetchone()[0]
    finally:
        original.close()
        copy.close()
    if verdict != "ok":
        raise ProvisionError(f"kopie databaze neprosla kontrolou: {verdict}")
    previews = source.parent / "previews"
    if previews.is_dir():
        shutil.copytree(previews, destination / "previews")
    return destination


def doctor():
    """[(nastroj, nalezen, povinny, k cemu)] pro tento stroj."""
    version_ok = sys.version_info >= MIN_PYTHON
    rows = [(f"python >= {MIN_PYTHON[0]}.{MIN_PYTHON[1]} (bezi {sys.version_info[0]}.{sys.version_info[1]})",
             version_ok, True, "server, klient a generatory; zadne balicky navic")]
    for tool, required, purpose in (
        ("git", True, "jmeno repozitare, vetev a spolecna datova slozka pro worktree"),
        ("lsof", True, "spoustec: kontrola, kdo drzi port"),
        ("dot", False, "plachty (graphviz); bez nej se mapy zavislosti negeneruji"),
        ("node", False, "jen testy webGUI samotneho orchestratoru"),
    ):
        rows.append((tool, shutil.which(tool) is not None, required, purpose))
    return rows


# --- prikazova radka ------------------------------------------------------

def main(argv=None):
    parser = argparse.ArgumentParser(description="Zalozeni a udrzba projektoveho portalu")
    commands = parser.add_subparsers(dest="command", required=True)
    one = commands.add_parser("init", help="zalozi konfiguraci portalu a kostru projektu")
    one.add_argument("--target", required=True, help="koren repozitare projektu")
    one.add_argument("--title", required=True, help="nazev projektu v zahlavi portalu")
    one.add_argument("--port", required=True, type=int, help="volny port portalu (kazdy projekt jiny)")
    one.add_argument("--sections", default="main", help="useky oddelene carkou; prvni patri koordinatorovi")
    one.add_argument("--layers", default="", help="vrstvy od nejnizsi, oddelene carkou (lze doplnit pozdeji)")
    one.add_argument("--web-dir", default="project-web", help="slozka portalu v repozitari")
    for name in ("check", "layers", "import", "backup"):
        sub = commands.add_parser(name)
        sub.add_argument("--project", required=True, help="cesta k project.json")
        if name in ("import", "backup"):
            sub.add_argument("--data-dir", required=True, help="datova slozka portalu")
        if name == "import":
            sub.add_argument("--library", default=None, help="koren ithaca-lib (mapa kodu, pouziti knihovny)")
        if name == "backup":
            sub.add_argument("destination", nargs="?", default=None, help="cilova slozka (vychozi ~/Backups/…)")
    commands.add_parser("doctor")
    unit = commands.add_parser("junit", help="zapise vysledky testu z JUnit XML a branu tests")
    unit.add_argument("--project", required=True, help="cesta k project.json")
    unit.add_argument("--run", required=True, help="jmeno behu, napr. 'pred slouceni 2026-01-05'")
    unit.add_argument("--section", required=True, help="usek, ke kteremu testy patri")
    unit.add_argument("--feature", default="", help="id funkce z katalogu, ke ktere se vysledek vaze")
    unit.add_argument("--platform", default="", help="platforma (jen s --feature)")
    unit.add_argument("--command", dest="command_line", default="", help="prikaz, kterym testy bezely")
    unit.add_argument("path", help="soubor JUnit XML nebo slozka se soubory *.xml")
    args = parser.parse_args(argv)

    try:
        if args.command == "init":
            split = lambda text: [part.strip() for part in text.split(",") if part.strip()]  # noqa: E731
            created, kept = init(args.target, args.title, split(args.sections), args.port, args.web_dir, split(args.layers))
            for path in created:
                log(f"vytvoreno  {path}")
            for path in kept:
                log(f"ponechano  {path} (uz existuje)")
            log(f"hotovo: {len(created)} vytvoreno, {len(kept)} ponechano. Dal: {args.web_dir}/run.sh doctor, "
                f"start, import, check; postup je v docs/bootstrap.md")
            return 0
        if args.command == "check":
            problems = check(args.project)
            for problem in problems:
                log(f"VAROVANI: {problem}")
            for name, count in unfilled(args.project):
                log(f"DOPLNIT: {name}: {count} nevyplnenych mist")
            log("kontrola kostry: " + ("OK" if not problems else f"{len(problems)} problemu"))
            return 1 if problems else 0
        if args.command == "layers":
            path, count, changed = write_layers(args.project)
            log(f"mapa pro lint: {path.name}, {count} komponent ({'zapsano' if changed else 'beze zmeny'})")
            return 0
        if args.command == "import":
            steps = import_all(args.project, args.data_dir, args.library)
            for name, state, detail in steps:
                log(f"{state:10} {name}: {detail}")
            return 1 if any(state == "CHYBA" for _name, state, _detail in steps) else 0
        if args.command == "backup":
            log(f"zaloha: {backup(args.project, args.data_dir, args.destination)}")
            return 0
        if args.command == "junit":
            state, count = import_junit(args.project, args.run, args.section, args.path, args.feature, args.platform,
                                        getattr(args, "command_line", "") or "")
            log(f"vysledky testu: {count} sad zapsano, brana tests: {state}")
            return 0 if state != "fail" else 1
        rows = doctor()
        for tool, found, required, purpose in rows:
            log(f"{'ok' if found else ('CHYBI' if required else 'chybi (volitelne)'):18} {tool}: {purpose}")
        return 1 if any(required and not found for _tool, found, required, _purpose in rows) else 0
    except (ProvisionError, project.ProjectError) as exc:
        log(f"CHYBA: {exc}")
        return 1


if __name__ == "__main__":
    sys.exit(main())
