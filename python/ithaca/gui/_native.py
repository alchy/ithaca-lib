"""Nacteni sdilene knihovny libithaca_gui pres cffi (rezim ABI).

@component gui-python
@purpose Najde hlavicku gui_c.h a sdilenou knihovnu libithaca_gui, nacte ji pres cffi a prevadi buffery a kody chyb.
@depends -

Kde se hleda sdilena knihovna (prvni nalezena):
  0. cesta nastavena pres `ithaca.gui.use_library(path)` pred prvnim pouzitim,
  1. promenna prostredi `ITHACA_GUI_LIBRARY` (cela cesta k souboru),
  2. slozka balicku (`python/ithaca/gui/`),
  3. slozky `build*/gui/` v koreni repozitare `ithaca-lib`.
Hlavicka `gui_c.h`: `ITHACA_GUI_HEADER`, slozka balicku, jinak `include/ithaca/gui/gui_c.h`.
"""
from __future__ import annotations

import os
import re
import sys
from pathlib import Path

PACKAGE_DIR = Path(__file__).resolve().parent
REPO_ROOT = PACKAGE_DIR.parent.parent.parent
CDEF_BEGIN = "/* ITHACA-GUI-CDEF-BEGIN */"
CDEF_END = "/* ITHACA-GUI-CDEF-END */"


class GuiError(RuntimeError):
    """Chyba vracena nativni knihovnou `libithaca_gui`."""

    def __init__(self, code: int, name: str, detail: str) -> None:
        self.code = code
        self.error_name = name
        self.detail = detail
        msg = f"ithaca.gui [{name} ({code})]: {detail}" if detail else f"ithaca.gui [{name} ({code})]"
        super().__init__(msg)


class LibraryNotFoundError(GuiError):
    """Sdilena knihovna `libithaca_gui`, hlavicka `gui_c.h` nebo `cffi` nebyly nalezeny."""

    def __init__(self, message: str) -> None:
        super().__init__(-1, "LibraryNotFound", message)


class WidgetNotFoundError(GuiError, LookupError):
    """Widget s pozadovanym identifikátorem nebyl v poslednim vykreslenem snimku nalezen."""

    def __init__(self, widget_id: str) -> None:
        self.widget_id = widget_id
        super().__init__(2, "NotFound", f"Widget '{widget_id}' was not rendered in the last frame")


try:
    import cffi
except ImportError as error:  # pragma: no cover - zalezi na prostredi
    raise LibraryNotFoundError(
        "ithaca.gui: chybi balicek cffi. Instalace: python3 -m pip install -r python/ithaca/gui/requirements.txt"
    ) from error


def library_file_name() -> str:
    if sys.platform == "win32":
        return "ithaca_gui.dll"
    if sys.platform == "darwin":
        return "libithaca_gui.dylib"
    return "libithaca_gui.so"


def header_path() -> Path:
    """Vrati cestu k `gui_c.h` nebo vyhodi `LibraryNotFoundError`."""
    candidates: list[Path] = []
    if os.environ.get("ITHACA_GUI_HEADER"):
        candidates.append(Path(os.environ["ITHACA_GUI_HEADER"]))
    candidates += [
        PACKAGE_DIR / "gui_c.h",
        REPO_ROOT / "include" / "ithaca" / "gui" / "gui_c.h",
    ]
    for candidate in candidates:
        if candidate.is_file():
            return candidate
    searched = ", ".join(str(c) for c in candidates)
    raise LibraryNotFoundError(f"hlavicka gui_c.h nenalezena (hledano: {searched}); nastav ITHACA_GUI_HEADER")


def library_path(explicit: Path | None = None) -> Path:
    """Vrati cestu ke sdilene knihovne `libithaca_gui` nebo vyhodi `LibraryNotFoundError`."""
    if explicit is not None:
        if not explicit.is_file():
            raise LibraryNotFoundError(f"knihovna zadana pres use_library() neexistuje: {explicit}")
        return explicit

    name = library_file_name()
    candidates: list[Path] = []
    if os.environ.get("ITHACA_GUI_LIBRARY"):
        candidates.append(Path(os.environ["ITHACA_GUI_LIBRARY"]))
    candidates.append(PACKAGE_DIR / name)
    if REPO_ROOT.is_dir():
        candidates += sorted(REPO_ROOT.glob("build*/gui/" + name))
    for candidate in candidates:
        if candidate.is_file():
            return candidate
    searched = ", ".join(str(c) for c in candidates) or "-"
    raise LibraryNotFoundError(
        f"sdilena knihovna {name} nenalezena (hledano: {searched}). "
        "Preloz ji s ITHACA_LIB_WITH_GUI=ON nebo nastav ITHACA_GUI_LIBRARY."
    )


