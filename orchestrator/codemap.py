"""Generator mapy kodu: soubory, jejich funkce a vztahy mezi nimi jako diagramy Mermaid.

@component orchestrator
@purpose Generator mapy kodu (Mermaid) a lint hlavicek souboru a zavislosti.
@depends -

Mapa se generuje z kodu, aby dokumentace nezastarala. Vystup (docs/code-map/):
    overview.md        prehled komponent a vazeb mezi nimi
    <komponenta>.md    soubory komponenty, jejich funkce, vazby a tabulka
    index.json         seznam map pro orchestrator (zalozka Mapa kodu)
    README.md          rozcestnik

Pouziti:
    python3 orchestrator/codemap.py --root . --title "ithaca-lib"
    python3 orchestrator/codemap.py --root ~/Projects/ithaca-legacy-wlib --title "ithaca-legacy-wlib"
    python3 orchestrator/codemap.py --root . --check      # jen overi, ze ulozena mapa odpovida kodu (pro testy)

Standardizovana hlavicka souboru (v uvodnim komentari, v libovolnem jazyce):
    @component gui                 komponenta, do ktere soubor patri
    @purpose   Okno aplikace a hlavni smycka.
    @depends   core, log           komponenty, ktere soubor smi pouzivat ("-" = zadne)
    @thread    gui                 nepovinne: z jakeho vlakna se kod vola (gui, audio, worker, any)

    python3 orchestrator/codemap.py --root . --lint       # kontrola hlavicek a zavislosti (pro testy)
    python3 orchestrator/codemap.py --root . --emit-architecture code.json [--layers layers.json]
                                                   # architektura z kodu pro projektovy web (orchestrator)

Lint hlasi chybu, kdyz hlavicka chybi, kdyz soubor pouziva komponentu, kterou nema v @depends,
a kdyz komponenta porusuje pravidla vrstev (--layers soubor.json: komponenta -> povolene zavislosti).
Deklarovana, ale nepouzita zavislost je jen varovani.
Prazdny soubor (zadny obsah nebo jen bile znaky, typicky __init__.py balicku) nenese zadny kod: lint po nem
hlavicku nechce a do mapy kodu ani do architektury z kodu se nedostane. Soubor s kodem hlavicku potrebuje vzdy.

Jen standardni knihovna. Rozbor je zamerne jednoduchy (regularni vyrazy, ne prekladac):
funkce a vztahy jsou "nejlepsi odhad" - staci pro orientaci, ne pro presnou analyzu.
Komponenta = @component z hlavicky; bez hlavicky prvnich --depth casti cesty (vychozi 2).
"""

import argparse
import json
import re
import subprocess
import sys
from pathlib import Path

import declarations
import trees

CODE_SUFFIXES = {".h", ".hpp", ".c", ".cc", ".cpp", ".mm", ".m", ".py", ".js", ".sh", ".ps1"}
DEFAULT_EXCLUDE = [
    "3rd-party", "vendor", "2refactor", ".git", ".venv", "logs", "node_modules",
    "__pycache__", "docs", "proposal-eye", "proposal-asset-models", ".claude",
]
# Barvy komponent: (vypln, obrys). Stridaji se podle poradi komponent.
PALETTE = [
    ("#dbeafe", "#2563eb"), ("#dcfce7", "#16a34a"), ("#fef3c7", "#d97706"), ("#fce7f3", "#db2777"),
    ("#ede9fe", "#7c3aed"), ("#cffafe", "#0891b2"), ("#ffe4e6", "#e11d48"), ("#ecfccb", "#65a30d"),
    ("#ffedd5", "#ea580c"), ("#e0e7ff", "#4f46e5"), ("#f1f5f9", "#475569"), ("#fae8ff", "#c026d3"),
]
MAX_FUNCTIONS_IN_NODE = 8
C_KEYWORDS = {"if", "for", "while", "switch", "return", "sizeof", "else", "catch", "do", "case", "defined", "alignof"}

