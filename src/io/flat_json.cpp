// @component io
// @purpose   Tolerantni rozbor plocheho JSON a jeho zapis v poradi pridani.
// @depends   -
// @thread    worker
#include <ithaca/io/flat_json.h>

#include <cctype>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <locale>
#include <sstream>

namespace ithaca::io {

namespace {

// Pripise znak Unicode jako UTF-8.
void appendUtf8(std::string& out, unsigned int code_point) {
    if (code_point < 0x80) {
        out += static_cast<char>(code_point);
    } else if (code_point < 0x800) {
        out += static_cast<char>(0xC0 | (code_point >> 6));
        out += static_cast<char>(0x80 | (code_point & 0x3F));
    } else if (code_point < 0x10000) {
        out += static_cast<char>(0xE0 | (code_point >> 12));
        out += static_cast<char>(0x80 | ((code_point >> 6) & 0x3F));
        out += static_cast<char>(0x80 | (code_point & 0x3F));
    } else {
        out += static_cast<char>(0xF0 | (code_point >> 18));
        out += static_cast<char>(0x80 | ((code_point >> 12) & 0x3F));
        out += static_cast<char>(0x80 | ((code_point >> 6) & 0x3F));
        out += static_cast<char>(0x80 | (code_point & 0x3F));
    }
}

// Ctyri hexadecimalni cislice od pozice i; false = nejsou tam.
bool readHex4(const std::string& text, size_t i, unsigned int& out) {
    if (i + 4 > text.size()) return false;
    unsigned int value = 0;
    for (size_t k = 0; k < 4; ++k) {
        const char c = text[i + k];
        value <<= 4;
        if (c >= '0' && c <= '9') {
            value |= static_cast<unsigned>(c - '0');
        } else if (c >= 'a' && c <= 'f') {
            value |= static_cast<unsigned>(c - 'a' + 10);
        } else if (c >= 'A' && c <= 'F') {
            value |= static_cast<unsigned>(c - 'A' + 10);
        } else {
            return false;
        }
    }
    out = value;
    return true;
}

// Escape sekvence na text[i] == '\\' (posune i za ni): \n \r \t \b \f \" \\ \/ \uXXXX vcetne
// nahradnich paru (surrogate); neznamy escape = znak za lomitkem.
void decodeEscape(const std::string& text, size_t& i, std::string& value) {
    const char next = text[i + 1];
    i += 2;
    switch (next) {
        case 'n':  value += '\n'; break;
        case 'r':  value += '\r'; break;
        case 't':  value += '\t'; break;
        case 'b':  value += '\b'; break;
        case 'f':  value += '\f'; break;
        case '"':  value += '"'; break;
        case '\\': value += '\\'; break;
        case '/':  value += '/'; break;
        case 'u': {
            unsigned int code_point = 0;
            if (!readHex4(text, i, code_point)) {
                value += 'u';
                break;
            }
            i += 4;
            const bool high_surrogate = code_point >= 0xD800 && code_point <= 0xDBFF;
            if (high_surrogate && i + 1 < text.size() && text[i] == '\\' && text[i + 1] == 'u') {
                unsigned int low = 0;
                if (readHex4(text, i + 2, low) && low >= 0xDC00 && low <= 0xDFFF) {
                    code_point = 0x10000u + ((code_point - 0xD800u) << 10) + (low - 0xDC00u);
                    i += 6;
                }
            }
            appendUtf8(value, code_point);
            break;
        }
        default: value += next; break;
    }
}

}  // namespace

FlatJson FlatJson::parse(const std::string& text) {
    FlatJson out;
    size_t i = 0;
    while (i < text.size()) {
        // Zacatek klice; '}' konci objekt.
        while (i < text.size() && text[i] != '"') {
            if (text[i] == '}') return out;
            ++i;
        }
        if (i >= text.size()) break;
        ++i;
        std::string key;
        while (i < text.size() && text[i] != '"') {
            if (text[i] == '\\' && i + 1 < text.size()) {
                key += text[i + 1];
                i += 2;
            } else {
                key += text[i++];
            }
        }
        if (i < text.size()) ++i;
        while (i < text.size() && std::isspace(static_cast<unsigned char>(text[i]))) ++i;
        if (i >= text.size() || text[i] != ':') continue;   // nebyl to klic
        ++i;
        while (i < text.size() && std::isspace(static_cast<unsigned char>(text[i]))) ++i;

        std::string value;
        if (i < text.size() && text[i] == '"') {
            ++i;
            while (i < text.size() && text[i] != '"') {
                if (text[i] == '\\' && i + 1 < text.size()) {
                    decodeEscape(text, i, value);
                } else {
                    value += text[i++];
                }
            }
            if (i < text.size()) ++i;
        } else {
            // Cislo, bool nebo cokoli jineho az do carky, konce objektu nebo radku.
            while (i < text.size() && text[i] != ',' && text[i] != '}' && text[i] != '\n') value += text[i++];
            while (!value.empty() && std::isspace(static_cast<unsigned char>(value.back()))) value.pop_back();
        }
        out.values_[key] = value;
    }
    return out;
}

Result<FlatJson> FlatJson::load(Vfs& vfs, const std::string& path) {
    Result<std::string> text = readText(vfs, path);
    if (!text.ok()) return text.error();
    return parse(text.value());
}

std::string FlatJson::str(const std::string& key, const std::string& fallback) const {
    const auto found = values_.find(key);
    return found == values_.end() ? fallback : found->second;
}

int FlatJson::i(const std::string& key, int fallback) const {
    const auto found = values_.find(key);
    if (found == values_.end() || found->second.empty()) return fallback;
    // strtol misto std::stoi: zadna vyjimka pri vadne hodnote.
    errno = 0;
    char* end = nullptr;
    const long value = std::strtol(found->second.c_str(), &end, 10);
    if (end == found->second.c_str() || errno == ERANGE) return fallback;
    if (value < std::numeric_limits<int>::min() || value > std::numeric_limits<int>::max()) return fallback;
    return static_cast<int>(value);
}

float FlatJson::f(const std::string& key, float fallback) const {
    const auto found = values_.find(key);
    if (found == values_.end() || found->second.empty()) return fallback;
    errno = 0;
    char* end = nullptr;
    const float value = std::strtof(found->second.c_str(), &end);
    if (end == found->second.c_str() || errno == ERANGE) return fallback;
    return value;
}

bool FlatJson::b(const std::string& key, bool fallback) const {
    const auto found = values_.find(key);
    if (found == values_.end() || found->second.empty()) return fallback;
    return found->second == "true" || found->second == "1";
}

std::string jsonQuote(const std::string& text) {
    std::string out = "\"";
    out.reserve(text.size() + 8);
    for (const unsigned char c : text) {
        switch (c) {
            case '"':  out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            case '\b': out += "\\b"; break;
            case '\f': out += "\\f"; break;
            default:
                if (c < 0x20) {
                    char buffer[8];
                    std::snprintf(buffer, sizeof buffer, "\\u%04x", static_cast<unsigned>(c));
                    out += buffer;
                } else {
                    out += static_cast<char>(c);   // UTF-8 prochazi beze zmeny
                }
        }
    }
    return out + "\"";
}

void FlatJsonWriter::str(const std::string& key, const std::string& value) { items_.emplace_back(key, jsonQuote(value)); }

void FlatJsonWriter::num(const std::string& key, double value) {
    std::ostringstream stream;
    stream.imbue(std::locale::classic());   // desetinna tecka bez ohledu na jazyk systemu
    stream << value;
    items_.emplace_back(key, stream.str());
}

void FlatJsonWriter::i(const std::string& key, int64_t value) { items_.emplace_back(key, std::to_string(value)); }

void FlatJsonWriter::b(const std::string& key, bool value) { items_.emplace_back(key, value ? "true" : "false"); }

std::string FlatJsonWriter::text() const {
    std::string out = "{\n";
    for (size_t n = 0; n < items_.size(); ++n) {
        out += "  " + jsonQuote(items_[n].first) + ": " + items_[n].second;
        out += n + 1 < items_.size() ? ",\n" : "\n";   // zadna visici carka
    }
    return out + "}\n";
}

Status FlatJsonWriter::save(Vfs& vfs, const std::string& path) const {
    if (path.empty()) return makeError(ErrorCode::InvalidArgument, "flat JSON path is empty");
    return writeText(vfs, path, text());
}

}  // namespace ithaca::io
