// @component view
// @purpose   Geometrie GUI: bod (Vec), obdelnik (Box) a neprusvitne cislo obrazku (ImageId).
// @depends   -
// @thread    any
//
// Jediny typ obdelniku v cele knihovne i v aplikacich: Box { x, y, w, h } v logickych bodech
// obrazovky (osa y miri dolu). Zadne druhe typy (x0/y0/x1/y1, Rect) se nezavadeji.
#pragma once

#include <cstdint>

namespace ithaca::view {

// Bod nebo vektor ve 2D.
struct Vec {
    float x = 0.f;
    float y = 0.f;
};

// Soucet dvou vektoru. Vlakno: libovolne, RT-SAFE. Chybu nehlasi.
constexpr Vec operator+(Vec a, Vec b) { return {a.x + b.x, a.y + b.y}; }
// Rozdil dvou vektoru. Vlakno: libovolne, RT-SAFE. Chybu nehlasi.
constexpr Vec operator-(Vec a, Vec b) { return {a.x - b.x, a.y - b.y}; }
// Nasobek vektoru cislem. Vlakno: libovolne, RT-SAFE. Chybu nehlasi.
constexpr Vec operator*(Vec a, float k) { return {a.x * k, a.y * k}; }

// Obdelnik: levy horni roh a rozmer.
struct Box {
    float x = 0.f;
    float y = 0.f;
    float w = 0.f;
    float h = 0.f;

    // Prava hrana. Vlakno: libovolne, RT-SAFE. Chybu nehlasi.
    constexpr float right() const { return x + w; }
    // Spodni hrana. Vlakno: libovolne, RT-SAFE. Chybu nehlasi.
    constexpr float bottom() const { return y + h; }
    // Stred ve smeru x. Vlakno: libovolne, RT-SAFE. Chybu nehlasi.
    constexpr float cx() const { return x + w * 0.5f; }
    // Stred ve smeru y. Vlakno: libovolne, RT-SAFE. Chybu nehlasi.
    constexpr float cy() const { return y + h * 0.5f; }
    // Levy horni roh. (Zamerne ne min(): makra min/max z <windows.h> by jmeno rozbila.)
    // Vlakno: libovolne, RT-SAFE. Chybu nehlasi.
    constexpr Vec topLeft() const { return {x, y}; }
    // Pravy dolni roh. Vlakno: libovolne, RT-SAFE. Chybu nehlasi.
    constexpr Vec bottomRight() const { return {x + w, y + h}; }
    // Stred. Vlakno: libovolne, RT-SAFE. Chybu nehlasi.
    constexpr Vec center() const { return {cx(), cy()}; }
    // true = obdelnik nema plochu. Vlakno: libovolne, RT-SAFE. Chybu nehlasi.
    constexpr bool empty() const { return w <= 0.f || h <= 0.f; }
    // Bod uvnitr: u, v v 0..1 (v = 0 nahore). Vlakno: libovolne, RT-SAFE. Chybu nehlasi.
    constexpr Vec at(float u, float v) const { return {x + u * w, y + v * h}; }
    // true = bod lezi uvnitr (leva a horni hrana patri dovnitr, prava a spodni ne).
    // Vlakno: libovolne, RT-SAFE. Chybu nehlasi.
    constexpr bool contains(Vec p) const { return p.x >= x && p.x < x + w && p.y >= y && p.y < y + h; }

    // Mensi o okraj ze vsech stran (zaporny okraj = vetsi). Nikdy se neprevrati: kdyz je okraj
    // vetsi nez polovina rozmeru, vznikne prazdny obdelnik ve stredu.
    // Vlakno: libovolne, RT-SAFE. Chybu nehlasi.
    constexpr Box inset(float dx, float dy) const {
        Box out{x + dx, y + dy, w - 2.f * dx, h - 2.f * dy};
        if (out.w < 0.f) { out.x = cx(); out.w = 0.f; }
        if (out.h < 0.f) { out.y = cy(); out.h = 0.f; }
        return out;
    }
    // Mensi o stejny okraj ze vsech stran. Vlakno: libovolne, RT-SAFE. Chybu nehlasi.
    constexpr Box inset(float d) const { return inset(d, d); }

    // Obdelnik ze dvou rohu (levy horni, pravy dolni). Vlakno: libovolne, RT-SAFE. Chybu nehlasi.
    static constexpr Box fromCorners(float x0, float y0, float x1, float y1) { return {x0, y0, x1 - x0, y1 - y0}; }
};

// Cislo obrazku (textury) vydane knihovnou. Aplikace nikdy nevidi id textury OpenGL.
// Tyz ImageId se pouziva ve 2D (Ui::image, Canvas::image) i ve 3D viewportu.
struct ImageId {
    uint32_t value = 0;
    // true = cislo ukazuje na obrazek. Vlakno: libovolne, RT-SAFE. Chybu nehlasi.
    constexpr bool valid() const { return value != 0; }
};

}  // namespace ithaca::view
