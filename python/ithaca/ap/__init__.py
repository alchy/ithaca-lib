"""Protokol ap pro Python: tenka vrstva nad sdilenou knihovnou ap (C API, cffi).

@component ap-python
@purpose Verejne rozhrani balicku ap: fasada Device, moduly core (automaty, spojeni, pomocne funkce) a server (relay) a vyjimky.
@depends -

    from ithaca import ap                    # ap.Device: zarizeni s profilem na disku (fasada)
    import ithaca.ap.core, ithaca.ap.server  # automaty, spojeni nad siti, jadro pro relay

Balicek nema zadnou logiku protokolu; tu drzi kompilovane jadro (include/ithaca/ap/ap_c.h).
Sdilenou knihovnu hleda ap._native (promenna AP_LIBRARY, slozka balicku, build*/ap).
Pouziti: docs/api/ap_python.md.
"""
from .errors import (ApError, FormatError, InternalError, InvalidArgumentError, LibraryNotFoundError,
                     VerificationFailedError)

__all__ = ["ApError", "InvalidArgumentError", "FormatError", "VerificationFailedError", "InternalError",
           "LibraryNotFoundError", "Device", "Session"]


def __getattr__(name):
    # Device a Session nacitaji sdilenou knihovnu; `from ithaca import ap` samo ji nepotrebuje.
    if name in ("Device", "Session"):
        from . import device
        return getattr(device, name)
    raise AttributeError("module 'ithaca.ap' has no attribute %r" % name)
