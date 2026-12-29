"""Vyjimky balicku `ithaca.ap`.

@component ap-python
@purpose Vyjimka ApError a jeji podtridy podle kodu chyby C API (stejne kody jako ithaca::ErrorCode).
@depends -
"""
from __future__ import annotations

__all__ = [
    "ApError",
    "InvalidArgumentError",
    "NotFoundError",
    "PeerOfflineError",
    "FormatError",
    "UnsupportedError",
    "InternalError",
    "VerificationFailedError",
    "LibraryNotFoundError",
    "ERROR_CLASSES",
]


class ApError(Exception):
    """Chyba vracena jadrem ap.

    Atributy:
        code: celociselny kod C API (`AP_*`),
        name: anglicky nazev kodu (`"InvalidArgument"`, `"NotFound"`, ...),
        message: diagnosticky text v anglictine bez tajemstvi,
        failure: u `Device.connect_to()` typovany duvod selhani (`"peer_offline"`, `"throttled"`, ...),
        retry_after: u `Device.connect_to()` doporucene cekani v sekundach (jinak 0).
    """

    failure: str = ""
    retry_after: int = 0

    def __init__(self, code: int, name: str, message: str) -> None:
        super().__init__(message)
        self.code = code
        self.name = name
        self.message = message

    def __str__(self) -> str:
        return self.message or self.name

    @property
    def detail(self) -> str:
        """Text chyby bez predpony jmena kodu (`"Busy: blocked:900"` -> `"blocked:900"`)."""
        prefix = self.name + ": "
        return self.message[len(prefix):] if self.message.startswith(prefix) else self.message


class InvalidArgumentError(ApError):
    """Volajici predal neplatny parametr nebo zavolal operaci v nepovolenem stavu (kod 1)."""


class NotFoundError(ApError):
    """Polozka, zarizeni, soubor nebo zadost neexistuje (kod 2)."""


class PeerOfflineError(NotFoundError):
    """`Device.connect_to`: cilove zarizeni nema aktivni ridici spojeni (`failure == "peer_offline"`).

    Zpravu lze zanechat v offline schrance cile (`Device.mailbox_put`).
    """


class FormatError(ApError):
    """Data maji neplatny format (zprava, seznam zarizeni, ramec, kodovani nebo UTF-8; kod 4)."""


class UnsupportedError(ApError):
    """Operace neni v teto konfiguraci nebo na teto platforme podporovana (kod 5)."""


class InternalError(ApError):
    """Vnitrni chyba knihovny (kod 10)."""


class VerificationFailedError(ApError):
    """Podpis, overovaci znacka AEAD, certifikat nebo pripnuty klic nesouhlasi (kod 11)."""


class LibraryNotFoundError(ImportError):
    """Sdilena knihovna `ap`, hlavicka `ap_c.h` nebo `cffi` nejde najit ci nacist."""


# Kod chyby C API -> trida vyjimky (ostatni kody vraci zakladni ApError).
ERROR_CLASSES: dict[int, type[ApError]] = {
    1: InvalidArgumentError,
    2: NotFoundError,
    4: FormatError,
    5: UnsupportedError,
    10: InternalError,
    11: VerificationFailedError,
}