# Uvozovky i lomene zavorky: hlavicky knihovny se vkladaji jako <ithaca/log/log.h>.
RE_C_INCLUDE = re.compile(r'^\s*#\s*include\s+["<]([^">]+)[">]')
RE_C_FUNCTION = re.compile(
    r"^\s{0,4}(?!#)(?:[\w:<>,\*&~\[\]]+\s+)+\*?&?((?:\w+::)*~?\w+)\s*\([^;{}]*\)\s*(?:const\s*)?(?:noexcept\s*)?(?:override\s*)?(?:=\s*0\s*)?[;{]?\s*$"
)
RE_C_TYPE = re.compile(r"^\s{0,4}(?:class|struct|enum(?:\s+class)?)\s+(\w+)\s*(?:final\s*)?(?::[^;]*)?\{?\s*$")
RE_PY_DEF = re.compile(r"^(\s{0,4})(def|class)\s+(\w+)")
RE_PY_IMPORT = re.compile(r"^\s*(?:from\s+([\w.]+)\s+import|import\s+([\w.]+))")
# Jmena za "from balicek import a, b as c" na temze radku: mohou to byt moduly balicku (balicek/a.py).
RE_PY_FROM_NAMES = re.compile(r"^\s*from\s+([\w.]+)\s+import\s+\(?([\w\s,]+)")
RE_JS_FUNCTION = re.compile(r"^(?:async\s+)?function\s+(\w+)|^const\s+(\w+)\s*=\s*(?:async\s*)?\(")
RE_SH_FUNCTION = re.compile(r"^(\w+)\s*\(\)\s*\{")
# Znacka musi byt na zacatku radku, nejvys za znakem komentare (odsazene ukazky v textu se nepocitaji).
RE_HEADER_TAG = re.compile(r"^(?://|#|/\*| ?\*)?\s?@(component|purpose|depends|thread)\s+(.*?)\s*(?:\*/)?\s*$")
HEADER_LINES = 40  # hlavicka musi byt v uvodu souboru


def parse_header(lines):
    """Precte standardizovanou hlavicku (@component, @purpose, @depends, @thread)."""
    header = {}
    for line in lines[:HEADER_LINES]:
        match = RE_HEADER_TAG.match(line)
        if match and match.group(1) not in header:
            header[match.group(1)] = match.group(2).strip()
    if "depends" in header:
        raw = header["depends"]
        header["depends"] = [] if raw in ("-", "") else [d.strip() for d in raw.split(",") if d.strip()]
    return header


def is_excluded(relative, exclude):
    """Soubor se vynecha, kdyz nektera cast cesty je v seznamu nebo zacina 'build'."""
    for part in relative.parts[:-1]:
        if part in exclude or part.startswith("build"):
            return True
    return False


def git_visible_files(root):
    """Soubory, ktere Git vidi (verzovane i nove, bez ignorovanych). None = neni repozitar nebo nic nevratil."""
    try:
        result = subprocess.run(
            ["git", "-C", str(root), "ls-files", "-co", "--exclude-standard"],
            capture_output=True, text=True, timeout=30,
        )
    except (OSError, subprocess.SubprocessError):
        return None
    if result.returncode != 0 or not result.stdout.strip():
        return None
    return [root / line for line in result.stdout.splitlines() if line]


def is_blank(path):
    """Soubor bez obsahu nebo jen s bilymi znaky (napr. prazdny __init__.py); necitelny soubor prazdny neni."""
    try:
        with open(path, "rb") as handle:
            while True:
                chunk = handle.read(65536)
                if not chunk:
                    return True
                if chunk.strip():
                    return False
    except OSError:
        return False


def scan_files(root, exclude, suffixes=CODE_SUFFIXES):
    """Zdrojove soubory pod root (relativni cesty); prazdne soubory se vynechaji, nenesou zadny kod."""
    files = []
    candidates = git_visible_files(root)
    if candidates is None:
        candidates = root.rglob("*")  # mimo Git (napr. stary zdroj ve 2refactor/)
    # Radi se podle textu cesty s lomitky: objekty Path se na Windows porovnavaji bez ohledu na
    # velikost pismen, na Linuxu s ohledem - mapa by pak na kazdem systemu vysla jinak.
    for path in sorted(candidates, key=lambda p: p.relative_to(root).as_posix()):
        if not path.is_file() or path.suffix.lower() not in suffixes:
            continue
        relative = path.relative_to(root)
        if is_excluded(relative, exclude) or is_blank(path):
            continue
        files.append(relative)
    return files


def component_of(relative, depth):
    parts = relative.parts[:-1][:depth]
    return "/".join(parts) if parts else "(koren)"


