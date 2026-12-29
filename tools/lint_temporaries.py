"""Lint: an iterator range built from two separate calls of the same accessor.

@component tools
@purpose Find `x.f().begin(), x.f().end()` (and std::begin/end, c/r variants) where f() returns by value.
@depends -

`std::vector<uint8_t> id(s.pairing().begin(), s.pairing().end())` takes begin() and end() of two
different temporaries when pairing() returns a value; the range is undefined behaviour (MSVC Debug
reports "iterators incompatible", optimised builds read past the copy). The lint reports every such
range whose accessor is not known to return a reference (ALLOWED_ACCESSORS). Covered forms: calls with
arguments (up to two nested levels), chained calls (`.` and `->`), `std::begin(e), std::end(e)`, the
c/r/cr variants with the matching end, and whitespace around `.`, `->`, `::` and `,`. Fix: keep one copy,
`const auto value = x.f();`, and build the range from it.

Usage:
    python3 tools/lint_temporaries.py --root . src include tests
Exit code 0 = clean, 1 = findings (one line each: path:line: text).
"""

import argparse
import re
import sys
from pathlib import Path

# Accessors whose two calls give iterators into the same storage: references (Result::value,
# CborValue::asBytes, Json::at) and views of a member (WeightStorePort::configJson returns a string_view,
# SecretBytes::view a ByteView).
ALLOWED_ACCESSORS = {"value", "asBytes", "at", "configJson", "view"}
SUFFIXES = {".cpp", ".cc", ".h", ".hpp"}

# One argument list, nested at most two levels: (a), (f(b)), (g(h(c))).
_ARGS = r"\((?:[^()]|\((?:[^()]|\([^()]*\))*\))*\)"
# Expression ending in a call: segments `name` / `name(args)` / `ns::name`, joined by `.` or `->`
# (spaces allowed around the operators); the last segment is a call.
_NAME = r"[A-Za-z_][A-Za-z0-9_]*(?:\s*::\s*[A-Za-z_][A-Za-z0-9_]*)*"
_CALL_EXPR = rf"(?:{_NAME}\s*(?:{_ARGS})?\s*(?:\.|->)\s*)*{_NAME}\s*{_ARGS}"
# Form 1: e.begin(), e.end() (also cbegin/rbegin/crbegin with the matching end).
MEMBER_RANGE = re.compile(rf"(?P<e1>{_CALL_EXPR})\s*\.\s*(?P<b>c?r?)begin\s*\(\s*\)\s*,\s*"
                          rf"(?P<e2>{_CALL_EXPR})\s*\.\s*(?P<e>c?r?)end\s*\(\s*\)")
# Form 2: std::begin(e), std::end(e) (and the c/r variants).
FREE_RANGE = re.compile(rf"std\s*::\s*(?P<b>c?r?)begin\s*\(\s*(?P<e1>{_CALL_EXPR})\s*\)\s*,\s*"
                        rf"std\s*::\s*(?P<e>c?r?)end\s*\(\s*(?P<e2>{_CALL_EXPR})\s*\)")
_LAST_CALL = re.compile(rf"([A-Za-z_][A-Za-z0-9_]*)\s*{_ARGS}\s*$")
_SPACE = re.compile(r"\s+")


def _same(a, b):
    return _SPACE.sub("", a) == _SPACE.sub("", b)


def findings(text):
    """[(line, match text)] for ranges over two calls of an accessor outside ALLOWED_ACCESSORS."""
    out = []
    for pattern in (MEMBER_RANGE, FREE_RANGE):
        for match in pattern.finditer(text):
            if match.group("b") != match.group("e") or not _same(match.group("e1"), match.group("e2")):
                continue
            accessor = _LAST_CALL.search(match.group("e1"))
            if accessor is None or accessor.group(1) in ALLOWED_ACCESSORS:
                continue
            out.append((text.count("\n", 0, match.start()) + 1, _SPACE.sub(" ", match.group(0))))
    return sorted(out)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--root", default=".")
    parser.add_argument("paths", nargs="+")
    args = parser.parse_args(argv)
    root = Path(args.root)
    bad = []
    for rel in args.paths:
        for path in sorted((root / rel).rglob("*")):
            if path.suffix in SUFFIXES and path.is_file():
                for line, snippet in findings(path.read_text(encoding="utf-8", errors="replace")):
                    bad.append(f"{path.relative_to(root).as_posix()}:{line}: {snippet}")
    for line in bad:
        print(line)
    print(f"lint_temporaries: {len(bad)} findings")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
