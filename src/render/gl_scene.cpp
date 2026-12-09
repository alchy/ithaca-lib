// @component render
// @purpose   Shadery a buffery 3D sceny nad OpenGL 3.3 core: site po rozich se stinovanim, texturou a dratovym prekryvem, body a usecky.
// @depends   log
// @thread    gui
#include "gl_scene.h"

#include "mesh_expand.h"

#include <ithaca/log/log.h>

#include <string>

namespace ithaca::render::detail {

namespace {

// ---- shadery -------------------------------------------------------------------------------------
// Sit: poloha, normala, UV a barycentricka souradnice rohu.
const char* const kMeshVertex = R"(#version 330 core
layout(location = 0) in vec3 a_pos;
layout(location = 1) in vec3 a_normal;
layout(location = 2) in vec2 a_uv;
layout(location = 3) in vec3 a_bary;
uniform mat4 u_model;
uniform mat4 u_view;
uniform mat4 u_proj;
out vec3 v_normal;
out vec2 v_uv;
out vec3 v_bary;
out vec3 v_view_pos;
void main() {
    vec4 view_pos = u_view * u_model * vec4(a_pos, 1.0);
    v_view_pos = view_pos.xyz;
    v_normal = mat3(u_view * u_model) * a_normal;
    v_uv = a_uv;
    v_bary = a_bary;
    gl_Position = u_proj * view_pos;
}
)";

// Material: 0 = Lit, 1 = Unlit, 2 = Textured, 3 = TexturedLit, 4 = Cornea (poradi jako render::Material).
const char* const kMeshFragment = R"(#version 330 core
in vec3 v_normal;
in vec2 v_uv;
in vec3 v_bary;
in vec3 v_view_pos;
uniform int u_material;
uniform vec4 u_color;
uniform sampler2D u_texture;
uniform int u_has_texture;
uniform sampler2D u_bump_texture;
uniform int u_has_bump;
uniform float u_bump_strength;
uniform float u_specular;
uniform float u_shininess;
uniform int u_surface;
uniform int u_wire;
uniform vec4 u_wire_color;
uniform float u_wire_width;
out vec4 o_color;
void main() {
    vec4 base = u_color;
    if (u_material == 2 && u_has_texture == 1) base *= texture(u_texture, v_uv);
    if (u_material == 0) {
        // Svetlo od kamery (mirne shora zleva), obe strany povrchu: normala se otoci ke kamere.
        vec3 n = normalize(v_normal);
        vec3 to_eye = normalize(-v_view_pos);
        if (dot(n, to_eye) < 0.0) n = -n;
        vec3 light = normalize(vec3(-0.35, 0.45, 1.0));
        float diffuse = max(dot(n, light), 0.0);
        float specular = pow(max(dot(n, normalize(light + to_eye)), 0.0), 32.0) * 0.12;
        base.rgb = base.rgb * (0.30 + 0.70 * diffuse) + vec3(specular);
    } else if (u_material == 3) {
        if (u_has_texture == 1) base *= texture(u_texture, v_uv);
        if (u_surface == 1 && base.a < 0.015) discard;
        vec3 n = normalize(v_normal);
        vec3 to_eye = normalize(-v_view_pos);
        if (dot(n, to_eye) < 0.0) n = -n;
        if (u_has_bump == 1 && u_bump_strength > 0.0001) {
            vec3 dpdx = dFdx(v_view_pos);
            vec3 dpdy = dFdy(v_view_pos);
            vec2 duvdx = dFdx(v_uv);
            vec2 duvdy = dFdy(v_uv);
            float uv_det = duvdx.x * duvdy.y - duvdx.y * duvdy.x;
            if (abs(uv_det) > 1e-11) {
                vec2 texel = 1.25 / max(vec2(textureSize(u_bump_texture, 0)), vec2(1.0));
                float dhdu = texture(u_bump_texture, v_uv + vec2(texel.x, 0.0)).r -
                             texture(u_bump_texture, v_uv - vec2(texel.x, 0.0)).r;
                float dhdv = texture(u_bump_texture, v_uv + vec2(0.0, texel.y)).r -
                             texture(u_bump_texture, v_uv - vec2(0.0, texel.y)).r;
                vec3 t_raw = dpdx * duvdy.y - dpdy * duvdx.y;
                vec3 b_raw = dpdy * duvdx.x - dpdx * duvdy.x;
                if (uv_det < 0.0) {
                    t_raw = -t_raw;
                    b_raw = -b_raw;
                }
                t_raw -= n * dot(n, t_raw);
                b_raw -= n * dot(n, b_raw);
                float t_len = length(t_raw);
                float b_len = length(b_raw);
                if (t_len > 1e-7 && b_len > 1e-7) {
                    float graze = smoothstep(0.06, 0.32, clamp(dot(n, to_eye), 0.0, 1.0));
                    vec3 grad = (u_bump_strength * 5.4 * graze) * (dhdu * (t_raw / t_len) + dhdv * (b_raw / b_len));
                    float glen = length(grad);
                    if (glen > 0.65) grad *= 0.65 / glen;
                    n = normalize(n - grad);
                }
            }
        }
        vec3 key = normalize(vec3(-0.28, 0.42, 0.86));
        vec3 fill = normalize(vec3(0.48, -0.10, 0.87));
        float diffuse = 0.26 + 0.56 * pow(max(dot(n, key), 0.0), 0.88) + 0.20 * max(dot(n, fill), 0.0);
        vec3 h_key = normalize(key + to_eye);
        float spec = u_specular * pow(max(dot(n, h_key), 0.0), max(u_shininess, 1.0));
        base.rgb = base.rgb * diffuse + vec3(spec);
    } else if (u_material == 4) {
        vec3 n = normalize(v_normal);
        vec3 to_eye = normalize(-v_view_pos);
        if (dot(n, to_eye) < 0.0) n = -n;
        vec3 key = normalize(vec3(-0.28, 0.42, 0.86));
        vec3 fill = normalize(vec3(0.48, -0.10, 0.87));
        vec3 h_key = normalize(key + to_eye);
        vec3 h_fill = normalize(fill + to_eye);
        float ndotv = clamp(dot(n, to_eye), 0.0, 1.0);
        float fresnel = 0.028 + 0.972 * pow(1.0 - ndotv, 5.0);
        float spec1 = pow(max(dot(n, h_key), 0.0), 240.0) * 1.25;
        float spec2 = pow(max(dot(n, h_fill), 0.0), 60.0) * 0.14;
        float alpha = clamp(0.65 * fresnel + clamp(spec1 + spec2, 0.0, 0.95), 0.0, 0.96);
        vec3 col = mix(vec3(0.84, 0.90, 0.96), vec3(1.0), clamp((spec1 + spec2) / max(alpha, 1e-4), 0.0, 1.0));
        base = vec4(col, alpha * u_color.a);
    }
    if (u_wire == 1) {
        // Vzdalenost od nejblizsi hrany v pixelech z barycentrickych souradnic.
        vec3 per_pixel = fwidth(v_bary);
        vec3 edge_px = v_bary / max(per_pixel, vec3(1e-6));
        float distance_px = min(min(edge_px.x, edge_px.y), edge_px.z);
        float half_width = 0.5 * u_wire_width;
        float edge = 1.0 - smoothstep(half_width - 0.5, half_width + 0.5, distance_px);
        if (u_surface == 1) {
            base.rgb = mix(base.rgb, u_wire_color.rgb, edge * u_wire_color.a);
        } else {
            base = vec4(u_wire_color.rgb, u_wire_color.a * edge);
            if (base.a < 0.01) discard;
        }
    } else if (u_surface == 0) {
        discard;
    }
    o_color = base;
}
)";

