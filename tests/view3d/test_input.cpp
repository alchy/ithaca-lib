// @component view3d-tests
// @purpose   Test vstupu viewportu bez okna (vstrikovana mys): najeti a klik na bod, tah bodu v rovine obrazu, po ose a po povrchu site, orbit a zoom kamery, klik na povrch, unik zdroju.
// @depends   gui, view3d_core
#include <doctest.h>

#include "view3d_test_app.h"

#include <ithaca/gui/app.h>
#include <ithaca/view3d/picking.h>
#include <ithaca/view3d/stereo.h>

#include <cmath>
#include <memory>

using namespace ithaca;

namespace {

// Hostitel bez okna (MemoryRenderer): vyber a tah se pocitaji na CPU, takze test nepotrebuje displej.
std::unique_ptr<gui::AppHost> open(const view3d_test::TempDir& dir, view3d_test::Log& log, const view3d_test::Quad& quad,
                                   std::vector<view3d::PointMarker> points) {
    Result<std::unique_ptr<gui::AppHost>> opened = gui::AppHost::open(view3d_test::testSpec(dir, true), [&](gui::AppServices& services) {
        return std::make_unique<view3d_test::App>(services, log, quad, points);
    });
    REQUIRE_MESSAGE(opened.ok(), errorText(opened.error()));
    return opened.take();
}

view3d::PointMarker marker(uint32_t id, view3d::Vec3 position, view3d::DragRule rule = {}) {
    view3d::PointMarker out;
    out.id = id;
    out.position = position;
    out.drag = rule;
    return out;
}

// Tah mysi levym tlacitkem z `from` do `to` (po krocich, po snimku). Vraci udalosti behem tahu.
void drag(gui::AppHost& host, view::Vec from, view::Vec to) {
    host.injectMouseMove(from);
    host.frame();
    host.frame();                                   // najeti se projevi az ve druhem snimku (ImGui)
    host.injectMouseButton(view::MouseLeft, true);
    host.frame();
    for (int step = 1; step <= 4; ++step) {
        const float t = static_cast<float>(step) / 4.f;
        host.injectMouseMove({from.x + (to.x - from.x) * t, from.y + (to.y - from.y) * t});
        host.frame();
    }
}

const view::Vec kCenter{200.f, 150.f};          // stred viewportu = obraz bodu (0, 0, 0)

}  // namespace

TEST_CASE("viewport: najeti a klik na bod, tah v rovine obrazu vrati novou polohu") {
    view3d_test::TempDir dir;
    view3d_test::Log log;
    view3d_test::Quad quad(0.1f, 0.f, -0.05f);
    auto host = open(dir, log, quad, {marker(7, {0.f, 0.f, 0.f})});

    host->injectMouseMove(kCenter);
    host->frame();
    host->frame();
    CHECK(log.events.back().hovered);
    CHECK(log.events.back().hovered_point == 7);

    // Klik bez tahu = vyber bodu.
    host->injectMouseButton(view::MouseLeft, true);
    host->frame();
    host->injectMouseButton(view::MouseLeft, false);
    host->frame();
    CHECK(log.events.back().clicked_point == 7);

    // Tah o 40 bodu vpravo: +X v obraze vpravo; v rovine obrazu ve vzdalenosti 0.6 m a vysce
    // 300 bodu je to 40 * 2 * 0.6 * tan(17.5 st.) / 300 = 0.050 m.
    log.events.clear();
    drag(*host, kCenter, {240.f, 150.f});
    bool started = false;
    for (const auto& ev : log.events) started |= ev.drag_started;
    CHECK(started);
    const view3d::ViewportEvents& last = log.events.back();
    CHECK(last.dragging);
    CHECK(last.drag_point == 7);
    CHECK(last.drag_position.x == doctest::Approx(0.0505f).epsilon(0.05));
    CHECK(std::fabs(last.drag_position.y) < 1e-3f);
    CHECK(std::fabs(last.drag_position.z) < 1e-3f);
    CHECK(log.camera.yaw == 0.f);                     // tah bodu kamerou nehybe
    host->injectMouseButton(view::MouseLeft, false);
    host->frame();
    CHECK(log.events.back().drag_ended);
    CHECK(log.events.back().drag_point == 7);

    const render::RendererStats stats = host->close();
    CHECK(stats.meshes == 0);
    CHECK(stats.targets == 0);
    CHECK(stats.textures == 0);
}

