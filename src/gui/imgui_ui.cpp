// @component gui
// @purpose   Implementace view::Ui nad Dear ImGui: prostredi, rozvrzeni, kontejnery, text, tlacitka, hodnoty, tabulky, platno, obrazky.
// @depends   view
// @thread    gui
//
// Jak je to postavene:
//   * cely snimek se kresli do jednoho korenoveho okna ImGui pres celou plochu (bez ramu a pozadi);
//     panely a rolovaci oblasti jsou jeho podokna;
//   * identita widgetu: ImGui::PushID(id) + popisek "prelozeny text###w" - id tedy nezavisi na
//     jazyku ani na popisku;
//   * place(box) = presna poloha a sirka dalsiho widgetu; jinak tok ImGui;
//   * text se kresli primo do kresliciho seznamu (role pisma muze mit libovolnou velikost) a misto
//     pro nej se v toku rezervuje prazdnym prvkem.
#include "imgui_ui.h"

#include "fonts.h"
#include "input_map.h"
#include "theme_internal.h"

#include <ithaca/gui/theme.h>
#include <ithaca/view/format.h>
#include <ithaca/view/spacing.h>

#include <algorithm>
#include <cfloat>
#include <cmath>

namespace ithaca::gui {

namespace {

using util::i18n::tr;

ImVec2 v(view::Vec p) { return ImVec2(p.x, p.y); }
view::Box boxOf(ImVec2 lo, ImVec2 hi) { return {lo.x, lo.y, hi.x - lo.x, hi.y - lo.y}; }

// Popisek widgetu pro ImGui: prelozeny text + pevne id "###w" (identitu dava PushID okolo).
std::string labelOf(const char* label) {
    std::string out = label ? tr(label) : "";
    out += "###w";
    return out;
}

// Barva s pruhlednosti aktualniho stylu (zakazana skupina je sedsi).
ImU32 styled(const view::Paint& paint) { return ImGui::GetColorU32(colorOf(paint)); }
ImU32 styledRgb(unsigned rgb, float alpha = 1.f) { return ImGui::GetColorU32(colorOf(rgb, alpha)); }

ImGuiDir dirOf(view::Direction direction) {
    switch (direction) {
        case view::Direction::Left:  return ImGuiDir_Left;
        case view::Direction::Right: return ImGuiDir_Right;
        case view::Direction::Up:    return ImGuiDir_Up;
        case view::Direction::Down:  return ImGuiDir_Down;
    }
    return ImGuiDir_Right;
}

// Zpetne volani InputText: zvetsi std::string, kdyz uzivatel pise za jeho konec.
int resizeString(ImGuiInputTextCallbackData* data) {
    if (data->EventFlag == ImGuiInputTextFlags_CallbackResize) {
        auto* text = static_cast<std::string*>(data->UserData);
        text->resize(static_cast<size_t>(data->BufTextLen));
        data->Buf = text->data();
    }
    return 0;
}

const char* kRootWindow = "##ithaca-root";

}  // namespace

ImGuiUi::ImGuiUi(UiShared& shared) : shared_(shared) {}

// ====== snimek ===================================================================================

void ImGuiUi::beginFrame(const view::FrameInfo& frame) {
    shared_.frame = frame;
    fillInput(shared_.input);
    placed_.reset();
    next_width_ = -1.f;
    align_text_ = false;
    last_box_ = {};
    last_hovered_ = false;
    canvas_count_ = 0;

    const ImGuiIO& io = ImGui::GetIO();
    // Platno okna: jemny prechod barev motivu za vsemi widgety.
    const Palette& p = palette();
    ImGui::GetBackgroundDrawList()->AddRectFilledMultiColor(ImVec2(0.f, 0.f), io.DisplaySize, colorOf(p.canvas_cool),
                                                            colorOf(p.canvas_warm), colorOf(p.canvas_peach), colorOf(p.canvas_warm));

    ImGui::SetNextWindowPos(ImVec2(0.f, 0.f));
    ImGui::SetNextWindowSize(io.DisplaySize);
    const ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
                                   ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoBackground |
                                   ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse;
    ImGui::Begin(kRootWindow, nullptr, flags);
    background_canvas_.begin(&shared_, ImGui::GetBackgroundDrawList(), area(), "background");
}

void ImGuiUi::endFrame() {
    finishCanvases();
    background_canvas_.finish();
    while (!scopes_.empty()) popTextScope();     // neuzavrena oblast textu nesmi prezit snimek
    locks_.clear();
    ImGui::End();
}

void ImGuiUi::finishCanvases() {
    for (size_t i = 0; i < canvas_count_; ++i) canvases_[i]->finish();
}

ImGuiCanvas& ImGuiUi::nextCanvas() {
    if (canvas_count_ == canvases_.size()) canvases_.push_back(std::make_unique<ImGuiCanvas>());
    return *canvases_[canvas_count_++];
}

// ====== prostredi ==================================================================================

view::Box ImGuiUi::area() const {
    const ImVec2 size = ImGui::GetIO().DisplaySize;
    return {0.f, 0.f, size.x, size.y};
}

view::Metrics ImGuiUi::metrics() const {
    const ImGuiStyle& style = ImGui::GetStyle();
    view::Metrics out;
    out.item_spacing_x = style.ItemSpacing.x;
    out.item_spacing_y = style.ItemSpacing.y;
    out.frame_padding_x = style.FramePadding.x;
    out.frame_padding_y = style.FramePadding.y;
    out.frame_height = ImGui::GetFrameHeight();
    out.drag_threshold = ImGui::GetIO().MouseDragThreshold;
    return out;
}

void ImGuiUi::setMouseCursor(view::CursorShape shape) {
    ImGuiMouseCursor cursor = ImGuiMouseCursor_Arrow;
    switch (shape) {
        case view::CursorShape::Arrow:            cursor = ImGuiMouseCursor_Arrow; break;
        case view::CursorShape::Hand:             cursor = ImGuiMouseCursor_Hand; break;
        case view::CursorShape::ResizeHorizontal: cursor = ImGuiMouseCursor_ResizeEW; break;
        case view::CursorShape::ResizeVertical:   cursor = ImGuiMouseCursor_ResizeNS; break;
        case view::CursorShape::Move:             cursor = ImGuiMouseCursor_ResizeAll; break;
        case view::CursorShape::Text:             cursor = ImGuiMouseCursor_TextInput; break;
        case view::CursorShape::Crosshair:        cursor = ImGuiMouseCursor_ResizeAll; break;   // ImGui krizek nema
        case view::CursorShape::NotAllowed:       cursor = ImGuiMouseCursor_NotAllowed; break;
    }
    ImGui::SetMouseCursor(cursor);
}

// ====== rozvrzeni ====================================================================================

void ImGuiUi::place(view::Box box) { placed_ = box; }
view::Vec ImGuiUi::cursorPos() const {
    const ImVec2 pos = ImGui::GetCursorScreenPos();
    return {pos.x, pos.y};
}
void ImGuiUi::setCursorPos(view::Vec pos) { ImGui::SetCursorScreenPos(v(pos)); }
void ImGuiUi::sameLine(float gap) { ImGui::SameLine(0.f, gap < 0.f ? -1.f : gap); }
void ImGuiUi::sameLineAt(float offset) { ImGui::SameLine(offset); }
void ImGuiUi::newLine() { ImGui::NewLine(); }
void ImGuiUi::spacing(float height) {
    if (height < 0.f) ImGui::Spacing();
    else ImGui::Dummy(ImVec2(0.f, height));
}
void ImGuiUi::indent(float width) { ImGui::Indent(width < 0.f ? 0.f : width); }
void ImGuiUi::unindent(float width) { ImGui::Unindent(width < 0.f ? 0.f : width); }
void ImGuiUi::setNextWidth(float width) { next_width_ = width; }
view::Vec ImGuiUi::available() const {
    const ImVec2 avail = ImGui::GetContentRegionAvail();
    return {avail.x, avail.y};
}
float ImGuiUi::textWidth(const char* text, view::FontSpec font) const {
    if (text == nullptr) return 0.f;
    return measureText(resolveFont(font), tr(text));
}
float ImGuiUi::lineHeight(view::FontSpec font) const { return resolveFont(font).size; }
void ImGuiUi::alignTextToFrame() {
    ImGui::AlignTextToFramePadding();
    align_text_ = true;
}
void ImGuiUi::beginGroup() { ImGui::BeginGroup(); }
view::Box ImGuiUi::endGroup() {
    ImGui::EndGroup();
    rememberBox(boxOf(ImGui::GetItemRectMin(), ImGui::GetItemRectMax()));
    return last_box_;
}
void ImGuiUi::pushId(const char* id) { ImGui::PushID(id ? id : ""); }
void ImGuiUi::pushId(int index) { ImGui::PushID(index); }
void ImGuiUi::popId() { ImGui::PopID(); }
void ImGuiUi::pushTextScope(const char* scope) {
    scope_names_.emplace_back(scope ? scope : "");
    scopes_.push_back(std::make_unique<util::i18n::Scope>(scope ? scope_names_.back().c_str() : nullptr));
}
void ImGuiUi::popTextScope() {
    if (scopes_.empty()) return;
    scopes_.pop_back();
    scope_names_.pop_back();
}
void ImGuiUi::focusNext() { ImGui::SetKeyboardFocusHere(); }
void ImGuiUi::beginDisabled(bool disabled) { ImGui::BeginDisabled(disabled); }
void ImGuiUi::endDisabled() { ImGui::EndDisabled(); }

void ImGuiUi::beginLocked(const hooks::LockInfo& lock) {
    locks_.push_back(lock);
    ImGui::BeginDisabled(lock.locked);
    ImGui::BeginGroup();
}

void ImGuiUi::endLocked() {
    ImGui::EndGroup();
    ImGui::EndDisabled();
    if (locks_.empty()) return;
    const hooks::LockInfo lock = locks_.back();
    locks_.pop_back();
    const ImVec2 lo = ImGui::GetItemRectMin();
    const ImVec2 hi = ImGui::GetItemRectMax();
    rememberBox(boxOf(lo, hi));
    // Tooltip rekne, ktera uloha data drzi. Zbytek okna zustava zivy.
    if (lock.locked && ImGui::IsMouseHoveringRect(lo, hi)) {
        ImGui::SetTooltip("%s", view::format(tr("%s is running"), tr(lock.job_label.c_str())).c_str());
    }
}

ImVec2 ImGuiUi::prepareItem() {
    ImVec2 size(0.f, 0.f);
    if (placed_) {
        ImGui::SetCursorScreenPos(ImVec2(placed_->x, placed_->y));
        if (placed_->w > 0.f) ImGui::SetNextItemWidth(placed_->w);
        size = ImVec2(placed_->w, placed_->h);
    } else if (next_width_ > 0.f) {
        ImGui::SetNextItemWidth(next_width_);
        size.x = next_width_;
    }
    return size;
}

view::Response ImGuiUi::finishItem(bool clicked, bool changed) {
    view::Response out;
    out.clicked = clicked;
    out.changed = changed;
    out.hovered = ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled);
    out.active = ImGui::IsItemActive();
    out.activated = ImGui::IsItemActivated();
    out.deactivated = ImGui::IsItemDeactivated();
    out.double_clicked = ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left);
    out.secondary_clicked = ImGui::IsItemClicked(ImGuiMouseButton_Right);
    out.edited = ImGui::IsItemDeactivatedAfterEdit();
    out.box = boxOf(ImGui::GetItemRectMin(), ImGui::GetItemRectMax());
    last_box_ = out.box;
    last_hovered_ = out.hovered;
    placed_.reset();
    next_width_ = -1.f;
    align_text_ = false;
    return out;
}

