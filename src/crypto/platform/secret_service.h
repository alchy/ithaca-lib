// @component crypto_platform
// @purpose   Vnitrni rozhrani systemoveho trezoru Secret Service (D-Bus, napr. GNOME Keyring, KWallet): ulozit, najit a smazat binarni tajemstvi podle atributu; adaptery libsecret a "neni" a vymena za fake v testech.
// @depends   core, crypto
// @thread    any
//
// Doplnek add/linux-keys. Logika Linuxu (linux_store.cpp) mluvi jen s timto rozhranim, takze ji testy
// overi i na macOS s fake implementaci, bez skutecneho trezoru. Skutecna implementace je
// secret_service_libsecret.cpp (kdyz CMake najde libsecret-1), jinak secret_service_none.cpp.
//
// Vyznam kodu chyb (dulezity pro volbu uloziste, viz linux_store.h):
//   Unsupported  trezor tu neni: preklad bez libsecret, chybi sbernice D-Bus relace, sluzbu nikdo
//                neposkytuje, neni vychozi kolekce. Jen pri ZAKLADANI se pak smi pouzit soubor.
//   Device       trezor je, ale operaci odmitl nebo selhal (zamcena vychozi kolekce, chyba D-Bus).
//                Nikdy se neresi souborem (zadne tiche oslabeni uloziste).
//   NotFound     lookup: polozka s temito atributy neni.
#pragma once

#include <ithaca/core/result.h>
#include <ithaca/crypto/secret_bytes.h>

#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace ithaca::crypto::platform {

struct SecretAttribute {
    std::string name;
    std::string value;
};
using SecretAttributes = std::vector<SecretAttribute>;

class SecretService {
public:
    virtual ~SecretService() = default;
    // Lze ted do trezoru zapisovat a cist? ok; Unsupported (trezor neni); Device (zamceny, chyba).
    virtual Status probe() = 0;
    // Ulozi tajemstvi do vychozi kolekce pod atributy; polozku se stejnymi atributy nahradi.
    // Chyba: Unsupported, Device.
    virtual Status store(const SecretAttributes& attributes, std::string_view label, ByteView secret) = 0;
    // Najde tajemstvi podle atributu. Chyba: NotFound, Unsupported, Device.
    virtual Result<SecretBytes> lookup(const SecretAttributes& attributes) = 0;
    // Smaze vsechny polozky, ktere maji tyto atributy (i podmnozinu jejich atributu). Nic nenalezeno
    // neni chyba. Chyba: Unsupported, Device.
    virtual Status clear(const SecretAttributes& attributes) = 0;
};

// Skutecny trezor systemu (libsecret) nebo implementace "neni" (vse Unsupported), podle prekladu.
// Chybu nehlasi. Implementace: secret_service_libsecret.cpp / secret_service_none.cpp.
std::shared_ptr<SecretService> systemSecretService();

// Jmeno implementace pro log a diagnostiku: "libsecret" nebo "none". Chybu nehlasi.
const char* secretServiceImplementationName() noexcept;

}  // namespace ithaca::crypto::platform
