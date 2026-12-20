// @component core
// @purpose   Implementace Base32 (RFC 4648) a Crockford Base32: kodovani a striktni dekodovani.
// @depends   -
// @thread    any
#include <ithaca/core/base32.h>


namespace ithaca::core {

namespace {

// Prepise bajty nulami (volatile: zapis nejde vypustit). Dekodovana data muzou byt tajemstvi
// (napr. TOTP seed) - nuluji se i na chybove ceste.
void wipe(std::span<uint8_t> bytes) noexcept {
    volatile uint8_t* data = bytes.data();
    for (size_t index = 0; index < bytes.size(); ++index) data[index] = 0;
}

constexpr std::string_view kRfc4648Alphabet = "ABCDEFGHIJKLMNOPQRSTUVWXYZ234567";
constexpr std::string_view kCrockfordAlphabet = "0123456789ABCDEFGHJKMNPQRSTVWXYZ";

// Pocet znaku bez vyplne, ktery muze vzniknout zakodovanim (5n mod 8 < 5).
bool validSymbolCount(size_t count) noexcept {
    switch (count % 8) {
        case 0: case 2: case 4: case 5: case 7: return true;
        default: return false;
    }
}

int rfc4648Value(char symbol) noexcept {
    if (symbol >= 'A' && symbol <= 'Z') return symbol - 'A';
    if (symbol >= '2' && symbol <= '7') return symbol - '2' + 26;
    return -1;
}

std::string encodeWith(std::span<const uint8_t> data, std::string_view alphabet) {
    std::string text;
    text.reserve((data.size() * 8 + 4) / 5 + 8);
    uint32_t buffer = 0;
    int bits = 0;
    for (const uint8_t byte : data) {
        buffer = (buffer << 8) | byte;
        bits += 8;
        while (bits >= 5) {
            bits -= 5;
            text.push_back(alphabet[(buffer >> bits) & 0x1F]);
        }
        buffer &= (1u << bits) - 1u;   // jen nezpracovane bity (zadne preteceni)
    }
    if (bits > 0) text.push_back(alphabet[(buffer << (5 - bits)) & 0x1F]);
    return text;
}

// Spolecne striktni dekodovani znaku bez vyplne. `value_of` vraci hodnotu znaku, -1 = chyba,
// -2 = znak se preskoci (pomlcka v rezimu Human). Dva pruchody: kontrola znaku a delky, pak
// zapis - pri chybe znaku nebo delky se do vystupu nic nezapise.
template <typename ValueOf>
Result<size_t> decodeSymbols(std::string_view text, std::span<uint8_t> output, ValueOf value_of, const char* name) {
    size_t symbols = 0;
    for (const char symbol : text) {
        const int value = value_of(symbol);
        if (value == -2) continue;
        if (value < 0) return makeError(ErrorCode::Format, std::string(name) + ": invalid character");
        ++symbols;
    }
    if (!validSymbolCount(symbols)) return makeError(ErrorCode::Format, std::string(name) + ": invalid length");
    const size_t needed = symbols * 5 / 8;
    if (output.size() < needed) return makeError(ErrorCode::InvalidArgument, std::string(name) + ": output buffer is too small");

    uint32_t buffer = 0;
    int bits = 0;
    size_t written = 0;
    for (const char symbol : text) {
        const int value = value_of(symbol);
        if (value == -2) continue;
        buffer = (buffer << 5) | static_cast<uint32_t>(value);
        bits += 5;
        if (bits >= 8) {
            bits -= 8;
            output[written++] = static_cast<uint8_t>((buffer >> bits) & 0xFF);
        }
        buffer &= (1u << bits) - 1u;
    }
    // Doplnkove bity posledniho znaku musi byt nulove (jediny kanonicky zapis).
    const bool clean = buffer == 0;
    buffer = 0;
    if (!clean) {
        wipe(output.first(written));
        return makeError(ErrorCode::Format, std::string(name) + ": non-zero padding bits");
    }
    return written;
}

Result<std::vector<uint8_t>> toVector(std::string_view text, Result<size_t> (*decode)(std::string_view, std::span<uint8_t>)) {
    std::vector<uint8_t> bytes(base32DecodedMaxSize(text.size()));
    Result<size_t> written = decode(text, bytes);
    if (!written.ok()) {
        wipe(bytes);
        return written.error();
    }
    bytes.resize(written.value());
    return bytes;
}

Result<size_t> base32DecodeRequired(std::string_view text, std::span<uint8_t> output) {
    return base32DecodeInto(text, Base32Padding::Required, output);
}
Result<size_t> base32DecodeNone(std::string_view text, std::span<uint8_t> output) {
    return base32DecodeInto(text, Base32Padding::None, output);
}
Result<size_t> crockfordDecodeCanonical(std::string_view text, std::span<uint8_t> output) {
    return crockfordDecodeInto(text, CrockfordInput::Canonical, output);
}
Result<size_t> crockfordDecodeHuman(std::string_view text, std::span<uint8_t> output) {
    return crockfordDecodeInto(text, CrockfordInput::Human, output);
}

}  // namespace

std::string base32Encode(std::span<const uint8_t> data, Base32Padding padding) {
    std::string text = encodeWith(data, kRfc4648Alphabet);
    if (padding == Base32Padding::Required) {
        while (text.size() % 8 != 0) text.push_back('=');
    }
    return text;
}

Result<size_t> base32DecodeInto(std::string_view text, Base32Padding padding, std::span<uint8_t> output) {
    std::string_view symbols = text;
    if (padding == Base32Padding::Required) {
        if (text.size() % 8 != 0) return makeError(ErrorCode::Format, "base32: length must be a multiple of 8");
        const size_t first_pad = text.find('=');
        if (first_pad != std::string_view::npos) {
            symbols = text.substr(0, first_pad);
            for (size_t index = first_pad; index < text.size(); ++index) {
                if (text[index] != '=') return makeError(ErrorCode::Format, "base32: padding inside the text");
            }
        }
        // Vypln musi byt presne ta, kterou da kodovani (0, 1, 3, 4 nebo 6 znaku).
        if (text.size() - symbols.size() != (8 - symbols.size() % 8) % 8) {
            return makeError(ErrorCode::Format, "base32: wrong amount of padding");
        }
    }
    return decodeSymbols(symbols, output, [](char symbol) { return rfc4648Value(symbol); }, "base32");
}

Result<std::vector<uint8_t>> base32Decode(std::string_view text, Base32Padding padding) {
    return toVector(text, padding == Base32Padding::Required ? base32DecodeRequired : base32DecodeNone);
}

std::string crockfordEncode(std::span<const uint8_t> data) { return encodeWith(data, kCrockfordAlphabet); }

char crockfordSymbol(uint8_t value) noexcept { return value < 32 ? kCrockfordAlphabet[value] : '\0'; }

int crockfordValue(char symbol, CrockfordInput input) noexcept {
    if (input == CrockfordInput::Human) {
        if (symbol >= 'a' && symbol <= 'z') symbol = static_cast<char>(symbol - 'a' + 'A');
        if (symbol == 'I' || symbol == 'L') return 1;
        if (symbol == 'O') return 0;
    }
    for (size_t index = 0; index < kCrockfordAlphabet.size(); ++index) {
        if (kCrockfordAlphabet[index] == symbol) return static_cast<int>(index);
    }
    return -1;
}

Result<size_t> crockfordDecodeInto(std::string_view text, CrockfordInput input, std::span<uint8_t> output) {
    if (input == CrockfordInput::Human) {
        return decodeSymbols(text, output,
                             [](char symbol) { return symbol == '-' ? -2 : crockfordValue(symbol, CrockfordInput::Human); },
                             "crockford");
    }
    return decodeSymbols(text, output, [](char symbol) { return crockfordValue(symbol, CrockfordInput::Canonical); },
                         "crockford");
}

Result<std::vector<uint8_t>> crockfordDecode(std::string_view text, CrockfordInput input) {
    return toVector(text, input == CrockfordInput::Human ? crockfordDecodeHuman : crockfordDecodeCanonical);
}

}  // namespace ithaca::core
