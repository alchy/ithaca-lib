// @component gui
// @purpose   Implementace view::Canvas nad kreslicim seznamem ImGui, spolecna oblast ukazatele a textury stetce.
// @depends   log, util, io, view, render_api, render
// @thread    gui
//
// Orez: platno sdili kreslici seznam okna s widgety, ktere se kresli pozdeji. Orez na plochu platna
// (a orezy z pushClip) se proto nasazuje jen PO DOBU jednoho kresliciho volani - nikdy nezustava
// zapnuty mezi volanimi, takze nemuze oriznout cizi widget.
#include "imgui_canvas.h"

#include "fonts.h"
#include "input_map.h"
#include "theme_internal.h"

#include <ithaca/gui/theme.h>
#include <ithaca/io/image.h>
#include <ithaca/log/log.h>
#include <ithaca/render/opengl.h>
#include <ithaca/util/i18n.h>

#include <imgui_internal.h>

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace ithaca::gui {

namespace {

ImVec2 v(view::Vec p) { return ImVec2(p.x, p.y); }

// Maska rohu z kontraktu -> priznaky ImGui.
ImDrawFlags cornerFlags(uint8_t corners) {
    if (corners == view::CornersAll) return ImDrawFlags_RoundCornersAll;
    ImDrawFlags flags = 0;
    if (corners & view::CornerTopLeft) flags |= ImDrawFlags_RoundCornersTopLeft;
    if (corners & view::CornerTopRight) flags |= ImDrawFlags_RoundCornersTopRight;
    if (corners & view::CornerBottomRight) flags |= ImDrawFlags_RoundCornersBottomRight;
    if (corners & view::CornerBottomLeft) flags |= ImDrawFlags_RoundCornersBottomLeft;
    return flags == 0 ? ImDrawFlags_RoundCornersNone : flags;
}

// Prunik dvou obdelniku (prazdny = sirka nebo vyska 0).
view::Box intersect(view::Box a, view::Box b) {
    const float x0 = std::max(a.x, b.x);
    const float y0 = std::max(a.y, b.y);
    const float x1 = std::min(a.right(), b.right());
    const float y1 = std::min(a.bottom(), b.bottom());
    return {x0, y0, std::max(0.f, x1 - x0), std::max(0.f, y1 - y0)};
}

// Orez kresliciho seznamu po dobu jednoho kresliciho volani platna.
class ClipScope {
public:
    ClipScope(ImDrawList* draw_list, bool enabled, view::Box box) : draw_list_(enabled ? draw_list : nullptr) {
        if (draw_list_) draw_list_->PushClipRect(ImVec2(box.x, box.y), ImVec2(box.right(), box.bottom()), true);
    }
    ~ClipScope() {
        if (draw_list_) draw_list_->PopClipRect();
    }
    ClipScope(const ClipScope&) = delete;
    ClipScope& operator=(const ClipScope&) = delete;

private:
    ImDrawList* draw_list_;
};

// Deterministicky generator pro textury stetce (zadne soubory, stejny vysledek pri kazdem behu).
struct Noise {
    uint32_t seed = 0x1234567u;
    float next() {
        seed = seed * 1664525u + 1013904223u;
        return static_cast<float>(seed >> 8) / 16777216.f;
    }
};

// Zrno papiru: bily sum s vyhlazenou pruhlednosti, periodicky (dlazdi se). Prevzato z ithaca-legacy.
io::Image makeGrainImage() {
    const int n = 128;
    Noise noise;
    std::vector<float> values(static_cast<size_t>(n * n));
    for (float& value : values) value = noise.next();
    io::Image image = io::makeImage(n, n, io::PixelFormat::Rgba8);
    for (int y = 0; y < n; ++y) {
        for (int x = 0; x < n; ++x) {
            float sum = 0.f;
            for (int dy = -1; dy <= 1; ++dy) {
                for (int dx = -1; dx <= 1; ++dx) sum += values[static_cast<size_t>(((y + dy + n) % n) * n + (x + dx + n) % n)];
            }
            sum = sum / 9.f * 0.6f + values[static_cast<size_t>(y * n + x)] * 0.4f;
            const float alpha = std::clamp((sum - 0.35f) * 2.2f, 0.f, 1.f);
            uint8_t* pixel = &image.pixels[(static_cast<size_t>(y) * n + static_cast<size_t>(x)) * 4u];
            pixel[0] = pixel[1] = pixel[2] = 255;
            pixel[3] = static_cast<uint8_t>(alpha * 255.f);
        }
    }
    return image;
}

// Skvrny platna: nekolik mekkych kruhovych skvrn s tmavsim okrajem, okraj textury do nuly.
io::Image makeBlotImage() {
    const int n = 256;
    Noise noise;
    std::vector<float> alpha(static_cast<size_t>(n * n), 0.f);
    for (int k = 0; k < 7; ++k) {
        const float cx = 40.f + noise.next() * 176.f;
        const float cy = 40.f + noise.next() * 176.f;
        const float radius = 40.f + noise.next() * 60.f;
        for (int y = 0; y < n; ++y) {
            for (int x = 0; x < n; ++x) {
                const float fx = static_cast<float>(x) - cx;
                const float fy = static_cast<float>(y) - cy;
                const float d = std::sqrt(fx * fx + fy * fy) / radius;
                if (d >= 1.f) continue;
                const float body = (1.f - d * d) * 0.55f;
                const float rim = std::exp(-std::pow((d - 0.9f) / 0.07f, 2.f)) * 0.25f;
                float& target = alpha[static_cast<size_t>(y * n + x)];
                target = std::min(1.f, target + body + rim);
            }
        }
    }
    io::Image image = io::makeImage(n, n, io::PixelFormat::Rgba8);
    for (int y = 0; y < n; ++y) {
        for (int x = 0; x < n; ++x) {
            const float edge = static_cast<float>(std::min(std::min(x, n - 1 - x), std::min(y, n - 1 - y))) / 24.f;
            uint8_t* pixel = &image.pixels[(static_cast<size_t>(y) * n + static_cast<size_t>(x)) * 4u];
            pixel[0] = pixel[1] = pixel[2] = 255;
            pixel[3] = static_cast<uint8_t>(std::clamp(alpha[static_cast<size_t>(y * n + x)] * std::min(1.f, edge), 0.f, 1.f) * 255.f);
        }
    }
    return image;
}

}  // namespace

// ====== UiShared ===================================================================================

void UiShared::reportOnce(const char* what) {
    if (reported.insert(what).second) {
        LOG_WARN("gui", "view feature '%s' is not implemented yet", what);
    }
}

void UiShared::notImplemented(const char* function, view::Box where) {
    reportOnce(function);
    if (ImGui::GetCurrentContext() == nullptr) return;
    char text[96];
    std::snprintf(text, sizeof text, "[%s]", function);
    const ResolvedFont font = resolveFont(view::Font::Small);
    const ImU32 color = colorOf(view::Paint(view::Ink::Warn));
    if (where.empty()) {
        ImGui::PushStyleColor(ImGuiCol_Text, color);
        ImGui::TextUnformatted(text);
        ImGui::PopStyleColor();
    } else {
        ImGui::GetWindowDrawList()->AddText(font.font, font.size, ImVec2(where.x + 2.f, where.y + 2.f), color, text);
    }
}

ImTextureID UiShared::textureOf(view::ImageId image) const {
    if (images == nullptr || renderer == nullptr || !image.valid()) return ImTextureID{};
    const render::TextureId texture = images->textureOf(image);
    if (!texture.valid()) return ImTextureID{};
    return static_cast<ImTextureID>(render::nativeTextureHandle(*renderer, texture));
}

ImTextureID UiShared::grainTexture() {
    if (renderer == nullptr) return ImTextureID{};
    if (!grain_texture.valid()) {
        render::TextureOptions options;
        options.wrap = render::TextureWrap::Repeat;
        const Result<render::TextureId> created = renderer->createTexture(makeGrainImage(), options);
        if (created.ok()) grain_texture = created.value();
    }
    return grain_texture.valid() ? static_cast<ImTextureID>(render::nativeTextureHandle(*renderer, grain_texture)) : ImTextureID{};
}

ImTextureID UiShared::blotTexture() {
    if (renderer == nullptr) return ImTextureID{};
    if (!blot_texture.valid()) {
        const Result<render::TextureId> created = renderer->createTexture(makeBlotImage());
        if (created.ok()) blot_texture = created.value();
    }
    return blot_texture.valid() ? static_cast<ImTextureID>(render::nativeTextureHandle(*renderer, blot_texture)) : ImTextureID{};
}

void UiShared::releaseBrushTextures() {
    if (renderer == nullptr) return;
    if (grain_texture.valid()) renderer->destroyTexture(grain_texture);
    if (blot_texture.valid()) renderer->destroyTexture(blot_texture);
    grain_texture = {};
    blot_texture = {};
}

// ====== oblast ukazatele ===========================================================================

view::Pointer pointerArea(UiShared& shared, const char* id, view::Box box, float drag_threshold) {
    view::Pointer out;
    if (box.empty()) return out;
    const ImGuiIO& io = ImGui::GetIO();
    const float threshold = drag_threshold < 0.f ? io.MouseDragThreshold : drag_threshold;

    // Neviditelne tlacitko na danem miste; poloha toku se po nem vrati, aby oblast nehybala
    // rozvrzenim. Oblast smi byt prekryta POZDEJI kreslenymi widgety (tlacitko pres viewport):
    // ty pak maji prednost.
    const ImVec2 saved_cursor = ImGui::GetCursorScreenPos();
    ImGui::SetCursorScreenPos(ImVec2(box.x, box.y));
    ImGui::SetNextItemAllowOverlap();
    ImGui::InvisibleButton(id ? id : "pointer", ImVec2(box.w, box.h),
                           ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight | ImGuiButtonFlags_MouseButtonMiddle);
    const ImGuiID item = ImGui::GetItemID();
    bool hovered = ImGui::IsItemHovered();
    const bool active = ImGui::IsItemActive();
    const bool activated = ImGui::IsItemActivated();
    const bool deactivated = ImGui::IsItemDeactivated();
    ImGui::SetCursorScreenPos(saved_cursor);

    // ImGui oznaci prekryvatelnou oblast za "pod mysi" az ve druhem snimku (ceka, zda si mys
    // nevezme widget nad ni). Pro stranku to plati hned: mys je v obdelniku, okno je pod mysi a
    // zadny jiny widget ji nedrzi ani nad ni nelezel v minulem snimku.
    if (!hovered && !active) {
        const ImGuiID claimed = ImGui::GetHoveredID();           // v tomto snimku, jinak z minuleho
        const ImGuiID held = ImGui::GetActiveID();
        hovered = ImGui::IsMouseHoveringRect(ImVec2(box.x, box.y), ImVec2(box.right(), box.bottom())) &&
                  ImGui::IsWindowHovered(ImGuiHoveredFlags_AllowWhenBlockedByActiveItem) && (claimed == 0 || claimed == item) &&
                  (held == 0 || held == item);
    }

    PointerState& state = shared.pointers[item];
    out.hovered = hovered;
    out.pos = {io.MousePos.x, io.MousePos.y};
    out.mods = currentMods();
    out.wheel = hovered ? io.MouseWheel : 0.f;

    if (activated) {
        // Ktere tlacitko oblast aktivovalo (ImGui pouziva 0 leve, 1 prave, 2 prostredni - shodne).
        state.button = view::MouseLeft;
        for (int button = 0; button < 3; ++button) {
            if (ImGui::IsMouseClicked(button)) state.button = button;
        }
        state.start = out.pos;
        state.dragging = false;
        out.pressed = true;
    }
    out.button = state.button;
    out.drag_start = state.start;
    if (active || deactivated) out.drag_delta = out.pos - state.start;
    if (active) {
        out.down = true;
        const float distance = std::sqrt(out.drag_delta.x * out.drag_delta.x + out.drag_delta.y * out.drag_delta.y);
        if (!state.dragging && distance > threshold) {
            state.dragging = true;
            out.drag_started = true;
        }
        out.dragging = state.dragging;
    }
    if (deactivated) {
        out.released = true;
        if (state.dragging) out.drag_ended = true;
        else if (hovered) out.clicked = true;
        state.dragging = false;
    }
    out.double_clicked = hovered && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left);
    return out;
}

