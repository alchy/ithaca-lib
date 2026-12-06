// @component render-tests
// @purpose   Prekladany priklad ze stranky docs/api/render.md: textura, nahrani oblasti a cil mimo obrazovku pres IRenderer.
// @depends   render_api, io
// @thread    gui
#include <doctest.h>

// [example]
#include <ithaca/io/image.h>
#include <ithaca/render/memory_renderer.h>
#include <ithaca/render/renderer.h>

using namespace ithaca;

// Kod pise proti rozhrani IRenderer: stejne funguje nad OpenGL (render::createOpenGlRenderer)
// i bez grafiky (render::MemoryRenderer) - proto jde otestovat bez okna.
static Status drawPreview(render::IRenderer& renderer, render::TextureId& texture_out) {
    // 1. Textura z obrazku v pameti.
    const io::Image canvas = io::makeImage(256, 256, io::PixelFormat::Rgba8);
    Result<render::TextureId> texture = renderer.createTexture(canvas);
    if (!texture.ok()) return texture.error();
    texture_out = texture.value();

    // 2. Prubezna zmena: jen pruh 256 x 16 pixelu od radku 32 (zbytek textury zustava).
    io::Image strip = io::makeImage(256, 16, io::PixelFormat::Rgba8);
    for (uint8_t& byte : strip.pixels) byte = 255;
    const Status updated = renderer.updateTextureRegion(texture_out, 0, 32, strip);
    if (!updated.ok()) return updated;

    // 3. Kresleni mimo obrazovku a precteni vysledku jako obrazku (nahled, test).
    Result<render::TargetId> target = renderer.createTarget(128, 128, false);
    if (!target.ok()) return target.error();
    const float clear[4] = {0.f, 0.f, 0.f, 1.f};
    const Status began = renderer.beginTarget(target.value(), clear);
    if (!began.ok()) return began;
    // ... sem patri kresleni (view3d::Viewport, backend rozhrani) ...
    renderer.endTarget();
    const Result<io::Image> image = renderer.readTarget(target.value());
    renderer.destroyTarget(target.value());
    return image.ok() ? okStatus() : image.error();
}
// [/example]

TEST_CASE("priklad ze stranky docs/api/render.md") {
    render::MemoryRenderer renderer;
    render::TextureId texture;
    const Status status = drawPreview(renderer, texture);
    CHECK_MESSAGE(status.ok(), errorText(status));
    const io::Image* pixels = renderer.pixelsOf(texture);
    REQUIRE(pixels != nullptr);
    CHECK(pixels->pixels[static_cast<size_t>(31 * pixels->stride)] == 0);       // nad pruhem
    CHECK(pixels->pixels[static_cast<size_t>(32 * pixels->stride)] == 255);     // v pruhu
    CHECK(pixels->pixels[static_cast<size_t>(48 * pixels->stride)] == 0);       // pod pruhem
    renderer.destroyTexture(texture);
    CHECK(renderer.stats().textures == 0);
    CHECK(renderer.stats().targets == 0);
}
