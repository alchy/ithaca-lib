// @component render
// @purpose   Priprava site pro kresleni na CPU: normaly z ploch a rozbaleni na rohy trojuhelniku (UV po rozich, barycentricke souradnice pro dratovy prekryv).
// @depends   render_api
// @thread    gui
//
// Vnitrni hlavicka vrstvy render. Sit se kresli "po rozich": kazdy trojuhelnik ma vlastni tri
// vrcholy. Diky tomu ma kazdy roh vlastni UV (svy textury bez zmeny dat aplikace) a vlastni
// barycentrickou souradnici, ze ktere fragment shader kresli hrany trojuhelniku (dratovy prekryv
// libovolne sirky - OpenGL core na macOS neumi cary sirsi nez 1 pixel).
#pragma once

#include <ithaca/render/renderer.h>

#include <cstddef>
#include <cstdint>
#include <vector>

namespace ithaca::render::detail {

// Pocet cisel float na roh v prokladanem bufferu: poloha 3, normala 3, UV 2, barycentricke 3.
inline constexpr int kCornerFloats = 11;
inline constexpr int kCornerNormalOffset = 3;
inline constexpr int kCornerUvOffset = 6;
inline constexpr int kCornerBaryOffset = 8;

// Hladke normaly vrcholu: soucet normal ploch (vazenych plochou) a normalizace. Vrchol bez
// plochy dostane (0, 0, 1). `out` bude mit 3 * vertex_count cisel. Vlakno: GUI. Chybu nehlasi.
void computeNormals(const float* positions, size_t vertex_count, const uint32_t* triangles, size_t triangle_count,
                    std::vector<float>& out);

// Postavi cely buffer rohu (poloha, normala, UV, barycentricke). `normals` = 3 na vrchol.
// Indexy musi byt zkontrolovane volajicim. Vlakno: GUI. Chybu nehlasi.
void buildCorners(const MeshDesc& mesh, const float* normals, std::vector<float>& corners);

// Prepise v bufferu rohu jen polohy a normaly (UV a barycentricke zustanou). Vlakno: GUI.
// Chybu nehlasi.
void updateCorners(const float* positions, const float* normals, const uint32_t* triangles, size_t triangle_count,
                   std::vector<float>& corners);

}  // namespace ithaca::render::detail