// ====== platno =====================================================================================

// Orez pro jedno kreslici volani (viz uvod souboru).
#define ITHACA_CANVAS_CLIP() ClipScope clip_scope(draw_list_, clip_to_area_ || !clips_.empty(), clipBox())

void ImGuiCanvas::begin(UiShared* shared, ImDrawList* draw_list, view::Box area, const char* id, bool clip_to_area) {
    finish();
    shared_ = shared;
    draw_list_ = draw_list;
    area_ = area;
    id_ = id ? id : "";
    clip_to_area_ = clip_to_area;
    clips_.clear();
}

void ImGuiCanvas::finish() {
    if (draw_list_ == nullptr) return;
    clips_.clear();
    if (split_) {
        splitter_.Merge(draw_list_);
        split_ = false;
    }
}

view::Box ImGuiCanvas::clipBox() const {
    view::Box box = clip_to_area_ ? area_ : view::Box{-1.0e6f, -1.0e6f, 2.0e6f, 2.0e6f};
    for (const view::Box& clip : clips_) box = intersect(box, clip);
    return box;
}

float ImGuiCanvas::scale() const { return uiScale(); }

void ImGuiCanvas::line(view::Vec a, view::Vec b, view::Paint p, float width) {
    ITHACA_CANVAS_CLIP();
    draw_list_->AddLine(v(a), v(b), colorOf(p), width);
}

