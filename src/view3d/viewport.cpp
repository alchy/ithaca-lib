// @component view3d
// @purpose   Viewport: vrstvy siti nad rendererem, kresleni scene do cile mimo obrazovku po ocich, mys (vyber, tah bodu, orbit, posun, zoom), render do obrazku.
// @depends   log, render_api, gui
// @thread    gui
#include <ithaca/view3d/viewport.h>

#include <ithaca/gui/app.h>
#include <ithaca/gui/images.h>
#include <ithaca/log/log.h>
#include <ithaca/render/renderer.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <string>
#include <vector>

namespace ithaca::view3d {

namespace {

// Polomer vyberu bodu mysi v logickych bodech (aspon; vetsi bod ma vetsi).
constexpr float kPickRadius = 8.f;
// Jak rychle se kamera otaci tahem [rad na logicky bod].
constexpr float kOrbitSpeed = 0.008f;
// Prah tahu v logickych bodech (mensi pohyb je klik).
constexpr float kDragThreshold = 3.f;

// Vrstva site: kopie dat (vyber paprskem) a sit v rendereru.
struct Layer {
    LayerId               id = 0;
    render::MeshId        mesh;
    std::vector<float>    positions;
    std::vector<uint32_t> triangles;
    MeshStyle             style;
    bool                  visible = true;
};

// Krivka zkopirovana do usecek pro renderer.
struct Line {
    uint32_t           id = 0;
    std::vector<float> segments;           // 6 cisel na usecku
    view::Rgba         color;
    float              width_px = 2.f;
    bool               on_top = false;
};

// Rozmer v pixelech a obdelnik oka v pixelech cile (y zdola, jak ho chce renderer).
struct PixelRect {
    int x = 0;
    int y = 0;
    int width = 0;
    int height = 0;
};

void copyMatrix(const Mat4& from, float to[16]) { std::memcpy(to, from.m, sizeof from.m); }

void copyColor(view::Rgba color, float to[4]) {
    to[0] = color.r;
    to[1] = color.g;
    to[2] = color.b;
    to[3] = color.a;
}

PixelRect eyePixels(const view::Box& viewport01, int width, int height) {
    PixelRect out;
    out.x = static_cast<int>(std::lround(viewport01.x * static_cast<float>(width)));
    out.width = static_cast<int>(std::lround((viewport01.x + viewport01.w) * static_cast<float>(width))) - out.x;
    // Cil ma pocatek vlevo dole: vyrez shora (y01) se prevede na vzdalenost od spodni hrany.
    const int top = static_cast<int>(std::lround(viewport01.y * static_cast<float>(height)));
    const int bottom = static_cast<int>(std::lround((viewport01.y + viewport01.h) * static_cast<float>(height)));
    out.y = height - bottom;
    out.height = bottom - top;
    return out;
}

view::Box eyeBox(const view::Box& box, const view::Box& viewport01) {
    return {box.x + viewport01.x * box.w, box.y + viewport01.y * box.h, viewport01.w * box.w, viewport01.h * box.h};
}

}  // namespace

struct Viewport::Impl {
    explicit Impl(gui::AppServices& services_ref) : services(services_ref), renderer(services_ref.renderer()) {}

    gui::AppServices&  services;
    render::IRenderer& renderer;
    std::vector<Layer> layers;
    LayerId            next_layer = 1;
    std::vector<PointMarker> points;
    std::vector<std::string> labels;        // kopie popisku (PointMarker::label ukazuje sem)
    Occluded           occluded = Occluded::Dim;
    std::vector<Line>  lines;
    StereoParams       stereo;
    view::Rgba         background{0.11f, 0.12f, 0.15f, 1.f};

    render::TargetId   target;              // cil kresleni okna (meni rozmer s boxem)
    view::ImageId      target_image;        // tentyz cil jako obrazek pro Ui
    view::Canvas*      last_canvas = nullptr;

