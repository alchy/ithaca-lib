// @component view3d-tests
// @purpose   Test kresleni viewportu se skrytym oknem: render do obrazku (orientace, jedno oko), split-screen kresli dve poloviny s paralaxou a prohozenim oci, obraz v okne neni prevraceny, unik zdroju.
// @depends   gui, io, view3d_core
// @thread    gui
//
// Test ma vlastni main(): kdyz v tomto prostredi nejde otevrit skryte okno s OpenGL 3.3, skonci
// kodem 77 a CTest ho oznaci jako preskoceny. Okno je po celou dobu SKRYTE.
#define DOCTEST_CONFIG_IMPLEMENT
#include <doctest.h>
#if defined(_WIN32)
// doctest pri DOCTEST_CONFIG_IMPLEMENT vklada <windows.h>, ktery definuje 16bitova makra near/far
// kolidujici s clenem view3d::LabelPlacement::far.
#  undef near
#  undef far
#endif

#include "view3d_test_app.h"

#include <ithaca/gui/app.h>
#include <ithaca/io/image.h>
#include <ithaca/view3d/stereo.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <memory>

using namespace ithaca;

namespace {

const int kSkipExitCode = 77;

// Teziste cervenych pixelu v obdelniku obrazku (x, y v pixelech); count = 0, kdyz tam nic neni.
struct Centroid {
    float x = 0.f;
    float y = 0.f;
    int   count = 0;
};

Centroid redCentroid(const io::Image& image, int x0, int y0, int x1, int y1) {
    Centroid out;
    double sx = 0.0;
    double sy = 0.0;
    for (int y = y0; y < y1; ++y) {
        for (int x = x0; x < x1; ++x) {
            const uint8_t* p = &image.pixels[static_cast<size_t>(y) * static_cast<size_t>(image.stride) + static_cast<size_t>(x) * 4u];
            if (p[0] > 200 && p[1] < 60 && p[2] < 60) {
                sx += x;
                sy += y;
                ++out.count;
            }
        }
    }
    if (out.count > 0) {
        out.x = static_cast<float>(sx / out.count);
        out.y = static_cast<float>(sy / out.count);
    }
    return out;
}

// Prazdna aplikace pro zkousku prostredi.
class EmptyApp final : public view::IApp {
public:
    void draw(view::Ui&) override {}
};

}  // namespace