void ImGuiCanvas::polyline(const view::Vec* pts, int n, view::Paint p, float width, bool closed) {
    if (pts == nullptr || n < 2) return;
    ITHACA_CANVAS_CLIP();
    scratch_.resize(static_cast<size_t>(n));
    for (int i = 0; i < n; ++i) scratch_[static_cast<size_t>(i)] = v(pts[i]);
    draw_list_->AddPolyline(scratch_.data(), n, colorOf(p), closed ? ImDrawFlags_Closed : ImDrawFlags_None, width);
}

void ImGuiCanvas::fill(const view::Vec* pts, int n, view::Paint p) {
    if (pts == nullptr || n < 3) return;
    ITHACA_CANVAS_CLIP();
    scratch_.resize(static_cast<size_t>(n));
    for (int i = 0; i < n; ++i) scratch_[static_cast<size_t>(i)] = v(pts[i]);
    draw_list_->AddConvexPolyFilled(scratch_.data(), n, colorOf(p));
}

void ImGuiCanvas::rect(view::Box b, view::Paint p, float radius, uint8_t corners) {
    ITHACA_CANVAS_CLIP();
    draw_list_->AddRectFilled(v(b.topLeft()), v(b.bottomRight()), colorOf(p), radius, cornerFlags(corners));
}

