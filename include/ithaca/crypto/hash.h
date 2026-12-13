// @component crypto
// @purpose   SHA-256, HMAC-SHA256 a HKDF-SHA256 (RFC 5869: cele, jen extract, jen expand).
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

}  // namespace ithaca::crypto
