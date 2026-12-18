"""Nativni ctypes vazba na sdilenou knihovnu `libithaca_cb11` (`cb11_c.h`).

@component cb11-python
@purpose   Nizkourovnova ctypes obalka pro `ithaca.cb11` (bez zavislosti na cffi, jen stdlib + numpy).
@depends   -
"""

from __future__ import annotations

import ctypes
import os
import sys
from enum import IntEnum
from pathlib import Path
from typing import Any

CB11_ABI_VERSION = 1


class CB11Status(IntEnum):
    OK = 0
    ERR_ARG = 1
    ERR_IO = 2
    ERR_FORMAT = 3
    ERR_OOM = 4
    ERR_VERSION = 5
    ERR_STATE = 6


class Cb11Error(RuntimeError):
    """Chyba vracena nativni knihovnou `libithaca_cb11`."""

    def __init__(self, op: str, status: int, detail: str = "") -> None:
        self.op = op
        self.status = CB11Status(status) if status in CB11Status._value2member_map_ else status
        msg = f"{op} failed (status={self.status!r})"
        if detail:
            msg += f": {detail}"
        super().__init__(msg)


def _platform_lib_names() -> tuple[str, ...]:
    if sys.platform == "darwin":
        return ("libithaca_cb11.dylib",)
    if sys.platform == "win32":
        return ("ithaca_cb11.dll", "libithaca_cb11.dll")
    return ("libithaca_cb11.so",)


def discover_library(explicit_path: str | Path = "") -> Path | None:
    """Najde zkompilovanou `libithaca_cb11.{dylib,so,dll}` (CB11_LIBRARY, CB11_CORE_LIB_PATH nebo build/cb11)."""
    raw_explicit = str(explicit_path).strip()
    for raw in (
        os.environ.get("CB11_LIBRARY", "").strip(),
        os.environ.get("CB11_CORE_LIB_PATH", "").strip(),
        raw_explicit,
    ):
        if raw:
            p = Path(raw).expanduser()
            if p.is_file():
                return p
            if p.is_dir():
                for name in _platform_lib_names():
                    cand = p / name
                    if cand.is_file():
                        return cand
            return None

    repo_root = Path(__file__).resolve().parents[3]
    for d in (repo_root / "build" / "cb11", repo_root / "build" / "lib", repo_root / "build"):
        if not d.is_dir():
            continue
        for name in _platform_lib_names():
            cand = d / name
            if cand.is_file():
                return cand
    return None


class _Kg2BatchC(ctypes.Structure):
    _fields_ = [
        ("B", ctypes.c_uint32),
        ("nq", ctypes.c_uint32),
        ("S", ctypes.c_uint32),
        ("L", ctypes.c_uint32),
        ("nf", ctypes.c_uint32),
        ("q_upos", ctypes.c_void_p),
        ("q_drel", ctypes.c_void_p),
        ("q_sub", ctypes.c_void_p),
        ("q_feats", ctypes.c_void_p),
        ("q_depth", ctypes.c_void_p),
        ("q_kinds", ctypes.c_void_p),
        ("q_hole", ctypes.c_void_p),
        ("q_whrel", ctypes.c_void_p),
        ("q_rel", ctypes.c_void_p),
        ("q_mask", ctypes.c_void_p),
        ("k_upos", ctypes.c_void_p),
        ("k_drel", ctypes.c_void_p),
        ("k_sub", ctypes.c_void_p),
        ("k_feats", ctypes.c_void_p),
        ("k_depth", ctypes.c_void_p),
        ("k_kinds", ctypes.c_void_p),
        ("k_rank", ctypes.c_void_p),
        ("k_pos", ctypes.c_void_p),
        ("k_topic", ctypes.c_void_p),
        ("k_rel", ctypes.c_void_p),
        ("k_mask", ctypes.c_void_p),
        ("k_answer", ctypes.c_void_p),
        ("k_sent_num", ctypes.c_void_p),
        ("match", ctypes.c_void_p),
    ]


