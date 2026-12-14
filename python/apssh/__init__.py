"""Protokol apssh pro Python: tenka vrstva nad sdilenou knihovnou apssh (C API, cffi).

@component apssh-python
@purpose Verejne rozhrani balicku apssh: fasada Device, sluzba vzdaleneho pristupu AccessService, chat ChatService, moduly core (automaty, spojeni, pomocne funkce) a server (relay) a vyjimky.
@depends -

    import apssh                      # apssh.Device: zarizeni s profilem na disku (fasada)
                                      # apssh.AccessService: cil vzdalenych prikazu (Device.exec)
                                      # apssh.ChatService: chat mezi zarizenimi uctu (apssh.chat)
    import apssh.core, apssh.server   # automaty, spojeni nad siti, jadro pro relay

Balicek nema zadnou logiku protokolu; tu drzi kompilovane jadro (include/ithaca/apssh/apssh_c.h).
Sdilenou knihovnu hleda apssh._native (promenna APSSH_LIBRARY, slozka balicku, build*/apssh).
Pouziti: docs/api/apssh_python.md.
"""
from .errors import (ApsshError, FormatError, InternalError, InvalidArgumentError, LibraryNotFoundError,
                     VerificationFailedError)

__all__ = ["ApsshError", "InvalidArgumentError", "FormatError", "VerificationFailedError", "InternalError",
           "LibraryNotFoundError", "Device", "Session", "AccessService", "access_available", "ChatService", "run_chat"]


def __getattr__(name):
    # Device a Session nacitaji sdilenou knihovnu; `import apssh` samo ji nepotrebuje.
    if name in ("Device", "Session", "AccessService", "access_available"):
        from . import device
        return getattr(device, name)
    if name in ("ChatService", "run_chat"):
        from . import chat
        return getattr(chat, name)
    raise AttributeError("module 'apssh' has no attribute %r" % name)
