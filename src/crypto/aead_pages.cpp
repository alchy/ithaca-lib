// @component crypto
// @purpose   Implementace sans-I/O strankoveho a chunkovaneho AEAD kodeku (HKDF podklice, AAD a deterministicke nonce).
// @depends   -
// @thread    any
#include <ithaca/crypto/aead_pages.h>

#include <ithaca/crypto/hash.h>
#include <ithaca/crypto/random.h>

#include <cstring>

namespace ithaca::crypto {

namespace {

void appendBe64(std::vector<uint8_t>& out, uint64_t value) {
    for (int shift = 56; shift >= 0; shift -= 8) {
        out.push_back(static_cast<uint8_t>((value >> shift) & 0xFFu));
    }
}

std::vector<uint8_t> buildPageAad(std::string_view domain, uint8_t role, uint64_t page_index) {
    std::vector<uint8_t> aad;
    aad.reserve(domain.size() + 1 + 1 + 8);
    const auto* domain_bytes = reinterpret_cast<const uint8_t*>(domain.data());
    aad.insert(aad.end(), domain_bytes, domain_bytes + domain.size());
    aad.push_back(0x00);
    aad.push_back(role);
    appendBe64(aad, page_index);
    return aad;
}

std::vector<uint8_t> buildChunkAad(std::string_view domain, ByteView context_id, uint64_t chunk_index, bool is_final) {
    std::vector<uint8_t> aad;
    aad.reserve(domain.size() + context_id.size() + 8 + 1);
    const auto* domain_bytes = reinterpret_cast<const uint8_t*>(domain.data());
    aad.insert(aad.end(), domain_bytes, domain_bytes + domain.size());
    if (!context_id.empty()) {
        aad.insert(aad.end(), context_id.data(), context_id.data() + context_id.size());
    }
    appendBe64(aad, chunk_index);
    aad.push_back(is_final ? 1u : 0u);
    return aad;
}

void wipeSpan(std::span<uint8_t> bytes) noexcept {
    if (!bytes.empty()) secureZero(bytes.data(), bytes.size());
}

}  // namespace

Result<SecretBytes> deriveAeadSubkey(ByteView master_key, std::string_view domain) {
    if (master_key.empty()) {
        return makeError(ErrorCode::InvalidArgument, "deriveAeadSubkey: master_key must not be empty");
    }
    if (domain.empty()) {
        return makeError(ErrorCode::InvalidArgument, "deriveAeadSubkey: domain must not be empty");
    }
    const ByteView info(reinterpret_cast<const uint8_t*>(domain.data()), domain.size());
    return hkdfSha256(ByteView{}, master_key, info, kAeadKeySize);
}

Result<std::vector<uint8_t>> sealAeadPage(ByteView key,
                                          std::string_view domain,
                                          uint8_t role,
                                          uint64_t page_index,
                                          ByteView plaintext,
                                          AeadAlgorithm alg) {
    if (key.size() != kAeadKeySize) {
        return makeError(ErrorCode::InvalidArgument, "sealAeadPage: key must be 32 bytes");
    }
    if (domain.empty()) {
        return makeError(ErrorCode::InvalidArgument, "sealAeadPage: domain must not be empty");
    }
    std::array<uint8_t, kAeadNonceSize> nonce{};
    const Status rng = randomBytes(nonce);
    if (!rng.ok()) return rng;

    const std::vector<uint8_t> aad = buildPageAad(domain, role, page_index);
    const Result<std::vector<uint8_t>> ct_and_tag = aeadSeal(alg, key, nonce, aad, plaintext);
    if (!ct_and_tag.ok()) return ct_and_tag.error();

    const std::vector<uint8_t>& sealed = ct_and_tag.value();
    std::vector<uint8_t> record;
    record.reserve(kAeadNonceSize + sealed.size());
    record.insert(record.end(), nonce.begin(), nonce.end());
    record.insert(record.end(), sealed.begin(), sealed.end());
    return record;
}

Status openAeadPageInto(ByteView key,
                        std::string_view domain,
                        uint8_t role,
                        uint64_t page_index,
                        ByteView record,
                        std::span<uint8_t> out_plaintext,
                        AeadAlgorithm alg) {
    if (key.size() != kAeadKeySize) {
        wipeSpan(out_plaintext);
        return makeError(ErrorCode::InvalidArgument, "openAeadPageInto: key must be 32 bytes");
    }
    if (domain.empty()) {
        wipeSpan(out_plaintext);
        return makeError(ErrorCode::InvalidArgument, "openAeadPageInto: domain must not be empty");
    }
    if (record.size() < kAeadRecordOverhead) {
        wipeSpan(out_plaintext);
        return makeError(ErrorCode::InvalidArgument, "openAeadPageInto: record is shorter than AEAD overhead");
    }
    const size_t expected_plain_size = record.size() - kAeadRecordOverhead;
    if (out_plaintext.size() != expected_plain_size) {
        wipeSpan(out_plaintext);
        return makeError(ErrorCode::InvalidArgument, "openAeadPageInto: output buffer size mismatch");
    }

    const ByteView nonce = record.first(kAeadNonceSize);
    const ByteView ct_and_tag = record.subspan(kAeadNonceSize);
    const std::vector<uint8_t> aad = buildPageAad(domain, role, page_index);
    const Result<SecretBytes> opened = aeadOpen(alg, key, nonce, aad, ct_and_tag);
    if (!opened.ok()) {
        wipeSpan(out_plaintext);
        return opened.error();
    }
    const ByteView plain = opened.value().view();
    if (plain.size() != out_plaintext.size()) {
        wipeSpan(out_plaintext);
        return makeError(ErrorCode::Internal, "openAeadPageInto: decrypted size mismatch");
    }
    if (!out_plaintext.empty()) {
        std::memcpy(out_plaintext.data(), plain.data(), out_plaintext.size());
    }
    return okStatus();
}

std::array<uint8_t, kAeadNonceSize> deriveChunkNonce(
    const std::array<uint8_t, kAeadNonceSize>& base_nonce,
    uint64_t chunk_index) noexcept {
    std::array<uint8_t, kAeadNonceSize> out = base_nonce;
    for (size_t i = 0; i < 8; ++i) {
        out[4 + i] ^= static_cast<uint8_t>((chunk_index >> (56 - 8 * i)) & 0xFFu);
    }
    return out;
}

Result<std::vector<uint8_t>> sealAeadChunkWithNonce(ByteView key,
                                                    ByteView nonce,
                                                    std::string_view domain,
                                                    ByteView context_id,
                                                    uint64_t chunk_index,
                                                    bool is_final,
                                                    ByteView plaintext,
                                                    AeadAlgorithm alg) {
    if (key.size() != kAeadKeySize) {
        return makeError(ErrorCode::InvalidArgument, "sealAeadChunkWithNonce: key must be 32 bytes");
    }
    if (nonce.size() != kAeadNonceSize) {
        return makeError(ErrorCode::InvalidArgument, "sealAeadChunkWithNonce: nonce must be 12 bytes");
    }
    if (domain.empty()) {
        return makeError(ErrorCode::InvalidArgument, "sealAeadChunkWithNonce: domain must not be empty");
    }
    const std::vector<uint8_t> aad = buildChunkAad(domain, context_id, chunk_index, is_final);
    return aeadSeal(alg, key, nonce, aad, plaintext);
}

Result<SecretBytes> openAeadChunkWithNonce(ByteView key,
                                           ByteView nonce,
                                           std::string_view domain,
                                           ByteView context_id,
                                           uint64_t chunk_index,
                                           bool is_final,
                                           ByteView ciphertext_and_tag,
                                           AeadAlgorithm alg) {
    if (key.size() != kAeadKeySize) {
        return makeError(ErrorCode::InvalidArgument, "openAeadChunkWithNonce: key must be 32 bytes");
    }
    if (nonce.size() != kAeadNonceSize) {
        return makeError(ErrorCode::InvalidArgument, "openAeadChunkWithNonce: nonce must be 12 bytes");
    }
    if (domain.empty()) {
        return makeError(ErrorCode::InvalidArgument, "openAeadChunkWithNonce: domain must not be empty");
    }
    if (ciphertext_and_tag.size() < kAeadTagSize) {
        return makeError(ErrorCode::InvalidArgument, "openAeadChunkWithNonce: input is shorter than AEAD tag");
    }
    const std::vector<uint8_t> aad = buildChunkAad(domain, context_id, chunk_index, is_final);
    return aeadOpen(alg, key, nonce, aad, ciphertext_and_tag);
}

Result<std::vector<uint8_t>> sealAeadChunk(ByteView key,
                                           std::string_view domain,
                                           ByteView context_id,
                                           uint64_t chunk_index,
                                           bool is_final,
                                           ByteView plaintext,
                                           AeadAlgorithm alg) {
    if (key.size() != kAeadKeySize) {
        return makeError(ErrorCode::InvalidArgument, "sealAeadChunk: key must be 32 bytes");
    }
    if (domain.empty()) {
        return makeError(ErrorCode::InvalidArgument, "sealAeadChunk: domain must not be empty");
    }
    std::array<uint8_t, kAeadNonceSize> nonce{};
    const Status rng = randomBytes(nonce);
    if (!rng.ok()) return rng;

    const Result<std::vector<uint8_t>> ct_and_tag =
        sealAeadChunkWithNonce(key, nonce, domain, context_id, chunk_index, is_final, plaintext, alg);
    if (!ct_and_tag.ok()) return ct_and_tag.error();

    const std::vector<uint8_t>& sealed = ct_and_tag.value();
    std::vector<uint8_t> record;
    record.reserve(kAeadNonceSize + sealed.size());
    record.insert(record.end(), nonce.begin(), nonce.end());
    record.insert(record.end(), sealed.begin(), sealed.end());
    return record;
}

Result<SecretBytes> openAeadChunk(ByteView key,
                                  std::string_view domain,
                                  ByteView context_id,
                                  uint64_t chunk_index,
                                  bool is_final,
                                  ByteView record,
                                  AeadAlgorithm alg) {
    if (key.size() != kAeadKeySize) {
        return makeError(ErrorCode::InvalidArgument, "openAeadChunk: key must be 32 bytes");
    }
    if (domain.empty()) {
        return makeError(ErrorCode::InvalidArgument, "openAeadChunk: domain must not be empty");
    }
    if (record.size() < kAeadRecordOverhead) {
        return makeError(ErrorCode::InvalidArgument, "openAeadChunk: record is shorter than AEAD overhead");
    }
    const ByteView nonce = record.first(kAeadNonceSize);
    const ByteView ct_and_tag = record.subspan(kAeadNonceSize);
    return openAeadChunkWithNonce(key, nonce, domain, context_id, chunk_index, is_final, ct_and_tag, alg);
}

}  // namespace ithaca::crypto