TEST_CASE("viewport: render do obrazku - jedno oko a split-screen se dvema polovinami") {
    view3d_test::TempDir dir;
    view3d_test::Log log;
    // Maly ctverec NAD stredem (y = +0.06) a BLIZ kamere (z = +0.15) nez rovina konvergence:
    // svisla poloha hlida orientaci obrazku, vodorovna paralaxu.
    view3d_test::Quad quad(0.03f, 0.06f, 0.15f);
    Result<std::unique_ptr<gui::AppHost>> opened = gui::AppHost::open(view3d_test::testSpec(dir, false), [&](gui::AppServices& services) {
        return std::make_unique<view3d_test::App>(services, log, quad, std::vector<view3d::PointMarker>{});
    });
    REQUIRE_MESSAGE(opened.ok(), errorText(opened.error()));
    std::unique_ptr<gui::AppHost> host = opened.take();
    host->frame();
    REQUIRE(log.viewport != nullptr);

    // Jedno oko: ctverec vodorovne uprostred, v horni polovine obrazku.
    Result<io::Image> mono = log.viewport->renderToImage(200, 100, log.camera);
    REQUIRE_MESSAGE(mono.ok(), errorText(mono.error()));
    CHECK(mono.value().width == 200);
    const Centroid center = redCentroid(mono.value(), 0, 0, 200, 100);
    REQUIRE(center.count > 20);
    CHECK(center.x == doctest::Approx(100.f).epsilon(0.03));
    CHECK(center.y < 45.f);

    // Split-screen: v obou polovinach je ctverec; ve vlastni polovine je v levem oku dal vpravo
    // nez v pravem (bod pred rovinou konvergence = zkrizena paralaxa). Kopie obrazu by to nesplnila.
    view3d::StereoParams params;
    params.mode = view3d::StereoMode::SideBySide;
    params.eye_separation = 0.064f;
    params.convergence_distance = 0.6f;
    log.viewport->setStereo(params);
    Result<io::Image> stereo = log.viewport->renderToImage(200, 100, log.camera);
    REQUIRE(stereo.ok());
    const Centroid left = redCentroid(stereo.value(), 0, 0, 100, 100);
    const Centroid right = redCentroid(stereo.value(), 100, 0, 200, 100);
    REQUIRE(left.count > 5);
    REQUIRE(right.count > 5);
    CHECK(left.x - (right.x - 100.f) > 2.f);
    CHECK(left.y == doctest::Approx(right.y).epsilon(0.02));   // zadna svisla paralaxa
    CHECK(left.y < 45.f);

    // Prohozeni oci: poloviny si vymeni obsah.
    params.swap_eyes = true;
    log.viewport->setStereo(params);
    Result<io::Image> swapped = log.viewport->renderToImage(200, 100, log.camera);
    REQUIRE(swapped.ok());
    const Centroid swapped_left = redCentroid(swapped.value(), 0, 0, 100, 100);
    const Centroid swapped_right = redCentroid(swapped.value(), 100, 0, 200, 100);
    CHECK(swapped_left.x == doctest::Approx(right.x - 100.f).epsilon(0.02));
    CHECK(swapped_right.x - 100.f == doctest::Approx(left.x).epsilon(0.02));

    // Obraz v okne (pres view::Ui): ctverec je i tam v horni polovine boxu - textura cile se
    // zobrazuje spravne otocena. Box viewportu je 400 x 300 bodu vlevo nahore.
    params.mode = view3d::StereoMode::Mono;
    log.viewport->setStereo(params);
    host->frame();
    host->frame();
    const Result<io::Image> shot = host->captureFrame();
    REQUIRE_MESSAGE(shot.ok(), errorText(shot.error()));
    const float scale = host->services().pixelScale();
    const int box_w = static_cast<int>(400.f * scale);
    const int box_h = static_cast<int>(300.f * scale);
    const Centroid window = redCentroid(shot.value(), 0, 0, box_w, box_h);
    REQUIRE(window.count > 20);
    CHECK(window.y < 0.45f * static_cast<float>(box_h));
    CHECK(window.x == doctest::Approx(0.5f * static_cast<float>(box_w)).epsilon(0.03));

    // Split-screen v okne: cervena v obou polovinach boxu.
    params.mode = view3d::StereoMode::SideBySide;
    params.swap_eyes = false;
    log.viewport->setStereo(params);
    host->frame();
    host->frame();
    const Result<io::Image> stereo_shot = host->captureFrame();
    REQUIRE(stereo_shot.ok());
    CHECK(redCentroid(stereo_shot.value(), 0, 0, box_w / 2, box_h).count > 5);
    CHECK(redCentroid(stereo_shot.value(), box_w / 2, 0, box_w, box_h).count > 5);

    CHECK(log.viewport->renderToImage(0, 10, log.camera).error().code == ErrorCode::InvalidArgument);

    // Unik zdroju: po zavreni nic nezustalo (sit, cil viewportu, obrazek cile).
    const render::RendererStats stats = host->close();
    CHECK(stats.meshes == 0);
    CHECK(stats.targets == 0);
    CHECK(stats.textures == 0);
}

