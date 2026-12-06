// @component view3d-tests
// @purpose   Spolecne pomucky testu view3d: zkusebni aplikace s viewportem (ctverec, body), popis okna a docasna slozka.
// @depends   view3d, view3d_core, gui, view
// @thread    gui
#pragma once

#include <ithaca/gui/app.h>
#include <ithaca/view/app.h>
#include <ithaca/view/ui.h>
#include <ithaca/view3d/camera.h>
#include <ithaca/view3d/viewport.h>

#include <atomic>
#include <filesystem>
#include <memory>
#include <string>
#include <system_error>
#include <vector>

#if defined(_WIN32)
#  include <process.h>
#else
#  include <unistd.h>
#endif

namespace view3d_test {

// Docasna slozka konfigurace testu (po testu se smaze).
struct TempDir {
    std::filesystem::path path;
    TempDir() {
        static std::atomic<int> counter{0};
#if defined(_WIN32)
        const int pid = _getpid();
#else
        const int pid = static_cast<int>(getpid());
#endif
        path = std::filesystem::temp_directory_path() /
               ("ithaca-lib-test-view3d-" + std::to_string(pid) + "-" + std::to_string(counter.fetch_add(1)));
        std::error_code ec;
        std::filesystem::create_directories(path, ec);
    }
    ~TempDir() {
        std::error_code ec;
        std::filesystem::remove_all(path, ec);
    }
};

// Skryte okno (nebo beh bez okna) 960 x 600 s konfiguraci v docasne slozce.
inline ithaca::gui::AppSpec testSpec(const TempDir& dir, bool headless) {
    ithaca::gui::AppSpec spec;
    spec.app_id = "ithaca-lib-view3d-test";
    spec.title = "ithaca-lib view3d test";
    spec.width = 960;
    spec.height = 600;
    spec.hidden = true;
    spec.headless = headless;
    spec.remember_window = false;
    spec.config_dir = dir.path.string();
    return spec;
}

// Kde viewport v okne lezi (logicke body).
inline constexpr ithaca::view::Box kViewBox{0.f, 0.f, 400.f, 300.f};

// Ctverec 0.2 x 0.2 m v rovine z = `z`, posunuty o `y` nahoru.
struct Quad {
    float positions[12];
    uint32_t triangles[6] = {0, 1, 2, 0, 2, 3};
    Quad(float half, float y, float z)
        : positions{-half, y - half, z, half, y - half, z, half, y + half, z, -half, y + half, z} {}
};

// Co aplikace zaznamenala (zije dele nez aplikace).
struct Log {
    std::vector<ithaca::view3d::ViewportEvents> events;
    ithaca::view3d::OrbitCamera camera;
    ithaca::view3d::Viewport* viewport = nullptr;
    ithaca::gui::AppServices* services = nullptr;
    bool apply_drag = false;                       // true = aplikace zapise polohu z tahu do svych bodu
    std::vector<ithaca::view3d::PointMarker>* points = nullptr;   // body aplikace (pro kontrolu)
};

// Aplikace: jeden viewport v kViewBox, ve kterem je cervena sit `quad` a body `points`.
class App final : public ithaca::view::IApp {
public:
    App(ithaca::gui::AppServices& services, Log& log, const Quad& quad, std::vector<ithaca::view3d::PointMarker> points)
        : log_(log), viewport_(services), points_(std::move(points)) {
        ithaca::view3d::MeshView mesh;
        mesh.positions = quad.positions;
        mesh.vertex_count = 4;
        mesh.triangles = quad.triangles;
        mesh.triangle_count = 2;
        ithaca::view3d::MeshStyle style;
        style.shading = ithaca::view3d::Shading::Unlit;
        style.color = {1.f, 0.f, 0.f, 1.f};
        (void)viewport_.addMesh(mesh, style);
        viewport_.setBackground({0.f, 0.f, 0.f, 1.f});
        log_.viewport = &viewport_;
        log_.services = &services;
        log_.points = &points_;
    }
    ~App() override {
        log_.viewport = nullptr;
        log_.services = nullptr;
        log_.points = nullptr;
    }
    void draw(ithaca::view::Ui& ui) override {
        viewport_.setPoints(points_.data(), points_.size());
        const ithaca::view3d::ViewportEvents events = viewport_.draw(ui, "view", kViewBox, log_.camera);
        // Jako editor: viewport data nemeni, novou polohu zapise aplikace.
        if (log_.apply_drag && events.dragging) {
            for (ithaca::view3d::PointMarker& point : points_) {
                if (point.id == events.drag_point) point.position = events.drag_position;
            }
        }
        log_.events.push_back(events);
    }

private:
    Log& log_;
    ithaca::view3d::Viewport viewport_;
    std::vector<ithaca::view3d::PointMarker> points_;
};

}  // namespace view3d_test