def first_comment(lines):
    """Prvni radek uvodniho komentare souboru = ucel souboru."""
    for line in lines[:15]:
        text = line.strip()
        if text.startswith("#!") or not text:
            continue
        for mark in ('"""', "'''", "//", "#", "/*", "*", "<#"):
            if text.startswith(mark):
                text = text[len(mark):].strip().rstrip('"').rstrip("*/").strip()
                break
        else:
            return ""
        if text and not text.startswith(("pragma", "include", "ifndef", "define")):
            return text[:120]
    return ""


def parse_file(root, relative):
    """Vrati (ucel, seznam funkci, seznam odkazu na jine soubory jako text, hlavicka)."""
    try:
        lines = (root / relative).read_text(encoding="utf-8", errors="replace").splitlines()
    except OSError:
        return "", [], [], {}
    suffix = relative.suffix.lower()
    functions, references = [], []
    for line in lines:
        if suffix in {".h", ".hpp", ".c", ".cc", ".cpp", ".mm", ".m"}:
            match = RE_C_INCLUDE.match(line)
            if match:
                # Vlozeni v lomenych zavorkach bez slozky (<time.h>, <vector>) je systemova
                # hlavicka, ne nas soubor stejneho jmena - do vazeb se nepocita.
                is_system = "<" in line.split("include", 1)[1] and "/" not in match.group(1)
                if not is_system:
                    references.append(match.group(1))
                continue
            match = RE_C_TYPE.match(line)
            if match:
                functions.append(match.group(1))
                continue
            match = RE_C_FUNCTION.match(line)
            if match and match.group(1).split("::")[-1] not in C_KEYWORDS:
                functions.append(match.group(1) + "()")
        elif suffix == ".py":
            match = RE_PY_DEF.match(line)
            if match and not match.group(3).startswith("__"):
                prefix = "  " if match.group(1) else ""
                functions.append(prefix + match.group(3) + ("()" if match.group(2) == "def" else ""))
            match = RE_PY_IMPORT.match(line)
            if match:
                references.append("py:" + (match.group(1) or match.group(2)))
            # "from balicek import modul": vazba vede na balicek/modul.py i tehdy, kdyz je __init__.py
            # balicku prazdny (prazdne soubory se do rozboru neberou).
            # Relativni import si tecky na zacatku nechava ("from . import a" -> "py:.a"); resi je resolver.
            match = RE_PY_FROM_NAMES.match(line)
            if match:
                package = match.group(1)
                for name in match.group(2).split(","):
                    name = name.split()[0] if name.split() else ""
                    if name.isidentifier():
                        joint = "" if not package or package.endswith(".") else "."
                        references.append("py:" + package + joint + name)
        elif suffix == ".js":
            match = RE_JS_FUNCTION.match(line)
            if match:
                functions.append((match.group(1) or match.group(2)) + "()")
        elif suffix == ".sh":
            match = RE_SH_FUNCTION.match(line)
            if match:
                functions.append(match.group(1) + "()")
            references.append("sh:" + line)
    unique = []
    for name in functions:
        if name not in unique:
            unique.append(name)
    header = parse_header(lines)
    return header.get("purpose") or first_comment(lines), unique, references, header


def shortest(matches):
    """Z vice shod nejkratsi cesta, pri shode delky abecedne; zadna shoda = None."""
    return sorted(matches, key=lambda f: (len(f.parts), f.as_posix()))[0] if matches else None


def resolve_python(source, name, by_posix):
    """Soubor importovaneho modulu Pythonu, nebo None.

    Relativni import (".a", "..b.c"): jen od slozky zdroje - kazda tecka navic = o slozku vys;
    cil je <slozka>/a/__init__.py (balicek ma prednost, jako v Pythonu) nebo <slozka>/a.py, jinde
    v repozitari se nehleda; vic tecek, nez kolik slozek je nad zdrojem v repu = zadny cil.
    Absolutni import ("a.b"): sourozenec a.py vedle zdroje ma prednost; jinak soubory, jejichz cesta
    je nebo konci na a/b.py ci a/b/__init__.py. Vic shod = nejkratsi cesta, pri shode delky abecedne
    (stejne pravidlo jako u #include) - vysledek nezavisi na poradi souboru.
    """
    if name.startswith("."):
        level = len(name) - len(name.lstrip("."))
        parts = source.parent.parts
        if level - 1 > len(parts):
            return None
        base = Path(*parts[:len(parts) - (level - 1)])
        rest = name[level:]
        module = (base / rest.replace(".", "/")).as_posix() if rest else None
        candidates = [module + "/__init__.py", module + ".py"] if module else [(base / "__init__.py").as_posix()]
        return next((by_posix[c] for c in candidates if c in by_posix), None)
    local = (source.parent / (name.split(".")[0] + ".py")).as_posix()
    if local in by_posix:
        return by_posix[local]
    module = name.replace(".", "/")
    candidates = [module + ".py", module + "/__init__.py"]
    matches = [f for posix, f in by_posix.items() if any(posix == c or posix.endswith("/" + c) for c in candidates)]
    return shortest(matches)


