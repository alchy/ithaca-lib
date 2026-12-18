"""Python balicek `ithaca.cb11` nad sdilenou knihovnou `libithaca_cb11`.

Navrzeny po vzoru `requests`: pro bezne pouziti staci jedno zavolani bez rucni
spravy knihovny nebo ukazatelu; pro pokrocile rizeni je k dispozici `Cb11Library`.

Priklad:
    from ithaca import cb11

    reader = cb11.load_reader("var/cb11bin/reader.cb11bin")
    node_logits, none_logits = reader(batch)

    sv = cb11.load_searchview("var/cb11bin/searchview.cb11bin")
    q_vec = sv.encode_query(q_batch)

@component cb11-python
@purpose   Jednoduche, transparentni Python API pro jadro CB11 po vzoru knihovny requests.
@depends   -
"""

from __future__ import annotations

import threading
from pathlib import Path
from typing import Any

from ._native import (
    CB11_ABI_VERSION,
    CB11Status,
    Cb11Error,
    Cb11Library,
    Kg2Net,
    SearchViewNet,
    discover_library,
)

_LOCK = threading.Lock()
_DEFAULT_LIB: Cb11Library | None = None


def _default_lib(lib_path: str | Path | None = None) -> Cb11Library:
    """Vrati (a cachuje) vychozi instanci `Cb11Library`."""
    global _DEFAULT_LIB
    if lib_path is not None:
        return Cb11Library(lib_path)
    with _LOCK:
        if _DEFAULT_LIB is None:
            _DEFAULT_LIB = Cb11Library()
        return _DEFAULT_LIB


def info(lib_path: str | Path | None = None) -> dict[str, Any]:
    """Vrati zakladni diagnostiku nativni knihovny (ABI, BLAS backend, cesta)."""
    lib = _default_lib(lib_path)
    return {
        "abi_version": lib.abi_version,
        "blas": lib.blas_name(),
        "library": str(lib.path),
    }


def load_reader(weights: str | Path, *, lib_path: str | Path | None = None) -> Kg2Net:
    """Nacte nativni `Kg2Net` ze souboru `.cb11bin` (overi SHA-256, zero-copy mmap)."""
    return _default_lib(lib_path).open_kg2net(weights)


def load_searchview(
    weights: str | Path,
    *,
    out_dim: int = 192,
    lib_path: str | Path | None = None,
) -> SearchViewNet:
    """Nacte nativni `SearchViewNet` ze souboru `.cb11bin` (overi SHA-256, zero-copy mmap)."""
    return _default_lib(lib_path).open_svnet(weights, out_dim=out_dim)


__all__ = [
    "CB11_ABI_VERSION",
    "CB11Status",
    "Cb11Error",
    "Cb11Library",
    "Kg2Net",
    "SearchViewNet",
    "discover_library",
    "info",
    "load_reader",
    "load_searchview",
]
