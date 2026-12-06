"""Otisk obsahu a kanonicky text JSON.

@component artifact-python
@purpose Otisk CRC-32 (8 hexadecimalnich znaku) a kanonicky text JSON - stejne bajty jako io/hash.h v C++.
@depends -

Zavazny popis je v docs/protocols/artifact-header.md (oddily "Otisky" a "Kanonicky JSON").
Funkce odpovidaji C++: hash_hex = io::hashHex, hash_bytes = io::hashBytes, hash_file =
io::hashFile, canonical_number = io::canonicalNumber, canonical_json = io::canonicalJson.
"""
from __future__ import annotations

import json
import math
import numbers
import zlib

from .errors import INVALID_ARGUMENT, IO, NOT_FOUND, ArtifactError

# Velikost bloku pri pocitani otisku souboru (pamet nezavisi na velikosti souboru).
CHUNK_BYTES = 1024 * 1024
# Rozlozeni cislic: bez exponentu pro desitkovy rad -4 az 15 (stejne jako C++).
_MIN_EXPONENT = -4
_MAX_EXPONENT = 15
# Rozsah celych cisel, ktera JSON v C++ drzi presne (int64 a uint64).
INT_MIN = -(2 ** 63)
INT_MAX = 2 ** 64 - 1


def hash_hex(crc: int) -> str:
    """CRC-32 jako 8 malych hexadecimalnich znaku."""
    return "%08x" % (crc & 0xFFFFFFFF)


def hash_bytes(data) -> str:
    """Otisk bloku bajtu: CRC-32 (IEEE, jako zlib) jako 8 hexadecimalnich znaku."""
    return hash_hex(zlib.crc32(data))


def crc_of_file(handle) -> int:
    """CRC-32 celeho otevreneho souboru (od zacatku), cteno po 1 MiB."""
    handle.seek(0)
    crc = 0
    while True:
        chunk = handle.read(CHUNK_BYTES)
        if not chunk:
            return crc
        crc = zlib.crc32(chunk, crc)


def hash_file(path: str) -> str:
    """Otisk souboru, cteno po castech. Chyby: NotFound (soubor neni), Io (cteni selhalo)."""
    try:
        with open(path, "rb") as handle:
            return hash_hex(crc_of_file(handle))
    except FileNotFoundError:
        raise ArtifactError(NOT_FOUND, "cannot open %s" % path) from None
    except OSError as error:
        raise ArtifactError(IO, "cannot read %s (%s)" % (path, error)) from None


def canonical_number(value: float) -> str:
    """Desetinne cislo v kanonickem zapisu (viz io::canonicalNumber). Nekonecno a NaN = "null"."""
    value = float(value)
    if not math.isfinite(value):
        return "null"
    sign = "-" if math.copysign(1.0, value) < 0 else ""
    magnitude = abs(value)
    if magnitude == 0.0:
        return sign + "0.0"

    # Nejmensi pocet platnych cislic, ktery se precte zpet na stejnou hodnotu (17 staci vzdy).
    text = ""
    for precision in range(1, 18):
        text = "%.*e" % (precision - 1, magnitude)
        if float(text) == magnitude:
            break
    mantissa, exponent_text = text.split("e")
    digits = mantissa.replace(".", "")
    exponent = int(exponent_text)

    count = len(digits)      # pocet cislic
    point = exponent + 1     # pozice desetinne tecky od zacatku cislic
    if count <= point <= _MAX_EXPONENT:
        return sign + digits + "0" * (point - count) + ".0"            # 1500.0
    if 0 < point <= _MAX_EXPONENT:
        return sign + digits[:point] + "." + digits[point:]            # 12.5
    if _MIN_EXPONENT < point <= 0:
        return sign + "0." + "0" * (-point) + digits                   # 0.00125
    out = sign + digits[0]
    if count > 1:
        out += "." + digits[1:]
    return out + ("e-" if exponent < 0 else "e+") + "%02d" % abs(exponent)   # 1.25e+20, 1e-05


def _quoted(text: str) -> str:
    """Retezec jako literal JSON: nejmensi nutne escapovani, UTF-8 beze zmeny."""
    return json.dumps(text, ensure_ascii=False)