def resolve_references(files, parsed):
    """Prevede textove odkazy (include, import, zminka ve skriptu) na dvojice soubor -> soubor."""
    by_posix = {f.as_posix(): f for f in files}
    edges = set()
    for source in files:
        for reference in parsed[source][2]:
            target = None
            if reference.startswith("py:"):
                target = resolve_python(source, reference[3:], by_posix)
            elif reference.startswith("sh:"):
                # Cela cesta ma prednost pred pouhym jmenem souboru: "orchestrator/server.py" neni
                # odkaz na jiny soubor server.py jinde v repozitari.
                scripts = [(posix, f) for posix, f in by_posix.items() if f != source and f.suffix in {".py", ".sh"}]
                by_path = [f for posix, f in scripts if posix in reference]
                for f in by_path or [f for posix, f in scripts if f.name in reference]:
                    edges.add((source, f))
                continue
            else:
                local = (source.parent / reference).as_posix()
                if local in by_posix:
                    target = by_posix[local]
                else:
                    matches = [f for posix, f in by_posix.items() if posix == reference or posix.endswith("/" + reference)]
                    if len(matches) >= 1:
                        target = shortest(matches)
            if target is not None and target != source:
                edges.add((source, target))
    return sorted(edges, key=lambda edge: (edge[0].as_posix(), edge[1].as_posix()))


def node_id(text):
    return "n_" + re.sub(r"\W", "_", text)


def clean(text):
    """Text bezpecny pro popisek uzlu Mermaid."""
    return re.sub(r'["`<>{}|\[\]]', "", text).strip()


def class_defs(components):
    lines = []
    for index, _name in enumerate(components):
        fill, stroke = PALETTE[index % len(PALETTE)]
        lines.append(f"    classDef c{index} fill:{fill},stroke:{stroke},stroke-width:1px,color:#111827;")
    lines.append("    classDef outside fill:#f8fafc,stroke:#94a3b8,stroke-dasharray:4 3,color:#475569;")
    return lines


def render_overview(title, components, files_by_component, edges, component):
    counts = {}
    for source, target in edges:
        pair = (component[source], component[target])
        if pair[0] != pair[1]:
            counts[pair] = counts.get(pair, 0) + 1
    lines = ["flowchart LR"]
    for index, name in enumerate(components):
        lines.append(f'    {node_id(name)}["<b>{clean(name)}</b><br/>{len(files_by_component[name])} souboru"]:::c{index}')
    for (source, target), count in sorted(counts.items()):
        lines.append(f"    {node_id(source)} -->|{count}| {node_id(target)}")
    lines += class_defs(components)
    text = [f"# Mapa kódu – {title}: přehled komponent", ""]
    text.append("Šipka vede od komponenty, která používá, ke komponentě, kterou používá; číslo je počet vazeb mezi soubory.")
    text += ["", "```mermaid"] + lines + ["```", "", "| Komponenta | Souborů | Mapa |", "|---|---|---|"]
    for name in components:
        text.append(f"| `{name}` | {len(files_by_component[name])} | [{slug(name)}.md]({slug(name)}.md) |")
    return "\n".join(text) + "\n"


def slug(component):
    return re.sub(r"[^\w]+", "-", component).strip("-") or "koren"