// Body: ctverec kolem stredu bodu, velikost v pixelech vykreslovaci oblasti.
const char* const kPointVertex = R"(#version 330 core
layout(location = 0) in vec2 a_corner;
layout(location = 1) in vec3 a_center;
layout(location = 2) in vec4 a_color;
layout(location = 3) in float a_size;
uniform mat4 u_view;
uniform mat4 u_proj;
uniform vec2 u_viewport;
uniform float u_bias;
out vec2 v_corner;
out vec4 v_color;
out float v_size;
void main() {
    vec4 clip = u_proj * u_view * vec4(a_center, 1.0);
    v_corner = a_corner;
    v_color = a_color;
    v_size = a_size;
    if (clip.w <= 1e-6) {               // za kamerou: mimo obraz
        gl_Position = vec4(2.0, 2.0, 2.0, 1.0);
        return;
    }
    clip.xy += a_corner * (0.5 * a_size) / (0.5 * u_viewport) * clip.w;
    clip.z -= u_bias * clip.w;
    gl_Position = clip;
}
)";

const char* const kPointFragment = R"(#version 330 core
in vec2 v_corner;
in vec4 v_color;
in float v_size;
uniform int u_round;
out vec4 o_color;
void main() {
    vec4 color = v_color;
    if (u_round == 1) {
        float r = length(v_corner);
        float pixel = 2.0 / max(v_size, 1.0);           // jeden pixel v jednotkach polomeru
        if (r > 1.0) discard;
        color.a *= 1.0 - smoothstep(1.0 - pixel, 1.0, r);
        // Tmavy okraj, aby byl bod videt na svetle i tmave siti.
        float ring = smoothstep(1.0 - 3.0 * pixel, 1.0 - 2.0 * pixel, r);
        color.rgb = mix(color.rgb, color.rgb * 0.25, ring);
    }
    o_color = color;
}
)";

