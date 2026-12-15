"""Vyjimky balicku apssh.

@component apssh-python
@purpose Vyjimka ApsshError a jeji podtridy podle kodu chyby C API (stejne kody jako ithaca::ErrorCode).
@depends -
"""
from __future__ import annotations


class ApsshError(Exception):
    """Chyba vracena jadrem apssh. `code` je kod C API, `name` jeho jmeno ("InvalidArgument"),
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


class InvalidArgumentError(ApsshError):
    """Volajici predal spatny parametr nebo zavolal operaci ve stavu, kdy nejde."""


class FormatError(ApsshError):
    """Data maji spatny format (zprava, seznam zarizeni, ramec)."""


class VerificationFailedError(ApsshError):
    """Podpis nebo overovaci znacka nesouhlasi - data nejsou prava."""


class InternalError(ApsshError):
    """Chyba uvnitr knihovny."""


class LibraryNotFoundError(ImportError):
    """Sdilena knihovna apssh nebo hlavicka apssh_c.h nejde najit nebo nacist."""


# Kod chyby C API -> trida vyjimky (ostatni kody davaji ApsshError).
ERROR_CLASSES = {1: InvalidArgumentError, 4: FormatError, 10: InternalError, 11: VerificationFailedError}
