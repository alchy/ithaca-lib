"""Nativni ctypes vazba na sdilenou knihovnu `libithaca_cb11` (`cb11_c.h`).

@component cb11-python
@purpose   Jediny zdroj pravdy (SSOT) pro C11 ABI `libithaca_cb11` (stdlib + numpy, duck-typing torch.Tensor).
@depends   -
"""

from __future__ import annotations

import ctypes
import json
import os
import sys
import weakref
from enum import IntEnum
from pathlib import Path
from typing import Any, Mapping, TypedDict

CB11_ABI_VERSION = 1

ArrayLike = Any  # numpy.ndarray nebo torch.Tensor (s metodou .detach().cpu().numpy())


class LibraryInfo(TypedDict):
    abi_version: int
    blas: str
    library: str
    fragments: list[str]


class Kg2Batch(TypedDict):
    q_upos: ArrayLike       # int64   [B, nq]
    q_drel: ArrayLike       # int64   [B, nq]
    q_sub: ArrayLike        # int64   [B, nq]
    q_feats: ArrayLike      # int64   [B, nq, nf]
    q_depth: ArrayLike      # int64   [B, nq]
    q_kinds: ArrayLike      # float32 [B, nq, n_kinds]
    q_hole: ArrayLike       # int64   [B, nq]
    q_whrel: ArrayLike      # int64   [B, nq]
    q_rel: ArrayLike        # int64   [B, nq, nq]
    q_mask: ArrayLike       # uint8   [B, nq]
    k_upos: ArrayLike       # int64   [B, S, L]
    k_drel: ArrayLike       # int64   [B, S, L]
    k_sub: ArrayLike        # int64   [B, S, L]
    k_feats: ArrayLike      # int64   [B, S, L, nf]
    k_depth: ArrayLike      # int64   [B, S, L]
    k_kinds: ArrayLike      # float32 [B, S, L, n_kinds]
    k_rank: ArrayLike       # int64   [B, S, L]
    k_pos: ArrayLike        # int64   [B, S, L]
    k_topic: ArrayLike      # int64   [B, S, L]
    k_rel: ArrayLike        # int64   [B, S, L, L]
    k_mask: ArrayLike       # uint8   [B, S, L]
    k_answer: ArrayLike     # uint8   [B, S, L]
    k_sent_num: ArrayLike   # float32 [B, S, L]
    match: ArrayLike        # float32 [B, S, L, n_match]


class SearchViewQBatch(TypedDict):
    vec: ArrayLike          # float32 [B, L, vec_dim]
    upos: ArrayLike         # int64   [B, L]
    drel: ArrayLike         # int64   [B, L]
    hole: ArrayLike         # int64   [B, L]
    seg: ArrayLike          # int64   [B, L]
    idf: ArrayLike          # float32 [B, L]
    mask: ArrayLike         # uint8   [B, L]


class SearchViewSBatch(TypedDict):
    vec: ArrayLike          # float32 [B, L, vec_dim]
    upos: ArrayLike         # int64   [B, L]
    drel: ArrayLike         # int64   [B, L]
    kinds: ArrayLike        # float32 [B, L, n_kinds]
    frame: ArrayLike        # int64   [B, L]
    idf: ArrayLike          # float32 [B, L]
    mask: ArrayLike         # uint8   [B, L]


class SentView(TypedDict):
    upos: ArrayLike         # int32   [N]
    dep: ArrayLike          # int32   [N]
    sub: ArrayLike          # int32   [N]
    head: ArrayLike         # int32   [N]
    space_after: ArrayLike  # uint8   [N]


class CB11Status(IntEnum):
    OK = 0
    ERR_ARG = 1
    ERR_IO = 2
    ERR_FORMAT = 3
    ERR_OOM = 4
    ERR_VERSION = 5
    ERR_STATE = 6


class CB11FragmentId(IntEnum):
    KG2NET = 0
    SVNET_Q = 1
    SVNET_S = 2
    SPAN = 3
    COUNT = 4


class CB11LogLevel(IntEnum):
    DEBUG = 0
    INFO = 1
    WARN = 2
    ERROR = 3
    FATAL = 4
    OFF = 5


_FRAGMENT_NAMES: tuple[str, ...] = ("kg2net", "svnet_q", "svnet_s", "span")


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


