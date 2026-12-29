// @component crypto
// @purpose   Odvozeni klice z hesla PBKDF2-HMAC-SHA256 a PBKDF2-HMAC-SHA512 (RFC 8018 / RFC 6070).
// @depends   core
// @thread    any
//
// Pro zpetnou kompatibilitu s formaty a protokoly, ktere predepisuji PBKDF2-HMAC-SHA256/SHA-512.
// Pro nove navrhy davej prednost pametove narocnemu Argon2id (<ithaca/crypto/argon2.h>).
//
// Implementace deleguje na mbedTLS (mbedtls_pkcs5_pbkdf2_hmac_ext) a NEBERE globalni zamek PSA
// Crypto, takze dlouhy vypocet (napr. 600 000 iteraci) neblokuje TLS ani AEAD na jinych vlaknech.
// Vystup je SecretBytes (nuluje se pri zaniku i na chybove ceste).
//
// Vlakno: libovolne mimo RT a mimo GUI vlakno (CPU narocne podle poctu iteraci). Bez I/O.
#pragma once

#include <ithaca/core/result.h>
#include <ithaca/crypto/secret_bytes.h>

#include <cstddef>
#include <cstdint>

namespace ithaca::crypto {

inline constexpr uint32_t kPbkdf2MinIterations = 1;
inline constexpr uint32_t kPbkdf2MaxIterations = 10'000'000;
inline constexpr size_t   kPbkdf2MinOutputSize = 1;
inline constexpr size_t   kPbkdf2MaxOutputSize = 1024;

// PBKDF2-HMAC-SHA256 (RFC 8018 / RFC 6070). Bez globalniho PSA zamku.
// Heslo i sul smeji byt prazdne; citlivou pamet hesla si volajici vynuluje sam (secureZero).
// Chyba: InvalidArgument (iterations mimo [kPbkdf2MinIterations, kPbkdf2MaxIterations] nebo
// output_size mimo [kPbkdf2MinOutputSize, kPbkdf2MaxOutputSize]), Internal.
Result<SecretBytes> pbkdf2HmacSha256(ByteView password, ByteView salt,
                                     uint32_t iterations, size_t output_size);

// PBKDF2-HMAC-SHA512 (RFC 8018). Bez globalniho PSA zamku.
// Heslo i sul smeji byt prazdne; citlivou pamet hesla si volajici vynuluje sam (secureZero).
// Chyba: InvalidArgument (iterations nebo output_size mimo povolene meze), Internal.
Result<SecretBytes> pbkdf2HmacSha512(ByteView password, ByteView salt,
                                     uint32_t iterations, size_t output_size);

}  // namespace ithaca::crypto