class _SvQBatchC(ctypes.Structure):
    _fields_ = [
        ("B", ctypes.c_uint32),
        ("L", ctypes.c_uint32),
        ("vec", ctypes.c_void_p),
        ("upos", ctypes.c_void_p),
        ("drel", ctypes.c_void_p),
        ("hole", ctypes.c_void_p),
        ("seg", ctypes.c_void_p),
        ("idf", ctypes.c_void_p),
        ("mask", ctypes.c_void_p),
    ]


class _SvSBatchC(ctypes.Structure):
    _fields_ = [
        ("B", ctypes.c_uint32),
        ("L", ctypes.c_uint32),
        ("vec", ctypes.c_void_p),
        ("upos", ctypes.c_void_p),
        ("drel", ctypes.c_void_p),
        ("kinds", ctypes.c_void_p),
        ("frame", ctypes.c_void_p),
        ("idf", ctypes.c_void_p),
        ("mask", ctypes.c_void_p),
    ]


class Cb11Library:
    """Vstupni bod do nativni knihovny `libithaca_cb11`."""

    def __init__(self, lib_path: str | Path | None = None) -> None:
        resolved = discover_library(lib_path or "")
        if resolved is None:
            raise FileNotFoundError(
                "libithaca_cb11 nenalezena (sestav ithaca-lib s -DITHACA_LIB_WITH_CB11=ON "
                "nebo nastav CB11_LIBRARY)."
            )
        self.path = resolved
        self._c = ctypes.CDLL(str(resolved))
        self._bind()
        abi = int(self._c.cb11_abi_version())
        if abi != CB11_ABI_VERSION:
            raise Cb11Error("cb11_abi_version", CB11Status.ERR_VERSION, f"expected {CB11_ABI_VERSION}, got {abi}")
        self.abi_version = abi

    def _bind(self) -> None:
        c = self._c
        c.cb11_abi_version.argtypes = []
        c.cb11_abi_version.restype = ctypes.c_uint32
        c.cb11_last_error.argtypes = []
        c.cb11_last_error.restype = ctypes.c_char_p
        c.cb11_blas_name.argtypes = []
        c.cb11_blas_name.restype = ctypes.c_char_p

        c.cb11_kg2net_open.argtypes = [ctypes.c_char_p, ctypes.POINTER(ctypes.c_void_p)]
        c.cb11_kg2net_open.restype = ctypes.c_int
        c.cb11_kg2net_destroy.argtypes = [ctypes.c_void_p]
        c.cb11_kg2net_destroy.restype = None
        c.cb11_kg2net_forward.argtypes = [
            ctypes.c_void_p,
            ctypes.c_void_p,
            ctypes.POINTER(_Kg2BatchC),
            ctypes.POINTER(ctypes.c_float),
            ctypes.POINTER(ctypes.c_float),
        ]
        c.cb11_kg2net_forward.restype = ctypes.c_int

        c.cb11_svnet_open.argtypes = [ctypes.c_char_p, ctypes.POINTER(ctypes.c_void_p)]
        c.cb11_svnet_open.restype = ctypes.c_int
        c.cb11_svnet_destroy.argtypes = [ctypes.c_void_p]
        c.cb11_svnet_destroy.restype = None
        c.cb11_svnet_encode_q.argtypes = [
            ctypes.c_void_p,
            ctypes.POINTER(_SvQBatchC),
            ctypes.POINTER(ctypes.c_float),
        ]
        c.cb11_svnet_encode_q.restype = ctypes.c_int
        c.cb11_svnet_encode_s.argtypes = [
            ctypes.c_void_p,
            ctypes.c_void_p,
            ctypes.POINTER(_SvSBatchC),
            ctypes.POINTER(ctypes.c_float),
        ]
        c.cb11_svnet_encode_s.restype = ctypes.c_int

    def last_error(self) -> str:
        raw = self._c.cb11_last_error()
        return raw.decode("utf-8", errors="replace") if raw else ""

    def blas_name(self) -> str:
        raw = self._c.cb11_blas_name()
        return raw.decode("utf-8", errors="replace") if raw else "unknown"

    def check(self, op: str, rc: int) -> None:
        if rc != CB11Status.OK:
            raise Cb11Error(op, rc, self.last_error())

    def open_kg2net(self, cb11bin_path: str | Path) -> "Kg2Net":
        return Kg2Net(self, Path(cb11bin_path))

    def open_svnet(self, cb11bin_path: str | Path, out_dim: int = 192) -> "SearchViewNet":
        return SearchViewNet(self, Path(cb11bin_path), out_dim=out_dim)