void ImGuiCanvas::frame(view::Box b, view::Paint p, float radius, float width, uint8_t corners) {
    ITHACA_CANVAS_CLIP();
    draw_list_->AddRect(v(b.topLeft()), v(b.bottomRight()), colorOf(p), radius, cornerFlags(corners), width);
}

void ImGuiCanvas::disc(view::Vec center, float radius, view::Paint p) {
    ITHACA_CANVAS_CLIP();
    draw_list_->AddCircleFilled(v(center), radius, colorOf(p));
}

void ImGuiCanvas::circle(view::Vec center, float radius, view::Paint p, float width) {
    ITHACA_CANVAS_CLIP();
    draw_list_->AddCircle(v(center), radius, colorOf(p), 0, width);
}

void ImGuiCanvas::triangle(view::Vec a, view::Vec b, view::Vec c, view::Paint p) {
    ITHACA_CANVAS_CLIP();
    draw_list_->AddTriangleFilled(v(a), v(b), v(c), colorOf(p));
}

void ImGuiCanvas::bezier(view::Vec a, view::Vec control, view::Vec b, view::Paint p, float width) {
    ITHACA_CANVAS_CLIP();
    draw_list_->AddBezierQuadratic(v(a), v(control), v(b), colorOf(p), width);
}

void ImGuiCanvas::bezierCubic(view::Vec a, view::Vec c1, view::Vec c2, view::Vec b, view::Paint p, float width) {
    ITHACA_CANVAS_CLIP();
    draw_list_->AddBezierCubic(v(a), v(c1), v(c2), v(b), colorOf(p), width);
}

