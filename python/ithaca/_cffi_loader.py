"""Sdileny nacitac sdilenych knihoven a hlavicek C ABI pres cffi (rezim ABI).

@component python-core
@purpose Spolecne funkce pro vyhledani hlavicky C ABI a sdilene knihovny, extrakci cdef mezi znackami a prevod C bufferu pro balicky ithaca.ap, ithaca.gui i nadstavbove aplikace.
@depends -
"""
from __future__ import annotations

import os
import re
import sys
from collections.abc import Callable, Iterable
from pathlib import Path
from typing import Any

__all__ = [
    "platform_library_name",
    "extract_cdef_between_markers",
    "find_header",
    "find_shared_library",
    "take_c_buffer_bytes",
]

# Direktivy preprocesoru, ktere cffi.cdef() neumi zpracovat; ciselne `#define` zustavaji.
_UNSUPPORTED_PP_RE = re.compile(
    r"(?m)^[ \t]*#[ \t]*(?:ifndef|ifdef|if|elif|else|endif|include|pragma)\b.*$"
)


def platform_library_name(stem: str) -> str:
    """Platformni jmeno sdilene knihovny pro dany zaklad (`ap` -> `libap.dylib` / `libap.so` / `ap.dll`)."""
    if not stem:
        raise ValueError("stem must not be empty")
    if sys.platform == "win32":
        return f"{stem}.dll"
    if sys.platform == "darwin":
        return f"lib{stem}.dylib"
    return f"lib{stem}.so"


def extract_cdef_between_markers(
    header_text: str,
    begin_marker: str,
    end_marker: str,
    *,
    strip_macros: Iterable[str] = (),
    strip_preprocessor: bool = True,
) -> str:
    """Vytahne cast hlavicky mezi `begin_marker` a `end_marker` a pripravi ji pro `cffi.FFI().cdef()`.

    Odstrani zvolena makra exportu (`strip_macros`, napr. `("AP_API",)`). Pokud `strip_preprocessor`
    je True, odstrani radky `#ifndef` / `#ifdef` / `#if` / `#elif` / `#else` / `#endif` / `#include` /
    `#pragma`, zatimco jednoduche `#define` konstanty (napr. `AP_API_VERSION`) zachova pro cffi.
    """
    start = header_text.find(begin_marker)
    end = header_text.find(end_marker)
    if start < 0 or end < 0 or end < start:
        raise ValueError(f"missing cdef markers {begin_marker!r} .. {end_marker!r}")
    region = header_text[start + len(begin_marker):end]
    for macro in strip_macros:
        if macro:
            region = re.sub(rf"\b{re.escape(macro)}\b", "", region)
    if strip_preprocessor:
        region = _UNSUPPORTED_PP_RE.sub("", region)
    return region


def find_header(
    *,
    env_var: str | None = None,
    package_dir: Path | str | None = None,
    header_name: str,
    repo_candidates: Iterable[Path | str] = (),
) -> Path:
    """Najde hlavicku C ABI v poradi: promenna prostredi, slozka balicku, kandidati v repozitari.

    Vyhodi FileNotFoundError se seznamem prohledanych cest, kdyz hlavicka neexistuje.
    """
    candidates: list[Path] = []
    if env_var and os.environ.get(env_var):
        candidates.append(Path(os.environ[env_var]))
    if package_dir is not None:
        candidates.append(Path(package_dir) / header_name)
    for item in repo_candidates:
        candidates.append(Path(item))
    for candidate in candidates:
        if candidate.is_file():
            return candidate
    searched = ", ".join(str(c) for c in candidates) or "-"
    hint = f"; nastav {env_var}" if env_var else ""
    raise FileNotFoundError(f"hlavicka {header_name} nenalezena (hledano: {searched}){hint}")


def find_shared_library(
    *,
    stem: str,
    override: Path | str | None = None,
    env_var: str | None = None,
    package_dir: Path | str | None = None,
    search_dirs: Iterable[Path | str] = (),
) -> Path:
    """Najde sdilenou knihovnu v poradi: `override`, promenna prostredi, `package_dir`, `search_dirs`.

    Prvky `search_dirs` mohou byt bud adresare (pak se hleda `<dir>/<platform_library_name(stem)>`),
    nebo primo cesty k souborum knihovny. Vyhodi FileNotFoundError, kdyz knihovna neni nalezena.
    """
    if override is not None:
        chosen = Path(override)
        if not chosen.is_file():
            raise FileNotFoundError(f"zvolena sdilena knihovna neexistuje: {chosen}")
        return chosen

    name = platform_library_name(stem)
    candidates: list[Path] = []
    if env_var and os.environ.get(env_var):
        candidates.append(Path(os.environ[env_var]))
    if package_dir is not None:
        candidates.append(Path(package_dir) / name)
    for entry in search_dirs:
        p = Path(entry)
        candidates.append(p if p.name == name else p / name)
    for candidate in candidates:
        if candidate.is_file():
            return candidate
    searched = ", ".join(str(c) for c in candidates) or "-"
    hint = f" nebo nastav {env_var}" if env_var else ""
    raise FileNotFoundError(f"sdilena knihovna {name} nenalezena (hledano: {searched}){hint}")


def take_c_buffer_bytes(ffi: Any, free_fn: Callable[[Any], None], buf: Any) -> bytes:
    """Zkopiruje bajty z C bufferu `{uint8_t* data; size_t size;}` a vzdy uvolni pamet pres `free_fn`."""
    try:
        return bytes(ffi.buffer(buf.data, buf.size)) if buf.size else b""
    finally:
        free_fn(buf)
