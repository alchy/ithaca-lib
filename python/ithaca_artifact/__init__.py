"""Normalizovany soubor mezi moduly (artefakt) pro Python.

@component artifact-python
@purpose Verejne rozhrani modulu ithaca_artifact: hlavicka, atomicky zapis, konzistentni cteni, ThrottledWriter, Watcher, pole numpy.
@depends -

Cisty Python (zavislosti jen `msgpack` a `numpy`), bez vazby na C++. Cte a pise STEJNE soubory
jako vrstva ithaca::artifact v C++: stejna hlavicka, stejne poradi zapisu, stejne otisky, stejne
bajty priloh. Shodu hlidaji spolecne testovaci soubory v tests/fixtures/artifact/.
Format popisuje docs/protocols/artifact-header.md, pouziti docs/api/artifact.md.
"""
from .arrays import DTYPE_NAMES, array_from_json, array_to_json, decode_arrays, is_array_json
from .canonical import canonical_json, canonical_number, hash_bytes, hash_file, hash_hex, hash_json, normalize_json
from .describe import describe, run_cli, summarize_json
from .errors import BUSY, FORMAT, INVALID_ARGUMENT, IO, NOT_FOUND, UNSUPPORTED, ArtifactError
from .header import (DRAFT, FINAL, FRESH, HEADER_SCHEMA_VERSION, HEADER_SIZE_LIMIT, INVALID, LIB_VERSION, MISSING, STALE,
                     FileRef, Header, InputRef, Producer, check_type, content_fingerprint, freshness, header_text,
                     header_to_json, make_input_ref, parse_header, read_header)
from .msgpack_codec import pack, packb, unpackb
from .store import (Attachment, OpenFile, Snapshot, bytes_attachment, json_attachment, open_artifact,
                    read_attachment_bytes, read_json_attachment, validate, write)
from .throttled_writer import ThrottledWriter
from .watcher import Change, Watcher

__version__ = LIB_VERSION

__all__ = [
    "ArtifactError", "INVALID_ARGUMENT", "NOT_FOUND", "IO", "FORMAT", "UNSUPPORTED", "BUSY",
    "Header", "Producer", "InputRef", "FileRef", "DRAFT", "FINAL",
    "HEADER_SCHEMA_VERSION", "HEADER_SIZE_LIMIT", "LIB_VERSION",
    "parse_header", "header_to_json", "header_text", "content_fingerprint", "read_header", "check_type",
    "make_input_ref", "freshness", "MISSING", "FRESH", "STALE", "INVALID",
    "Attachment", "json_attachment", "bytes_attachment", "write",
    "Snapshot", "OpenFile", "open_artifact", "read_json_attachment", "read_attachment_bytes", "validate",
    "ThrottledWriter", "Watcher", "Change",
    "DTYPE_NAMES", "array_to_json", "array_from_json", "is_array_json", "decode_arrays",
    "pack", "packb", "unpackb",
    "hash_hex", "hash_bytes", "hash_file", "hash_json", "canonical_number", "canonical_json", "normalize_json",
    "describe", "summarize_json", "run_cli",
]
