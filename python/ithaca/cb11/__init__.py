"""Python balicek `ithaca.cb11` nad sdilenou knihovnou `libithaca_cb11`.

Navrzeny po vzoru `requests`: pro bezne pouziti staci jedno zavolani bez rucni
spravy knihovny nebo ukazatelu; pro pokrocile rizeni je k dispozici `Cb11Library`
a `Executor`.

Priklad:
    >>> import ithaca.cb11 as cb11
    >>> with cb11.load_searchview("var/cb11bin/searchview.cb11bin", threads=4) as sv:
    ...     print("Embedding dim:", sv.out_dim)
    ...     q_vec = sv.encode_query(q_batch)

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
    ArrayLike,
    CB11FragmentId,
    CB11Status,
    Cb11Error,
    Cb11Library,
    Executor,
    Kg2Batch,
    Kg2Net,
    LibraryInfo,
    SearchViewNet,
    SearchViewQBatch,
    SearchViewSBatch,
    SentView,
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


def info(lib_path: str | Path | None = None) -> LibraryInfo:
    """Vrati zakladni diagnostiku nativni knihovny (ABI, BLAS backend, cesta, fragmenty)."""
    lib = _default_lib(lib_path)
    return {
        "abi_version": lib.abi_version,
        "blas": lib.blas_name(),
        "library": str(lib.path),
        "fragments": sorted(lib.available_fragments),
    }


def load_reader(
    weights: str | Path,
    *,
    threads: int | None = None,
    executor: Executor | None = None,
    lib_path: str | Path | None = None,
) -> Kg2Net:
    """Nacte nativni `Kg2Net` ze souboru `.cb11bin` (overi SHA-256, zero-copy mmap)."""
    lib = _default_lib(lib_path)
    owns_exec = False
    if executor is None and threads is not None:
        executor = Executor(threads=threads, lib=lib)
        owns_exec = True
    return Kg2Net(lib, Path(weights), executor=executor, _owns_executor=owns_exec)


def load_searchview(
    weights: str | Path,
    *,
    out_dim: int | None = None,
    threads: int | None = None,
    executor: Executor | None = None,
    lib_path: str | Path | None = None,
) -> SearchViewNet:
    """Nacte nativni `SearchViewNet` ze souboru `.cb11bin` s automatickym `out_dim` z C ABI."""
    lib = _default_lib(lib_path)
    owns_exec = False
    if executor is None and threads is not None:
        executor = Executor(threads=threads, lib=lib)
        owns_exec = True
    return SearchViewNet(lib, Path(weights), out_dim=out_dim, executor=executor, _owns_executor=owns_exec)


def extract_span(
    sent: SentView,
    hole: int,
    anchor_mask: ArrayLike,
    *,
    lib_path: str | Path | None = None,
) -> list[int]:
    """Extrahuje indexy tokenu odpovedniho spanu nad grafem vety."""
    return _default_lib(lib_path).extract_span(sent, hole, anchor_mask)


def metrics(lib_path: str | Path | None = None) -> dict[str, Any]:
    """Vrati lock-free snimek nativnich telemetrickych citacu `libithaca_cb11`."""
    return _default_lib(lib_path).metrics()


def reset_metrics(lib_path: str | Path | None = None) -> None:
    """Vynuluje kumulativni telemetricke citace `libithaca_cb11`."""
    _default_lib(lib_path).reset_metrics()


__all__ = [
    "ArrayLike",
    "CB11_ABI_VERSION",
    "CB11FragmentId",
    "CB11Status",
    "Cb11Error",
    "Cb11Library",
    "Executor",
    "Kg2Batch",
    "Kg2Net",
    "LibraryInfo",
    "SearchViewNet",
    "SearchViewQBatch",
    "SearchViewSBatch",
    "SentView",
    "discover_library",
    "extract_span",
    "info",
    "load_reader",
    "load_searchview",
    "metrics",
    "reset_metrics",
]
