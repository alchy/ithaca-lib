"""Protokol ap pro Python: tenka vrstva nad sdilenou knihovnou ap (C API, cffi).

@component ap-python
@purpose Verejne rozhrani balicku ap: fasada Device, moduly core (automaty, spojeni, pomocne funkce) a server (relay) a vyjimky.
@depends -

    from ithaca import ap                    # ap.Device: zarizeni s profilem na disku (fasada)
    import ithaca.ap.core, ithaca.ap.server  # automaty, spojeni nad siti, jadro pro relay

Balicek nema zadnou logiku protokolu; tu drzi kompilovane jadro (include/ithaca/ap/ap_c.h).
Sdilenou knihovnu hleda ap._native (use_library(), promenna AP_LIBRARY, slozka balicku, build*/ap).
Pouziti: docs/api/ap_python.md.
"""
from .errors import (ApError, FormatError, InternalError, InvalidArgumentError, LibraryNotFoundError, NotFoundError,
                     PeerOfflineError, UnsupportedError, VerificationFailedError)

__all__ = ["ApError", "InvalidArgumentError", "FormatError", "VerificationFailedError", "InternalError",
           "NotFoundError", "PeerOfflineError", "UnsupportedError",
           "LibraryNotFoundError", "Device", "Session", "HardwareKeys", "p256_der_to_raw64",
           "last_error_info", "pbkdf2_hmac_sha256", "pbkdf2_hmac_sha512", "use_library"]

_chosen_library = None   # cesta z use_library(); cte ji ap._native pri nacteni


def use_library(path) -> None:
    """Zvoli sdilenou knihovnu s rozhranim ap_* (napr. knihovnu aplikace, ktera ap_* obsahuje).

    Plati pred prvnim nactenim knihovny a ma prednost pred AP_LIBRARY. Kdyz uz je nactena jina
    knihovna, vyhodi LibraryNotFoundError (dve knihovny v jednom procesu nejdou); stejna cesta
    znovu nevadi.
    """
    import sys
    from pathlib import Path
    global _chosen_library
    chosen = Path(path).resolve()
    native = sys.modules.get(__name__ + "._native")
    if native is not None:
        if Path(native.LIBRARY_PATH).resolve() != chosen:
            raise LibraryNotFoundError("ap: knihovna uz je nactena z %s, use_library(%s) prisel pozde"
                                       % (native.LIBRARY_PATH, chosen))
        return
    _chosen_library = chosen


def __getattr__(name):
    # Device, Session, HardwareKeys a pomocne funkce nacitaji sdilenou knihovnu az pri pristupu;
    # samotne `from ithaca import ap` ji nenacita, aby pred nim slo zavolat use_library().
    if name in ("Device", "Session"):
        from . import device
        return getattr(device, name)
    if name in ("HardwareKeys", "p256_der_to_raw64", "last_error_info"):
        from . import core
        return getattr(core, name)
    if name in ("pbkdf2_hmac_sha256", "pbkdf2_hmac_sha512"):
        from . import primitives
        return getattr(primitives, name)
    raise AttributeError("module 'ithaca.ap' has no attribute %r" % name)