void ImGuiUi::rememberBox(view::Box box) {
    last_box_ = box;
    last_hovered_ = ImGui::IsMouseHoveringRect(v(box.topLeft()), v(box.bottomRight()));
    placed_.reset();
    next_width_ = -1.f;
    align_text_ = false;
}

// ====== kontejnery =====================================================================================

bool ImGuiUi::beginPanel(const char* id, view::Box box, const view::PanelStyle& style) {
    finishCanvases();
    const view::Metrics m{};
    const float pad_x = style.padding >= 0.f ? style.padding : m.panel_padding_x;
    const float pad_y = style.padding >= 0.f ? style.padding : m.panel_padding_y;
    ImGui::SetCursorScreenPos(ImVec2(box.x, box.y));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(pad_x, pad_y));
    ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, style.radius);
    ImGui::PushStyleColor(ImGuiCol_ChildBg, style.background ? colorOf(palette().panel, style.background_alpha * 0.6f) : IM_COL32(0, 0, 0, 0));

    ImGuiChildFlags child_flags = ImGuiChildFlags_AlwaysUseWindowPadding;
    if (style.border) child_flags |= ImGuiChildFlags_Borders;
    if (style.auto_height) child_flags |= ImGuiChildFlags_AutoResizeY;
    ImGuiWindowFlags window_flags = ImGuiWindowFlags_NoSavedSettings;
    if (!style.scroll_y) window_flags |= ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse;
    if (!style.scrollbar) window_flags |= ImGuiWindowFlags_NoScrollbar;
    if (!style.accepts_input) window_flags |= ImGuiWindowFlags_NoMouseInputs | ImGuiWindowFlags_NoNav;

    const bool visible = ImGui::BeginChild(id ? id : "panel", ImVec2(box.w, style.auto_height ? 0.f : box.h), child_flags, window_flags);
    ImGui::PopStyleColor();
    ImGui::PopStyleVar(2);
    placed_.reset();
    if (!visible) {
        // ImGui chce EndChild i po neuspechu; kontrakt rika "endPanel jen po true".
        ImGui::EndChild();
        return false;
    }
    if (style.focus_on_appear && ImGui::IsWindowAppearing()) ImGui::SetWindowFocus();
    return true;
}