def render_component(title, name, components, files_by_component, parsed, edges, component):
    own = files_by_component[name]
    own_set = set(own)
    related = [(s, t) for s, t in edges if s in own_set or t in own_set]
    outside = sorted({f for pair in related for f in pair if f not in own_set}, key=lambda f: f.as_posix())
    lines = ["flowchart LR"]
    lines.append(f'    subgraph {node_id("sg_" + name)}["{clean(name)}"]')
    for f in own:
        functions = [clean(x) for x in parsed[f][1]][:MAX_FUNCTIONS_IN_NODE]
        more = len(parsed[f][1]) - len(functions)
        label = f"<b>{clean(f.name)}</b>"
        if functions:
            label += "<br/>" + "<br/>".join(functions)
        if more > 0:
            label += f"<br/>… +{more}"
        lines.append(f'        {node_id(f.as_posix())}["{label}"]:::c{components.index(name)}')
    lines.append("    end")
    outside_by_component = {}
    for f in outside:
        outside_by_component.setdefault(component[f], []).append(f)
    for other, members in sorted(outside_by_component.items()):
        lines.append(f'    subgraph {node_id("sg_" + other)}["{clean(other)}"]')
        for f in members:
            css = f"c{components.index(other)}" if other in components else "outside"
            lines.append(f'        {node_id(f.as_posix())}["{clean(f.name)}"]:::{css}')
        lines.append("    end")
    for source, target in related:
        lines.append(f"    {node_id(source.as_posix())} --> {node_id(target.as_posix())}")
    lines += class_defs(components)

    text = [f"# Mapa kódu – {title}: `{name}`", ""]
    text.append("Uzel je soubor s výčtem funkcí a typů; šipka vede od souboru, který používá, k souboru, který používá.")
    text.append("Soubory jiných komponent jsou v čárkovaných rámečcích jen jménem.")
    text += ["", "```mermaid"] + lines + ["```", "", "| Soubor | Účel | Závisí na | Vlákno | Funkce a typy |", "|---|---|---|---|---|"]
    for f in own:
        purpose, functions, _refs, header = parsed[f]
        listed = ", ".join(f"`{clean(x)}`" for x in functions) or "–"
        depends = ", ".join(header.get("depends", [])) or "–"
        text.append(f"| `{f.as_posix()}` | {purpose.replace('|', '/') or '–'} | {depends} | {header.get('thread', '–')} | {listed} |")
    return "\n".join(text) + "\n"


def analyze(root, depth, exclude):
    """Spolecny rozbor pro generovani i lint: soubory, rozbor, vazby, komponenta kazdeho souboru."""
    files = scan_files(root, exclude)
    parsed = {f: parse_file(root, f) for f in files}
    edges = resolve_references(files, parsed)
    component = {f: parsed[f][3].get("component") or component_of(f, depth) for f in files}
    return files, parsed, edges, component


def lint(root, depth, exclude, layers):
    """Kontrola hlavicek a zavislosti. Vraci (chyby, varovani) jako seznamy textu."""
    files, parsed, edges, component = analyze(root, depth, exclude)
    known = set(component.values())
    errors, warnings = [], []
    used = {f: set() for f in files}
    for source, target in edges:
        if component[source] != component[target]:
            used[source].add(component[target])
    for f in files:
        header = parsed[f][3]
        missing = [tag for tag in ("component", "purpose", "depends") if tag not in header]
        if missing:
            errors.append(f"{f.as_posix()}: v hlavicce chybi @{', @'.join(missing)}")
            continue
        declared = set(header["depends"])
        for name in sorted(used[f] - declared):
            errors.append(f"{f.as_posix()}: pouziva komponentu '{name}', ale nema ji v @depends")
        for name in sorted(declared - used[f]):
            # Zavislost mimo strom (napr. 3rd-party) nejde overit, proto se nehlasi.
            if name in known:
                warnings.append(f"{f.as_posix()}: @depends uvadi '{name}', ale soubor ji nepouziva")
        allowed = layers.get(component[f]) if layers else None
        if layers and allowed is None:
            errors.append(f"{f.as_posix()}: komponenta '{component[f]}' neni v pravidlech vrstev (--layers)")
        if allowed is not None:
            for name in sorted((declared | used[f]) - set(allowed) - {component[f]}):
                errors.append(f"{f.as_posix()}: komponenta '{component[f]}' nesmi zaviset na '{name}' (pravidla vrstev)")
    return errors, warnings


def is_test(relative):
    return "tests" in relative.parts[:-1] or relative.name.startswith("test_")


