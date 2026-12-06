// @component testkit
// @purpose   Falesny renderer pro testy bez okna: zaznamenava volani a drzi pixely textur v pameti.
// @depends   render_api
// @thread    gui
//
// FakeRenderer = render::MemoryRenderer + zaznam volani. Test tak overi logiku nad rendererem
// (fronta aktualizaci obrazku, rozpocet nahravani, unik zdroju) bez grafickeho kontextu:
//
//   testkit::FakeRenderer renderer;
//   ... kod pod testem ...
//   CHECK(renderer.count("updateTextureRegion") == 4);       // kolik pruhu se nahralo
//   CHECK(renderer.stats().textures == 0);                   // nic neuniklo
//   CHECK(renderer.pixelsOf(texture)->pixels[0] == 255);     // co v texture skutecne je
#pragma once

#include <ithaca/render/memory_renderer.h>

#include <cstdarg>
#include <cstdio>
#include <string>
#include <vector>

namespace ithaca::testkit {

class FakeRenderer final : public render::MemoryRenderer {
public:
    // Zaznam volani v poradi, jeden radek na volani: "updateTextureRegion 3 0,64 256x64".
    std::vector<std::string> calls;

    // Kolik zaznamenanych volani zacina danym jmenem funkce. Vlakno: jedno (vlastnik). Chybu nehlasi.
    int count(const std::string& function) const {
        int found = 0;
        for (const std::string& call : calls) {
            if (call.compare(0, function.size(), function) == 0 &&
                (call.size() == function.size() || call[function.size()] == ' ')) ++found;
        }
        return found;
    }
    // Smaze zaznam volani (zdroje zustavaji). Vlakno: jedno (vlastnik). Chybu nehlasi.
    void clearCalls() { calls.clear(); }

