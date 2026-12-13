// @component crypto
// @purpose   SecretBytes, bezpecne nulovani a porovnani v konstantnim case (nad mbedTLS).
// @depends   -
// @thread    any
#include <ithaca/crypto/secret_bytes.h>

#include <mbedtls/constant_time.h>
#include <mbedtls/platform_util.h>

#include <cstring>
#include <utility>

namespace ithaca::crypto {

void secureZero(void* data, size_t size) noexcept {
    if (data == nullptr || size == 0) return;
    mbedtls_platform_zeroize(data, size);
}

bool constantTimeEqual(ByteView left, ByteView right) noexcept {
    if (left.size() != right.size()) return false;
    if (left.empty()) return true;
    return mbedtls_ct_memcmp(left.data(), right.data(), left.size()) == 0;
}

SecretBytes::SecretBytes(size_t size) : data_(size == 0 ? nullptr : new uint8_t[size]()), size_(size) {}

SecretBytes::SecretBytes(ByteView data)
    : data_(data.empty() ? nullptr : new uint8_t[data.size()]), size_(data.size()) {
    if (size_ != 0) std::memcpy(data_.get(), data.data(), size_);
}

SecretBytes::~SecretBytes() { wipe(); }

SecretBytes::SecretBytes(SecretBytes&& other) noexcept
    : data_(std::move(other.data_)), size_(std::exchange(other.size_, 0)) {}

SecretBytes& SecretBytes::operator=(SecretBytes&& other) noexcept {
    if (this != &other) {
        wipe();
        data_ = std::move(other.data_);
        size_ = std::exchange(other.size_, 0);
    }
    return *this;
}

SecretBytes SecretBytes::clone() const { return SecretBytes(view()); }

void SecretBytes::wipe() noexcept {
    secureZero(data_.get(), size_);
    data_.reset();
    size_ = 0;
}

}  // namespace ithaca::crypto
