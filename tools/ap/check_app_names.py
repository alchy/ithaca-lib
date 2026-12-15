"""Kontrola: knihovna nezna jmena aplikaci nad protokolem ap.

@component tools
@purpose Projde src/ a include/ knihovny a skonci chybou, kdyz najde jmeno aplikace (apssh, apchat); jmena aplikaci voli aplikace samy (slozka profilu, aplikace relaci, katalog udalosti).
@depends -

Pouziti (z korene ithaca-lib, staci standardni knihovna Pythonu):
    python tools/ap/check_app_names.py      vypise nalezy; kod 1, kdyz nejaky je
Hlida ho test test_ap_no_app_names.
"""

import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
NAMES = re.compile(r"apssh|apchat", re.IGNORECASE)
SUFFIXES = {".h", ".hpp", ".c", ".cpp", ".inc", ".txt", ".cmake", ".py", ".js", ".html", ".css", ".json"}


def main() -> int:
    found = []
    for folder in ("src", "include"):
        for path in sorted((ROOT / folder).rglob("*")):
            if not path.is_file() or path.suffix not in SUFFIXES:
                continue
            for number, line in enumerate(path.read_text(encoding="utf-8", errors="replace").splitlines(), 1):
                if NAMES.search(line):
                    found.append("%s:%d: %s" % (path.relative_to(ROOT).as_posix(), number, line.strip()))
    for line in found:
        print(line)
    if found:
        print("CHYBA: knihovna nesmi znat jmena aplikaci (%d nalezu)" % len(found))
        return 1
    print("ok: zadne jmeno aplikace v src/ ani include/")
    return 0


if __name__ == "__main__":
    sys.exit(main())
