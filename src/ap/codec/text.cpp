// @component ap_codec
// @purpose   Implementace prevodu hex <-> bajty a kontroly a kraceni UTF-8 (delegovane na ithaca::util::utf8).
// @depends   util
// @thread    any
#include <ithaca/ap/codec/text.h>
#include <ithaca/util/utf8.h>

namespace ithaca::ap::codec {

namespace {

std::string toHex(std::span<const uint8_t> bytes, const char* digits) {
    std::string hex;
    hex.reserve(bytes.size() * 2);
    for (const uint8_t byte : bytes) {
        hex.push_back(digits[byte >> 4]);
        hex.push_back(digits[byte & 0x0F]);
    }
    return hex;
}

int hexDigit(char c) noexcept {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

}  // namespace

std::string toHexLower(std::span<const uint8_t> bytes) { return toHex(bytes, "0123456789abcdef"); }

std::string toHexUpper(std::span<const uint8_t> bytes) { return toHex(bytes, "0123456789ABCDEF"); }

Result<std::vector<uint8_t>> fromHex(std::string_view hex) {
    if (hex.size() % 2 != 0) return makeError(ErrorCode::Format, "hex text has an odd number of characters");
    std::vector<uint8_t> bytes;
    bytes.reserve(hex.size() / 2);
    for (size_t i = 0; i < hex.size(); i += 2) {
        const int high = hexDigit(hex[i]);
        const int low = hexDigit(hex[i + 1]);
        if (high < 0 || low < 0) return makeError(ErrorCode::Format, "hex text contains a character that is not a hex digit");
        bytes.push_back(static_cast<uint8_t>(high * 16 + low));
    }
    return bytes;
}

bool isValidUtf8(std::string_view text) noexcept { return ithaca::util::isValidUtf8(text); }

size_t utf8PrefixSize(std::string_view text, size_t max_code_points) noexcept {
    return ithaca::util::utf8PrefixSize(text, max_code_points);
}

}  // namespace ithaca::ap::codec
