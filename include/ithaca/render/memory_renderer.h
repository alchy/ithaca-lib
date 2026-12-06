// @component render_api
// @purpose   Renderer bez grafiky (MemoryRenderer): textury, site a cile drzi v pameti, hlida argumenty a pocita zdroje.
// @depends   -
// @thread    gui
//
// K cemu je: beh aplikace bez okna (gui::runHeadless) a zaklad testkit::FakeRenderer. Chova se jako
// skutecny renderer ve vsem, co jde overit bez grafiky: vydava cisla, kontroluje rozmery a format,
// uklada pixely textur (test tak vidi, co se nahralo) a pocita zive zdroje. Nic nekresli - cil
// kresleni zustava cerny.
//
// Cela trida je v hlavicce, aby ji slo pouzit i s vypnutym GUI (cil ithaca::render_api).
#pragma once

#include <ithaca/render/renderer.h>

#include <cstring>
#include <unordered_map>
#include <vector>

namespace ithaca::render {

class MemoryRenderer : public IRenderer {
public:
    // ---- textury ---------------------------------------------------------------------------------
    // Popis u IRenderer::createTexture. Vlakno: jedno (vlastnik). Chyba: InvalidArgument.
    Result<TextureId> createTexture(const io::Image& image, const TextureOptions& options = {}) override {
        (void)options;
        if (!image.valid()) return makeError(ErrorCode::InvalidArgument, "createTexture: invalid image");
        const TextureId id{next_id_++};
        textures_[id.value] = tight(image);
        ++live_textures_;
        countUpload(image);
        return id;
    }
    // Popis u IRenderer::updateTexture. Vlakno: jedno (vlastnik). Chyba: NotFound, InvalidArgument.
    Status updateTexture(TextureId id, const io::Image& image) override {
        const auto it = textures_.find(id.value);
        if (it == textures_.end() || isTargetTexture(id)) return makeError(ErrorCode::NotFound, "updateTexture: unknown texture");
        if (!image.valid()) return makeError(ErrorCode::InvalidArgument, "updateTexture: invalid image");
        it->second = tight(image);
        countUpload(image);
        return okStatus();
    }
    // Popis u IRenderer::updateTextureRegion. Vlakno: jedno (vlastnik). Chyba: NotFound, InvalidArgument.
    Status updateTextureRegion(TextureId id, int x, int y, const io::Image& part) override {
        const auto it = textures_.find(id.value);
        if (it == textures_.end() || isTargetTexture(id)) return makeError(ErrorCode::NotFound, "updateTextureRegion: unknown texture");
        if (!part.valid()) return makeError(ErrorCode::InvalidArgument, "updateTextureRegion: invalid image");
        io::Image& texture = it->second;
        if (part.format != texture.format) return makeError(ErrorCode::InvalidArgument, "updateTextureRegion: pixel format differs");
        if (x < 0 || y < 0 || x + part.width > texture.width || y + part.height > texture.height) {
            return makeError(ErrorCode::InvalidArgument, "updateTextureRegion: region outside the texture");
        }
        const size_t pixel = static_cast<size_t>(io::bytesPerPixel(part.format));
        for (int row = 0; row < part.height; ++row) {
            std::memcpy(&texture.pixels[static_cast<size_t>(y + row) * static_cast<size_t>(texture.stride) + static_cast<size_t>(x) * pixel],
                        &part.pixels[static_cast<size_t>(row) * static_cast<size_t>(part.stride)],
                        static_cast<size_t>(part.width) * pixel);
        }
        countUpload(part);
        return okStatus();
    }
    // Popis u IRenderer::destroyTexture. Vlakno: jedno (vlastnik). Chybu nehlasi.
    void destroyTexture(TextureId id) override {
        if (isTargetTexture(id)) return;
        if (textures_.erase(id.value) > 0) --live_textures_;
    }
    // Popis u IRenderer::textureSize. Vlakno: jedno (vlastnik). Chybu nehlasi.
    PixelSize textureSize(TextureId id) const override {
        const auto it = textures_.find(id.value);
        if (it == textures_.end()) return {};
        return {it->second.width, it->second.height};
    }

