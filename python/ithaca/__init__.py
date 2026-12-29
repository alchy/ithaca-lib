"""Python knihovna `ithaca`: sitovy a kryptograficky protokol `ithaca.ap`, primitiva `ithaca.crypto`, GUI `ithaca.gui` a vypocetni jadro `ithaca.cb11`.

@component python-core
@purpose Koren balicku `ithaca` s linym nacitanim sub-balicku (`ap`, `crypto`, `gui`, `cb11`) bez predcasneho nacitani nativnich sdilenych knihoven.
@depends -

Sub-balicky:
  - `ithaca.ap`     – fasada `Device` / `Session` (protokol v4), automaty bez I/O (`core`),
                      jadro pro relay (`server`), primitiva (`primitives`) a uloziste OS (`platform`),
  - `ithaca.crypto` – samostatna fasada kryptografickych, kodovacich, AEAD a textovych primitiv,
  - `ithaca.gui`    – okamzite GUI okno, bezokenni UI testy `AppHost` a ISO QR koder/dekoder,
  - `ithaca.cb11`   – nativni vypocetni jadro CB11 (volitelna zavislost `ithaca[cb11]`).

Samotny `import ithaca` nenacita zadnou nativni sdilenou knihovnu ani `numpy`.
"""
from __future__ import annotations

import importlib
from types import ModuleType

__version__ = "0.1.0"

_SUBMODULES = frozenset({"ap", "crypto", "gui", "cb11"})

__all__ = ["__version__", "ap", "crypto", "gui", "cb11"]


def __getattr__(name: str) -> ModuleType:
    if name in _SUBMODULES:
        return importlib.import_module(f"{__name__}.{name}")
    raise AttributeError(f"module {__name__!r} has no attribute {name!r}")


def __dir__() -> list[str]:
    return sorted(set(globals()) | _SUBMODULES)
