// @component ap_c
// @purpose   C API primitiv: kodovani (Base32, Crockford vč. bitoveho proudu, Base45), hashe a KDF (SHA-256, HMAC-SHA1/256/512, BLAKE2b, Argon2id, PBKDF2), strankove/chunkovane AEAD, text (UTF-8, NFC, bezpecne jmeno souboru) a soukromy soubor.
// @depends   core, util, crypto, io
// @thread    any
//
// Tenke obalky bez vlastni logiky: fail-closed kontrola ukazatelu, delek a rozsahovych mezi,
// volani C++ primitiv a nulovani vsech docasnych tajnych bufferu na uspesne i chybove vetvi.
// Zapeceteni (ap_seal_to_device, ap_open_from_device) je v ap_c.cpp vedle klicu zarizeni.
#include "c_api_support.h"

#include <ithaca/core/base32.h>
#include <ithaca/core/base45.h>
#include <ithaca/core/c_abi_guard.h>
#include <ithaca/crypto/aead.h>
#include <ithaca/crypto/aead_pages.h>
#include <ithaca/crypto/argon2.h>
#include <ithaca/crypto/blake2b.h>
#include <ithaca/crypto/hash.h>
#include <ithaca/crypto/pbkdf2.h>
#include <ithaca/io/private_file.h>
#include <ithaca/util/safe_filename.h>
#include <ithaca/util/utf8.h>

#include <array>
#include <cstring>
#include <limits>
#include <string>
#include <string_view>
#include <vector>

using namespace ithaca;
using ithaca::ap::c_api::giveBytes;
using ithaca::ap::c_api::giveText;
using ithaca::ap::c_api::guardedCall;
using ithaca::ap::c_api::resetBuffer;
using ithaca::ap::c_api::viewOf;
using crypto::ByteView;

struct ap_sha256_stream {
    crypto::Sha256Stream stream;
};

namespace {

Error invalidArgument(const char* message) { return makeError(ErrorCode::InvalidArgument, message); }

Result<std::string_view> textOf(const char* text, size_t size) {
    if (text == nullptr && size != 0) return invalidArgument("text is NULL with non-zero size");
    return (text == nullptr || size == 0) ? std::string_view() : std::string_view(text, size);
}

std::string_view bytesAsStringView(ByteView bytes) noexcept {
    return bytes.empty() ? std::string_view()
                         : std::string_view(reinterpret_cast<const char*>(bytes.data()), bytes.size());
}

Result<core::CrockfordInput> crockfordModeOf(int32_t mode) {
    switch (mode) {
        case AP_CROCKFORD_CANONICAL: return core::CrockfordInput::Canonical;
        case AP_CROCKFORD_HUMAN:     return core::CrockfordInput::Human;
        case AP_CROCKFORD_STRICT_CI: return core::CrockfordInput::StrictCaseInsensitive;
        default:                     return invalidArgument("crockford mode must be 0, 1 or 2");
    }
}

Result<crypto::AeadAlgorithm> aeadAlgorithmOf(int32_t algorithm) {
    switch (algorithm) {
        case AP_AEAD_AES_256_GCM:       return crypto::AeadAlgorithm::Aes256Gcm;
        case AP_AEAD_CHACHA20_POLY1305: return crypto::AeadAlgorithm::ChaCha20Poly1305;
        default:                        return invalidArgument("aead algorithm must be 0 (AES-256-GCM) or 1 (ChaCha20-Poly1305)");
    }
}

// RAII nulovani docasnych tajnych bufferu na uspesne, chybove i vyjimkove vetvi.
struct ScopeWipeBytes {
    void*  data = nullptr;
    size_t size = 0;
    ~ScopeWipeBytes() noexcept { core::wipeMemory(data, size); }
};

struct ScopeWipeString {
    std::string& text;
    ~ScopeWipeString() noexcept { core::wipeString(text); }
};

// Dekodovany vystup jde rovnou do bufferu; docasna kopie se vzdy vynuluje (muze to byt tajemstvi).
Status giveDecoded(ap_buffer* out, Result<std::vector<uint8_t>> decoded) {
    if (!decoded.ok()) return decoded.error();
    std::vector<uint8_t>& bytes = decoded.value();
    const ScopeWipeBytes wipe{bytes.data(), bytes.size()};
    return giveBytes(out, bytes);
}

}  // namespace