TEST_CASE("viewport ve skrytem okne: tah bodu zmeni jeho polohu, deformace site a textura se projevi v pixelech") {
    view3d_test::TempDir dir;
    view3d_test::Log log;
    log.apply_drag = true;
    view3d_test::Quad quad(0.03f, 0.f, 0.f);
    view3d::PointMarker anchor;
    anchor.id = 9;
    anchor.position = {0.f, 0.f, 0.05f};
    Result<std::unique_ptr<gui::AppHost>> opened = gui::AppHost::open(view3d_test::testSpec(dir, false), [&](gui::AppServices& services) {
        return std::make_unique<view3d_test::App>(services, log, quad, std::vector<view3d::PointMarker>{anchor});
    });
    REQUIRE_MESSAGE(opened.ok(), errorText(opened.error()));
    std::unique_ptr<gui::AppHost> host = opened.take();

    // 1. Tah bodu mysi (okno se skutecnym meritkem pixelu): aplikace zapise novou polohu.
    const view::Vec center{200.f, 150.f};
    host->injectMouseMove(center);
    host->frame();
    host->frame();
    CHECK(log.events.back().hovered_point == 9);
    host->injectMouseButton(view::MouseLeft, true);
    host->frame();
    for (int step = 1; step <= 4; ++step) {
        host->injectMouseMove({center.x + 10.f * static_cast<float>(step), center.y - 5.f * static_cast<float>(step)});
        host->frame();
    }
    host->injectMouseButton(view::MouseLeft, false);
    host->frame();
    REQUIRE(log.points != nullptr);
    const view3d::Vec3 moved = (*log.points)[0].position;
    CHECK(moved.x > 0.03f);                            // vpravo (+X)
    CHECK(moved.y > 0.01f);                            // nahoru (+Y)
    // Bod jde na nove poloze znovu najit mysi.
    host->injectMouseMove({center.x + 40.f, center.y - 20.f});
    host->frame();
    host->frame();
    CHECK(log.events.back().hovered_point == 9);

    // 2. Deformace: nove polohy site (bez nove topologie) posunou cerveny ctverec doprava.
    const Result<io::Image> before = log.viewport->renderToImage(200, 150, log.camera);
    REQUIRE(before.ok());
    const Centroid c0 = redCentroid(before.value(), 0, 0, 200, 150);
    float shifted[12];
    for (int i = 0; i < 12; ++i) shifted[i] = quad.positions[i] + (i % 3 == 0 ? 0.05f : 0.f);
    CHECK(log.viewport->updatePositions(1, shifted, 4).ok());
    CHECK(log.viewport->updatePositions(1, shifted, 3).code == ErrorCode::InvalidArgument);
    CHECK(log.viewport->updatePositions(77, shifted, 4).code == ErrorCode::NotFound);
    const Result<io::Image> after = log.viewport->renderToImage(200, 150, log.camera);
    REQUIRE(after.ok());
    const Centroid c1 = redCentroid(after.value(), 0, 0, 200, 150);
    REQUIRE(c0.count > 20);
    REQUIRE(c1.count > 20);
    CHECK(c1.x - c0.x > 10.f);

    // 3. Textura pres view::ImageId: leva pulka zelena, prava modra (UV po rozich na ctverci).
    io::Image two = io::makeImage(2, 1, io::PixelFormat::Rgba8);
    const uint8_t texels[8] = {0, 255, 0, 255, 0, 0, 255, 255};
    std::copy(texels, texels + 8, two.pixels.begin());
    REQUIRE(log.services != nullptr);
    const Result<view::ImageId> image = log.services->images().create(two);
    REQUIRE(image.ok());
    view3d::MeshStyle textured;
    textured.shading = view3d::Shading::Textured;
    textured.color = {1.f, 1.f, 1.f, 1.f};
    textured.texture = image.value();
    // Nova vrstva s UV: u roste zleva doprava pres ctverec.
    const float uv[12] = {0.f, 0.5f, 1.f, 0.5f, 1.f, 0.5f, 0.f, 0.5f, 1.f, 0.5f, 0.f, 0.5f};
    view3d::MeshView mesh;
    mesh.positions = quad.positions;
    mesh.vertex_count = 4;
    mesh.triangles = quad.triangles;
    mesh.triangle_count = 2;
    mesh.uv_per_corner = uv;
    log.viewport->setVisible(1, false);
    const Result<view3d::LayerId> layer = log.viewport->addMesh(mesh, textured);
    REQUIRE(layer.ok());
    const Result<io::Image> tex = log.viewport->renderToImage(200, 150, log.camera);
    REQUIRE(tex.ok());
    auto pixel = [&](int x, int y) { return &tex.value().pixels[static_cast<size_t>(y) * static_cast<size_t>(tex.value().stride) + static_cast<size_t>(x) * 4u]; };
    // Ctverec 0.06 m ve vzdalenosti 0.6 m zabira asi 31 pixelu kolem stredu (100, 75).
    CHECK(pixel(90, 75)[1] > 100);                     // leva cast: zelena prevazuje
    CHECK(pixel(90, 75)[1] > pixel(90, 75)[2]);
    CHECK(pixel(110, 75)[2] > 100);                    // prava cast: modra prevazuje
    CHECK(pixel(110, 75)[2] > pixel(110, 75)[1]);
    log.viewport->removeMesh(layer.value());

    // 4. Orientace UV (render.md, UvOrigin): textura 1 x 2, horni radek zeleny, spodni modry.
    //    UV ctverce jsou zapsane s v NAHORU (spodni vrcholy v = 0, horni v = 1).
    //    BottomLeft: horni cast ctverce ukaze horni radek obrazku (zelena) - spravne bez prevraceni.
    //    TopLeft (vychozi): tytez cisla se berou jako v dolu -> nahore je spodni radek (modra).
    io::Image tall = io::makeImage(1, 2, io::PixelFormat::Rgba8);
    const uint8_t rows[8] = {0, 255, 0, 255, 0, 0, 255, 255};
    std::copy(rows, rows + 8, tall.pixels.begin());
    const Result<view::ImageId> tall_image = log.services->images().create(tall);
    REQUIRE(tall_image.ok());
    textured.texture = tall_image.value();
    // Rohy: trojuhelnik (0, 1, 2) a (0, 2, 3); vrcholy 0, 1 dole, 2, 3 nahore.
    const float uv_up[12] = {0.5f, 0.f, 0.5f, 0.f, 0.5f, 1.f, 0.5f, 0.f, 0.5f, 1.f, 0.5f, 1.f};
    mesh.uv_per_corner = uv_up;
    for (const render::UvOrigin origin : {render::UvOrigin::BottomLeft, render::UvOrigin::TopLeft}) {
        mesh.uv_origin = origin;
        const Result<view3d::LayerId> oriented = log.viewport->addMesh(mesh, textured);
        REQUIRE(oriented.ok());
        const Result<io::Image> shot = log.viewport->renderToImage(200, 150, log.camera);
        REQUIRE(shot.ok());
        auto at = [&](int x, int y) { return &shot.value().pixels[static_cast<size_t>(y) * static_cast<size_t>(shot.value().stride) + static_cast<size_t>(x) * 4u]; };
        const uint8_t* top = at(100, 66);
        const uint8_t* bottom = at(100, 84);
        if (origin == render::UvOrigin::BottomLeft) {
            CHECK(top[1] > top[2]);            // nahore zelena (horni radek obrazku)
            CHECK(bottom[2] > bottom[1]);      // dole modra
        } else {
            CHECK(top[2] > top[1]);            // stejna cisla bez volby: obraz je vzhuru nohama
            CHECK(bottom[1] > bottom[2]);
        }
        log.viewport->removeMesh(oriented.value());
    }
    log.services->images().release(tall_image.value());

    const render::RendererStats stats = host->close();
    CHECK(stats.meshes == 0);
    CHECK(stats.targets == 0);
    CHECK(stats.textures == 0);
}

