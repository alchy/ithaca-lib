// @component view
// @purpose   Typograficka rezerva: vnitrni okraj textu v ramecku podle zaobleni rohu (padFor).
// @depends   -
// @thread    any
//
// Text v ramecku (karta, pole, panel, graf, bunka) nikdy nelezi na hrane: od kazde hrany ma vnitrni
// okraj, ktery roste se zaoblenim rohu. Jedno pravidlo pro prehravac, nastroje i pohledy modulu:
//
//   vodorovne  x = 10 px + 0,4 x polomer rohu      (ostra hrana 10, r 10 -> 14)
//   svisle     y =  7 px + 0,3 x polomer rohu      (ostra hrana  7, r 10 -> 10)
//
// Hodnoty jsou v logickych bodech; hostitel je nasobi meritkem (Canvas::inner).
// Vetsi okraj (karta stranky) je v poradku, mensi ne.
#pragma once

namespace ithaca::view {

// Vnitrni okraj ramecku ve smeru x a y.
struct Inset {
    float x = 0.f;
    float y = 0.f;
};

inline constexpr float kPadBaseX      = 10.f;
inline constexpr float kPadBaseY      = 7.f;
inline constexpr float kPadPerRadiusX = 0.4f;
inline constexpr float kPadPerRadiusY = 0.3f;

// Vnitrni okraj ramecku s rohem o polomeru `radius` (0 = ostra hrana) pri meritku `scale`.
// Vlakno: libovolne, RT-SAFE. Chybu nehlasi.
inline constexpr Inset padFor(float radius, float scale = 1.f) {
    return {(kPadBaseX + kPadPerRadiusX * radius) * scale, (kPadBaseY + kPadPerRadiusY * radius) * scale};
}

}  // namespace ithaca::view
