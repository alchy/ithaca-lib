// @component core
// @purpose   Hlavickovi pomocnici pro vlastni C ABI knihovny (nulovani pameti, hex, limit hloubky JSON, bez-vyjimkovy trampolin) bez zavislosti na tretich stranach ani na nlohmann/json.
// @depends   -
// @thread    any
//
// Doplnuje <ithaca/core/c_buffer.h> pro izolovane C ABI moduly a enklavy, ktere nezavisi na
// protokolu ap ani na ithaca::crypto. Zadny nlohmann/json ani jine treti strany.
#pragma once

#include <ithaca/core/c_buffer.h>
#include <ithaca/core/result.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <span>
#include <string>
#include <string_view>

namespace ithaca::core {

// Bezpecne nulovani pameti (volatile smycka, kterou prekladac nesmi odstranit).
// Bez zavislosti na ithaca::crypto; NULL a size == 0 jsou povolene. Vlakno: libovolne, RT-SAFE.
inline void wipeMemory(void* data, size_t size) noexcept {
    if (data == nullptr || size == 0) return;
    volatile uint8_t* bytes = static_cast<volatile uint8_t*>(data);
    for (size_t i = 0; i < size; ++i) bytes[i] = 0;
}

// Bezpecne vynuluje obsah std::string a pote jej vyprazdni. Vlakno: libovolne, RT-SAFE.
inline void wipeString(std::string& text) noexcept {
    if (!text.empty()) {
        wipeMemory(text.data(), text.size());
    }
    text.clear();
}

// Pripoji hex zapis bajtu malymi pismeny na konec `out`. Vlakno: libovolne mimo RT.
inline void appendHexLower(std::string& out, std::span<const uint8_t> bytes) {
    static constexpr char kDigits[] = "0123456789abcdef";
    out.reserve(out.size() + bytes.size() * 2);
    for (const uint8_t byte : bytes) {
        out.push_back(kDigits[(byte >> 4) & 0x0Fu]);
        out.push_back(kDigits[byte & 0x0Fu]);
    }
}

// Vrati hex zapis bajtu malymi pismeny. Vlakno: libovolne mimo RT.
inline std::string toHexLower(std::span<const uint8_t> bytes) {
    std::string out;
    appendHexLower(out, bytes);
    return out;
}

// Hodnota jednoho hex znaku (0..15; prijima 0-9, a-f, A-F), nebo -1 pro jiny znak.
// Vlakno: libovolne, RT-SAFE.
inline int hexNibble(char c) noexcept {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

// Parsuje presne 2*N hex znaku do pole pevne delky N. Pri chybe `out` vynuluje a vrati false.
// Vlakno: libovolne, RT-SAFE.
template <size_t N>
inline bool parseHexFixed(std::string_view hex, std::array<uint8_t, N>& out) noexcept {
    if (hex.size() != N * 2) {
        wipeMemory(out.data(), out.size());
        return false;
    }
    for (size_t i = 0; i < N; ++i) {
        const int hi = hexNibble(hex[i * 2]);
        const int lo = hexNibble(hex[i * 2 + 1]);
        if (hi < 0 || lo < 0) {
            wipeMemory(out.data(), out.size());
            return false;
        }
        out[i] = static_cast<uint8_t>((hi << 4) | lo);
    }
    return true;
}

// Ochrana proti DoS prilis hlubokym JSON jeste pred predanim parseru (ignoruje '{' a '[' uvnitr
// retezcu v uvozovkach s ohledem na escapovani '\\').
// Chyba: Format (hloubka prekrocila max_depth). Vlakno: libovolne, RT-SAFE (bez alokace pri uspechu).
inline Status checkJsonDepthLimit(std::string_view raw, size_t max_depth = 32) {
    size_t depth = 0;
    bool in_string = false;
    bool escaped = false;
    for (const char ch : raw) {
        if (in_string) {
            if (escaped) {
                escaped = false;
            } else if (ch == '\\') {
                escaped = true;
            } else if (ch == '"') {
                in_string = false;
            }
            continue;
        }
        if (ch == '"') {
            in_string = true;
        } else if (ch == '{' || ch == '[') {
            ++depth;
            if (depth > max_depth) {
                return makeError(ErrorCode::Format, "JSON nesting depth limit exceeded");
            }
        } else if (ch == '}' || ch == ']') {
            if (depth > 0) --depth;
        }
    }
    return okStatus();
}

// Bez-vyjimkovy trampolin pro C ABI funkce:
//   - zavola `body()`, ktere vraci ithaca::Status,
//   - pri uspechu zavola `on_success()` a vrati AP_OK,
//   - pri chybe zavola `on_error(code, message)` (napr. zapis do thread-local chyby) a vrati cResultCode(code),
//   - zachyti jakoukoli C++ vyjimku (i z alokace nebo std::exception) a vrati AP_INTERNAL.
// Vlakno: libovolne. Nikdy nevyhazuje vyjimku pres C hranici.
template <typename Body, typename OnSuccess, typename OnError>
int32_t guardedCAbiCall(Body&& body, OnSuccess&& on_success, OnError&& on_error) noexcept {
    try {
        const Status status = body();
        if (status.ok()) {
            on_success();
            return AP_OK;
        }
        on_error(status.code, std::string_view(status.message));
        return cResultCode(status.code);
    } catch (const std::exception& error) {
        try {
            const std::string detail = std::string("unexpected exception: ") + error.what();
            on_error(ErrorCode::Internal, std::string_view(detail));
        } catch (...) {
        }
        return AP_INTERNAL;
    } catch (...) {
        try {
            on_error(ErrorCode::Internal, std::string_view("unexpected unknown exception"));
        } catch (...) {
        }
        return AP_INTERNAL;
    }
}

// Zkracena varianta bez `on_success` (pro funkce, ktere uspesny stav nepotrebuji oznamovat zvlast).
template <typename Body, typename OnError>
int32_t guardedCAbiCall(Body&& body, OnError&& on_error) noexcept {
    return guardedCAbiCall(std::forward<Body>(body), []() noexcept {}, std::forward<OnError>(on_error));
}

}  // namespace ithaca::core