class Kg2Net:
    """RAII kontextovy manazer pro nativni `Kg2Net` nad `.cb11bin`."""

    def __init__(self, lib: Cb11Library, cb11bin_path: Path) -> None:
        self._lib = lib
        self._handle = ctypes.c_void_p()
        rc = lib._c.cb11_kg2net_open(str(cb11bin_path).encode("utf-8"), ctypes.byref(self._handle))
        lib.check("cb11_kg2net_open", rc)

    def __enter__(self) -> "Kg2Net":
        return self

    def __exit__(self, *_exc: object) -> None:
        self.close()

    def close(self) -> None:
        if self._handle:
            self._lib._c.cb11_kg2net_destroy(self._handle)
            self._handle = ctypes.c_void_p()

    def __del__(self) -> None:
        self.close()

    def __call__(self, batch: dict[str, Any]) -> tuple[Any, Any]:
        return self.forward(batch)

    def predict(self, batch: dict[str, Any]) -> tuple[Any, Any]:
        return self.forward(batch)

    def forward(self, batch: dict[str, Any]) -> tuple[Any, Any]:
        import numpy as np

        def _c(key: str, dtype: Any) -> Any:
            val = batch[key]
            if hasattr(val, "detach"):
                val = val.detach().cpu().numpy()
            return np.ascontiguousarray(val, dtype=dtype)

        a = {
            "q_upos": _c("q_upos", np.int64),
            "q_drel": _c("q_drel", np.int64),
            "q_sub": _c("q_sub", np.int64),
            "q_feats": _c("q_feats", np.int64),
            "q_depth": _c("q_depth", np.int64),
            "q_kinds": _c("q_kinds", np.float32),
            "q_hole": _c("q_hole", np.int64),
            "q_whrel": _c("q_whrel", np.int64),
            "q_rel": _c("q_rel", np.int64),
            "q_mask": _c("q_mask", np.uint8),
            "k_upos": _c("k_upos", np.int64),
            "k_drel": _c("k_drel", np.int64),
            "k_sub": _c("k_sub", np.int64),
            "k_feats": _c("k_feats", np.int64),
            "k_depth": _c("k_depth", np.int64),
            "k_kinds": _c("k_kinds", np.float32),
            "k_rank": _c("k_rank", np.int64),
            "k_pos": _c("k_pos", np.int64),
            "k_topic": _c("k_topic", np.int64),
            "k_rel": _c("k_rel", np.int64),
            "k_mask": _c("k_mask", np.uint8),
            "k_answer": _c("k_answer", np.uint8),
            "k_sent_num": _c("k_sent_num", np.float32),
            "match": _c("match", np.float32),
        }
        B, S, L = a["k_upos"].shape
        nq = a["q_upos"].shape[1]
        nf = a["q_feats"].shape[2]
        c_batch = _Kg2BatchC(
            B, nq, S, L, nf,
            a["q_upos"].ctypes.data, a["q_drel"].ctypes.data, a["q_sub"].ctypes.data, a["q_feats"].ctypes.data,
            a["q_depth"].ctypes.data, a["q_kinds"].ctypes.data, a["q_hole"].ctypes.data, a["q_whrel"].ctypes.data,
            a["q_rel"].ctypes.data, a["q_mask"].ctypes.data,
            a["k_upos"].ctypes.data, a["k_drel"].ctypes.data, a["k_sub"].ctypes.data, a["k_feats"].ctypes.data,
            a["k_depth"].ctypes.data, a["k_kinds"].ctypes.data, a["k_rank"].ctypes.data, a["k_pos"].ctypes.data,
            a["k_topic"].ctypes.data, a["k_rel"].ctypes.data, a["k_mask"].ctypes.data, a["k_answer"].ctypes.data,
            a["k_sent_num"].ctypes.data, a["match"].ctypes.data,
        )
        out_node = np.empty((B, S * L), dtype=np.float32)
        out_none = np.empty((B,), dtype=np.float32)
        rc = self._lib._c.cb11_kg2net_forward(
            self._handle,
            None,
            ctypes.byref(c_batch),
            out_node.ctypes.data_as(ctypes.POINTER(ctypes.c_float)),
            out_none.ctypes.data_as(ctypes.POINTER(ctypes.c_float)),
        )
        self._lib.check("cb11_kg2net_forward", rc)
        return out_node, out_none