TEST_CASE("viewport: TexturedLit s reliefem bump, pruhledne rasy a Cornea s vyberem pod ni") {
    view3d_test::TempDir dir;
    view3d_test::Log log;
    view3d_test::Quad base_quad(0.02f, 0.f, 0.f);
    Result<std::unique_ptr<gui::AppHost>> opened = gui::AppHost::open(view3d_test::testSpec(dir, false), [&](gui::AppServices& services) {
        return std::make_unique<view3d_test::App>(services, log, base_quad, std::vector<view3d::PointMarker>{});
    });
    REQUIRE_MESSAGE(opened.ok(), errorText(opened.error()));
    std::unique_ptr<gui::AppHost> host = opened.take();
    log.viewport->setVisible(1, false);
    log.camera.distance = 0.14f;

    // 1. TexturedLit + bump: svisly hreben (vlevo stoupa, vpravo klesa) - leva strana privracena
    //    k hlavnimu svetlu (-X, +Y, +Z) je svetlejsi nez prava.
    io::Image albedo = io::makeImage(16, 16, io::PixelFormat::Rgba8);
    for (size_t i = 0; i < albedo.pixels.size(); i += 4) {
        albedo.pixels[i] = 180;
        albedo.pixels[i + 1] = 140;
        albedo.pixels[i + 2] = 105;
        albedo.pixels[i + 3] = 255;
    }
    io::Image ridge = io::makeImage(64, 16, io::PixelFormat::Gray8);
    for (int y = 0; y < 16; ++y) {
        for (int x = 0; x < 64; ++x) {
            // 4 jemne hrebinky (sirka ~10 mm na 40mm ctverci): vlevo v kazde periode stoupa, vpravo klesa.
            const int local = x % 16;
            const int h = local < 8 ? (local * 255) / 7 : ((15 - local) * 255) / 7;
            ridge.pixels[static_cast<size_t>(y * ridge.stride + x)] = static_cast<uint8_t>(h);
        }
    }
    const view::ImageId albedo_img = log.services->images().create(albedo).value();
    const view::ImageId bump_img = log.services->images().create(ridge).value();

    const float uv_quad[12] = {0.f, 0.f, 1.f, 0.f, 1.f, 1.f, 0.f, 0.f, 1.f, 1.f, 0.f, 1.f};
    view3d::MeshView iris_mesh;
    iris_mesh.positions = base_quad.positions;
    iris_mesh.vertex_count = 4;
    iris_mesh.triangles = base_quad.triangles;
    iris_mesh.triangle_count = 2;
    iris_mesh.uv_per_corner = uv_quad;
    iris_mesh.uv_origin = render::UvOrigin::BottomLeft;

    view3d::MeshStyle iris_style;
    iris_style.shading = view3d::Shading::TexturedLit;
    iris_style.color = {1.f, 1.f, 1.f, 1.f};
    iris_style.texture = albedo_img;
    iris_style.bump_texture = bump_img;
    iris_style.bump_strength = 0.f;
    iris_style.specular = 0.10f;
    iris_style.shininess = 36.f;

    const view3d::LayerId iris_layer = log.viewport->addMesh(iris_mesh, iris_style).value();
    const io::Image flat = log.viewport->renderToImage(200, 150, log.camera).value();
    auto px = [](const io::Image& img, int x, int y) {
        return &img.pixels[static_cast<size_t>(y) * static_cast<size_t>(img.stride) + static_cast<size_t>(x) * 4u];
    };
    CHECK(std::abs(static_cast<int>(px(flat, 91, 75)[0]) - static_cast<int>(px(flat, 99, 75)[0])) <= 4);

    iris_style.bump_strength = 0.36f;
    log.viewport->setStyle(iris_layer, iris_style);
    const io::Image bumped = log.viewport->renderToImage(200, 150, log.camera).value();
    // Na 200x150 ctverec 40 mm zabira ~67 px (~17 px na jednu periodu hrebinku):
    // x = 91 lezi na levem (stoupajicim) svahu a x = 99 na pravem (klesajicim) svahu hrebinku.
    CHECK(static_cast<int>(px(bumped, 91, 75)[0]) - static_cast<int>(px(bumped, 99, 75)[0]) >= 12);

    // 2. Cornea: vypoukly vrcholek rohovky pred duhovkou prida ostry odlesk Purkinje, uprostred
    //    propusti barvu duhovky a vyber paprskem rohovku preskoci.
    std::vector<float> dome_pos;
    std::vector<uint32_t> dome_tri;
    constexpr int kRings = 12;
    constexpr int kSectors = 24;
    constexpr float kRadius = 0.0124f;
    constexpr float kCenterZ = -0.0075f;
    dome_pos.insert(dome_pos.end(), {0.f, 0.f, kCenterZ + kRadius});
    for (int r = 1; r <= kRings; ++r) {
        const float phi = 0.85f * static_cast<float>(r) / static_cast<float>(kRings);
        for (int s = 0; s < kSectors; ++s) {
            const float theta = 6.2831853f * static_cast<float>(s) / static_cast<float>(kSectors);
            dome_pos.insert(dome_pos.end(), {kRadius * std::sin(phi) * std::cos(theta),
                                             kRadius * std::sin(phi) * std::sin(theta),
                                             kCenterZ + kRadius * std::cos(phi)});
        }
    }
    for (int s = 0; s < kSectors; ++s) {
        const uint32_t next = static_cast<uint32_t>((s + 1) % kSectors);
        dome_tri.insert(dome_tri.end(), {0u, 1u + static_cast<uint32_t>(s), 1u + next});
    }
    for (int r = 1; r < kRings; ++r) {
        const uint32_t row0 = 1u + static_cast<uint32_t>((r - 1) * kSectors);
        const uint32_t row1 = 1u + static_cast<uint32_t>(r * kSectors);
        for (int s = 0; s < kSectors; ++s) {
            const uint32_t next = static_cast<uint32_t>((s + 1) % kSectors);
            dome_tri.insert(dome_tri.end(), {row0 + static_cast<uint32_t>(s), row1 + static_cast<uint32_t>(s), row1 + next});
            dome_tri.insert(dome_tri.end(), {row0 + static_cast<uint32_t>(s), row1 + next, row0 + next});
        }
    }
    view3d::MeshView cornea_mesh;
    cornea_mesh.positions = dome_pos.data();
    cornea_mesh.vertex_count = dome_pos.size() / 3;
    cornea_mesh.triangles = dome_tri.data();
    cornea_mesh.triangle_count = dome_tri.size() / 3;
    view3d::MeshStyle cornea_style;
    cornea_style.shading = view3d::Shading::Cornea;
    const view3d::LayerId cornea_layer = log.viewport->addMesh(cornea_mesh, cornea_style).value();

    const io::Image with_cornea = log.viewport->renderToImage(200, 150, log.camera).value();
    // Stred rohovky zustava pruhledny: barva duhovky (R > B) pod nim je videt.
    const uint8_t* mid = px(with_cornea, 100, 75);
    CHECK(mid[0] > 120);
    CHECK(mid[0] > mid[2] + 25);
    // Na rohovce vznikl jasny bily odlesk Purkinje (nejjasnejsi modra slozka v okoli stredu >> duhovka).
    int max_blue_before = 0;
    int max_blue_after = 0;
    for (int y = 55; y < 95; ++y) {
        for (int x = 80; x < 120; ++x) {
            max_blue_before = std::max(max_blue_before, static_cast<int>(px(bumped, x, y)[2]));
            max_blue_after = std::max(max_blue_after, static_cast<int>(px(with_cornea, x, y)[2]));
        }
    }
    CHECK(max_blue_after > 200);
    CHECK(max_blue_after - max_blue_before > 70);

    // Klik doprostred oka zasahne duhovku, ne blizsi pruhlednou rohovku.
    host->injectMouseMove({200.f, 150.f});
    host->frame();
    host->frame();
    host->injectMouseButton(view::MouseLeft, true);
    host->frame();
    host->injectMouseButton(view::MouseLeft, false);
    host->frame();
    CHECK(log.events.back().surface_hit);
    CHECK(log.events.back().hit_layer == iris_layer);
    CHECK(log.events.back().hit_layer != cornea_layer);

    // 3. TexturedLit s alpha_blend: pruhledna polovina (a = 0) propusti podklad (discard),
    //    tmava polovina rasy ztmavi obraz pred rohovkou.
    io::Image lash_tex = io::makeImage(2, 1, io::PixelFormat::Rgba8);
    const uint8_t lash_px[8] = {20, 15, 12, 0, 20, 15, 12, 230};
    std::copy(lash_px, lash_px + 8, lash_tex.pixels.begin());
    const view::ImageId lash_img = log.services->images().create(lash_tex).value();
    view3d_test::Quad lash_quad(0.02f, 0.f, 0.008f);
    view3d::MeshView lash_mesh = iris_mesh;
    lash_mesh.positions = lash_quad.positions;
    view3d::MeshStyle lash_style;
    lash_style.shading = view3d::Shading::TexturedLit;
    lash_style.color = {1.f, 1.f, 1.f, 1.f};
    lash_style.texture = lash_img;
    lash_style.alpha_blend = true;
    lash_style.specular = 0.06f;
    const view3d::LayerId lash_layer = log.viewport->addMesh(lash_mesh, lash_style).value();
    const io::Image with_lashes = log.viewport->renderToImage(200, 150, log.camera).value();
    CHECK(px(with_lashes, 88, 75)[0] > 120);           // leva pruhledna cast: duhovka je dal videt
    CHECK(px(with_lashes, 112, 75)[0] < 60);           // prava tmava cast: rasa zakryla duhovku

    log.viewport->removeMesh(lash_layer);
    log.viewport->removeMesh(cornea_layer);
    log.viewport->removeMesh(iris_layer);
    log.services->images().release(lash_img);
    log.services->images().release(bump_img);
    log.services->images().release(albedo_img);
    const render::RendererStats stats = host->close();
    CHECK(stats.meshes == 0);
    CHECK(stats.targets == 0);
    CHECK(stats.textures == 0);
}

int main(int argc, char** argv) {
    {
        view3d_test::TempDir dir;
        Result<std::unique_ptr<gui::AppHost>> probe =
            gui::AppHost::open(view3d_test::testSpec(dir, false), [](gui::AppServices&) { return std::make_unique<EmptyApp>(); });
        if (!probe.ok() && probe.error().code == ErrorCode::Unsupported) {
            std::printf("PRESKOCENO: v tomto prostredi nejde otevrit okno s OpenGL 3.3 (%s).\n", errorText(probe.error()).c_str());
            return kSkipExitCode;
        }
    }
    doctest::Context context(argc, argv);
    return context.run();
}