def _resolve_candidate(raw: str) -> Path | None:
    p = Path(raw).expanduser()
    if p.is_file():
        return p
    if p.is_dir():
        for name in _platform_lib_names():
            cand = p / name
            if cand.is_file():
                return cand
    return None


def discover_library(explicit_path: str | Path | None = None) -> Path | None:
    """Vyhleda `libithaca_cb11.{dylib,so,dll}` v deterministickem poradi priority.

    Priorita:
      1. `explicit_path` (pokud je predan a neprazdny; neexistuje-li, vraci `None` bez ticheho fallbacku)
      2. promenna prostredi `CB11_LIBRARY`
      3. promenna prostredi `CB11_CORE_LIB_PATH`
      4. standardni build adresare `<ithaca-lib>/build/{cb11,lib,.}`
    """
    raw_explicit = "" if explicit_path is None else str(explicit_path).strip()
    if raw_explicit:
        return _resolve_candidate(raw_explicit)

    for env_key in ("CB11_LIBRARY", "CB11_CORE_LIB_PATH"):
        raw = os.environ.get(env_key, "").strip()
        if raw:
            return _resolve_candidate(raw)

    repo_root = Path(__file__).resolve().parents[3]
    for d in (repo_root / "build" / "cb11", repo_root / "build" / "lib", repo_root / "build"):
        if not d.is_dir():
            continue
        for name in _platform_lib_names():
            cand = d / name
            if cand.is_file():
                return cand
    return None


def _as_c_array(
    val: ArrayLike,
    dtype: Any,
    *,
    key: str,
    expected_ndim: int,
) -> Any:
    """Prevede numpy.ndarray nebo torch.Tensor na C-souvisle pole a overi dimenzionalitu."""
    import numpy as np

    if hasattr(val, "detach"):
        val = val.detach().cpu().numpy()
    arr = np.ascontiguousarray(val, dtype=dtype)
    if arr.ndim != expected_ndim:
        raise ValueError(
            f"Batch field {key!r} must have ndim={expected_ndim}, got shape={arr.shape} (ndim={arr.ndim})"
        )
    return arr


def _check_required_keys(batch: Mapping[str, Any], required: tuple[str, ...], *, op: str) -> None:
    missing = [k for k in required if k not in batch]
    if missing:
        raise KeyError(f"{op}: missing required batch keys: {', '.join(missing)}")


def _parse_config_json(raw: bytes | None) -> dict[str, Any]:
    if not raw:
        return {}
    text = raw.decode("utf-8", errors="replace").strip()
    if not text:
        return {}
    try:
        parsed = json.loads(text)
    except json.JSONDecodeError:
        return {}
    return parsed if isinstance(parsed, dict) else {}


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


class _SentViewC(ctypes.Structure):
    _fields_ = [
        ("n_tokens", ctypes.c_uint32),
        ("upos", ctypes.c_void_p),
        ("dep", ctypes.c_void_p),
        ("sub", ctypes.c_void_p),
        ("head", ctypes.c_void_p),
        ("space_after", ctypes.c_void_p),
    ]


class _FragmentMetricsC(ctypes.Structure):
    _fields_ = [
        ("calls", ctypes.c_uint64),
        ("errors", ctypes.c_uint64),
        ("total_ns", ctypes.c_uint64),
        ("max_ns", ctypes.c_uint64),
        ("active_now", ctypes.c_uint32),
        ("reserved", ctypes.c_uint32),
    ]


class _MetricsSnapshotC(ctypes.Structure):
    _fields_ = [
        ("abi_version", ctypes.c_uint32),
        ("active_threads", ctypes.c_uint32),
        ("uptime_ns", ctypes.c_uint64),
        ("fragments", _FragmentMetricsC * CB11FragmentId.COUNT),
        ("last_fragment_id", ctypes.c_uint32),
        ("reserved", ctypes.c_uint32),
    ]


