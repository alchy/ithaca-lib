"""Verejne deklarace ze zdrojovych souboru i s popisem: typy, funkce, metody a datove polozky.

Popis stoji u veci, kterou popisuje: v C a C++ komentar tesne nad deklaraci (u polozky i za radkem),
v Pythonu docstring, jinak komentar nad deklaraci. Jmeno a parametry se ctou z kodu.

Rozbor C a C++ neni prekladac: rozumi jmennym prostorum, tridam, strukturam (i "typedef struct" v C),
volnym funkcim a deklaracim pres vic radku. Makra nerozviji a obe vetve #if cte jako bezny text.
Python se cte pres ast.

Vystup je seznam typu {name, kind, file, responsibility, methods: [{signature, purpose}], fields: [{name, purpose}]}.
Volne funkce souboru jsou typ se jmenem souboru (kind "file" v C a C++, "module" v Pythonu).

@component orchestrator
@purpose Cteni verejnych deklaraci a jejich popisu z C, C++ a Pythonu.
@depends -
"""

import ast
import re
from pathlib import Path

MAX_PURPOSE = 600

# ---------------------------------------------------------------------------- spolecne


def clean_comment(parts):
    """Radky komentare bez znacek; odstavec se spoji do jednoho radku, prazdny radek ho ukonci."""
    out = []
    for part in parts:
        text = re.sub(r"^\s*(///<?|//!<?|//|/\*\*<?|/\*!<?|/\*|\*/|\*|#:|#)\s?", "", part)
        text = re.sub(r"\s*\*/\s*$", "", text).strip()
        text = re.sub(r"^[@\\]brief\s+", "", text)
        if re.match(r"@(component|purpose|depends|thread)\b", text):
            return ""  # hlavicka souboru neni popis deklarace
        if text and not set(text) <= set("-=*_/#~"):
            out.append(text)
        elif out:
            break
    text = " ".join(out)
    return text if len(text) <= MAX_PURPOSE else text[:MAX_PURPOSE - 1] + "…"


def _file_type(types, relative, kind):
    """Typ, ktery drzi volne funkce souboru (vznikne az s prvni)."""
    for item in types:
        if item["kind"] == kind and item["file"] == relative and item.get("free"):
            return item
    item = _new_type(Path(relative).stem, kind, relative, "")
    item["free"] = True
    types.append(item)
    return item


def _new_type(name, kind, relative, responsibility):
    return {"name": name, "kind": kind, "file": relative, "responsibility": responsibility, "methods": [], "fields": []}


def _finish(types):
    for item in types:
        item.pop("free", None)
    return types


# Rozhrani ven: radek komentare nebo docstringu "@route GET /cesta - popis" nebo "@command jmeno [volby] - popis".
RE_INTERFACE = re.compile(r"""^\s*(?:///?!?<?|/\*+!?|\*|#|\"\"\"|''')?\s*@(route|command)\s+(.+?)\s*(?:\*/|\"\"\"|''')?\s*$""")


def interfaces(lines):
    """Rozhrani ven oznacena v komentarich; stejny zapis pro vsechny jazyky. Vraci [{kind, name, purpose}]."""
    out = []
    for line in lines:
        match = RE_INTERFACE.match(line)
        if match:
            parts = re.split(r"\s[-–]\s", match.group(2), maxsplit=1)
            name = " ".join(parts[0].split())
            out.append({"kind": match.group(1), "name": name, "purpose": parts[1].strip() if len(parts) > 1 else ""})
    return out


# ---------------------------------------------------------------------------- C a C++


def _split_code_and_comments(lines):
    """Kod bez komentaru a obsahu retezcu (radek po radku) a komentare kazdeho radku."""
    code, comments, in_block = [], [], False
    for line in lines:
        kept, note, i = [], [], 0
        while i < len(line):
            if in_block:
                end = line.find("*/", i)
                if end < 0:
                    note.append(line[i:])
                    break
                note.append(line[i:end])
                in_block, i = False, end + 2
                continue
            char = line[i]
            if line.startswith("//", i):
                note.append(line[i:])
                break
            if line.startswith("/*", i):
                in_block, i = True, i + 2
                continue
            if char == '"' or (char == "'" and not (i and line[i - 1].isalnum())):  # 1'000 neni retezec
                j = i + 1
                while j < len(line) and line[j] != char:
                    j += 2 if line[j] == "\\" else 1
                kept.append(char + char)
                i = j + 1
                continue
            kept.append(char)
            i += 1
        code.append("".join(kept))
        comments.append(" ".join(note).strip())
    # radky preprocesoru (i s pokracovanim) do deklaraci nepatri
    continued = False
    for index, text in enumerate(code):
        if continued or text.lstrip().startswith("#"):
            continued = lines[index].rstrip().endswith("\\")
            code[index] = ""
    return code, comments


