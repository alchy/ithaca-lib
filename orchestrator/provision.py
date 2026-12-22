"""Zalozeni a udrzba projektoveho portalu v cizim repozitari (jen standardni knihovna).

Funkce tohoto modulu vola vstupni bod orchestrator.py (v repozitari projektu project-web/run.sh):

init   zalozi konfiguraci portalu a kostru rizeni projektu ze sablon (templates/*.tmpl). Existujici
       soubor nikdy neprepise; vraci, co vytvoril a co ponechal.
check  nacte konfiguraci a vsechny dokumenty kostry stejnymi parsery jako server; kazde varovani
       je chyba. Pouzitelne jako brana pred commitem. Nevyplnena mista sablon (unfilled) jen pripomina.
layers vygeneruje docs/layers.json (mapa povolenych zavislosti pro lint kodu) z navrhu architektury:
       kazdy modul -> jeho depends_on; komponenty mimo navrh (testy, skripty) z klice "lint_extra".
lint   sestavi argumenty pro codemap.py: hlavicky zdrojovych souboru a zavislosti podle docs/layers.json.
import nahraje navrh architektury z repa do datove slozky, vygeneruje architekturu z kodu, pouziti
       knihovny a plachty a zapise faze z docs/roadmap.json. Kazdy krok hlasi ok / vynechano / CHYBA.
       Pouziti knihovny se vynecha, kdyz zadny modul navrhu nezavisi na casti knihovny (ithaca:<cast>).
backup konzistentni kopie databaze (sqlite backup + integrity_check) a nahledu.
junit  generator vysledku testu: z JUnit XML zapise do portalu test-results a branu "tests". Nula
       vykonanych testu neni uspech (fail), preskocene testy davaji partial. Testy sam nespousti; XML
       starsi nez posledni commit repozitare odmitne (nic nezapise), s volbou --allow-stale ho zapise
       s poznamkou v textu a nejvys jako partial.
       Generatory (import fazi, junit) zapisuji vzdy pod jmenem "generator", at je ITHACA_ORCH_ACTOR jakkoli.
doctor vypise, ktere nastroje na stroji chybi.

@component orchestrator
@purpose Zalozeni portalu a kostry projektu ze sablon, kontrola kostry, import navrhu a zaloha dat.
@depends -
"""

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
CODEMAP = HERE / "codemap.py"
MIN_PYTHON = (3, 9)
DESIGN_DIR = Path("docs") / "architecture" / "design"
LAYERS_FILE = Path("docs") / "layers.json"
LIBRARIES_FILE = Path("docs") / "libraries.md"
ROADMAP_FILE = Path("docs") / "roadmap.json"
STREAM_STATUSES = ("planned", "active", "waiting", "done")
# Generatory zapisuji pod vestavenym jmenem s roli generator; jmeno z prostredi (agenta, ktery je spustil) se nepouziva.
GENERATOR_ACTOR = project.GENERATOR_ACTOR
# Prefix zavislosti na casti knihovny, ve ktere nastroj lezi ("ithaca:core"); bez nej se krok
# "pouziti knihovny" vynecha.
LIBRARY_PREFIX = "ithaca:"
# Dokumenty kostry, ktere jen popisuji, jak se neco pise (obsahuji vzor se znackou <dopln>): do pripominek
# nevyplnenych mist se nepocitaji. Cesty relativne ke koreni repozitare.
GUIDE_DOCUMENTS = ("docs/plans/README.md",)
# Klic souboru navrhu s komponentami mimo moduly (testy, skripty): komponenta -> povolene zavislosti.
LINT_EXTRA_KEY = "lint_extra"
# Slozky, ktere se pri lintu a cteni architektury z kodu preskakuji (jmeno kterekoli casti cesty):
# cizi kod, vystupy sestaveni, dokumentace; k nim slozka portalu a deps (knihovna jako submodul).
CODE_EXCLUDE = ["3rd-party", "vendor", ".git", ".venv", "logs", "node_modules", "__pycache__", "docs", "deps"]


def code_exclude(web_name):
    """Seznam pro codemap.py --exclude: spolecne slozky a slozka portalu projektu."""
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
    ("plans-README.md.tmpl", "docs/plans/README.md"),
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
    guides = {(base / name).resolve() for name in GUIDE_DOCUMENTS}
    result, seen = [], set()
    for path in paths:
        path = path.resolve()
        if path in seen or path in guides:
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