def undocumented(root, exclude):
    """Verejna jmena bez popisu v hlavickach C/C++ a v Pythonu (testy se nepocitaji): {soubor: [jmena]}."""
    result = {}
    for relative in scan_files(root, exclude, ARCHITECTURE_SUFFIXES):
        suffix = relative.suffix.lower()
        if suffix not in {".h", ".hpp", ".py"} or is_test(relative):
            continue
        try:
            lines = (root / relative).read_text(encoding="utf-8", errors="replace").splitlines()
        except OSError:
            continue  # necitelny soubor hlasi uz lint hlavicek
        reader = declarations.python_types if suffix == ".py" else declarations.c_types
        names = []
        for item in reader(relative.as_posix(), lines) or []:
            free = item["kind"] in trees.FREE_KINDS
            prefix = "" if free else item["name"] + "."
            if not free and not item["responsibility"]:
                names.append(item["name"])
            names += [prefix + trees.method_name(m["signature"]) for m in item["methods"] if not m["purpose"]]
            names += [prefix + f["name"] for f in item["fields"] if not f["purpose"]]
        if names:
            result[relative.as_posix()] = list(dict.fromkeys(names))
    return result


def generate(root, title, depth, exclude):
    """Vrati slovnik jmeno souboru -> obsah (bez zapisu na disk)."""
    files, parsed, edges, component = analyze(root, depth, exclude)
    files_by_component = {}
    for f in files:
        files_by_component.setdefault(component[f], []).append(f)
    components = sorted(files_by_component)

    outputs = {"overview.md": render_overview(title, components, files_by_component, edges, component)}
    index = [{"name": "overview", "title": "Přehled komponent", "file": "overview.md"}]
    for name in components:
        filename = slug(name) + ".md"
        outputs[filename] = render_component(title, name, components, files_by_component, parsed, edges, component)
        index.append({"name": slug(name), "title": name, "file": filename})
    outputs["index.json"] = json.dumps({"title": title, "maps": index}, ensure_ascii=False, indent=2) + "\n"
    readme = [f"# Mapa kódu – {title}", "", "Generováno nástrojem `orchestrator/codemap.py` z `ithaca-lib`; ručně neupravovat.", ""]
    readme.append("Diagramy jsou v Mermaidu. Velké plátno s posunem a přiblížením nabízí orchestrátor (záložka Mapa kódu).")
    readme += ["", f"Souborů: {len(files)}, komponent: {len(components)}, vazeb: {len(edges)}.", ""]
    readme += [f"- [{item['title']}]({item['file']})" for item in index]
    outputs["README.md"] = "\n".join(readme) + "\n"
    return outputs


# --- Architektura z kodu (--emit-architecture): moduly, typy a verejne metody ---------------

ARCHITECTURE_SUFFIXES = CODE_SUFFIXES | {".kt", ".swift"}
RE_KOTLIN_TYPE = re.compile(r"^\s*(?:(?:public|internal|data|sealed|abstract|open|enum|annotation)\s+)*(class|interface|object)\s+(\w+)")
RE_KOTLIN_FUNCTION = re.compile(r"^\s*(?:(?:public|internal|override|suspend|open|inline|operator)\s+)*fun\s+(?:<[^>]*>\s*)?([\w.]+)\s*\(")
RE_SWIFT_TYPE = re.compile(r"^\s*(?:(?:public|open|internal|final)\s+)*(class|struct|protocol|enum|actor|extension)\s+(\w+)")
RE_SWIFT_FUNCTION = re.compile(r"^\s*(?:(?:public|open|internal|static|class|override|mutating|@\w+)\s+)*func\s+(\w+)")
PRIVATE_PREFIXES = ("private", "fileprivate", "protected")


def strip_line_comment(line):
    return line.split("//", 1)[0]


def scripted_types(relative, lines, type_pattern, function_pattern, kind_group=1, name_group=2):
    """Kotlin, Swift: posledni typ v souboru dostane nasledujici neprivatni funkce; volne funkce typ souboru."""
    types, current = [], None
    for line in lines:
        code = strip_line_comment(line)
        match = type_pattern.match(code)
        if match:
            current = {"name": match.group(name_group), "kind": match.group(kind_group), "file": relative,
                       "responsibility": "", "methods": []}
            types.append(current)
            continue
        function = function_pattern.match(code)
        if function and not code.strip().startswith(PRIVATE_PREFIXES):
            target = current if current is not None and code[:1].isspace() else None
            if target is None:
                target = next((t for t in types if t["kind"] == "file"), None)
                if target is None:
                    target = {"name": Path(relative).stem, "kind": "file", "file": relative, "responsibility": "", "methods": []}
                    types.append(target)
            target["methods"].append({"signature": " ".join(code.strip().rstrip("{").split())})
    return types