void ImGuiUi::endPanel() {
    finishCanvases();
    ImGui::EndChild();
    rememberBox(boxOf(ImGui::GetItemRectMin(), ImGui::GetItemRectMax()));
}

view::Box ImGuiUi::card(const char* id, view::Box box, const char* title, const view::CardStyle& style) {
    (void)id;
    ImDrawList* draw_list = ImGui::GetWindowDrawList();
    const Palette& p = palette();
    const bool dark = p.dark;
    const ImVec2 lo = v(box.topLeft());
    const ImVec2 hi = v(box.bottomRight());

    // Stin, plocha a obrys karty.
    const float shadow_alpha = dark ? 0.28f : 0.07f;
    for (int i = 0; i < 2; ++i) {
        const float grow = 2.f + 6.f * static_cast<float>(i);
        draw_list->AddRectFilled(ImVec2(lo.x - grow * 0.5f, lo.y + grow * 0.5f), ImVec2(hi.x + grow * 0.5f, hi.y + grow),
                                 IM_COL32(0, 0, 0, static_cast<int>(shadow_alpha * (i == 0 ? 1.f : 0.45f) * 255.f)), kCardRadius + grow);
    }
    draw_list->AddRectFilled(lo, hi, styledRgb(p.panel, dark ? 0.88f : 0.92f), kCardRadius);
    draw_list->AddRect(lo, hi, styledRgb(p.hair, 0.7f), kCardRadius);

    const view::Inset pad = view::padFor(kCardRadius);
    view::Box inner = box.inset(pad.x, pad.y);
    if (title != nullptr && title[0] != '\0') {
        const ResolvedFont font = resolveFont(view::Font::Label);
        float x = inner.x;
        if (style.dot > 0) {
            draw_list->AddCircleFilled(ImVec2(x + 4.f, inner.y + font.size * 0.5f), 4.f, styledRgb(accentRgb(style.dot)));
            x += 14.f;
        }
        const char* shown = tr(title);
        draw_list->AddText(font.font, font.size, ImVec2(x, inner.y), styledRgb(p.muted), shown);
        if (style.subtitle != nullptr && style.subtitle[0] != '\0') {
            const ResolvedFont small = resolveFont(view::Font::Small);
            const float title_width = measureText(font, shown);
            draw_list->AddText(small.font, small.size, ImVec2(x + title_width + 10.f, inner.y - 1.f), styledRgb(p.faint), tr(style.subtitle));
        }
        const float used = font.size + 8.f;
        inner.y += used;
        inner.h = std::max(0.f, inner.h - used);
    }
    rememberBox(box);
    return inner;
}

bool ImGuiUi::beginScroll(const char* id, view::Box box, const view::ScrollOptions& options) {
    finishCanvases();
    ImGui::SetCursorScreenPos(ImVec2(box.x, box.y));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(2.f, 2.f));
    ImGui::PushStyleColor(ImGuiCol_ChildBg, options.background ? colorOf(palette().trough, 0.6f) : IM_COL32(0, 0, 0, 0));
    ImGuiWindowFlags window_flags = ImGuiWindowFlags_NoSavedSettings;
    if (!options.scrollbar) window_flags |= ImGuiWindowFlags_NoScrollbar;
    if (!options.wheel) window_flags |= ImGuiWindowFlags_NoScrollWithMouse;
    const bool visible = ImGui::BeginChild(id ? id : "scroll", ImVec2(box.w, box.h), ImGuiChildFlags_AlwaysUseWindowPadding, window_flags);
    ImGui::PopStyleColor();
    ImGui::PopStyleVar();
    placed_.reset();
    if (!visible) {
        ImGui::EndChild();
        return false;
    }
    return true;
}

void ImGuiUi::endScroll() {
    finishCanvases();
    ImGui::EndChild();
    rememberBox(boxOf(ImGui::GetItemRectMin(), ImGui::GetItemRectMax()));
}

float ImGuiUi::scrollY() const { return ImGui::GetScrollY(); }
void ImGuiUi::setScrollY(float y) { ImGui::SetScrollY(std::clamp(y, 0.f, std::max(0.f, ImGui::GetScrollMaxY()))); }
float ImGuiUi::scrollMaxY() const { return ImGui::GetScrollMaxY(); }

void ImGuiUi::setContentHeight(float height) {
    // Prazdny prvek na konci obsahu: ImGui podle nej spocita rozsah rolovani.
    const ImVec2 saved = ImGui::GetCursorPos();
    ImGui::SetCursorPos(ImVec2(0.f, std::max(0.f, height)));
    ImGui::Dummy(ImVec2(0.f, 0.f));
    ImGui::SetCursorPos(saved);
}

