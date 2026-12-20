"""Kontrola prikladu v dokumentaci: bloky ```cpp a ```c se prelozi (-fsyntax-only), ```python projde py_compile.

@component tools
@purpose Test prikladu kodu v docs/ (preklad C/C++ bez linkovani, syntaxe Pythonu).
@depends -

Kazdy blok se zkusi prelozit:
  1. tak, jak je (kompletni soubor s #include a funkcemi);
  2. jako uryvek: radky preprocesoru, `using` a aliasy jmennych prostoru jdou nahoru, zbytek do tela
     funkce `void doc_example()` (uryvky typu "volani v aplikaci").
Pred kazdy blok se vlozi bezne hlavicky standardni knihovny.

Rizeni z dokumentace (HTML komentar tesne pred blokem, v nahledu neni videt):
    <!-- doc-check: skip - duvod -->       blok se nekontroluje (vypis podpisu, pseudokod)
    <!-- doc-check
    std::vector<uint8_t> message;          radky uvnitr = deklarace, ktere uryvek predpoklada
    -->                                    (dodava aplikace); vlozi se pred blok

Pouziti:
    python3 tools/doc_examples.py --root . --cxx c++ --cc cc [-j N] docs/api docs/ap
Navratovy kod 0 = vse proslo; jinak vypis bloku, ktere neprosly (soubor:radek a chyba prekladace).
"""

from __future__ import annotations

import argparse
import ast
import os
import re
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor
from dataclasses import dataclass, field
from pathlib import Path

FENCE = re.compile(r"^(\s*)```([A-Za-z+]*)\s*(.*)$")
LANGS = {"cpp": "cpp", "c++": "cpp", "c": "c", "python": "python", "py": "python"}

CPP_PRELUDE = """#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <functional>
#include <initializer_list>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>
"""
C_PRELUDE = """#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
"""


@dataclass
class Block:
    path: Path
    line: int            # radek otviraciho ``` (od 1)
    lang: str
    code: str
    skip: bool = False
    stubs: list[str] = field(default_factory=list)


def _directive(lines: list[str], fence_index: int) -> tuple[bool, list[str]]:
    """Najde <!-- doc-check ... --> tesne pred blokem (mezi nim a blokem smi byt jen prazdne radky)."""
    i = fence_index - 1
    while i >= 0 and not lines[i].strip():
        i -= 1
    if i < 0 or not lines[i].strip().endswith("-->"):
        return False, []
    end = i
    while i >= 0 and "<!--" not in lines[i]:
        i -= 1
    if i < 0:
        return False, []
    text = "\n".join(lines[i:end + 1]).strip()
    if not text.startswith("<!-- doc-check"):
        return False, []
    body = text[len("<!-- doc-check"):-len("-->")]
    if body.lstrip().startswith(":"):
        head = body.lstrip()[1:].strip()
        return head.startswith("skip"), []
    stubs = [line for line in body.splitlines() if line.strip()]
    return False, stubs


def extract(path: Path) -> list[Block]:
    """Bloky kodu jednoho souboru Markdown (jen zname jazyky)."""
    lines = path.read_text(encoding="utf-8").splitlines()
    blocks: list[Block] = []
    i = 0
    while i < len(lines):
        match = FENCE.match(lines[i])
        if not match:
            i += 1
            continue
        indent, lang, _ = match.groups()
        start = i
        i += 1
        body: list[str] = []
        while i < len(lines) and not lines[i].strip().startswith("```"):
            line = lines[i]
            body.append(line[len(indent):] if line.startswith(indent) else line.lstrip())
            i += 1
        i += 1
        kind = LANGS.get(lang.lower())
        if kind is None:
            continue
        skip, stubs = _directive(lines, start)
        blocks.append(Block(path, start + 1, kind, "\n".join(body) + "\n", skip, stubs))
    return blocks


def _split_snippet(code: str) -> tuple[str, str]:
    """Uryvek -> (hlavicka souboru, telo funkce)."""
    head: list[str] = []
    body: list[str] = []
    for line in code.splitlines():
        stripped = line.strip()
        if stripped.startswith("#") or re.match(r"^(using\s+namespace\s|namespace\s+\w+\s*=)", stripped):
            head.append(line)
        else:
            body.append(line)
    return "\n".join(head) + "\n", "\n".join(body) + "\n"


def _compile(compiler: str, lang: str, source: str, include_dirs: list[Path]) -> str | None:
    """None = prelozeno, jinak prvni radky chyb."""
    args = [compiler, "-fsyntax-only", "-w"]
    args += ["-x", "c++", "-std=c++20"] if lang == "cpp" else ["-x", "c", "-std=c11"]
    for directory in include_dirs:
        args += ["-I", str(directory)]
    args.append("-")
    result = subprocess.run(args, input=source, capture_output=True, text=True, check=False)
    if result.returncode == 0:
        return None
    errors = [line for line in result.stderr.splitlines() if "error" in line]
    return "\n".join(errors[:4]) or result.stderr[:400]


