// @component testkit
// @purpose   Pomocnici textoveho prepisu: pevne metriky pisma a jednotny zapis cisel, obdelniku, barev a textu.
// @depends   view
// @thread    any
//
// Prepis volani (RecordingUi, ProbeCanvas) musi byt DETERMINISTICKY: nezavisi na skutecnem pismu,
// na case ani na adresach v pameti. Proto zde jsou pevne "falesne" metriky pisma a jeden zpusob
// zapisu cisel (nejvys 2 desetinna mista, bez koncovych nul).
#pragma once

#include <ithaca/view/geometry.h>
#include <ithaca/view/style.h>

#include <cmath>
#include <cstdio>
#include <string>

namespace ithaca::testkit {

// Jmeno role barvy ("TextDim"). Vlakno: libovolne. Chybu nehlasi (neznama role = "?").
inline const char* inkName(view::Ink ink) {
    switch (ink) {
        case view::Ink::Text:     return "Text";
        case view::Ink::TextDim:  return "TextDim";
        case view::Ink::Label:    return "Label";
        case view::Ink::Hint:     return "Hint";
        case view::Ink::Line:     return "Line";
        case view::Ink::LineSoft: return "LineSoft";
        case view::Ink::Trough:   return "Trough";
        case view::Ink::Fill:     return "Fill";
        case view::Ink::Panel:    return "Panel";
        case view::Ink::Empty:    return "Empty";
        case view::Ink::Selected: return "Selected";
        case view::Ink::Aqua:     return "Aqua";
        case view::Ink::Cerulean: return "Cerulean";
        case view::Ink::Apricot:  return "Apricot";
        case view::Ink::Lavender: return "Lavender";
        case view::Ink::Sage:     return "Sage";
        case view::Ink::Butter:   return "Butter";
        case view::Ink::Rose:     return "Rose";
        case view::Ink::Sunset:   return "Sunset";
        case view::Ink::Coral:    return "Coral";
        case view::Ink::Warn:     return "Warn";
        case view::Ink::Error:    return "Error";
    }
    return "?";
}

// Jmeno role pisma ("Body"). Vlakno: libovolne. Chybu nehlasi.
inline const char* fontName(view::Font font) {
    switch (font) {
        case view::Font::Label:  return "Label";
        case view::Font::Small:  return "Small";
        case view::Font::Body:   return "Body";
        case view::Font::Number: return "Number";
        case view::Font::Mono:   return "Mono";
        case view::Font::Title:  return "Title";
        case view::Font::Big:    return "Big";
        case view::Font::Brand:  return "Brand";
    }
    return "?";
}

// Cislo do prepisu: nejvys 2 desetinna mista, bez koncovych nul ("12", "12.5", "-0.25").
// Nekonecno a NaN se zapisi jako "inf" / "nan". Vlakno: libovolne. Chybu nehlasi.
inline std::string num(double value) {
    if (std::isnan(value)) return "nan";
    if (std::isinf(value)) return value > 0 ? "inf" : "-inf";
    char buffer[48];
    std::snprintf(buffer, sizeof buffer, "%.2f", value);
    std::string text = buffer;
    while (!text.empty() && text.back() == '0') text.pop_back();
    if (!text.empty() && text.back() == '.') text.pop_back();
    if (text == "-0") text = "0";
    return text;
}

// Bod do prepisu: "x,y". Vlakno: libovolne. Chybu nehlasi.
inline std::string vecText(view::Vec v) { return num(v.x) + "," + num(v.y); }

// Obdelnik do prepisu: "[x,y wxh]". Vlakno: libovolne. Chybu nehlasi.
inline std::string boxText(view::Box b) { return "[" + num(b.x) + "," + num(b.y) + " " + num(b.w) + "x" + num(b.h) + "]"; }

// Text v uvozovkach; nullptr = <null>. Uvozovky a zpetna lomitka uvnitr se zapisi s lomitkem.
// Vlakno: libovolne. Chybu nehlasi.
inline std::string quote(const char* text) {
    if (!text) return "<null>";
    std::string out = "\"";
    for (const char* c = text; *c; ++c) {
        if (*c == '"' || *c == '\\') out += '\\';
        if (*c == '\n') { out += "\\n"; continue; }
        out += *c;
    }
    out += '"';
    return out;
}

// Barva do prepisu: role ("Aqua", "Aqua*0.5") nebo barva z dat ("#28d25aff").
// Vlakno: libovolne. Chybu nehlasi.
inline std::string paintText(view::Paint paint) {
    if (paint.from_data) {
        auto byte = [](float v) { return static_cast<int>(std::lround((v < 0.f ? 0.f : v > 1.f ? 1.f : v) * 255.f)); };
        char buffer[16];
        std::snprintf(buffer, sizeof buffer, "#%02x%02x%02x%02x", byte(paint.color.r), byte(paint.color.g), byte(paint.color.b),
                      byte(paint.color.a * paint.alpha));
        return buffer;
    }
    std::string text = inkName(paint.ink);
    if (paint.alpha != 1.f) text += "*" + num(paint.alpha);
    return text;
}

// Pismo do prepisu: "Body", "Small*0.9", "Big/bold", "Body@14". Vlakno: libovolne. Chybu nehlasi.
inline std::string fontText(view::FontSpec font) {
    std::string text = fontName(font.role);
    if (font.size_px > 0.f) text += "@" + num(font.size_px);
    else if (font.scale != 1.f) text += "*" + num(font.scale);
    if (font.weight == view::FontWeight::Medium) text += "/medium";
    if (font.weight == view::FontWeight::Bold) text += "/bold";
    return text;
}

// Pocet znaku UTF-8 v textu (ne bajtu). Vlakno: libovolne. Chybu nehlasi (nullptr = 0).
inline int utf8Length(const char* text) {
    if (!text) return 0;
    int count = 0;
    for (const char* c = text; *c; ++c) {
        if ((static_cast<unsigned char>(*c) & 0xC0) != 0x80) ++count;
    }
    return count;
}

// Pevna vyska radku podle role pisma (falesne metriky pro testy).
// Vlakno: libovolne. Chybu nehlasi.
inline float fakeLineHeight(view::FontSpec font) {
    if (font.size_px > 0.f) return font.size_px;
    float height = 13.f;
    switch (font.role) {
        case view::Font::Label:  height = 13.f; break;
        case view::Font::Small:  height = 13.f; break;
        case view::Font::Body:   height = 18.f; break;
        case view::Font::Number: height = 28.f; break;
        case view::Font::Mono:   height = 16.f; break;
        case view::Font::Title:  height = 22.f; break;
        case view::Font::Big:    height = 32.f; break;
        case view::Font::Brand:  height = 22.f; break;
    }
    return height * font.scale;
}

// Pevna sirka textu: 7 bodu na znak pri zakladni velikosti role, umerne velikosti pisma.
// Vlakno: libovolne. Chybu nehlasi (nullptr = 0).
inline float fakeTextWidth(const char* text, view::FontSpec font) {
    float per_char = 7.f * font.scale;
    if (font.size_px > 0.f) per_char = font.size_px * 0.5f;
    return per_char * static_cast<float>(utf8Length(text));
}

}  // namespace ithaca::testkit