def _comment_above(code, comments, line):
    index, parts = line - 1, []
    while index >= 0 and not code[index].strip() and comments[index]:
        parts.insert(0, comments[index])
        index -= 1
    return clean_comment(parts)


def _comment_after(code, comments, first, last):
    for index in dict.fromkeys((first, last)):
        if code[index].strip() and comments[index]:
            return clean_comment([comments[index]])
    return ""


def _strip_angles(text):
    """Obsah <...> pryc, aby zavorky a carky v sablonovych parametrech nematly."""
    previous = None
    while previous != text:
        previous, text = text, re.sub(r"<[^<>]*>", "", text)
    return text


def _normalize(statement):
    """Deklarace bez atributu, sablonove hlavicky a pristupovych navesti."""
    text = " ".join(statement.split())
    text = re.sub(r"\[\[.*?\]\]", "", text)
    text = re.sub(r"__(?:attribute__|declspec)\s*\(\((?:[^()]|\([^()]*\))*\)\)|__declspec\s*\([^()]*\)", "", text)
    while True:
        match = re.match(r"^\s*(public|protected|private|signals|Q_SIGNALS|public slots)\s*:(?!:)\s*", text)
        if not match:
            break
        text = text[match.end():]
    text = text.strip()
    while text.startswith("template"):
        depth, index = 0, text.find("<")
        if index < 0:
            break
        for position in range(index, len(text)):
            depth += {"<": 1, ">": -1}.get(text[position], 0)
            if depth == 0:
                text = text[position + 1:].strip()
                break
        else:
            break
    return text


def _access_of(statement, current):
    found = re.findall(r"\b(public|protected|private)\s*(?:slots\s*)?:(?!:)", statement)
    return found[-1] if found else current


CLASS_HEAD = re.compile(r"^(?:typedef\s+)?(class|struct|union)\b(?P<rest>[^()=]*)$")
ACCESS_LABEL = re.compile(r"\s*(?:(public|protected|private)(?:\s+(?:slots|Q_SLOTS))?|signals|Q_SIGNALS)\s*\Z")
NOT_A_FUNCTION = {"if", "for", "while", "switch", "return", "sizeof", "static_assert", "decltype", "alignas",
                  "alignof", "defined", "catch", "noexcept", "throw", "new", "delete"}


def _class_head(text):
    """(druh, jmeno) pro hlavicku tridy nebo struktury, jinak None. Jmeno muze byt prazdne (typedef struct)."""
    match = CLASS_HEAD.match(_strip_angles(text))
    if not match:
        return None
    rest = re.split(r"(?<!:):(?!:)", match.group("rest"))[0]
    words = [w for w in re.findall(r"[A-Za-z_][\w:]*", rest) if w not in ("final", "alignas")]
    return match.group(1), words[-1] if words else ""


def _function_name(text):
    """Jmeno funkce v deklaraci, nebo "" (pole, makro, operator, promenna)."""
    plain = _strip_angles(text)
    if "operator" in plain or re.match(r"^(using|typedef|friend|static_assert)\b", plain):
        return ""
    match = re.search(r"(~?[A-Za-z_]\w*(?:::~?\w+)*)\s*\(", plain)
    if not match or match.group(1) in NOT_A_FUNCTION or "=" in plain[:match.start()]:
        return ""
    if re.search(r"\(\s*\*", plain[match.start():match.end() + 3]):
        return ""  # ukazatel na funkci
    return match.group(1)


def _field_name(text):
    plain = _strip_angles(text)
    if re.match(r"^(class|struct|enum|union)\b[^=\[]*$", plain) and len(plain.split()) < 3:
        return ""  # dopredna deklarace
    if re.match(r"^(using|typedef|friend|static_assert)\b", plain) or re.search(r"\boperator\b", plain):
        return ""
    pointer = re.search(r"\(\s*\*\s*(\w+)\s*\)\s*\(", plain)
    if pointer:
        return pointer.group(1)
    if "(" in plain.split("=")[0].split("{")[0]:
        return ""
    head = re.split(r"=|\{|\[|(?<!:):(?!:)", plain)[0]
    words = re.findall(r"[A-Za-z_]\w*", head)
    return words[-1] if len(words) >= 2 else ""