void ImGuiUi::openPopup(const char*) { shared_.notImplemented("Ui::openPopup"); }
bool ImGuiUi::beginPopup(const char*) {
    shared_.notImplemented("Ui::beginPopup");
    return false;
}
void ImGuiUi::endPopup() { shared_.notImplemented("Ui::endPopup"); }
void ImGuiUi::closePopup() { shared_.notImplemented("Ui::closePopup"); }
bool ImGuiUi::beginModal(const char*, const char*, const view::ModalOptions&) {
    shared_.notImplemented("Ui::beginModal");
    return false;
}
view::ModalAction ImGuiUi::endModal() {
    shared_.notImplemented("Ui::endModal");
    return view::ModalAction::None;
}
bool ImGuiUi::menuItem(const char*, const char*, const char*, bool) {
    shared_.notImplemented("Ui::menuItem");
    return false;
}
float ImGuiUi::splitter(const char*, view::Box box, view::Direction) {
    shared_.notImplemented("Ui::splitter", box);
    return 0.f;
}

// ====== text ============================================================================================

void ImGuiUi::drawText(const char* translated, const view::TextStyle& style) {
    if (translated == nullptr) return;
    const ResolvedFont font = resolveFont(style.font);
    const float wrap = style.wrap_width > 0.f ? style.wrap_width : 0.f;
    const ImVec2 size = font.font->CalcTextSizeA(font.size, FLT_MAX, wrap, translated);

    ImVec2 pos = ImGui::GetCursorScreenPos();
    float region_width = wrap > 0.f ? std::max(wrap, size.x) : size.x;
    float height = size.y;
    if (placed_) {
        pos = ImVec2(placed_->x, placed_->y);
        ImGui::SetCursorScreenPos(pos);
        if (placed_->w > 0.f) region_width = placed_->w;
    } else if (align_text_) {
        // Text na radku s tlacitky: stejna vyska a svisly stred jako ramecek.
        const float frame_height = ImGui::GetFrameHeight();
        pos.y += std::max(0.f, (frame_height - size.y) * 0.5f);
        height = std::max(height, frame_height);
    }
    float offset_x = 0.f;
    if (style.align == view::Align::Center) offset_x = (region_width - size.x) * 0.5f;
    if (style.align == view::Align::Right) offset_x = region_width - size.x;

    ImGui::GetWindowDrawList()->AddText(font.font, font.size, ImVec2(pos.x + offset_x, pos.y), styled(style.paint), translated, nullptr, wrap);
    ImGui::Dummy(ImVec2(region_width, height));
    rememberBox(boxOf(ImGui::GetItemRectMin(), ImGui::GetItemRectMax()));
}

void ImGuiUi::text(const char* text) {
    if (text == nullptr) return;
    view::TextStyle style;
    style.font = view::Font::Body;
    drawText(tr(text), style);
}
void ImGuiUi::textStyled(const char* text, const view::TextStyle& style) {
    if (text == nullptr) return;
    drawText(tr(text), style);
}
void ImGuiUi::textWrapped(const char* text, float width) {
    if (text == nullptr) return;
    view::TextStyle style;
    style.font = view::Font::Body;
    style.wrap_width = width > 0.f ? width : std::max(1.f, ImGui::GetContentRegionAvail().x);
    drawText(tr(text), style);
}
void ImGuiUi::textFit(const char* text, float max_width, const view::TextStyle& style) {
    if (text == nullptr) return;
    const char* translated = tr(text);
    const ResolvedFont font = resolveFont(style.font);
    const std::string shown = view::fitText(translated, max_width, [&](const char* candidate) { return measureText(font, candidate); });
    drawText(shown.c_str(), style);
    // Zkraceny text ukaze cele zneni v tooltipu.
    if (shown != translated && last_hovered_) ImGui::SetTooltip("%s", translated);
}
void ImGuiUi::eyebrow(const char* text) {
    if (text == nullptr) return;
    ImGui::Dummy(ImVec2(0.f, 2.f));
    view::TextStyle style;
    style.font = view::Font::Label;
    style.paint = view::Ink::Label;
    drawText(tr(text), style);
}
void ImGuiUi::hint(const char* text) {
    if (text == nullptr) return;
    view::TextStyle style;
    style.font = view::Font::Small;
    style.paint = view::Ink::Hint;
    drawText(tr(text), style);
}
void ImGuiUi::bullet(const char* text) {
    if (text == nullptr) return;
    ImGui::Bullet();
    ImGui::SameLine();
    this->text(text);
}
void ImGuiUi::separator() { ImGui::Separator(); }
void ImGuiUi::separatorText(const char* text) { ImGui::SeparatorText(text ? tr(text) : ""); }
void ImGuiUi::hairline() {
    const ImVec2 pos = ImGui::GetCursorScreenPos();
    const float width = std::max(1.f, ImGui::GetContentRegionAvail().x);
    ImGui::GetWindowDrawList()->AddLine(ImVec2(pos.x, pos.y + 2.f), ImVec2(pos.x + width, pos.y + 2.f), styled(view::Ink::LineSoft));
    ImGui::Dummy(ImVec2(width, 5.f));
}
void ImGuiUi::tooltip(const char* text) {
    if (text != nullptr && last_hovered_) ImGui::SetTooltip("%s", tr(text));
}
void ImGuiUi::brand(const char* text) {
    if (text == nullptr) return;
    view::TextStyle style;
    style.font = view::Font::Brand;
    style.paint = view::Ink::Text;
    drawText(tr(text), style);
}

// ====== tlacitka a volby ====================================================================================

view::Response ImGuiUi::button(const char* id, const char* label, const view::ButtonStyle& style) {
    ImVec2 size = prepareItem();
    if (!placed_) {
        if (style.width > 0.f) size.x = style.width;
        if (style.height > 0.f) size.y = style.height;
    }
    const Palette& p = palette();
    int pushed_colors = 0;
    if (style.primary) {
        // Zvyraznena hlavni akce: plna pastelova plocha.
        ImGui::PushStyleColor(ImGuiCol_Button, colorOf(mixRgb(p.panel, p.aqua, 0.60f)));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, colorOf(mixRgb(p.panel, p.aqua, 0.75f)));
        ImGui::PushStyleColor(ImGuiCol_ButtonActive, colorOf(p.aqua));
        pushed_colors = 3;
    } else if (style.ink != view::Ink::Fill) {
        // Role barvy plochy (napr. Coral = varovna akce).
        const ImU32 base = colorOf(view::Paint(style.ink, 0.55f));
        ImGui::PushStyleColor(ImGuiCol_Button, base);
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, colorOf(view::Paint(style.ink, 0.75f)));
        ImGui::PushStyleColor(ImGuiCol_ButtonActive, colorOf(view::Paint(style.ink, 0.95f)));
        pushed_colors = 3;
    }
    if (style.icon != view::Icon::None) shared_.reportOnce("ButtonStyle::icon");
    ImGui::PushFont(resolveFont(style.font).font);
    ImGui::PushID(id ? id : "");
    const bool clicked = ImGui::Button(labelOf(label).c_str(), size);
    ImGui::PopID();
    ImGui::PopFont();
    ImGui::PopStyleColor(pushed_colors);
    return finishItem(clicked, false);
}