    // Stav tahu bodu mezi snimky.
    uint32_t press_point = 0;               // bod pod mysi pri stisku (0 = stisk mimo body)
    bool     dragging_point = false;
    int      drag_eye = 0;                  // index oka v EyeView[], kde tah zacal
    Vec3     drag_start;
    float    grab_dx = 0.f;                 // posun mezi mysi a bodem v obraze oka (0..1)
    float    grab_dy = 0.f;
    bool     camera_drag = false;

    std::vector<float> scratch_positions;   // body pro renderer bez alokace kazdy snimek
    std::vector<float> scratch_colors;
    std::vector<float> scratch_sizes;
    LabelMode          label_mode = LabelMode::Arrange;
    std::vector<LabelRequest>       label_requests;   // popisky jednoho oka (bez alokace kazdy snimek)
    std::vector<LabelPlacement>     label_places;
    std::vector<const PointMarker*> label_points;

    Layer* findLayer(LayerId id) {
        for (Layer& layer : layers) {
            if (layer.id == id) return &layer;
        }
        return nullptr;
    }
    const PointMarker* findPoint(uint32_t id) const {
        for (const PointMarker& point : points) {
            if (point.id == id) return &point;
        }
        return nullptr;
    }

    // Oci pro obraz s pomerem stran `aspect`.
    int eyes(const OrbitCamera& camera, float aspect, EyeView out[2]) const {
        const CameraMatrices center = matrices(camera, eyeAspect(aspect, stereo));
        return stereoEyes(center, stereo, out);
    }

    // Lezi bod za nekterou viditelnou nepruhlednou siti (z pohledu oka)?
    bool hiddenBehindMesh(const CameraMatrices& camera, Vec3 p) const {
        Ray ray;
        ray.origin = camera.orthographic ? p - viewDirection(camera) * 1e3f : camera.eye;
        ray.direction = normalize(p - ray.origin);
        const float distance = length(p - ray.origin);
        for (const Layer& layer : layers) {
            if (!layer.visible || layer.style.shading == Shading::Cornea) continue;
            const MeshHit hit = raycastMesh(ray, MeshRef{layer.positions.data(), layer.positions.size() / 3, layer.triangles.data(),
                                                         layer.triangles.size() / 3});
            if (hit.hit && hit.t < distance - std::max(distance * 0.01f, 1e-4f)) return true;
        }
        return false;
    }

    static render::Material toMaterial(Shading shading) {
        switch (shading) {
            case Shading::Lit: return render::Material::Lit;
            case Shading::Unlit: return render::Material::Unlit;
            case Shading::Textured: return render::Material::Textured;
            case Shading::TexturedLit: return render::Material::TexturedLit;
            case Shading::Cornea: return render::Material::Cornea;
        }
        return render::Material::Lit;
    }