def _signature(text):
    text = re.sub(r"\)\s*(noexcept)?\s*:(?!:).*$", lambda m: ")" + (" noexcept" if m.group(1) else ""), text)
    return re.sub(r"\(\s+", "(", re.sub(r"\s+\)", ")", text)).strip()


def c_types(relative, lines):
    """Typy a volne funkce hlavickoveho souboru C nebo C++."""
    code, comments = _split_code_and_comments(lines)
    text = "\n".join(code)
    types, scopes = [], []  # scopes: {"kind": "ns"} nebo {"kind": "class", "type", "access", "public"}
    anonymous = None        # prave zavrena "typedef struct {", ktera ceka na jmeno
    start, line, parens, i = 0, 0, 0, 0
    start_line = None

    def visible():
        return all(s["kind"] == "ns" or s["public"] for s in scopes)

    def current():
        return scopes[-1] if scopes and scopes[-1]["kind"] == "class" else None

    def purpose(first, last):
        return _comment_above(code, comments, first) or _comment_after(code, comments, first, last)

    def add_function(statement, first, last):
        name = _function_name(statement)
        if not name or re.search(r"=\s*delete\s*$", statement):
            return
        owner = current()
        if owner is None:
            # volna funkce potrebuje navratovy typ pred jmenem; samotne JMENO(...) je makro
            if "::" in name or not re.match(r"^.*[\w>\*&\]]\s*\**&?\s*\b" + re.escape(name) + r"\s*\(", _strip_angles(statement)):
                return
            target = _file_type(types, relative, "file")
        else:
            if owner["access"] != "public":
                return
            target = owner["type"]
        target["methods"].append({"signature": _signature(statement), "purpose": purpose(first, last)})

    def add_field(statement, first, last):
        owner = current()
        if owner is None or owner["access"] != "public" or not owner["public"]:
            return
        name = _field_name(statement)
        if name:
            note = _comment_after(code, comments, last, first) or _comment_above(code, comments, first)
            owner["type"]["fields"].append({"name": name, "purpose": note})

    def closing_brace(position):
        depth = 0
        for index in range(position, len(text)):
            depth += {"{": 1, "}": -1}.get(text[index], 0)
            if depth == 0:
                return index
        return len(text) - 1

    chunks = []  # kusy rozpracovaneho prikazu pred preskocenymi slozenymi zavorkami
    while i < len(text):
        char = text[i]
        if start_line is None and not char.isspace() and char not in ";{}":
            start_line = line
        if char == "\n":
            line += 1
        elif char == "(":
            parens += 1
        elif char == ")":
            parens -= 1
        elif (char == ":" and not chunks and text[i - 1:i] != ":" and text[i + 1:i + 2] != ":"
              and (label := ACCESS_LABEL.match(text, start, i))):
            # "public:" neni soucast deklarace: popis dalsi veci stoji az za nim
            if current() is not None and label.group(1):
                current()["access"] = label.group(1)
            start, start_line = i + 1, None
        elif char in "{};" and parens <= 0:
            raw = " ".join(chunks + [text[start:i]])
            statement = _normalize(raw)
            first, last = line if start_line is None else start_line, line
            owner = current()
            if owner is not None:
                owner["access"] = _access_of(raw, owner["access"])
            if char == "{":
                head = _class_head(statement)
                if re.match(r"^(inline\s+)?namespace\b|^extern\s*\"\"\s*$", statement):
                    scopes.append({"kind": "ns"})
                elif head:
                    kind, name = head
                    entry = _new_type(name, kind, relative, _comment_above(code, comments, first))
                    public = visible() and (owner is None or owner["access"] == "public")
                    if public:
                        types.append(entry)
                    scopes.append({"kind": "class", "type": entry, "public": public,
                                   "access": "private" if kind == "class" else "public"})
                elif re.search(r"\)\s*(noexcept(\([^()]*\))?\s*)?:(?!:)", statement) and re.search(r"[\w>]\s*$", statement):
                    end = closing_brace(i)  # inicializator clenu v konstruktoru: deklarace pokracuje
                    chunks = [raw]
                    line += text.count("\n", i, end + 1)
                    i = start = end + 1
                    continue
                elif ((_function_name(statement) or re.search(r"\boperator\b.*\(", statement))
                      and not re.match(r"^(enum|typedef\s+enum)\b", statement)):
                    add_function(statement, first, last)  # telo funkce se preskoci
                    end = closing_brace(i)
                    line += text.count("\n", i, end + 1)
                    i, start, chunks, start_line = end + 1, end + 1, [], None
                    continue
                else:  # enum, inicializator: soucast prikazu
                    end = closing_brace(i)
                    chunks = [raw]
                    line += text.count("\n", i, end + 1)
                    i = start = end + 1
                    continue
            elif char == ";":
                if anonymous is not None:
                    words = re.findall(r"[A-Za-z_]\w*", statement)
                    if words:
                        anonymous["name"] = words[0]
                    anonymous = None
                elif statement and not _class_head(statement):
                    if _function_name(statement):
                        add_function(statement, first, last)
                    else:
                        add_field(statement, first, last)
            elif char == "}" and scopes:
                closed = scopes.pop()
                if closed["kind"] == "class" and not closed["type"]["name"]:
                    anonymous = closed["type"]
            start, chunks, start_line = i + 1, [], None
        i += 1
    return _finish([t for t in types if t["name"]])