void ImGuiCanvas::arc(view::Vec center, float radius, float a0, float a1, view::Paint p, float width) {
    ITHACA_CANVAS_CLIP();
    draw_list_->PathArcTo(v(center), radius, a0, a1);
    draw_list_->PathStroke(colorOf(p), ImDrawFlags_None, width);
}

void ImGuiCanvas::gradient(view::Box b, view::Paint top_left, view::Paint top_right, view::Paint bottom_right, view::Paint bottom_left) {
    ITHACA_CANVAS_CLIP();
    draw_list_->AddRectFilledMultiColor(v(b.topLeft()), v(b.bottomRight()), colorOf(top_left), colorOf(top_right),
                                        colorOf(bottom_right), colorOf(bottom_left));
}

void ImGuiCanvas::lines(const view::Vec* points, int segment_count, view::Paint p, float width) {
    if (points == nullptr) return;
    ITHACA_CANVAS_CLIP();
    const ImU32 color = colorOf(p);
    for (int i = 0; i < segment_count; ++i) draw_list_->AddLine(v(points[2 * i]), v(points[2 * i + 1]), color, width);
}

void ImGuiCanvas::mesh(const view::Vec* points, const view::Rgba* colors, int point_count, const uint32_t* triangles,
                       int triangle_count) {
    if (points == nullptr || colors == nullptr || triangles == nullptr || point_count <= 0) return;
    ITHACA_CANVAS_CLIP();
    // Vrcholy se zapisuji po trojuhelnicich (bez sdileni) a po davkach, aby se vesly do 16bitovych
    // indexu ImGui i u site se statisici vrcholu.
    const ImVec2 white_uv = ImGui::GetFontTexUvWhitePixel();
    const int kBatch = 16384;
    for (int first = 0; first < triangle_count; first += kBatch) {
        const int count = std::min(kBatch, triangle_count - first);
        draw_list_->PrimReserve(count * 3, count * 3);
        for (int t = first; t < first + count; ++t) {
            for (int corner = 0; corner < 3; ++corner) {
                const uint32_t index = triangles[3 * t + corner];
                draw_list_->PrimWriteIdx(static_cast<ImDrawIdx>(draw_list_->_VtxCurrentIdx));
                if (index >= static_cast<uint32_t>(point_count)) {
                    // Index mimo rozsah je chyba volajiciho; misto padu se zapise pruhledny prvni vrchol.
                    draw_list_->PrimWriteVtx(v(points[0]), white_uv, 0);
                    continue;
                }
                const view::Rgba& c = colors[index];
                draw_list_->PrimWriteVtx(v(points[index]), white_uv, ImGui::ColorConvertFloat4ToU32(ImVec4(c.r, c.g, c.b, c.a)));
            }
        }
    }
}

