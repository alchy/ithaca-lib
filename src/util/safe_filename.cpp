// @component util
// @purpose   Implementace bezpecne sanitizace nazvu souboru (path traversal, Windows rezervy, Unicode BiDi RLO, UTF-8 hranice).
// @depends   -
// @thread    any
#include <ithaca/util/safe_filename.h>

#include <ithaca/util/utf8.h>

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <string>
#include <string_view>

namespace ithaca::util {

namespace {

constexpr size_t kDefaultMaxFilenameBytes = 128;
constexpr size_t kMaxPreservedExtensionBytes = 16;

// Dekoduje jeden platny UTF-8 znak na pozici `pos` podle RFC 3629 (0 = vadny bajt).
size_t decodeUtf8Char(std::string_view text, size_t pos, char32_t& out_cp) noexcept {
    if (pos >= text.size()) return 0;
    const auto byte = [&](size_t offset) -> uint8_t { return static_cast<uint8_t>(text[pos + offset]); };
    const auto isCont = [&](size_t offset) -> bool { return (byte(offset) & 0xC0u) == 0x80u; };
    const size_t left = text.size() - pos;
    const uint8_t lead = byte(0);
    if (lead < 0x80u) {
        out_cp = static_cast<char32_t>(lead);
        return 1;
    }
    if (lead >= 0xC2u && lead <= 0xDFu) {
        if (left < 2 || !isCont(1)) return 0;
        out_cp = (static_cast<char32_t>(lead & 0x1Fu) << 6) | static_cast<char32_t>(byte(1) & 0x3Fu);
        return 2;
    }
    if (lead >= 0xE0u && lead <= 0xEFu) {
        if (left < 3 || !isCont(1) || !isCont(2)) return 0;
        if (lead == 0xE0u && byte(1) < 0xA0u) return 0;
        if (lead == 0xEDu && byte(1) > 0x9Fu) return 0;
        out_cp = (static_cast<char32_t>(lead & 0x0Fu) << 12) |
                 (static_cast<char32_t>(byte(1) & 0x3Fu) << 6) |
                 static_cast<char32_t>(byte(2) & 0x3Fu);
        return 3;
    }
    if (lead >= 0xF0u && lead <= 0xF4u) {
        if (left < 4 || !isCont(1) || !isCont(2) || !isCont(3)) return 0;
        if (lead == 0xF0u && byte(1) < 0x90u) return 0;
        if (lead == 0xF4u && byte(1) > 0x8Fu) return 0;
        out_cp = (static_cast<char32_t>(lead & 0x07u) << 18) |
                 (static_cast<char32_t>(byte(1) & 0x3Fu) << 12) |
                 (static_cast<char32_t>(byte(2) & 0x3Fu) << 6) |
                 static_cast<char32_t>(byte(3) & 0x3Fu);
        return 4;
    }
    return 0;
}

// Unicode BiDi ridici znaky, ktere umoznuji podvrzeni pripony souboru (napr. RLO U+202E).
bool isBidiControl(char32_t cp) noexcept {
    return cp == 0x061Cu || cp == 0x200Eu || cp == 0x200Fu ||
           (cp >= 0x202Au && cp <= 0x202Eu) ||
           (cp >= 0x2066u && cp <= 0x2069u);
}

bool isForbiddenAsciiChar(char32_t cp) noexcept {
    if (cp < 0x20u || cp == 0x7Fu) return true;
    switch (cp) {
        case '<': case '>': case ':': case '"':
        case '/': case '\\': case '|': case '?': case '*':
            return true;
        default:
            return false;
    }
}

void trimDotsAndSpaces(std::string& text) {
    size_t start = 0;
    while (start < text.size() && (text[start] == '.' || text[start] == ' ')) ++start;
    size_t end = text.size();
    while (end > start && (text[end - 1] == '.' || text[end - 1] == ' ')) --end;
    if (start > 0 || end < text.size()) {
        text = text.substr(start, end - start);
    }
}

bool isWindowsReservedName(std::string_view name) noexcept {
    // Windows posuzuje jmeno pred prvni teckou a bez koncovych mezer (napr. "CON .txt", "nul.foo.bar").
    const size_t dot = name.find('.');
    std::string_view stem = dot == std::string_view::npos ? name : name.substr(0, dot);
    while (!stem.empty() && stem.back() == ' ') stem.remove_suffix(1);
    if (stem.size() < 3 || stem.size() > 4) return false;

    char upper[4] = {};
    for (size_t i = 0; i < stem.size(); ++i) {
        const unsigned char ch = static_cast<unsigned char>(stem[i]);
        if (ch >= 0x80u) return false;
        upper[i] = static_cast<char>(std::toupper(ch));
    }
    const std::string_view u(upper, stem.size());
    if (u == "CON" || u == "PRN" || u == "AUX" || u == "NUL") return true;
    if (u.size() == 4 && (u.substr(0, 3) == "COM" || u.substr(0, 3) == "LPT")) {
        return u[3] >= '1' && u[3] <= '9';
    }
    return false;
}

std::string sanitizeCore(std::string_view raw) {
    // Vzit jen posledni segment cesty za '/' nebo '\'.
    const size_t last_sep = raw.find_last_of("/\\");
    const std::string_view base = (last_sep == std::string_view::npos) ? raw : raw.substr(last_sep + 1);

    std::string cleaned;
    cleaned.reserve(base.size());
    size_t pos = 0;
    while (pos < base.size()) {
        char32_t cp = 0;
        const size_t step = decodeUtf8Char(base, pos, cp);
        if (step == 0) {
            cleaned.push_back('_');
            ++pos;
            continue;
        }
        if (isBidiControl(cp)) {
            pos += step;
            continue;
        }
        if (isForbiddenAsciiChar(cp) || (cp >= 0x80u && cp <= 0x9Fu)) {
            cleaned.push_back('_');
        } else {
            cleaned.append(base.data() + pos, step);
        }
        pos += step;
    }

    trimDotsAndSpaces(cleaned);

    // Zlikvidovat vsechny vnitrni sekvence ".." (napr. "a..b" -> "a_b").
    size_t dd = 0;
    while ((dd = cleaned.find("..")) != std::string::npos) {
        size_t run_end = dd + 2;
        while (run_end < cleaned.size() && cleaned[run_end] == '.') ++run_end;
        cleaned.replace(dd, run_end - dd, 1, '_');
    }

    trimDotsAndSpaces(cleaned);
    return cleaned;
}

std::string truncateToMaxBytes(std::string name, size_t max_bytes) {
    if (name.size() <= max_bytes) return name;

    // Pokus o zachovani kratke pripony (napr. ".png", ".tar.gz" posledni tecka <= 16 B).
    const size_t last_dot = name.rfind('.');
    if (last_dot != std::string::npos && last_dot > 0) {
        const size_t ext_len = name.size() - last_dot;
        if (ext_len >= 2 && ext_len <= kMaxPreservedExtensionBytes && ext_len < max_bytes) {
            const std::string ext = name.substr(last_dot);
            const size_t stem_budget = max_bytes - ext_len;
            const std::string_view stem_view(name.data(), last_dot);
            std::string stem = std::string(stem_view.substr(0, utf8TruncateBytes(stem_view, stem_budget)));
            trimDotsAndSpaces(stem);
            if (!stem.empty()) {
                return stem + ext;
            }
        }
    }

    name.resize(utf8TruncateBytes(name, max_bytes));
    trimDotsAndSpaces(name);
    return name;
}

}  // namespace

std::string sanitizeFilename(std::string_view raw, SafeFilenameOptions options) {
    const size_t max_bytes = options.max_bytes == 0 ? kDefaultMaxFilenameBytes : options.max_bytes;

    std::string result = sanitizeCore(raw);
    if (result.empty()) {
        result = sanitizeCore(options.fallback);
    }
    if (result.empty()) {
        result = "file";
    }

    if (isWindowsReservedName(result)) {
        result.insert(result.begin(), '_');
    }

    result = truncateToMaxBytes(std::move(result), max_bytes);

    if (result.empty()) {
        result = truncateToMaxBytes(sanitizeCore(options.fallback), max_bytes);
    }
    if (result.empty()) {
        result = std::string("file").substr(0, std::min<size_t>(4, max_bytes));
    }
    if (isWindowsReservedName(result)) {
        if (result.size() < max_bytes) {
            result.insert(result.begin(), '_');
        } else {
            result = "_" + result.substr(0, utf8TruncateBytes(result, max_bytes > 1 ? max_bytes - 1 : 0));
            trimDotsAndSpaces(result);
            if (result.empty()) result = "_";
        }
    }

    return result;
}

}  // namespace ithaca::util
