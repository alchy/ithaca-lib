// @component view3d_core
// @purpose   Stereoskopicky mockup: z jedne kamery dvojice kamer pro leve a prave oko (roztec oci, konvergence rovnobezna s posunem obrazu nebo sbihava) a jejich polohy ve split-screen obrazu.
// @depends   view
// @thread    any
//
// Mockup = tataz scena vykreslena dvakrat vedle sebe: leve oko vlevo, prave vpravo (nebo naopak
// s `swap_eyes` - krizovy pohled). Skutecny 3D hardware zatim overen neni; EyeView nese polohu
// oka v cilovem obraze, takze jine usporadani (nad sebou, dva vystupy) je jen jina tabulka poloh.
//
// Konvergence (kde se osy oci "potkaji" = rovina nulove paralaxy, body v ni maji v obou ocich
// stejnou polohu v obraze):
//   * Parallel - osy oci jsou rovnobezne, obraz kazdeho oka se posune (nesoumerne zorne pole,
//     "off-axis"). Nulovou paralaxu ma CELA rovina ve vzdalenosti `convergence_distance`; zadna
//     svisla paralaxa. Doporuceny rezim.
//   * ToeIn - oci se natoci na bod ve vzdalenosti `convergence_distance` na ose kamery. Nulovou
//     paralaxu ma jen tento bod; mimo osu vznika svisla paralaxa (pro porovnani rezimu).
// U ortograficke kamery posun obrazu paralaxu nevytvori, proto se tam vzdy pouzije natoceni.
#pragma once

#include <ithaca/view/geometry.h>
#include <ithaca/view3d/camera.h>
#include <ithaca/view3d/math.h>

#include <cmath>
#include <cstdint>

namespace ithaca::view3d {

// Jedno oko, nebo dve vedle sebe.
enum class StereoMode : uint8_t { Mono, SideBySide };

// Jak se osy oci sbihaji (popis v uvodu hlavicky).
enum class Convergence : uint8_t { Parallel, ToeIn };

// Pomer stran poloviny obrazu ve split-screen rezimu.
enum class HalfAspect : uint8_t {
    Native,     // kazde oko ma pomer sve poloviny (obraz neni zdeformovany, je uzsi)
    Squeezed,   // kazde oko ma pomer CELEHO obrazu stlaceny do poloviny (format "side-by-side half" pro 3D televize a bryle)
};

// Parametry stereo nahledu (ukladaji se do predvoleb aplikace).
struct StereoParams {
    StereoMode  mode = StereoMode::Mono;
    float       eye_separation = 0.064f;          // roztec oci [m]
    float       convergence_distance = 0.6f;      // vzdalenost roviny nulove paralaxy od kamery [m]
    Convergence convergence = Convergence::Parallel;
    bool        swap_eyes = false;                // prave oko vlevo (krizovy pohled)
    HalfAspect  half_aspect = HalfAspect::Native;
};

// Jedno oko: jeho matice a kam v cilovem obraze se kresli.
struct EyeView {
    CameraMatrices camera;
    view::Box      viewport01{0.f, 0.f, 1.f, 1.f};   // vyrez ciloveho obrazu v 0..1 (y shora dolu)
    int            eye = 0;                          // -1 = leve, +1 = prave, 0 = jedno oko (mono)
};

// Pomer stran, se kterym se maji spocitat matice kamery pro jedno oko, kdyz cely obraz ma pomer
// `target_aspect`. Vlakno: libovolne, RT-SAFE. Chybu nehlasi.
inline float eyeAspect(float target_aspect, const StereoParams& params) {
    if (params.mode == StereoMode::Mono || params.half_aspect == HalfAspect::Squeezed) return target_aspect;
    return target_aspect * 0.5f;
}

// Matice jednoho oka posunuteho o `offset` [m] po ose X kamery (zaporne = leve oko).
// Vlakno: libovolne, RT-SAFE. Chybu nehlasi.
inline CameraMatrices eyeCamera(const CameraMatrices& center, float offset, const StereoParams& params) {
    CameraMatrices out = center;
    const float convergence = params.convergence_distance > 1e-4f ? params.convergence_distance : 1e-4f;
    // Osa X kamery ve scene = prvni radek pohledove matice.
    const Vec3 right{center.view.at(0, 0), center.view.at(0, 1), center.view.at(0, 2)};
    out.eye = center.eye + right * offset;
    Mat4 view = translation({-offset, 0.f, 0.f}) * center.view;
    const bool toe_in = params.convergence == Convergence::ToeIn || center.orthographic;
    if (toe_in) {
        // Natoceni kolem svisle osy oka tak, aby bod (0, 0, -C) stredni kamery lezel na ose oka.
        view = rotationY(std::atan2(-offset, convergence)) * view;
    } else {
        // Posun obrazu: x_clip += delta * w_clip, delta = P00 * offset / C (bod v rovine C ma
        // pak v obou ocich stejne x). Funguje pro libovolnou perspektivni matici.
        const float delta = center.proj.at(0, 0) * offset / convergence;
        for (int col = 0; col < 4; ++col) out.proj.at(0, col) += delta * center.proj.at(3, col);
    }
    out.view = view;
    return out;
}

// Rozlozi kameru `center` (spocitanou s pomerem eyeAspect) na oci podle `params`. Vraci pocet
// oci zapsanych do `out` (1 = mono, 2 = split-screen; out[0] je vzdy leve oko). Ciste funkce bez
// grafiky - testuje se bez okna. Vlakno: libovolne, RT-SAFE. Chybu nehlasi.
inline int stereoEyes(const CameraMatrices& center, const StereoParams& params, EyeView out[2]) {
    if (params.mode == StereoMode::Mono) {
        out[0].camera = center;
        out[0].viewport01 = {0.f, 0.f, 1.f, 1.f};
        out[0].eye = 0;
        return 1;
    }
    const float half = params.eye_separation * 0.5f;
    const view::Box left_half{0.f, 0.f, 0.5f, 1.f};
    const view::Box right_half{0.5f, 0.f, 0.5f, 1.f};
    out[0].camera = eyeCamera(center, -half, params);
    out[0].eye = -1;
    out[0].viewport01 = params.swap_eyes ? right_half : left_half;
    out[1].camera = eyeCamera(center, half, params);
    out[1].eye = 1;
    out[1].viewport01 = params.swap_eyes ? left_half : right_half;
    return 2;
}

}  // namespace ithaca::view3d