class Cb11Library:
    """Vstupni bod do nativni knihovny `libithaca_cb11`."""

    def __init__(self, lib_path: str | Path | None = None) -> None:
        resolved = discover_library(lib_path)
        if resolved is None:
            raise FileNotFoundError(
                "libithaca_cb11 nenalezena. Sestav ithaca-lib:\n"
                "  cmake -S ../ithaca-lib -B ../ithaca-lib/build -DITHACA_LIB_WITH_CB11=ON "
                "&& cmake --build ../ithaca-lib/build --target ithaca_cb11_shared\n"
                "nebo nastav CB11_LIBRARY / CB11_CORE_LIB_PATH."
            )
        self.path = resolved
        self._c = ctypes.CDLL(str(resolved))
        self.available_fragments: set[str] = set()
        self._bind()
        abi = int(self._c.cb11_abi_version())
        if abi != CB11_ABI_VERSION:
            raise Cb11Error("cb11_abi_version", CB11Status.ERR_VERSION, f"expected {CB11_ABI_VERSION}, got {abi}")
        self.abi_version = abi

    @property
    def cdll(self) -> ctypes.CDLL:
        """Zpetne-kompatibilni alias pro vnitrni `ctypes.CDLL`."""
        return self._c

    def _bind(self) -> None:
        c = self._c
        c.cb11_abi_version.argtypes = []
        c.cb11_abi_version.restype = ctypes.c_uint32
        c.cb11_last_error.argtypes = []
        c.cb11_last_error.restype = ctypes.c_char_p
        if hasattr(c, "cb11_blas_name"):
            c.cb11_blas_name.argtypes = []
            c.cb11_blas_name.restype = ctypes.c_char_p

        fragment_specs: dict[str, list[tuple[str, list[Any], Any]]] = {
            "exec": [
                ("cb11_exec_create", [ctypes.c_uint32, ctypes.POINTER(ctypes.c_void_p)], ctypes.c_int),
                ("cb11_exec_destroy", [ctypes.c_void_p], None),
            ],
            "net_kg2": [
                ("cb11_kg2net_open", [ctypes.c_char_p, ctypes.POINTER(ctypes.c_void_p)], ctypes.c_int),
                ("cb11_kg2net_destroy", [ctypes.c_void_p], None),
                (
                    "cb11_kg2net_forward",
                    [
                        ctypes.c_void_p,
                        ctypes.c_void_p,
                        ctypes.POINTER(_Kg2BatchC),
                        ctypes.POINTER(ctypes.c_float),
                        ctypes.POINTER(ctypes.c_float),
                    ],
                    ctypes.c_int,
                ),
            ],
            "net_sv": [
                ("cb11_svnet_open", [ctypes.c_char_p, ctypes.POINTER(ctypes.c_void_p)], ctypes.c_int),
                ("cb11_svnet_destroy", [ctypes.c_void_p], None),
                (
                    "cb11_svnet_encode_q",
                    [ctypes.c_void_p, ctypes.POINTER(_SvQBatchC), ctypes.POINTER(ctypes.c_float)],
                    ctypes.c_int,
                ),
                (
                    "cb11_svnet_encode_s",
                    [ctypes.c_void_p, ctypes.c_void_p, ctypes.POINTER(_SvSBatchC), ctypes.POINTER(ctypes.c_float)],
                    ctypes.c_int,
                ),
            ],
            "graph": [
                (
                    "cb11_extract_span",
                    [
                        ctypes.POINTER(_SentViewC),
                        ctypes.c_int32,
                        ctypes.POINTER(ctypes.c_uint8),
                        ctypes.POINTER(ctypes.c_int32),
                        ctypes.POINTER(ctypes.c_uint32),
                    ],
                    ctypes.c_int,
                ),
            ],
        }
        for frag, specs in fragment_specs.items():
            if all(hasattr(c, fn_name) for fn_name, _, _ in specs):
                for fn_name, argtypes, restype in specs:
                    fn = getattr(c, fn_name)
                    fn.argtypes = argtypes
                    fn.restype = restype
                self.available_fragments.add(frag)

        # Aditivni introspekcni, telemetricke a logovaci symboly (volitelne pro zpetnou kompatibilitu)
        optional_specs: list[tuple[str, list[Any], Any]] = [
            ("cb11_svnet_out_dim", [ctypes.c_void_p], ctypes.c_uint32),
            ("cb11_kg2net_config_json", [ctypes.c_void_p], ctypes.c_char_p),
            ("cb11_svnet_config_json", [ctypes.c_void_p], ctypes.c_char_p),
            ("cb11_metrics_snapshot", [ctypes.POINTER(_MetricsSnapshotC)], ctypes.c_int),
            ("cb11_metrics_reset", [], None),
            ("cb11_log_write", [ctypes.c_int, ctypes.c_char_p, ctypes.c_char_p], None),
            ("cb11_log_set_level", [ctypes.c_int], None),
            ("cb11_log_open_file", [ctypes.c_char_p], ctypes.c_int),
            ("cb11_log_close_file", [], None),
        ]
        for fn_name, argtypes, restype in optional_specs:
            if hasattr(c, fn_name):
                fn = getattr(c, fn_name)
                fn.argtypes = argtypes
                fn.restype = restype

    def has_fragment(self, name: str) -> bool:
        return name in self.available_fragments

    def last_error(self) -> str:
        raw = self._c.cb11_last_error()
        return raw.decode("utf-8", errors="replace") if raw else ""

    def blas_name(self) -> str:
        if not hasattr(self._c, "cb11_blas_name"):
            return "unknown"
        raw = self._c.cb11_blas_name()
        return raw.decode("utf-8", errors="replace") if raw else "unknown"

    def check(self, op: str, rc: int) -> None:
        if rc != CB11Status.OK:
            raise Cb11Error(op, rc, self.last_error())

    def create_executor(self, threads: int = 0) -> Executor:
        return Executor(threads=threads, lib=self)

    def open_kg2net(self, cb11bin_path: str | Path, *, executor: Executor | None = None) -> Kg2Net:
        return Kg2Net(self, Path(cb11bin_path), executor=executor)

    def open_svnet(
        self,
        cb11bin_path: str | Path,
        *,
        out_dim: int | None = None,
        executor: Executor | None = None,
    ) -> SearchViewNet:
        return SearchViewNet(self, Path(cb11bin_path), out_dim=out_dim, executor=executor)

    def extract_span(self, sent: SentView, hole: int, anchor_mask: ArrayLike) -> list[int]:
        return _extract_span_with_lib(self, sent, hole, anchor_mask)

    def metrics(self) -> dict[str, Any]:
        """Vrati lock-free snimek nativnich telemetrickych citacu `libithaca_cb11`."""
        if not hasattr(self._c, "cb11_metrics_snapshot"):
            raise Cb11Error("cb11_metrics_snapshot", CB11Status.ERR_VERSION, "library lacks telemetry symbols")
        snap = _MetricsSnapshotC()
        rc = self._c.cb11_metrics_snapshot(ctypes.byref(snap))
        self.check("cb11_metrics_snapshot", rc)

        fragments: dict[str, dict[str, Any]] = {}
        total_calls = 0
        total_errors = 0
        total_ns = 0
        for idx, name in enumerate(_FRAGMENT_NAMES):
            fm = snap.fragments[idx]
            calls = int(fm.calls)
            errors = int(fm.errors)
            frag_total_ns = int(fm.total_ns)
            max_ns = int(fm.max_ns)
            active_now = int(fm.active_now)
            total_calls += calls
            total_errors += errors
            total_ns += frag_total_ns
            avg_ms = (frag_total_ns / calls / 1_000_000.0) if calls > 0 else 0.0
            fragments[name] = {
                "calls": calls,
                "errors": errors,
                "total_ns": frag_total_ns,
                "max_ns": max_ns,
                "avg_ms": round(avg_ms, 4),
                "max_ms": round(max_ns / 1_000_000.0, 4),
                "active_now": active_now,
            }

        raw_last_id = int(snap.last_fragment_id)
        last_id = raw_last_id if 0 <= raw_last_id < len(_FRAGMENT_NAMES) else None
        last_fragment = _FRAGMENT_NAMES[last_id] if last_id is not None else None
        return {
            "abi_version": int(snap.abi_version),
            "blas": self.blas_name(),
            "active_threads": int(snap.active_threads),
            "uptime_ns": int(snap.uptime_ns),
            "uptime_s": round(int(snap.uptime_ns) / 1_000_000_000.0, 4),
            "total_calls": total_calls,
            "total_errors": total_errors,
            "total_ns": total_ns,
            "last_fragment_id": last_id,
            "last_fragment": last_fragment,
            "fragments": fragments,
        }

    def reset_metrics(self) -> None:
        """Vynuluje kumulativni telemetricke citace `libithaca_cb11`."""
        if not hasattr(self._c, "cb11_metrics_reset"):
            raise Cb11Error("cb11_metrics_reset", CB11Status.ERR_VERSION, "library lacks telemetry symbols")
        self._c.cb11_metrics_reset()

    def log_write(self, level: int, component: str, message: str) -> None:
        """Zapise zaznam primo do centralniho `ithaca::log::Logger`."""
        if not hasattr(self._c, "cb11_log_write"):
            return
        comp_b = (component or "cb11").encode("utf-8", errors="replace")
        msg_b = str(message).encode("utf-8", errors="replace")
        self._c.cb11_log_write(ctypes.c_int(int(level)), comp_b, msg_b)

    def log_set_level(self, level: int) -> None:
        """Nastavi minimalni uroven logovani v `ithaca::log::Logger`."""
        if hasattr(self._c, "cb11_log_set_level"):
            self._c.cb11_log_set_level(ctypes.c_int(int(level)))

    def log_open_file(self, path: str | Path) -> None:
        """Otevre souborovy log `ithaca::log::Logger`."""
        if not hasattr(self._c, "cb11_log_open_file"):
            raise Cb11Error("cb11_log_open_file", CB11Status.ERR_VERSION, "library lacks logging symbols")
        rc = self._c.cb11_log_open_file(str(path).encode("utf-8"))
        self.check("cb11_log_open_file", rc)

    def log_close_file(self) -> None:
        """Zavre souborovy log `ithaca::log::Logger`."""
        if hasattr(self._c, "cb11_log_close_file"):
            self._c.cb11_log_close_file()


