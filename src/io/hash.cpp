// @component io
// @purpose   Otisk CRC-32 bloku a souboru, kanonicky zapis cisla a kanonicky text JSON.
// @depends   util
// @thread    worker
#include <ithaca/io/hash.h>

#include <ithaca/util/crc32.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>

namespace ithaca::io {

namespace {

// Velikost bloku pri pocitani otisku souboru.
constexpr size_t kChunkBytes = 1024 * 1024;

// Rozlozeni cislic jako ma nlohmann/json: bez exponentu pro desitkovy rad -4 az 15.
constexpr int kMinExponent = -4;
constexpr int kMaxExponent = 15;

// Zapis kladneho konecneho cisla na `precision` platnych cislic: cislice bez desetinneho
// oddelovace a desitkovy exponent prvni cislice. Oddelovac se preskakuje, at je jakykoli
// (snprintf se ridi jazykem systemu - cesky "1,8").
void scientificDigits(double value, int precision, std::string& digits, int& exponent) {
    char text[64];
    std::snprintf(text, sizeof text, "%.*e", precision - 1, value);
    digits.clear();
    size_t i = 0;
    for (; text[i] != '\0' && text[i] != 'e' && text[i] != 'E'; ++i) {
        if (text[i] >= '0' && text[i] <= '9') digits += text[i];
    }
    exponent = text[i] == '\0' ? 0 : std::atoi(text + i + 1);
}

// Precte zapis "d.ddde<exp>" zpet na cislo. Pres rozbor JSON, ktery nezavisi na jazyku systemu.
double parseScientific(const std::string& digits, int exponent) {
    std::string text = digits.substr(0, 1);
    if (digits.size() > 1) text += "." + digits.substr(1);
    text += "e" + std::to_string(exponent);
    const Json parsed = Json::parse(text, nullptr, false);
    return parsed.is_number() ? parsed.get<double>() : std::nan("");
}

// Retezec jako literal JSON. Neplatne UTF-8 se nahradi znakem U+FFFD (stejne jako dumpJson).
std::string quoted(const std::string& text) {
    return Json(text).dump(-1, ' ', false, Json::error_handler_t::replace);
}

void appendNewline(std::string& out, int indent, int level) {
    if (indent < 0) return;
    out += '\n';
    out.append(static_cast<size_t>(indent) * static_cast<size_t>(level), ' ');
}

void appendCanonical(std::string& out, const Json& json, int indent, int level) {
    switch (json.type()) {
        case Json::value_t::null:            out += "null"; return;
        case Json::value_t::boolean:         out += json.get<bool>() ? "true" : "false"; return;
        case Json::value_t::number_integer:  out += std::to_string(json.get<int64_t>()); return;
        case Json::value_t::number_unsigned: out += std::to_string(json.get<uint64_t>()); return;
        case Json::value_t::number_float:    out += canonicalNumber(json.get<double>()); return;
        case Json::value_t::string:          out += quoted(json.get_ref<const std::string&>()); return;
        case Json::value_t::array: {
            if (json.empty()) {
                out += "[]";
                return;
            }
            out += '[';
            bool first = true;
            for (const Json& item : json) {
                if (!first) out += ',';
                first = false;
                appendNewline(out, indent, level + 1);
                appendCanonical(out, item, indent, level + 1);
            }
            appendNewline(out, indent, level);
            out += ']';
            return;
        }
        case Json::value_t::object: {
            if (json.empty()) {
                out += "{}";
                return;
            }
            // io::Json drzi klice serazene podle bajtu (std::map<std::string>) - to je kanonicke poradi.
            out += '{';
            bool first = true;
            for (auto it = json.begin(); it != json.end(); ++it) {
                if (!first) out += ',';
                first = false;
                appendNewline(out, indent, level + 1);
                out += quoted(it.key());
                out += indent < 0 ? ":" : ": ";
                appendCanonical(out, it.value(), indent, level + 1);
            }
            appendNewline(out, indent, level);
            out += '}';
            return;
        }
        default:
            // Binarni blok (a "discarded") do textu nepatri; vypise se jako u dumpJson.
            out += dumpJson(json, -1);
            return;
    }
}

}  // namespace

std::string hashHex(uint32_t crc) {
    char text[9];
    std::snprintf(text, sizeof text, "%08x", static_cast<unsigned>(crc));
    return text;
}

std::string hashBytes(const void* data, size_t size) { return hashHex(util::crc32(data, size)); }

bool crcOfHandle(const IFileHandle& handle, uint32_t& out) {
    std::vector<uint8_t> chunk(static_cast<size_t>(std::min<uint64_t>(kChunkBytes, handle.size())));
    uint32_t crc = 0;
    uint64_t offset = 0;
    while (offset < handle.size()) {
        const size_t take = static_cast<size_t>(std::min<uint64_t>(chunk.size(), handle.size() - offset));
        if (!handle.readAt(offset, chunk.data(), take)) return false;
        crc = util::crc32Update(crc, chunk.data(), take);
        offset += take;
    }
    out = crc;
    return true;
}

Result<std::string> hashFile(Vfs& vfs, const std::string& path) {
    std::string why;
    const std::shared_ptr<IFileHandle> handle = vfs.openRead(path, &why);
    if (!handle) return makeError(ErrorCode::NotFound, why.empty() ? "cannot open " + path : why);
    uint32_t crc = 0;
    if (!crcOfHandle(*handle, crc)) return makeError(ErrorCode::Io, "cannot read " + path);
    return hashHex(crc);
}

std::string canonicalNumber(double value) {
    if (!std::isfinite(value)) return "null";
    const bool negative = std::signbit(value);
    const double magnitude = negative ? -value : value;
    const std::string sign = negative ? "-" : "";
    if (magnitude == 0.0) return sign + "0.0";

    // Nejmensi pocet cislic, ktery se precte zpet na stejnou hodnotu (17 staci vzdy).
    std::string digits;
    int exponent = 0;
    for (int precision = 1; precision <= 17; ++precision) {
        scientificDigits(magnitude, precision, digits, exponent);
        if (parseScientific(digits, exponent) == magnitude) break;
    }

    const int count = static_cast<int>(digits.size());   // pocet cislic
    const int point = exponent + 1;                      // pozice desetinne tecky od zacatku cislic
    if (count <= point && point <= kMaxExponent) {
        // 1500.0
        return sign + digits + std::string(static_cast<size_t>(point - count), '0') + ".0";
    }
    if (0 < point && point <= kMaxExponent) {
        // 12.5
        return sign + digits.substr(0, static_cast<size_t>(point)) + "." + digits.substr(static_cast<size_t>(point));
    }
    if (kMinExponent < point && point <= 0) {
        // 0.00125
        return sign + "0." + std::string(static_cast<size_t>(-point), '0') + digits;
    }
    // 1.25e+20, 1e-05: exponent se znamenkem a aspon dvema cislicemi.
    std::string out = sign + digits.substr(0, 1);
    if (count > 1) out += "." + digits.substr(1);
    const int shown = exponent < 0 ? -exponent : exponent;
    out += exponent < 0 ? "e-" : "e+";
    if (shown < 10) out += '0';
    return out + std::to_string(shown);
}

std::string canonicalJson(const Json& json, int indent) {
    std::string out;
    appendCanonical(out, json, indent, 0);
    return out;
}

std::string hashJson(const Json& json) { return hashText(canonicalJson(json)); }

}  // namespace ithaca::io
