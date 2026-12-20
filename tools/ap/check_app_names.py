"""Kontrola: verejna knihovna a jeji dokumentace neobsahuji proprietarni jmena aplikaci ani odkazy.

@component tools
@purpose Projde src/, include/, python/, docs/ a README.md a skonci chybou, kdyz najde proprietarni jmeno aplikace nebo odkaz na soukromy repozitar.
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
FORBIDDEN = re.compile(
    r"|".join(("ap" + "ssh", "ap" + "chat", r"github\.com/alchy")),
    re.IGNORECASE,
)
SUFFIXES = {".h", ".hpp", ".c", ".cpp", ".inc", ".txt", ".cmake", ".py", ".js", ".html", ".css", ".json", ".md", ".cddl"}
EXCLUDED_DIRS = {"__pycache__", ".git"}


def _scan_file(path: Path, found: list) -> None:
    if not path.is_file() or path.suffix not in SUFFIXES:
        return
    for number, line in enumerate(path.read_text(encoding="utf-8", errors="replace").splitlines(), 1):
        if FORBIDDEN.search(line):
            found.append("%s:%d: %s" % (path.relative_to(ROOT).as_posix(), number, line.strip()))


def main() -> int:
    found = []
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