class Executor:
    """RAII wrapper nad `cb11_exec_t*` (vlaknovy pool nebo inline pro threads == 1)."""

    def __init__(self, threads: int = 0, *, lib: Cb11Library | None = None) -> None:
        if int(threads) < 0:
            raise ValueError(f"Executor threads must be >= 0, got {threads!r}")
        self._lib = lib if lib is not None else Cb11Library()
        if not self._lib.has_fragment("exec"):
            raise Cb11Error("cb11_exec_create", CB11Status.ERR_VERSION, "library lacks 'exec' fragment")
        self._threads = int(threads)
        handle = ctypes.c_void_p()
        rc = self._lib._c.cb11_exec_create(ctypes.c_uint32(self._threads), ctypes.byref(handle))
        self._lib.check("cb11_exec_create", rc)
        self._handle: ctypes.c_void_p | None = handle
        self._finalizer = weakref.finalize(self, self._lib._c.cb11_exec_destroy, handle)

    @property
    def threads(self) -> int:
        return self._threads

    @property
    def closed(self) -> bool:
        return self._handle is None

    def _require_open(self) -> ctypes.c_void_p:
        if self._handle is None:
            raise ValueError("Executor handle is closed")
        return self._handle

    def close(self) -> None:
        if self._handle is not None:
            self._handle = None
            self._finalizer()

    def __enter__(self) -> Executor:
        self._require_open()
        return self

    def __exit__(self, *_exc: object) -> None:
        self.close()