void ImGuiCanvas::image(view::ImageId image, view::Box dst, view::Box src_uv, float alpha, float radius) {
    const ImTextureID texture = shared_->textureOf(image);
    if (texture == ImTextureID{} || dst.empty()) return;
    ITHACA_CANVAS_CLIP();
    const ImU32 tint = IM_COL32(255, 255, 255, static_cast<int>(std::clamp(alpha, 0.f, 1.f) * 255.f + 0.5f));
    const ImVec2 uv0(src_uv.x, src_uv.y);
    const ImVec2 uv1(src_uv.right(), src_uv.bottom());
    if (radius > 0.f) draw_list_->AddImageRounded(texture, v(dst.topLeft()), v(dst.bottomRight()), uv0, uv1, tint, radius);
    else draw_list_->AddImage(texture, v(dst.topLeft()), v(dst.bottomRight()), uv0, uv1, tint);
}

void ImGuiCanvas::imageTiled(view::ImageId image, view::Box dst, float tile_px, float alpha, float radius) {
    const ImTextureID texture = shared_->textureOf(image);
    if (texture == ImTextureID{} || dst.empty() || tile_px <= 0.f) return;
    (void)radius;      // dlazdice se orezavaji na obdelnik; zaobleni rohu se u dlazdeni nekresli
    // Textury obrazku se mimo rozsah 0..1 neopakuji, proto se dlazdice kresli jedna po druhe a
    // orezem se zarovnaji na `dst`.
    const view::Box clip = intersect(clipBox(), dst);
    if (clip.empty()) return;
    ClipScope clip_scope(draw_list_, true, clip);
    const ImU32 tint = IM_COL32(255, 255, 255, static_cast<int>(std::clamp(alpha, 0.f, 1.f) * 255.f + 0.5f));
    for (float y = dst.y; y < dst.bottom(); y += tile_px) {
        if (y + tile_px < clip.y || y > clip.bottom()) continue;
        for (float x = dst.x; x < dst.right(); x += tile_px) {
            if (x + tile_px < clip.x || x > clip.right()) continue;
            draw_list_->AddImage(texture, ImVec2(x, y), ImVec2(x + tile_px, y + tile_px), ImVec2(0, 0), ImVec2(1, 1), tint);
        }
    }
}

void ImGuiCanvas::pushClip(view::Box b) { clips_.push_back(b); }

void ImGuiCanvas::popClip() {
    if (!clips_.empty()) clips_.pop_back();
}

void ImGuiCanvas::setLayer(view::CanvasLayer layer) {
    if (!split_) {
        if (layer == view::CanvasLayer::Front) return;   // vychozi vrstva, neni co delit
        splitter_.Split(draw_list_, 2);
        split_ = true;
    }
    splitter_.SetCurrentChannel(draw_list_, layer == view::CanvasLayer::Back ? 0 : 1);
}

void ImGuiCanvas::glow(view::Box b, view::Paint p, float radius, float strength) {
    ITHACA_CANVAS_CLIP();
    // Dve mekke vrstvy kolem obdelniku (prevzato z wdg::aura).
    const float base_alpha = (isDarkTheme() ? 0.20f : 0.16f) * strength;
    for (int i = 0; i < 2; ++i) {
        const float grow = 3.f + 4.f * static_cast<float>(i);
        view::Paint layer = p;
        layer.alpha = p.alpha * base_alpha * (i == 0 ? 1.f : 0.5f);
        draw_list_->AddRectFilled(ImVec2(b.x - grow, b.y - grow + 2.f), ImVec2(b.right() + grow, b.bottom() + grow + 2.f),
                                  colorOf(layer), radius + grow);
    }
}