TEST_CASE("viewport: tah po ose a po povrchu site dodrzi omezeni bodu, zamceny bod se netahne") {
    view3d_test::TempDir dir;
    view3d_test::Log log;
    view3d_test::Quad quad(0.1f, 0.f, 0.f);
    view3d::DragRule axis_y;
    axis_y.kind = view3d::DragKind::Axis;
    axis_y.axis = {0.f, 1.f, 0.f};
    view3d::PointMarker locked = marker(3, {-0.05f, -0.05f, 0.f});
    locked.locked = true;
    auto host = open(dir, log, quad,
                     {marker(1, {0.f, 0.f, 0.f}, axis_y), marker(2, {0.05f, 0.05f, 0.f}, view3d::slideOnMesh({quad.positions, 4, quad.triangles, 2})),
                      locked});

    // Bod 1 po ose Y: tah sikmo vpravo nahoru zmeni jen y.
    drag(*host, kCenter, {230.f, 120.f});
    view3d::ViewportEvents ev = log.events.back();
    CHECK(ev.drag_point == 1);
    CHECK(ev.drag_position.x == doctest::Approx(0.f));
    CHECK(ev.drag_position.z == doctest::Approx(0.f));
    CHECK(ev.drag_position.y > 0.03f);
    host->injectMouseButton(view::MouseLeft, false);
    host->frame();

    // Bod 2 po povrchu ctverce: zustava v rovine z = 0; za okrajem ctverce zustane posledni platna poloha.
    view3d::OrbitCamera probe = log.camera;
    const view3d::CameraMatrices m = view3d::matrices(probe, 400.f / 300.f);
    float x01 = 0.f;
    float y01 = 0.f;
    float depth = 0.f;
    REQUIRE(view3d::project(m, {0.05f, 0.05f, 0.f}, x01, y01, depth));
    const view::Vec at{x01 * 400.f, y01 * 300.f};
    drag(*host, at, {at.x - 30.f, at.y + 20.f});
    ev = log.events.back();
    CHECK(ev.drag_point == 2);
    CHECK(ev.drag_position.z == doctest::Approx(0.f).epsilon(1e-4));
    CHECK(ev.drag_position.x < 0.05f);
    CHECK(ev.drag_position.y < 0.05f);
    host->injectMouseButton(view::MouseLeft, false);
    host->frame();

    // Zamceny bod: tah ho nehybe a nehybe ani kamerou.
    REQUIRE(view3d::project(m, {-0.05f, -0.05f, 0.f}, x01, y01, depth));
    log.events.clear();
    drag(*host, {x01 * 400.f, y01 * 300.f}, {x01 * 400.f + 40.f, y01 * 300.f});
    for (const auto& event : log.events) CHECK_FALSE(event.dragging);
    CHECK(log.camera.yaw == 0.f);
    host->injectMouseButton(view::MouseLeft, false);
    host->frame();
}

TEST_CASE("viewport: tah mimo body otoci kamerou, kolecko priblizi, klik na povrch vrati trojuhelnik") {
    view3d_test::TempDir dir;
    view3d_test::Log log;
    view3d_test::Quad quad(0.1f, 0.f, 0.f);
    auto host = open(dir, log, quad, {});

    // Klik na povrch ctverce mimo stred.
    host->injectMouseMove({215.f, 140.f});
    host->frame();
    host->frame();
    host->injectMouseButton(view::MouseLeft, true);
    host->frame();
    host->injectMouseButton(view::MouseLeft, false);
    host->frame();
    const view3d::ViewportEvents hit = log.events.back();
    CHECK(hit.surface_hit);
    CHECK(hit.hit_layer == 1);
    CHECK(hit.hit_position.z == doctest::Approx(0.f).epsilon(1e-4));
    CHECK(hit.hit_position.x > 0.f);
    CHECK(hit.hit_bary[0] + hit.hit_bary[1] + hit.hit_bary[2] == doctest::Approx(1.f));

    // Tah vlevo z prazdneho mista = orbit (kamera se otoci, tj. zmeni yaw).
    drag(*host, {350.f, 250.f}, {300.f, 250.f});
    CHECK(log.camera.yaw > 0.1f);
    host->injectMouseButton(view::MouseLeft, false);
    host->frame();

    // Kolecko nad viewportem = zoom.
    const float before = log.camera.distance;
    host->injectMouseMove({350.f, 250.f});
    host->frame();
    host->injectMouseWheel(2.f);
    host->frame();
    CHECK(log.camera.distance < before);
    CHECK(log.events.back().camera_changed);
}

TEST_CASE("viewport: ve split-screen se vybira v oku, nad jehoz polovinou je mys") {
    view3d_test::TempDir dir;
    view3d_test::Log log;
    view3d_test::Quad quad(0.1f, 0.f, -0.05f);
    const view3d::Vec3 target{0.03f, 0.02f, 0.1f};       // pred rovinou konvergence: v ocich jinde
    auto host = open(dir, log, quad, {marker(5, target)});
    view3d::StereoParams params;
    params.mode = view3d::StereoMode::SideBySide;
    log.viewport->setStereo(params);

    // Obraz bodu v pravem oku (prava polovina boxu 400 x 300 bodu).
    const view3d::CameraMatrices center = view3d::matrices(log.camera, view3d::eyeAspect(400.f / 300.f, params));
    view3d::EyeView eyes[2];
    REQUIRE(view3d::stereoEyes(center, params, eyes) == 2);
    float x01 = 0.f;
    float y01 = 0.f;
    float depth = 0.f;
    REQUIRE(view3d::project(eyes[1].camera, target, x01, y01, depth));
    const view::Vec right_eye{200.f + x01 * 200.f, y01 * 300.f};
    host->injectMouseMove(right_eye);
    host->frame();
    host->frame();
    CHECK(log.events.back().eye_under_mouse == 1);
    CHECK(log.events.back().hovered_point == 5);

    // Tentyz bod v levem oku lezi jinde (paralaxa) a take jde vybrat.
    REQUIRE(view3d::project(eyes[0].camera, target, x01, y01, depth));
    host->injectMouseMove({x01 * 200.f, y01 * 300.f});
    host->frame();
    host->frame();
    CHECK(log.events.back().eye_under_mouse == -1);
    CHECK(log.events.back().hovered_point == 5);
}
