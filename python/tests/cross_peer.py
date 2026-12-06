"""Protejsek krizoveho testu soubehu v Pythonu.

@component artifact-python-tests
@purpose Zapisovatel nebo ctenar artefaktu nad skutecnymi soubory pro krizovy test soubehu (druhou stranu dela C++).
@depends artifact-python

Stejny protokol jako tests/artifact/cross_peer.cpp; dvojici spousti cross_run.py.

    cross_peer.py write <slozka> <stop-soubor>
        Prepisuje <slozka>/shared.artifact.json: kolo r ma v hlavicce data.round = r a ve trech
        prilohach totez cislo. Kdyz se objevi stop-soubor, zapise posledni revizi se stavem
        final a skonci.
    cross_peer.py read <slozka> <stop-soubor> <min-cteni>
        Cte artefakt pres open_artifact a u kazdeho cteni overi, ze hlavicka i VSECHNY prilohy
        jsou z tehoz kola a sedi otisky. Po <min-cteni> shodnych ctenich z dost ruznych revizi
        vytvori stop-soubor a docte do stavu final.
Navratovy kod: 0 = v poradku, 1 = nekonzistentni cteni nebo chyba, 3 = vyprsel cas.
"""
from __future__ import annotations

import os
import sys
import time

import numpy as np

import ithaca_artifact as ia

TIMEOUT_SECONDS = 90
# Ctenar chce videt aspon tolik ruznych revizi (jinak by test prosel i nad stojicim souborem).
MIN_DISTINCT_REVISIONS = 100


def length_a(round_number: int) -> int:
    """Delka pole "a" v danem kole (meni se, aby se menila i velikost prilohy)."""
    return round_number % 7 + 1


def raw_text(round_number: int) -> bytes:
    """Text holeho souboru "raw" v danem kole."""
    return ("%d\n" % round_number).encode("ascii") * 4


def write_round(path: str, round_number: int, final_state: bool) -> None:
    header = ia.Header(format="ithaca-cross-test", version=1, status=ia.FINAL if final_state else ia.DRAFT)
    header.producer.module = "cross-peer-python"
    header.data = {"round": round_number}
    a = {"round": round_number, "values": np.full(length_a(round_number), round_number, dtype="int32")}
    b = {"values": np.full(64, float(round_number), dtype="float64")}
    ia.write(path, header, [ia.json_attachment("a", a), ia.json_attachment("b", b),
                            ia.bytes_attachment("raw", ".bin", raw_text(round_number))])


def run_writer(folder: str, stop_file: str) -> int:
    path = os.path.join(folder, "shared.artifact.json")
    start = time.monotonic()
    round_number = 0
    while not os.path.isfile(stop_file):
        if time.monotonic() - start > TIMEOUT_SECONDS:
            print("writer: timeout after %d rounds" % round_number, file=sys.stderr)
            return 3
        round_number += 1
        write_round(path, round_number, False)
        time.sleep(0.001)
    round_number += 1
    write_round(path, round_number, True)
    print("writer(python): rounds=%d" % round_number)
    return 0


def check_snapshot(snapshot: ia.Snapshot) -> str:
    """Overi jedno otevrene cteni; prazdny retezec = v poradku, jinak popis nesouladu."""
    header = snapshot.header
    round_number = header.data.get("round")
    if isinstance(round_number, bool) or not isinstance(round_number, int):
        return "header has no data.round"
    at = " (revision %d, round %d)" % (header.revision, round_number)
    if len(header.files) != 3:
        return "header lists %d attachments%s" % (len(header.files), at)
    if ia.content_fingerprint(header) != header.fingerprint:
        return "header fingerprint does not match" + at

    # Otisky priloh: bajty, ktere ctenar opravdu precetl, musi odpovidat hlavicce.
    for item in snapshot.files:
        if ia.hash_bytes(ia.read_attachment_bytes(snapshot, item.ref.name)) != item.ref.fingerprint:
            return "attachment %s does not match its fingerprint%s" % (item.ref.path, at)

    a = ia.read_json_attachment(snapshot, "a", arrays=True)
    if a.get("round") != round_number:
        return "attachment a is from another round" + at
    if a["values"].dtype != np.dtype("int32") or a["values"].shape != (length_a(round_number),):
        return "attachment a has a wrong length" + at
    if not np.all(a["values"] == round_number):
        return "attachment a holds values of another round" + at

    b = ia.read_json_attachment(snapshot, "b", arrays=True)
    if b["values"].dtype != np.dtype("float64") or b["values"].shape != (64,):
        return "attachment b has a wrong length" + at
    if not np.all(b["values"] == float(round_number)):
        return "attachment b holds values of another round" + at

    if ia.read_attachment_bytes(snapshot, "raw") != raw_text(round_number):
        return "attachment raw is from another round" + at
    return ""


def run_reader(folder: str, stop_file: str, min_reads: int) -> int:
    path = os.path.join(folder, "shared.artifact.json")
    start = time.monotonic()
    reads = 0
    busy = 0
    last_revision = 0
    revisions = set()
    stop_requested = False

    while True:
        if time.monotonic() - start > TIMEOUT_SECONDS:
            print("reader: timeout (reads=%d, distinct revisions=%d, busy=%d)" % (reads, len(revisions), busy), file=sys.stderr)
            return 3
        try:
            snapshot = ia.open_artifact(path)
        except ia.ArtifactError as error:
            # Hlavicka jeste neni (zapisovatel nezacal) nebo zapisovatel predbiha: zkusit znovu.
            not_yet = error.code == ia.NOT_FOUND and reads == 0
            if not_yet or error.code == ia.BUSY:
                if not not_yet:
                    busy += 1
                time.sleep(0.001)
                continue
            print("reader: INCONSISTENT: %s" % error, file=sys.stderr)
            return 1
        with snapshot:
            try:
                problem = check_snapshot(snapshot)
            except ia.ArtifactError as error:
                problem = str(error)
            if problem:
                print("reader: INCONSISTENT: %s" % problem, file=sys.stderr)
                return 1
            revision = snapshot.header.revision
            status = snapshot.header.status
        if revision < last_revision:
            print("reader: INCONSISTENT: revision went back from %d to %d" % (last_revision, revision), file=sys.stderr)
            return 1
        last_revision = revision
        revisions.add(revision)
        reads += 1

        if not stop_requested and reads >= min_reads and len(revisions) >= MIN_DISTINCT_REVISIONS:
            with open(stop_file, "w") as handle:
                handle.write("stop\n")
            stop_requested = True
        if stop_requested and status == ia.FINAL:
            break
    print("reader(python): consistent reads=%d, distinct revisions=%d, busy=%d, last revision=%d"
          % (reads, len(revisions), busy, last_revision))
    return 0


def main(argv) -> int:
    if len(argv) == 4 and argv[1] == "write":
        return run_writer(argv[2], argv[3])
    if len(argv) == 5 and argv[1] == "read":
        return run_reader(argv[2], argv[3], int(argv[4]))
    print("usage: cross_peer.py write <folder> <stop-file>\n"
          "       cross_peer.py read <folder> <stop-file> <min-reads>", file=sys.stderr)
    return 2


if __name__ == "__main__":
    sys.exit(main(sys.argv))