def layer_depths(layers):
    """Vrstva komponenty = delka nejdelsi cesty zavislosti v pravidlech vrstev (core = L0)."""
    depths = {}

    def depth(name, path=()):
        if name in depths:
            return depths[name]
        if name in path or name not in layers:
            return 0
        depths[name] = 1 + max((depth(d, path + (name,)) for d in layers[name]), default=-1)
        return depths[name]

    for name in layers:
        depth(name)
    return depths


def is_external(name):
    """Externi zavislost: '<knihovna>:<cast>' s neprazdnymi obema castmi (stejne pravidlo jako v portalu)."""
    library, colon, part = name.partition(":")
    return bool(colon and library and part)


def emit_architecture(root, depth, exclude, layers):
    """Architektura z kodu ve tvaru souboru architektury projektoveho webu (zdroj "code")."""
    files = scan_files(root, exclude, ARCHITECTURE_SUFFIXES)
    depths = layer_depths(layers)
    modules = {}
    for relative in files:
        try:
            lines = (root / relative).read_text(encoding="utf-8", errors="replace").splitlines()
        except OSError as exc:
            print(f"VAROVANI {relative.as_posix()}: nelze cist ({exc})", file=sys.stderr)
            continue
        header = parse_header(lines)
        name = header.get("component") or component_of(relative, depth)
        layer = f"L{depths[name]}" if name in depths else relative.parts[0] if len(relative.parts) > 1 else "(koren)"
        module = modules.setdefault(name, {"id": name, "layer": layer, "language": "", "responsibility": "",
                                           "depends_on": [], "section": "", "types": [], "tests": [], "paths": [],
                                           "files": [], "interfaces": []})
        if not module["responsibility"] and header.get("purpose"):
            module["responsibility"] = header["purpose"]
        module["depends_on"] += [d for d in header.get("depends", []) if d != name and d not in module["depends_on"]]
        folder = relative.parent.as_posix()
        if folder not in module["paths"]:
            module["paths"].append(folder)
        suffix = relative.suffix.lower()
        posix = relative.as_posix()
        module["files"].append({"path": posix, "purpose": header.get("purpose", "")})
        if not is_test(relative):  # testy maji znacky jen jako zkusebni data
            module["interfaces"] += declarations.interfaces(lines)
        if suffix in {".h", ".hpp"}:
            module["types"] += declarations.c_types(posix, lines)
        elif suffix == ".kt":
            module["types"] += scripted_types(posix, lines, RE_KOTLIN_TYPE, RE_KOTLIN_FUNCTION)
        elif suffix == ".swift":
            module["types"] += scripted_types(posix, lines, RE_SWIFT_TYPE, RE_SWIFT_FUNCTION)
        elif suffix == ".py":
            types = declarations.python_types(posix, lines)
            if types is None:
                print(f"VAROVANI {posix}: soubor nejde rozebrat (chyba syntaxe), jeho deklarace chybi", file=sys.stderr)
            module["types"] += types or []
        languages = {".h": "C++", ".hpp": "C++", ".cpp": "C++", ".cc": "C++", ".c": "C", ".kt": "Kotlin",
                     ".swift": "Swift", ".py": "Python", ".mm": "Objective-C++", ".m": "Objective-C"}
        language = languages.get(suffix)
        if language and language not in module["language"].split(", "):
            module["language"] = ", ".join(filter(None, [module["language"], language]))
    known = set(modules)
    for module in modules.values():
        # Externi zavislost ("knihovna:cast", napr. ithaca:core) zustava, i kdyz neni klicem mapy vrstev:
        # navrh ji uvadi take, takze jde navrh s kodem porovnat. Ostatni nezname jmeno se vynecha.
        module["depends_on"] = [d for d in module["depends_on"] if d in known or d in layers or is_external(d)]
    ordered = sorted(modules.values(), key=lambda m: (m["layer"], m["id"]))
    layer_names = sorted({m["layer"] for m in ordered}, key=lambda name: (not name.startswith("L"), len(name), name))
    return {"generated_by": "orchestrator/codemap.py --emit-architecture", "layers": layer_names, "modules": ordered}


def read_normalized(path):
    """Text souboru s konci radku LF (pracovni kopie na Windows muze mit CRLF)."""
    return path.read_bytes().decode("utf-8", errors="replace").replace("\r\n", "\n")


def stored_title(out):
    """Nadpis ulozene mapy (index.json), nebo None. Jmeno slozky s repozitarem se na kazdem stroji
    muze lisit; bez --title se proto drzi nadpis, se kterym byla mapa vytvorena."""
    try:
        title = json.loads(read_normalized(out / "index.json")).get("title")
    except (OSError, ValueError, AttributeError):
        return None
    return title if isinstance(title, str) and title else None