_KG2_REQUIRED_FIELDS: tuple[tuple[str, str, int], ...] = (
    ("q_upos", "int64", 2),
    ("q_drel", "int64", 2),
    ("q_sub", "int64", 2),
    ("q_feats", "int64", 3),
    ("q_depth", "int64", 2),
    ("q_kinds", "float32", 3),
    ("q_hole", "int64", 2),
    ("q_whrel", "int64", 2),
    ("q_rel", "int64", 3),
    ("q_mask", "uint8", 2),
    ("k_upos", "int64", 3),
    ("k_drel", "int64", 3),
    ("k_sub", "int64", 3),
    ("k_feats", "int64", 4),
    ("k_depth", "int64", 3),
    ("k_kinds", "float32", 4),
    ("k_rank", "int64", 3),
    ("k_pos", "int64", 3),
    ("k_topic", "int64", 3),
    ("k_rel", "int64", 4),
    ("k_mask", "uint8", 3),
    ("k_answer", "uint8", 3),
    ("k_sent_num", "float32", 4),
    ("match", "float32", 4),
)
_KG2_REQUIRED_KEYS = tuple(k for k, _, _ in _KG2_REQUIRED_FIELDS)


class Kg2Net:
    """RAII wrapper nad `cb11_kg2net_t*` (mmap + SHA-256 overeni)."""

    def __init__(
        self,
        lib: Cb11Library,
        cb11bin_path: str | Path,
        *,
        executor: Executor | None = None,
        _owns_executor: bool = False,
    ) -> None:
        self._lib = lib
        self._executor = executor
        self._owns_executor = _owns_executor
        handle = ctypes.c_void_p()
        rc = lib._c.cb11_kg2net_open(str(cb11bin_path).encode("utf-8"), ctypes.byref(handle))
        lib.check("cb11_kg2net_open", rc)
        self._handle: ctypes.c_void_p | None = handle
        self._finalizer = weakref.finalize(self, lib._c.cb11_kg2net_destroy, handle)
        self._config: dict[str, Any] | None = None

    @property
    def closed(self) -> bool:
        return self._handle is None

    def _require_open(self) -> ctypes.c_void_p:
        if self._handle is None:
            raise ValueError("Kg2Net handle is closed")
        return self._handle

    @property
    def config(self) -> dict[str, Any]:
        handle = self._require_open()
        if self._config is None:
            if hasattr(self._lib._c, "cb11_kg2net_config_json"):
                raw = self._lib._c.cb11_kg2net_config_json(handle)
                self._config = _parse_config_json(raw)
            else:
                self._config = {}
        return dict(self._config)

    def close(self) -> None:
        if self._handle is not None:
            self._handle = None
            self._finalizer()
        if self._owns_executor and self._executor is not None:
            self._executor.close()
            self._executor = None

    def __enter__(self) -> Kg2Net:
        self._require_open()
        return self

    def __exit__(self, *_exc: object) -> None:
        self.close()

    def __call__(self, batch: Kg2Batch, *, executor: Executor | None = None) -> tuple[Any, Any]:
        return self.forward(batch, executor=executor)

    def predict(self, batch: Kg2Batch, *, executor: Executor | None = None) -> tuple[Any, Any]:
        return self.forward(batch, executor=executor)

    def forward(self, batch: Kg2Batch, *, executor: Executor | None = None) -> tuple[Any, Any]:
        import numpy as np

        handle = self._require_open()
        ex = executor if executor is not None else self._executor
        ex_handle = ex._require_open() if ex is not None else None

        _check_required_keys(batch, _KG2_REQUIRED_KEYS, op="Kg2Net.forward")
        dtype_map = {"int64": np.int64, "float32": np.float32, "uint8": np.uint8}
        a = {
            k: _as_c_array(batch[k], dtype_map[dt], key=k, expected_ndim=ndim)
            for k, dt, ndim in _KG2_REQUIRED_FIELDS
        }

        B, S, L = a["k_upos"].shape
        B_q, nq = a["q_upos"].shape
        if B_q != B:
            raise ValueError(f"Kg2Net.forward: batch size mismatch between q_upos ({B_q}) and k_upos ({B})")
        nf = a["q_feats"].shape[2]

        expected_prefixes: dict[str, tuple[int, ...]] = {
            "q_drel": (B, nq),
            "q_sub": (B, nq),
            "q_feats": (B, nq, nf),
            "q_depth": (B, nq),
            "q_kinds": (B, nq),
            "q_hole": (B, nq),
            "q_whrel": (B, nq),
            "q_rel": (B, nq, nq),
            "q_mask": (B, nq),
            "k_drel": (B, S, L),
            "k_sub": (B, S, L),
            "k_feats": (B, S, L, nf),
            "k_depth": (B, S, L),
            "k_kinds": (B, S, L),
            "k_rank": (B, S, L),
            "k_pos": (B, S, L),
            "k_topic": (B, S, L),
            "k_rel": (B, S, L, L),
            "k_mask": (B, S, L),
            "k_answer": (B, S, L),
            "k_sent_num": (B, S, L),
            "match": (B, nq, S * L),
        }
        for k, exp in expected_prefixes.items():
            if a[k].shape[: len(exp)] != exp:
                raise ValueError(
                    f"Kg2Net.forward: field {k!r} has shape {a[k].shape}, expected prefix {exp}"
                )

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
            handle,
            ex_handle,
            ctypes.byref(c_batch),
            out_node.ctypes.data_as(ctypes.POINTER(ctypes.c_float)),
            out_none.ctypes.data_as(ctypes.POINTER(ctypes.c_float)),
        )
        self._lib.check("cb11_kg2net_forward", rc)
        return out_node, out_none