    // Zaznamena volani a preda ho MemoryRenderer. Vlakno: jedno (vlastnik). Chyby jako IRenderer.
    Result<render::TextureId> createTexture(const io::Image& image, const render::TextureOptions& options = {}) override {
        Result<render::TextureId> result = MemoryRenderer::createTexture(image, options);
        note("createTexture %u %dx%d", result.ok() ? result.value().value : 0u, image.width, image.height);
        return result;
    }
    // Zaznamena volani a preda ho MemoryRenderer. Vlakno: jedno (vlastnik). Chyby jako IRenderer.
    Status updateTexture(render::TextureId id, const io::Image& image) override {
        note("updateTexture %u %dx%d", id.value, image.width, image.height);
        return MemoryRenderer::updateTexture(id, image);
    }
    // Zaznamena volani a preda ho MemoryRenderer. Vlakno: jedno (vlastnik). Chyby jako IRenderer.
    Status updateTextureRegion(render::TextureId id, int x, int y, const io::Image& part) override {
        note("updateTextureRegion %u %d,%d %dx%d", id.value, x, y, part.width, part.height);
        return MemoryRenderer::updateTextureRegion(id, x, y, part);
    }
    // Zaznamena volani a preda ho MemoryRenderer. Vlakno: jedno (vlastnik). Chybu nehlasi.
    void destroyTexture(render::TextureId id) override {
        note("destroyTexture %u", id.value);
        MemoryRenderer::destroyTexture(id);
    }
    // Zaznamena volani a preda ho MemoryRenderer. Vlakno: jedno (vlastnik). Chyby jako IRenderer.
    Result<render::MeshId> createMesh(const render::MeshDesc& mesh) override {
        Result<render::MeshId> result = MemoryRenderer::createMesh(mesh);
        note("createMesh %u v=%zu t=%zu uv=%d", result.ok() ? result.value().value : 0u, mesh.vertex_count, mesh.triangle_count,
             mesh.uv_per_corner ? 1 : 0);
        return result;
    }
    // Zaznamena volani a preda ho MemoryRenderer. Vlakno: jedno (vlastnik). Chyby jako IRenderer.
    Status updateMeshPositions(render::MeshId id, const float* positions, size_t vertex_count) override {
        note("updateMeshPositions %u v=%zu", id.value, vertex_count);
        return MemoryRenderer::updateMeshPositions(id, positions, vertex_count);
    }
    // Zaznamena volani a preda ho MemoryRenderer. Vlakno: jedno (vlastnik). Chybu nehlasi.
    void destroyMesh(render::MeshId id) override {
        note("destroyMesh %u", id.value);
        MemoryRenderer::destroyMesh(id);
    }
    // Zaznamena volani ("drawMesh <id> <material> wire=<0|1>") a preda ho MemoryRenderer.
    // Vlakno: jedno (vlastnik). Chybu nehlasi.
    void drawMesh(const render::DrawMesh& draw) override {
        static const char* const kMaterials[] = {"lit", "unlit", "textured"};
        note("drawMesh %u %s wire=%d", draw.mesh.value, kMaterials[static_cast<int>(draw.material) % 3], draw.wireframe ? 1 : 0);
        MemoryRenderer::drawMesh(draw);
    }
    // Zaznamena volani a preda ho MemoryRenderer. Vlakno: jedno (vlastnik). Chybu nehlasi.
    void drawPoints(const render::DrawPoints& draw) override {
        note("drawPoints n=%zu depth=%d", draw.count, draw.depth_test ? 1 : 0);
        MemoryRenderer::drawPoints(draw);
    }
    // Zaznamena volani a preda ho MemoryRenderer. Vlakno: jedno (vlastnik). Chybu nehlasi.
    void drawLines(const render::DrawLines& draw) override {
        note("drawLines n=%zu", draw.segment_count);
        MemoryRenderer::drawLines(draw);
    }
    // Zaznamena volani ("setViewport x,y wxh") a preda ho MemoryRenderer. Vlakno: jedno (vlastnik).
    // Chybu nehlasi.
    void setViewport(int x, int y, int width, int height) override {
        note("setViewport %d,%d %dx%d", x, y, width, height);
        MemoryRenderer::setViewport(x, y, width, height);
    }
    // Zaznamena volani a preda ho MemoryRenderer. Vlakno: jedno (vlastnik). Chyby jako IRenderer.
    Result<render::TargetId> createTarget(int width, int height, bool depth) override {
        Result<render::TargetId> result = MemoryRenderer::createTarget(width, height, depth);
        note("createTarget %u %dx%d depth=%d", result.ok() ? result.value().value : 0u, width, height, depth ? 1 : 0);
        return result;
    }
    // Zaznamena volani a preda ho MemoryRenderer. Vlakno: jedno (vlastnik). Chyby jako IRenderer.
    Status resizeTarget(render::TargetId id, int width, int height) override {
        note("resizeTarget %u %dx%d", id.value, width, height);
        return MemoryRenderer::resizeTarget(id, width, height);
    }
    // Zaznamena volani a preda ho MemoryRenderer. Vlakno: jedno (vlastnik). Chybu nehlasi.
    void destroyTarget(render::TargetId id) override {
        note("destroyTarget %u", id.value);
        MemoryRenderer::destroyTarget(id);
    }
    // Zaznamena volani a preda ho MemoryRenderer. Vlakno: jedno (vlastnik). Chyby jako IRenderer.
    Status beginTarget(render::TargetId id, const float clear_rgba[4]) override {
        note("beginTarget %u", id.value);
        return MemoryRenderer::beginTarget(id, clear_rgba);
    }
    // Zaznamena volani a preda ho MemoryRenderer. Vlakno: jedno (vlastnik). Chybu nehlasi.
    void endTarget() override {
        note("endTarget");
        MemoryRenderer::endTarget();
    }
    // Zaznamena volani a preda ho MemoryRenderer. Vlakno: jedno (vlastnik). Chyby jako IRenderer.
    Result<io::Image> readTarget(render::TargetId id) override {
        note("readTarget %u", id.value);
        return MemoryRenderer::readTarget(id);
    }
    // Zaznamena volani a preda ho MemoryRenderer. Vlakno: jedno (vlastnik). Chybu nehlasi.
    void beginFrame(int width, int height, const float clear_rgba[4]) override {
        note("beginFrame %dx%d", width, height);
        MemoryRenderer::beginFrame(width, height, clear_rgba);
    }

private:
#if defined(__GNUC__) || defined(__clang__)
    __attribute__((format(printf, 2, 3)))
#endif
    void note(const char* format, ...) {
        char line[200];
        va_list args;
        va_start(args, format);
        std::vsnprintf(line, sizeof line, format, args);
        va_end(args);
        calls.emplace_back(line);
    }
};

}  // namespace ithaca::testkit
