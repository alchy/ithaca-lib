// @component core
// @purpose   Implementace Base45 (RFC 9285): kodovani a striktni dekodovani.
// @depends   -
// @thread    any
#include <ithaca/core/base45.h>

namespace ithaca::core {

namespace {

constexpr std::string_view kBase45Alphabet = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ $%*+-./:";

int base45Value(char symbol) noexcept {
    for (size_t index = 0; index < kBase45Alphabet.size(); ++index) {
        if (kBase45Alphabet[index] == symbol) return static_cast<int>(index);
    }
    return -1;
}

}  // namespace

std::string base45Encode(std::span<const uint8_t> data) {
    std::string text;
    text.reserve(data.size() / 2 * 3 + 2);
    size_t index = 0;
    for (; index + 1 < data.size(); index += 2) {
        uint32_t value = static_cast<uint32_t>(data[index]) * 256u + data[index + 1];
        text.push_back(kBase45Alphabet[value % 45]);
        value /= 45;
        text.push_back(kBase45Alphabet[value % 45]);
        text.push_back(kBase45Alphabet[value / 45]);
    }
    if (index < data.size()) {
        const uint32_t value = data[index];
        text.push_back(kBase45Alphabet[value % 45]);
        text.push_back(kBase45Alphabet[value / 45]);
    }
    return text;
}

Result<size_t> base45DecodeInto(std::string_view text, std::span<uint8_t> output) {
    if (text.size() % 3 == 1) return makeError(ErrorCode::Format, "base45: invalid length");
    for (const char symbol : text) {
        if (base45Value(symbol) < 0) return makeError(ErrorCode::Format, "base45: invalid character");
    }
    if (output.size() < base45DecodedMaxSize(text.size())) {
        return makeError(ErrorCode::InvalidArgument, "base45: output buffer is too small");
    }
    size_t written = 0;
    size_t index = 0;
    for (; index + 2 < text.size(); index += 3) {
        const uint32_t value = static_cast<uint32_t>(base45Value(text[index])) +
                               static_cast<uint32_t>(base45Value(text[index + 1])) * 45u +
                               static_cast<uint32_t>(base45Value(text[index + 2])) * 45u * 45u;
        if (value > 0xFFFF) return makeError(ErrorCode::Format, "base45: value out of range");
        output[written++] = static_cast<uint8_t>(value >> 8);
        output[written++] = static_cast<uint8_t>(value & 0xFF);
    }
    if (index < text.size()) {
        const uint32_t value = static_cast<uint32_t>(base45Value(text[index])) +
                               static_cast<uint32_t>(base45Value(text[index + 1])) * 45u;
        if (value > 0xFF) return makeError(ErrorCode::Format, "base45: value out of range");
        output[written++] = static_cast<uint8_t>(value);
    }
    return written;
}

Result<std::vector<uint8_t>> base45Decode(std::string_view text) {
    std::vector<uint8_t> bytes(base45DecodedMaxSize(text.size()));
    Result<size_t> written = base45DecodeInto(text, bytes);
    if (!written.ok()) return written.error();
    bytes.resize(written.value());
    return bytes;
}

}  // namespace ithaca::core