view::Response ImGuiUi::smallButton(const char* id, const char* label) {
    prepareItem();
    ImGui::PushFont(resolveFont(view::Font::Small).font);
    ImGui::PushID(id ? id : "");
    const bool clicked = ImGui::SmallButton(labelOf(label).c_str());
    ImGui::PopID();
    ImGui::PopFont();
    return finishItem(clicked, false);
}

view::Response ImGuiUi::arrowButton(const char* id, view::Direction direction) {
    prepareItem();
    ImGui::PushID(id ? id : "");
    const bool clicked = ImGui::ArrowButton("###w", dirOf(direction));
    ImGui::PopID();
    return finishItem(clicked, false);
}

view::Response ImGuiUi::iconButton(const char*, view::Icon, const view::ButtonStyle&) {
    shared_.notImplemented("Ui::iconButton", placed_.value_or(view::Box{}));
    placed_.reset();
    return {};
}

view::Response ImGuiUi::toggle(const char* id, const char* label, bool& value) {
    // Prepinac: pilulka s kolickem a popisek, ktery se pri zapnuti zvyrazni.
    prepareItem();
    const char* shown = label ? tr(label) : "";
    const ResolvedFont font = resolveFont(view::Font::Label);
    const float frame_height = ImGui::GetFrameHeight();
    const float pill_height = std::round(frame_height * 0.68f);
    const float pill_width = std::round(pill_height * 1.8f);
    const float text_width = measureText(font, shown);
    const float total_width = placed_ && placed_->w > 0.f ? placed_->w : pill_width + (text_width > 0.f ? 8.f + text_width : 0.f);
    const ImVec2 pos = ImGui::GetCursorScreenPos();

    ImGui::PushID(id ? id : "");
    const bool clicked = ImGui::InvisibleButton("###w", ImVec2(total_width, frame_height));
    ImGui::PopID();
    if (clicked) value = !value;

    ImDrawList* draw_list = ImGui::GetWindowDrawList();
    const Palette& p = palette();
    const float pill_y = pos.y + (frame_height - pill_height) * 0.5f;
    const ImVec2 pill_lo(pos.x, pill_y);
    const ImVec2 pill_hi(pos.x + pill_width, pill_y + pill_height);
    const bool hovered = ImGui::IsItemHovered();
    draw_list->AddRectFilled(pill_lo, pill_hi, value ? styledRgb(mixRgb(p.panel, p.lavender, hovered ? 1.f : 0.85f)) : styledRgb(p.trough),
                             pill_height * 0.5f);
    draw_list->AddRect(pill_lo, pill_hi, styledRgb(p.hair), pill_height * 0.5f);
    const float knob_radius = pill_height * 0.5f - 3.f;
    const float knob_x = value ? pill_hi.x - pill_height * 0.5f : pill_lo.x + pill_height * 0.5f;
    draw_list->AddCircleFilled(ImVec2(knob_x, pill_y + pill_height * 0.5f), knob_radius, styledRgb(0xF7F4EF));
    if (text_width > 0.f) {
        draw_list->AddText(font.font, font.size, ImVec2(pill_hi.x + 8.f, pos.y + (frame_height - font.size) * 0.5f),
                           styledRgb(value ? p.text_strong : p.muted), shown);
    }
    return finishItem(clicked, clicked);
}

view::Response ImGuiUi::checkbox(const char* id, const char* label, bool& value) {
    prepareItem();
    ImGui::PushID(id ? id : "");
    const bool changed = ImGui::Checkbox(labelOf(label).c_str(), &value);
    ImGui::PopID();
    return finishItem(changed, changed);
}

view::Response ImGuiUi::radio(const char* id, const char* label, int& value, int option) {
    prepareItem();
    ImGui::PushID(id ? id : "");
    const bool clicked = ImGui::RadioButton(labelOf(label).c_str(), value == option);
    ImGui::PopID();
    const bool changed = clicked && value != option;
    if (clicked) value = option;
    return finishItem(clicked, changed);
}

view::Response ImGuiUi::chipRow(const char*, view::Box box, const char* const*, int, int&) {
    shared_.notImplemented("Ui::chipRow", box);
    return {};
}
view::Response ImGuiUi::chipRowMask(const char*, view::Box box, const char* const*, int, uint32_t&) {
    shared_.notImplemented("Ui::chipRowMask", box);
    return {};
}
view::Response ImGuiUi::tabBar(const char*, const char* const*, int, int&) {
    shared_.notImplemented("Ui::tabBar");
    return {};
}

view::Response ImGuiUi::segmented(const char* id, const char* const* labels, int count, int& selected) {
    // Jedna z N vedle sebe: rada tlacitek bez mezer, vybrane je zvyraznene.
    prepareItem();
    const Palette& p = palette();
    bool changed = false;
    ImGui::PushID(id ? id : "");
    ImGui::BeginGroup();
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(1.f, 0.f));
    ImGui::PushFont(resolveFont(view::Font::Small).font);
    for (int i = 0; i < count; ++i) {
        if (i > 0) ImGui::SameLine();
        const bool on = i == selected;
        if (on) ImGui::PushStyleColor(ImGuiCol_Button, colorOf(mixRgb(p.panel, p.aqua, 0.60f)));
        ImGui::PushID(i);
        if (ImGui::Button(labelOf(labels[i]).c_str()) && !on) {
            selected = i;
            changed = true;
        }
        ImGui::PopID();
        if (on) ImGui::PopStyleColor();
    }
    ImGui::PopFont();
    ImGui::PopStyleVar();
    ImGui::EndGroup();
    ImGui::PopID();
    return finishItem(changed, changed);
}