def has_layers(root):
    """Ma docs/layers.json aspon jednu komponentu? Chybejici soubor = ne; necitelny = JSONDecodeError."""
    layers = root / LAYERS_FILE
    return bool(json.loads(layers.read_text(encoding="utf-8"))) if layers.is_file() else False


def lint_arguments(project_path):
    """Argumenty pro codemap.py: lint hlavicek v repozitari projektu; s neprazdnou mapou vrstev i zavislosti.

    Slozka portalu, deps, docs a cizi kod se nekontroluji (jmeno kterekoli casti cesty).
    """
    config = project.load_project(project_path)
    root = repository_root(config)
    arguments = ["--root", str(root), "--lint", "--exclude", code_exclude(config["path"].parent.name)]
    try:
        with_layers = has_layers(root)
    except json.JSONDecodeError as exc:
        raise ProvisionError(f"{root / LAYERS_FILE}: {exc}")
    return arguments + (["--layers", str(root / LAYERS_FILE)] if with_layers else [])


def import_code(root, data_dir, web_name="project-web"):
    layers = root / LAYERS_FILE
    try:
        if not has_layers(root):
            return "vynechano", f"{LAYERS_FILE} je prazdny (navrh jeste nema moduly; mapu generuje prikaz layers)"
    except json.JSONDecodeError as exc:
        return "CHYBA", f"{layers}: {exc}"
    tool = CODEMAP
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


def uses_library(config, root):
    """Zavisi aspon jeden modul navrhu na casti knihovny ('ithaca:<cast>')? Necitelny navrh = ne."""
    folder = root / DESIGN_DIR
    files = sorted(folder.glob("*.json")) if folder.is_dir() else []
    if not files:
        return False
    merged, _errors = architecture.merge_files(files, config["sections"])
    if merged is None:
        return False
    return any(isinstance(dependency, str) and dependency.startswith(LIBRARY_PREFIX)
               for module in merged["modules"] for dependency in module.get("depends_on", []))


def import_library(config, root, data_dir, library):
    if not uses_library(config, root):
        # Projekt, ktery knihovnu nepouziva, by z kroku dostal jen varovani k hlavickam knihovny samotne.
        return "vynechano", (f"zadny modul navrhu nezavisi na casti knihovny ithaca-lib "
                             f"(zavislost '{LIBRARY_PREFIX}<cast>' v depends_on)")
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
        ("architektura z kodu", *import_code(root, data_dir, config["path"].parent.name)),
        ("pouziti knihovny", *import_library(config, root, data_dir, library)),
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


def head_commit_time(root):
    """Cas posledniho commitu repozitare (sekundy od epochy); None bez commitu nebo kdyz git selze."""
    try:
        done = subprocess.run(["git", "log", "-1", "--format=%ct"], cwd=str(root), capture_output=True, text=True,
                              timeout=30)
    except (OSError, subprocess.SubprocessError):
        return None
    try:
        return int(done.stdout.strip()) if done.returncode == 0 else None
    except ValueError:
        return None


def stale_files(suites, commit_time):
    """Soubory XML zmenene pred poslednim commitem (jejich testy nad timto commitem nebezely), serazene."""
    if commit_time is None:
        return []
    return sorted({suite["file"] for suite in suites if suite["file"].stat().st_mtime < commit_time})


