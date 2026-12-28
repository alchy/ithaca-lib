"""Lint: an iterator range built from two separate calls of the same accessor.

@component tools
@purpose Find `x.f().begin(), x.f().end()` in C++ sources where f() returns by value (two temporaries).
@depends -

`std::vector<uint8_t> id(s.pairing().begin(), s.pairing().end())` takes begin() and end() of two
different temporaries when pairing() returns a value; the range is undefined behaviour (MSVC Debug
reports "iterators incompatible", optimised builds read past the copy). The lint reports every such
range whose accessor is not known to return a reference (ALLOWED_ACCESSORS). Fix: keep one copy,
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
# CborValue::asBytes) and views of a member (WeightStorePort::configJson returns a string_view).
ALLOWED_ACCESSORS = {"value", "asBytes", "configJson"}
SUFFIXES = {".cpp", ".cc", ".h", ".hpp"}
RANGE = re.compile(r"((?:[A-Za-z_][A-Za-z0-9_]*(?:\.|->))*([A-Za-z_][A-Za-z0-9_]*)\(\))\.begin\(\),\s*\1\.end\(\)")


def findings(text):
    """[(line, match text)] for ranges over two calls of an accessor outside ALLOWED_ACCESSORS."""
    out = []
    for match in RANGE.finditer(text):
        if match.group(2) in ALLOWED_ACCESSORS:
            continue
        out.append((text.count("\n", 0, match.start()) + 1, match.group(0)))
    return out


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
