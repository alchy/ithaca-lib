"""Spolecna sada testovacich artefaktu (fixtures) zapsana pres Python.

@component artifact-python-tests
@purpose Zapise sadu testovacich artefaktu modulem ithaca_artifact; stejnou sadu zapisuje C++ (tests/artifact/fixture_set.h).
@depends artifact-python

Sada lezi v Gitu ve tests/fixtures/artifact/python (zapsana timto kodem) a .../cpp (zapsana
C++). OBE implementace musi ze stejneho obsahu vydat STEJNE BAJTY - hlavicky i prilohy.
Kdyz se tady neco zmeni, zmen totez v tests/artifact/fixture_set.h a sadu vygeneruj znovu
(postup: tests/fixtures/artifact/README.md).
"""
from __future__ import annotations

import os
import re

import numpy as np

import ithaca_artifact as ia

# Pevny cas zapisu (skutecny cas by menil soubory pri kazdem generovani).
FIXED_UPDATED = "2026-12-06T12:00:00Z"
HEADER_NAMES = ("scalars.artifact.json", "arrays.artifact.json", "multi.artifact.json", "derived.artifact.json")

INT64_MIN = -(2 ** 63)
UINT64_MAX = 2 ** 64 - 1


def producer() -> ia.Producer:
    """Puvodce spolecny cele sade. Pole lib je vyplnene, aby soubory nezavisely na verzi knihovny."""
    return ia.Producer(module="fixture", module_version="1.0.0", app="ithaca-fixtures", lib="fixture")


def array2x3(dtype: str, values) -> np.ndarray:
    """Pole 2 x 3 z sesti hodnot."""
    return np.array(values, dtype=dtype).reshape(2, 3)


def fix_updated(path: str) -> None:
    """Prepise cas zapisu v hlavicce na pevny (cas neni soucasti otisku, hlavicka zustava platna)."""
    with open(path, "rb") as handle:
        text = handle.read().decode("utf-8")
    text, count = re.subn(r'"updated": "[^"]*"', '"updated": "%s"' % FIXED_UPDATED, text, count=1)
    assert count == 1, path
    with open(path + ".tmp", "wb") as handle:
        handle.write(text.encode("utf-8"))
    os.replace(path + ".tmp", path)


def write_scalars(folder: str) -> None:
    """1. Jen hlavicka: vsechny druhy hodnot v poli data."""
    header = ia.Header(format="ithaca-fixture-scalars", version=1, status=ia.FINAL, producer=producer())
    header.data = {
        "text": "Příliš žluťoučký kůň \"x\" \\ /\n\t",
        "control": "\x01\x1f\x7f",
        "emoji": "\U0001F642",
        "int_small": 42,
        "int_negative": -7,
        "int_big": UINT64_MAX,
        "int_min": INT64_MIN,
        "floats": [0.1, 0.5, -0.0, 1.8, 1e-7, 1e15, 1e16, 123456.789, 1e-5, 0.0001, 1.5e300, 5e-324,
                   1.7976931348623157e308, 100.0, 2.5e-10, 9007199254740992.0, 0.30000000000000004, 1.0 / 3.0],
        "flags": [True, False, None],
        "nested": {"b": {"a": []}, "a": {}},
        "klíč": 1,   # klic s diakritikou: razeni podle bajtu UTF-8
        "Z": 0,
        "a": 0,
    }
    ia.write(os.path.join(folder, "scalars.artifact.json"), header)