view::Response ImGuiUi::stepTabs(const char*, const view::StepTab*, int, int&) {
    shared_.notImplemented("Ui::stepTabs");
    return {};
}

view::Response ImGuiUi::pager(const char* id, int& page, int page_count) {
    // Sipka vlevo, "strana / pocet", sipka vpravo.
    prepareItem();
    bool changed = false;
    const int last = std::max(0, page_count - 1);
    ImGui::PushID(id ? id : "");
    ImGui::BeginGroup();
    ImGui::BeginDisabled(page <= 0);
    if (ImGui::ArrowButton("###prev", ImGuiDir_Left)) {
        --page;
        changed = true;
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::AlignTextToFramePadding();
    ImGui::Text("%d / %d", std::min(page, last) + 1, std::max(1, page_count));
    ImGui::SameLine();
    ImGui::BeginDisabled(page >= last);
    if (ImGui::ArrowButton("###next", ImGuiDir_Right)) {
        ++page;
        changed = true;
    }
    ImGui::EndDisabled();
    ImGui::EndGroup();
    ImGui::PopID();
    page = std::clamp(page, 0, last);
    return finishItem(changed, changed);
}

// ====== hodnoty ==============================================================================================

view::Response ImGuiUi::sliderFloat(const char* id, const char* label, float& value, const view::SliderSpec& spec) {
    prepareItem();
    ImGuiSliderFlags flags = ImGuiSliderFlags_AlwaysClamp;
    if (spec.logarithmic) flags |= ImGuiSliderFlags_Logarithmic;
    ImGui::PushID(id ? id : "");
    const bool changed = ImGui::SliderFloat(labelOf(label).c_str(), &value, spec.min, spec.max, spec.format ? spec.format : "%.2f", flags);
    ImGui::PopID();
    return finishItem(false, changed);
}

view::Response ImGuiUi::sliderInt(const char* id, const char* label, int& value, int min, int max, const char* format) {
    prepareItem();
    ImGui::PushID(id ? id : "");
    const bool changed = ImGui::SliderInt(labelOf(label).c_str(), &value, min, max, format ? format : "%d", ImGuiSliderFlags_AlwaysClamp);
    ImGui::PopID();
    return finishItem(false, changed);
}

view::Response ImGuiUi::paramSlider(const char* id, const char* label, float& value, const view::SliderSpec& spec,
                                    const view::ParamSliderStyle& style) {
    prepareItem();
    ImGuiSliderFlags flags = ImGuiSliderFlags_AlwaysClamp;
    if (spec.logarithmic) flags |= ImGuiSliderFlags_Logarithmic;
    ImGui::PushStyleColor(ImGuiCol_SliderGrab, colorOf(style.accent));
    ImGui::PushStyleColor(ImGuiCol_SliderGrabActive, colorOf(style.accent));
    if (style.track_height > 0.f) {
        const float pad = std::max(0.f, (style.track_height - ImGui::GetFontSize()) * 0.5f);
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(ImGui::GetStyle().FramePadding.x, pad));
    }
    ImGui::PushID(id ? id : "");
    bool changed = ImGui::SliderFloat(labelOf(label).c_str(), &value, spec.min, spec.max, spec.format ? spec.format : "%.2f", flags);
    ImGui::PopID();
    if (style.track_height > 0.f) ImGui::PopStyleVar();
    ImGui::PopStyleColor(2);

    view::Response out = finishItem(false, changed);
    // Dvojklik vraci vychozi hodnotu.
    if (out.double_clicked && value != spec.def) {
        value = spec.def;
        out.changed = true;
    }
    // Znacka "hodnota se lisi od vychozi": tecka v barve akcentu u leveho okraje ramecku.
    if (style.changed_mark) {
        ImGui::GetWindowDrawList()->AddCircleFilled(ImVec2(out.box.x + 5.f, out.box.y + 5.f), 2.5f, styled(style.accent));
    }
    // Pozn.: jemny krok se Shift doplni M7 (vlastni posuvnik); ImGui ho u posuvniku nema.
    return out;
}

view::Response ImGuiUi::inputText(const char* id, std::string& value, const view::InputTextOptions& options) {
    prepareItem();
    ImGuiInputTextFlags flags = ImGuiInputTextFlags_CallbackResize;
    if (options.commit_on_enter) flags |= ImGuiInputTextFlags_EnterReturnsTrue;
    if (options.read_only) flags |= ImGuiInputTextFlags_ReadOnly;
    if (options.password) flags |= ImGuiInputTextFlags_Password;
    const std::string before = value;
    ImGui::PushID(id ? id : "");
    bool entered = false;
    if (options.hint != nullptr) {
        entered = ImGui::InputTextWithHint("###w", tr(options.hint), value.data(), value.capacity() + 1, flags, resizeString, &value);
    } else {
        entered = ImGui::InputText("###w", value.data(), value.capacity() + 1, flags, resizeString, &value);
    }
    ImGui::PopID();
    const bool changed = value != before;
    view::Response out = finishItem(false, changed);
    // S commit_on_enter je uprava dokoncena az klavesou Enter.
    if (options.commit_on_enter) out.edited = entered;
    return out;
}

view::Response ImGuiUi::inputTextMultiline(const char*, std::string&, view::Box box, const view::InputTextOptions&) {
    shared_.notImplemented("Ui::inputTextMultiline", box);
    return {};
}

view::Response ImGuiUi::inputInt(const char* id, const char* label, int& value, int step) {
    prepareItem();
    ImGui::PushID(id ? id : "");
    const bool changed = ImGui::InputInt(labelOf(label).c_str(), &value, step, step * 10);
    ImGui::PopID();
    return finishItem(false, changed);
}

view::Response ImGuiUi::inputFloat(const char* id, const char* label, float& value, float step, const char* format) {
    prepareItem();
    ImGui::PushID(id ? id : "");
    const bool changed = ImGui::InputFloat(labelOf(label).c_str(), &value, step, step * 10.f, format ? format : "%.3f");
    ImGui::PopID();
    return finishItem(false, changed);
}

