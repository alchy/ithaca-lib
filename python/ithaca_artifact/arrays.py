"""Ciselne pole numpy <-> objekt {dtype, shape, data}.

@component artifact-python
@purpose Prevod pole numpy na objekt {dtype, shape, data} s binarnim blokem a zpet (stejny tvar jako io/ndarray.h v C++).
@depends -

Blok "data" je souvisly, po radcich (posledni rozmer se meni nejrychleji), little-endian a ma
soucin(shape) x velikost(dtype) bajtu. Prazdny `shape` je skalar (1 prvek).
"""
from __future__ import annotations

import numpy as np

from .errors import FORMAT, INVALID_ARGUMENT, ArtifactError

# Jmena typu v souboru (stejna jako io::dtypeName v C++).
DTYPE_NAMES = ("uint8", "int8", "uint16", "int16", "uint32", "int32", "uint64", "int64", "float32", "float64")


def array_to_json(array) -> dict:
    """Prevede pole numpy na {dtype, shape, data}. Blok dat se pokud mozno nekopiruje
    (pohled do pameti pole); pole proto do zapisu nemen.
    Chyba InvalidArgument: typ prvku, ktery format nezna (bool, float16, complex, object ...)."""
    array = np.asarray(array)
    name = array.dtype.name
    if name not in DTYPE_NAMES:
        raise ArtifactError(INVALID_ARGUMENT, "array dtype %s is not supported (use one of %s)" % (name, ", ".join(DTYPE_NAMES)))
    # Souvisle, po radcich, little-endian (na little-endian stroji bez kopie).
    contiguous = np.ascontiguousarray(array, dtype=array.dtype.newbyteorder("<"))
    # memoryview neumi pole s nulovym rozmerem -> prazdny blok.
    data = memoryview(contiguous.reshape(-1)).cast("B") if contiguous.size > 0 else b""
    return {"dtype": name, "shape": [int(n) for n in array.shape], "data": data}


def is_array_json(value) -> bool:
    """Je hodnota objekt tvaru {dtype: text, shape: seznam, data: bajty}?"""
    return (isinstance(value, dict) and isinstance(value.get("dtype"), str) and isinstance(value.get("shape"), list)
            and isinstance(value.get("data"), (bytes, bytearray, memoryview)))


def array_from_json(value, copy: bool = False):
    """Prevede objekt {dtype, shape, data} na pole numpy. Bez `copy` je pole jen pro cteni a
    sdili pamet s blokem dat (zadna kopie); s `copy` je vlastni a da se menit.
    Chyba Format: chybi pole, neznamy dtype, zaporny rozmer, velikost bloku neodpovida."""
    if not is_array_json(value):
        raise ArtifactError(FORMAT, "array object needs dtype (string), shape (array) and data (binary)")
    name = value["dtype"]
    if name not in DTYPE_NAMES:
        raise ArtifactError(FORMAT, "unknown array dtype '%s'" % name)
    shape = value["shape"]
    count = 1
    for dim in shape:
        if isinstance(dim, bool) or not isinstance(dim, int) or dim < 0:
            raise ArtifactError(FORMAT, "array shape must contain non-negative integers")
        count *= dim
    dtype = np.dtype(name).newbyteorder("<")
    data = value["data"]
    if count * dtype.itemsize != len(data):
        raise ArtifactError(FORMAT, "array data has %d bytes, which does not match its shape and dtype %s" % (len(data), name))
    array = np.frombuffer(data, dtype=dtype, count=count).reshape(shape)
    return array.copy() if copy else array


def decode_arrays(value, copy: bool = False):
    """Projde dekodovanou prilohu a kazdy objekt {dtype, shape, data} nahradi polem numpy."""
    if is_array_json(value):
        return array_from_json(value, copy)
    if isinstance(value, dict):
        return {key: decode_arrays(item, copy) for key, item in value.items()}
    if isinstance(value, list):
        return [decode_arrays(item, copy) for item in value]
    return value
