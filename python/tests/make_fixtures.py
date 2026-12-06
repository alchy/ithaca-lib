"""Generator spolecnych testovacich souboru zapsanych Pythonem.

@component artifact-python-tests
@purpose Prikazova radka: zapise sadu fixtures do slozky, nebo overi, ze slozka odpovida tomu, co modul zapise dnes.
@depends -

    python python/tests/make_fixtures.py tests/fixtures/artifact/python            # prepise sadu
    python python/tests/make_fixtures.py tests/fixtures/artifact/python --check    # jen porovna (kod 1 pri rozdilu)

Spoustej interpretem s balicky msgpack a numpy (python/requirements.txt).
"""
from __future__ import annotations

import argparse
import filecmp
import os
import shutil
import sys
import tempfile

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import fixture_set  # noqa: E402


def differences(left: str, right: str) -> list:
    """Jmena souboru, ktera se mezi dvema slozkami lisi nebo v jedne chybi."""
    names = sorted(set(os.listdir(left)) | set(os.listdir(right)))
    out = []
    for name in names:
        a, b = os.path.join(left, name), os.path.join(right, name)
        if not (os.path.isfile(a) and os.path.isfile(b) and filecmp.cmp(a, b, shallow=False)):
            out.append(name)
    return out


def main() -> int:
    parser = argparse.ArgumentParser(description="Write or check the Python-written artifact fixtures.")
    parser.add_argument("folder", help="target folder, e.g. tests/fixtures/artifact/python")
    parser.add_argument("--check", action="store_true", help="write nothing; exit 1 when the folder differs")
    args = parser.parse_args()

    if args.check:
        with tempfile.TemporaryDirectory(prefix="ithaca-fixtures-") as scratch:
            fresh = os.path.join(scratch, "set")
            fixture_set.generate(fresh)
            changed = differences(fresh, args.folder)
        if changed:
            print("fixtures differ: " + ", ".join(changed))
            return 1
        print("fixtures are up to date")
        return 0

    # Sada se zapisuje do prazdne slozky (stare soubory by zmenily cisla revizi).
    if os.path.isdir(args.folder):
        shutil.rmtree(args.folder)
    fixture_set.generate(args.folder)
    print("written %d files to %s" % (len(os.listdir(args.folder)), args.folder))
    return 0


if __name__ == "__main__":
    sys.exit(main())