    // Kresleni sceny do prave otevreneho cile o rozmeru width x height pixelu.
    void renderScene(const OrbitCamera& camera, int width, int height, float pixel_scale, uint32_t hovered_point) {
        EyeView eye_views[2];
        const int eye_count = eyes(camera, static_cast<float>(width) / static_cast<float>(height), eye_views);
        for (int e = 0; e < eye_count; ++e) {
            const EyeView& eye = eye_views[e];
            const PixelRect rect = eyePixels(eye.viewport01, width, height);
            renderer.setViewport(rect.x, rect.y, rect.width, rect.height);
            float view[16];
            float proj[16];
            copyMatrix(eye.camera.view, view);
            copyMatrix(eye.camera.proj, proj);

            // 1. Site (nejdriv nepruhledne, pak pruhledne / alpha_blend / Cornea).
            renderer.setDepthTest(true);
            for (const bool transparent_pass : {false, true}) {
                for (const Layer& layer : layers) {
                    if (!layer.visible) continue;
                    const bool transparent = layer.style.shading == Shading::Cornea || layer.style.alpha_blend ||
                                             layer.style.color.a < 0.999f || !layer.style.surface;
                    if (transparent != transparent_pass) continue;
                    renderer.setBlend(transparent ? render::BlendMode::Alpha : render::BlendMode::None);
                    render::DrawMesh draw;
                    draw.mesh = layer.mesh;
                    draw.material = toMaterial(layer.style.shading);
                    std::memcpy(draw.view, view, sizeof view);
                    std::memcpy(draw.proj, proj, sizeof proj);
                    copyColor(layer.style.color, draw.color);
                    if (layer.style.texture.valid()) draw.texture = services.images().textureOf(layer.style.texture);
                    if (layer.style.bump_texture.valid()) draw.bump_texture = services.images().textureOf(layer.style.bump_texture);
                    draw.bump_strength = layer.style.bump_strength;
                    draw.specular = layer.style.specular;
                    draw.shininess = layer.style.shininess;
                    draw.alpha_blend = layer.style.alpha_blend;
                    draw.surface = layer.style.surface;
                    draw.wireframe = layer.style.wireframe;
                    copyColor(layer.style.wire_color, draw.wire_color);
                    draw.wire_width_px = layer.style.wire_width_px * pixel_scale;
                    renderer.drawMesh(draw);
                }
            }

            // 2. Krivky.
            renderer.setBlend(render::BlendMode::Alpha);
            for (const Line& line : lines) {
                if (line.segments.empty()) continue;
                render::DrawLines draw;
                draw.positions = line.segments.data();
                draw.segment_count = line.segments.size() / 6;
                copyColor(line.color, draw.color);
                draw.width_px = line.width_px * pixel_scale;
                std::memcpy(draw.view, view, sizeof view);
                std::memcpy(draw.proj, proj, sizeof proj);
                draw.depth_test = !line.on_top;
                renderer.drawLines(draw);
            }

            // 3. Znacky: podle Occluded nejdriv slaby pruchod bez testu hloubky, pak plny s testem.
            if (!points.empty()) {
                scratch_positions.clear();
                scratch_colors.clear();
                scratch_sizes.clear();
                for (const PointMarker& point : points) {
                    scratch_positions.insert(scratch_positions.end(), {point.position.x, point.position.y, point.position.z});
                    view::Rgba color = point.color;
                    if (point.selected) color = {std::min(1.f, color.r * 0.5f + 0.5f), std::min(1.f, color.g * 0.5f + 0.5f),
                                                 std::min(1.f, color.b * 0.5f + 0.5f), color.a};
                    scratch_colors.insert(scratch_colors.end(), {color.r, color.g, color.b, color.a});
                    float size = point.size_px * (point.selected ? 1.35f : 1.f) * (point.id == hovered_point ? 1.2f : 1.f);
                    scratch_sizes.push_back(size * pixel_scale);
                }
                render::DrawPoints draw;
                draw.positions = scratch_positions.data();
                draw.count = points.size();
                draw.colors = scratch_colors.data();
                draw.sizes_px = scratch_sizes.data();
                std::memcpy(draw.view, view, sizeof view);
                std::memcpy(draw.proj, proj, sizeof proj);
                if (occluded == Occluded::Dim) {
                    std::vector<float> dim = scratch_colors;
                    for (size_t i = 3; i < dim.size(); i += 4) dim[i] *= 0.35f;
                    render::DrawPoints faint = draw;
                    faint.colors = dim.data();
                    faint.depth_test = false;
                    renderer.drawPoints(faint);
                }
                draw.depth_test = occluded != Occluded::Show;
                renderer.drawPoints(draw);
            }
            renderer.setBlend(render::BlendMode::None);
            renderer.setDepthTest(false);
        }
    }

