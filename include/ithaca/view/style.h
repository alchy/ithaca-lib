// @component view
// @purpose   Role barev a pisem (Ink, Font), barva z dat (Rgba, Paint), zarovnani, rohy, kurzor, ikony.
// @depends   -
// @thread    any
//
// Stranka nezna hodnoty barev ani velikosti pisem - jmenuje ROLE z motivu (Ink, Font) a implementace
// je prevede podle aktualniho motivu a meritka. Vyjimkou jsou barvy, ktere nesou VYZNAM DAT (vrstva,
// chyba bodu, segment platna): ty se zadavaji primo jako Rgba pres Paint::data().
#pragma once

#include <cstdint>

namespace ithaca::view {

// Role barvy v motivu.
enum class Ink : uint8_t {
    Text,       // plny jas textu, hlavni krivka
    TextDim,    // bezny text
    Label,      // popisky, osy
    Hint,       // napovedy, nejslabsi text
    Line,       // ramy, delice, mrizka
    LineSoft,   // jemna mrizka
    Trough,     // zahloubene pozadi grafu
    Fill,       // vyplnena cast (meric, tlacitko)
    Panel,      // plocha karty
    Empty,      // prazdna bunka
    Selected,   // vybrana polozka
    Aqua,       // akcenty motivu - pro rozliseni rad dat
    Cerulean,
    Apricot,
    Lavender,
    Sage,
    Butter,
    Rose,
    Sunset,
    Coral,
    Warn,       // upozorneni
    Error,      // chyba, prebuzeni
};

// Barva z DAT (0..1 na slozku). Neni urcena pro vzhled ovladacu - ten dava motiv.
struct Rgba {
    float r = 0.f;
    float g = 0.f;
    float b = 0.f;
    float a = 1.f;
};

// Barva z osmibitovych slozek (0..255), napr. rgba8(40, 210, 90).
// Vlakno: libovolne, RT-SAFE. Chybu nehlasi.
constexpr Rgba rgba8(int r, int g, int b, int a = 255) {
    return {static_cast<float>(r) / 255.f, static_cast<float>(g) / 255.f, static_cast<float>(b) / 255.f,
            static_cast<float>(a) / 255.f};
}

// Cim se kresli: bud role z motivu (ink + alpha), nebo barva z dat. Plati pro vsechny tvary,
// text i znacky.
struct Paint {
    Ink   ink = Ink::Text;
    float alpha = 1.f;         // 0..1; u barvy z dat se nasobi s color.a
    bool  from_data = false;   // true = pouzij `color`, ne `ink`
    Rgba  color{};

    // Vychozi barva: role Text, plna. Vlakno: libovolne, RT-SAFE. Chybu nehlasi.
    constexpr Paint() = default;
    // Role z motivu s pruhlednosti. Vlakno: libovolne, RT-SAFE. Chybu nehlasi.
    constexpr Paint(Ink role, float opacity = 1.f) : ink(role), alpha(opacity) {}

    // Barva z dat. Vlakno: libovolne, RT-SAFE. Chybu nehlasi.
    static constexpr Paint data(Rgba rgba, float opacity = 1.f) {
        Paint paint;
        paint.from_data = true;
        paint.color = rgba;
        paint.alpha = opacity;
        return paint;
    }
};

// Role pisma v motivu.
enum class Font : uint8_t {
    Label,    // male prostrkane pismo popisku
    Small,    // maly text (podtitulky, napovedy)
    Body,     // bezny text a hodnoty
    Number,   // velka stavova cisla
    Mono,     // sloupce (vypisy, log)
    Title,    // nadpis karty
    Big,      // velky napis (vybrana banka)
    Brand,    // jmeno aplikace
};

// Rez pisma.
enum class FontWeight : uint8_t { Regular, Medium, Bold };

// Pismo: role + nasobitel velikosti + rez. Plati stejne pro kresleni i pro mereni (textWidth).
struct FontSpec {
    Font       role = Font::Label;
    float      scale = 1.f;                      // nasobitel velikosti role
    FontWeight weight = FontWeight::Regular;
    float      size_px = 0.f;                    // > 0: presna vyska v logickych bodech (ma prednost pred scale)

    // Vychozi pismo: role Label, zakladni velikost. Vlakno: libovolne, RT-SAFE. Chybu nehlasi.
    constexpr FontSpec() = default;
    // Role s volitelnym nasobitelem a rezem; z Font vznika sam (text(..., Font::Body)).
    // Vlakno: libovolne, RT-SAFE. Chybu nehlasi.
    constexpr FontSpec(Font font_role, float size_scale = 1.f, FontWeight font_weight = FontWeight::Regular)
        : role(font_role), scale(size_scale), weight(font_weight) {}
};

// Vodorovne zarovnani textu vuci bodu `at`.
enum class Align : uint8_t { Left, Center, Right };

// Ktere rohy obdelniku se zaobli (bitova maska).
enum Corners : uint8_t {
    CornerNone        = 0,
    CornerTopLeft     = 1,
    CornerTopRight    = 2,
    CornerBottomRight = 4,
    CornerBottomLeft  = 8,
    CornersTop        = CornerTopLeft | CornerTopRight,
    CornersBottom     = CornerBottomLeft | CornerBottomRight,
    CornersLeft       = CornerTopLeft | CornerBottomLeft,
    CornersRight      = CornerTopRight | CornerBottomRight,
    CornersAll        = 15,
};

// Smer (sipka tlacitka, osa delice).
enum class Direction : uint8_t { Left, Right, Up, Down };

// Tvar kurzoru mysi.
enum class CursorShape : uint8_t { Arrow, Hand, ResizeHorizontal, ResizeVertical, Move, Text, Crosshair, NotAllowed };

// Ikony knihovny (kresli je implementace; hudebni ikony si aplikace kresli na platno).
enum class Icon : uint8_t { None, Folder, File, Play, Pause, Stop, Close, Check, Warning, Lock, Refresh, Plus, Minus };

}  // namespace ithaca::view
