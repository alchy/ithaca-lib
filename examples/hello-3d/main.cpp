// @component examples
// @purpose   Ukazka hello-3d: procedurni "hlava" (elipsoid s UV sachovnici po rozich), dratovy prekryv, kotvy tazene po povrchu, po ose a v rovine, jedno oko nebo split-screen stereo s parametry.
// @depends   gui, view, view3d, view3d_core, io
// @thread    gui
//
// Co ukazka predvadi (aplikace nevidi OpenGL, ImGui ani SDL - jen view::Ui a view3d::Viewport):
//   * sit elipsoidu s UV PO ROZICH: sev textury (u = 0 / 1) lezi na sdilenych vrcholech, ktere maji
//     v sousednich trojuhelnicich jine UV - data site se kvuli svu nezdvojuji;
//   * dratovy prekryv zap / vyp, stinovani / textura, perspektiva / ortografie;
//   * kotvy jako body s RUZNYM omezenim tahu: tri po povrchu site (brada, nos, tvar), po svisle ose,
//     v rovine Y/Z, v rovine obrazu. Viewport vraci novou polohu, ukazka ji zapise do svych dat (viewport data nemeni);
//   * krivka (rez hlavou ve vysce brady) a volitelna deformace site kazdy snimek;
//   * split-screen stereo (leve | prave oko) s posuvniky roztece, konvergence, prohozeni oci a
//     pomeru stran poloviny.
//
// Pouziti:
//   hello-3d                                   okno, bezi do zavreni
//   hello-3d --hidden --frames 60              skryte okno, 60 snimku (test)
//   ITHACA_SCREENSHOT=logs/hello-3d.png hello-3d --hidden
//       ulozi snimek jednoho oka do logs/hello-3d.png a navic snimek split-screen do
//       logs/hello-3d-stereo.png (cesta odvozena: pred priponu se vlozi "-stereo")
#include <ithaca/gui/app.h>
#include <ithaca/gui/images.h>
#include <ithaca/io/image.h>
#include <ithaca/view/format.h>
#include <ithaca/view/grid.h>
#include <ithaca/view/ui.h>
#include <ithaca/view3d/camera.h>
#include <ithaca/view3d/picking.h>
#include <ithaca/view3d/stereo.h>
#include <ithaca/view3d/viewport.h>

#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <string>
#include <vector>

using namespace ithaca;

namespace {

constexpr float kPi = 3.14159265f;
constexpr int kRings = 32;                  // rovnobezky (bez polu)
constexpr int kSegments = 48;               // poledniky
const view3d::Vec3 kRadii{0.075f, 0.10f, 0.09f};   // polosy elipsoidu [m]: sirka, vyska, hloubka

// Procedurni "hlava": elipsoid s vrcholy sdilenymi pres sev a UV po rozich trojuhelniku.
struct HeadMesh {
    std::vector<float>    rest;             // klidove polohy (3 na vrchol)
    std::vector<float>    positions;        // aktualni polohy (deformace)
    std::vector<uint32_t> triangles;
    std::vector<float>    uv;               // 2 na roh trojuhelniku

    // Bod elipsoidu pro zemepisnou sirku `lat` (-pi/2 .. pi/2) a delku `lon` (0 .. 2 pi; 0 = vpredu, +Z).
    static view3d::Vec3 surface(float lat, float lon) {
        return {kRadii.x * std::cos(lat) * std::sin(lon), kRadii.y * std::sin(lat), kRadii.z * std::cos(lat) * std::cos(lon)};
    }

