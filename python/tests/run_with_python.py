"""Spousteni Python testu pod interpretem s potrebnymi balicky (vychozi msgpack a numpy).

@component artifact-python-tests
@purpose Najde interpret s potrebnymi balicky (promenne ITHACA_PYTHON a ITHACA_PYTHON_REQUIRES) a spusti pod nim test; kdyz zadny neni, test se preskoci a vypise proc.
@depends -

    run_with_python.py <argumenty pro python...>

Pouziva jen standardni knihovnu, takze ho spusti jakykoli python3 (CTest). Interpret pro testy
se hleda v tomto poradi:
  1. promenna prostredi ITHACA_PYTHON (cesta k interpretu),
  2. .venv v koreni repozitare (.venv/bin/python, na Windows .venv\\Scripts\\python.exe),
  3. interpret, ktery spustil tento skript.
Prvni, ktery umi naimportovat potrebne balicky, dostane argumenty (s -B, aby do repozitare
nepsal __pycache__, a s PYTHONPATH na slozku python/). Kdyz takovy neni, skript vypise, ktere
balicky chybi a jak je doinstalovat, a skonci kodem 77 - CTest to ukaze jako preskoceny test
(SKIP_RETURN_CODE), ne jako chybu.

Promenne prostredi:
  ITHACA_PYTHON_REQUIRES  balicky oddelene carkou (vychozi "msgpack,numpy"; testy apssh: "cffi")
  ITHACA_PYTHON_INSTALL   text prikazu k doinstalovani pro zpravu (vychozi requirements.txt)
  ITHACA_PYTHON_STRICT    "1" = chybejici balicek je chyba (kod 1), ne preskoceni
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


def required_packages() -> list:
    """Balicky, ktere test potrebuje (ITHACA_PYTHON_REQUIRES, vychozi msgpack a numpy)."""
    names = os.environ.get("ITHACA_PYTHON_REQUIRES", "msgpack,numpy")
    return [name.strip() for name in names.split(",") if name.strip()]


def missing_packages(interpreter: str, packages: list):
    """Balicky, ktere interpret neumi naimportovat; None = interpret nejde spustit."""
    probe = ("import importlib.util, sys\n"
             "print(','.join(name for name in sys.argv[1:] if importlib.util.find_spec(name) is None))")
    try:
        result = subprocess.run([interpreter, "-B", "-c", probe] + packages, capture_output=True, timeout=120, text=True)
    except (OSError, subprocess.SubprocessError):
        return None
    if result.returncode != 0:
        return None
    return [name for name in result.stdout.strip().split(",") if name]


def main() -> int:
    packages = required_packages()
    tried = []
    for label, interpreter in candidates():
        missing = missing_packages(interpreter, packages)
        if missing == []:
            environment = dict(os.environ)
            environment["PYTHONPATH"] = PYTHON_DIR + os.pathsep + environment.get("PYTHONPATH", "")
            environment["PYTHONDONTWRITEBYTECODE"] = "1"
            return subprocess.call([interpreter, "-B"] + sys.argv[1:], env=environment)
        reason = "cannot run" if missing is None else "missing " + ", ".join(missing)
        tried.append("%s (%s): %s" % (interpreter, label, reason))
    strict = os.environ.get("ITHACA_PYTHON_STRICT", "") == "1"
    install = os.environ.get("ITHACA_PYTHON_INSTALL", "python3 -m pip install -r python/requirements.txt")
    lines = ["%s: no Python interpreter with the packages %s." % ("FAILED" if strict else "SKIPPED", ", ".join(packages)),
             "  tried: " + "; ".join(tried),
             "  fix:   " + install,
             "         (or into a venv: python3 -m venv <dir>, install there and set ITHACA_PYTHON=<dir>/bin/python,",
             "          or create .venv in the repository root)"]
    # Na oba vystupy: CTest ukaze stdout jen s --output-on-failure / -V, stderr se drzi v logu vedle.
    print("\n".join(lines))
    print("\n".join(lines), file=sys.stderr)
    return 1 if strict else SKIP_CODE


if __name__ == "__main__":
    sys.exit(main())
