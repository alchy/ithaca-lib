// @component crypto_platform
// @purpose   Adapter uloziste OS pro Linux: tajemstvi a klice zarizeni v Secret Service ("linux_keyring"), kdyz trezor neni, v souboru profilu ("linux_file"); logika v linux_store.cpp.
// @depends   core, crypto
// @thread    any
//
// Doplnek add/linux-keys (nahrazuje na Linuxu os_store_none.cpp, ktery zustava pro jine systemy).
// Trezor: systemSecretService() (libsecret, kdyz ho CMake nasel; jinak "neni"), v testech fake pres
// linux_store::setSecretServiceForTesting. Klice zarizeni nedrzi uloziste tajemstvi (secretHeldKind
// je nullptr): oba druhy jsou nativeKinds(), aby PlatformDeviceKeys zkusil trezor, pak soubor.
#include "linux_store.h"
#include "os_store.h"
#include "secret_service.h"

#include <memory>
#include <mutex>

namespace ithaca::crypto::platform {

namespace {

std::mutex& serviceMutex() {
    static std::mutex mutex;
    return mutex;
}

std::shared_ptr<SecretService>& overrideSlot() {
    static std::shared_ptr<SecretService> service;
    return service;
}

std::shared_ptr<SecretService> currentService() {
    const std::lock_guard<std::mutex> lock(serviceMutex());
    if (overrideSlot() != nullptr) return overrideSlot();
    static const std::shared_ptr<SecretService> system = systemSecretService();
    return system;
}

}  // namespace

void linux_store::setSecretServiceForTesting(std::shared_ptr<SecretService> service) {
    const std::lock_guard<std::mutex> lock(serviceMutex());
    overrideSlot() = std::move(service);
}

// ---- Tajemstvi ----------------------------------------------------------------------------------

const char* secretBackendName() noexcept {
    try {
        return linux_store::backendName(*currentService());
    } catch (...) {
        return linux_store::kFileKind;
    }
}
Status       storeSecret(const SecretSlot& slot, ByteView secret) { return linux_store::storeSecret(*currentService(), slot, secret); }
Result<bool> storeSecretIfAbsent(const SecretSlot& slot, ByteView secret) {
    return linux_store::storeSecretIfAbsent(*currentService(), slot, secret);
}
Result<SecretBytes> loadSecret(const SecretSlot& slot) { return linux_store::loadSecret(*currentService(), slot); }
Status              deleteSecret(const SecretSlot& slot) { return linux_store::deleteSecret(*currentService(), slot); }

// ---- Klice --------------------------------------------------------------------------------------

std::vector<NativeKind> nativeKinds() { return linux_store::nativeKinds(); }
const char*             secretHeldKind() noexcept { return nullptr; }

// Varianty bez slozky profilu: "linux_file" ji potrebuje (InvalidArgument), "linux_keyring" ne.
Result<std::unique_ptr<NativeKeyPair>> openNative(std::string_view kind, std::string_view slot_hex) {
    return linux_store::openKeys(*currentService(), kind, slot_hex, {});
}
Result<std::unique_ptr<NativeKeyPair>> createNative(std::string_view kind, std::string_view slot_hex) {
    return linux_store::createKeys(*currentService(), kind, slot_hex, {});
}
Status deleteNative(std::string_view kind, std::string_view slot_hex) {
    return linux_store::deleteKeys(*currentService(), kind, slot_hex, {});
}

Result<std::unique_ptr<NativeKeyPair>> openNativeAt(std::string_view kind, std::string_view slot_hex, std::string_view metadata_dir) {
    return linux_store::openKeys(*currentService(), kind, slot_hex, metadata_dir);
}
Result<std::unique_ptr<NativeKeyPair>> createNativeAt(std::string_view kind, std::string_view slot_hex,
                                                      std::string_view metadata_dir) {
    return linux_store::createKeys(*currentService(), kind, slot_hex, metadata_dir);
}
Status deleteNativeAt(std::string_view kind, std::string_view slot_hex, std::string_view metadata_dir) {
    return linux_store::deleteKeys(*currentService(), kind, slot_hex, metadata_dir);
}

}  // namespace ithaca::crypto::platform
