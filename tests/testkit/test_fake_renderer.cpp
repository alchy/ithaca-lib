// @component testkit-tests
// @purpose   Test falesneho rendereru: textury, oblasti, cile, chyby, pocitadla zdroju a zaznam volani.
// @depends   testkit, render_api, io
// @thread    gui
#include <doctest.h>

#include <ithaca/io/image.h>
#include <ithaca/render/renderer.h>
#include <ithaca/testkit/fake_renderer.h>

#include <string>

using namespace ithaca;

namespace {

// Obrazek RGBA vyplneny jednou barvou.
io::Image solid(int width, int height, uint8_t value) {
    io::Image image = io::makeImage(width, height, io::PixelFormat::Rgba8);
    for (uint8_t& byte : image.pixels) byte = value;
    return image;
}

}  // namespace

TEST_CASE("FakeRenderer: textura vznikne, zmeni se po castech a zanikne") {
    testkit::FakeRenderer renderer;
    const Result<render::TextureId> created = renderer.createTexture(solid(8, 4, 10));
    REQUIRE(created.ok());
    const render::TextureId texture = created.value();
    CHECK(texture.valid());
    CHECK(renderer.textureSize(texture).width == 8);
    CHECK(renderer.textureSize(texture).height == 4);
    CHECK(renderer.stats().textures == 1);
    CHECK(renderer.stats().texture_bytes == 8u * 4u * 4u);

    // Oblast 2x2 s levym hornim rohem v (3, 1).
    CHECK(renderer.updateTextureRegion(texture, 3, 1, solid(2, 2, 200)).ok());
    const io::Image* pixels = renderer.pixelsOf(texture);
    REQUIRE(pixels != nullptr);
    CHECK(pixels->pixels[static_cast<size_t>(1 * pixels->stride + 3 * 4)] == 200);
    CHECK(pixels->pixels[static_cast<size_t>(2 * pixels->stride + 4 * 4)] == 200);
    CHECK(pixels->pixels[static_cast<size_t>(0 * pixels->stride + 3 * 4)] == 10);       // radek nad oblasti
    CHECK(pixels->pixels[static_cast<size_t>(1 * pixels->stride + 5 * 4)] == 10);       // sloupec za oblasti

    // Cela aktualizace smi zmenit rozmer pod stejnym cislem.
    CHECK(renderer.updateTexture(texture, solid(16, 16, 7)).ok());
    CHECK(renderer.textureSize(texture).width == 16);
    CHECK(renderer.stats().textures == 1);

    renderer.destroyTexture(texture);
    CHECK(renderer.stats().textures == 0);
    CHECK(renderer.textureSize(texture).width == 0);
    CHECK(renderer.count("createTexture") == 1);
    CHECK(renderer.count("updateTextureRegion") == 1);
    CHECK(renderer.count("updateTexture") == 1);
    CHECK(renderer.count("destroyTexture") == 1);
    CHECK(renderer.stats().uploads == 3);
}

TEST_CASE("FakeRenderer: chyby se vraceji hodnotou") {
    testkit::FakeRenderer renderer;
    CHECK(renderer.createTexture(io::Image{}).error().code == ErrorCode::InvalidArgument);
    CHECK(renderer.updateTexture(render::TextureId{99}, solid(2, 2, 0)).code == ErrorCode::NotFound);

    const render::TextureId texture = renderer.createTexture(solid(4, 4, 0)).value();
    CHECK(renderer.updateTextureRegion(texture, 3, 3, solid(2, 2, 0)).code == ErrorCode::InvalidArgument);    // presahuje
    CHECK(renderer.updateTextureRegion(texture, -1, 0, solid(2, 2, 0)).code == ErrorCode::InvalidArgument);
    CHECK(renderer.updateTextureRegion(texture, 0, 0, io::makeImage(2, 2, io::PixelFormat::Gray8)).code == ErrorCode::InvalidArgument);
    CHECK(renderer.createTarget(0, 10, false).error().code == ErrorCode::InvalidArgument);
    const float clear[4] = {0.f, 0.f, 0.f, 1.f};
    CHECK(renderer.beginTarget(render::TargetId{99}, clear).code == ErrorCode::NotFound);
    renderer.destroyTexture(render::TextureId{12345});            // nezname cislo se ignoruje
    CHECK(renderer.stats().textures == 1);
}