view::Response ImGuiUi::combo(const char* id, const char* label, int& index, const char* const* items, int count) {
    prepareItem();
    ImGui::PushID(id ? id : "");
    const bool changed = ImGui::Combo(labelOf(label).c_str(), &index, items, count);
    ImGui::PopID();
    return finishItem(false, changed);
}

void ImGuiUi::progressBar(float fraction, const char* overlay, float width) {
    ImVec2 size = prepareItem();
    if (!placed_) size = ImVec2(width > 0.f ? width : -FLT_MIN, 0.f);
    const char* shown = overlay ? tr(overlay) : nullptr;
    if (fraction < 0.f) {
        // Neznamy rozsah: bezici pruh (ImGui ho kresli pri zapornem zlomku podle casu).
        ImGui::ProgressBar(-1.f * static_cast<float>(shared_.frame.time), size, shown ? shown : "");
    } else {
        ImGui::ProgressBar(std::clamp(fraction, 0.f, 1.f), size, shown);
    }
    finishItem(false, false);
}

void ImGuiUi::lamp(const char*, float, view::Paint) { shared_.notImplemented("Ui::lamp"); }

void ImGuiUi::meter(view::Box box, float value, view::Paint paint) {
    ImDrawList* draw_list = ImGui::GetWindowDrawList();
    const float radius = std::min(box.h * 0.5f, 6.f);
    draw_list->AddRectFilled(v(box.topLeft()), v(box.bottomRight()), styled(view::Ink::Trough), radius);
    const float filled = box.w * std::clamp(value, 0.f, 1.f);
    if (filled > 1.f) draw_list->AddRectFilled(v(box.topLeft()), ImVec2(box.x + filled, box.bottom()), styled(paint), radius);
    draw_list->AddRect(v(box.topLeft()), v(box.bottomRight()), styled(view::Ink::LineSoft), radius);
    rememberBox(box);
}

view::Response ImGuiUi::valueField(const char* id, const char* text, bool selected, float width) {
    // Hodnota v ramecku jen pro cteni; klik hlasi Response::clicked.
    ImVec2 size = prepareItem();
    const char* shown = text ? text : "";
    const ResolvedFont font = resolveFont(view::Font::Body);
    const ImGuiStyle& style = ImGui::GetStyle();
    if (size.x <= 0.f) size.x = width > 0.f ? width : measureText(font, shown) + 2.f * style.FramePadding.x;
    if (size.y <= 0.f) size.y = ImGui::GetFrameHeight();
    const ImVec2 pos = ImGui::GetCursorScreenPos();
    ImGui::PushID(id ? id : "");
    const bool clicked = ImGui::InvisibleButton("###w", size);
    ImGui::PopID();
    ImDrawList* draw_list = ImGui::GetWindowDrawList();
    const Palette& p = palette();
    const ImVec2 hi(pos.x + size.x, pos.y + size.y);
    draw_list->AddRectFilled(pos, hi, selected ? styledRgb(mixRgb(p.panel, p.aqua, 0.55f)) : styledRgb(p.trough, 0.8f), kFrameRadius);
    draw_list->AddRect(pos, hi, styledRgb(p.hair), kFrameRadius);
    draw_list->PushClipRect(pos, hi, true);
    draw_list->AddText(font.font, font.size, ImVec2(pos.x + style.FramePadding.x, pos.y + (size.y - font.size) * 0.5f),
                       styledRgb(selected ? p.text_strong : p.text), shown);
    draw_list->PopClipRect();
    return finishItem(clicked, false);
}

// ====== seznamy a tabulky ======================================================================================

bool ImGuiUi::beginTable(const char* id, int columns, const view::TableOptions& options, view::Box box) {
    finishCanvases();
    ImVec2 size(0.f, 0.f);
    if (!box.empty()) {
        ImGui::SetCursorScreenPos(ImVec2(box.x, box.y));
        size = ImVec2(box.w, box.h);
    }
    ImGuiTableFlags flags = ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_NoSavedSettings;
    if (options.row_background) flags |= ImGuiTableFlags_RowBg;
    if (options.borders_inner_h) flags |= ImGuiTableFlags_BordersInnerH;
    if (options.borders_inner_v) flags |= ImGuiTableFlags_BordersInnerV;
    if (options.scroll_y) flags |= ImGuiTableFlags_ScrollY;
    if (options.resizable) flags |= ImGuiTableFlags_Resizable;
    placed_.reset();
    if (!ImGui::BeginTable(id ? id : "table", columns, flags, size)) return false;
    table_frozen_rows_ = options.frozen_rows;
    if (table_frozen_rows_ > 0) ImGui::TableSetupScrollFreeze(0, table_frozen_rows_);
    return true;
}
void ImGuiUi::tableColumn(const char* label, const view::TableColumn& column) {
    if (column.width > 0.f) ImGui::TableSetupColumn(label ? tr(label) : "", ImGuiTableColumnFlags_WidthFixed, column.width);
    else ImGui::TableSetupColumn(label ? tr(label) : "", ImGuiTableColumnFlags_WidthStretch, column.weight > 0.f ? column.weight : 1.f);
}
void ImGuiUi::tableHeader() { ImGui::TableHeadersRow(); }
void ImGuiUi::tableNextRow() { ImGui::TableNextRow(); }
bool ImGuiUi::tableNextColumn() { return ImGui::TableNextColumn(); }
void ImGuiUi::endTable() {
    ImGui::EndTable();
    rememberBox(boxOf(ImGui::GetItemRectMin(), ImGui::GetItemRectMax()));
}

view::Response ImGuiUi::selectable(const char* id, const char* label, bool selected, const view::SelectableOptions& options) {
    ImVec2 size = prepareItem();
    if (!placed_) size = ImVec2(0.f, options.height);
    ImGuiSelectableFlags flags = ImGuiSelectableFlags_AllowDoubleClick;
    if (options.span_columns) flags |= ImGuiSelectableFlags_SpanAllColumns;
    if (options.disabled) flags |= ImGuiSelectableFlags_Disabled;
    ImGui::PushID(id ? id : "");
    const bool clicked = ImGui::Selectable(labelOf(label).c_str(), selected, flags, size);
    ImGui::PopID();
    return finishItem(clicked, false);
}