    // ---- site ------------------------------------------------------------------------------------
    // Popis u IRenderer::createMesh; polohy si zkopiruje (meshPositions). Vlakno: jedno (vlastnik).
    // Chyba: InvalidArgument.
    Result<MeshId> createMesh(const MeshDesc& mesh) override {
        if (mesh.positions == nullptr || mesh.vertex_count == 0) return makeError(ErrorCode::InvalidArgument, "createMesh: no positions");
        if (mesh.triangles == nullptr || mesh.triangle_count == 0) return makeError(ErrorCode::InvalidArgument, "createMesh: no triangles");
        for (size_t i = 0; i < mesh.triangle_count * 3; ++i) {
            if (mesh.triangles[i] >= mesh.vertex_count) return makeError(ErrorCode::InvalidArgument, "createMesh: triangle index out of range");
        }
        StoredMesh stored;
        stored.positions.assign(mesh.positions, mesh.positions + mesh.vertex_count * 3);
        stored.triangle_count = mesh.triangle_count;
        stored.has_uv = mesh.uv_per_corner != nullptr;
        const MeshId id{next_id_++};
        meshes_[id.value] = std::move(stored);
        return id;
    }
    // Popis u IRenderer::updateMeshPositions. Vlakno: jedno (vlastnik). Chyba: NotFound, InvalidArgument.
    Status updateMeshPositions(MeshId id, const float* positions, size_t vertex_count) override {
        const auto it = meshes_.find(id.value);
        if (it == meshes_.end()) return makeError(ErrorCode::NotFound, "updateMeshPositions: unknown mesh");
        if (positions == nullptr || vertex_count * 3 != it->second.positions.size()) {
            return makeError(ErrorCode::InvalidArgument, "updateMeshPositions: vertex count differs from createMesh");
        }
        it->second.positions.assign(positions, positions + vertex_count * 3);
        return okStatus();
    }
    // Popis u IRenderer::destroyMesh. Vlakno: jedno (vlastnik). Chybu nehlasi.
    void destroyMesh(MeshId id) override { meshes_.erase(id.value); }
    // Popis u IRenderer::drawMesh; jen pocita kresleni. Vlakno: jedno (vlastnik). Chybu nehlasi.
    void drawMesh(const DrawMesh& draw) override {
        if (meshes_.find(draw.mesh.value) != meshes_.end()) ++draw_calls_;
    }
    // Popis u IRenderer::drawPoints; jen pocita kresleni. Vlakno: jedno (vlastnik). Chybu nehlasi.
    void drawPoints(const DrawPoints& draw) override {
        if (draw.positions != nullptr && draw.count > 0) ++draw_calls_;
    }
    // Popis u IRenderer::drawLines; jen pocita kresleni. Vlakno: jedno (vlastnik). Chybu nehlasi.
    void drawLines(const DrawLines& draw) override {
        if (draw.positions != nullptr && draw.segment_count > 0) ++draw_calls_;
    }

    // ---- cile --------------------------------------------------------------------------------------
    // Popis u IRenderer::createTarget. Vlakno: jedno (vlastnik). Chyba: InvalidArgument.
    Result<TargetId> createTarget(int width, int height, bool depth) override {
        (void)depth;
        if (width <= 0 || height <= 0) return makeError(ErrorCode::InvalidArgument, "createTarget: size must be positive");
        const TextureId color{next_id_++};
        textures_[color.value] = io::makeImage(width, height, io::PixelFormat::Rgba8);
        const TargetId id{next_id_++};
        targets_[id.value] = color;
        return id;
    }
    // Popis u IRenderer::resizeTarget. Vlakno: jedno (vlastnik). Chyba: NotFound, InvalidArgument.
    Status resizeTarget(TargetId id, int width, int height) override {
        const auto it = targets_.find(id.value);
        if (it == targets_.end()) return makeError(ErrorCode::NotFound, "resizeTarget: unknown target");
        if (width <= 0 || height <= 0) return makeError(ErrorCode::InvalidArgument, "resizeTarget: size must be positive");
        textures_[it->second.value] = io::makeImage(width, height, io::PixelFormat::Rgba8);
        return okStatus();
    }
    // Popis u IRenderer::destroyTarget. Vlakno: jedno (vlastnik). Chybu nehlasi.
    void destroyTarget(TargetId id) override {
        const auto it = targets_.find(id.value);
        if (it == targets_.end()) return;
        if (open_target_ == id.value) open_target_ = 0;
        textures_.erase(it->second.value);
        targets_.erase(it);
    }
    // Popis u IRenderer::beginTarget. Vlakno: jedno (vlastnik). Chyba: NotFound, Busy.
    Status beginTarget(TargetId id, const float clear_rgba[4]) override {
        (void)clear_rgba;
        if (targets_.find(id.value) == targets_.end()) return makeError(ErrorCode::NotFound, "beginTarget: unknown target");
        if (open_target_ != 0) return makeError(ErrorCode::Busy, "beginTarget: another target is open");
        open_target_ = id.value;
        return okStatus();
    }
    // Popis u IRenderer::endTarget. Vlakno: jedno (vlastnik). Chybu nehlasi.
    void endTarget() override { open_target_ = 0; }
    // Popis u IRenderer::targetTexture. Vlakno: jedno (vlastnik). Chybu nehlasi.
    TextureId targetTexture(TargetId id) const override {
        const auto it = targets_.find(id.value);
        return it == targets_.end() ? TextureId{} : it->second;
    }
    // Popis u IRenderer::readTarget; obrazek je cerny (nic se nekresli). Vlakno: jedno. Chyba: NotFound.
    Result<io::Image> readTarget(TargetId id) override {
        const auto it = targets_.find(id.value);
        if (it == targets_.end()) return makeError(ErrorCode::NotFound, "readTarget: unknown target");
        return textures_[it->second.value];
    }

