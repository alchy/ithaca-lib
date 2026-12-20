// @component crypto_platform
// @purpose   Adapter uloziste OS pro systemy bez podpory (Linux a dalsi): kazda operace vraci Unsupported.
// @depends   core
// @thread    any
//
// WIP (audit-fixes) mel na Linuxu klic sifrujici klic (KEK) v jadernem keyringu uzivatele (@u). Ten neni trvaly: po
// restartu nebo odhlaseni zmizi a s nim i tajemstvi a identita zarizeni. Proto se neprevzal; trvale
// uloziste pro Linux (Secret Service nebo TPM2) je otevrena polozka (docs/api/crypto_platform.md).
#include "os_store.h"

namespace ithaca::crypto::platform {

namespace {

Error unsupported() {
    return makeError(ErrorCode::Unsupported, "no persistent OS key store on this platform (macOS and Windows only)");
}

}  // namespace

const char* secretBackendName() noexcept { return "unsupported"; }
Status      storeSecret(const SecretSlot&, ByteView) { return unsupported(); }
Result<bool> storeSecretIfAbsent(const SecretSlot&, ByteView) { return unsupported(); }
Result<SecretBytes> loadSecret(const SecretSlot&) { return unsupported(); }
Status      deleteSecret(const SecretSlot&) { return unsupported(); }

std::vector<NativeKind> nativeKinds() { return {}; }
const char*             secretHeldKind() noexcept { return nullptr; }
Result<std::unique_ptr<NativeKeyPair>> openNative(std::string_view, std::string_view) { return unsupported(); }
Result<std::unique_ptr<NativeKeyPair>> createNative(std::string_view, std::string_view) { return unsupported(); }
Status deleteNative(std::string_view, std::string_view) { return unsupported(); }

}  // namespace ithaca::crypto::platform
