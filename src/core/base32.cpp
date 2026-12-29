// @component core
// @purpose   Implementace Base32 (RFC 4648) a Crockford Base32: kodovani a striktni dekodovani.
// @depends   -
// @thread    any
#include <ithaca/core/base32.h>

#include <limits>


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
Result<size_t> crockfordDecodeStrictCaseInsensitive(std::string_view text, std::span<uint8_t> output) {
    return crockfordDecodeInto(text, CrockfordInput::StrictCaseInsensitive, output);
}

bool isAsciiWhitespace(char ch) noexcept {
    return ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n';
}

constexpr size_t kMaxCrockfordBitSymbols = (std::numeric_limits<size_t>::max() - 7) / 5;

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
    if (input == CrockfordInput::Human || input == CrockfordInput::StrictCaseInsensitive) {
        if (symbol >= 'a' && symbol <= 'z') symbol = static_cast<char>(symbol - 'a' + 'A');
    }
    if (input == CrockfordInput::Human) {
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
    if (input == CrockfordInput::StrictCaseInsensitive) {
        return decodeSymbols(
            text, output,
            [](char symbol) { return symbol == '-' ? -2 : crockfordValue(symbol, CrockfordInput::StrictCaseInsensitive); },
            "crockford");
    }
    return decodeSymbols(text, output, [](char symbol) { return crockfordValue(symbol, CrockfordInput::Canonical); },
                         "crockford");
}

Result<std::vector<uint8_t>> crockfordDecode(std::string_view text, CrockfordInput input) {
    switch (input) {
        case CrockfordInput::Canonical:             return toVector(text, crockfordDecodeCanonical);
        case CrockfordInput::Human:                 return toVector(text, crockfordDecodeHuman);
        case CrockfordInput::StrictCaseInsensitive: return toVector(text, crockfordDecodeStrictCaseInsensitive);
    }
    return toVector(text, crockfordDecodeCanonical);
}

Result<std::string> crockfordEncodeBits(std::span<const uint8_t> msb_bits,
                                        size_t symbol_count,
                                        size_t group_size) {
    if (symbol_count > kMaxCrockfordBitSymbols) {
        return makeError(ErrorCode::InvalidArgument, "crockfordEncodeBits: symbol_count overflow");
    }
    const size_t needed_bytes = crockfordBitBufferSize(symbol_count);
    if (msb_bits.size() < needed_bytes) {
        return makeError(ErrorCode::InvalidArgument, "crockfordEncodeBits: input buffer is too small");
    }
    if (symbol_count == 0) return std::string{};

    const size_t dashes = (group_size > 0 && symbol_count > group_size) ? ((symbol_count - 1) / group_size) : 0;
    std::string out;
    out.reserve(symbol_count + dashes);

    for (size_t sym = 0; sym < symbol_count; ++sym) {
        if (group_size > 0 && sym > 0 && (sym % group_size) == 0) {
            out.push_back('-');
        }
        uint8_t value = 0;
        const size_t bit_base = sym * 5;
        for (size_t bit_offset = 0; bit_offset < 5; ++bit_offset) {
            const size_t bit = bit_base + bit_offset;
            const size_t byte_index = bit / 8;
            const unsigned shift = static_cast<unsigned>(7 - (bit % 8));
            const uint8_t b = static_cast<uint8_t>((msb_bits[byte_index] >> shift) & 1u);
            value = static_cast<uint8_t>((value << 1) | b);
        }
        out.push_back(kCrockfordAlphabet[value]);
    }
    return out;
}

Status crockfordDecodeBitsInto(std::string_view text,
                               size_t expected_symbols,
                               CrockfordInput input,
                               std::span<uint8_t> out_msb_bits,
                               bool skip_whitespace) {
    wipe(out_msb_bits);
    if (expected_symbols > kMaxCrockfordBitSymbols) {
        return makeError(ErrorCode::InvalidArgument, "crockfordDecodeBitsInto: expected_symbols overflow");
    }
    const size_t needed_bytes = crockfordBitBufferSize(expected_symbols);
    if (out_msb_bits.size() < needed_bytes) {
        return makeError(ErrorCode::InvalidArgument, "crockfordDecodeBitsInto: output buffer is too small");
    }

    const bool skip_dashes = (input != CrockfordInput::Canonical);
    size_t decoded_symbols = 0;
    for (const char ch : text) {
        if (skip_whitespace && isAsciiWhitespace(ch)) continue;
        if (skip_dashes && ch == '-') continue;
        const int val = crockfordValue(ch, input);
        if (val < 0) {
            wipe(out_msb_bits);
            return makeError(ErrorCode::Format, "crockford: invalid character");
        }
        if (decoded_symbols >= expected_symbols) {
            wipe(out_msb_bits);
            return makeError(ErrorCode::Format, "crockford: too many symbols");
        }
        const size_t bit_base = decoded_symbols * 5;
        for (size_t bit_offset = 0; bit_offset < 5; ++bit_offset) {
            const uint8_t bit_val = static_cast<uint8_t>((val >> (4 - bit_offset)) & 1);
            if (bit_val != 0) {
                const size_t bit = bit_base + bit_offset;
                const size_t byte_index = bit / 8;
                const unsigned shift = static_cast<unsigned>(7 - (bit % 8));
                out_msb_bits[byte_index] = static_cast<uint8_t>(out_msb_bits[byte_index] | (1u << shift));
            }
        }
        ++decoded_symbols;
    }

    if (decoded_symbols != expected_symbols) {
        wipe(out_msb_bits);
        return makeError(ErrorCode::Format, "crockford: unexpected symbol count");
    }
    return okStatus();
}

}  // namespace ithaca::core
