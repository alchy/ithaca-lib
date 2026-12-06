// @component view
// @purpose   Formatovani textu pro widgety (format ve stylu printf do std::string).
// @depends   -
// @thread    any
//
// Widgety Ui a Canvas berou hotovy text (const char*), ne formatovaci retezec s argumenty. Cisla si
// stranka zformatuje touto funkci (drive ImGui::Text("%d", n) a ctl::fmt).
#pragma once

#include <cstdarg>
#include <cstdio>
#include <string>

namespace ithaca::view {

#if defined(__GNUC__) || defined(__clang__)
#define ITHACA_VIEW_PRINTF(format_index, first_arg) __attribute__((format(printf, format_index, first_arg)))
#else
#define ITHACA_VIEW_PRINTF(format_index, first_arg)
#endif

// Zformatuje text jako printf a vrati ho jako std::string: ui.text(format("%d voices", n).c_str()).
// Vlakno: libovolne mimo RT (alokuje). Chyba: pri chybe formatovani vraci prazdny retezec.
inline std::string format(const char* fmt, ...) ITHACA_VIEW_PRINTF(1, 2);

// Odebere z konce textu PRAVE JEDEN znak UTF-8 (i vicebajtovy) - pro zkracovani textu do sirky.
// Vlakno: libovolne. Chybu nehlasi (prazdny text zustane prazdny).
inline void utf8DropLast(std::string& text) {
    // Pokracovaci bajty znaku maji tvar 10xxxxxx; za nimi je uvodni bajt (nebo znak ASCII).
    while (!text.empty() && (static_cast<unsigned char>(text.back()) & 0xC0) == 0x80) text.pop_back();
    if (!text.empty()) text.pop_back();
}

// Zkrati text tak, aby se s tremi teckami vesel do `max_width`. Sirku meri `measure(const char*)`.
// Text, ktery se vejde, vrati beze zmeny. Vlakno: libovolne mimo RT. Chybu nehlasi.
template <class Measure>
inline std::string fitText(const char* text, float max_width, Measure measure) {
    if (!text) return {};
    if (measure(text) <= max_width) return text;
    std::string shortened = text;
    while (!shortened.empty() && measure((shortened + "...").c_str()) > max_width) utf8DropLast(shortened);
    return shortened + "...";
}

// Definice funkce format (popis u deklarace vyse). Vlakno: libovolne mimo RT.
inline std::string format(const char* fmt, ...) {
    if (!fmt) return {};
    char local[256];   // (ne "small": na Windows je to makro z rpcndr.h)
    va_list args;
    va_start(args, fmt);
    va_list copy;
    va_copy(copy, args);
    const int length = std::vsnprintf(local, sizeof local, fmt, args);
    va_end(args);
    std::string out;
    if (length < 0) {
        // chyba formatovani: prazdny text
    } else if (static_cast<size_t>(length) < sizeof local) {
        out.assign(local, static_cast<size_t>(length));
    } else {
        out.resize(static_cast<size_t>(length));
        std::vsnprintf(out.data(), static_cast<size_t>(length) + 1, fmt, copy);
    }
    va_end(copy);
    return out;
}

}  // namespace ithaca::view
