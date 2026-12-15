// @component apssh_secure
// @purpose   Otisky klicu, id zarizeni, parovaci kod a jejich zobrazeni (64 hex, 16 skupin po 4).
// @depends   core, crypto
// @thread    any
//
// otisk         = SHA-256(role || 0x00 || klic)          apssh-protocol.md, kap. 2
// parovaci kod  = SHA-256("apssh-pair/1" || 0x00 || signing_key || user_public_key)
// Stejne bajty klice v jine roli daji jiny otisk. Porovnava se vzdy celych 64 znaku; zkraceny
// popisek je jen do seznamu. Vlakno: libovolne mimo RT (alokace, zamek komponenty crypto).
// Chyba Internal u vsech funkci s Result = selhani kryptograficke knihovny.
#pragma once

#include <ithaca/apssh/secure/types.h>
#include <ithaca/core/result.h>
#include <ithaca/crypto/p256.h>
#include <ithaca/crypto/x25519.h>

#include <string>

namespace ithaca::apssh::secure {

// Otisk podpisoveho klice zarizeni (role "apssh-device/1") = device_id.
Result<DeviceId> deviceIdOf(const crypto::P256PublicKey& signing_key);
// Otisk uzivatelskeho klice (role "apssh-user/1") = kod bezpecnosti.
Result<Fingerprint> userKeyFingerprint(const crypto::P256PublicKey& user_public_key);
// Otisk klice sluzby relay (role "apssh-service/1").
Result<Fingerprint> serviceKeyFingerprint(const crypto::X25519PublicKey& service_key);

// Parovaci kod noveho zarizeni a uctu (R2). Nikdy se nezkracuje.
Result<Fingerprint> pairingCode(const crypto::P256PublicKey& signing_key, const crypto::P256PublicKey& user_public_key);

// Zobrazeni otisku nebo parovaciho kodu: 64 hex znaku velkymi pismeny, 16 skupin po 4, 4 radky
// po 4 skupinach; skupiny deli mezera, radky LF. Chybu nehlasi.
std::string fingerprintDisplay(const Fingerprint& fingerprint);
// 64 hex znaku velkymi pismeny bez mezer (tvar v logu). Chybu nehlasi.
std::string fingerprintHex(const Fingerprint& fingerprint);
// Zkraceny popisek do seznamu: prvni 4 znaky, U+2026, posledni 4 znaky ("3F9A…0C21"), UTF-8.
// Nikdy k porovnani. Chybu nehlasi.
std::string fingerprintShort(const Fingerprint& fingerprint);

}  // namespace ithaca::apssh::secure
