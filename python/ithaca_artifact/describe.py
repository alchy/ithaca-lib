"""Citelny vypis artefaktu a prikazova radka.

@component artifact-python
@purpose Shrnuti obsahu artefaktu pro cloveka a prikazy dump / header / verify se stejnym vystupem jako nastroj ithaca-artifact v C++.
@depends -

    python -m ithaca_artifact dump <soubor>     citelny JSON: hlavicka + shrnuti priloh
    python -m ithaca_artifact header <soubor>   jen hlavicka
    python -m ithaca_artifact verify <soubor>   uplna kontrola otisku a velikosti
Navratovy kod: 0 = v poradku, 1 = artefakt nejde precist nebo neprosel kontrolou, 2 = spatne pouziti.
"""
from __future__ import annotations

from .arrays import is_array_json
from .canonical import canonical_json
from .errors import ArtifactError
from .header import header_to_json, read_header
from .store import MSGPACK_EXTENSION, open_artifact, read_json_attachment, validate

_MAX_STRING_LENGTH = 200
# Prilohy vetsi nez tento strop se pri vypisu nedekoduji.
_DESCRIBE_LIMIT = 512 * 1024 * 1024
# Pripony binarniho JSON, ktere zna C++ (Python cte jen MessagePack).
_CODEC_NAMES = {".msgpack": "msgpack", ".cbor": "cbor", ".bjdata": "bjdata"}

USAGE = ("usage: ithaca-artifact <command> <file>\n"
         "  dump <file>     readable JSON: header and a summary of attachments\n"
         "  header <file>   header only\n"
         "  verify <file>   full check of fingerprints and sizes\n")


def summarize_json(value, max_items: int = 16):
    """Shrne hodnotu pro vypis: binarni blok -> {"$binary": pocet bajtu}, pole {dtype, shape,
    data} -> {"$array": {dtype, shape, bytes}}, dlouhy seznam -> prvnich max_items prvku +
    {"$more": kolik chybi}, dlouhy retezec zkraceny s "..." na konci."""
    if isinstance(value, (bytes, bytearray, memoryview)):
        return {"$binary": len(value)}
    if is_array_json(value):
        return {"$array": {"dtype": value["dtype"], "shape": value["shape"], "bytes": len(value["data"])}}
    if isinstance(value, dict):
        return {key: summarize_json(item, max_items) for key, item in value.items()}
    if isinstance(value, (list, tuple)):
        out = [summarize_json(item, max_items) for item in value[:max_items]]
        if len(value) > max_items:
            out.append({"$more": len(value) - max_items})
        return out
    if isinstance(value, str):
        encoded = value.encode("utf-8", errors="replace")
        if len(encoded) > _MAX_STRING_LENGTH:
            return encoded[:_MAX_STRING_LENGTH].decode("utf-8", errors="replace") + "..."
    return value


def _codec_name(path: str):
    lowered = path.lower()
    for extension, name in _CODEC_NAMES.items():
        if lowered.endswith(extension):
            return name
    return None


def describe(path: str) -> dict:
    """Popis artefaktu: {"header": {...}, "attachments": [{name, path, bytes, fingerprint, content}]}.
    "content" je shrnuti prilohy s binarnim JSON; u jinych priloh None. Poskozena priloha se
    nehlasi chybou, ale polem "error" u prilohy. Chyby: jako open_artifact()."""
    with open_artifact(path) as snapshot:
        out = {"header": header_to_json(snapshot.header), "attachments": []}
        for item in snapshot.files:
            entry = {"name": item.ref.name, "path": item.ref.path, "bytes": item.ref.bytes,
                     "fingerprint": item.ref.fingerprint, "content": None}
            codec = _codec_name(item.ref.path)
            if codec is not None:
                entry["codec"] = codec
                try:
                    entry["content"] = summarize_json(read_json_attachment(snapshot, item.ref.name, max_bytes=_DESCRIBE_LIMIT))
                except ArtifactError as error:
                    entry["error"] = str(error)
            out["attachments"].append(entry)
        return out


def run_cli(args, out, err) -> int:
    """Logika prikazove radky. `args` jsou argumenty bez jmena programu; vystup se pise do `out`,
    chyby do `err` (objekty s metodou write). Vraci navratovy kod."""
    if len(args) != 2:
        err.write(USAGE)
        return 2
    command, path = args
    try:
        if command == "dump":
            out.write(canonical_json(describe(path), 2) + "\n")
            return 0
        if command == "header":
            out.write(canonical_json(header_to_json(read_header(path)), 2) + "\n")
            return 0
    except ArtifactError as error:
        err.write("error: %s\n" % error)
        return 1
    if command == "verify":
        try:
            header = validate(path)
        except ArtifactError as error:
            err.write("FAILED %s: %s\n" % (path, error))
            return 1
        total = sum(ref.bytes for ref in header.files)
        out.write("OK %s: %s v%d, revision %d, %s, %d attachment(s), %d bytes\n"
                  % (path, header.format, header.version, header.revision, header.status, len(header.files), total))
        return 0
    err.write("unknown command '%s'\n" % command)
    err.write(USAGE)
    return 2