def normalize_json(value, where: str = "value", allow_non_finite: bool = False):
    """Prevede hodnotu na ciste typy JSON (dict, list, str, int, float, bool, None) a overi,
    ze ji C++ precte stejne. numpy skalary se prevedou na int / float.

    Chyba InvalidArgument: klic neni retezec, cele cislo mimo 64 bitu, NaN nebo nekonecno
    (pokud je `allow_non_finite` nepovoli - v kanonickem textu se pak vypisi jako null),
    retezec, ktery nejde zapsat v UTF-8, bajty (patri do prilohy), jiny typ.
    """
    if value is None or isinstance(value, bool):
        return value
    if isinstance(value, str):
        try:
            value.encode("utf-8")
        except UnicodeEncodeError:
            raise ArtifactError(INVALID_ARGUMENT, "%s: text cannot be encoded as UTF-8" % where) from None
        return value
    if isinstance(value, numbers.Integral):
        number = int(value)
        if number < INT_MIN or number > INT_MAX:
            raise ArtifactError(INVALID_ARGUMENT, "%s: integer %d does not fit into 64 bits" % (where, number))
        return number
    if isinstance(value, numbers.Real):
        number = float(value)
        if not math.isfinite(number) and not allow_non_finite:
            raise ArtifactError(INVALID_ARGUMENT, "%s: NaN and infinity cannot be stored in JSON text" % where)
        return number
    if isinstance(value, dict):
        out = {}
        for key, item in value.items():
            if not isinstance(key, str):
                raise ArtifactError(INVALID_ARGUMENT, "%s: object key %r is not a string" % (where, key))
            out[normalize_json(key, where)] = normalize_json(item, "%s.%s" % (where, key), allow_non_finite)
        return out
    if isinstance(value, (list, tuple)):
        return [normalize_json(item, "%s[%d]" % (where, index), allow_non_finite) for index, item in enumerate(value)]
    if isinstance(value, (bytes, bytearray, memoryview)):
        raise ArtifactError(INVALID_ARGUMENT, "%s: binary data does not belong to JSON text, put it into an attachment" % where)
    raise ArtifactError(INVALID_ARGUMENT, "%s: type %s cannot be stored in JSON" % (where, type(value).__name__))


def _append(parts: list, value, indent: int, level: int) -> None:
    newline = "" if indent < 0 else "\n" + " " * (indent * (level + 1))
    closing = "" if indent < 0 else "\n" + " " * (indent * level)
    if value is None:
        parts.append("null")
    elif value is True:
        parts.append("true")
    elif value is False:
        parts.append("false")
    elif isinstance(value, int):
        parts.append(str(value))
    elif isinstance(value, float):
        parts.append(canonical_number(value))
    elif isinstance(value, str):
        parts.append(_quoted(value))
    elif isinstance(value, list):
        if not value:
            parts.append("[]")
            return
        parts.append("[")
        for index, item in enumerate(value):
            parts.append(("," if index else "") + newline)
            _append(parts, item, indent, level + 1)
        parts.append(closing + "]")
    else:
        if not value:
            parts.append("{}")
            return
        parts.append("{")
        # Klice serazene podle bajtu UTF-8 (stejne jako std::map<std::string> v C++).
        for index, key in enumerate(sorted(value, key=lambda name: name.encode("utf-8"))):
            parts.append(("," if index else "") + newline + _quoted(key) + (":" if indent < 0 else ": "))
            _append(parts, value[key], indent, level + 1)
        parts.append(closing + "}")


def canonical_json(value, indent: int = -1) -> str:
    """Kanonicky text JSON. indent < 0 = jeden radek bez mezer (z toho se pocita otisk);
    indent >= 0 = citelny vypis. NaN a nekonecno se vypisi jako null (stejne jako v C++).
    Chyba InvalidArgument jako normalize_json (krome NaN a nekonecna)."""
    parts: list = []
    _append(parts, normalize_json(value, "value", True), indent, 0)
    return "".join(parts)


def hash_json(value) -> str:
    """Otisk hodnoty JSON = hash_bytes(kanonicky text v UTF-8)."""
    return hash_bytes(canonical_json(value).encode("utf-8"))