TEST_CASE("FakeRenderer: cil kresleni mimo obrazovku") {
    testkit::FakeRenderer renderer;
    const Result<render::TargetId> created = renderer.createTarget(32, 16, true);
    REQUIRE(created.ok());
    const render::TargetId target = created.value();
    CHECK(renderer.stats().targets == 1);
    CHECK(renderer.stats().textures == 0);                        // textura cile se mezi textury nepocita
    const render::TextureId color = renderer.targetTexture(target);
    CHECK(color.valid());
    CHECK(renderer.textureSize(color).width == 32);

    const float clear[4] = {0.f, 0.f, 0.f, 1.f};
    CHECK(renderer.beginTarget(target, clear).ok());
    CHECK(renderer.beginTarget(target, clear).code == ErrorCode::Busy);      // cile se nevnoruji
    renderer.endTarget();
    CHECK(renderer.beginTarget(target, clear).ok());
    renderer.endTarget();

    CHECK(renderer.resizeTarget(target, 64, 48).ok());
    const Result<io::Image> image = renderer.readTarget(target);
    REQUIRE(image.ok());
    CHECK(image.value().width == 64);
    CHECK(image.value().height == 48);

    renderer.destroyTexture(color);                               // texturu cile nejde zrusit zvlast
    CHECK(renderer.targetTexture(target).valid());
    renderer.destroyTarget(target);
    CHECK(renderer.stats().targets == 0);
    CHECK(renderer.readTarget(target).error().code == ErrorCode::NotFound);
}

TEST_CASE("FakeRenderer: site, deformace a kresleni se zaznamenaji, zdroje se pocitaji") {
    testkit::FakeRenderer renderer;
    const float positions[9] = {0.f, 0.f, 0.f, 1.f, 0.f, 0.f, 0.f, 1.f, 0.f};
    const uint32_t triangle[3] = {0, 1, 2};
    const float uv[6] = {0.f, 0.f, 1.f, 0.f, 0.f, 1.f};
    render::MeshDesc desc;
    desc.positions = positions;
    desc.vertex_count = 3;
    desc.triangles = triangle;
    desc.triangle_count = 1;
    desc.uv_per_corner = uv;
    const Result<render::MeshId> created = renderer.createMesh(desc);
    REQUIRE(created.ok());
    const render::MeshId mesh = created.value();
    CHECK(renderer.stats().meshes == 1);
    CHECK(renderer.calls.back() == "createMesh " + std::to_string(mesh.value) + " v=3 t=1 uv=1");

    const uint32_t bad[3] = {0, 1, 3};
    desc.triangles = bad;
    CHECK(renderer.createMesh(desc).error().code == ErrorCode::InvalidArgument);

    const float moved[9] = {0.f, 0.f, 1.f, 1.f, 0.f, 1.f, 0.f, 1.f, 1.f};
    CHECK(renderer.updateMeshPositions(mesh, moved, 3).ok());
    CHECK((*renderer.meshPositions(mesh))[2] == 1.f);
    CHECK(renderer.updateMeshPositions(mesh, moved, 2).code == ErrorCode::InvalidArgument);
    CHECK(renderer.updateMeshPositions(render::MeshId{999}, moved, 3).code == ErrorCode::NotFound);

    renderer.setViewport(0, 0, 16, 16);
    render::DrawMesh draw;
    draw.mesh = mesh;
    draw.wireframe = true;
    renderer.drawMesh(draw);
    render::DrawPoints points;
    points.positions = positions;
    points.count = 3;
    renderer.drawPoints(points);
    render::DrawLines lines;
    lines.positions = positions;
    lines.segment_count = 1;
    renderer.drawLines(lines);
    CHECK(renderer.count("setViewport") == 1);
    CHECK(renderer.count("drawMesh") == 1);
    CHECK(renderer.count("drawPoints") == 1);
    CHECK(renderer.count("drawLines") == 1);
    CHECK(renderer.stats().draw_calls == 3);

    renderer.destroyMesh(mesh);
    CHECK(renderer.stats().meshes == 0);
    CHECK(renderer.meshPositions(mesh) == nullptr);
}