_SV_Q_FIELDS: tuple[tuple[str, str, int], ...] = (
    ("vec", "float32", 3),
    ("upos", "int64", 2),
    ("drel", "int64", 2),
    ("hole", "int64", 2),
    ("seg", "int64", 2),
    ("idf", "float32", 2),
    ("mask", "uint8", 2),
)
_SV_Q_KEYS = tuple(k for k, _, _ in _SV_Q_FIELDS)

_SV_S_FIELDS: tuple[tuple[str, str, int], ...] = (
    ("vec", "float32", 3),
    ("upos", "int64", 2),
    ("drel", "int64", 2),
    ("kinds", "float32", 3),
    ("frame", "int64", 2),
    ("idf", "float32", 2),
    ("mask", "uint8", 2),
)
_SV_S_KEYS = tuple(k for k, _, _ in _SV_S_FIELDS)


class SearchViewNet:
    """RAII wrapper nad `cb11_svnet_t*` s automatickym `out_dim` z C ABI."""

    def __init__(
        self,
        lib: Cb11Library,
        cb11bin_path: str | Path,
        *,
        out_dim: int | None = None,
        executor: Executor | None = None,
        _owns_executor: bool = False,
    ) -> None:
        self._lib = lib
        self._executor = executor
        self._owns_executor = _owns_executor
        handle = ctypes.c_void_p()
        rc = lib._c.cb11_svnet_open(str(cb11bin_path).encode("utf-8"), ctypes.byref(handle))
        lib.check("cb11_svnet_open", rc)
        self._handle: ctypes.c_void_p | None = handle
        self._finalizer = weakref.finalize(self, lib._c.cb11_svnet_destroy, handle)
        self._config: dict[str, Any] | None = None

        native_out_dim: int | None = None
        if hasattr(lib._c, "cb11_svnet_out_dim"):
            dim = int(lib._c.cb11_svnet_out_dim(handle))
            if dim > 0:
                native_out_dim = dim

        if native_out_dim is not None:
            if out_dim is not None and int(out_dim) != native_out_dim:
                self.close()
                raise ValueError(
                    f"SearchViewNet out_dim mismatch: requested {out_dim}, model has {native_out_dim}"
                )
            self._out_dim = native_out_dim
        else:
            self._out_dim = int(out_dim) if out_dim is not None else 192

    @property
    def out_dim(self) -> int:
        return self._out_dim

    @property
    def closed(self) -> bool:
        return self._handle is None

    def _require_open(self) -> ctypes.c_void_p:
        if self._handle is None:
            raise ValueError("SearchViewNet handle is closed")
        return self._handle

    @property
    def config(self) -> dict[str, Any]:
        handle = self._require_open()
        if self._config is None:
            if hasattr(self._lib._c, "cb11_svnet_config_json"):
                raw = self._lib._c.cb11_svnet_config_json(handle)
                self._config = _parse_config_json(raw)
            else:
                self._config = {}
        return dict(self._config)

    def close(self) -> None:
        if self._handle is not None:
            self._handle = None
            self._finalizer()
        if self._owns_executor and self._executor is not None:
            self._executor.close()
            self._executor = None

    def __enter__(self) -> SearchViewNet:
        self._require_open()
        return self

    def __exit__(self, *_exc: object) -> None:
        self.close()

    def encode_query(self, batch: SearchViewQBatch) -> Any:
        return self.encode_q(batch)

    def encode_sentence(self, batch: SearchViewSBatch, *, executor: Executor | None = None) -> Any:
        return self.encode_s(batch, executor=executor)

    def encode_q(self, batch: SearchViewQBatch) -> Any:
        import numpy as np

        handle = self._require_open()
        _check_required_keys(batch, _SV_Q_KEYS, op="SearchViewNet.encode_q")
        dtype_map = {"int64": np.int64, "float32": np.float32, "uint8": np.uint8}
        a = {
            k: _as_c_array(batch[k], dtype_map[dt], key=k, expected_ndim=ndim)
            for k, dt, ndim in _SV_Q_FIELDS
        }
        B, L = a["upos"].shape
        for k in ("vec", "drel", "hole", "seg", "idf", "mask"):
            if a[k].shape[:2] != (B, L):
                raise ValueError(
                    f"SearchViewNet.encode_q: field {k!r} has shape {a[k].shape}, expected prefix {(B, L)}"
                )
        qb = _SvQBatchC(
            B, L,
            a["vec"].ctypes.data, a["upos"].ctypes.data, a["drel"].ctypes.data,
            a["hole"].ctypes.data, a["seg"].ctypes.data, a["idf"].ctypes.data, a["mask"].ctypes.data,
        )
        out = np.empty((B, self._out_dim), dtype=np.float32)
        rc = self._lib._c.cb11_svnet_encode_q(
            handle, ctypes.byref(qb), out.ctypes.data_as(ctypes.POINTER(ctypes.c_float))
        )
        self._lib.check("cb11_svnet_encode_q", rc)
        return out

    def encode_s(self, batch: SearchViewSBatch, *, executor: Executor | None = None) -> Any:
        import numpy as np

        handle = self._require_open()
        ex = executor if executor is not None else self._executor
        ex_handle = ex._require_open() if ex is not None else None

        _check_required_keys(batch, _SV_S_KEYS, op="SearchViewNet.encode_s")
        dtype_map = {"int64": np.int64, "float32": np.float32, "uint8": np.uint8}
        a = {
            k: _as_c_array(batch[k], dtype_map[dt], key=k, expected_ndim=ndim)
            for k, dt, ndim in _SV_S_FIELDS
        }
        B, L = a["upos"].shape
        for k in ("vec", "drel", "kinds", "frame", "idf", "mask"):
            if a[k].shape[:2] != (B, L):
                raise ValueError(
                    f"SearchViewNet.encode_s: field {k!r} has shape {a[k].shape}, expected prefix {(B, L)}"
                )
        sb = _SvSBatchC(
            B, L,
            a["vec"].ctypes.data, a["upos"].ctypes.data, a["drel"].ctypes.data,
            a["kinds"].ctypes.data, a["frame"].ctypes.data, a["idf"].ctypes.data, a["mask"].ctypes.data,
        )
        out = np.empty((B, self._out_dim), dtype=np.float32)
        rc = self._lib._c.cb11_svnet_encode_s(
            handle, ex_handle, ctypes.byref(sb), out.ctypes.data_as(ctypes.POINTER(ctypes.c_float))
        )
        self._lib.check("cb11_svnet_encode_s", rc)
        return out