    void build() {
        // Vrchol 0 = spodni pol, pak kRings rovnobezek po kSegments vrcholech, posledni = horni pol.
        auto push = [this](view3d::Vec3 p) { rest.insert(rest.end(), {p.x, p.y, p.z}); };
        push({0.f, -kRadii.y, 0.f});
        for (int r = 0; r < kRings; ++r) {
            const float lat = -kPi / 2.f + kPi * static_cast<float>(r + 1) / static_cast<float>(kRings + 1);
            for (int s = 0; s < kSegments; ++s) push(surface(lat, 2.f * kPi * static_cast<float>(s) / static_cast<float>(kSegments)));
        }
        push({0.f, kRadii.y, 0.f});
        const uint32_t top = static_cast<uint32_t>(rest.size() / 3 - 1);
        auto ring = [](int r, int s) { return static_cast<uint32_t>(1 + r * kSegments + (s % kSegments)); };
        auto v_of = [](int r) { return 1.f - static_cast<float>(r + 1) / static_cast<float>(kRings + 1); };   // v = 0 nahore
        // UV: u jde od 0 do 1 kolem dokola; posledni sloupec trojuhelniku ma u = 1, prestoze jeho
        // vrcholy jsou tytez jako u prvniho sloupce (u = 0) - to umi jen UV po rozich.
        auto add = [this](uint32_t a, uint32_t b, uint32_t c, float ua, float va, float ub, float vb, float uc, float vc) {
            triangles.insert(triangles.end(), {a, b, c});
            uv.insert(uv.end(), {ua, va, ub, vb, uc, vc});
        };
        for (int s = 0; s < kSegments; ++s) {
            const float u0 = static_cast<float>(s) / kSegments;
            const float u1 = static_cast<float>(s + 1) / kSegments;
            const float um = (u0 + u1) * 0.5f;
            add(0, ring(0, s + 1), ring(0, s), um, 1.f, u1, v_of(0), u0, v_of(0));
            for (int r = 0; r + 1 < kRings; ++r) {
                const uint32_t a = ring(r, s);
                const uint32_t b = ring(r, s + 1);
                const uint32_t c = ring(r + 1, s + 1);
                const uint32_t d = ring(r + 1, s);
                add(a, b, c, u0, v_of(r), u1, v_of(r), u1, v_of(r + 1));
                add(a, c, d, u0, v_of(r), u1, v_of(r + 1), u0, v_of(r + 1));
            }
            add(ring(kRings - 1, s), ring(kRings - 1, s + 1), top, u0, v_of(kRings - 1), u1, v_of(kRings - 1), um, 0.f);
        }
        positions = rest;
    }

    // Deformace: "dychani" - svisle protazeni dolni poloviny podle casu.
    void deform(double time) {
        const float k = 0.04f * static_cast<float>(std::sin(time * 2.0));
        for (size_t i = 0; i < rest.size(); i += 3) {
            positions[i] = rest[i];
            positions[i + 1] = rest[i + 1] < 0.f ? rest[i + 1] * (1.f + k) : rest[i + 1];
            positions[i + 2] = rest[i + 2];
        }
    }

