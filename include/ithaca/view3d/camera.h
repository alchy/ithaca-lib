// @component view3d_core
// @purpose   Kamera obihajici kolem cile (orbit, posun, zoom, perspektiva i ortografie), jeji matice, promitnuti bodu a paprsek z pixelu.
// @depends   -
// @thread    any
//
// Osy a jednotky viz view3d/math.h (metry; +X vlevo z pohledu osoby, +Y nahoru, +Z dopredu).
// Vychozi kamera (yaw = 0, pitch = 0) stoji na ose +Z pred osobou a diva se na cil: +X je v obraze
// vpravo, +Y nahore, body s vetsim Z jsou blize.
//
// Souradnice v obraze se vsude zadavaji v rozsahu 0..1 (x01 zleva doprava, y01 SHORA dolu), aby
// nezalezelo na rozmeru okna, meritku Retina ani na tom, ve ktere polovine stereo obrazu se kresli.
#pragma once

#include <ithaca/view3d/math.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace ithaca::view3d {

// Druh projekce.
enum class Projection : uint8_t { Perspective, Orthographic };

// Kamera obihajici kolem cile. Vsechny hodnoty smi aplikace menit primo (a ukladat do predvoleb).
struct OrbitCamera {
    Vec3  target{0.f, 0.f, 0.f};      // bod, kolem ktereho kamera obiha [m]
    float yaw = 0.f;                  // otoceni kolem svisle osy [rad]; 0 = kamera na +Z, kladne = smerem k +X
    float pitch = 0.f;                // vyska nad vodorovnou rovinou [rad]; kladne = shora
    float distance = 0.6f;            // vzdalenost kamery od cile [m]
    float fov_y_deg = 35.f;           // svisle zorne pole perspektivy [stupne]
    Projection projection = Projection::Perspective;
    float near_plane = 0.f;           // blizka rovina [m]; 0 = automaticky (2 % vzdalenosti)
    float far_plane = 0.f;            // daleka rovina [m]; 0 = automaticky (50 x vzdalenost)

    // Poloha kamery ve scene. Vlakno: libovolne, RT-SAFE. Chybu nehlasi.
    Vec3 eye() const {
        const float c = std::cos(pitch);
        return target + Vec3{c * std::sin(yaw), std::sin(pitch), c * std::cos(yaw)} * distance;
    }
    // Obeh kolem cile [rad]; sklon se drzi v +-89 stupnich (kamera se neprevrati).
    // Vlakno: libovolne, RT-SAFE. Chybu nehlasi.
    void orbit(float d_yaw, float d_pitch) {
        yaw += d_yaw;
        const float limit = 89.f * 3.14159265f / 180.f;
        pitch = std::clamp(pitch + d_pitch, -limit, limit);
    }
    // Posun cile v rovine obrazu o (dx, dy) pixelu tak, aby scena v rovine cile sla s mysi.
    // `viewport_height_px` = vyska obrazu v pixelech. Vlakno: libovolne, RT-SAFE. Chybu nehlasi.
    void pan(float dx_px, float dy_px, float viewport_height_px) {
        if (viewport_height_px <= 0.f) return;
        const float half_height = distance * std::tan(fov_y_deg * 0.5f * 3.14159265f / 180.f);
        const float meters_per_px = 2.f * half_height / viewport_height_px;
        const Vec3 forward = normalize(target - eye());
        const Vec3 right = normalize(cross(forward, Vec3{0.f, 1.f, 0.f}));
        const Vec3 up = cross(right, forward);
        target = target - right * (dx_px * meters_per_px) + up * (dy_px * meters_per_px);
    }
    // Priblizeni: vzdalenost se vynasobi `factor` (< 1 = bliz). Drzi se v 1 mm .. 10 km.
    // Vlakno: libovolne, RT-SAFE. Chybu nehlasi (nekladny faktor se ignoruje).
    void zoom(float factor) {
        if (factor <= 0.f) return;
        distance = std::clamp(distance * factor, 1e-3f, 1e4f);
    }
    // Zameri kameru na kvadr (lo, hi): cil do stredu, vzdalenost tak, aby se koule opsana kvadru
    // vesla do obrazu s pomerem stran `aspect` (sirka / vyska; uzsi z obou zornych poli) a kolem
    // zbyla vypln `padding` (0.1 = 10 % polomeru navic). Smer pohledu (yaw, pitch) se nemeni.
    // Vlakno: libovolne, RT-SAFE. Chybu nehlasi (zaporna vypln = 0, nekladny aspect = 1).
    void fitBox(Vec3 lo, Vec3 hi, float padding = 0.1f, float aspect = 1.f) {
        if (!(aspect > 0.f)) aspect = 1.f;
        padding = std::max(padding, 0.f);
        target = (lo + hi) * 0.5f;
        const float radius = std::max(length(hi - lo) * 0.5f, 1e-3f) * (1.f + padding);
        const float half_y = fov_y_deg * 0.5f * 3.14159265f / 180.f;
        const float half_x = std::atan(std::tan(half_y) * aspect);
        distance = radius / std::sin(std::min(half_y, half_x));
    }
    // Zameri kameru na obal bodu (viz fitBox). Vlakno: libovolne, RT-SAFE.
    // Chybu nehlasi (zadne body = beze zmeny).
    void fit(const Vec3* points, size_t count, float padding = 0.1f, float aspect = 1.f) {
        if (points == nullptr || count == 0) return;
        Vec3 lo = points[0];
        Vec3 hi = points[0];
        for (size_t i = 1; i < count; ++i) {
            lo = {std::min(lo.x, points[i].x), std::min(lo.y, points[i].y), std::min(lo.z, points[i].z)};
            hi = {std::max(hi.x, points[i].x), std::max(hi.y, points[i].y), std::max(hi.z, points[i].z)};
        }
        fitBox(lo, hi, padding, aspect);
    }
    // Zameri kameru na PODMNOZINU vrcholu site (napr. obliceji bez krku): `positions` = 3 cisla na
    // vrchol, `indices` = cisla vybranych vrcholu (nullptr = vsechny vrcholy). Indexy mimo
    // `vertex_count` se preskoci. Vlakno: libovolne, RT-SAFE.
    // Chybu nehlasi (zadny platny vrchol = beze zmeny).
    void fitVertices(const float* positions, size_t vertex_count, const uint32_t* indices, size_t index_count,
                     float padding = 0.1f, float aspect = 1.f) {
        if (positions == nullptr || vertex_count == 0) return;
        const size_t n = indices ? index_count : vertex_count;
        bool any = false;
        Vec3 lo;
        Vec3 hi;
        for (size_t i = 0; i < n; ++i) {
            const size_t v = indices ? indices[i] : i;
            if (v >= vertex_count) continue;
            const Vec3 p{positions[v * 3], positions[v * 3 + 1], positions[v * 3 + 2]};
            if (!any) {
                lo = p;
                hi = p;
                any = true;
                continue;
            }
            lo = {std::min(lo.x, p.x), std::min(lo.y, p.y), std::min(lo.z, p.z)};
            hi = {std::max(hi.x, p.x), std::max(hi.y, p.y), std::max(hi.z, p.z)};
        }
        if (any) fitBox(lo, hi, padding, aspect);
    }
};