def arrays_body() -> dict:
    """Obsah prilohy "all" artefaktu arrays."""
    inf = float("inf")
    nan = float("nan")
    return {
        "uint8": array2x3("uint8", [0, 1, 2, 127, 128, 255]),
        "int8": array2x3("int8", [-128, -1, 0, 1, 2, 127]),
        "uint16": array2x3("uint16", [0, 1, 255, 256, 32768, 65535]),
        "int16": array2x3("int16", [-32768, -1, 0, 1, 255, 32767]),
        "uint32": array2x3("uint32", [0, 1, 65535, 65536, 2147483648, 4294967295]),
        "int32": array2x3("int32", [-2147483648, -1, 0, 1, 65536, 2147483647]),
        "uint64": array2x3("uint64", [0, 1, 4294967296, 9007199254740993, 9223372036854775808, UINT64_MAX]),
        "int64": array2x3("int64", [INT64_MIN, -1, 0, 1, 9007199254740993, 9223372036854775807]),
        "float32": array2x3("float32", [0.0, -0.0, 1.5, -2.25, 3.4028235e38, nan]),
        "float64": array2x3("float64", [0.0, -0.0, 0.1, -1e300, 5e-324, inf]),
        # Prazdne pole (0 x 3) a skalar (prazdny shape, 1 prvek).
        "empty": np.zeros((0, 3), dtype="float32"),
        "scalar": np.array(7, dtype="int32"),
        # Desetinna cisla mimo pole: float 32, kdyz se vejde beze ztraty, jinak float 64.
        "floats": [0.1, 0.5, nan, inf, -inf, -0.0, 1e40, 3.4028234663852886e38, 1.0, 16777217.0],
        # Cela cisla na hranicich sirek.
        "ints": [0, 127, 128, 255, 256, 65535, 65536, 4294967295, 4294967296, UINT64_MAX,
                 -1, -32, -33, -128, -129, -32768, -32769, -2147483648, -2147483649, INT64_MIN],
        # Retezce: kratky (fixstr), 32 a 255 znaku (str 8), 256 znaku (str 16).
        "strings": ["", "žluť", "a" * 31, "b" * 32, "c" * 255, "d" * 256],
        "flags": [True, False, None],
        "nested": {"zeta": 1, "alpha": {"b": 2, "a": 1}, "Beta": []},
        # Holy binarni blok mimo pole: 300 bajtu (bin 16) a prazdny (bin 8).
        "blob": bytes((i * 7) & 0xFF for i in range(300)),
        "blob_empty": b"",
        # Seznam se 16 prvky (array 16) a mapa se 16 klici (map 16).
        "list16": list(range(16)),
        "map16": {"k%d" % i: i for i in range(16)},
    }


def write_arrays(folder: str) -> None:
    """2. Jedna priloha se vsemi typy poli a hodnot; stav draft."""
    header = ia.Header(format="ithaca-fixture-arrays", version=2, status=ia.DRAFT, producer=producer())
    header.data = {"arrays": 12}
    ia.write(os.path.join(folder, "arrays.artifact.json"), header, [ia.json_attachment("all", arrays_body())])


def write_multi(folder: str) -> None:
    """3. Vice priloh pres tri revize: "mesh" se stejnym klicem obsahu a "preview" se stejnym
    obsahem zustavaji z revize 1, "notes" se zmeni jen v revizi 2, "weights" v kazde revizi."""
    path = os.path.join(folder, "multi.artifact.json")
    for step in (1, 2, 3):
        header = ia.Header(format="ithaca-fixture-multi", version=1, status=ia.FINAL if step == 3 else ia.DRAFT,
                           producer=producer())
        header.data = {"step": step}
        mesh = {"positions": array2x3("float32", [0.0, 0.0, 0.0, 1.0, 0.5, 0.25]),
                "triangles": np.array([[0, 1, 2]], dtype="int32")}
        weights = {"values": array2x3("float64", [0.5 * step, 1.0, 1.5, 2.0, 2.5, 3.0]), "step": step}
        preview = bytes([0x89]) + b"PNG\r\n\x1a\n" + bytes([0, 1, 2, 3])
        notes = b"second version\n" if step >= 2 else b"first version\n"
        ia.write(path, header, [
            ia.json_attachment("mesh", mesh, key="mesh-v1"),
            ia.json_attachment("weights", weights),
            ia.bytes_attachment("preview", ".png", preview),
            ia.bytes_attachment("notes", ".txt", notes),
        ])


def write_derived(folder: str) -> None:
    """4. Vystup odvozeny ze dvou vstupu (odkazy s revizi a otiskem); stav draft, protoze vstup
    "arrays" je draft."""
    arrays = ia.read_header(os.path.join(folder, "arrays.artifact.json"))
    multi = ia.read_header(os.path.join(folder, "multi.artifact.json"))
    header = ia.Header(format="ithaca-fixture-derived", version=1, status=ia.DRAFT, producer=producer())
    header.inputs = [ia.make_input_ref("arrays", "arrays.artifact.json", arrays),
                     ia.make_input_ref("multi", "multi.artifact.json", multi)]
    header.data = {"points_used": 6, "error_px": 1.8}
    result = {"sum": array2x3("float64", [1.0, 2.0, 3.0, 4.0, 5.0, 6.0])}
    ia.write(os.path.join(folder, "derived.artifact.json"), header, [ia.json_attachment("result", result)])


def generate(folder: str) -> None:
    """Zapise celou sadu do slozky `folder` (ta ma byt prazdna)."""
    os.makedirs(folder, exist_ok=True)
    write_scalars(folder)
    write_arrays(folder)
    write_multi(folder)
    write_derived(folder)
    for name in HEADER_NAMES:
        fix_updated(os.path.join(folder, name))