_SENT_KEYS = ("upos", "dep", "sub", "head", "space_after")


def _extract_span_with_lib(
    lib: Cb11Library,
    sent: SentView,
    hole: int,
    anchor_mask: ArrayLike,
) -> list[int]:
    import numpy as np

    if not lib.has_fragment("graph"):
        raise Cb11Error("cb11_extract_span", CB11Status.ERR_VERSION, "library lacks 'graph' fragment")
    _check_required_keys(sent, _SENT_KEYS, op="extract_span")

    upos = _as_c_array(sent["upos"], np.int32, key="upos", expected_ndim=1)
    dep = _as_c_array(sent["dep"], np.int32, key="dep", expected_ndim=1)
    sub = _as_c_array(sent["sub"], np.int32, key="sub", expected_ndim=1)
    head = _as_c_array(sent["head"], np.int32, key="head", expected_ndim=1)
    space_after = _as_c_array(sent["space_after"], np.uint8, key="space_after", expected_ndim=1)
    anchors = _as_c_array(anchor_mask, np.uint8, key="anchor_mask", expected_ndim=1)

    n = int(upos.shape[0])
    for name, arr in (("dep", dep), ("sub", sub), ("head", head), ("space_after", space_after), ("anchor_mask", anchors)):
        if arr.shape[0] != n:
            raise ValueError(f"extract_span: field {name!r} length {arr.shape[0]} != n_tokens {n}")

    c_sent = _SentViewC(
        n,
        upos.ctypes.data,
        dep.ctypes.data,
        sub.ctypes.data,
        head.ctypes.data,
        space_after.ctypes.data,
    )
    cap = max(n, 1)
    out = np.empty((cap,), dtype=np.int32)
    inout_len = ctypes.c_uint32(cap)
    rc = lib._c.cb11_extract_span(
        ctypes.byref(c_sent),
        ctypes.c_int32(int(hole)),
        anchors.ctypes.data_as(ctypes.POINTER(ctypes.c_uint8)),
        out.ctypes.data_as(ctypes.POINTER(ctypes.c_int32)),
        ctypes.byref(inout_len),
    )
    if rc == CB11Status.ERR_ARG and int(inout_len.value) > cap:
        cap = int(inout_len.value)
        out = np.empty((cap,), dtype=np.int32)
        rc = lib._c.cb11_extract_span(
            ctypes.byref(c_sent),
            ctypes.c_int32(int(hole)),
            anchors.ctypes.data_as(ctypes.POINTER(ctypes.c_uint8)),
            out.ctypes.data_as(ctypes.POINTER(ctypes.c_int32)),
            ctypes.byref(inout_len),
        )
    lib.check("cb11_extract_span", rc)
    return [int(x) for x in out[: int(inout_len.value)]]
