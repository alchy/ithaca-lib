// @component util
// @purpose   Implementace RFC 3629 UTF-8 validace/kraceni a deterministicke NFC normalizace bez ICU s bezpecnym nulovanim docasnych bufferu.
// @depends   -
// @thread    any
#include <ithaca/util/utf8.h>

#include "utf8_nfc_tables.h"

#include <algorithm>
#include <cstring>
#include <vector>

namespace ithaca::util {

namespace {

void wipeBytes(void* data, size_t size) noexcept {
    if (data == nullptr || size == 0) return;
    volatile uint8_t* ptr = static_cast<volatile uint8_t*>(data);
    for (size_t i = 0; i < size; ++i) ptr[i] = 0;
}

class ScopedCodepointWipe {
public:
    explicit ScopedCodepointWipe(std::vector<char32_t>& vec) noexcept : vec_(vec) {}
    ~ScopedCodepointWipe() {
        if (!vec_.empty()) {
            volatile char32_t* ptr = vec_.data();
            for (size_t i = 0; i < vec_.size(); ++i) ptr[i] = 0;
        }
    }
    ScopedCodepointWipe(const ScopedCodepointWipe&) = delete;
    ScopedCodepointWipe& operator=(const ScopedCodepointWipe&) = delete;

private:
    std::vector<char32_t>& vec_;
};

// Delka platneho znaku UTF-8 podle RFC 3629 na `position` (0 = vadny bajt) a volitelne jeho codepoint.
size_t decodeUtf8At(std::string_view text, size_t position, char32_t* out_cp = nullptr) noexcept {
    if (position >= text.size()) return 0;
    const auto byte = [&](size_t offset) -> uint8_t { return static_cast<uint8_t>(text[position + offset]); };
    const auto isCont = [&](size_t offset) -> bool { return (byte(offset) & 0xC0u) == 0x80u; };
    const size_t left = text.size() - position;
    const uint8_t lead = byte(0);

    if (lead < 0x80u) {
        if (out_cp != nullptr) *out_cp = static_cast<char32_t>(lead);
        return 1;
    }
    if (lead >= 0xC2u && lead <= 0xDFu) {
        if (left < 2 || !isCont(1)) return 0;
        if (out_cp != nullptr) {
            *out_cp = (static_cast<char32_t>(lead & 0x1Fu) << 6) | static_cast<char32_t>(byte(1) & 0x3Fu);
        }
        return 2;
    }
    if (lead >= 0xE0u && lead <= 0xEFu) {
        if (left < 3 || !isCont(1) || !isCont(2)) return 0;
        if (lead == 0xE0u && byte(1) < 0xA0u) return 0;   // overlong
        if (lead == 0xEDu && byte(1) > 0x9Fu) return 0;   // surrogates U+D800..U+DFFF
        if (out_cp != nullptr) {
            *out_cp = (static_cast<char32_t>(lead & 0x0Fu) << 12) |
                      (static_cast<char32_t>(byte(1) & 0x3Fu) << 6) |
                      static_cast<char32_t>(byte(2) & 0x3Fu);
        }
        return 3;
    }
    if (lead >= 0xF0u && lead <= 0xF4u) {
        if (left < 4 || !isCont(1) || !isCont(2) || !isCont(3)) return 0;
        if (lead == 0xF0u && byte(1) < 0x90u) return 0;   // overlong
        if (lead == 0xF4u && byte(1) > 0x8Fu) return 0;   // > U+10FFFF
        if (out_cp != nullptr) {
            *out_cp = (static_cast<char32_t>(lead & 0x07u) << 18) |
                      (static_cast<char32_t>(byte(1) & 0x3Fu) << 12) |
                      (static_cast<char32_t>(byte(2) & 0x3Fu) << 6) |
                      static_cast<char32_t>(byte(3) & 0x3Fu);
        }
        return 4;
    }
    return 0;
}

size_t utf8EncodedLengthOf(char32_t cp) noexcept {
    if (cp < 0x80u) return 1;
    if (cp < 0x800u) return 2;
    if (cp < 0x10000u) return 3;
    return 4;
}

size_t encodeUtf8One(char32_t cp, uint8_t* out) noexcept {
    if (cp < 0x80u) {
        out[0] = static_cast<uint8_t>(cp);
        return 1;
    }
    if (cp < 0x800u) {
        out[0] = static_cast<uint8_t>(0xC0u | (cp >> 6));
        out[1] = static_cast<uint8_t>(0x80u | (cp & 0x3Fu));
        return 2;
    }
    if (cp < 0x10000u) {
        out[0] = static_cast<uint8_t>(0xE0u | (cp >> 12));
        out[1] = static_cast<uint8_t>(0x80u | ((cp >> 6) & 0x3Fu));
        out[2] = static_cast<uint8_t>(0x80u | (cp & 0x3Fu));
        return 3;
    }
    out[0] = static_cast<uint8_t>(0xF0u | (cp >> 18));
    out[1] = static_cast<uint8_t>(0x80u | ((cp >> 12) & 0x3Fu));
    out[2] = static_cast<uint8_t>(0x80u | ((cp >> 6) & 0x3Fu));
    out[3] = static_cast<uint8_t>(0x80u | (cp & 0x3Fu));
    return 4;
}

// ---- Hangul konstanty (Unicode Standard, kap. 3.12) ----
constexpr char32_t kHangulSBase  = 0xAC00;
constexpr char32_t kHangulLBase  = 0x1100;
constexpr char32_t kHangulVBase  = 0x1161;
constexpr char32_t kHangulTBase  = 0x11A7;
constexpr uint32_t kHangulLCount = 19;
constexpr uint32_t kHangulVCount = 21;
constexpr uint32_t kHangulTCount = 28;
constexpr uint32_t kHangulNCount = kHangulVCount * kHangulTCount;   // 588
constexpr uint32_t kHangulSCount = kHangulLCount * kHangulNCount;   // 11172

uint8_t combiningClass(char32_t cp) noexcept {
    if (cp >= 0x0300u && cp <= 0x036Fu) {
        return detail::kCombiningClass0300[static_cast<size_t>(cp - 0x0300u)];
    }
    if (cp == 0x3099u || cp == 0x309Au) return 8;
    return 0;
}

void decomposeRecursive(char32_t cp, std::vector<char32_t>& out, int depth = 0) {
    if (depth >= 8) {
        out.push_back(cp);
        return;
    }
    if (cp >= kHangulSBase && cp < kHangulSBase + kHangulSCount) {
        const uint32_t s_index = static_cast<uint32_t>(cp - kHangulSBase);
        const char32_t l = kHangulLBase + s_index / kHangulNCount;
        const char32_t v = kHangulVBase + (s_index % kHangulNCount) / kHangulTCount;
        const uint32_t t_index = s_index % kHangulTCount;
        out.push_back(l);
        out.push_back(v);
        if (t_index != 0) out.push_back(kHangulTBase + t_index);
        return;
    }
    if (cp <= 0xFFFFu) {
        const uint16_t key = static_cast<uint16_t>(cp);
        const auto& tbl = detail::kCanonicalDecomp;
        const auto it = std::lower_bound(tbl.begin(), tbl.end(), key,
                                         [](const detail::CanonicalPair& entry, uint16_t target) {
                                             return entry.composite < target;
                                         });
        if (it != tbl.end() && it->composite == key) {
            decomposeRecursive(static_cast<char32_t>(it->first), out, depth + 1);
            if (it->second != 0) {
                decomposeRecursive(static_cast<char32_t>(it->second), out, depth + 1);
            }
            return;
        }
    }
    out.push_back(cp);
}

bool tryComposePair(char32_t first, char32_t second, char32_t& out) noexcept {
    // Hangul L + V -> LV
    if (first >= kHangulLBase && first < kHangulLBase + kHangulLCount &&
        second >= kHangulVBase && second < kHangulVBase + kHangulVCount) {
        const uint32_t l_index = static_cast<uint32_t>(first - kHangulLBase);
        const uint32_t v_index = static_cast<uint32_t>(second - kHangulVBase);
        out = kHangulSBase + (l_index * kHangulVCount + v_index) * kHangulTCount;
        return true;
    }
    // Hangul LV + T -> LVT
    if (first >= kHangulSBase && first < kHangulSBase + kHangulSCount &&
        ((first - kHangulSBase) % kHangulTCount) == 0 &&
        second > kHangulTBase && second < kHangulTBase + kHangulTCount) {
        out = first + (second - kHangulTBase);
        return true;
    }
    if (first <= 0xFFFFu && second <= 0xFFFFu) {
        const uint16_t f16 = static_cast<uint16_t>(first);
        const uint16_t s16 = static_cast<uint16_t>(second);
        const auto& tbl = detail::kCanonicalComp;
        const auto it = std::lower_bound(tbl.begin(), tbl.end(), std::pair<uint16_t, uint16_t>{f16, s16},
                                         [](const detail::CanonicalPair& entry, const std::pair<uint16_t, uint16_t>& target) {
                                             return entry.first < target.first ||
                                                    (entry.first == target.first && entry.second < target.second);
                                         });
        if (it != tbl.end() && it->first == f16 && it->second == s16) {
            out = static_cast<char32_t>(it->composite);
            return true;
        }
    }
    return false;
}

// Provede NFD -> canonical ordering -> NFC do `out` a vrati pocet platnych codepointu (zbytek `out`
// zustane alokovany az do znici ScopedCodepointWipe, aby se vsechny docasne prvky vynulovaly).
Result<size_t> computeNfcCodepoints(std::string_view input, std::vector<char32_t>& buf) {
    buf.clear();
    buf.reserve(input.size());

    size_t pos = 0;
    while (pos < input.size()) {
        char32_t cp = 0;
        const size_t step = decodeUtf8At(input, pos, &cp);
        if (step == 0) {
            return makeError(ErrorCode::Format, "utf8: invalid UTF-8 byte sequence");
        }
        decomposeRecursive(cp, buf);
        pos += step;
    }

    // Canonical Ordering (stabilni insertion sort v ramci sekvenci znaku s CCC > 0).
    for (size_t i = 0; i < buf.size(); ++i) {
        const uint8_t ccc = combiningClass(buf[i]);
        if (ccc == 0) continue;
        size_t j = i;
        const char32_t current = buf[i];
        while (j > 0) {
            const uint8_t prev_ccc = combiningClass(buf[j - 1]);
            if (prev_ccc == 0 || prev_ccc <= ccc) break;
            buf[j] = buf[j - 1];
            --j;
        }
        buf[j] = current;
    }

    // Canonical Composition (UAX #15) in-place.
    constexpr size_t kNoStarter = static_cast<size_t>(-1);
    size_t starter_idx = kNoStarter;
    int last_ccc = -1;
    size_t write_idx = 0;

    for (size_t read_idx = 0; read_idx < buf.size(); ++read_idx) {
        const char32_t ch = buf[read_idx];
        const int ccc = static_cast<int>(combiningClass(ch));
        char32_t composed = 0;
        if (starter_idx != kNoStarter && (last_ccc == -1 || last_ccc < ccc) &&
            tryComposePair(buf[starter_idx], ch, composed)) {
            buf[starter_idx] = composed;
            continue;
        }
        if (ccc == 0) {
            starter_idx = write_idx;
            last_ccc = -1;
        } else {
            last_ccc = ccc;
        }
        buf[write_idx++] = ch;
    }

    return write_idx;
}

}  // namespace

bool isValidUtf8(std::string_view text) noexcept {
    size_t position = 0;
    while (position < text.size()) {
        const size_t step = decodeUtf8At(text, position);
        if (step == 0) return false;
        position += step;
    }
    return true;
}

size_t utf8PrefixSize(std::string_view text, size_t max_code_points) noexcept {
    size_t position = 0;
    size_t count = 0;
    while (position < text.size() && count < max_code_points) {
        const size_t step = decodeUtf8At(text, position);
        if (step == 0) break;
        position += step;
        ++count;
    }
    return position;
}

size_t utf8TruncateBytes(std::string_view text, size_t max_bytes) noexcept {
    size_t position = 0;
    while (position < text.size()) {
        const size_t step = decodeUtf8At(text, position);
        if (step == 0 || position + step > max_bytes) break;
        position += step;
    }
    return position;
}

Result<size_t> utf8CodepointCount(std::string_view text) noexcept {
    size_t position = 0;
    size_t count = 0;
    while (position < text.size()) {
        const size_t step = decodeUtf8At(text, position);
        if (step == 0) return makeError(ErrorCode::Format, "utf8: invalid UTF-8 byte sequence");
        position += step;
        ++count;
    }
    return count;
}

Result<size_t> utf8NfcEncodedSize(std::string_view input) {
    std::vector<char32_t> buf;
    ScopedCodepointWipe guard(buf);
    const Result<size_t> count = computeNfcCodepoints(input, buf);
    if (!count.ok()) return count.error();
    size_t total = 0;
    for (size_t i = 0; i < count.value(); ++i) {
        total += utf8EncodedLengthOf(buf[i]);
    }
    return total;
}

Result<size_t> normalizeUtf8NfcInto(std::string_view input, std::span<uint8_t> output) {
    std::vector<char32_t> buf;
    ScopedCodepointWipe guard(buf);
    const Result<size_t> count = computeNfcCodepoints(input, buf);
    if (!count.ok()) {
        wipeBytes(output.data(), output.size());
        return count.error();
    }
    size_t total = 0;
    for (size_t i = 0; i < count.value(); ++i) {
        total += utf8EncodedLengthOf(buf[i]);
    }
    if (output.size() < total) {
        wipeBytes(output.data(), output.size());
        return makeError(ErrorCode::InvalidArgument, "normalizeUtf8NfcInto: output buffer is too small");
    }
    size_t written = 0;
    for (size_t i = 0; i < count.value(); ++i) {
        written += encodeUtf8One(buf[i], output.data() + written);
    }
    return written;
}

Result<std::string> normalizeUtf8Nfc(std::string_view input) {
    std::vector<char32_t> buf;
    ScopedCodepointWipe guard(buf);
    const Result<size_t> count = computeNfcCodepoints(input, buf);
    if (!count.ok()) return count.error();
    size_t total = 0;
    for (size_t i = 0; i < count.value(); ++i) {
        total += utf8EncodedLengthOf(buf[i]);
    }
    std::string out(total, '\0');
    size_t written = 0;
    auto* dest = reinterpret_cast<uint8_t*>(out.data());
    for (size_t i = 0; i < count.value(); ++i) {
        written += encodeUtf8One(buf[i], dest + written);
    }
    return out;
}

}  // namespace ithaca::util
