"""Omezeni cetnosti prubezneho zapisu artefaktu.

@component artifact-python
@purpose ThrottledWriter: zapis artefaktu nejvys jednou za interval, posledni stav se zapise vzdy (jako v C++).
@depends -

Modul svuj vystup prubezne prepisuje, ale ne po kazde iteraci vypoctu: mezi dvema zapisy musi
ubehnout nejkratsi odstup (vychozi 2 s).

    writer = ThrottledWriter(path)
    while pracuji:
        ...iterace...
        writer.offer(make)      # zapise hned, nebo si `make` odlozi
        writer.tick()           # zapise odlozeny stav, jakmile odstup uplyne
    writer.flush_final(make)    # posledni stav, status = final

Funkce make(header, attachments) vyplni hlavicku (format, version, producer, inputs, data) a
prida prilohy do seznamu. Vola se JEN kdyz se opravdu zapisuje; odlozena se vola pozdeji, proto
musi cist stav, ktery v te chvili plati. Vsechny metody: jedno vlakno (vlakno sluzby modulu).
"""
from __future__ import annotations

import logging
import time

from .header import DRAFT, FINAL, Header
from .store import write

# Vychozi nejkratsi odstup dvou zapisu.
DEFAULT_INTERVAL_MS = 2000


def _steady_now_ms() -> int:
    return time.monotonic_ns() // 1000000


class ThrottledWriter:
    def __init__(self, path: str, min_interval_ms: int = DEFAULT_INTERVAL_MS, clock=None):
        """`clock` = funkce vracejici milisekundy (nesmi jit zpet); None = monotonni hodiny systemu.
        Nic nezapisuje."""
        self._path = path
        self._min_interval_ms = max(0, int(min_interval_ms))
        self._clock = clock or _steady_now_ms
        self._pending = None          # odlozena funkce make (None = nic neceka)
        self._written_once = False
        self._last_write_ms = 0
        self.revision = 0             # revize posledniho uspesneho zapisu (0 = jeste se nezapisovalo)
        self.write_count = 0          # pocet uspesnych zapisu
        self.last_header = Header()   # hlavicka posledniho uspesneho zapisu

    def __del__(self):
        # Destruktor nezapisuje (odlozena `make` uz muze cist zanikly stav), jen upozorni.
        if getattr(self, "_pending", None) is not None:
            logging.getLogger("ithaca_artifact").warning(
                "ThrottledWriter for %s destroyed with an unwritten state (call flush or flush_final)", self._path)

    @property
    def pending(self) -> bool:
        """Ceka nejaky stav na zapis?"""
        return self._pending is not None

    def _due(self) -> bool:
        if not self._written_once:
            return True
        return self._clock() - self._last_write_ms >= self._min_interval_ms

    def _write_now(self, make, status: str) -> None:
        header = Header()
        attachments: list = []
        make(header, attachments)
        header.status = status
        written = write(self._path, header, attachments)
        self._written_once = True
        self._last_write_ms = self._clock()
        self.last_header = written
        self.revision = written.revision
        self.write_count += 1

    def offer(self, make) -> None:
        """Nabidne novy stav. Prvni zapis a zapis po uplynuti odstupu probehne hned (status =
        draft); jinak se `make` odlozi a nahradi drive odlozenou. Chyba z `make` nebo ze zapisu
        se vyhodi a stav zustane odlozeny (dalsi pokus pri tick())."""
        if not callable(make):
            raise TypeError("ThrottledWriter.offer needs a make function")
        self._pending = make
        self.tick()

    def tick(self) -> None:
        """Zapise odlozeny stav, pokud nejaky je a odstup uz uplynul. Volat pravidelne ze smycky sluzby."""
        if self._pending is not None and self._due():
            self.flush()

    def flush(self) -> None:
        """Zapise odlozeny stav hned bez ohledu na odstup (status = draft)."""
        if self._pending is None:
            return
        self._write_now(self._pending, DRAFT)   # pri chybe zustava stav odlozeny
        self._pending = None

    def flush_final(self, make) -> None:
        """Zapise stav hned se statusem final (konec prace modulu). Odlozeny stav se zahodi."""
        if not callable(make):
            raise TypeError("ThrottledWriter.flush_final needs a make function")
        self._pending = None
        self._write_now(make, FINAL)
