// @component crypto_platform
// @purpose   Logika uloziste klicu a tajemstvi na Linuxu nad rozhranim SecretService: trezor Secret Service ("linux_keyring"), jinak soubor v profilu ("linux_file"); zaloha jen pri zakladani, nikdy u ulozenych dat.
// @depends   core, crypto
// @thread    any
//
// Doplnek add/linux-keys. Platformove nezavisly kod (POSIX, testuje se i na macOS s fake SecretService);
// adapter os_store_linux.cpp ho vola se skutecnym trezorem (systemSecretService) nebo s fake z testu.
//
// Klice zarizeni (PlatformDeviceKeys) - dva nehardwarove druhy v poradi pokusu:
//   "linux_keyring"  oba soukrome skalary P-256 (64 B) jako jedna polozka Secret Service
//                    (atributy ithaca-kind = "pdk/v1", ithaca-slot = slot_hex)
//   "linux_file"     oba skalary v souboru <metadata_dir>/.ithaca_pdk_<32 hex>.key (0600, slozka 0700,
//                    kontrolni soucet SHA-256 vazany na slot); SOFTWAROVE uloziste, zadna ochrana pred
//                    spravcem stroje ani procesem stejneho uzivatele
// Druh "linux_keyring" vraci Unsupported, kdyz trezor neni (pak PlatformDeviceKeys zalozi "linux_file"
// a duvod da do fallbackReason). Zamceny trezor = Device, zadna zaloha.
//
// Tajemstvi (PlatformSecretStore) - soubor <metadata_dir>/.ithaca_pss_<32 hex>.bin je vzdy, a je to:
//   - zaznam "soubor": tajemstvi primo v souboru (trezor nebyl pri zalozeni k dispozici), nebo
//   - zaznam "ukazatel": nahodne id polozky v Secret Service (ithaca-kind = "pss/v1", ithaca-slot,
//     ithaca-item), tajemstvi je jen v trezoru.
// Bez souboru = NotFound. Ukazatel a nedostupny trezor = Device (nikdy nove tajemstvi ani soubor).
// Prepis (storeSecret) tajemstvi z trezoru do souboru nepresune: trezor nedostupny = Device.
#pragma once

#include "os_store.h"
#include "secret_service.h"

#include <memory>
#include <string_view>
#include <vector>

namespace ithaca::crypto::platform::linux_store {

inline constexpr const char* kKeyringKind = "linux_keyring";
inline constexpr const char* kFileKind = "linux_file";

// ---- Tajemstvi ----------------------------------------------------------------------------------

// Kam by ted slo nove tajemstvi: "linux_keyring" (trezor je, i zamceny) nebo "linux_file". Chybu nehlasi.
const char* backendName(SecretService& service) noexcept;
Status              storeSecret(SecretService& service, const SecretSlot& slot, ByteView secret);
Result<bool>        storeSecretIfAbsent(SecretService& service, const SecretSlot& slot, ByteView secret);
Result<SecretBytes> loadSecret(SecretService& service, const SecretSlot& slot);
Status              deleteSecret(SecretService& service, const SecretSlot& slot);

// ---- Klice zarizeni -------------------------------------------------------------------------------

// {"linux_keyring", false}, {"linux_file", false}.
std::vector<NativeKind> nativeKinds();
// Smlouva jako openNative / createNative / deleteNative v os_store.h. Neznamy druh = Unsupported.
// "linux_file" bez metadata_dir = InvalidArgument.
Result<std::unique_ptr<NativeKeyPair>> openKeys(SecretService& service, std::string_view kind, std::string_view slot_hex,
                                                std::string_view metadata_dir);
Result<std::unique_ptr<NativeKeyPair>> createKeys(SecretService& service, std::string_view kind, std::string_view slot_hex,
                                                  std::string_view metadata_dir);
Status deleteKeys(SecretService& service, std::string_view kind, std::string_view slot_hex, std::string_view metadata_dir);

// ---- Testovaci sev (jen os_store_linux.cpp) -------------------------------------------------------

// Nahradi trezor, ktery pouziva adapter os_store_linux.cpp (nullptr = zpet na systemSecretService()).
// Jen pro testy; produkcni kod ho nevola.
void setSecretServiceForTesting(std::shared_ptr<SecretService> service);

}  // namespace ithaca::crypto::platform::linux_store