// Matice kamery pro jeden obraz (nebo jedno oko).
struct CameraMatrices {
    Mat4  view;                       // scena -> prostor kamery
    Mat4  proj;                       // prostor kamery -> orezovy prostor
    Vec3  eye;                        // poloha kamery ve scene
    bool  orthographic = false;
    float near_plane = 0.01f;
    float far_plane = 100.f;
};

// Matice kamery pro obraz s pomerem stran `aspect` (sirka / vyska). Ortograficka projekce ma
// v rovine cile stejne meritko jako perspektiva (prepnuti nezmeni velikost modelu).
// Vlakno: libovolne, RT-SAFE. Chybu nehlasi.
inline CameraMatrices matrices(const OrbitCamera& camera, float aspect) {
    CameraMatrices out;
    if (!(aspect > 0.f)) aspect = 1.f;
    out.eye = camera.eye();
    out.near_plane = camera.near_plane > 0.f ? camera.near_plane : std::max(camera.distance * 0.02f, 1e-4f);
    out.far_plane = camera.far_plane > out.near_plane ? camera.far_plane : camera.distance * 50.f + 1.f;
    out.view = lookAt(out.eye, camera.target, Vec3{0.f, 1.f, 0.f});
    out.orthographic = camera.projection == Projection::Orthographic;
    if (out.orthographic) {
        const float half_height = camera.distance * std::tan(camera.fov_y_deg * 0.5f * 3.14159265f / 180.f);
        const float half_width = half_height * aspect;
        out.proj = orthographic(-half_width, half_width, -half_height, half_height, out.near_plane, out.far_plane);
    } else {
        out.proj = perspective(camera.fov_y_deg, aspect, out.near_plane, out.far_plane);
    }
    return out;
}

// Promitne bod sceny do obrazu: x01, y01 v 0..1 (y01 shora dolu), `depth` = vzdalenost pred
// kamerou podel osy pohledu [m]. Vraci false, kdyz je bod za kamerou (vystupy pak neplati).
// Vlakno: libovolne, RT-SAFE. Chybu nehlasi.
inline bool project(const CameraMatrices& m, Vec3 p, float& x01, float& y01, float& depth) {
    const Vec4 view_pos = transform(m.view, {p.x, p.y, p.z, 1.f});
    const Vec4 clip = transform(m.proj, view_pos);
    if (clip.w <= 1e-8f) return false;
    x01 = (clip.x / clip.w + 1.f) * 0.5f;
    y01 = (1.f - clip.y / clip.w) * 0.5f;
    depth = -view_pos.z;
    return true;
}

// Paprsek z bodu obrazu (x01, y01 v 0..1, y shora): pocatek na blizke rovine, smer do sceny.
// U ortografie jsou paprsky rovnobezne. Vlakno: libovolne, RT-SAFE. Chybu nehlasi.
inline Ray rayAt(const CameraMatrices& m, float x01, float y01) {
    Mat4 inverse;
    invert(m.proj * m.view, inverse);
    const float x = x01 * 2.f - 1.f;
    const float y = 1.f - y01 * 2.f;
    const Vec3 near_point = transformPoint(inverse, {x, y, -1.f});
    const Vec3 far_point = transformPoint(inverse, {x, y, 1.f});
    Ray ray;
    ray.origin = near_point;
    ray.direction = normalize(far_point - near_point);
    return ray;
}

// Smer, kterym se kamera diva (jednotkovy). Vlakno: libovolne, RT-SAFE. Chybu nehlasi.
inline Vec3 viewDirection(const CameraMatrices& m) {
    // Treti radek pohledove matice je -forward.
    return normalize(Vec3{-m.view.at(2, 0), -m.view.at(2, 1), -m.view.at(2, 2)});
}

}  // namespace ithaca::view3d