def declarations(header_text: str) -> str:
    """Vytahne C deklarace mezi znackami ITHACA-GUI-CDEF bez makra ITHACA_GUI_API."""
    start = header_text.find(CDEF_BEGIN)
    end = header_text.find(CDEF_END)
    if start < 0 or end < 0:
        raise LibraryNotFoundError("v hlavicce gui_c.h chybi znacky ITHACA-GUI-CDEF-BEGIN / END")
    body = header_text[start + len(CDEF_BEGIN):end]
    return re.sub(r"\bITHACA_GUI_API\b", "", body)


def function_names(header_text: str) -> list[str]:
    """Jmena vsech exportovanych C funkci v poradi deklarace v gui_c.h."""
    return re.findall(r"\bITHACA_GUI_API\b[^;(]*?\b(ithaca_gui_\w+)\s*\(", header_text)


_chosen_library: Path | None = None
_loaded: tuple[cffi.FFI, object, Path, Path] | None = None


def use_library(path: str | Path) -> Path:
    """Zvoli konkretni soubor `libithaca_gui` pred prvnim volanim API."""
    global _chosen_library
    resolved = Path(path).expanduser().resolve()
    if not resolved.is_file():
        raise LibraryNotFoundError(f"soubor knihovny neexistuje: {resolved}")
    if _loaded is not None and _loaded[2].resolve() != resolved:
        raise GuiError(1, "InvalidArgument", f"knihovna uz je nactena z {_loaded[2]}, nelze prepnout na {resolved}")
    _chosen_library = resolved
    return resolved


def get_native():
    """Lazy nacteni `(ffi, lib, lib_path, header_path)`."""
    global _loaded
    if _loaded is not None:
        return _loaded
    hdr = header_path()
    text = hdr.read_text(encoding="utf-8")
    ffi_inst = cffi.FFI()
    ffi_inst.cdef(declarations(text))
    lib_file = library_path(_chosen_library)
    try:
        lib_inst = ffi_inst.dlopen(str(lib_file))
    except OSError as error:
        raise LibraryNotFoundError(f"knihovnu {lib_file} nelze nacist: {error}") from error
    built = int(lib_inst.ithaca_gui_api_version())
    expected = int(lib_inst.ITHACA_GUI_API_VERSION)
    if built // 10000 != expected // 10000 or built < expected:
        raise LibraryNotFoundError(
            f"nesoulad ABI verze: knihovna {lib_file} ma {built}, hlavicka {hdr} pozaduje {expected}"
        )
    _loaded = (ffi_inst, lib_inst, lib_file, hdr)
    return _loaded


def take_buffer(ffi_inst, lib_inst, buf) -> bytes:
    """Zkopiruje data z `ithaca_gui_buffer*` do Python `bytes` a uvolni nativni pamet."""
    try:
        return bytes(ffi_inst.buffer(buf.data, buf.size)) if buf.size else b""
    finally:
        lib_inst.ithaca_gui_buffer_free(buf)


def last_error() -> str:
    ffi_inst, lib_inst, _, _ = get_native()
    buf = ffi_inst.new("ithaca_gui_buffer*")
    if lib_inst.ithaca_gui_last_error(buf) != 0:
        return ""
    return take_buffer(ffi_inst, lib_inst, buf).decode("utf-8", "replace")


def check(code: int) -> None:
    if code != 0:
        ffi_inst, lib_inst, _, _ = get_native()
        raw_name = lib_inst.ithaca_gui_error_name(code)
        name = ffi_inst.string(raw_name).decode("ascii", "replace") if raw_name != ffi_inst.NULL else "Error"
        raise GuiError(code, name, last_error())


def c_str(ffi_inst, value: str | None):
    """Prevede volitelny Python `str` na UTF-8 bytes nebo `ffi.NULL`."""
    if value is None:
        return ffi_inst.NULL
    if not isinstance(value, str):
        raise TypeError(f"expected str or None, got {type(value).__name__}")
    return value.encode("utf-8")