def import_junit(project_path, run, section, path, feature_id="", platform="", command="", allow_stale=False):
    """Zapise vysledky testu a branu 'tests' do portalu projektu; vraci (stav brany, pocet sad).

    Zapisuje generator (vestavene jmeno), ne ten, kdo prikaz spustil: vysledky testu rucne zapsat nejde.
    Testy nespousti; command je jen zaznam prikazu, kterym bezely. XML starsi nez posledni commit repozitare
    se odmitne driv, nez se cokoli zapise; s allow_stale se zapise s poznamkou a nejvys jako partial.
    Bez commitu nebo bez gitu se stari overit neda: zapis probehne a text to rekne.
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
    root = repository_root(config)
    commit_time = head_commit_time(root)
    stale = stale_files(suites, commit_time)
    if stale and not allow_stale:
        when = datetime.datetime.fromtimestamp(commit_time).strftime("%Y-%m-%d %H:%M:%S")
        raise ProvisionError(
            f"soubor s vysledky je starsi nez posledni commit repozitare ({when}): "
            f"{', '.join(item.name for item in stale)}; testy nad timto commitem nebezely, nic nezapsano. "
            "Spust testy znovu na tomto commitu a prikaz zopakuj; stare vysledky zapises jen vyslovne volbou "
            "--allow-stale (oznaci se v textu a brana bude nejvys partial)")
    info = checkmeta.git_info(root)
    commit = f"{info['branch'] or '-'} @ {info['commit'] or '-'}"
    unverified = ("STARI SOUBORU NEOVERENO (repozitar nema commit nebo git selhal); "
                  if commit_time is None else "")
    worst, order = "pass", {"pass": 0, "partial": 1, "fail": 2}
    for suite in suites:
        state = suite_status(suite)
        old = suite["file"] in stale
        if old and state == "pass":
            state = "partial"  # vysledek ze souboru starsiho nez commit neni "proslo"
        worst = state if order[state] > order[worst] else worst
        changed = datetime.datetime.fromtimestamp(suite["file"].stat().st_mtime).strftime("%Y-%m-%d %H:%M:%S")
        executed = suite["tests"] - suite["skipped"]
        note = "ZADNY VYKONANY TEST; " if executed <= 0 else ""
        note += "VYSLEDEK ZE SOUBORU STARSIHO NEZ COMMIT (--allow-stale); " if old else unverified
        row = {"run": run, "section": section, "target": suite["name"], "command": command, "status": state,
               "metrics": f"testu {suite['tests']}, vykonano {max(executed, 0)}, selhalo {suite['failures']}, "
                          f"chyb {suite['errors']}, preskoceno {suite['skipped']}",
               "text": f"{note}commit {commit}", "source": f"{suite['file'].name} @ {changed}", "author": actor}
        if feature_id:
            row.update(feature_id=feature_id, platform=platform)
        status, answer = client.http("POST", url + "/api/test-results", row, actor)
        if status != 201:
            raise ProvisionError(f"sada '{suite['name']}': {answer}")
    gate_note = (f"VYSLEDEK ZE SOUBORU STARSIHO NEZ COMMIT (--allow-stale): {', '.join(item.name for item in stale)}; "
                 if stale else unverified)
    gate = {"section": section, "scope": "project", "gate": "tests", "status": worst, "author": actor,
            "text": f"{gate_note}{run}: {len(suites)} sad, commit {commit}", "source": f"{Path(path).name} (junit)"}
    if feature_id:
        gate.update(feature_id=feature_id, platform=platform)
    status, answer = client.http("POST", url + "/api/gates", gate, actor)
    if status != 201:
        raise ProvisionError(f"brana tests: {answer}")
    return worst, len(suites)


# --- localize ---------------------------------------------------------------

LOCAL_COPY = "orchestrator"   # slozka mistni kopie nastroje ve slozce portalu projektu
ORIGIN_FILE = "ORIGIN"        # odkud a z jakeho commitu mistni kopie vznikla


def localize(project_path):
    """Zkopiruje nastroj do slozky portalu projektu jako mistni instanci; vraci jeji slozku.

    Mistni instance patri repozitari projektu: upravuje a commituje se tam, do knihovny se nevraci.
    Obalovy skript run.sh ji pouzije prednostne. Existujici kopii neprepise.
    """
    config = project.load_project(project_path)
    target = config["path"].parent / LOCAL_COPY
    if target.exists():
        raise ProvisionError(f"mistni instance uz existuje: {target}; upravuj ji primo, znovu se nekopiruje")
    if target.resolve() == HERE or HERE in target.resolve().parents:
        raise ProvisionError("mistni instanci nelze zalozit uvnitr nastroje samotneho")
    shutil.copytree(HERE, target, ignore=shutil.ignore_patterns("__pycache__", "*.pyc", ".DS_Store"))
    info = checkmeta.git_info(HERE)
    (target / ORIGIN_FILE).write_text(
        "Mistni instance orchestratoru pro tento projekt.\n"
        f"Zkopirovano: {time.strftime('%Y-%m-%d %H:%M:%S')}\n"
        f"Puvod: ithaca-lib, slozka orchestrator, vetev {info['branch'] or '-'}, commit {info['commit'] or '-'}\n"
        "Upravy teto kopie patri do repozitare projektu; do ithaca-lib se necommituji.\n", encoding="utf-8")
    return target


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
        ("bash", False, "obalovy skript project-web/run.sh; bez nej se vola orchestrator.py primo"),
        ("dot", False, "plachty (graphviz); bez nej se mapy zavislosti negeneruji"),
        ("node", False, "jen testy webGUI samotneho orchestratoru"),
    ):
        rows.append((tool, shutil.which(tool) is not None, required, purpose))
    return rows
