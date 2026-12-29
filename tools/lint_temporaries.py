"""Lint: an iterator range built from two separate calls of the same accessor.

@component tools
@purpose Find `x.f().begin(), x.f().end()` (and std::begin/end, c/r variants) where f() returns by value.
@depends -

`std::vector<uint8_t> id(s.pairing().begin(), s.pairing().end())` takes begin() and end() of two
different temporaries when pairing() returns a value; the range is undefined behaviour (MSVC Debug
reports "iterators incompatible", optimised builds read past the copy). The lint reports every such
range unless every call of the expression (top level of the chain, arguments ignored) is in
ALLOWED_ACCESSORS: `r.value().view()` is clean, `r.load().value()` is not, because load() may return
a copy that value() then refers into. Covered forms: calls with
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
# SecretBytes::view a ByteView). The list is by name only: the lint does not see types, so a different
# class with a by-value method of the same name (for example a value() that returns a copy) is not
# reported. A name belongs here only if every method of that name in the tree returns a reference or view.
ALLOWED_ACCESSORS = {"value", "asBytes", "at", "configJson", "view"}
SUFFIXES = {".cpp", ".cc", ".h", ".hpp"}

# One argument list, nested at most two levels: (a), (f(b)), (g(h(c))).
_ARGS = r"\((?:[^()]|\((?:[^()]|\([^()]*\))*\))*\)"
# Expression ending in a call: segments `name` / `name(args)` / `ns::name`, joined by `.` or `->`
# (spaces allowed around the operators); the last segment is a call.
# Identifiers are matched whole: the lookahead stops the engine from backtracking into a shorter prefix
# (atomic and possessive groups need Python 3.11; the tools support 3.10).
_ID = r"[A-Za-z_][A-Za-z0-9_]*(?![A-Za-z0-9_])"
_NAME = rf"{_ID}(?:\s*::\s*{_ID})*"
# The expression starts at a token boundary, not inside an identifier or after `.`, `->` or `::`, so
# every chain is tried once from its first segment.
_CALL_EXPR = rf"(?<![A-Za-z0-9_.>:])(?:{_NAME}\s*(?:{_ARGS})?\s*(?:\.|->)\s*)*{_NAME}\s*{_ARGS}"
# Form 1: e.begin(), e.end() (also cbegin/rbegin/crbegin with the matching end).
MEMBER_RANGE = re.compile(rf"(?P<e1>{_CALL_EXPR})\s*\.\s*(?P<b>c?r?)begin\s*\(\s*\)\s*,\s*"
                          rf"(?P<e2>{_CALL_EXPR})\s*\.\s*(?P<e>c?r?)end\s*\(\s*\)")
# Form 2: std::begin(e), std::end(e) (and the c/r variants).
FREE_RANGE = re.compile(rf"std\s*::\s*(?P<b>c?r?)begin\s*\(\s*(?P<e1>{_CALL_EXPR})\s*\)\s*,\s*"
                        rf"std\s*::\s*(?P<e>c?r?)end\s*\(\s*(?P<e2>{_CALL_EXPR})\s*\)")
_TRAILING_ID = re.compile(r"([A-Za-z_][A-Za-z0-9_]*)\s*$")
_SPACE = re.compile(r"\s+")


def _same(a, b):
    return _SPACE.sub("", a) == _SPACE.sub("", b)


def _calls(expr):
    """Names of the top-level calls of a chain, arguments ignored: `a.f(g(x))->h()` -> ["f", "h"]."""
    names, depth = [], 0
    for at, char in enumerate(expr):
        if char == "(":
            if depth == 0:
                name = _TRAILING_ID.search(expr, 0, at)
                names.append(name.group(1) if name else "")
            depth += 1
        elif char == ")":
            depth -= 1
    return names


def findings(text):
    """[(line, match text)] for ranges over two equal call chains with a call outside ALLOWED_ACCESSORS."""
    out = []
    for pattern in (MEMBER_RANGE, FREE_RANGE):
        for match in pattern.finditer(text):
            if match.group("b") != match.group("e") or not _same(match.group("e1"), match.group("e2")):
                continue
            if all(name in ALLOWED_ACCESSORS for name in _calls(match.group("e1"))):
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
