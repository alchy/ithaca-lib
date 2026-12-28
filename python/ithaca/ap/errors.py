"""Vyjimky balicku ap.

@component ap-python
@purpose Vyjimka ApError a jeji podtridy podle kodu chyby C API (stejne kody jako ithaca::ErrorCode).
@depends -
"""
from __future__ import annotations


class ApError(Exception):
    """Chyba vracena jadrem ap. `code` je kod C API, `name` jeho jmeno ("InvalidArgument"),
    `message` anglicky text bez tajemstvi."""

    def __init__(self, code: int, name: str, message: str):
        super().__init__(message)
        self.code = code
        self.name = name
        self.message = message

    def __str__(self) -> str:
        return self.message or self.name

    @property
    def detail(self) -> str:
        """Text chyby bez jmena kodu na zacatku ("Busy: blocked:900" -> "blocked:900"). U vzdaleneho
        pristupu je to duvod: policy_denied, password_required, bad_password, blocked:<s>,
        verifier_unavailable, host_key_mismatch."""
        prefix = self.name + ": "
        return self.message[len(prefix):] if self.message.startswith(prefix) else self.message


class InvalidArgumentError(ApError):
    """Volajici predal spatny parametr nebo zavolal operaci ve stavu, kdy nejde."""


class NotFoundError(ApError):
    """Polozka, zarizeni nebo zadost neexistuje (kod 2, NotFound)."""


class PeerOfflineError(NotFoundError):
    """Device.connect_to: relay odmitl spojeni, protoze cil nema ridici spojeni (peer_offline).
    Zpravu lze nechat ve schrance cile (Device.mailbox_put); `failure` == "peer_offline"."""


class FormatError(ApError):
    """Data maji spatny format (zprava, seznam zarizeni, ramec)."""


class VerificationFailedError(ApError):
    """Podpis nebo overovaci znacka nesouhlasi - data nejsou prava."""


class UnsupportedError(ApError):
    """Operace neni v teto situaci podporovana (kod 5, Unsupported): relay nevyjednal potrebnou verzi
    protokolu (napr. pridani zarizeni bez verze 4), jina verze QR, uloziste klicu bez mazani. Podtrida
    ApError, takze `except ApError` s testem `name == "Unsupported"` funguje dal."""


class InternalError(ApError):
    """Chyba uvnitr knihovny."""


class LibraryNotFoundError(ImportError):
    """Sdilena knihovna ap nebo hlavicka ap_c.h nejde najit nebo nacist."""


# Kod chyby C API -> trida vyjimky (ostatni kody davaji ApError).
ERROR_CLASSES = {1: InvalidArgumentError, 2: NotFoundError, 4: FormatError, 5: UnsupportedError, 10: InternalError, 11: VerificationFailedError}
