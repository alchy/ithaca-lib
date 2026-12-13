// @component crypto
// @purpose   Overene sifrovani s pridruzenymi daty (AEAD): ChaCha20-Poly1305 (RFC 8439) a AES-256-GCM.
// @depends   core
// @thread    any
//
// Oba algoritmy: klic 32 bajtu, nonce 96 bitu (12 bajtu), znacka 16 bajtu pripojena za sifrovy text.
// POZOR: stejna dvojice (klic, nonce) se NESMI pouzit dvakrat - o jedinecnost nonce se stara volajici.
// Vlakno: libovolne mimo RT (alokace, zamek komponenty).
#pragma once

#include <ithaca/core/result.h>
#include <ithaca/crypto/secret_bytes.h>

#include <cstddef>
#include <cstdint>
#include <vector>

namespace ithaca::crypto {

enum class AeadAlgorithm : uint8_t {
    ChaCha20Poly1305,   // IETF varianta, RFC 8439
    Aes256Gcm,          // NIST SP 800-38D
};

inline constexpr size_t kAeadKeySize   = 32;
inline constexpr size_t kAeadNonceSize = 12;
inline constexpr size_t kAeadTagSize   = 16;

// Zasifruje `plaintext` a overi i `associated_data` (ta se nesifruji a neprenaseji ve vystupu).
// Vraci sifrovy text || znacka (plaintext.size() + 16 bajtu).
// Chyba: InvalidArgument (delka klice nebo nonce), Internal.
Result<std::vector<uint8_t>> aeadSeal(AeadAlgorithm algorithm, ByteView key, ByteView nonce,
                                      ByteView associated_data, ByteView plaintext);

// Overi znacku a desifruje vstup ve tvaru sifrovy text || znacka. Otevreny text vraci jako
// SecretBytes (casto je to klic). Chyba: VerificationFailed (pozmeneny sifrovy text, znacka,
// pridruzena data, nonce nebo jiny klic - zadna data se nevydaji), InvalidArgument (delka klice
// nebo nonce, vstup kratsi nez znacka), Internal.
Result<SecretBytes> aeadOpen(AeadAlgorithm algorithm, ByteView key, ByteView nonce,
                             ByteView associated_data, ByteView ciphertext_and_tag);

}  // namespace ithaca::crypto
