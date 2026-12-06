"""Krizovy test soubehu: zapisovatel v jedne implementaci, ctenar ve druhe.

@component artifact-python-tests
@purpose Spusti soucasne zapisovatele a ctenare artefaktu ve dvou procesech (C++ x Python) nad docasnou slozkou a vyhodnoti vysledek.
@depends -

    cross_run.py --cpp-peer <program ithaca_artifact_cross_peer> --writer cpp|python [--min-reads 100]

Ctenar musi nacist aspon --min-reads konzistentnich stavu z aspon 100 ruznych revizi, zatimco
zapisovatel artefakt prepisuje; kazde cteni overi, ze hlavicka a vsechny prilohy jsou z tehoz
kola. Navratovy kod 0 = oba procesy skoncily v poradku.
"""
from __future__ import annotations

import argparse
import os
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
PYTHON_PEER = os.path.join(HERE, "cross_peer.py")
# Oba procesy maji vlastni limit 90 s; tohle je pojistka nad nim.
WAIT_SECONDS = 150


def peer_command(kind: str, cpp_peer: str) -> list:
    """Prikaz protejsku: program v C++, nebo skript v Pythonu pod timto interpretem."""
    return [cpp_peer] if kind == "cpp" else [sys.executable, "-B", PYTHON_PEER]


def main() -> int:
    parser = argparse.ArgumentParser(description="Run an artifact writer and reader in two processes.")
    parser.add_argument("--cpp-peer", required=True, help="path to ithaca_artifact_cross_peer")
    parser.add_argument("--writer", required=True, choices=("cpp", "python"))
    parser.add_argument("--min-reads", type=int, default=100)
    args = parser.parse_args()
    reader_kind = "python" if args.writer == "cpp" else "cpp"

    environment = dict(os.environ)
    environment["PYTHONPATH"] = os.path.join(HERE, "..") + os.pathsep + environment.get("PYTHONPATH", "")

    with tempfile.TemporaryDirectory(prefix="ithaca-artifact-cross-") as folder:
        stop_file = os.path.join(folder, "stop.flag")
        reader = subprocess.Popen(peer_command(reader_kind, args.cpp_peer) + ["read", folder, stop_file, str(args.min_reads)],
                                  env=environment, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
        writer = subprocess.Popen(peer_command(args.writer, args.cpp_peer) + ["write", folder, stop_file],
                                  env=environment, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
        codes = {}
        for name, process in (("reader", reader), ("writer", writer)):
            try:
                out, err = process.communicate(timeout=WAIT_SECONDS)
            except subprocess.TimeoutExpired:
                process.kill()
                out, err = process.communicate()
                err += "\n%s: killed after %d s" % (name, WAIT_SECONDS)
            codes[name] = process.returncode
            sys.stdout.write(out)
            sys.stderr.write(err)
            if name == "reader" and process.returncode != 0:
                # Ctenar skoncil chybou: zapisovatel by cekal na stop-soubor az do vyprseni casu.
                with open(stop_file, "w") as handle:
                    handle.write("stop\n")

    print("cross test: writer=%s (exit %d), reader=%s (exit %d)" % (args.writer, codes["writer"], reader_kind, codes["reader"]))
    return 0 if codes["writer"] == 0 and codes["reader"] == 0 else 1


if __name__ == "__main__":
    sys.exit(main())
