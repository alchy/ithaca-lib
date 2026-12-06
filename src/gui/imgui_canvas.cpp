// @component gui
// @purpose   Implementace view::Canvas nad kreslicim seznamem ImGui a spolecna oblast ukazatele.
// @depends   log, util, view, render_api, render
// @thread    gui
#include "imgui_canvas.h"

#include "fonts.h"
#include "input_map.h"
#include "theme_internal.h"

#include <ithaca/gui/theme.h>
#include <ithaca/log/log.h>
#include <ithaca/render/opengl.h>
#include <ithaca/util/i18n.h>

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace ithaca::gui {

namespace {

ImVec2 v(view::Vec p) { return ImVec2(p.x, p.y); }

// Maska rohu z kontraktu -> priznaky ImGui.
ImDrawFlags cornerFlags(uint8_t corners) {
    if (corners == view::CornersAll) return ImDrawFlags_RoundCornersAll;
    ImDrawFlags flags = ImDrawFlags_RoundCornersNone;
    if (corners & view::CornerTopLeft) flags |= ImDrawFlags_RoundCornersTopLeft;
    if (corners & view::CornerTopRight) flags |= ImDrawFlags_RoundCornersTopRight;
    if (corners & view::CornerBottomRight) flags |= ImDrawFlags_RoundCornersBottomRight;
    if (corners & view::CornerBottomLeft) flags |= ImDrawFlags_RoundCornersBottomLeft;
    if (flags != ImDrawFlags_RoundCornersNone) flags &= ~ImDrawFlags_RoundCornersNone;
    return flags;
}

}  // namespace

void UiShared::reportOnce(const char* what) {
    if (reported.insert(what).second) {
        LOG_WARN("gui", "view feature '%s' is not implemented yet (milestone M7)", what);
    }
}

void UiShared::notImplemented(const char* function, view::Box where) {
    reportOnce(function);
    if (ImGui::GetCurrentContext() == nullptr) return;
    char text[96];
    std::snprintf(text, sizeof text, "[%s: M7]", function);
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

view::Pointer pointerArea(UiShared& shared, const char* id, view::Box box, float drag_threshold) {
    view::Pointer out;
    if (box.empty()) return out;
    const ImGuiIO& io = ImGui::GetIO();
    const float threshold = drag_threshold < 0.f ? io.MouseDragThreshold : drag_threshold;

    // Neviditelne tlacitko na danem miste; poloha toku se po nem vrati, aby oblast nehybala
    // rozvrzenim (platno lezi pod widgety nebo vedle nich).
    const ImVec2 saved_cursor = ImGui::GetCursorScreenPos();
    ImGui::SetCursorScreenPos(ImVec2(box.x, box.y));
    ImGui::SetNextItemAllowOverlap();
    ImGui::InvisibleButton(id ? id : "pointer", ImVec2(box.w, box.h),
                           ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight | ImGuiButtonFlags_MouseButtonMiddle);
    const ImGuiID item = ImGui::GetItemID();
    const bool hovered = ImGui::IsItemHovered();
    const bool active = ImGui::IsItemActive();
    const bool activated = ImGui::IsItemActivated();
    const bool deactivated = ImGui::IsItemDeactivated();
    ImGui::SetCursorScreenPos(saved_cursor);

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

void ImGuiCanvas::begin(UiShared* shared, ImDrawList* draw_list, view::Box area, const char* id) {
    finish();
    shared_ = shared;
    draw_list_ = draw_list;
    area_ = area;
    id_ = id ? id : "";
    clip_depth_ = 0;
}

void ImGuiCanvas::finish() {
    if (draw_list_ == nullptr) return;
    while (clip_depth_ > 0) popClip();
    if (split_) {
        splitter_.Merge(draw_list_);
        split_ = false;
    }
}

void ImGuiCanvas::line(view::Vec a, view::Vec b, view::Paint p, float width) { draw_list_->AddLine(v(a), v(b), colorOf(p), width); }

void ImGuiCanvas::polyline(const view::Vec* pts, int n, view::Paint p, float width, bool closed) {
    if (pts == nullptr || n < 2) return;
    scratch_.resize(static_cast<size_t>(n));
    for (int i = 0; i < n; ++i) scratch_[static_cast<size_t>(i)] = v(pts[i]);
    draw_list_->AddPolyline(scratch_.data(), n, colorOf(p), closed ? ImDrawFlags_Closed : ImDrawFlags_None, width);
}

void ImGuiCanvas::fill(const view::Vec* pts, int n, view::Paint p) {
    if (pts == nullptr || n < 3) return;
    scratch_.resize(static_cast<size_t>(n));
    for (int i = 0; i < n; ++i) scratch_[static_cast<size_t>(i)] = v(pts[i]);
    draw_list_->AddConvexPolyFilled(scratch_.data(), n, colorOf(p));
}

void ImGuiCanvas::rect(view::Box b, view::Paint p, float radius, uint8_t corners) {
    draw_list_->AddRectFilled(v(b.topLeft()), v(b.bottomRight()), colorOf(p), radius, cornerFlags(corners));
}

void ImGuiCanvas::frame(view::Box b, view::Paint p, float radius, float width, uint8_t corners) {
    draw_list_->AddRect(v(b.topLeft()), v(b.bottomRight()), colorOf(p), radius, cornerFlags(corners), width);
}

void ImGuiCanvas::disc(view::Vec center, float radius, view::Paint p) { draw_list_->AddCircleFilled(v(center), radius, colorOf(p)); }

void ImGuiCanvas::circle(view::Vec center, float radius, view::Paint p, float width) {
    draw_list_->AddCircle(v(center), radius, colorOf(p), 0, width);
}

void ImGuiCanvas::triangle(view::Vec a, view::Vec b, view::Vec c, view::Paint p) {
    draw_list_->AddTriangleFilled(v(a), v(b), v(c), colorOf(p));
}

void ImGuiCanvas::bezier(view::Vec a, view::Vec control, view::Vec b, view::Paint p, float width) {
    draw_list_->AddBezierQuadratic(v(a), v(control), v(b), colorOf(p), width);
}

void ImGuiCanvas::bezierCubic(view::Vec a, view::Vec c1, view::Vec c2, view::Vec b, view::Paint p, float width) {
    draw_list_->AddBezierCubic(v(a), v(c1), v(c2), v(b), colorOf(p), width);
}

void ImGuiCanvas::arc(view::Vec center, float radius, float a0, float a1, view::Paint p, float width) {
    draw_list_->PathArcTo(v(center), radius, a0, a1);
    draw_list_->PathStroke(colorOf(p), ImDrawFlags_None, width);
}

void ImGuiCanvas::gradient(view::Box b, view::Paint top_left, view::Paint top_right, view::Paint bottom_right, view::Paint bottom_left) {
    draw_list_->AddRectFilledMultiColor(v(b.topLeft()), v(b.bottomRight()), colorOf(top_left), colorOf(top_right),
                                        colorOf(bottom_right), colorOf(bottom_left));
}

void ImGuiCanvas::lines(const view::Vec* points, int segment_count, view::Paint p, float width) {
    if (points == nullptr) return;
    const ImU32 color = colorOf(p);
    for (int i = 0; i < segment_count; ++i) draw_list_->AddLine(v(points[2 * i]), v(points[2 * i + 1]), color, width);
}

void ImGuiCanvas::mesh(const view::Vec* points, const view::Rgba* colors, int point_count, const uint32_t* triangles,
                       int triangle_count) {
    if (points == nullptr || colors == nullptr || triangles == nullptr || point_count <= 0) return;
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
                if (index >= static_cast<uint32_t>(point_count)) {
                    // Index mimo rozsah je chyba volajiciho; misto padu se zapise prvni vrchol.
                    draw_list_->PrimWriteIdx(static_cast<ImDrawIdx>(draw_list_->_VtxCurrentIdx));
                    draw_list_->PrimWriteVtx(v(points[0]), white_uv, 0);
                    continue;
                }
                const view::Rgba& c = colors[index];
                draw_list_->PrimWriteIdx(static_cast<ImDrawIdx>(draw_list_->_VtxCurrentIdx));
                draw_list_->PrimWriteVtx(v(points[index]), white_uv, ImGui::ColorConvertFloat4ToU32(ImVec4(c.r, c.g, c.b, c.a)));
            }
        }
    }
}