// Usecky: ctverec podel usecky, sirka v pixelech vykreslovaci oblasti. Konec za kamerou se
// orizne na rovinu tesne pred kamerou.
const char* const kLineVertex = R"(#version 330 core
layout(location = 0) in vec2 a_corner;
layout(location = 1) in vec3 a_from;
layout(location = 2) in vec3 a_to;
uniform mat4 u_view;
uniform mat4 u_proj;
uniform vec2 u_viewport;
uniform float u_width;
uniform float u_bias;
void main() {
    mat4 view_proj = u_proj * u_view;
    vec4 c0 = view_proj * vec4(a_from, 1.0);
    vec4 c1 = view_proj * vec4(a_to, 1.0);
    const float kNear = 1e-5;
    if (c0.w < kNear && c1.w < kNear) {
        gl_Position = vec4(2.0, 2.0, 2.0, 1.0);
        return;
    }
    if (c0.w < kNear) c0 = mix(c0, c1, (kNear - c0.w) / (c1.w - c0.w));
    if (c1.w < kNear) c1 = mix(c1, c0, (kNear - c1.w) / (c0.w - c1.w));
    vec2 half_viewport = 0.5 * u_viewport;
    vec2 s0 = c0.xy / c0.w * half_viewport;
    vec2 s1 = c1.xy / c1.w * half_viewport;
    vec2 dir = s1 - s0;
    float len = length(dir);
    dir = len > 1e-6 ? dir / len : vec2(1.0, 0.0);
    vec2 normal = vec2(-dir.y, dir.x);
    float t = 0.5 * (a_corner.x + 1.0);                 // -1..1 -> 0..1 podel usecky
    vec4 clip = mix(c0, c1, t);
    // Pulsirka kolmo k usecce a stejne prodlouzeni koncu (navazujici usecky se nerozpadnou).
    vec2 offset = normal * a_corner.y * 0.5 * u_width + dir * a_corner.x * 0.5 * u_width;
    clip.xy += offset / half_viewport * clip.w;
    clip.z -= u_bias * clip.w;
    gl_Position = clip;
}
)";

const char* const kLineFragment = R"(#version 330 core
uniform vec4 u_color;
out vec4 o_color;
void main() { o_color = u_color; }
)";

// Rohy ctverce (dva trojuhelniky) v rozsahu -1..1.
const float kQuad[12] = {-1.f, -1.f, 1.f, -1.f, 1.f, 1.f, -1.f, -1.f, 1.f, 1.f, -1.f, 1.f};

GLuint compileShader(GLenum kind, const char* source) {
    const GLuint shader = glCreateShader(kind);
    glShaderSource(shader, 1, &source, nullptr);
    glCompileShader(shader);
    GLint ok = 0;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[1024] = {};
        glGetShaderInfoLog(shader, sizeof log, nullptr, log);
        LOG_ERROR("render", "shader compile failed: %s", log);
        glDeleteShader(shader);
        return 0;
    }
    return shader;
}

GLuint linkProgram(const char* vertex, const char* fragment) {
    const GLuint vs = compileShader(GL_VERTEX_SHADER, vertex);
    const GLuint fs = compileShader(GL_FRAGMENT_SHADER, fragment);
    if (vs == 0 || fs == 0) {
        if (vs) glDeleteShader(vs);
        if (fs) glDeleteShader(fs);
        return 0;
    }
    const GLuint program = glCreateProgram();
    glAttachShader(program, vs);
    glAttachShader(program, fs);
    glLinkProgram(program);
    glDeleteShader(vs);
    glDeleteShader(fs);
    GLint ok = 0;
    glGetProgramiv(program, GL_LINK_STATUS, &ok);
    if (!ok) {
        char log[1024] = {};
        glGetProgramInfoLog(program, sizeof log, nullptr, log);
        LOG_ERROR("render", "shader link failed: %s", log);
        glDeleteProgram(program);
        return 0;
    }
    return program;
}