class SearchViewNet:
    """RAII kontextovy manazer pro nativni `SearchViewNet` nad `.cb11bin`."""

    def __init__(self, lib: Cb11Library, cb11bin_path: Path, out_dim: int = 192) -> None:
        self._lib = lib
        self._out_dim = int(out_dim)
        self._handle = ctypes.c_void_p()
        rc = lib._c.cb11_svnet_open(str(cb11bin_path).encode("utf-8"), ctypes.byref(self._handle))
        lib.check("cb11_svnet_open", rc)

    def __enter__(self) -> "SearchViewNet":
        return self

    def __exit__(self, *_exc: object) -> None:
        self.close()

    def close(self) -> None:
        if self._handle:
            self._lib._c.cb11_svnet_destroy(self._handle)
            self._handle = ctypes.c_void_p()

    def __del__(self) -> None:
        self.close()

    def encode_query(self, batch: dict[str, Any]) -> Any:
        return self.encode_q(batch)

    def encode_sentence(self, batch: dict[str, Any]) -> Any:
        return self.encode_s(batch)

    def encode_q(self, pad_np: dict[str, Any]) -> Any:
        import numpy as np

        vec = np.ascontiguousarray(pad_np["vec"], dtype=np.float32)
        upos = np.ascontiguousarray(pad_np["upos"], dtype=np.int64)
        drel = np.ascontiguousarray(pad_np["drel"], dtype=np.int64)
        hole = np.ascontiguousarray(pad_np["hole"], dtype=np.int64)
        seg = np.ascontiguousarray(pad_np["seg"], dtype=np.int64)
        idf = np.ascontiguousarray(pad_np["idf"], dtype=np.float32)
        mask = np.ascontiguousarray(pad_np["mask"], dtype=np.uint8)
        B, L = upos.shape
        qb = _SvQBatchC(B, L, vec.ctypes.data, upos.ctypes.data, drel.ctypes.data,
                        hole.ctypes.data, seg.ctypes.data, idf.ctypes.data, mask.ctypes.data)
        out = np.empty((B, self._out_dim), dtype=np.float32)
        rc = self._lib._c.cb11_svnet_encode_q(
            self._handle, ctypes.byref(qb), out.ctypes.data_as(ctypes.POINTER(ctypes.c_float))
        )
        self._lib.check("cb11_svnet_encode_q", rc)
        return out

    def encode_s(self, pad_np: dict[str, Any]) -> Any:
        import numpy as np

        vec = np.ascontiguousarray(pad_np["vec"], dtype=np.float32)
        upos = np.ascontiguousarray(pad_np["upos"], dtype=np.int64)
        drel = np.ascontiguousarray(pad_np["drel"], dtype=np.int64)
        kinds = np.ascontiguousarray(pad_np["kinds"], dtype=np.float32)
        frame = np.ascontiguousarray(pad_np["frame"], dtype=np.int64)
        idf = np.ascontiguousarray(pad_np["idf"], dtype=np.float32)
        mask = np.ascontiguousarray(pad_np["mask"], dtype=np.uint8)
        B, L = upos.shape
        sb = _SvSBatchC(B, L, vec.ctypes.data, upos.ctypes.data, drel.ctypes.data,
                        kinds.ctypes.data, frame.ctypes.data, idf.ctypes.data, mask.ctypes.data)
        out = np.empty((B, self._out_dim), dtype=np.float32)
        rc = self._lib._c.cb11_svnet_encode_s(
            self._handle, None, ctypes.byref(sb), out.ctypes.data_as(ctypes.POINTER(ctypes.c_float))
        )
        self._lib.check("cb11_svnet_encode_s", rc)
        return out
