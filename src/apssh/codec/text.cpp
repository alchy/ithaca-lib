// @component apssh_codec
// @purpose   Implementace prevodu hex <-> bajty a kontroly a kraceni UTF-8.
// @depends   -
// @thread    any
#include <ithaca/apssh/codec/text.h>

namespace ithaca::apssh::codec {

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

// Delka znaku UTF-8 zacinajiciho na `position`, nebo 0, kdyz tam platny znak neni.
size_t utf8CharSize(std::string_view text, size_t position) noexcept {
    const auto byte = [&](size_t offset) { return static_cast<uint8_t>(text[position + offset]); };
    const auto continuation = [&](size_t offset) { return (byte(offset) & 0xC0) == 0x80; };
    const size_t left = text.size() - position;
    const uint8_t lead = byte(0);
    if (lead < 0x80) return 1;
    if (lead >= 0xC2 && lead <= 0xDF) return (left >= 2 && continuation(1)) ? 2 : 0;
    if (lead >= 0xE0 && lead <= 0xEF) {
        if (left < 3 || !continuation(1) || !continuation(2)) return 0;
        if (lead == 0xE0 && byte(1) < 0xA0) return 0;    // delsi tvar nez je nutne
        if (lead == 0xED && byte(1) > 0x9F) return 0;    // nahradni pary U+D800 .. U+DFFF
        return 3;
    }
    if (lead >= 0xF0 && lead <= 0xF4) {
        if (left < 4 || !continuation(1) || !continuation(2) || !continuation(3)) return 0;
        if (lead == 0xF0 && byte(1) < 0x90) return 0;    // delsi tvar nez je nutne
        if (lead == 0xF4 && byte(1) > 0x8F) return 0;    // nad U+10FFFF
        return 4;
    }
    return 0;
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

bool isValidUtf8(std::string_view text) noexcept {
    size_t position = 0;
    while (position < text.size()) {
        const size_t size = utf8CharSize(text, position);
        if (size == 0) return false;
        position += size;
    }
    return true;
}

size_t utf8PrefixSize(std::string_view text, size_t max_code_points) noexcept {
    size_t position = 0;
    size_t count = 0;
    while (position < text.size() && count < max_code_points) {
        const size_t size = utf8CharSize(text, position);
        if (size == 0) break;   // neplatny text: konci se pred vadnym bajtem
        position += size;
        ++count;
    }
    return position;
}

}  // namespace ithaca::apssh::codec