def stale_outputs(out, outputs):
    """Jmena souboru mapy, ktere chybi nebo se lisi od `outputs` (konce radku se nepocitaji), a soubory navic."""
    stale = [name for name, content in outputs.items()
             if not (out / name).is_file() or read_normalized(out / name) != content]
    extra = sorted(p.name for p in out.glob("*.md") if p.name not in outputs) if out.exists() else []
    return stale + extra


def main(argv=None):
    parser = argparse.ArgumentParser(description="Generator mapy kodu (Mermaid)")
    parser.add_argument("--root", default=".")
    parser.add_argument("--out", default=None, help="vystupni slozka (vychozi <root>/docs/code-map)")
    parser.add_argument("--title", default=None)
    parser.add_argument("--depth", type=int, default=2, help="kolik casti cesty tvori komponentu")
    parser.add_argument("--exclude", default=",".join(DEFAULT_EXCLUDE))
    parser.add_argument("--check", action="store_true", help="nezapisovat; skoncit 1, kdyz ulozena mapa neodpovida kodu")
    parser.add_argument("--lint", action="store_true", help="zkontrolovat hlavicky souboru a zavislosti; skoncit 1 pri chybe")
    parser.add_argument("--descriptions", action="store_true",
                        help="s --lint: vypsat po souborech verejna jmena bez popisu (jen varovani)")
    parser.add_argument("--layers", default=None, help="JSON: komponenta -> seznam povolenych zavislosti")
    parser.add_argument("--emit-architecture", default=None, metavar="SOUBOR",
                        help="zapsat architekturu z kodu (moduly, typy, verejne metody) jako JSON pro projektovy web")
    args = parser.parse_args(argv)

    root = Path(args.root).expanduser().resolve()
    out = Path(args.out).expanduser().resolve() if args.out else root / "docs" / "code-map"
    exclude = set(args.exclude.split(","))

    if args.emit_architecture:
        layers = json.loads(Path(args.layers).read_text(encoding="utf-8")) if args.layers else {}
        data = emit_architecture(root, args.depth, exclude, layers)
        target = Path(args.emit_architecture).expanduser()
        target.write_text(json.dumps(data, ensure_ascii=False, indent=1) + "\n", encoding="utf-8")
        methods = sum(len(t["methods"]) for m in data["modules"] for t in m["types"])
        print(f"Architektura z kodu: {len(data['modules'])} modulu, {methods} metod -> {target}")
        return

    if args.lint:
        layers = json.loads(Path(args.layers).read_text(encoding="utf-8")) if args.layers else {}
        errors, warnings = lint(root, args.depth, exclude, layers)
        missing = undocumented(root, exclude)
        total = sum(len(names) for names in missing.values())
        if args.descriptions:
            for path, names in sorted(missing.items()):
                shown = ", ".join(names[:5]) + (", …" if len(names) > 5 else "")
                warnings.append(f"{path}: {len(names)} verejnych jmen bez popisu ({shown})")
        elif total:
            print(f"Bez popisu: {total} verejnych jmen v {len(missing)} souborech (vypis: --lint --descriptions).", file=sys.stderr)
        for text in warnings:
            print("VAROVANI", text)
        for text in errors:
            print("CHYBA", text)
        print(f"Lint hlavicek a zavislosti: {len(errors)} chyb, {len(warnings)} varovani.")
        sys.exit(1 if errors else 0)

    outputs = generate(root, args.title or stored_title(out) or root.name, args.depth, exclude)

    if args.check:
        stale = stale_outputs(out, outputs)
        if stale:
            print("Mapa kodu je zastarala:", ", ".join(stale))
            print("Oprava: python3 orchestrator/codemap.py --root", root)
            sys.exit(1)
        print("Mapa kodu odpovida kodu.")
        return

    out.mkdir(parents=True, exist_ok=True)
    for old in out.glob("*.md"):
        if old.name not in outputs:
            old.unlink()  # mapa komponenty, ktera uz neexistuje
    for name, content in outputs.items():
        (out / name).write_text(content, encoding="utf-8", newline="\n")
    print(f"Mapa kodu zapsana do {out} ({len(outputs) - 2} diagramu).")


if __name__ == "__main__":
    main()