    // Popisky bodu na platne (v kazdem oku): podle LabelMode rozmistene bez prekryvu
    // (view3d/labels.h), jen pri najeti, nebo vzdy vpravo od bodu.
    void drawLabels(view::Canvas& canvas, const view::Box& box, const OrbitCamera& camera, uint32_t hovered_point) {
        EyeView eye_views[2];
        const int eye_count = eyes(camera, box.w / box.h, eye_views);
        const view::FontSpec font = view::Font::Small;
        const float text_h = canvas.lineHeight(font);
        for (int e = 0; e < eye_count; ++e) {
            const view::Box area = eyeBox(box, eye_views[e].viewport01);
            canvas.pushClip(area);
            label_requests.clear();
            label_points.clear();
            for (const PointMarker& point : points) {
                if (point.label == nullptr || point.label[0] == '\0') continue;
                const bool hovered = point.id == hovered_point;
                if (label_mode == LabelMode::HoverOnly && !hovered) continue;
                if (occluded == Occluded::Hide && hiddenBehindMesh(eye_views[e].camera, point.position)) continue;
                float x = 0.f;
                float y = 0.f;
                float depth = 0.f;
                if (!project(eye_views[e].camera, point.position, x, y, depth)) continue;
                LabelRequest request;
                request.anchor = {area.x + x * area.w, area.y + y * area.h};
                request.size = {canvas.textWidth(point.label, font) + 4.f, text_h};
                request.point_radius = point.size_px * 0.5f;
                request.priority = hovered ? 2 : point.selected ? 1 : 0;
                request.force = hovered || label_mode == LabelMode::Always;
                label_requests.push_back(request);
                label_points.push_back(&point);
            }
            label_places.assign(label_requests.size(), LabelPlacement{});
            if (label_mode == LabelMode::Always) {
                // Bez odsouvani: vpravo od bodu jako drive.
                for (size_t i = 0; i < label_requests.size(); ++i) {
                    const LabelRequest& r = label_requests[i];
                    label_places[i].box = {r.anchor.x + r.point_radius + 3.f, r.anchor.y - r.size.y * 0.5f, r.size.x, r.size.y};
                    label_places[i].visible = true;
                }
            } else {
                layoutLabels(label_requests.data(), label_requests.size(), area, label_places.data());
            }
            for (size_t i = 0; i < label_places.size(); ++i) {
                const LabelPlacement& place = label_places[i];
                if (!place.visible) continue;
                if (place.far) {
                    // Spojnice od bodu k odsunutemu popisku.
                    const view::Vec a = label_requests[i].anchor;
                    const view::Vec b{std::clamp(a.x, place.box.x, place.box.right()), std::clamp(a.y, place.box.y, place.box.bottom())};
                    canvas.line(a, b, view::Paint(view::Ink::TextDim), 1.f);
                }
                canvas.text({place.box.x + 2.f, place.box.y}, label_points[i]->label, view::Paint(view::Ink::Text), font);
            }
            canvas.popClip();
        }
    }