// Ukazatel na posun v bufferu (OpenGL ho chce jako const void*).
const void* byteOffset(size_t bytes) { return reinterpret_cast<const void*>(bytes); }

void uploadMatrices(GLint view_location, GLint proj_location, const float* view, const float* proj) {
    glUniformMatrix4fv(view_location, 1, GL_FALSE, view);
    glUniformMatrix4fv(proj_location, 1, GL_FALSE, proj);
}

}  // namespace

GlScene::~GlScene() { release(); }

void GlScene::release() {
    for (auto& entry : meshes_) {
        glDeleteVertexArrays(1, &entry.second.vao);
        glDeleteBuffers(1, &entry.second.vbo);
    }
    meshes_.clear();
    for (Program* program : {&mesh_program_, &point_program_, &line_program_}) {
        if (program->id) glDeleteProgram(program->id);
        program->id = 0;
    }
    for (GLuint* buffer : {&quad_vbo_, &point_vbo_, &line_vbo_}) {
        if (*buffer) glDeleteBuffers(1, buffer);
        *buffer = 0;
    }
    for (GLuint* vao : {&point_vao_, &line_vao_}) {
        if (*vao) glDeleteVertexArrays(1, vao);
        *vao = 0;
    }
    if (white_texture_) glDeleteTextures(1, &white_texture_);
    white_texture_ = 0;
    programs_ready_ = false;
}

Status GlScene::createMesh(uint32_t id, const MeshDesc& desc) {
    Mesh mesh;
    mesh.vertex_count = desc.vertex_count;
    mesh.triangles.assign(desc.triangles, desc.triangles + desc.triangle_count * 3);
    if (desc.normals) {
        mesh.normals.assign(desc.normals, desc.normals + desc.vertex_count * 3);
    } else {
        computeNormals(desc.positions, desc.vertex_count, desc.triangles, desc.triangle_count, mesh.normals);
    }
    buildCorners(desc, mesh.normals.data(), mesh.corners);

    glGenVertexArrays(1, &mesh.vao);
    glGenBuffers(1, &mesh.vbo);
    if (mesh.vao == 0 || mesh.vbo == 0) {
        if (mesh.vao) glDeleteVertexArrays(1, &mesh.vao);
        if (mesh.vbo) glDeleteBuffers(1, &mesh.vbo);
        return makeError(ErrorCode::Device, "createMesh: cannot create vertex buffer");
    }
    glBindVertexArray(mesh.vao);
    glBindBuffer(GL_ARRAY_BUFFER, mesh.vbo);
    glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(mesh.corners.size() * sizeof(float)), mesh.corners.data(), GL_DYNAMIC_DRAW);
    const GLsizei stride = kCornerFloats * static_cast<GLsizei>(sizeof(float));
    const int sizes[4] = {3, 3, 2, 3};
    const int offsets[4] = {0, kCornerNormalOffset, kCornerUvOffset, kCornerBaryOffset};
    for (GLuint location = 0; location < 4; ++location) {
        glEnableVertexAttribArray(location);
        glVertexAttribPointer(location, sizes[location], GL_FLOAT, GL_FALSE, stride,
                              byteOffset(static_cast<size_t>(offsets[location]) * sizeof(float)));
    }
    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    meshes_[id] = std::move(mesh);
    return okStatus();
}

Status GlScene::updatePositions(uint32_t id, const float* positions, size_t vertex_count) {
    const auto it = meshes_.find(id);
    if (it == meshes_.end()) return makeError(ErrorCode::NotFound, "updateMeshPositions: unknown mesh");
    Mesh& mesh = it->second;
    if (positions == nullptr || vertex_count != mesh.vertex_count) {
        return makeError(ErrorCode::InvalidArgument, "updateMeshPositions: vertex count differs from createMesh");
    }
    const size_t triangle_count = mesh.triangles.size() / 3;
    computeNormals(positions, vertex_count, mesh.triangles.data(), triangle_count, mesh.normals);
    updateCorners(positions, mesh.normals.data(), mesh.triangles.data(), triangle_count, mesh.corners);
    glBindBuffer(GL_ARRAY_BUFFER, mesh.vbo);
    glBufferSubData(GL_ARRAY_BUFFER, 0, static_cast<GLsizeiptr>(mesh.corners.size() * sizeof(float)), mesh.corners.data());
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    return okStatus();
}

