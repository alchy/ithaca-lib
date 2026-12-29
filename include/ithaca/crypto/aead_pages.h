// @component crypto
// @purpose   Sans-I/O strankovy a chunkovany AEAD kodek pro blokova uloziste, bloby a zalohy: HKDF podklice, AAD vazba na domenu/roli/index a deterministicke odvozeni nonce.
// @depends   core
// @thread    any
//
// Ciste kryptograficky kodek bez I/O, bez soketu a bez zavislosti na SQLite nebo vrstve io.
// Podporuje dva bezne vzory:
//   1) Strankove uloziste s nahodnym pristupem (napr. sifrovany VFS):
//        AAD = domain || 0x00 || role || be64(page_index)
//        zaznam = [12 B nahodny nonce][ciphertext][16 B tag]  (+28 B)
//   2) Chunkovane soubory, bloby a proudy zaloh:
//        AAD = domain || context_id || be64(chunk_index) || uint8_t(is_final ? 1 : 0)
//      - bud s nahodnym 12 B nonce v kazdem zaznamu (sealAeadChunk / openAeadChunk),
//      - nebo s externim deterministickym nonce (deriveChunkNonce + sealAeadChunkWithNonce /
//        openAeadChunkWithNonce; vystup jen [ciphertext][16 B tag]).
//
// Vlakno: libovolne mimo RT (alokace, zamek PSA). Vsechny citlive docasne buffery se nuluji.
#pragma once

#include <ithaca/core/result.h>
#include <ithaca/crypto/aead.h>
#include <ithaca/crypto/secret_bytes.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

namespace ithaca::crypto {

// Pridavna rezie na stranku nebo chunk s vlozenym nonce: [12 B nonce][ct][16 B tag] = +28 B.
inline constexpr size_t kAeadRecordOverhead = kAeadNonceSize + kAeadTagSize;

// Odvozeni domenoveho AEAD klice (32 B) pres HKDF-SHA256 s nulovou soli a info = domain.
// Chyba: InvalidArgument (prazdny master_key nebo prazdna domain), Internal.
Result<SecretBytes> deriveAeadSubkey(ByteView master_key, std::string_view domain);

// Strankove sifrovani (pro VFS / blokova uloziste s nahodnym pristupem).
// AAD: domain || 0x00 || role || be64(page_index).
// Format vystupu: [12 B nahodny nonce][plaintext.size() B ciphertext][16 B tag].
// Chyba: InvalidArgument (klic != 32 B, prazdna domain), Internal.
Result<std::vector<uint8_t>> sealAeadPage(ByteView key,
                                          std::string_view domain,
                                          uint8_t role,
                                          uint64_t page_index,
                                          ByteView plaintext,
                                          AeadAlgorithm alg = AeadAlgorithm::Aes256Gcm);

// Otevreni stranky primo do pameti volajiciho (out_plaintext.size() == record.size() - kAeadRecordOverhead).
// Pri jakekoli chybe out_plaintext bezpecne vynuluje (secureZero).
// Chyba: InvalidArgument (klic != 32 B, prazdna domain, kratky record, nesoulad velikosti vystupu),
// VerificationFailed (pozmenena data, jiny klic, jina domena, role nebo page_index), Internal.
Status openAeadPageInto(ByteView key,
                        std::string_view domain,
                        uint8_t role,
                        uint64_t page_index,
                        ByteView record,
                        std::span<uint8_t> out_plaintext,
                        AeadAlgorithm alg = AeadAlgorithm::Aes256Gcm);

// Deterministicky 12 B nonce pro proud chunku: base_nonce XOR (4x 0x00 || be64(chunk_index)).
// Vlakno: libovolne, RT-SAFE. Chybu nehlasi.
std::array<uint8_t, kAeadNonceSize> deriveChunkNonce(
    const std::array<uint8_t, kAeadNonceSize>& base_nonce,
    uint64_t chunk_index) noexcept;

// Chunkovane AEAD s nahodnym 12 B nonce v kazdem zaznamu (vystup [12 B nonce][ct][16 B tag]).
// AAD: domain || context_id || be64(chunk_index) || uint8_t(is_final ? 1 : 0).
// Chyba: InvalidArgument (klic != 32 B, prazdna domain), Internal.
Result<std::vector<uint8_t>> sealAeadChunk(ByteView key,
                                           std::string_view domain,
                                           ByteView context_id,
                                           uint64_t chunk_index,
                                           bool is_final,
                                           ByteView plaintext,
                                           AeadAlgorithm alg = AeadAlgorithm::Aes256Gcm);

// Otevreni chunku zasifrovaneho pomoci sealAeadChunk.
// Chyba: InvalidArgument (klic != 32 B, prazdna domain, record kratsi nez kAeadRecordOverhead),
// VerificationFailed, Internal.
Result<SecretBytes> openAeadChunk(ByteView key,
                                  std::string_view domain,
                                  ByteView context_id,
                                  uint64_t chunk_index,
                                  bool is_final,
                                  ByteView record,
                                  AeadAlgorithm alg = AeadAlgorithm::Aes256Gcm);

// Chunkovane AEAD s externim (typicky deterministickym) 12 B nonce: vystup jen [ct][16 B tag].
// AAD: domain || context_id || be64(chunk_index) || uint8_t(is_final ? 1 : 0).
// Chyba: InvalidArgument (klic != 32 B, nonce != 12 B, prazdna domain), Internal.
Result<std::vector<uint8_t>> sealAeadChunkWithNonce(ByteView key,
                                                    ByteView nonce,
                                                    std::string_view domain,
                                                    ByteView context_id,
                                                    uint64_t chunk_index,
                                                    bool is_final,
                                                    ByteView plaintext,
                                                    AeadAlgorithm alg = AeadAlgorithm::Aes256Gcm);

// Otevreni chunku zasifrovaneho pomoci sealAeadChunkWithNonce (vstup [ct][16 B tag]).
// Chyba: InvalidArgument (klic != 32 B, nonce != 12 B, prazdna domain, vstup kratsi nez kAeadTagSize),
// VerificationFailed, Internal.
Result<SecretBytes> openAeadChunkWithNonce(ByteView key,
                                           ByteView nonce,
                                           std::string_view domain,
                                           ByteView context_id,
                                           uint64_t chunk_index,
                                           bool is_final,
                                           ByteView ciphertext_and_tag,
                                           AeadAlgorithm alg = AeadAlgorithm::Aes256Gcm);

}  // namespace ithaca::crypto
