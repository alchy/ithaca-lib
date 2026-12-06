// @component render
// @purpose   Normaly z ploch a rozbaleni site na rohy trojuhelniku pro kresleni.
// @depends   -
// @thread    gui
#include "mesh_expand.h"

#include <cmath>

namespace ithaca::render::detail {

void computeNormals(const float* positions, size_t vertex_count, const uint32_t* triangles, size_t triangle_count,
                    std::vector<float>& out) {
    out.assign(vertex_count * 3, 0.f);
    for (size_t t = 0; t < triangle_count; ++t) {
        const uint32_t ia = triangles[t * 3];
        const uint32_t ib = triangles[t * 3 + 1];
        const uint32_t ic = triangles[t * 3 + 2];
        const float* a = &positions[ia * 3];
        const float* b = &positions[ib * 3];
        const float* c = &positions[ic * 3];
        const float e1[3] = {b[0] - a[0], b[1] - a[1], b[2] - a[2]};
        const float e2[3] = {c[0] - a[0], c[1] - a[1], c[2] - a[2]};
        // Vektorovy soucin: delka = dvojnasobek plochy, takze vetsi plocha ma vetsi vahu.
        const float n[3] = {e1[1] * e2[2] - e1[2] * e2[1], e1[2] * e2[0] - e1[0] * e2[2], e1[0] * e2[1] - e1[1] * e2[0]};
        for (const uint32_t index : {ia, ib, ic}) {
            out[index * 3] += n[0];
            out[index * 3 + 1] += n[1];
            out[index * 3 + 2] += n[2];
        }
    }
    for (size_t v = 0; v < vertex_count; ++v) {
        float* n = &out[v * 3];
        const float length = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
        if (length > 1e-20f) {
            n[0] /= length;
            n[1] /= length;
            n[2] /= length;
        } else {
            n[0] = 0.f;
            n[1] = 0.f;
            n[2] = 1.f;
        }
    }
}

void buildCorners(const MeshDesc& mesh, const float* normals, std::vector<float>& corners) {
    corners.assign(mesh.triangle_count * 3 * kCornerFloats, 0.f);
    for (size_t corner = 0; corner < mesh.triangle_count * 3; ++corner) {
        float* out = &corners[corner * kCornerFloats];
        if (mesh.uv_per_corner) {
            out[kCornerUvOffset] = mesh.uv_per_corner[corner * 2];
            // Renderer bere v = 0 jako HORNI radek obrazku (UvOrigin::TopLeft); UV s pocatkem
            // vlevo dole se tady jednou prevrati (aplikace UV neprevraci sama).
            const float v = mesh.uv_per_corner[corner * 2 + 1];
            out[kCornerUvOffset + 1] = mesh.uv_origin == UvOrigin::BottomLeft ? 1.f - v : v;
        }
        out[kCornerBaryOffset + static_cast<int>(corner % 3)] = 1.f;      // (1,0,0), (0,1,0), (0,0,1)
    }
    updateCorners(mesh.positions, normals, mesh.triangles, mesh.triangle_count, corners);
}

void updateCorners(const float* positions, const float* normals, const uint32_t* triangles, size_t triangle_count,
                   std::vector<float>& corners) {
    for (size_t corner = 0; corner < triangle_count * 3; ++corner) {
        const uint32_t vertex = triangles[corner];
        float* out = &corners[corner * kCornerFloats];
        for (int k = 0; k < 3; ++k) {
            out[k] = positions[vertex * 3 + static_cast<uint32_t>(k)];
            out[kCornerNormalOffset + k] = normals[vertex * 3 + static_cast<uint32_t>(k)];
        }
    }
}

}  // namespace ithaca::render::detail