void ImGuiCanvas::image(view::ImageId image, view::Box dst, view::Box src_uv, float alpha, float radius) {
    const ImTextureID texture = shared_->textureOf(image);
    if (texture == ImTextureID{} || dst.empty()) return;
    const ImU32 tint = IM_COL32(255, 255, 255, static_cast<int>(std::clamp(alpha, 0.f, 1.f) * 255.f + 0.5f));
    const ImVec2 uv0(src_uv.x, src_uv.y);
    const ImVec2 uv1(src_uv.right(), src_uv.bottom());
    if (radius > 0.f) draw_list_->AddImageRounded(texture, v(dst.topLeft()), v(dst.bottomRight()), uv0, uv1, tint, radius);
    else draw_list_->AddImage(texture, v(dst.topLeft()), v(dst.bottomRight()), uv0, uv1, tint);
}

void ImGuiCanvas::imageTiled(view::ImageId, view::Box dst, float, float, float) { shared_->notImplemented("Canvas::imageTiled", dst); }

void ImGuiCanvas::pushClip(view::Box b) {
    draw_list_->PushClipRect(v(b.topLeft()), v(b.bottomRight()), true);
    ++clip_depth_;
}

void ImGuiCanvas::popClip() {
    if (clip_depth_ <= 0) return;
    draw_list_->PopClipRect();
    --clip_depth_;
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
    // Dve vrstvy stinu pod obdelnikem (prevzato z wdg::softShadow).
    const float alpha = isDarkTheme() ? 0.28f : 0.07f;
    for (int i = 0; i < 2; ++i) {
        const float grow = 2.f + 6.f * static_cast<float>(i);
        draw_list_->AddRectFilled(ImVec2(b.x - grow * 0.5f, b.y + grow * 0.5f), ImVec2(b.right() + grow * 0.5f, b.bottom() + grow),
                                  IM_COL32(0, 0, 0, static_cast<int>(alpha * (i == 0 ? 1.f : 0.45f) * 255.f)), radius + grow);
    }
}

