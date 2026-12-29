// @component ap_c
// @purpose   C API primitiv pod protokolem: Base32, Crockford, Base45, HMAC-SHA1/512, BLAKE2b, SHA-256 po castech, Argon2id a soukromy soubor.
// @depends   core, crypto, io
// @thread    any
//
// Tenke obalky bez vlastni logiky: kontrola ukazatelu, volani C++ a predani vysledku v ap_buffer.
// Zapeceteni (ap_seal_to_device, ap_open_from_device) je v ap_c.cpp vedle klicu zarizeni.
#include "c_api_support.h"

#include <ithaca/core/base32.h>
#include <ithaca/core/base45.h>
#include <ithaca/crypto/argon2.h>
#include <ithaca/crypto/blake2b.h>
#include <ithaca/crypto/hash.h>
#include <ithaca/crypto/pbkdf2.h>
#include <ithaca/io/private_file.h>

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
    return text == nullptr ? std::string_view() : std::string_view(text, size);
}

// Dekodovany vystup jde rovnou do bufferu; docasna kopie se vynuluje (muze to byt tajemstvi).
Status giveDecoded(ap_buffer* out, Result<std::vector<uint8_t>> decoded) {
    if (!decoded.ok()) return decoded.error();
    std::vector<uint8_t>& bytes = decoded.value();
    const Status status = giveBytes(out, bytes);
    if (!bytes.empty()) crypto::secureZero(bytes.data(), bytes.size());
    return status;
}

}  // namespace

extern "C" {

int32_t ap_base32_encode(const uint8_t* data, size_t size, int32_t padding, ap_buffer* out_text) {
    resetBuffer(out_text);
    return guardedCall([&]() -> Status {
        const Result<ByteView> bytes = viewOf(data, size);
        if (!bytes.ok()) return bytes.error();
        const core::Base32Padding mode = padding != 0 ? core::Base32Padding::Required : core::Base32Padding::None;
        return giveText(out_text, core::base32Encode(bytes.value(), mode));
    });
}

int32_t ap_base32_decode(const char* text, size_t text_size, int32_t padding, ap_buffer* out_data) {
    resetBuffer(out_data);
    return guardedCall([&]() -> Status {
        const Result<std::string_view> input = textOf(text, text_size);
        if (!input.ok()) return input.error();
        const core::Base32Padding mode = padding != 0 ? core::Base32Padding::Required : core::Base32Padding::None;
        return giveDecoded(out_data, core::base32Decode(input.value(), mode));
    });
}

int32_t ap_crockford_encode(const uint8_t* data, size_t size, ap_buffer* out_text) {
    resetBuffer(out_text);
    return guardedCall([&]() -> Status {
        const Result<ByteView> bytes = viewOf(data, size);
        if (!bytes.ok()) return bytes.error();
        return giveText(out_text, core::crockfordEncode(bytes.value()));
    });
}

int32_t ap_crockford_decode(const char* text, size_t text_size, int32_t human, ap_buffer* out_data) {
    resetBuffer(out_data);
    return guardedCall([&]() -> Status {
        const Result<std::string_view> input = textOf(text, text_size);
        if (!input.ok()) return input.error();
        const core::CrockfordInput mode = human != 0 ? core::CrockfordInput::Human : core::CrockfordInput::Canonical;
        return giveDecoded(out_data, core::crockfordDecode(input.value(), mode));
    });
}

int32_t ap_base45_encode(const uint8_t* data, size_t size, ap_buffer* out_text) {
    resetBuffer(out_text);
    return guardedCall([&]() -> Status {
        const Result<ByteView> bytes = viewOf(data, size);
        if (!bytes.ok()) return bytes.error();
        return giveText(out_text, core::base45Encode(bytes.value()));
    });
}

int32_t ap_base45_decode(const char* text, size_t text_size, ap_buffer* out_data) {
    resetBuffer(out_data);
    return guardedCall([&]() -> Status {
        const Result<std::string_view> input = textOf(text, text_size);
        if (!input.ok()) return input.error();
        return giveDecoded(out_data, core::base45Decode(input.value()));
    });
}

int32_t ap_hmac_sha1(const uint8_t* key, size_t key_size, const uint8_t* data, size_t size, ap_buffer* out_mac) {
    resetBuffer(out_mac);
    return guardedCall([&]() -> Status {
        const Result<ByteView> key_view = viewOf(key, key_size);
        if (!key_view.ok()) return key_view.error();
        const Result<ByteView> data_view = viewOf(data, size);
        if (!data_view.ok()) return data_view.error();
        const Result<crypto::Sha1Digest> mac = crypto::hmacSha1(key_view.value(), data_view.value());
        if (!mac.ok()) return mac.error();
        return giveBytes(out_mac, mac.value());
    });
}

int32_t ap_hmac_sha512(const uint8_t* key, size_t key_size, const uint8_t* data, size_t size, ap_buffer* out_mac) {
    resetBuffer(out_mac);
    return guardedCall([&]() -> Status {
        const Result<ByteView> key_view = viewOf(key, key_size);
        if (!key_view.ok()) return key_view.error();
        const Result<ByteView> data_view = viewOf(data, size);
        if (!data_view.ok()) return data_view.error();
        const Result<crypto::Sha512Digest> mac = crypto::hmacSha512(key_view.value(), data_view.value());
        if (!mac.ok()) return mac.error();
        return giveBytes(out_mac, mac.value());
    });
}

int32_t ap_blake2b(const uint8_t* key, size_t key_size, const uint8_t* data, size_t size, size_t output_size,
                   ap_buffer* out_digest) {
    resetBuffer(out_digest);
    return guardedCall([&]() -> Status {
        const Result<ByteView> key_view = viewOf(key, key_size);
        if (!key_view.ok()) return key_view.error();
        const Result<ByteView> data_view = viewOf(data, size);
        if (!data_view.ok()) return data_view.error();
        const Result<std::vector<uint8_t>> digest = crypto::blake2bKeyed(key_view.value(), data_view.value(), output_size);
        if (!digest.ok()) return digest.error();
        return giveBytes(out_digest, digest.value());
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
