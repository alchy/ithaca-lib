"""Spousteni Python testu pod interpretem s balicky msgpack a numpy.

@component artifact-python-tests
@purpose Najde interpret s balicky msgpack a numpy (promenna ITHACA_PYTHON) a spusti pod nim test; kdyz zadny neni, test se preskoci.
@depends -

    run_with_python.py <argumenty pro python...>

Pouziva jen standardni knihovnu, takze ho spusti jakykoli python3 (CTest). Interpret pro testy
se hleda v tomto poradi:
  1. promenna prostredi ITHACA_PYTHON (cesta k interpretu),
  2. .venv v koreni repozitare (.venv/bin/python, na Windows .venv\\Scripts\\python.exe),
  3. interpret, ktery spustil tento skript.
Prvni, ktery umi `import msgpack, numpy`, dostane argumenty (s -B, aby do repozitare nepsal
__pycache__, a s PYTHONPATH na slozku python/). Kdyz takovy neni, skript vypise proc a skonci
kodem 77 - CTest to ukaze jako preskoceny test (SKIP_RETURN_CODE), ne jako chybu.
"""
from __future__ import annotations

import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
PYTHON_DIR = os.path.dirname(HERE)
REPO_ROOT = os.path.dirname(PYTHON_DIR)
SKIP_CODE = 77


def candidates() -> list:
    """Interprety k vyzkouseni (popis, cesta) v poradi priority."""
    out = []
    from_env = os.environ.get("ITHACA_PYTHON", "")
    if from_env:
        out.append(("ITHACA_PYTHON", from_env))
    venv = os.path.join(REPO_ROOT, ".venv", "Scripts", "python.exe") if os.name == "nt" else os.path.join(REPO_ROOT, ".venv", "bin", "python")
    if os.path.isfile(venv):
        out.append((".venv", venv))
    out.append(("this interpreter", sys.executable))
    return out


def has_packages(interpreter: str) -> bool:
    """Umi interpret `import msgpack, numpy`?"""
    try:
        result = subprocess.run([interpreter, "-B", "-c", "import msgpack, numpy"], capture_output=True, timeout=120)
    except (OSError, subprocess.SubprocessError):
        return False
    return result.returncode == 0


def main() -> int:
    tried = []
    for label, interpreter in candidates():
        if has_packages(interpreter):
            environment = dict(os.environ)
            environment["PYTHONPATH"] = PYTHON_DIR + os.pathsep + environment.get("PYTHONPATH", "")
            environment["PYTHONDONTWRITEBYTECODE"] = "1"
            return subprocess.call([interpreter, "-B"] + sys.argv[1:], env=environment)
        tried.append("%s (%s)" % (interpreter, label))
    print("SKIPPED: no Python interpreter with the packages msgpack and numpy.")
    print("  tried: " + ", ".join(tried))
    print("  fix:   python3 -m venv <dir> && <dir>/bin/pip install -r python/requirements.txt")
    print("         and set ITHACA_PYTHON=<dir>/bin/python (or create .venv in the repository root)")
    return SKIP_CODE


if __name__ == "__main__":
    sys.exit(main())
