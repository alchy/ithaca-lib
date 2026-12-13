"""Protokol apssh pro Python: tenka vrstva nad sdilenou knihovnou apssh (C API, cffi).

@component apssh-python
@purpose Verejne rozhrani balicku apssh: moduly core (zarizeni, pomocne funkce) a server (relay) a vyjimky.
@depends -

    import apssh.core, apssh.server

Balicek nema zadnou logiku protokolu; tu drzi kompilovane jadro (include/ithaca/apssh/apssh_c.h).
Sdilenou knihovnu hleda apssh._native (promenna APSSH_LIBRARY, slozka balicku, build*/apssh).
Pouziti: docs/api/apssh_python.md.
"""
from .errors import (ApsshError, FormatError, InternalError, InvalidArgumentError, LibraryNotFoundError,
                     VerificationFailedError)

__all__ = ["ApsshError", "InvalidArgumentError", "FormatError", "VerificationFailedError", "InternalError",
           "LibraryNotFoundError"]