view::Response ImGuiUi::itemRow(const char*, const view::ItemRow&) {
    shared_.notImplemented("Ui::itemRow");
    return {};
}
view::ListRange ImGuiUi::listClip(int, float) {
    shared_.notImplemented("Ui::listClip");
    return {};
}
void ImGuiUi::logView(const char*, const view::LogLine*, int, view::Box box) { shared_.notImplemented("Ui::logView", box); }

// ====== platno, ukazatel, grafy ==================================================================================

view::Canvas& ImGuiUi::canvas(const char* id, view::Box box) {
    ImGuiCanvas& out = nextCanvas();
    out.begin(&shared_, ImGui::GetWindowDrawList(), box, id);
    rememberBox(box);
    return out;
}

view::Canvas& ImGuiUi::backgroundCanvas() { return background_canvas_; }

view::Pointer ImGuiUi::pointer(const char* id, view::Box box, float drag_threshold) {
    const view::Pointer out = pointerArea(shared_, id, box, drag_threshold);
    last_box_ = box;
    last_hovered_ = out.hovered;
    return out;
}

void ImGuiUi::sparkline(view::Box box, const float* values, int count, int start, float lo, float hi, view::Paint line_paint,
                        view::Paint fill_paint) {
    if (values == nullptr || count < 2 || box.empty()) return;
    ImDrawList* draw_list = ImGui::GetWindowDrawList();
    const float range = hi > lo ? hi - lo : 1.f;
    std::vector<ImVec2> points(static_cast<size_t>(count));
    for (int i = 0; i < count; ++i) {
        const float value = values[((start + i) % count + count) % count];
        const float t = std::clamp((value - lo) / range, 0.f, 1.f);
        points[static_cast<size_t>(i)] = ImVec2(box.x + box.w * static_cast<float>(i) / static_cast<float>(count - 1), box.bottom() - t * box.h);
    }
    view::Paint soft = fill_paint;
    soft.alpha = fill_paint.alpha * 0.30f;
    const ImU32 fill = styled(soft);
    for (int i = 0; i + 1 < count; ++i) {
        const ImVec2 a = points[static_cast<size_t>(i)];
        const ImVec2 b = points[static_cast<size_t>(i + 1)];
        draw_list->AddQuadFilled(a, b, ImVec2(b.x, box.bottom()), ImVec2(a.x, box.bottom()), fill);
    }
    draw_list->AddPolyline(points.data(), count, styled(line_paint), ImDrawFlags_None, 1.5f);
    rememberBox(box);
}

// ====== obrazky ====================================================================================================

void ImGuiUi::image(view::ImageId image, view::Box box, view::ImageFit fit) {
    const ImTextureID texture = shared_.textureOf(image);
    if (texture == ImTextureID{} || box.empty() || shared_.images == nullptr) {
        placed_.reset();
        return;
    }
    const view::Vec size = shared_.images->size(image);
    view::Box dst = box;
    ImVec2 uv0(0.f, 0.f);
    ImVec2 uv1(1.f, 1.f);
    if (size.x > 0.f && size.y > 0.f && fit != view::ImageFit::Stretch) {
        const float image_aspect = size.x / size.y;
        const float box_aspect = box.w / box.h;
        if (fit == view::ImageFit::Contain) {
            // Cely obrazek uvnitr obdelniku, zbytek zustane prazdny.
            if (image_aspect > box_aspect) {
                dst.h = box.w / image_aspect;
                dst.y = box.y + (box.h - dst.h) * 0.5f;
            } else {
                dst.w = box.h * image_aspect;
                dst.x = box.x + (box.w - dst.w) * 0.5f;
            }
        } else {
            // Cover: obdelnik je cely zakryty, obrazek se orizne.
            if (image_aspect > box_aspect) {
                const float visible = box_aspect / image_aspect;
                uv0.x = (1.f - visible) * 0.5f;
                uv1.x = uv0.x + visible;
            } else {
                const float visible = image_aspect / box_aspect;
                uv0.y = (1.f - visible) * 0.5f;
                uv1.y = uv0.y + visible;
            }
        }
    }
    ImGui::GetWindowDrawList()->AddImage(texture, v(dst.topLeft()), v(dst.bottomRight()), uv0, uv1, ImGui::GetColorU32(IM_COL32_WHITE));
    rememberBox(box);
}

view::Response ImGuiUi::imageButton(const char*, view::ImageId, view::Box box, bool) {
    shared_.notImplemented("Ui::imageButton", box);
    return {};
}

// ====== hotove celky =================================================================================================

view::Response ImGuiUi::prefsSwitch(const char*, view::PrefsChoice&) {
    shared_.notImplemented("Ui::prefsSwitch");
    return {};
}

view::FolderBrowserEvent ImGuiUi::folderBrowser(const char*, view::FolderBrowserState&, view::Box box, const view::FolderDescribeFn&) {
    shared_.notImplemented("Ui::folderBrowser", box);
    return {};
}

void ImGuiUi::statusBar(const char* text, view::StatusKind kind) {
    // Barevna tecka podle druhu zpravy a text; lezi v toku (typicky ve stavovem panelu).
    view::Paint paint = view::Ink::Label;
    switch (kind) {
        case view::StatusKind::Info:  paint = view::Ink::Label; break;
        case view::StatusKind::Ok:    paint = view::Ink::Sage; break;
        case view::StatusKind::Warn:  paint = view::Ink::Warn; break;
        case view::StatusKind::Error: paint = view::Ink::Error; break;
        case view::StatusKind::Busy:  paint = view::Ink::Aqua; break;
    }
    const float frame_height = ImGui::GetFrameHeight();
    const ImVec2 pos = ImGui::GetCursorScreenPos();
    float radius = 4.f;
    if (kind == view::StatusKind::Busy) radius += 1.2f * static_cast<float>(std::sin(shared_.frame.time * 5.0));   // pulz
    ImGui::GetWindowDrawList()->AddCircleFilled(ImVec2(pos.x + 6.f, pos.y + frame_height * 0.5f), radius, styled(paint));
    ImGui::Dummy(ImVec2(14.f, frame_height));
    ImGui::SameLine(0.f, 4.f);
    view::TextStyle style;
    style.font = view::Font::Small;
    style.paint = view::Ink::TextDim;
    align_text_ = true;
    drawText(text ? tr(text) : "", style);
}

}  // namespace ithaca::gui
