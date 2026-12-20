// @component crypto
// @purpose   Overene sifrovani s pridruzenymi daty (AEAD): ChaCha20-Poly1305 (RFC 8439) a AES-256-GCM.
// @depends   core
// @thread    any
//
// Oba algoritmy: klic 32 bajtu, nonce 96 bitu (12 bajtu), znacka 16 bajtu pripojena za sifrovy text.
// POZOR: stejna dvojice (klic, nonce) se NESMI pouzit dvakrat - o jedinecnost nonce se stara volajici.
// Vlakno: libovolne mimo RT (alokace); aeadSeal/aeadOpen a ruzne instance AeadCipher bezi bez
// globalniho zamku PSA plne paralelne a vsechny docasne/rozvrzene klice se pri zaniku vynuluji.
#pragma once

#include <ithaca/core/result.h>
#include <ithaca/crypto/secret_bytes.h>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace ithaca::crypto {

enum class AeadAlgorithm : uint8_t {
    ChaCha20Poly1305,   // IETF varianta, RFC 8439
    Aes256Gcm,          // NIST SP 800-38D
};

inline constexpr size_t kAeadKeySize   = 32;
inline constexpr size_t kAeadNonceSize = 12;
inline constexpr size_t kAeadTagSize   = 16;

// Predem rozvrzeny kontext klice AEAD pro opakovane pakety teze relace bez opakovane expanze klice
// a bez importu do tabulky PSA. Pri zaniku (nebo presunu) bezpecne vynuluje rozvrzeny klic.
// Vlakno: jedna instance patri jednomu vlaknu; ruzne instance bezi plne soubezne bez zamku.
class AeadCipher {
public:
    static Result<AeadCipher> create(AeadAlgorithm algorithm, ByteView key);

    ~AeadCipher();
    AeadCipher(AeadCipher&& other) noexcept;
    AeadCipher& operator=(AeadCipher&& other) noexcept;
    AeadCipher(const AeadCipher&) = delete;
    AeadCipher& operator=(const AeadCipher&) = delete;

    AeadAlgorithm algorithm() const noexcept { return algorithm_; }

    Result<std::vector<uint8_t>> seal(ByteView nonce, ByteView associated_data, ByteView plaintext);
    Result<SecretBytes>          open(ByteView nonce, ByteView associated_data, ByteView ciphertext_and_tag);

private:
    struct Impl;
    AeadCipher(AeadAlgorithm algorithm, std::unique_ptr<Impl> impl) noexcept;

    AeadAlgorithm         algorithm_ = AeadAlgorithm::ChaCha20Poly1305;
    std::unique_ptr<Impl> impl_;
};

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
