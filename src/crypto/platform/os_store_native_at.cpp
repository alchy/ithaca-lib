// @component crypto_platform
// @purpose   Varianty openNativeAt / createNativeAt / deleteNativeAt pro adaptery bez souboru klicu v profilu (macOS, Windows, os_store_none): slozku profilu ignoruji a preposilaji na openNative / createNative / deleteNative.
// @depends   core, crypto
// @thread    any
//
// Doplnek add/linux-keys. Linux ma vlastni implementaci v os_store_linux.cpp (druh "linux_file" drzi
// skalary v souboru profilu); tento soubor se na Linuxu neprelozi (CMake).
#include "os_store.h"

namespace ithaca::crypto::platform {

Result<std::unique_ptr<NativeKeyPair>> openNativeAt(std::string_view kind, std::string_view slot_hex, std::string_view) {
    return openNative(kind, slot_hex);
}

Result<std::unique_ptr<NativeKeyPair>> createNativeAt(std::string_view kind, std::string_view slot_hex, std::string_view) {
    return createNative(kind, slot_hex);
}

Status deleteNativeAt(std::string_view kind, std::string_view slot_hex, std::string_view) {
    return deleteNative(kind, slot_hex);
}

}  // namespace ithaca::crypto::platform
