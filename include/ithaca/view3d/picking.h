// @component view3d_core
// @purpose   Vyber ve 3D bez grafiky: nejblizsi bod nebo vrchol k mysi, paprsek proti trojuhelniku a siti, omezeni tahu bodu (rovina obrazu, osa, rovina, vlastni krivka nebo plocha).
// @depends   -
// @thread    any
//
// Vse pocita CPU z matic kamery (view3d/camera.h) - zadne cteni hloubky ani barevny buffer s cisly.
// Souradnice mysi jsou v 0..1 obrazu jednoho oka (y shora dolu), polomer vyberu v pixelech.
//
// Omezeni tahu je vlastnost BODU (DragRule), ne pohledu: kotva s rovinou Y/Z a kotva s jedinou
// osou mohou byt videt soucasne. Vypocet vraci jen NOVOU POLOHU - data aplikace nemeni; editor
// rozhodne (zamek, polomer vlivu, kontrola prevracenych trojuhelniku).
#pragma once

#include <ithaca/view3d/camera.h>
#include <ithaca/view3d/math.h>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>

namespace ithaca::view3d {

// Vysledek vyberu bodu.
struct PointPick {
    int   index = -1;                 // -1 = zadny bod v polomeru
    float distance_px = 0.f;          // vzdalenost od mysi v pixelech
    float depth = 0.f;                // vzdalenost pred kamerou [m]
};

// Nejblizsi bod k mysi v obraze do polomeru `radius_px`. Body za kamerou se ignoruji; pri
// (skoro) stejne vzdalenosti v obraze vyhrava bod blize kamere. `viewport_*_px` = rozmer obrazu
// (oka) v pixelech, mys v 0..1. `positions` = 3 cisla na bod. Vlakno: libovolne, RT-SAFE.
// Chybu nehlasi.
inline PointPick pickNearestPoint(const CameraMatrices& camera, float viewport_width_px, float viewport_height_px, float mouse_x01,
                                  float mouse_y01, const float* positions, size_t count, float radius_px) {
    PointPick best;
    if (positions == nullptr) return best;
    for (size_t i = 0; i < count; ++i) {
        float x01 = 0.f;
        float y01 = 0.f;
        float depth = 0.f;
        if (!project(camera, {positions[i * 3], positions[i * 3 + 1], positions[i * 3 + 2]}, x01, y01, depth)) continue;
        const float dx = (x01 - mouse_x01) * viewport_width_px;
        const float dy = (y01 - mouse_y01) * viewport_height_px;
        const float distance = std::sqrt(dx * dx + dy * dy);
        if (distance > radius_px) continue;
        const bool closer_on_screen = best.index < 0 || distance < best.distance_px - 1.f;
        const bool same_on_screen = best.index >= 0 && std::fabs(distance - best.distance_px) <= 1.f;
        if (closer_on_screen || (same_on_screen && depth < best.depth)) {
            best.index = static_cast<int>(i);
            best.distance_px = distance;
            best.depth = depth;
        }
    }
    return best;
}

// Totez pro pole Vec3. Vlakno: libovolne, RT-SAFE. Chybu nehlasi.
inline PointPick pickNearestPoint(const CameraMatrices& camera, float viewport_width_px, float viewport_height_px, float mouse_x01,
                                  float mouse_y01, const Vec3* points, size_t count, float radius_px) {
    static_assert(sizeof(Vec3) == 3 * sizeof(float), "Vec3 must be three packed floats");
    return pickNearestPoint(camera, viewport_width_px, viewport_height_px, mouse_x01, mouse_y01, reinterpret_cast<const float*>(points),
                            count, radius_px);
}

// Prusecik paprsku s trojuhelnikem (obe strany; Moller-Trumbore). Pri zasahu vrati vzdalenost `t`
// podel paprsku a barycentricke souradnice (1 - u - v, u, v) vrcholu (a, b, c). Hrany maji malou
// toleranci, aby paprsek presne na spolecne hrane dvou trojuhelniku nepropadl "skulinou".
// Vlakno: libovolne, RT-SAFE. Chybu nehlasi.
inline bool rayTriangle(const Ray& ray, Vec3 a, Vec3 b, Vec3 c, float& t, float& u, float& v) {
    const Vec3 e1 = b - a;
    const Vec3 e2 = c - a;
    const Vec3 p = cross(ray.direction, e2);
    const float det = dot(e1, p);
    if (std::fabs(det) < 1e-12f) return false;           // paprsek rovnobezny s rovinou
    const float inv = 1.f / det;
    const Vec3 s = ray.origin - a;
    constexpr float kEdge = 1e-5f;
    u = dot(s, p) * inv;
    if (u < -kEdge || u > 1.f + kEdge) return false;
    const Vec3 q = cross(s, e1);
    v = dot(ray.direction, q) * inv;
    if (v < -kEdge || u + v > 1.f + kEdge) return false;
    t = dot(e2, q) * inv;
    return t > 0.f;
}

// Pohled na trojuhelnikovou sit aplikace (knihovna data nevlastni ani nekopiruje).
struct MeshRef {
    const float*    positions = nullptr;   // 3 na vrchol
    size_t          vertex_count = 0;
    const uint32_t* triangles = nullptr;   // 3 indexy na trojuhelnik
    size_t          triangle_count = 0;
};

// Nejblizsi zasah paprsku do site.
struct MeshHit {
    bool     hit = false;
    uint32_t triangle = 0;                 // poradove cislo trojuhelniku
    float    bary[3] = {0.f, 0.f, 0.f};    // vahy vrcholu trojuhelniku
    float    t = 0.f;                      // vzdalenost podel paprsku
    Vec3     position;                     // bod zasahu ve scene
};

// Nejblizsi zasah paprsku do site (pruchod vsemi trojuhelniky; sit hlavy s 28 tisici trojuhelniky
// trva desetiny milisekundy). Index mimo rozsah se preskoci. Vlakno: libovolne, RT-SAFE.
// Chybu nehlasi.
inline MeshHit raycastMesh(const Ray& ray, const MeshRef& mesh) {
    MeshHit best;
    if (mesh.positions == nullptr || mesh.triangles == nullptr) return best;
    auto vertex = [&](uint32_t index) { return Vec3{mesh.positions[index * 3], mesh.positions[index * 3 + 1], mesh.positions[index * 3 + 2]}; };
    for (size_t tri = 0; tri < mesh.triangle_count; ++tri) {
        const uint32_t ia = mesh.triangles[tri * 3];
        const uint32_t ib = mesh.triangles[tri * 3 + 1];
        const uint32_t ic = mesh.triangles[tri * 3 + 2];
        if (ia >= mesh.vertex_count || ib >= mesh.vertex_count || ic >= mesh.vertex_count) continue;
        float t = 0.f;
        float u = 0.f;
        float v = 0.f;
        if (!rayTriangle(ray, vertex(ia), vertex(ib), vertex(ic), t, u, v)) continue;
        if (best.hit && t >= best.t) continue;
        best.hit = true;
        best.triangle = static_cast<uint32_t>(tri);
        best.t = t;
        best.bary[0] = 1.f - u - v;
        best.bary[1] = u;
        best.bary[2] = v;
        best.position = ray.at(t);
    }
    return best;
}

// ====== omezeni tahu ===================================================================================

// Druh omezeni tahu bodu.
enum class DragKind : uint8_t {
    ScreenPlane,   // v rovine rovnobezne s obrazem, ktera prochazi puvodni polohou bodu
    Axis,          // po primce puvodni poloha + s * axis
    Plane,         // v rovine puvodni polohou s NORMALOU axis (rovina Y/Z -> normala X)
    Custom,        // po krivce nebo plose aplikace pres zpetne volani `custom`
};

// Co dostane vlastni omezeni (DragKind::Custom).
struct DragQuery {
    Ray  ray;                         // paprsek pod mysi (vcetne posunu, kde bod chytil)
    Vec3 start;                       // poloha bodu na zacatku tahu
    Vec3 screen_plane_point;          // navrh: prusecik paprsku s rovinou obrazu pres `start`
    bool screen_plane_valid = false;
};

// Vlastni omezeni: z dotazu spocita novou polohu; false = mys je mimo (bod zustane, kde byl).
using DragSolver = std::function<bool(const DragQuery& query, Vec3& out)>;

// Pravidlo tahu bodu.
struct DragRule {
    DragKind   kind = DragKind::ScreenPlane;
    Vec3       axis{0.f, 0.f, 1.f};   // smer osy (Axis) nebo normala roviny (Plane)
    DragSolver custom;                // jen Custom
};

// Prusecik paprsku s rovinou (bod, normala). Vlakno: libovolne, RT-SAFE. Chybu nehlasi.
inline bool rayPlane(const Ray& ray, Vec3 point, Vec3 normal, Vec3& out) {
    const float denom = dot(ray.direction, normal);
    if (std::fabs(denom) < 1e-8f) return false;
    const float t = dot(point - ray.origin, normal) / denom;
    out = ray.at(t);
    return true;
}

// Bod primky (point + s * direction) nejblize paprsku. Vlakno: libovolne, RT-SAFE. Chybu nehlasi
// (paprsek rovnobezny s primkou vrati false).
inline bool closestOnLine(const Ray& ray, Vec3 point, Vec3 direction, Vec3& out) {
    const Vec3 d = normalize(direction);
    const Vec3 w = point - ray.origin;
    const float b = dot(d, ray.direction);
    const float denom = 1.f - b * b;
    if (denom < 1e-8f) return false;
    const float s = (b * dot(ray.direction, w) - dot(d, w)) / denom;
    out = point + d * s;
    return true;
}

// Nova poloha bodu, ktery se tahne z polohy `start` po pravidlu `rule`, kdyz je mys na paprsku
// `ray` kamery `camera`. Vraci false, kdyz pravidlo pro tento paprsek polohu nema (rovnobezny
// paprsek, vlastni omezeni mimo plochu) - bod pak zustava, kde byl. Vlakno: libovolne (Custom:
// podle zpetneho volani). Chybu nehlasi.
inline bool solveDrag(const DragRule& rule, const CameraMatrices& camera, const Ray& ray, Vec3 start, Vec3& out) {
    DragQuery query;
    query.ray = ray;
    query.start = start;
    query.screen_plane_valid = rayPlane(ray, start, viewDirection(camera), query.screen_plane_point);
    switch (rule.kind) {
        case DragKind::ScreenPlane:
            if (!query.screen_plane_valid) return false;
            out = query.screen_plane_point;
            return true;
        case DragKind::Axis:
            return closestOnLine(ray, start, rule.axis, out);
        case DragKind::Plane:
            return rayPlane(ray, start, normalize(rule.axis), out);
        case DragKind::Custom:
            return rule.custom ? rule.custom(query, out) : false;
    }
    return false;
}

// Hotove vlastni omezeni: bod klouze po povrchu site (prusecik paprsku se siti). Sit musi zit,
// dokud se pravidlo pouziva. Vlakno: libovolne. Chybu nehlasi.
inline DragRule slideOnMesh(const MeshRef& mesh) {
    DragRule rule;
    rule.kind = DragKind::Custom;
    rule.custom = [mesh](const DragQuery& query, Vec3& out) {
        const MeshHit hit = raycastMesh(query.ray, mesh);
        if (!hit.hit) return false;
        out = hit.position;
        return true;
    };
    return rule;
}

}  // namespace ithaca::view3d
