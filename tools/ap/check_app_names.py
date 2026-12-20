"""Kontrola: verejna knihovna a jeji dokumentace neobsahuji proprietarni jmena aplikaci ani odkazy.

@component tools
@purpose Projde src/, include/, python/, docs/ a README.md a skonci chybou, kdyz najde proprietarni jmeno aplikace (i zapsane jako pole znaku) nebo odkaz na soukromy repozitar.
@depends -

Pouziti (z korene ithaca-lib, staci standardni knihovna Pythonu):
    python3 tools/ap/check_app_names.py     vypise nalezy; kod 1, kdyz nejaky je
Hlida ho test test_ap_no_app_names.
"""

import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
# Slozeno bez primych literalu, aby skript byl sam aplikacne neutralni.
FORBIDDEN_WORDS = ("ap" + "ssh", "ap" + "chat")
FORBIDDEN = re.compile(
    r"|".join((*FORBIDDEN_WORDS, r"github\.com/alchy")),
    re.IGNORECASE,
)


def _build_char_array_pattern(words: tuple[str, ...]) -> re.Pattern:
    """Zachyti i znakova pole typu {'a', 'p', ...} nebo "a", "p", ... (i pres vice radku)."""
    sep = r"""['"]\s*,\s*['"]"""
    parts = [r"""['"]""" + sep.join(re.escape(ch) for ch in word) + r"""['"]""" for word in words]
    return re.compile("|".join(parts), re.IGNORECASE | re.DOTALL)


FORBIDDEN_CHAR_ARRAY = _build_char_array_pattern(FORBIDDEN_WORDS)
SUFFIXES = {".h", ".hpp", ".c", ".cpp", ".inc", ".txt", ".cmake", ".py", ".js", ".html", ".css", ".json", ".md", ".cddl"}
EXCLUDED_DIRS = {"__pycache__", ".git"}


def scan_text(rel_path: str, text: str, found: list[str]) -> None:
    lines = text.splitlines()
    matched_lines = set()
    for number, line in enumerate(lines, 1):
        if FORBIDDEN.search(line):
            found.append("%s:%d: %s" % (rel_path, number, line.strip()))
            matched_lines.add(number)
    for match in FORBIDDEN_CHAR_ARRAY.finditer(text):
        number = text.count("\n", 0, match.start()) + 1
        if number not in matched_lines:
            snippet = " ".join(match.group(0).split())
            found.append("%s:%d: [char-array] %s" % (rel_path, number, snippet))
            matched_lines.add(number)


def _scan_file(path: Path, found: list[str]) -> None:
    if not path.is_file() or path.suffix not in SUFFIXES:
        return
    text = path.read_text(encoding="utf-8", errors="replace")
    scan_text(path.relative_to(ROOT).as_posix(), text, found)


def _self_test() -> bool:
    sample_a = "const char k[] = {'" + "', '".join(FORBIDDEN_WORDS[0]) + "'};"
    sample_b = 'const char* p[] = {"' + '",\n  "'.join(FORBIDDEN_WORDS[1].upper()) + '"};'
    hits_a: list[str] = []
    hits_b: list[str] = []
    scan_text("self_test.cpp", sample_a, hits_a)
    scan_text("self_test.cpp", sample_b, hits_b)
    return len(hits_a) == 1 and len(hits_b) == 1


def main() -> int:
    if not _self_test():
        print("CHYBA: vnitrni kontrola detektoru znakovych poli selhala")
        return 1
    found: list[str] = []
    for folder in ("src", "include", "python", "docs"):
        base = ROOT / folder
        if not base.is_dir():
            continue
        for path in sorted(base.rglob("*")):
            if any(part in EXCLUDED_DIRS for part in path.parts):
                continue
            _scan_file(path, found)
    for single in ("README.md", "3rd-party/VERSIONS.md"):
        _scan_file(ROOT / single, found)
    for line in found:
        print(line)
    if found:
        print("CHYBA: verejna knihovna nesmi obsahovat proprietarni jmena aplikaci ani odkazy (%d nalezu)" % len(found))
        return 1
    print("PASS: zadne jmeno aplikace ani soukromy odkaz v src/, include/, python/, docs/ a README.md")
    return 0


if __name__ == "__main__":
    sys.exit(main())
