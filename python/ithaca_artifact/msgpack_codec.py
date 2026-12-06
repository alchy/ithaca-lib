"""MessagePack priloh: zapis bajtove shodny s C++ a cteni.

@component artifact-python
@purpose Zapis hodnoty do MessagePacku presne tak, jak ho zapise C++ (nlohmann/json), a cteni prilohy.
@depends -

Aby stejny obsah dal v C++ i v Pythonu STEJNE BAJTY (a tedy stejny otisk prilohy), zapis
dodrzuje pravidla z docs/protocols/artifact-header.md, oddil "Prilohy s binarnim JSON":
  - klice mapy serazene podle bajtu UTF-8,
  - cela cisla v nejkratsim tvaru, nezaporna jako "uint",
  - desetinne cislo jako float 32, kdyz se do nej vejde beze ztraty, jinak float 64
    (NaN a nekonecno vzdy float 64),
  - bajty jako "bin", retezce jako "str".
Balicek `msgpack` to sam nezaruci (klice neradi a sirku desetinneho cisla voli jen pro cely
zapis), proto se struktura prochazi tady a balicek koduje jen jednotlive skalary. Velky blok
bajtu jde rovnou do souboru bez mezikopie.
"""
from __future__ import annotations

import numbers
import struct

import msgpack
import numpy as np

from .arrays import array_to_json
from .canonical import INT_MAX, INT_MIN
from .errors import FORMAT, INVALID_ARGUMENT, ArtifactError

# Rozsah typu float (32 bitu): nejvetsi konecna hodnota.
_FLOAT32_MAX = 3.4028234663852886e+38
# Nejvetsi hloubka vnoreni (stejna jako ctecka v C++).
_MAX_DEPTH = 200


def _pack_float(value: float) -> bytes:
    # Stejna podminka jako nlohmann/json: nejdriv rozsah, pak presny prevod tam a zpet.
    # NaN a nekonecno podminkou neprojdou -> float 64; -0.0 projde -> float 32.
    if -_FLOAT32_MAX <= value <= _FLOAT32_MAX and struct.unpack(">f", struct.pack(">f", value))[0] == value:
        return b"\xca" + struct.pack(">f", value)
    return b"\xcb" + struct.pack(">d", value)


def _container_header(count: int, short: int, wide16: int, wide32: int) -> bytes:
    if count <= 15:
        return bytes([short | count])
    if count <= 0xFFFF:
        return bytes([wide16]) + struct.pack(">H", count)
    if count <= 0xFFFFFFFF:
        return bytes([wide32]) + struct.pack(">I", count)
    raise ArtifactError(INVALID_ARGUMENT, "MessagePack cannot store a container with %d items" % count)


def _bin_header(size: int) -> bytes:
    if size <= 0xFF:
        return b"\xc4" + struct.pack(">B", size)
    if size <= 0xFFFF:
        return b"\xc5" + struct.pack(">H", size)
    if size <= 0xFFFFFFFF:
        return b"\xc6" + struct.pack(">I", size)
    raise ArtifactError(INVALID_ARGUMENT, "MessagePack cannot store a binary block of %d bytes (limit 4 GiB)" % size)


def _pack(value, write, packer, depth: int) -> None:
    # Hloubka se hlida u poli a map stejne jako ve ctecce C++ (ta precte nejvys 200 vnorenych urovni).
    if depth >= _MAX_DEPTH and isinstance(value, (dict, list, tuple, np.ndarray)):
        raise ArtifactError(INVALID_ARGUMENT, "value is nested deeper than %d levels" % _MAX_DEPTH)
    if value is None or isinstance(value, (bool, str)):
        try:
            write(packer.pack(value))
        except UnicodeEncodeError:
            raise ArtifactError(INVALID_ARGUMENT, "text cannot be encoded as UTF-8") from None
    elif isinstance(value, numbers.Integral):
        number = int(value)
        if number < INT_MIN or number > INT_MAX:
            raise ArtifactError(INVALID_ARGUMENT, "integer %d does not fit into 64 bits" % number)
        write(packer.pack(number))
    elif isinstance(value, numbers.Real):
        write(_pack_float(float(value)))
    elif isinstance(value, (bytes, bytearray, memoryview)):
        write(_bin_header(len(value)))
        if len(value) > 0:
            write(value)   # velky blok jde rovnou do souboru
    elif isinstance(value, np.ndarray):
        _pack(array_to_json(value), write, packer, depth)
    elif isinstance(value, dict):
        for key in value:
            if not isinstance(key, str):
                raise ArtifactError(INVALID_ARGUMENT, "object key %r is not a string" % (key,))
        write(_container_header(len(value), 0x80, 0xDE, 0xDF))
        for key in sorted(value, key=lambda name: name.encode("utf-8")):
            _pack(key, write, packer, depth + 1)
            _pack(value[key], write, packer, depth + 1)
    elif isinstance(value, (list, tuple)):
        write(_container_header(len(value), 0x90, 0xDC, 0xDD))
        for item in value:
            _pack(item, write, packer, depth + 1)
    else:
        raise ArtifactError(INVALID_ARGUMENT, "type %s cannot be stored in MessagePack" % type(value).__name__)


def pack(value, write) -> None:
    """Zapise hodnotu jako MessagePack postupnym volanim write(bajty).

    Hodnota: dict s textovymi klici, list / tuple, str, int, float, bool, None, bajty a pole
    numpy (to se zapise jako objekt {dtype, shape, data}). Chyba InvalidArgument: jiny typ,
    klic, ktery neni retezec, cele cislo mimo 64 bitu, blok nad 4 GiB.
    """
    _pack(value, write, msgpack.Packer(use_bin_type=True), 0)


def packb(value) -> bytes:
    """Zapise hodnotu do bajtu v pameti (pro mala data a testy)."""
    parts: list = []
    pack(value, lambda piece: parts.append(bytes(piece)))
    return b"".join(parts)


def unpackb(data):
    """Precte MessagePack z bajtu; cely vstup musi byt prave jedna hodnota. Blok "bin" se vrati
    jako bytes, mapa jako dict. Chyba Format: poskozena nebo zkracena data, data za koncem hodnoty."""
    try:
        return msgpack.unpackb(data, raw=False, strict_map_key=True)
    except Exception as error:   # balicek hlasi ruzne typy vyjimek (ValueError, ExtraData, ...)
        raise ArtifactError(FORMAT, "invalid or truncated msgpack data (%s)" % type(error).__name__) from None