void ImGuiCanvas::shadow(view::Box b, float radius) {
    ITHACA_CANVAS_CLIP();
    // Dve vrstvy stinu pod obdelnikem (prevzato z wdg::softShadow).
    const float alpha = isDarkTheme() ? 0.28f : 0.07f;
    for (int i = 0; i < 2; ++i) {
        const float grow = 2.f + 6.f * static_cast<float>(i);
        draw_list_->AddRectFilled(ImVec2(b.x - grow * 0.5f, b.y + grow * 0.5f), ImVec2(b.right() + grow * 0.5f, b.bottom() + grow),
                                  IM_COL32(0, 0, 0, static_cast<int>(alpha * (i == 0 ? 1.f : 0.45f) * 255.f)), radius + grow);
    }
}

void ImGuiCanvas::grain(view::Box b, float radius, float strength) {
    // Zrno papiru: opakovana textura sumu v barve textu; `strength` 0..1 je jeji kryti.
    const ImTextureID texture = shared_->grainTexture();
    if (texture == ImTextureID{} || b.empty()) return;
    ITHACA_CANVAS_CLIP();
    view::Paint paint(view::Ink::Text, std::clamp(strength, 0.f, 1.f) * 0.35f);
    const float tile = 128.f;                              // jedna dlazdice = 128 logickych bodu
    const ImVec2 uv1(b.w / tile, b.h / tile);              // textura se opakuje (GL_REPEAT)
    if (radius > 0.f) draw_list_->AddImageRounded(texture, v(b.topLeft()), v(b.bottomRight()), ImVec2(0, 0), uv1, colorOf(paint), radius);
    else draw_list_->AddImage(texture, v(b.topLeft()), v(b.bottomRight()), ImVec2(0, 0), uv1, colorOf(paint));
}

void ImGuiCanvas::paper(view::Box b, float alpha, float drift) {
    // Skvrny platna: dve roztazene vrstvy mekkych skvrn v barvach platna motivu, ktere se s
    // `drift` pomalu posouvaji proti sobe.
    const ImTextureID texture = shared_->blotTexture();
    if (texture == ImTextureID{} || b.empty()) return;
    const view::Box clip = intersect(clipBox(), b);
    if (clip.empty()) return;
    ClipScope clip_scope(draw_list_, true, clip);
    const Palette& p = palette();
    const float k = std::clamp(alpha, 0.f, 1.f);
    const float shift_x = std::sin(drift) * b.w * 0.06f;
    const float shift_y = std::cos(drift * 0.7f) * b.h * 0.06f;
    const float grow_x = b.w * 0.15f;
    const float grow_y = b.h * 0.15f;
    draw_list_->AddImage(texture, ImVec2(b.x - grow_x + shift_x, b.y - grow_y + shift_y), ImVec2(b.right() + grow_x + shift_x, b.bottom() + grow_y + shift_y),
                         ImVec2(0, 0), ImVec2(1, 1), colorOf(p.canvas_peach, k * 0.55f));
    draw_list_->AddImage(texture, ImVec2(b.x - grow_x - shift_x, b.y - grow_y - shift_y), ImVec2(b.right() + grow_x - shift_x, b.bottom() + grow_y - shift_y),
                         ImVec2(1, 1), ImVec2(0, 0), colorOf(p.canvas_cool, k * 0.45f));
}

void ImGuiCanvas::text(view::Vec at, const char* s, view::Paint p, view::FontSpec f, view::Align a) {
    if (s == nullptr) return;
    ITHACA_CANVAS_CLIP();
    const char* shown = util::i18n::tr(s);
    const ResolvedFont font = resolveFont(f);
    if (a != view::Align::Left) {
        const float width = measureText(font, shown);
        at.x -= a == view::Align::Center ? width * 0.5f : width;
    }
    draw_list_->AddText(font.font, font.size, v(at), colorOf(p), shown);
}

float ImGuiCanvas::textWidth(const char* s, view::FontSpec f) const {
    if (s == nullptr) return 0.f;
    return measureText(resolveFont(f), util::i18n::tr(s));
}

float ImGuiCanvas::lineHeight(view::FontSpec f) const { return resolveFont(f).size; }