    // Zajisti cil kresleni daneho rozmeru a jeho obrazek. Vraci false pri chybe rendereru.
    bool ensureTarget(int width, int height) {
        if (!target.valid()) {
            Result<render::TargetId> created = renderer.createTarget(width, height, true);
            if (!created.ok()) {
                LOG_ERROR("view3d", "cannot create render target: %s", errorText(created.error()).c_str());
                return false;
            }
            target = created.value();
            Result<view::ImageId> image = services.images().wrapTexture(renderer.targetTexture(target));
            if (!image.ok()) {
                LOG_ERROR("view3d", "cannot show render target: %s", errorText(image.error()).c_str());
                return false;
            }
            target_image = image.value();
            return true;
        }
        const Status resized = renderer.resizeTarget(target, width, height);
        if (!resized.ok()) {
            LOG_ERROR("view3d", "cannot resize render target: %s", errorText(resized).c_str());
            return false;
        }
        return true;
    }
};

Viewport::Viewport(gui::AppServices& services) : impl_(std::make_unique<Impl>(services)) {}

Viewport::~Viewport() {
    Impl& s = *impl_;
    for (const Layer& layer : s.layers) s.renderer.destroyMesh(layer.mesh);
    if (s.target_image.valid()) s.services.images().release(s.target_image);
    if (s.target.valid()) s.renderer.destroyTarget(s.target);
}

Result<LayerId> Viewport::addMesh(const MeshView& mesh, const MeshStyle& style) {
    render::MeshDesc desc;
    desc.positions = mesh.positions;
    desc.vertex_count = mesh.vertex_count;
    desc.triangles = mesh.triangles;
    desc.triangle_count = mesh.triangle_count;
    desc.uv_per_corner = mesh.uv_per_corner;
    desc.uv_origin = mesh.uv_origin;
    Result<render::MeshId> created = impl_->renderer.createMesh(desc);
    if (!created.ok()) return created.error();
    Layer layer;
    layer.id = impl_->next_layer++;
    layer.mesh = created.value();
    layer.positions.assign(mesh.positions, mesh.positions + mesh.vertex_count * 3);
    layer.triangles.assign(mesh.triangles, mesh.triangles + mesh.triangle_count * 3);
    layer.style = style;
    impl_->layers.push_back(std::move(layer));
    return impl_->layers.back().id;
}

Status Viewport::updatePositions(LayerId id, const float* positions, size_t vertex_count) {
    Layer* layer = impl_->findLayer(id);
    if (layer == nullptr) return makeError(ErrorCode::NotFound, "Viewport::updatePositions: unknown layer");
    if (positions == nullptr || vertex_count * 3 != layer->positions.size()) {
        return makeError(ErrorCode::InvalidArgument, "Viewport::updatePositions: vertex count differs from addMesh");
    }
    const Status status = impl_->renderer.updateMeshPositions(layer->mesh, positions, vertex_count);
    if (!status.ok()) return status;
    layer->positions.assign(positions, positions + vertex_count * 3);
    return okStatus();
}

void Viewport::setStyle(LayerId id, const MeshStyle& style) {
    if (Layer* layer = impl_->findLayer(id)) layer->style = style;
}

void Viewport::setVisible(LayerId id, bool visible) {
    if (Layer* layer = impl_->findLayer(id)) layer->visible = visible;
}

void Viewport::removeMesh(LayerId id) {
    auto& layers = impl_->layers;
    for (auto it = layers.begin(); it != layers.end(); ++it) {
        if (it->id != id) continue;
        impl_->renderer.destroyMesh(it->mesh);
        layers.erase(it);
        return;
    }
}

void Viewport::setPoints(const PointMarker* points, size_t count, Occluded occluded) {
    Impl& s = *impl_;
    s.occluded = occluded;
    s.points.assign(points, points + (points ? count : 0));
    // Popisky se zkopiruji, aby ukazatel aplikace nemusel zit do kresleni.
    s.labels.assign(s.points.size(), std::string());
    for (size_t i = 0; i < s.points.size(); ++i) {
        if (s.points[i].label) s.labels[i] = s.points[i].label;
    }
    for (size_t i = 0; i < s.points.size(); ++i) {
        if (s.points[i].label) s.points[i].label = s.labels[i].c_str();
    }
}

void Viewport::setPolylines(const Polyline3* lines, size_t count) {
    Impl& s = *impl_;
    s.lines.clear();
    if (lines == nullptr) return;
    for (size_t i = 0; i < count; ++i) {
        const Polyline3& source = lines[i];
        if (source.points == nullptr || source.count < 2) continue;
        Line line;
        line.id = source.id;
        line.color = source.color;
        line.width_px = source.width_px;
        line.on_top = source.on_top;
        const size_t segments = source.closed ? source.count : source.count - 1;
        for (size_t k = 0; k < segments; ++k) {
            const Vec3 a = source.points[k];
            const Vec3 b = source.points[(k + 1) % source.count];
            line.segments.insert(line.segments.end(), {a.x, a.y, a.z, b.x, b.y, b.z});
        }
        s.lines.push_back(std::move(line));
    }
}

void Viewport::setLabelMode(LabelMode mode) { impl_->label_mode = mode; }
void Viewport::setStereo(const StereoParams& params) { impl_->stereo = params; }
const StereoParams& Viewport::stereo() const { return impl_->stereo; }
void Viewport::setBackground(view::Rgba color) { impl_->background = color; }
view::Canvas* Viewport::overlay() { return impl_->last_canvas; }

ViewportEvents Viewport::draw(view::Ui& ui, const char* id, view::Box box, OrbitCamera& camera) {
    Impl& s = *impl_;
    ViewportEvents events;
    if (box.empty()) return events;
    ui.pushId(id);

    // ---- 1. mys -------------------------------------------------------------------------------------
    const view::Pointer pointer = ui.pointer("view3d", box, kDragThreshold);
    const view::Input& input = ui.input();
    events.hovered = pointer.hovered;
    EyeView eye_views[2];
    const int eye_count = s.eyes(camera, box.w / box.h, eye_views);

    // Oko pod mysi a poloha mysi v nem (0..1).
    int mouse_eye = 0;
    for (int e = 0; e < eye_count; ++e) {
        if (eyeBox(box, eye_views[e].viewport01).contains(pointer.pos)) mouse_eye = e;
    }
    const view::Box mouse_box = eyeBox(box, eye_views[mouse_eye].viewport01);
    const float mouse_x = (pointer.pos.x - mouse_box.x) / mouse_box.w;
    const float mouse_y = (pointer.pos.y - mouse_box.y) / mouse_box.h;
    if (pointer.hovered) events.eye_under_mouse = eye_views[mouse_eye].eye;

    // Bod pod mysi (jen kdyz se zrovna nic netahne).
    uint32_t hovered = 0;
    if (pointer.hovered && !s.dragging_point && !s.camera_drag && !s.points.empty()) {
        // Nejvetsi polomer vyberu podle velikosti bodu.
        float radius = kPickRadius;
        for (const PointMarker& point : s.points) radius = std::max(radius, point.size_px * 0.5f + 2.f);
        std::vector<float> candidates;
        std::vector<uint32_t> ids;
        candidates.reserve(s.points.size() * 3);
        for (const PointMarker& point : s.points) {
            if (s.occluded == Occluded::Hide && s.hiddenBehindMesh(eye_views[mouse_eye].camera, point.position)) continue;
            candidates.insert(candidates.end(), {point.position.x, point.position.y, point.position.z});
            ids.push_back(point.id);
        }
        const PointPick pick = pickNearestPoint(eye_views[mouse_eye].camera, mouse_box.w, mouse_box.h, mouse_x, mouse_y, candidates.data(),
                                                ids.size(), radius);
        if (pick.index >= 0) hovered = ids[static_cast<size_t>(pick.index)];
    }
    events.hovered_point = hovered;

    if (pointer.pressed) {
        s.press_point = pointer.button == view::MouseLeft && !(pointer.mods & view::ModShift) ? hovered : 0;
        s.camera_drag = false;
        if (s.press_point != 0) {
            const PointMarker* point = s.findPoint(s.press_point);
            float x = 0.f;
            float y = 0.f;
            float depth = 0.f;
            s.drag_eye = mouse_eye;
            s.drag_start = point->position;
            s.grab_dx = 0.f;
            s.grab_dy = 0.f;
            if (project(eye_views[mouse_eye].camera, point->position, x, y, depth)) {
                s.grab_dx = x - mouse_x;
                s.grab_dy = y - mouse_y;
            }
        }
    }

    if (pointer.down && pointer.dragging) {
        const PointMarker* point = s.press_point != 0 ? s.findPoint(s.press_point) : nullptr;
        if (point != nullptr && !point->locked) {
            // Tah bodu podle jeho pravidla, v oku, kde tah zacal.
            if (!s.dragging_point) events.drag_started = true;
            s.dragging_point = true;
            const int e = std::min(s.drag_eye, eye_count - 1);
            const view::Box drag_box = eyeBox(box, eye_views[e].viewport01);
            const float x = (pointer.pos.x - drag_box.x) / drag_box.w + s.grab_dx;
            const float y = (pointer.pos.y - drag_box.y) / drag_box.h + s.grab_dy;
            const Ray ray = rayAt(eye_views[e].camera, x, y);
            Vec3 moved;
            events.drag_point = point->id;
            events.dragging = true;
            events.drag_position = solveDrag(point->drag, eye_views[e].camera, ray, s.drag_start, moved) ? moved : point->position;
        } else if (point == nullptr) {
            // Kamera: levy tah = orbit, pravy / prostredni / Shift + levy = posun.
            s.camera_drag = true;
            const view::Vec delta = input.mouse_delta;
            if (delta.x != 0.f || delta.y != 0.f) {
                const bool pan = pointer.button != view::MouseLeft || (pointer.mods & view::ModShift);
                if (pan) camera.pan(delta.x, delta.y, mouse_box.h);
                else camera.orbit(-delta.x * kOrbitSpeed, delta.y * kOrbitSpeed);
                events.camera_changed = true;
            }
        }
    }

    if (pointer.released) {
        if (s.dragging_point) {
            events.drag_ended = true;
            events.drag_point = s.press_point;
        } else if (pointer.clicked && pointer.button == view::MouseLeft) {
            if (s.press_point != 0) {
                events.clicked_point = s.press_point;
            } else {
                // Klik na povrch site: nejblizsi zasah ze vsech viditelnych vrstev (mimo pruhlednou rohovku).
                const Ray ray = rayAt(eye_views[mouse_eye].camera, mouse_x, mouse_y);
                float best = 0.f;
                for (const Layer& layer : s.layers) {
                    if (!layer.visible || layer.style.shading == Shading::Cornea) continue;
                    const MeshHit hit = raycastMesh(ray, MeshRef{layer.positions.data(), layer.positions.size() / 3, layer.triangles.data(),
                                                                 layer.triangles.size() / 3});
                    if (!hit.hit || (events.surface_hit && hit.t >= best)) continue;
                    best = hit.t;
                    events.surface_hit = true;
                    events.hit_layer = layer.id;
                    events.hit_triangle = hit.triangle;
                    std::copy(hit.bary, hit.bary + 3, events.hit_bary);
                    events.hit_position = hit.position;
                }
            }
        }
        s.dragging_point = false;
        s.camera_drag = false;
        s.press_point = 0;
    }

    if (pointer.hovered && pointer.wheel != 0.f && !s.dragging_point) {
        camera.zoom(std::pow(0.9f, pointer.wheel));
        events.camera_changed = true;
    }
    if (hovered != 0) ui.setMouseCursor(view::CursorShape::Hand);

    // ---- 2. kresleni do cile a ukazani jako obrazek ------------------------------------------------
    const float pixel_scale = std::max(1.f, s.services.pixelScale());
    const int width = std::max(1, static_cast<int>(std::lround(box.w * pixel_scale)));
    const int height = std::max(1, static_cast<int>(std::lround(box.h * pixel_scale)));
    view::Canvas& canvas = ui.canvas("view3d-canvas", box);
    s.last_canvas = &canvas;
    if (s.ensureTarget(width, height)) {
        const float clear[4] = {s.background.r, s.background.g, s.background.b, s.background.a};
        const Status began = s.renderer.beginTarget(s.target, clear);
        if (began.ok()) {
            s.renderScene(camera, width, height, pixel_scale, hovered);
            s.renderer.endTarget();
            // Textura cile ma radky zdola nahoru: zobrazit se svisle prevracenym vyrezem.
            canvas.image(s.target_image, box, view::Box{0.f, 1.f, 1.f, -1.f});
        } else {
            LOG_ERROR("view3d", "cannot draw into render target: %s", errorText(began).c_str());
        }
    }
    s.drawLabels(canvas, box, camera, hovered);
    ui.popId();
    return events;
}

Result<io::Image> Viewport::renderToImage(int width, int height, const OrbitCamera& camera) {
    if (width <= 0 || height <= 0) return makeError(ErrorCode::InvalidArgument, "Viewport::renderToImage: size must be positive");
    Impl& s = *impl_;
    Result<render::TargetId> created = s.renderer.createTarget(width, height, true);
    if (!created.ok()) return created.error();
    const render::TargetId target = created.value();
    const float clear[4] = {s.background.r, s.background.g, s.background.b, s.background.a};
    const Status began = s.renderer.beginTarget(target, clear);
    if (!began.ok()) {
        s.renderer.destroyTarget(target);
        return began;
    }
    s.renderScene(camera, width, height, 1.f, 0);
    s.renderer.endTarget();
    Result<io::Image> image = s.renderer.readTarget(target);
    s.renderer.destroyTarget(target);
    return image;
}

}  // namespace ithaca::view3d
