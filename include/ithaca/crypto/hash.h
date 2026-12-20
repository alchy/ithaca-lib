// @component crypto
// @purpose   SHA-256 (najednou i po castech), HMAC-SHA1/256/512 a HKDF-SHA256 (RFC 5869: cele, jen extract, jen expand).
// @depends   core
// @thread    any
//
// Vsechny funkce: vlakno libovolne mimo RT (alokace, zamek komponenty). Chyba Internal znamena
// selhani knihovny mbedTLS (napr. inicializace) - za bezneho provozu nenastava.
#pragma once

#include <ithaca/core/result.h>
#include <ithaca/crypto/secret_bytes.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>

namespace ithaca::crypto {

inline constexpr size_t kSha256Size = 32;
using Sha256Digest = std::array<uint8_t, kSha256Size>;

// Nejdelsi vystup HKDF-SHA256 (255 bloku po 32 bajtech).
inline constexpr size_t kHkdfSha256MaxLength = 255 * kSha256Size;

// SHA-256 dat. Chyba: Internal.
Result<Sha256Digest> sha256(ByteView data);

// HMAC-SHA256 (RFC 2104). Klic smi byt prazdny i delsi nez blok.
// Chyba: InvalidArgument (klic delsi nez 8191 bajtu), Internal.
Result<Sha256Digest> hmacSha256(ByteView key, ByteView data);

// HKDF-SHA256, extract + expand v jednom kroku: `length` bajtu z `input_key_material`.
// `salt` a `info` smeji byt prazdne. Chyba: InvalidArgument (length 0 nebo nad
// kHkdfSha256MaxLength), Internal.
Result<SecretBytes> hkdfSha256(ByteView salt, ByteView input_key_material, ByteView info, size_t length);

// HKDF-Extract: pseudonahodny klic (PRK, 32 bajtu) = HMAC-SHA256(salt, input_key_material).
// Chyba: Internal.
Result<SecretBytes> hkdfSha256Extract(ByteView salt, ByteView input_key_material);

// HKDF-Expand: `length` bajtu z PRK. Chyba: InvalidArgument (PRK nema 32 bajtu, length 0 nebo
// nad kHkdfSha256MaxLength), Internal.
Result<SecretBytes> hkdfSha256Expand(ByteView pseudorandom_key, ByteView info, size_t length);

// --- Doplnky: HMAC-SHA1 a HMAC-SHA512, SHA-256 po castech ----------------------------------------

inline constexpr size_t kSha1Size = 20;
inline constexpr size_t kSha512Size = 64;
using Sha1Digest = std::array<uint8_t, kSha1Size>;
using Sha512Digest = std::array<uint8_t, kSha512Size>;

// HMAC-SHA1 (RFC 2104, vektory RFC 2202). Jen pro protokoly, ktere ho predepisuji (TOTP RFC 6238
// s vychozim algoritmem SHA1); pro novy navrh pouzij hmacSha256. Klic smi byt prazdny i delsi
// nez blok. Chyba: InvalidArgument (klic delsi nez 8191 bajtu), Internal.
Result<Sha1Digest> hmacSha1(ByteView key, ByteView data);

// HMAC-SHA512 (RFC 2104, vektory RFC 4231). Klic smi byt prazdny i delsi nez blok.
// Chyba: InvalidArgument (klic delsi nez 8191 bajtu), Internal.
Result<Sha512Digest> hmacSha512(ByteView key, ByteView data);

// SHA-256 dat, ktera prichazeji po castech (soubor cteny po blocich, proud prilohy). Vysledek je
// stejny jako sha256() nad spojenymi castmi. Pouziti: update() libovolnekrat, pak jednou finish().
// Po finish() (i neuspesnem) je objekt ukonceny: dalsi update()/finish() vrati InvalidArgument,
// dokud se nezavola reset(). Zamek komponenty se bere jen na dobu jednoho volani.
// Vlakno: jeden objekt patri jednomu vlaknu; ruzne objekty smi bezet soubezne. Mimo RT.
class Sha256Stream {
public:
    Sha256Stream();
    ~Sha256Stream();
    Sha256Stream(Sha256Stream&& other) noexcept;
    Sha256Stream& operator=(Sha256Stream&& other) noexcept;
    Sha256Stream(const Sha256Stream&) = delete;
    Sha256Stream& operator=(const Sha256Stream&) = delete;

    // Prida dalsi cast dat (smi byt prazdna). Chyba: InvalidArgument (po finish), Internal.
    Status update(ByteView data);
    // Dokonci vypocet a vrati otisk vsech dosud pridanych dat. Chyba: InvalidArgument (podruhe
    // bez reset), Internal.
    Result<Sha256Digest> finish();
    // Zahodi rozpracovany vypocet; objekt jde pouzit znovu od zacatku. Chybu nehlasi.
    void reset() noexcept;

private:
    struct State;
    std::unique_ptr<State> state_;
};

}  // namespace ithaca::crypto
