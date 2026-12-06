"""Prikazova radka: python -m ithaca_artifact dump|header|verify <soubor>.

@component artifact-python
@purpose Vstupni bod prikazove radky modulu ithaca_artifact (tenky obal nad describe.run_cli).
@depends -
"""
import sys

from .describe import run_cli

if __name__ == "__main__":
    # Vystup v UTF-8 bez ohledu na nastaveni terminalu (stejne bajty jako nastroj v C++).
    sys.stdout.reconfigure(encoding="utf-8", newline="\n")
    sys.stderr.reconfigure(encoding="utf-8", newline="\n")
    sys.exit(run_cli(sys.argv[1:], sys.stdout, sys.stderr))