# ---------------------------------------------------------------------------- Python


def _python_note(node, lines):
    """Docstring, jinak komentar nad deklaraci (nad dekoratory)."""
    doc = ast.get_docstring(node) if isinstance(node, (ast.FunctionDef, ast.AsyncFunctionDef, ast.ClassDef)) else None
    if doc:
        return clean_comment_text(doc)
    first = min([node.lineno] + [d.lineno for d in getattr(node, "decorator_list", [])]) - 1
    index, parts = first - 1, []
    while index >= 0 and lines[index].strip().startswith("#"):
        parts.insert(0, lines[index].strip())
        index -= 1
    return clean_comment(parts)


def clean_comment_text(doc):
    """Prvni odstavec docstringu."""
    text = " ".join(doc.strip().split("\n\n")[0].split())
    return text if len(text) <= MAX_PURPOSE else text[:MAX_PURPOSE - 1] + "…"


def _python_signature(node, lines):
    parts, depth = [], 0
    for raw in lines[node.lineno - 1:node.end_lineno]:
        line = raw.split("#", 1)[0].strip()
        parts.append(line)
        depth += line.count("(") + line.count("[") - line.count(")") - line.count("]")
        if depth <= 0 and line.endswith(":"):
            break
    text = " ".join(parts)
    head = text if depth <= 0 and text.endswith(":") else parts[0]
    return re.sub(r"\(\s+", "(", re.sub(r",?\s+\)", ")", head.rstrip(":"))).strip()


def _top_level(body):
    """Prikazy modulu vcetne tech ve vetvich if a try."""
    for node in body:
        if isinstance(node, ast.If):
            yield from _top_level(node.body + node.orelse)
        elif isinstance(node, ast.Try):
            yield from _top_level(node.body + node.orelse)
        else:
            yield node


def python_types(relative, lines):
    """Python: tridy s verejnymi metodami a polozkami, volne verejne funkce jako typ souboru.

    Vraci None, kdyz soubor nejde rozebrat (chyba syntaxe).
    """
    try:
        tree = ast.parse("\n".join(lines))
    except (SyntaxError, ValueError, RecursionError):
        return None
    functions = (ast.FunctionDef, ast.AsyncFunctionDef)
    types = []
    for node in _top_level(tree.body):
        if isinstance(node, ast.ClassDef) and not node.name.startswith("_"):
            entry = _new_type(node.name, "class", relative, _python_note(node, lines))
            types.append(entry)
            for item in node.body:
                if isinstance(item, functions) and not item.name.startswith("_"):
                    entry["methods"].append({"signature": _python_signature(item, lines), "purpose": _python_note(item, lines)})
                elif isinstance(item, ast.AnnAssign) and isinstance(item.target, ast.Name) and not item.target.id.startswith("_"):
                    trailing = lines[item.lineno - 1].partition("#")[2]
                    note = clean_comment([trailing]) if trailing else _python_note(item, lines)
                    entry["fields"].append({"name": item.target.id, "purpose": note})
        elif isinstance(node, functions) and not node.name.startswith("_"):
            _file_type(types, relative, "module")["methods"].append(
                {"signature": _python_signature(node, lines), "purpose": _python_note(node, lines)})
    return _finish(types)
