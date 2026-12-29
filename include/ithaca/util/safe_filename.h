// @component util
// @purpose   Bezpecna sanitizace nazvu souboru pro macOS, Linux i Windows (ochrana proti path traversal, rezervam Windows i Unicode BiDi RLO) bez I/O.
// @depends   -
// @thread    any
#pragma once

#include <cstddef>
#include <string>
#include <string_view>

namespace ithaca::util {

struct SafeFilenameOptions {
    size_t           max_bytes = 128;      // 0 -> vychozi 128
    std::string_view fallback  = "file";   // pouzito kdyz po sanitizaci nic nezbyde
};

// Bezpecna sanitizace nazvu souboru pro macOS, Linux i Windows (cista prace s textem, 0 I/O):
//   - odstrani cestu (vse pred poslednim '/' nebo '\') a sekvence "..",
//   - odstrani ridici znaky obousmerneho textu Unicode BiDi (U+061C, U+200E, U+200F,
//     U+202A..U+202E vcetne RLO, U+2066..U+2069), aby nebylo mozne podvrhnout priponu,
//   - nahradi ridici znaky (< 0x20, 0x7F, C1 U+0080..U+009F), neplatne bajty UTF-8 a zakazane
//     znaky Windows (<>:"/\|?*) podtrzitkem '_',
//   - odstrani uvodni a koncove tecky a mezery,
//   - ochrani rezervovana jmena Windows (CON, PRN, AUX, NUL, COM1-9, LPT1-9, vcetne "CON .txt")
//     predponou '_',
//   - zkrati na hranici platneho UTF-8 znaku nejvyse na `max_bytes` bajtu (zachovava priponu pokud mozno),
//   - pri prazdnem vysledku vrati sanitizovany `fallback` (prazdny fallback -> "file").
// Vlakno: libovolne mimo RT (alokuje). Chybu nehlasi.
std::string sanitizeFilename(std::string_view raw, SafeFilenameOptions options = {});

}  // namespace ithaca::util
