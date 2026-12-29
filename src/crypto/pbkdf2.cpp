// @component crypto
// @purpose   Implementace PBKDF2-HMAC-SHA256 a PBKDF2-HMAC-SHA512 nad mbedtls_pkcs5_pbkdf2_hmac_ext bez globalniho zamku PSA.
// @depends   -
// @thread    any
#include <ithaca/crypto/pbkdf2.h>

#include <mbedtls/pkcs5.h>

#include <string>

namespace ithaca::crypto {

namespace {

Result<SecretBytes> derivePbkdf2(mbedtls_md_type_t md_type, ByteView password, ByteView salt,
                                 uint32_t iterations, size_t output_size, const char* operation) {
    if (iterations < kPbkdf2MinIterations || iterations > kPbkdf2MaxIterations) {
        return makeError(ErrorCode::InvalidArgument,
                         std::string(operation) + ": iterations out of range [1, 10000000]");
    }
    if (output_size < kPbkdf2MinOutputSize || output_size > kPbkdf2MaxOutputSize) {
        return makeError(ErrorCode::InvalidArgument,
                         std::string(operation) + ": output_size out of range [1, 1024]");
    }

    static constexpr uint8_t kEmpty = 0;
    const unsigned char* pwd_ptr = password.empty() ? &kEmpty : password.data();
    const unsigned char* salt_ptr = salt.empty() ? &kEmpty : salt.data();

    SecretBytes output(output_size);
    const int rc = mbedtls_pkcs5_pbkdf2_hmac_ext(
        md_type, pwd_ptr, password.size(), salt_ptr, salt.size(),
        static_cast<unsigned int>(iterations), static_cast<uint32_t>(output_size), output.data());
    if (rc != 0) {
        return makeError(ErrorCode::Internal, std::string(operation) + ": mbedTLS PKCS#5 failed (" + std::to_string(rc) + ")");
    }
    return output;
}

}  // namespace

Result<SecretBytes> pbkdf2HmacSha256(ByteView password, ByteView salt,
                                     uint32_t iterations, size_t output_size) {
    return derivePbkdf2(MBEDTLS_MD_SHA256, password, salt, iterations, output_size, "pbkdf2HmacSha256");
}

Result<SecretBytes> pbkdf2HmacSha512(ByteView password, ByteView salt,
                                     uint32_t iterations, size_t output_size) {
    return derivePbkdf2(MBEDTLS_MD_SHA512, password, salt, iterations, output_size, "pbkdf2HmacSha512");
}

}  // namespace ithaca::crypto