void ImGuiCanvas::grain(view::Box b, float, float) { shared_->notImplemented("Canvas::grain", b); }
void ImGuiCanvas::paper(view::Box b, float, float) { shared_->notImplemented("Canvas::paper", b); }

void ImGuiCanvas::text(view::Vec at, const char* s, view::Paint p, view::FontSpec f, view::Align a) {
    if (s == nullptr) return;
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
    const ImU32 grid = colorOf(view::Paint(view::Ink::LineSoft));
    for (int i = 1; i < cols; ++i) {
        const float x = b.x + b.w * static_cast<float>(i) / static_cast<float>(cols);
        draw_list_->AddLine(ImVec2(x, b.y + 1.f), ImVec2(x, b.bottom() - 1.f), grid);
    }
    for (int i = 1; i < rows; ++i) {
        const float y = b.y + b.h * static_cast<float>(i) / static_cast<float>(rows);
        draw_list_->AddLine(ImVec2(b.x + 1.f, y), ImVec2(b.right() - 1.f, y), grid);
    }
    frame(b, view::Ink::Line, radius, 1.f, view::CornersAll);
    return inner(b, radius);
}

float ImGuiCanvas::plotRadius() const { return kPlotRadius; }

void ImGuiCanvas::plotCurve(view::Box plot, const float* values, int count, view::Paint line_paint, view::Paint fill_paint, bool filled) {
    if (values == nullptr || count < 2 || plot.empty()) return;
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