void ImGuiCanvas::textFit(view::Vec at, const char* s, float max_w, view::Paint p, view::FontSpec f, view::Align a) {
    if (s == nullptr) return;
    // Preklad pred merenim: zkracuje se text, ktery se opravdu zobrazi.
    view::Canvas::textFit(at, util::i18n::tr(s), max_w, p, f, a);
}

void ImGuiCanvas::label(view::Vec at, const char* s, view::Align a) { text(at, s, view::Ink::Label, view::Font::Label, a); }

view::Box ImGuiCanvas::plotFrame(view::Box b, int cols, int rows) {
    const float radius = plotRadius();
    rect(b, view::Paint(view::Ink::Trough, isDarkTheme() ? 0.85f : 0.9f), radius, view::CornersAll);
    {
        ITHACA_CANVAS_CLIP();
        const ImU32 grid = colorOf(view::Paint(view::Ink::LineSoft));
        for (int i = 1; i < cols; ++i) {
            const float x = b.x + b.w * static_cast<float>(i) / static_cast<float>(cols);
            draw_list_->AddLine(ImVec2(x, b.y + 1.f), ImVec2(x, b.bottom() - 1.f), grid);
        }
        for (int i = 1; i < rows; ++i) {
            const float y = b.y + b.h * static_cast<float>(i) / static_cast<float>(rows);
            draw_list_->AddLine(ImVec2(b.x + 1.f, y), ImVec2(b.right() - 1.f, y), grid);
        }
    }
    frame(b, view::Ink::Line, radius, 1.f, view::CornersAll);
    return inner(b, radius);
}

float ImGuiCanvas::plotRadius() const { return S(kPlotRadius); }

void ImGuiCanvas::plotCurve(view::Box plot, const float* values, int count, view::Paint line_paint, view::Paint fill_paint, bool filled) {
    if (values == nullptr || count < 2 || plot.empty()) return;
    ITHACA_CANVAS_CLIP();
    scratch_.resize(static_cast<size_t>(count));
    for (int i = 0; i < count; ++i) {
        const float u = static_cast<float>(i) / static_cast<float>(count - 1);
        const float value = std::clamp(values[i], 0.f, 1.f);
        scratch_[static_cast<size_t>(i)] = ImVec2(plot.x + u * plot.w, plot.bottom() - value * plot.h);
    }
    if (filled) {
        // Vypln pod krivkou po ctyruhelnicich (kazdy je konvexni).
        view::Paint soft = fill_paint;
        soft.alpha = fill_paint.alpha * 0.35f;
        const ImU32 color = colorOf(soft);
        for (int i = 0; i + 1 < count; ++i) {
            const ImVec2 a = scratch_[static_cast<size_t>(i)];
            const ImVec2 b = scratch_[static_cast<size_t>(i + 1)];
            draw_list_->AddQuadFilled(a, b, ImVec2(b.x, plot.bottom()), ImVec2(a.x, plot.bottom()), color);
        }
    }
    draw_list_->AddPolyline(scratch_.data(), count, colorOf(line_paint), ImDrawFlags_None, 1.5f);
}

view::Pointer ImGuiCanvas::pointer(view::Box b, const char* id, float drag_threshold) {
    ImGui::PushID(id_.c_str());
    const view::Pointer out = pointerArea(*shared_, id, b, drag_threshold);
    ImGui::PopID();
    return out;
}

bool ImGuiCanvas::tapped(view::Box b, const char* id) {
    const view::Pointer state = pointer(b, id, -1.f);
    return state.clicked && state.button == view::MouseLeft;
}

bool ImGuiCanvas::dragged(view::Box b, const char* id, view::Vec& pos) {
    const view::Pointer state = pointer(b, id, 0.f);
    if (!state.down || state.button != view::MouseLeft) return false;
    pos = state.pos;
    return true;
}

}  // namespace ithaca::gui