void GlScene::destroyMesh(uint32_t id) {
    const auto it = meshes_.find(id);
    if (it == meshes_.end()) return;
    glDeleteVertexArrays(1, &it->second.vao);
    glDeleteBuffers(1, &it->second.vbo);
    meshes_.erase(it);
}

void GlScene::setupInstanced(GLuint& vao, GLuint& instance_vbo, const int* sizes, int count) {
    glGenVertexArrays(1, &vao);
    glGenBuffers(1, &instance_vbo);
    glBindVertexArray(vao);
    // Umisteni 0: roh ctverce (spolecny pro vsechny instance).
    glBindBuffer(GL_ARRAY_BUFFER, quad_vbo_);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), byteOffset(0));
    // Umisteni 1..: data instance (jedna sada na bod nebo usecku).
    glBindBuffer(GL_ARRAY_BUFFER, instance_vbo);
    int stride = 0;
    for (int i = 0; i < count; ++i) stride += sizes[i];
    size_t offset = 0;
    for (int i = 0; i < count; ++i) {
        const GLuint location = static_cast<GLuint>(i + 1);
        glEnableVertexAttribArray(location);
        glVertexAttribPointer(location, sizes[i], GL_FLOAT, GL_FALSE, stride * static_cast<GLsizei>(sizeof(float)),
                              byteOffset(offset * sizeof(float)));
        glVertexAttribDivisor(location, 1);
        offset += static_cast<size_t>(sizes[i]);
    }
    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
}

bool GlScene::ensurePrograms() {
    if (programs_ready_) return true;
    if (programs_failed_) return false;
    mesh_program_.id = linkProgram(kMeshVertex, kMeshFragment);
    point_program_.id = linkProgram(kPointVertex, kPointFragment);
    line_program_.id = linkProgram(kLineVertex, kLineFragment);
    if (mesh_program_.id == 0 || point_program_.id == 0 || line_program_.id == 0) {
        programs_failed_ = true;          // chyba je v logu; dalsi pokusy by jen opakovaly totez
        return false;
    }
    const uint8_t white[4] = {255, 255, 255, 255};
    glGenTextures(1, &white_texture_);
    glBindTexture(GL_TEXTURE_2D, white_texture_);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, white);
    glBindTexture(GL_TEXTURE_2D, 0);
    glGenBuffers(1, &quad_vbo_);
    glBindBuffer(GL_ARRAY_BUFFER, quad_vbo_);
    glBufferData(GL_ARRAY_BUFFER, sizeof kQuad, kQuad, GL_STATIC_DRAW);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    const int point_sizes[3] = {3, 4, 1};
    setupInstanced(point_vao_, point_vbo_, point_sizes, 3);
    const int line_sizes[2] = {3, 3};
    setupInstanced(line_vao_, line_vbo_, line_sizes, 2);
    programs_ready_ = true;
    return true;
}

bool GlScene::drawMesh(const DrawMesh& draw, GLuint texture, GLuint bump_texture) {
    const auto it = meshes_.find(draw.mesh.value);
    if (it == meshes_.end() || !ensurePrograms()) return false;
    const Program& p = mesh_program_;
    glUseProgram(p.id);
    glUniformMatrix4fv(p.uniform("u_model"), 1, GL_FALSE, draw.model);
    uploadMatrices(p.uniform("u_view"), p.uniform("u_proj"), draw.view, draw.proj);
    glUniform1i(p.uniform("u_material"), static_cast<int>(draw.material));
    glUniform4fv(p.uniform("u_color"), 1, draw.color);
    glUniform1i(p.uniform("u_has_texture"), texture != 0 ? 1 : 0);
    glUniform1i(p.uniform("u_texture"), 0);
    glUniform1i(p.uniform("u_has_bump"), bump_texture != 0 ? 1 : 0);
    glUniform1i(p.uniform("u_bump_texture"), 1);
    glUniform1f(p.uniform("u_bump_strength"), draw.bump_strength);
    glUniform1f(p.uniform("u_specular"), draw.specular);
    glUniform1f(p.uniform("u_shininess"), draw.shininess);
    glUniform1i(p.uniform("u_surface"), draw.surface ? 1 : 0);
    glUniform1i(p.uniform("u_wire"), draw.wireframe ? 1 : 0);
    glUniform4fv(p.uniform("u_wire_color"), 1, draw.wire_color);
    glUniform1f(p.uniform("u_wire_width"), draw.wire_width_px);

    const bool force_blend = draw.material == Material::Cornea || draw.alpha_blend;
    const GLboolean blend_was_on = glIsEnabled(GL_BLEND);
    if (force_blend) {
        if (!blend_was_on) glEnable(GL_BLEND);
        glBlendEquation(GL_FUNC_ADD);
        glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    }
    if (force_blend) glDepthMask(GL_FALSE);

    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, texture != 0 ? texture : white_texture_);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, bump_texture != 0 ? bump_texture : white_texture_);
    glBindVertexArray(it->second.vao);
    glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(it->second.triangles.size()));
    glBindVertexArray(0);
    glBindTexture(GL_TEXTURE_2D, 0);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, 0);

    if (force_blend) glDepthMask(GL_TRUE);
    if (force_blend && !blend_was_on) glDisable(GL_BLEND);
    glUseProgram(0);
    return true;
}

