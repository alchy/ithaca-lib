"""Chyba modulu ithaca_artifact.

@component artifact-python
@purpose Vyjimka ArtifactError s kodem chyby stejnym jako ithaca::ErrorCode v C++.
@depends -
"""
from __future__ import annotations

# Kody chyb (stejna jmena jako ithaca::ErrorCode v C++).
INVALID_ARGUMENT = "InvalidArgument"   # volajici predal spatny parametr
NOT_FOUND = "NotFound"                 # soubor nebo priloha neexistuje
IO = "Io"                              # cteni / zapis selhal
FORMAT = "Format"                      # data maji spatny format
UNSUPPORTED = "Unsupported"            # tohle Python modul neumi
BUSY = "Busy"                          # zapisovatel prepisuje rychleji, nez jde artefakt otevrit


class ArtifactError(Exception):
    """Chyba cteni nebo zapisu artefaktu. `code` je jeden z kodu vyse, `message` anglicky text."""

    def __init__(self, code: str, message: str):
        super().__init__(message)
        self.code = code
        self.message = message

    def __str__(self) -> str:
        """Text ve tvaru "Format: popis" (stejny jako errorText v C++)."""
        return "%s: %s" % (self.code, self.message) if self.message else self.code