    view3d::MeshRef ref() const { return {positions.data(), positions.size() / 3, triangles.data(), triangles.size() / 3}; }
};

// Sachovnice 256 x 256: 16 x 8 poli, sev (u = 0) zvyrazneny cervenym pruhem, horni polovina tepla.
io::Image checkerTexture() {
    const int size = 256;
    io::Image image = io::makeImage(size, size, io::PixelFormat::Rgba8);
    for (int y = 0; y < size; ++y) {
        for (int x = 0; x < size; ++x) {
            const bool dark = ((x / 16) + (y / 32)) % 2 == 0;
            uint8_t* p = &image.pixels[static_cast<size_t>(y) * static_cast<size_t>(image.stride) + static_cast<size_t>(x) * 4u];
            const bool upper = y < size / 2;
            p[0] = static_cast<uint8_t>(dark ? (upper ? 150 : 60) : (upper ? 245 : 200));
            p[1] = static_cast<uint8_t>(dark ? (upper ? 90 : 90) : (upper ? 225 : 215));
            p[2] = static_cast<uint8_t>(dark ? (upper ? 60 : 140) : (upper ? 200 : 240));
            p[3] = 255;
            if (x < 4 || x >= size - 4) {
                p[0] = 230;
                p[1] = 40;
                p[2] = 40;
            }
        }
    }
    return image;
}

// Kotva ukazky: poloha a pravidlo tahu.
struct Anchor {
    uint32_t     id;
    const char*  name;
    view3d::Vec3 position;
    view3d::DragRule rule;
    view::Rgba   color;
};

// "logs/hello-3d.png" -> "logs/hello-3d-stereo.png".
std::string stereoPath(const std::string& path) {
    const size_t dot = path.rfind('.');
    const size_t slash = path.find_last_of("/\\");
    if (dot == std::string::npos || (slash != std::string::npos && dot < slash)) return path + "-stereo";
    return path.substr(0, dot) + "-stereo" + path.substr(dot);
}

class Hello3dApp final : public view::IApp {
public:
    explicit Hello3dApp(gui::AppServices& services) : services_(services), viewport_(services) {
        head_.build();
        const Result<view::ImageId> texture = services.images().create(checkerTexture());
        if (texture.ok()) texture_ = texture.value();
        view3d::MeshView mesh;
        mesh.positions = head_.positions.data();
        mesh.vertex_count = head_.positions.size() / 3;
        mesh.triangles = head_.triangles.data();
        mesh.triangle_count = head_.triangles.size() / 3;
        mesh.uv_per_corner = head_.uv.data();
        const Result<view3d::LayerId> layer = viewport_.addMesh(mesh, style());
        if (layer.ok()) layer_ = layer.value();

        // Kotvy s ruznym omezenim tahu.
        auto on_surface = [](float lat, float lon) { return HeadMesh::surface(lat, lon); };
        anchors_.push_back({1, "chin", on_surface(-1.05f, 0.f), view3d::slideOnMesh(head_.ref()), {1.f, 0.78f, 0.25f, 1.f}});
        view3d::DragRule vertical;
        vertical.kind = view3d::DragKind::Axis;
        vertical.axis = {0.f, 1.f, 0.f};
        anchors_.push_back({2, "brow (axis Y)", on_surface(0.35f, 0.45f), vertical, {0.45f, 0.9f, 0.55f, 1.f}});
        view3d::DragRule side_plane;
        side_plane.kind = view3d::DragKind::Plane;
        side_plane.axis = {1.f, 0.f, 0.f};                   // rovina Y/Z
        anchors_.push_back({3, "ear (plane Y/Z)", on_surface(0.f, 1.5708f), side_plane, {0.5f, 0.7f, 1.f, 1.f}});
        anchors_.push_back({4, "nose", on_surface(0.05f, 0.f), view3d::slideOnMesh(head_.ref()), {1.f, 0.45f, 0.6f, 1.f}});
        anchors_.push_back({5, "cheek", on_surface(-0.35f, 0.75f), view3d::slideOnMesh(head_.ref()), {0.95f, 0.6f, 0.3f, 1.f}});
        anchors_.push_back({6, "temple (screen)", on_surface(0.45f, 1.1f) + view3d::Vec3{0.02f, 0.f, 0.f}, view3d::DragRule{},
                            {0.8f, 0.55f, 1.f, 1.f}});

        // Predni polovina hlavy (z > 0) jako "oblicej" pro tlacitko Zamerit oblicej.
        for (size_t v = 0; v < head_.rest.size() / 3; ++v) {
            if (head_.rest[v * 3 + 2] > 0.f) face_.push_back(static_cast<uint32_t>(v));
        }
        camera_.yaw = 0.55f;
        camera_.pitch = 0.18f;
        camera_.distance = 0.55f;
        const char* shot = std::getenv("ITHACA_SCREENSHOT");
        if (shot != nullptr && shot[0] != '\0') stereo_shot_ = stereoPath(shot);
    }

    void onFrameBegin(const view::FrameInfo& frame) override {
        frame_ = frame.index;
        // Snimek split-screen pro ITHACA_SCREENSHOT: ve snimku 10 prepnout, ve 12 vyfotit, ve 13
        // vratit jedno oko (hlavni snimek uklada knihovna sama pozdeji).
        if (!stereo_shot_.empty()) {
            if (frame_ == 10) mode_ = 1;
            if (frame_ == 13) mode_ = 0;
        }
        if (animate_) {
            head_.deform(frame.time);
            viewport_.updatePositions(layer_, head_.positions.data(), head_.positions.size() / 3);
        }
    }