bool GlScene::drawPoints(const DrawPoints& draw, float viewport_width, float viewport_height) {
    if (draw.positions == nullptr || draw.count == 0 || !ensurePrograms()) return false;
    scratch_.resize(draw.count * 8);
    for (size_t i = 0; i < draw.count; ++i) {
        float* out = &scratch_[i * 8];
        for (int k = 0; k < 3; ++k) out[k] = draw.positions[i * 3 + static_cast<size_t>(k)];
        const float* color = draw.colors ? &draw.colors[i * 4] : draw.color;
        for (int k = 0; k < 4; ++k) out[3 + k] = color[k];
        out[7] = draw.sizes_px ? draw.sizes_px[i] : draw.size_px;
    }
    const Program& p = point_program_;
    glUseProgram(p.id);
    uploadMatrices(p.uniform("u_view"), p.uniform("u_proj"), draw.view, draw.proj);
    glUniform2f(p.uniform("u_viewport"), viewport_width, viewport_height);
    glUniform1f(p.uniform("u_bias"), draw.depth_bias);
    glUniform1i(p.uniform("u_round"), draw.round ? 1 : 0);
    const GLboolean depth_was_on = glIsEnabled(GL_DEPTH_TEST);
    if (!draw.depth_test) glDisable(GL_DEPTH_TEST);
    glBindBuffer(GL_ARRAY_BUFFER, point_vbo_);
    glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(scratch_.size() * sizeof(float)), scratch_.data(), GL_STREAM_DRAW);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindVertexArray(point_vao_);
    glDrawArraysInstanced(GL_TRIANGLES, 0, 6, static_cast<GLsizei>(draw.count));
    glBindVertexArray(0);
    if (!draw.depth_test && depth_was_on) glEnable(GL_DEPTH_TEST);
    glUseProgram(0);
    return true;
}

bool GlScene::drawLines(const DrawLines& draw, float viewport_width, float viewport_height) {
    if (draw.positions == nullptr || draw.segment_count == 0 || !ensurePrograms()) return false;
    const Program& p = line_program_;
    glUseProgram(p.id);
    uploadMatrices(p.uniform("u_view"), p.uniform("u_proj"), draw.view, draw.proj);
    glUniform2f(p.uniform("u_viewport"), viewport_width, viewport_height);
    glUniform1f(p.uniform("u_width"), draw.width_px);
    glUniform1f(p.uniform("u_bias"), draw.depth_bias);
    glUniform4fv(p.uniform("u_color"), 1, draw.color);
    const GLboolean depth_was_on = glIsEnabled(GL_DEPTH_TEST);
    if (!draw.depth_test) glDisable(GL_DEPTH_TEST);
    glBindBuffer(GL_ARRAY_BUFFER, line_vbo_);
    glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(draw.segment_count * 6 * sizeof(float)), draw.positions, GL_STREAM_DRAW);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindVertexArray(line_vao_);
    glDrawArraysInstanced(GL_TRIANGLES, 0, 6, static_cast<GLsizei>(draw.segment_count));
    glBindVertexArray(0);
    if (!draw.depth_test && depth_was_on) glEnable(GL_DEPTH_TEST);
    glUseProgram(0);
    return true;
}

}  // namespace ithaca::render::detail
