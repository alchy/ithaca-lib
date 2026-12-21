// @component crypto
// @purpose   Argon2id (RFC 9106) nad referencni implementaci Argon2 prelozenou bez vlaken.
// @depends   -
// @thread    worker
//
// Vlastni kryptografie tu neni: jen kontrola mezi a predani parametru cizimu kodu (argon2_ctx).
#include <ithaca/crypto/argon2.h>

#include <argon2.h>

#include <array>
#include <limits>
#include <string>

namespace ithaca::crypto {

namespace {

// Referencni kod bere ukazatele bez const. S flags = 0 (ARGON2_DEFAULT_FLAGS) heslo ani
// tajemstvi neprepisuje (to by delaly ARGON2_FLAG_CLEAR_PASSWORD / _SECRET), proto je
// odstraneni const bezpecne. Prazdny vstup = nullptr s delkou 0 (cizi kod to tak ocekava).
uint8_t* writablePointer(ByteView data) noexcept {
    return data.empty() ? nullptr : const_cast<uint8_t*>(data.data());
}

bool fitsUint32(size_t size) noexcept { return size <= std::numeric_limits<uint32_t>::max(); }

Status validate(ByteView password, ByteView salt, ByteView secret, ByteView associated_data,
                const Argon2Params& params, size_t output_size) {
    if (params.parallelism < 1 || params.parallelism > kArgon2MaxParallelism) {
        return makeError(ErrorCode::InvalidArgument, "argon2id: parallelism must be 1 to 255");
    }
    if (params.iterations < 1 || params.iterations > kArgon2MaxIterations) {
        return makeError(ErrorCode::InvalidArgument, "argon2id: iterations must be 1 to 1024");
    }
    if (params.memory_kib < 8u * params.parallelism || params.memory_kib > kArgon2MaxMemoryKib) {
        return makeError(ErrorCode::InvalidArgument, "argon2id: memory_kib must be 8 * parallelism to 4 GiB");
    }
    if (salt.size() < kArgon2MinSaltSize || !fitsUint32(salt.size())) {
        return makeError(ErrorCode::InvalidArgument, "argon2id: salt must have at least 8 bytes");
    }
    if (output_size < kArgon2MinOutputSize || output_size > kArgon2MaxOutputSize) {
        return makeError(ErrorCode::InvalidArgument, "argon2id: output size must be 4 to 1024 bytes");
    }
    if (!fitsUint32(password.size()) || !fitsUint32(secret.size()) || !fitsUint32(associated_data.size())) {
        return makeError(ErrorCode::InvalidArgument, "argon2id: input is longer than 2^32 - 1 bytes");
    }
    return okStatus();
}

Result<SecretBytes> derive(ByteView password, ByteView salt, ByteView secret, ByteView associated_data,
                           const Argon2Params& params, size_t output_size) {
    const Status valid = validate(password, salt, secret, associated_data, params, output_size);
    if (!valid.ok()) return valid;

    SecretBytes output(output_size);
    argon2_context context{};
    context.out = output.data();
    context.outlen = static_cast<uint32_t>(output_size);
    context.pwd = writablePointer(password);
    context.pwdlen = static_cast<uint32_t>(password.size());
    context.salt = writablePointer(salt);
    context.saltlen = static_cast<uint32_t>(salt.size());
    context.secret = writablePointer(secret);
    context.secretlen = static_cast<uint32_t>(secret.size());
    context.ad = writablePointer(associated_data);
    context.adlen = static_cast<uint32_t>(associated_data.size());
    context.t_cost = params.iterations;
    context.m_cost = params.memory_kib;
    context.lanes = params.parallelism;
    context.threads = 1;   // prelozeno s ARGON2_NO_THREADS: drahy po sobe
    context.version = ARGON2_VERSION_13;
    context.allocate_cbk = nullptr;
    context.free_cbk = nullptr;
    context.flags = ARGON2_DEFAULT_FLAGS;

    const int code = argon2_ctx(&context, Argon2_id);
    if (code == ARGON2_MEMORY_ALLOCATION_ERROR) {
        return makeError(ErrorCode::Internal, "argon2id: cannot allocate " + std::to_string(params.memory_kib) + " KiB");
    }
    if (code != ARGON2_OK) {
        // Text chyby ciziho kodu je staticky a tajemstvi neobsahuje.
        return makeError(ErrorCode::Internal, std::string("argon2id: ") + argon2_error_message(code));
    }
    return output;
}

}  // namespace

Status validateArgon2Params(const Argon2Params& params, const Argon2Params& minimum, const Argon2Params& maximum) {
    const auto within = [](uint32_t value, uint32_t low, uint32_t high) { return low <= value && value <= high; };
    if (minimum.memory_kib > maximum.memory_kib || minimum.iterations > maximum.iterations ||
        minimum.parallelism > maximum.parallelism) {
        return makeError(ErrorCode::InvalidArgument, "argon2id: application minimum is above maximum");
    }
    if (!within(params.memory_kib, minimum.memory_kib, maximum.memory_kib)) {
        return makeError(ErrorCode::InvalidArgument, "argon2id: stored memory_kib is outside application limits");
    }
    if (!within(params.iterations, minimum.iterations, maximum.iterations)) {
        return makeError(ErrorCode::InvalidArgument, "argon2id: stored iterations are outside application limits");
    }
    if (!within(params.parallelism, minimum.parallelism, maximum.parallelism)) {
        return makeError(ErrorCode::InvalidArgument, "argon2id: stored parallelism is outside application limits");
    }
    // Meze knihovny (sul a delka vystupu tu nejsou - overi je argon2id samo).
    const std::array<uint8_t, kArgon2MinSaltSize> salt{};
    return validate(ByteView(), salt, ByteView(), ByteView(), params, kArgon2MinOutputSize);
}

Result<SecretBytes> argon2id(const SecretBytes& password, ByteView salt, const Argon2Params& params,
                             size_t output_size) {
    return derive(password.view(), salt, ByteView(), ByteView(), params, output_size);
}

Result<SecretBytes> argon2idWithSecret(const SecretBytes& password, ByteView salt, const SecretBytes& secret,
                                       ByteView associated_data, const Argon2Params& params, size_t output_size) {
    return derive(password.view(), salt, secret.view(), associated_data, params, output_size);
}

}  // namespace ithaca::crypto
