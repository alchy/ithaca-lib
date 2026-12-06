// @component io
// @purpose   Nativni adapter portu Vfs nad std::filesystem (skutecny disk).
// @depends   -
// @thread    any
#pragma once

#include <ithaca/io/vfs.h>

namespace ithaca::io {

// Jedina instance adapteru skutecneho disku (bez stavu, zije po celou dobu procesu).
// Vlakno: libovolne; metody adapteru smi volat vice vlaken soucasne. Chybu nehlasi.
Vfs& nativeVfs();

}  // namespace ithaca::io
