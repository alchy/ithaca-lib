"""Sledovani zmen artefaktu.

@component artifact-python
@purpose Watcher: pracovni vlakno se pta na hlavicky sledovanych artefaktu, volajici si zmeny jen vyzveda (jako v C++).
@depends -

Navazujici modul sleduje vystup predchoziho modulu. Watcher ma vlastni vlakno, ktere jednou za
interval (vychozi 500 ms) zjisti velikost a cas zmeny souboru hlavicky a hlavicku precte JEN
kdyz se neco z toho zmenilo (po zmene ji cte jeste SETTLE_MS pri kazdem dotazu - pojistka
proti hrubemu casu souboru). poll() nikdy neceka na disk.

    with Watcher() as watcher:
        watcher.watch(path)
        ...
        change = watcher.poll()         # None = zadna zmena neceka
        if change and change.kind == UPDATED: ...

Co je zmena: UPDATED (artefakt se objevil nebo ma jinou revizi ci otisk), REMOVED (artefakt,
ktery uz byl videt, zmizel), INVALID (hlavicka nejde precist). Kazdy stav se ohlasi jednou;
fronta drzi nejvys jednu (posledni) zmenu na cestu.
"""
from __future__ import annotations

import os
import threading
import time
from dataclasses import dataclass

from .errors import NOT_FOUND, ArtifactError
from .header import Header, read_header

DEFAULT_POLL_INTERVAL_MS = 500
# Jak dlouho po posledni zmene velikosti nebo casu souboru se hlavicka jeste cte pri kazdem dotazu.
SETTLE_MS = 3000

UPDATED = "updated"
REMOVED = "removed"
INVALID = "invalid"


@dataclass
class Change:
    path: str
    kind: str = UPDATED
    header: Header = None        # jen pro UPDATED
    error: ArtifactError = None  # jen pro INVALID


class _Watched:
    """Posledni ohlaseny stav jedne cesty."""

    def __init__(self):
        self.seen = "nothing"    # nothing | valid | missing | invalid
        self.revision = 0
        self.fingerprint = ""
        self.stat = None         # (velikost, cas zmeny) pri poslednim cteni; None = soubor nebyl
        self.changed_at_ms = 0   # kdy se naposledy zmenil stat


def _steady_now_ms() -> int:
    return time.monotonic_ns() // 1000000


class Watcher:
    def __init__(self, poll_interval_ms: int = DEFAULT_POLL_INTERVAL_MS, clock=None):
        """Spusti pracovni vlakno. `clock` = funkce vracejici milisekundy; None = monotonni hodiny."""
        self._interval = max(1, int(poll_interval_ms)) / 1000.0
        self._clock = clock or _steady_now_ms
        self._lock = threading.Lock()          # chrani _watched, _queue
        self._scan_lock = threading.Lock()     # jen jeden pruchod naraz (vlakno x scan_now)
        self._wake = threading.Event()
        self._stop = False
        self._watched: dict = {}
        self._queue: list = []
        self.read_count = 0                    # kolikrat se cetla hlavicka (pro testy a mereni)
        self._thread = threading.Thread(target=self._thread_main, name="ithaca-artifact-watcher", daemon=True)
        self._thread.start()

    def close(self) -> None:
        """Zastavi pracovni vlakno a pocka na nej."""
        self._stop = True
        self._wake.set()
        if self._thread.is_alive():
            self._thread.join()

    def __enter__(self):
        return self

    def __exit__(self, *exc) -> None:
        self.close()

    def watch(self, path: str) -> None:
        """Zacne sledovat artefakt; existujici se ohlasi jako UPDATED pri nejblizsim dotazu."""
        with self._lock:
            self._watched.setdefault(path, _Watched())
        self._wake.set()

    def unwatch(self, path: str) -> None:
        """Prestane sledovat; cekajici zmena teto cesty se zahodi."""
        with self._lock:
            self._watched.pop(path, None)
            self._queue = [change for change in self._queue if change.path != path]

    def poll(self):
        """Vyzvedne dalsi zmenu; None = zadna neceka. Necte disk."""
        with self._lock:
            return self._queue.pop(0) if self._queue else None

    def scan_now(self) -> None:
        """Jeden pruchod sledovanymi artefakty na VOLAJICIM vlakne (cte disk)."""
        with self._scan_lock:
            with self._lock:
                paths = list(self._watched)
            for path in paths:
                self._scan_path(path)

    def _push(self, change: Change) -> None:
        for index, waiting in enumerate(self._queue):
            if waiting.path == change.path:
                self._queue[index] = change
                return
        self._queue.append(change)

    def _scan_path(self, path: str) -> None:
        # Stat PRED ctenim: zmena mezi stat a ctenim se pri pristim dotazu pozna podle jineho stat.
        try:
            info = os.stat(path)
            stat = (info.st_size, info.st_mtime_ns) if os.path.isfile(path) else None
        except OSError:
            stat = None
        now_ms = self._clock()

        if stat is not None:
            with self._lock:
                state = self._watched.get(path)
                if state is None:
                    return   # mezitim unwatch()
                if state.seen not in ("valid", "invalid") or state.stat != stat:
                    state.changed_at_ms = now_ms
                elif now_ms - state.changed_at_ms >= SETTLE_MS:
                    return   # soubor se nezmenil: hlavicka se necte

        header = None
        error = None
        if stat is None:
            error = ArtifactError(NOT_FOUND, "no such file: %s" % path)
        else:
            self.read_count += 1
            try:
                header = read_header(path)
            except ArtifactError as caught:
                error = caught

        with self._lock:
            state = self._watched.get(path)
            if state is None:
                return
            same_file = state.stat is not None and state.stat == stat
            state.stat = stat
            if header is not None:
                if state.seen == "valid" and state.revision == header.revision and state.fingerprint == header.fingerprint:
                    return
                state.seen = "valid"
                state.revision = header.revision
                state.fingerprint = header.fingerprint
                self._push(Change(path=path, kind=UPDATED, header=header))
            elif error.code == NOT_FOUND:
                # Zmizeni se hlasi jen u artefaktu, ktery uz byl videt (platny nebo poskozeny).
                was_there = state.seen in ("valid", "invalid")
                state.seen = "missing"
                if was_there:
                    self._push(Change(path=path, kind=REMOVED))
            else:
                if state.seen == "invalid" and same_file:
                    return   # tyz poskozeny soubor se hlasi jednou
                state.seen = "invalid"
                self._push(Change(path=path, kind=INVALID, error=error))

    def _thread_main(self) -> None:
        while not self._stop:
            self.scan_now()
            self._wake.wait(self._interval)
            self._wake.clear()