    // ---- obrazovka a stavy ---------------------------------------------------------------------------
    // Popis u IRenderer::beginFrame; jen pocita snimky. Vlakno: jedno (vlastnik). Chybu nehlasi.
    void beginFrame(int width, int height, const float clear_rgba[4]) override {
        (void)width;
        (void)height;
        (void)clear_rgba;
        open_target_ = 0;
        ++frames_;
    }
    // Popis u IRenderer::setViewport; nic nedela. Vlakno: jedno (vlastnik). Chybu nehlasi.
    void setViewport(int x, int y, int width, int height) override {
        (void)x;
        (void)y;
        (void)width;
        (void)height;
    }
    // Popis u IRenderer::setBlend; nic nedela. Vlakno: jedno (vlastnik). Chybu nehlasi.
    void setBlend(BlendMode mode) override { (void)mode; }
    // Popis u IRenderer::setDepthTest; nic nedela. Vlakno: jedno (vlastnik). Chybu nehlasi.
    void setDepthTest(bool enabled) override { (void)enabled; }
    // Popis u IRenderer::stats. Vlakno: jedno (vlastnik). Chybu nehlasi.
    RendererStats stats() const override {
        RendererStats out;
        out.textures = live_textures_;
        out.targets = static_cast<int>(targets_.size());
        for (const auto& entry : textures_) {
            if (isTargetTexture(TextureId{entry.first})) continue;
            out.texture_bytes += static_cast<uint64_t>(entry.second.stride) * static_cast<uint64_t>(entry.second.height);
        }
        out.uploads = uploads_;
        out.uploaded_bytes = uploaded_bytes_;
        out.meshes = static_cast<int>(meshes_.size());
        out.draw_calls = draw_calls_;
        return out;
    }

    // ---- navic pro testy -------------------------------------------------------------------------------
    // Pixely textury tak, jak je renderer drzi (radky bez mezer). Vlakno: jedno (vlastnik).
    // Chybu nehlasi (nezname cislo = nullptr).
    const io::Image* pixelsOf(TextureId id) const {
        const auto it = textures_.find(id.value);
        return it == textures_.end() ? nullptr : &it->second;
    }
    // Polohy site tak, jak je renderer drzi (3 na vrchol). Vlakno: jedno (vlastnik).
    // Chybu nehlasi (nezname cislo = nullptr).
    const std::vector<float>* meshPositions(MeshId id) const {
        const auto it = meshes_.find(id.value);
        return it == meshes_.end() ? nullptr : &it->second.positions;
    }
    // Kolikrat se volal beginFrame. Vlakno: jedno (vlastnik). Chybu nehlasi.
    uint64_t frames() const { return frames_; }

private:
    // Kopie obrazku s radky bez mezer (stride = sirka * bajty na pixel).
    static io::Image tight(const io::Image& image) {
        io::Image out = io::makeImage(image.width, image.height, image.format);
        const size_t row_bytes = static_cast<size_t>(out.stride);
        for (int row = 0; row < image.height; ++row) {
            std::memcpy(&out.pixels[static_cast<size_t>(row) * row_bytes],
                        &image.pixels[static_cast<size_t>(row) * static_cast<size_t>(image.stride)], row_bytes);
        }
        return out;
    }
    bool isTargetTexture(TextureId id) const {
        for (const auto& entry : targets_) {
            if (entry.second.value == id.value) return true;
        }
        return false;
    }
    void countUpload(const io::Image& image) {
        ++uploads_;
        uploaded_bytes_ += static_cast<uint64_t>(image.width) * static_cast<uint64_t>(image.height) *
                           static_cast<uint64_t>(io::bytesPerPixel(image.format));
    }

    struct StoredMesh {
        std::vector<float> positions;
        size_t triangle_count = 0;
        bool   has_uv = false;
    };

    std::unordered_map<uint32_t, io::Image> textures_;
    std::unordered_map<uint32_t, StoredMesh> meshes_;
    uint64_t draw_calls_ = 0;
    std::unordered_map<uint32_t, TextureId> targets_;     // cil -> jeho barevna textura
    uint32_t next_id_ = 1;
    uint32_t open_target_ = 0;
    int      live_textures_ = 0;
    uint64_t uploads_ = 0;
    uint64_t uploaded_bytes_ = 0;
    uint64_t frames_ = 0;
};

}  // namespace ithaca::render
