// @component render
// @purpose   Kresleni 3D sceny nad OpenGL 3.3 core: site po rozich, dratovy prekryv, body a usecky jako ctverce s velikosti v pixelech.
// @depends   core, render_api
// @thread    gui
//
// Vnitrni hlavicka vrstvy render; pouziva ji jen GlRenderer. Shadery a pomocne buffery vznikaji
// az pri prvnim kresleni (renderer bez 3D je nepotrebuje). Po kazdem kresleni se odvaze program
// i pole vrcholu, aby dalsi kresleni (backend ImGui) zacinalo z cisteho stavu.
#pragma once

#include "gl_headers.h"

#include <ithaca/core/result.h>
#include <ithaca/render/renderer.h>

#include <cstddef>
#include <cstdint>
#include <unordered_map>
#include <vector>

namespace ithaca::render::detail {

class GlScene {
public:
    GlScene() = default;
    ~GlScene();
    GlScene(const GlScene&) = delete;
    GlScene& operator=(const GlScene&) = delete;

    // Nahraje sit pod cislem `id` (cislo vydava renderer). Indexy uz musi byt zkontrolovane.
    // Vlakno: GUI. Chyba: Device (buffer nevznikl).
    Status createMesh(uint32_t id, const MeshDesc& mesh);
    // Nove polohy (normaly se prepocitaji). Vlakno: GUI. Chyba: NotFound, InvalidArgument.
    Status updatePositions(uint32_t id, const float* positions, size_t vertex_count);
    // Zrusi sit. Vlakno: GUI. Chybu nehlasi.
    void destroyMesh(uint32_t id);
    // Pocet zivych siti. Vlakno: GUI. Chybu nehlasi.
    int meshCount() const { return static_cast<int>(meshes_.size()); }
    // true = sit s timto cislem existuje. Vlakno: GUI. Chybu nehlasi.
    bool hasMesh(uint32_t id) const { return meshes_.find(id) != meshes_.end(); }

    // Kresleni; `texture` a `bump_texture` jsou jmena textur OpenGL (0 = zadna), `viewport_*` rozmer
    // prave nastavene vykreslovaci oblasti v pixelech. Vraci true, kdyz se neco kreslilo. Vlakno: GUI.
    bool drawMesh(const DrawMesh& draw, GLuint texture, GLuint bump_texture = 0);
    bool drawPoints(const DrawPoints& draw, float viewport_width, float viewport_height);
    bool drawLines(const DrawLines& draw, float viewport_width, float viewport_height);

    // Uvolni vse (site, shadery, buffery). Vlakno: GUI. Chybu nehlasi.
    void release();

private:
    struct Mesh {
        GLuint vao = 0;
        GLuint vbo = 0;
        size_t vertex_count = 0;
        std::vector<uint32_t> triangles;
        std::vector<float>    corners;        // prokladany buffer rohu (mesh_expand.h)
        std::vector<float>    normals;        // pracovni pole normal
    };
    struct Program {
        GLuint id = 0;
        // Misto uniformy podle jmena (-1 = shader ji nepouziva).
        GLint uniform(const char* name) const { return glGetUniformLocation(id, name); }
    };

    bool ensurePrograms();
    void setupInstanced(GLuint& vao, GLuint& instance_vbo, const int* sizes, int count);

    std::unordered_map<uint32_t, Mesh> meshes_;
    bool   programs_ready_ = false;
    bool   programs_failed_ = false;
    Program mesh_program_;
    Program point_program_;
    Program line_program_;
    GLuint white_texture_ = 0;                 // 1 x 1 bila: vazana misto chybejici textury (sampler nesmi byt prazdny)
    GLuint quad_vbo_ = 0;                      // 6 rohu ctverce (dva trojuhelniky)
    GLuint point_vao_ = 0;
    GLuint point_vbo_ = 0;                     // instance bodu: poloha 3, barva 4, velikost 1
    GLuint line_vao_ = 0;
    GLuint line_vbo_ = 0;                      // instance usecek: zacatek 3, konec 3
    std::vector<float> scratch_;               // sestaveni instanci bodu bez alokace kazdy snimek
};

}  // namespace ithaca::render::detail