    void draw(view::Ui& ui) override {
        using namespace ithaca::view;
        const grid::Layout layout(ui.area().inset(12.f), {grid::px(300.f), grid::fr(1.f)}, {grid::fr(1.f), grid::px(28.f)}, 12.f);
        drawControls(ui, layout.cell(0, 0));
        drawScene(ui, layout.cell(1, 0));
        if (ui.beginPanel("status", layout.row(1), PanelStyle{})) {
            ui.statusBar(status_.c_str(), StatusKind::Info);
            ui.endPanel();
        }
        if (!stereo_shot_.empty() && frame_ == 12) services_.requestScreenshot(stereo_shot_);
    }

private:
    view3d::MeshStyle style() const {
        view3d::MeshStyle out;
        out.shading = textured_ ? view3d::Shading::Textured : view3d::Shading::Lit;
        out.color = textured_ ? view::Rgba{1.f, 1.f, 1.f, 1.f} : view::Rgba{0.80f, 0.72f, 0.66f, 1.f};
        out.texture = texture_;
        out.wireframe = wireframe_;
        return out;
    }

    void drawControls(view::Ui& ui, view::Box box) {
        using namespace ithaca::view;
        const Box inner = ui.card("controls", box, "VIEW");
        if (!ui.beginScroll("controls-list", inner)) return;
        bool style_changed = false;
        style_changed |= ui.checkbox("wire", "Wireframe", wireframe_).changed;
        style_changed |= ui.checkbox("tex", "Texture (UV checker)", textured_).changed;
        if (style_changed) viewport_.setStyle(layer_, style());
        bool ortho = camera_.projection == view3d::Projection::Orthographic;
        if (ui.checkbox("ortho", "Orthographic", ortho).changed) {
            camera_.projection = ortho ? view3d::Projection::Orthographic : view3d::Projection::Perspective;
        }
        if (ui.checkbox("animate", "Deform every frame", animate_).changed && !animate_) {
            head_.positions = head_.rest;
            viewport_.updatePositions(layer_, head_.positions.data(), head_.positions.size() / 3);
        }

        // Popisky znacek: rozmistene bez prekryvu / jen pri najeti / vzdy vpravo.
        const char* const label_modes[] = {"Arrange", "Hover only", "Always"};
        if (ui.combo("labels", "Labels", label_mode_, label_modes, 3).changed) {
            viewport_.setLabelMode(label_mode_ == 1 ? view3d::LabelMode::HoverOnly
                                   : label_mode_ == 2 ? view3d::LabelMode::Always
                                                      : view3d::LabelMode::Arrange);
        }
        // Zamereni kamery: na predni polovinu hlavy (podmnozina vrcholu) nebo na celou sit.
        if (ui.button("focus-face", "Focus face").clicked) {
            camera_.fitVertices(head_.positions.data(), head_.positions.size() / 3, face_.data(), face_.size(), 0.05f, scene_aspect_);
        }
        ui.sameLine();
        if (ui.button("focus-all", "Fit all").clicked) {
            camera_.fitVertices(head_.positions.data(), head_.positions.size() / 3, nullptr, 0, 0.15f, scene_aspect_);
        }

        ui.separatorText("STEREO");
        const char* const modes[] = {"Mono", "Split-screen"};
        ui.segmented("mode", modes, 2, mode_);
        view3d::StereoParams& p = stereo_;
        float separation_mm = p.eye_separation * 1000.f;
        SliderSpec separation{0.f, 120.f, 64.f, "%.0f mm"};
        if (ui.sliderFloat("sep", "Eye separation", separation_mm, separation).changed) p.eye_separation = separation_mm / 1000.f;
        SliderSpec convergence{0.1f, 3.f, 0.6f, "%.2f m"};
        ui.sliderFloat("conv", "Convergence", p.convergence_distance, convergence);
        int convergence_kind = p.convergence == view3d::Convergence::ToeIn ? 1 : 0;
        const char* const kinds[] = {"Parallel (shift)", "Toe-in"};
        if (ui.combo("kind", "Axes", convergence_kind, kinds, 2).changed) {
            p.convergence = convergence_kind == 1 ? view3d::Convergence::ToeIn : view3d::Convergence::Parallel;
        }
        int half = p.half_aspect == view3d::HalfAspect::Squeezed ? 1 : 0;
        const char* const halves[] = {"Native half", "Squeezed (SBS half)"};
        if (ui.combo("half", "Half aspect", half, halves, 2).changed) {
            p.half_aspect = half == 1 ? view3d::HalfAspect::Squeezed : view3d::HalfAspect::Native;
        }
        ui.checkbox("swap", "Swap eyes (cross view)", p.swap_eyes);
        ui.endScroll();
    }

