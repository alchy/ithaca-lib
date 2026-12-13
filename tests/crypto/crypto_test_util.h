// @component crypto-tests
// @purpose   Pomocnici testu crypto: prevod hex <-> bajty a text -> bajty pro zname vektory.
// @depends   crypto
#pragma once

#include <ithaca/crypto/secret_bytes.h>

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace crypto_test {

// Bajty z hex retezce (mezery se preskakuji). Neplatny znak = prazdny vysledek (test pak selze).
inline std::vector<uint8_t> fromHex(std::string_view hex) {
    std::vector<uint8_t> bytes;
    int high = -1;
    for (const char c : hex) {
        if (c == ' ') continue;
        int digit = -1;
        if (c >= '0' && c <= '9') digit = c - '0';
        else if (c >= 'a' && c <= 'f') digit = c - 'a' + 10;
        else if (c >= 'A' && c <= 'F') digit = c - 'A' + 10;
        if (digit < 0) return {};
        if (high < 0) {
            high = digit;
        } else {
            bytes.push_back(static_cast<uint8_t>(high * 16 + digit));
            high = -1;
        }
    }
    if (high >= 0) return {};
    return bytes;
}

// Hex malymi pismeny.
inline std::string toHex(ithaca::crypto::ByteView bytes) {
    static const char digits[] = "0123456789abcdef";
    std::string hex;
    hex.reserve(bytes.size() * 2);
    for (const uint8_t byte : bytes) {
        hex.push_back(digits[byte >> 4]);
        hex.push_back(digits[byte & 0x0F]);
    }
    return hex;
}

// Bajty textu ASCII.
inline std::vector<uint8_t> bytesOf(std::string_view text) {
    return std::vector<uint8_t>(text.begin(), text.end());
}

// `count` stejnych bajtu.
inline std::vector<uint8_t> repeated(uint8_t value, size_t count) { return std::vector<uint8_t>(count, value); }

}  // namespace crypto_test
