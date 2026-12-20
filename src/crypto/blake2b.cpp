// @component crypto
// @purpose   BLAKE2b (RFC 7693) nad referencni implementaci z kodu Argon2.
// @depends   -
// @thread    any
//
// Vlastni kryptografie tu neni: jen kontrola mezi a volani blake2b() ciziho kodu.
// Poradi je zamerne: cizi hlavicka a preposilaci funkce PRED verejnou hlavickou. Cil
// ithaca::3p_argon2 prejmenovava symboly ciziho kodu makry (blake2b -> ithaca_3p_argon2_blake2b,
// cmake/ThirdParty.cmake); makro "blake2b" by jinak prejmenovalo i funkci crypto::blake2b.
#include <blake2/blake2.h>

#include <cstddef>

namespace {

int referenceBlake2b(void* output, size_t output_size, const void* input, size_t input_size, const void* key,
                     size_t key_size) noexcept {
    return blake2b(output, output_size, input, input_size, key, key_size);
}

}  // namespace

#undef blake2b

#include <ithaca/crypto/blake2b.h>

namespace ithaca::crypto {

Result<std::vector<uint8_t>> blake2b(ByteView data, size_t output_size) {
    return blake2bKeyed(ByteView(), data, output_size);
}

Result<std::vector<uint8_t>> blake2bKeyed(ByteView key, ByteView data, size_t output_size) {
    if (output_size < 1 || output_size > kBlake2bMaxOutputSize) {
        return makeError(ErrorCode::InvalidArgument, "blake2b: output size must be 1 to 64 bytes");
    }
    if (key.size() > kBlake2bMaxKeySize) {
        return makeError(ErrorCode::InvalidArgument, "blake2b: key must have at most 64 bytes");
    }
    std::vector<uint8_t> output(output_size);
    // Prazdny vstup: cizi kod chce nullptr jen pri nulove delce, platna adresa nevadi.
    static const uint8_t empty[1] = {0};
    const void* input = data.empty() ? empty : data.data();
    const void* key_pointer = key.empty() ? nullptr : key.data();
    const int code = referenceBlake2b(output.data(), output.size(), input, data.size(), key_pointer, key.size());
    if (code != 0) return makeError(ErrorCode::Internal, "blake2b: hash computation failed");
    return output;
}

}  // namespace ithaca::crypto