extern "C" {

// ---- Kodovani (ithaca::core) -----------------------------------------------------------------------

int32_t ap_base32_encode(const uint8_t* data, size_t size, int32_t padding, ap_buffer* out_text) {
    resetBuffer(out_text);
    return guardedCall([&]() -> Status {
        if (out_text == nullptr) return invalidArgument("out_text is NULL");
        const Result<ByteView> bytes = viewOf(data, size);
        if (!bytes.ok()) return bytes.error();
        const core::Base32Padding mode = padding != 0 ? core::Base32Padding::Required : core::Base32Padding::None;
        std::string encoded = core::base32Encode(bytes.value(), mode);
        const ScopeWipeString wipe{encoded};
        return giveText(out_text, encoded);
    });
}

int32_t ap_base32_decode(const char* text, size_t text_size, int32_t padding, ap_buffer* out_data) {
    resetBuffer(out_data);
    return guardedCall([&]() -> Status {
        if (out_data == nullptr) return invalidArgument("out_data is NULL");
        const Result<std::string_view> input = textOf(text, text_size);
        if (!input.ok()) return input.error();
        const core::Base32Padding mode = padding != 0 ? core::Base32Padding::Required : core::Base32Padding::None;
        return giveDecoded(out_data, core::base32Decode(input.value(), mode));
    });
}

int32_t ap_crockford_encode(const uint8_t* data, size_t size, ap_buffer* out_text) {
    resetBuffer(out_text);
    return guardedCall([&]() -> Status {
        if (out_text == nullptr) return invalidArgument("out_text is NULL");
        const Result<ByteView> bytes = viewOf(data, size);
        if (!bytes.ok()) return bytes.error();
        std::string encoded = core::crockfordEncode(bytes.value());
        const ScopeWipeString wipe{encoded};
        return giveText(out_text, encoded);
    });
}

int32_t ap_crockford_decode(const char* text, size_t text_size, int32_t mode, ap_buffer* out_data) {
    resetBuffer(out_data);
    return guardedCall([&]() -> Status {
        if (out_data == nullptr) return invalidArgument("out_data is NULL");
        const Result<std::string_view> input = textOf(text, text_size);
        if (!input.ok()) return input.error();
        const Result<core::CrockfordInput> parsed_mode = crockfordModeOf(mode);
        if (!parsed_mode.ok()) return parsed_mode.error();
        return giveDecoded(out_data, core::crockfordDecode(input.value(), parsed_mode.value()));
    });
}

int32_t ap_crockford_encode_bits(const uint8_t* msb_bits, size_t bits_size, size_t symbol_count, size_t group_size,
                                 ap_buffer* out_text) {
    resetBuffer(out_text);
    return guardedCall([&]() -> Status {
        if (out_text == nullptr) return invalidArgument("out_text is NULL");
        const Result<ByteView> bytes = viewOf(msb_bits, bits_size);
        if (!bytes.ok()) return bytes.error();
        Result<std::string> encoded = core::crockfordEncodeBits(bytes.value(), symbol_count, group_size);
        if (!encoded.ok()) return encoded.error();
        const ScopeWipeString wipe{encoded.value()};
        return giveText(out_text, encoded.value());
    });
}

int32_t ap_crockford_decode_bits(const char* text, size_t text_size, size_t expected_symbols, int32_t mode,
                                 int32_t skip_whitespace, ap_buffer* out_msb_bits) {
    resetBuffer(out_msb_bits);
    return guardedCall([&]() -> Status {
        if (out_msb_bits == nullptr) return invalidArgument("out_msb_bits is NULL");
        const Result<std::string_view> input = textOf(text, text_size);
        if (!input.ok()) return input.error();
        const Result<core::CrockfordInput> parsed_mode = crockfordModeOf(mode);
        if (!parsed_mode.ok()) return parsed_mode.error();
        // Ochrana proti preteceni pri vypoctu velikosti bufferu a proti DoS alokaci pro obri expected_symbols.
        constexpr size_t kMaxSymbols = (std::numeric_limits<size_t>::max() - 7u) / 5u;
        if (expected_symbols > kMaxSymbols || expected_symbols > input.value().size()) {
            return makeError(ErrorCode::Format, "crockford input does not match expected symbol count");
        }
        std::vector<uint8_t> decoded(core::crockfordBitBufferSize(expected_symbols), 0u);
        const ScopeWipeBytes wipe{decoded.data(), decoded.size()};
        const Status status = core::crockfordDecodeBitsInto(input.value(), expected_symbols, parsed_mode.value(),
                                                            decoded, skip_whitespace != 0);
        if (!status.ok()) return status;
        return giveBytes(out_msb_bits, decoded);
    });
}

int32_t ap_base45_encode(const uint8_t* data, size_t size, ap_buffer* out_text) {
    resetBuffer(out_text);
    return guardedCall([&]() -> Status {
        if (out_text == nullptr) return invalidArgument("out_text is NULL");
        const Result<ByteView> bytes = viewOf(data, size);
        if (!bytes.ok()) return bytes.error();
        return giveText(out_text, core::base45Encode(bytes.value()));
    });
}

int32_t ap_base45_decode(const char* text, size_t text_size, ap_buffer* out_data) {
    resetBuffer(out_data);
    return guardedCall([&]() -> Status {
        if (out_data == nullptr) return invalidArgument("out_data is NULL");
        const Result<std::string_view> input = textOf(text, text_size);
        if (!input.ok()) return input.error();
        return giveDecoded(out_data, core::base45Decode(input.value()));
    });
}

// ---- Hashe a KDF (ithaca::crypto) ------------------------------------------------------------------

int32_t ap_sha256(const uint8_t* data, size_t size, ap_buffer* out_digest) {
    resetBuffer(out_digest);
    return guardedCall([&]() -> Status {
        if (out_digest == nullptr) return invalidArgument("out_digest is NULL");
        const Result<ByteView> data_view = viewOf(data, size);
        if (!data_view.ok()) return data_view.error();
        const Result<crypto::Sha256Digest> digest = crypto::sha256(data_view.value());
        if (!digest.ok()) return digest.error();
        return giveBytes(out_digest, digest.value());
    });
}

int32_t ap_hmac_sha1(const uint8_t* key, size_t key_size, const uint8_t* data, size_t size, ap_buffer* out_mac) {
    resetBuffer(out_mac);
    return guardedCall([&]() -> Status {
        if (out_mac == nullptr) return invalidArgument("out_mac is NULL");
        const Result<ByteView> key_view = viewOf(key, key_size);
        if (!key_view.ok()) return key_view.error();
        const Result<ByteView> data_view = viewOf(data, size);
        if (!data_view.ok()) return data_view.error();
        Result<crypto::Sha1Digest> mac = crypto::hmacSha1(key_view.value(), data_view.value());
        if (!mac.ok()) return mac.error();
        const ScopeWipeBytes wipe{mac.value().data(), mac.value().size()};
        return giveBytes(out_mac, mac.value());
    });
}

int32_t ap_hmac_sha256(const uint8_t* key, size_t key_size, const uint8_t* data, size_t size, ap_buffer* out_mac) {
    resetBuffer(out_mac);
    return guardedCall([&]() -> Status {
        if (out_mac == nullptr) return invalidArgument("out_mac is NULL");
        const Result<ByteView> key_view = viewOf(key, key_size);
        if (!key_view.ok()) return key_view.error();
        const Result<ByteView> data_view = viewOf(data, size);
        if (!data_view.ok()) return data_view.error();
        Result<crypto::Sha256Digest> mac = crypto::hmacSha256(key_view.value(), data_view.value());
        if (!mac.ok()) return mac.error();
        const ScopeWipeBytes wipe{mac.value().data(), mac.value().size()};
        return giveBytes(out_mac, mac.value());
    });
}

int32_t ap_hmac_sha512(const uint8_t* key, size_t key_size, const uint8_t* data, size_t size, ap_buffer* out_mac) {
    resetBuffer(out_mac);
    return guardedCall([&]() -> Status {
        if (out_mac == nullptr) return invalidArgument("out_mac is NULL");
        const Result<ByteView> key_view = viewOf(key, key_size);
        if (!key_view.ok()) return key_view.error();
        const Result<ByteView> data_view = viewOf(data, size);
        if (!data_view.ok()) return data_view.error();
        Result<crypto::Sha512Digest> mac = crypto::hmacSha512(key_view.value(), data_view.value());
        if (!mac.ok()) return mac.error();
        const ScopeWipeBytes wipe{mac.value().data(), mac.value().size()};
        return giveBytes(out_mac, mac.value());
    });
}

int32_t ap_blake2b(const uint8_t* key, size_t key_size, const uint8_t* data, size_t size, size_t output_size,
                   ap_buffer* out_digest) {
    resetBuffer(out_digest);
    return guardedCall([&]() -> Status {
        if (out_digest == nullptr) return invalidArgument("out_digest is NULL");
        const Result<ByteView> key_view = viewOf(key, key_size);
        if (!key_view.ok()) return key_view.error();
        const Result<ByteView> data_view = viewOf(data, size);
        if (!data_view.ok()) return data_view.error();
        return giveDecoded(out_digest, crypto::blake2bKeyed(key_view.value(), data_view.value(), output_size));
    });
}

int32_t ap_sha256_stream_create(ap_sha256_stream** out_stream) {
    if (out_stream != nullptr) *out_stream = nullptr;
    return guardedCall([&]() -> Status {
        if (out_stream == nullptr) return invalidArgument("out_stream is NULL");
        *out_stream = new ap_sha256_stream();
        return okStatus();
    });
}

int32_t ap_sha256_stream_update(ap_sha256_stream* stream, const uint8_t* data, size_t size) {
    return guardedCall([&]() -> Status {
        if (stream == nullptr) return invalidArgument("stream is NULL");
        const Result<ByteView> data_view = viewOf(data, size);
        if (!data_view.ok()) return data_view.error();
        return stream->stream.update(data_view.value());
    });
}

int32_t ap_sha256_stream_finish(ap_sha256_stream* stream, ap_buffer* out_digest) {
    resetBuffer(out_digest);
    return guardedCall([&]() -> Status {
        if (stream == nullptr) return invalidArgument("stream is NULL");
        if (out_digest == nullptr) return invalidArgument("out_digest is NULL");
        const Result<crypto::Sha256Digest> digest = stream->stream.finish();
        if (!digest.ok()) return digest.error();
        return giveBytes(out_digest, digest.value());
    });
}

int32_t ap_sha256_stream_reset(ap_sha256_stream* stream) {
    return guardedCall([&]() -> Status {
        if (stream == nullptr) return invalidArgument("stream is NULL");
        stream->stream.reset();
        return okStatus();
    });
}

void ap_sha256_stream_free(ap_sha256_stream* stream) { delete stream; }

int32_t ap_argon2id(const uint8_t* password, size_t password_size, const uint8_t* salt, size_t salt_size,
                    const uint8_t* secret, size_t secret_size, const uint8_t* associated_data, size_t associated_data_size,
                    uint32_t memory_kib, uint32_t iterations, uint32_t parallelism, size_t output_size, ap_buffer* out_key) {
    resetBuffer(out_key);
    return guardedCall([&]() -> Status {
        if (out_key == nullptr) return invalidArgument("out_key is NULL");
        const Result<ByteView> password_view = viewOf(password, password_size);
        if (!password_view.ok()) return password_view.error();
        const Result<ByteView> salt_view = viewOf(salt, salt_size);
        if (!salt_view.ok()) return salt_view.error();
        const Result<ByteView> secret_view = viewOf(secret, secret_size);
        if (!secret_view.ok()) return secret_view.error();
        const Result<ByteView> data_view = viewOf(associated_data, associated_data_size);
        if (!data_view.ok()) return data_view.error();
        // Kopie tajemstvi volajiciho do SecretBytes (vynuluji se pri zaniku).
        const crypto::SecretBytes password_copy(password_view.value());
        const crypto::SecretBytes secret_copy(secret_view.value());
        const crypto::Argon2Params params{memory_kib, iterations, parallelism};
        const Result<crypto::SecretBytes> key = crypto::argon2idWithSecret(password_copy, salt_view.value(), secret_copy,
                                                                           data_view.value(), params, output_size);
        if (!key.ok()) return key.error();
        return giveBytes(out_key, key.value().view());
    });
}

int32_t ap_pbkdf2_hmac_sha256(const uint8_t* password, size_t password_size,
                              const uint8_t* salt, size_t salt_size,
                              uint32_t iterations, size_t output_size,
                              ap_buffer* out) {
    resetBuffer(out);
    return guardedCall([&]() -> Status {
        if (out == nullptr) return invalidArgument("out is NULL");
        const Result<ByteView> pwd_view = viewOf(password, password_size);
        if (!pwd_view.ok()) return pwd_view.error();
        const Result<ByteView> salt_view = viewOf(salt, salt_size);
        if (!salt_view.ok()) return salt_view.error();
        const Result<crypto::SecretBytes> key =
            crypto::pbkdf2HmacSha256(pwd_view.value(), salt_view.value(), iterations, output_size);
        if (!key.ok()) return key.error();
        return giveBytes(out, key.value().view());
    });
}

int32_t ap_pbkdf2_hmac_sha512(const uint8_t* password, size_t password_size,
                              const uint8_t* salt, size_t salt_size,
                              uint32_t iterations, size_t output_size,
                              ap_buffer* out) {
    resetBuffer(out);
    return guardedCall([&]() -> Status {
        if (out == nullptr) return invalidArgument("out is NULL");
        const Result<ByteView> pwd_view = viewOf(password, password_size);
        if (!pwd_view.ok()) return pwd_view.error();
        const Result<ByteView> salt_view = viewOf(salt, salt_size);
        if (!salt_view.ok()) return salt_view.error();
        const Result<crypto::SecretBytes> key =
            crypto::pbkdf2HmacSha512(pwd_view.value(), salt_view.value(), iterations, output_size);
        if (!key.ok()) return key.error();
        return giveBytes(out, key.value().view());
    });
}

// ---- Strankove a chunkovane AEAD (ithaca::crypto/aead_pages.h) -------------------------------------

int32_t ap_aead_derive_subkey(const uint8_t* master_key, size_t master_key_size,
                              const char* domain, size_t domain_size,
                              ap_buffer* out_subkey) {
    resetBuffer(out_subkey);
    return guardedCall([&]() -> Status {
        if (out_subkey == nullptr) return invalidArgument("out_subkey is NULL");
        const Result<ByteView> key_view = viewOf(master_key, master_key_size);
        if (!key_view.ok()) return key_view.error();
        const Result<std::string_view> domain_view = textOf(domain, domain_size);
        if (!domain_view.ok()) return domain_view.error();
        const Result<crypto::SecretBytes> subkey = crypto::deriveAeadSubkey(key_view.value(), domain_view.value());
        if (!subkey.ok()) return subkey.error();
        return giveBytes(out_subkey, subkey.value().view());
    });
}

int32_t ap_aead_seal_page(const uint8_t* key, size_t key_size,
                          const char* domain, size_t domain_size,
                          uint8_t role, uint64_t page_index,
                          const uint8_t* plaintext, size_t plaintext_size,
                          int32_t algorithm, ap_buffer* out_record) {
    resetBuffer(out_record);
    return guardedCall([&]() -> Status {
        if (out_record == nullptr) return invalidArgument("out_record is NULL");
        const Result<crypto::AeadAlgorithm> alg = aeadAlgorithmOf(algorithm);
        if (!alg.ok()) return alg.error();
        const Result<ByteView> key_view = viewOf(key, key_size);
        if (!key_view.ok()) return key_view.error();
        const Result<std::string_view> domain_view = textOf(domain, domain_size);
        if (!domain_view.ok()) return domain_view.error();
        const Result<ByteView> plain_view = viewOf(plaintext, plaintext_size);
        if (!plain_view.ok()) return plain_view.error();
        const Result<std::vector<uint8_t>> sealed =
            crypto::sealAeadPage(key_view.value(), domain_view.value(), role, page_index, plain_view.value(), alg.value());
        if (!sealed.ok()) return sealed.error();
        return giveBytes(out_record, sealed.value());
    });
}

int32_t ap_aead_open_page(const uint8_t* key, size_t key_size,
                          const char* domain, size_t domain_size,
                          uint8_t role, uint64_t page_index,
                          const uint8_t* record, size_t record_size,
                          int32_t algorithm, ap_buffer* out_plaintext) {
    resetBuffer(out_plaintext);
    return guardedCall([&]() -> Status {
        if (out_plaintext == nullptr) return invalidArgument("out_plaintext is NULL");
        const Result<crypto::AeadAlgorithm> alg = aeadAlgorithmOf(algorithm);
        if (!alg.ok()) return alg.error();
        const Result<ByteView> key_view = viewOf(key, key_size);
        if (!key_view.ok()) return key_view.error();
        const Result<std::string_view> domain_view = textOf(domain, domain_size);
        if (!domain_view.ok()) return domain_view.error();
        const Result<ByteView> record_view = viewOf(record, record_size);
        if (!record_view.ok()) return record_view.error();
        if (record_size < crypto::kAeadRecordOverhead) {
            return invalidArgument("AEAD page record is shorter than nonce + tag overhead");
        }
        std::vector<uint8_t> plain(record_size - crypto::kAeadRecordOverhead);
        const ScopeWipeBytes wipe{plain.data(), plain.size()};
        const Status status = crypto::openAeadPageInto(key_view.value(), domain_view.value(), role, page_index,
                                                       record_view.value(), plain, alg.value());
        if (!status.ok()) return status;
        return giveBytes(out_plaintext, plain);
    });
}

int32_t ap_aead_derive_chunk_nonce(const uint8_t* base_nonce, size_t base_nonce_size,
                                   uint64_t chunk_index, ap_buffer* out_nonce) {
    resetBuffer(out_nonce);
    return guardedCall([&]() -> Status {
        if (out_nonce == nullptr) return invalidArgument("out_nonce is NULL");
        if (base_nonce == nullptr || base_nonce_size != crypto::kAeadNonceSize) {
            return invalidArgument("base_nonce must be 12 bytes");
        }
        std::array<uint8_t, crypto::kAeadNonceSize> base{};
        std::memcpy(base.data(), base_nonce, base.size());
        const std::array<uint8_t, crypto::kAeadNonceSize> derived = crypto::deriveChunkNonce(base, chunk_index);
        return giveBytes(out_nonce, derived);
    });
}

int32_t ap_aead_seal_chunk(const uint8_t* key, size_t key_size,
                           const uint8_t* nonce, size_t nonce_size,
                           const char* domain, size_t domain_size,
                           const uint8_t* context_id, size_t context_id_size,
                           uint64_t chunk_index, int32_t is_final,
                           const uint8_t* plaintext, size_t plaintext_size,
                           int32_t algorithm, ap_buffer* out_ciphertext) {
    resetBuffer(out_ciphertext);
    return guardedCall([&]() -> Status {
        if (out_ciphertext == nullptr) return invalidArgument("out_ciphertext is NULL");
        const Result<crypto::AeadAlgorithm> alg = aeadAlgorithmOf(algorithm);
        if (!alg.ok()) return alg.error();
        const Result<ByteView> key_view = viewOf(key, key_size);
        if (!key_view.ok()) return key_view.error();
        const Result<std::string_view> domain_view = textOf(domain, domain_size);
        if (!domain_view.ok()) return domain_view.error();
        const Result<ByteView> ctx_view = viewOf(context_id, context_id_size);
        if (!ctx_view.ok()) return ctx_view.error();
        const Result<ByteView> plain_view = viewOf(plaintext, plaintext_size);
        if (!plain_view.ok()) return plain_view.error();
        if (nonce == nullptr && nonce_size == 0) {
            const Result<std::vector<uint8_t>> sealed = crypto::sealAeadChunk(
                key_view.value(), domain_view.value(), ctx_view.value(), chunk_index, is_final != 0,
                plain_view.value(), alg.value());
            if (!sealed.ok()) return sealed.error();
            return giveBytes(out_ciphertext, sealed.value());
        }
        if (nonce == nullptr) return invalidArgument("nonce is NULL with non-zero size");
        const Result<std::vector<uint8_t>> sealed = crypto::sealAeadChunkWithNonce(
            key_view.value(), ByteView(nonce, nonce_size), domain_view.value(), ctx_view.value(), chunk_index,
            is_final != 0, plain_view.value(), alg.value());
        if (!sealed.ok()) return sealed.error();
        return giveBytes(out_ciphertext, sealed.value());
    });
}

int32_t ap_aead_open_chunk(const uint8_t* key, size_t key_size,
                           const uint8_t* nonce, size_t nonce_size,
                           const char* domain, size_t domain_size,
                           const uint8_t* context_id, size_t context_id_size,
                           uint64_t chunk_index, int32_t is_final,
                           const uint8_t* ciphertext, size_t ciphertext_size,
                           int32_t algorithm, ap_buffer* out_plaintext) {
    resetBuffer(out_plaintext);
    return guardedCall([&]() -> Status {
        if (out_plaintext == nullptr) return invalidArgument("out_plaintext is NULL");
        const Result<crypto::AeadAlgorithm> alg = aeadAlgorithmOf(algorithm);
        if (!alg.ok()) return alg.error();
        const Result<ByteView> key_view = viewOf(key, key_size);
        if (!key_view.ok()) return key_view.error();
        const Result<std::string_view> domain_view = textOf(domain, domain_size);
        if (!domain_view.ok()) return domain_view.error();
        const Result<ByteView> ctx_view = viewOf(context_id, context_id_size);
        if (!ctx_view.ok()) return ctx_view.error();
        const Result<ByteView> ct_view = viewOf(ciphertext, ciphertext_size);
        if (!ct_view.ok()) return ct_view.error();
        if (nonce == nullptr && nonce_size == 0) {
            const Result<crypto::SecretBytes> plain = crypto::openAeadChunk(
                key_view.value(), domain_view.value(), ctx_view.value(), chunk_index, is_final != 0,
                ct_view.value(), alg.value());
            if (!plain.ok()) return plain.error();
            return giveBytes(out_plaintext, plain.value().view());
        }
        if (nonce == nullptr) return invalidArgument("nonce is NULL with non-zero size");
        const Result<crypto::SecretBytes> plain = crypto::openAeadChunkWithNonce(
            key_view.value(), ByteView(nonce, nonce_size), domain_view.value(), ctx_view.value(), chunk_index,
            is_final != 0, ct_view.value(), alg.value());
        if (!plain.ok()) return plain.error();
        return giveBytes(out_plaintext, plain.value().view());
    });
}

// ---- Text a soukrome soubory (ithaca::util, ithaca::io) --------------------------------------------

int32_t ap_utf8_is_valid(const uint8_t* data, size_t size, int32_t* out_valid) {
    if (out_valid != nullptr) *out_valid = 0;
    return guardedCall([&]() -> Status {
        if (out_valid == nullptr) return invalidArgument("out_valid is NULL");
        const Result<ByteView> bytes = viewOf(data, size);
        if (!bytes.ok()) return bytes.error();
        *out_valid = util::isValidUtf8(bytesAsStringView(bytes.value())) ? 1 : 0;
        return okStatus();
    });
}

int32_t ap_utf8_normalize_nfc(const uint8_t* text, size_t text_size, ap_buffer* out_utf8) {
    resetBuffer(out_utf8);
    return guardedCall([&]() -> Status {
        if (out_utf8 == nullptr) return invalidArgument("out_utf8 is NULL");
        const Result<ByteView> bytes = viewOf(text, text_size);
        if (!bytes.ok()) return bytes.error();
        Result<std::string> normalized = util::normalizeUtf8Nfc(bytesAsStringView(bytes.value()));
        if (!normalized.ok()) return normalized.error();
        const ScopeWipeString wipe{normalized.value()};
        return giveText(out_utf8, normalized.value());
    });
}

int32_t ap_sanitize_filename(const uint8_t* raw, size_t raw_size, size_t max_bytes,
                             const char* fallback, size_t fallback_size, ap_buffer* out_name) {
    resetBuffer(out_name);
    return guardedCall([&]() -> Status {
        if (out_name == nullptr) return invalidArgument("out_name is NULL");
        const Result<ByteView> raw_view = viewOf(raw, raw_size);
        if (!raw_view.ok()) return raw_view.error();
        const Result<std::string_view> fallback_view = textOf(fallback, fallback_size);
        if (!fallback_view.ok()) return fallback_view.error();
        util::SafeFilenameOptions opts;
        opts.max_bytes = max_bytes;
        if (!fallback_view.value().empty()) {
            opts.fallback = fallback_view.value();
        }
        return giveText(out_name, util::sanitizeFilename(bytesAsStringView(raw_view.value()), opts));
    });
}

int32_t ap_read_private_file(const char* path, size_t max_size, ap_buffer* out_data) {
    resetBuffer(out_data);
    return guardedCall([&]() -> Status {
        if (path == nullptr) return invalidArgument("path is NULL");
        if (out_data == nullptr) return invalidArgument("out_data is NULL");
        return giveDecoded(out_data, io::readPrivateFile(path, max_size));
    });
}

int32_t ap_shred_file(const char* path) {
    return guardedCall([&]() -> Status {
        if (path == nullptr) return invalidArgument("path is NULL");
        return io::shredFile(path);
    });
}

}  // extern "C"