def check_block(block: Block, cxx: str, cc: str, include_dirs: list[Path]) -> str | None:
    """None = blok v poradku (nebo preskocen), jinak text chyby."""
    if block.skip:
        return None
    if block.lang == "python":
        try:
            ast.parse("\n".join(block.stubs) + "\n" + block.code, filename=str(block.path))
        except SyntaxError as error:
            return f"SyntaxError: {error.msg} (radek bloku {error.lineno})"
        return None
    compiler = cxx if block.lang == "cpp" else cc
    prelude = CPP_PRELUDE if block.lang == "cpp" else C_PRELUDE
    stubs = "\n".join(block.stubs) + "\n"
    head, body = _split_snippet(block.code)
    # 1. kompletni soubor: vlastni #include bloku maji prednost (napr. #define pred <string.h>),
    #    deklarace z doc-check az za nimi
    own_includes = "#include" in block.code
    whole = _compile(compiler, block.lang, ("" if own_includes else prelude) + head + stubs + body, include_dirs)
    if whole is None:
        return None
    # 2. uryvek v tele funkce; uryvek muze koncit `return;` i `return hodnota;` (chyba volajiciho),
    #    proto dva obaly: void a typ, ktery prijme libovolnou hodnotu
    wrapped = ""
    for opening in _wrappers(block.lang):
        wrapped = _compile(compiler, block.lang, prelude + head + stubs + opening + body + "}\n", include_dirs)
        if wrapped is None:
            return None
    # 3. smiseny blok: deklarace (funkce, typy) nahore, pak prikazy -> zkusi se hranice mezi nimi
    lines = block.code.splitlines()
    for cut in _top_level_cuts(lines):
        top_head, top = _split_snippet("\n".join(lines[:cut]))
        rest = "\n".join(lines[cut:])
        for opening in _wrappers(block.lang):
            source = prelude + top_head + stubs + top + opening + rest + "\n}\n"
            if _compile(compiler, block.lang, source, include_dirs) is None:
                return None
    return "jako soubor:\n" + whole + "\njako uryvek:\n" + wrapped


def _wrappers(lang: str) -> list[str]:
    """Zacatky obalove funkce uryvku."""
    if lang == "cpp":
        return ["void doc_example() {\n",
                "struct DocAnyReturn { DocAnyReturn() = default; template <class T> DocAnyReturn(T&&) {} };\n"
                "DocAnyReturn doc_example() {\n"]
    return ["void doc_example(void) {\n", "int doc_example(void) {\n"]


def _top_level_cuts(lines: list[str]) -> list[int]:
    """Mozne hranice deklarace/prikazy: radek ve sloupci 0 po radku, ktery konci deklaraci na urovni souboru."""
    cuts: list[int] = []
    depth = 0
    for index, line in enumerate(lines):
        if depth == 0 and index > 0 and line[:1] not in ("", " ", "\t", "}", "#"):
            cuts.append(index)
        depth += line.count("{") - line.count("}")
    return cuts


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--root", default=".", help="koren repozitare (include/ se pridava do -I)")
    parser.add_argument("--cxx", default="c++")
    parser.add_argument("--cc", default="cc")
    parser.add_argument("-I", dest="include", action="append", default=[], help="dalsi adresar hlavicek")
    parser.add_argument("-j", "--jobs", type=int, default=os.cpu_count() or 1, help="paralelnich prekladu")
    parser.add_argument("paths", nargs="+", help="adresare nebo soubory .md")
    options = parser.parse_args(argv)
    root = Path(options.root).resolve()
    include_dirs = [root / "include"] + [Path(path) for path in options.include]
    include_dirs += [d for d in (root / "3rd-party" / "nlohmann_json", root / "3rd-party" / "doctest") if d.is_dir()]
    files: list[Path] = []
    for item in options.paths:
        path = (root / item) if not Path(item).is_absolute() else Path(item)
        files += sorted(path.rglob("*.md")) if path.is_dir() else [path]
    blocks = [block for path in files for block in extract(path)]
    skipped = sum(1 for block in blocks if block.skip)
    checked = [block for block in blocks if not block.skip]
    # Kazdy blok je samostatny proces prekladace -> paralelne (poradi vypisu zustava podle souboru).
    with ThreadPoolExecutor(max_workers=max(1, options.jobs)) as pool:
        errors = list(pool.map(lambda block: check_block(block, options.cxx, options.cc, include_dirs), checked))
    failures = [f"{block.path.relative_to(root)}:{block.line} [{block.lang}]\n{error}\n"
                for block, error in zip(checked, errors) if error is not None]
    for failure in failures:
        print(failure)
    print(f"Priklady v dokumentaci: {len(checked)} kontrolovano, {skipped} preskoceno, {len(failures)} chyb.")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