    void drawScene(view::Ui& ui, view::Box box) {
        stereo_.mode = mode_ == 1 ? view3d::StereoMode::SideBySide : view3d::StereoMode::Mono;
        viewport_.setStereo(stereo_);

        // Znacky a krivka: data ukazky, predavaji se kazdy snimek.
        std::vector<view3d::PointMarker> markers;
        for (const Anchor& anchor : anchors_) {
            view3d::PointMarker marker;
            marker.id = anchor.id;
            marker.position = anchor.position;
            marker.color = anchor.color;
            marker.drag = anchor.rule;
            marker.label = anchor.name;
            marker.selected = anchor.id == selected_;
            markers.push_back(marker);
        }
        viewport_.setPoints(markers.data(), markers.size());
        std::vector<view3d::Vec3> jaw;
        for (int s = 0; s < 64; ++s) jaw.push_back(HeadMesh::surface(-0.55f, 2.f * kPi * static_cast<float>(s) / 64.f) * 1.002f);
        view3d::Polyline3 line;
        line.id = 1;
        line.points = jaw.data();
        line.count = jaw.size();
        line.closed = true;
        viewport_.setPolylines(&line, 1);

        scene_aspect_ = box.h > 0.f ? view3d::eyeAspect(box.w / box.h, stereo_) : 1.f;
        const view3d::ViewportEvents ev = viewport_.draw(ui, "head", box, camera_);
        if (ev.clicked_point) selected_ = ev.clicked_point;
        if (ev.dragging) {
            for (Anchor& anchor : anchors_) {
                if (anchor.id == ev.drag_point) anchor.position = ev.drag_position;
            }
            selected_ = ev.drag_point;
        }
        if (ev.dragging) {
            status_ = view::format("dragging point %u to (%.3f, %.3f, %.3f) m", ev.drag_point, static_cast<double>(ev.drag_position.x),
                                   static_cast<double>(ev.drag_position.y), static_cast<double>(ev.drag_position.z));
        } else if (ev.surface_hit) {
            status_ = view::format("surface: triangle %u at (%.3f, %.3f, %.3f) m", ev.hit_triangle, static_cast<double>(ev.hit_position.x),
                                   static_cast<double>(ev.hit_position.y), static_cast<double>(ev.hit_position.z));
        } else if (ev.hovered_point) {
            status_ = view::format("point %u - drag to move, click to select", ev.hovered_point);
        } else if (ev.hovered) {
            status_ = "drag: orbit   right drag / Shift: pan   wheel: zoom";
        }
    }

    gui::AppServices&   services_;
    view3d::Viewport    viewport_;
    HeadMesh            head_;
    view::ImageId       texture_;
    view3d::LayerId     layer_ = 0;
    std::vector<Anchor> anchors_;
    view3d::OrbitCamera camera_;
    std::vector<uint32_t> face_;                     // vrcholy predni poloviny hlavy
    int                 label_mode_ = 0;
    float               scene_aspect_ = 1.f;         // pomer stran obrazu jednoho oka (pro zamereni)
    view3d::StereoParams stereo_;
    int                 mode_ = 0;
    bool                wireframe_ = true;
    bool                textured_ = true;
    bool                animate_ = false;
    uint32_t            selected_ = 0;
    uint64_t            frame_ = 0;
    std::string         status_ = "drag: orbit   right drag / Shift: pan   wheel: zoom";
    std::string         stereo_shot_;
};

}  // namespace

int main(int argc, char** argv) {
    gui::AppSpec spec;
    spec.app_id = "hello-3d";
    spec.title = "Hello 3D";
    spec.width = 1280;
    spec.height = 760;
    return gui::runApp(spec, [](gui::AppServices& services) { return std::make_unique<Hello3dApp>(services); }, argc, argv);
}
