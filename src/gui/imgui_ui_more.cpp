// @component gui
// @purpose   Druha cast implementace view::Ui nad ImGui: popupy, modal, tahlo, ikony, chipy, zalozky, kroky workflow, posuvniky, seznamy, log, obrazky, hotove celky.
// @depends   util, view
// @thread    gui
//
// Widgety v tomto souboru si vzhled kresli samy (kreslici seznam ImGui) a od ImGui berou jen
// chovani neviditelneho tlacitka - proto drzi stejny vzhled ve vsech motivech a meritkach.
// Kazda pevna velikost jde pres S() (meritko rozhrani).
#include "fonts.h"
#include "imgui_ui.h"
#include "imgui_ui_util.h"

#include <ithaca/gui/theme.h>
#include <ithaca/util/utf8_path.h>
#include <ithaca/view/format.h>

#include <imgui_internal.h>

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <filesystem>
#include <system_error>

namespace ithaca::gui {

namespace {

using util::i18n::tr;

// Jmeno popupu pro ImGui: jen id (za "###"), aby preklad nadpisu nemenil identitu a openPopup(id)
// otevrel popup i modal se stejnym id.
std::string popupName(const char* id, const char* title = nullptr) {
    std::string out = title ? tr(title) : "";
    out += "###";
    out += id ? id : "";
    return out;
}

// Hodnota <-> poloha 0..1 na posuvniku (linearne nebo logaritmicky).
float toUnit(float value, float lo, float hi, bool logarithmic) {
    if (hi <= lo) return 0.f;
    if (logarithmic && lo > 0.f) return std::clamp(std::log(std::max(value, lo) / lo) / std::log(hi / lo), 0.f, 1.f);
    return std::clamp((value - lo) / (hi - lo), 0.f, 1.f);
}
float fromUnit(float t, float lo, float hi, bool logarithmic) {
    const float k = std::clamp(t, 0.f, 1.f);
    if (logarithmic && lo > 0.f && hi > lo) return lo * std::pow(hi / lo, k);
    return lo + (hi - lo) * k;
}

}  // namespace

// ====== ikony ====================================================================================

void drawIcon(ImDrawList* dl, view::Icon icon, view::Box b, ImU32 color) {
    const float s = std::min(b.w, b.h);
    const ImVec2 c(b.cx(), b.cy());
    const float h = s * 0.5f;                    // polovina hrany
    const float w = std::max(1.2f, s * 0.11f);   // sila cary
    auto p = [&](float x, float y) { return ImVec2(c.x + x * h, c.y + y * h); };
    switch (icon) {
        case view::Icon::None:
            break;
        case view::Icon::Folder:
            dl->AddRectFilled(p(-0.8f, -0.6f), p(-0.1f, -0.2f), color, s * 0.08f);
            dl->AddRectFilled(p(-0.8f, -0.35f), p(0.8f, 0.6f), color, s * 0.08f);
            break;
        case view::Icon::File:
            dl->AddRect(p(-0.55f, -0.8f), p(0.55f, 0.8f), color, s * 0.06f, 0, w);
            dl->AddLine(p(-0.25f, -0.2f), p(0.25f, -0.2f), color, w);
            dl->AddLine(p(-0.25f, 0.2f), p(0.25f, 0.2f), color, w);
            break;
        case view::Icon::Play:
            dl->AddTriangleFilled(p(-0.5f, -0.7f), p(0.7f, 0.f), p(-0.5f, 0.7f), color);
            break;
        case view::Icon::Pause:
            dl->AddRectFilled(p(-0.55f, -0.65f), p(-0.15f, 0.65f), color);
            dl->AddRectFilled(p(0.15f, -0.65f), p(0.55f, 0.65f), color);
            break;
        case view::Icon::Stop:
            dl->AddRectFilled(p(-0.6f, -0.6f), p(0.6f, 0.6f), color, s * 0.06f);
            break;
        case view::Icon::Close:
            dl->AddLine(p(-0.55f, -0.55f), p(0.55f, 0.55f), color, w);
            dl->AddLine(p(-0.55f, 0.55f), p(0.55f, -0.55f), color, w);
            break;
        case view::Icon::Check: {
            const ImVec2 points[3] = {p(-0.65f, 0.05f), p(-0.2f, 0.5f), p(0.65f, -0.45f)};
            dl->AddPolyline(points, 3, color, ImDrawFlags_None, w * 1.2f);
            break;
        }
        case view::Icon::Warning:
            dl->AddTriangle(p(0.f, -0.75f), p(0.8f, 0.65f), p(-0.8f, 0.65f), color, w);
            dl->AddLine(p(0.f, -0.25f), p(0.f, 0.2f), color, w);
            dl->AddCircleFilled(p(0.f, 0.42f), w * 0.7f, color);
            break;
        case view::Icon::Lock:
            dl->AddRectFilled(p(-0.6f, -0.05f), p(0.6f, 0.75f), color, s * 0.08f);
            dl->PathArcTo(p(0.f, -0.1f), h * 0.38f, 3.14159f, 6.28318f);
            dl->PathStroke(color, ImDrawFlags_None, w);
            break;
        case view::Icon::Refresh:
            dl->PathArcTo(c, h * 0.6f, 0.6f, 5.4f);
            dl->PathStroke(color, ImDrawFlags_None, w);
            dl->AddTriangleFilled(p(0.25f, -0.75f), p(0.8f, -0.45f), p(0.3f, -0.15f), color);
            break;
        case view::Icon::Plus:
            dl->AddLine(p(-0.65f, 0.f), p(0.65f, 0.f), color, w);
            dl->AddLine(p(0.f, -0.65f), p(0.f, 0.65f), color, w);
            break;
        case view::Icon::Minus:
            dl->AddLine(p(-0.65f, 0.f), p(0.65f, 0.f), color, w);
            break;
    }
}

// Vyska radku, na kterem tok prave pokracuje (po sameLine vyska predchoziho prvku), jinak vyska
// ramecku. Text a tecky se podle ni svisle zarovnaji s tim, co uz na radku je.
float ImGuiUi::lineRowHeight() const {
    const ImGuiWindow* window = ImGui::GetCurrentWindowRead();
    const float current = window ? window->DC.CurrLineSize.y : 0.f;
    return current > 0.f ? current : ImGui::GetFrameHeight();
}

// ====== popupy, modal, tahlo =====================================================================

void ImGuiUi::openPopup(const char* id) {
    popup_anchor_ = last_box_;                    // widget, ktery popup otevrel (tlacitko nabidky)
    ImGui::OpenPopup(popupName(id).c_str());
}

bool ImGuiUi::beginPopup(const char* id) {
    finishCanvases();
    // Popup se otevira u kurzoru mysi. Kdyz mys v okne neni (otevreni z kodu, beh bez obsluhy),
    // postavi se pod widget, ktery ho otevrel - zarovnany k te strane okna, kde je vic mista.
    if (!ImGui::IsMousePosValid() && !popup_anchor_.empty()) {
        const bool right_side = popup_anchor_.cx() > ImGui::GetIO().DisplaySize.x * 0.5f;
        ImGui::SetNextWindowPos(ImVec2(right_side ? popup_anchor_.right() : popup_anchor_.x, popup_anchor_.bottom() + S(4.f)), ImGuiCond_Appearing,
                                ImVec2(right_side ? 1.f : 0.f, 0.f));
    }
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(S(8.f), S(8.f)));
    const bool open = ImGui::BeginPopup(popupName(id).c_str(), ImGuiWindowFlags_NoSavedSettings);
    ImGui::PopStyleVar();
    placed_.reset();
    if (open) pushPath(id);
    return open;
}

void ImGuiUi::endPopup() {
    finishCanvases();
    if (!path_.empty()) {
        const std::string own = path_.back();
        popPath();
        const ImVec2 lo = ImGui::GetWindowPos();
        const ImVec2 size = ImGui::GetWindowSize();
        recordBox(own.c_str(), {lo.x, lo.y, size.x, size.y});
    }
    ImGui::EndPopup();
}

void ImGuiUi::closePopup() {
    // Uvnitr popupu nebo modalu zavre prave kresleny. Hned PO endModal() zavre modal, ktery prave
    // skoncil - stranka tak muze reagovat na vysledek endModal (Enter, Esc) jednim volanim.
    if (GImGui->BeginPopupStack.Size > 0) {
        ImGui::CloseCurrentPopup();
    } else if (ended_modal_level_ >= 0 && ended_modal_level_ < GImGui->OpenPopupStack.Size) {
        ImGui::ClosePopupToLevel(ended_modal_level_, true);
    }
    ended_modal_level_ = -1;
}

bool ImGuiUi::beginModal(const char* id, const char* title, const view::ModalOptions& options) {
    finishCanvases();
    const ImVec2 display = ImGui::GetIO().DisplaySize;
    ImGui::SetNextWindowPos(ImVec2(display.x * 0.5f, display.y * 0.5f), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    ImGuiWindowFlags flags = ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse;
    if (options.width > 0.f || options.height > 0.f) ImGui::SetNextWindowSize(ImVec2(options.width, options.height));
    else flags |= ImGuiWindowFlags_AlwaysAutoResize;
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(S(16.f), S(14.f)));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, S(kCardRadius));
    ImGui::PushStyleColor(ImGuiCol_ModalWindowDimBg, options.dim_background ? colorOf(palette().bezel, 0.55f) : IM_COL32(0, 0, 0, 0));
    const bool open = ImGui::BeginPopupModal(popupName(id, title ? title : "").c_str(), nullptr, flags);
    ImGui::PopStyleColor();
    ImGui::PopStyleVar(2);
    placed_.reset();
    if (open) {
        modals_.push_back(options);
        pushPath(id);
    }
    return open;
}

view::ModalAction ImGuiUi::endModal() {
    finishCanvases();
    view::ModalAction action = view::ModalAction::None;
    if (!modals_.empty()) {
        const view::ModalOptions options = modals_.back();
        modals_.pop_back();
        // Viceradkove pole si Enter bere pro novy radek; jinak Enter potvrzuje.
        const bool multiline_active = ImGui::GetIO().WantTextInput && ImGui::IsAnyItemActive() && multiline_active_;
        if (options.confirm_on_enter && !multiline_active &&
            (ImGui::IsKeyPressed(ImGuiKey_Enter, false) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter, false))) {
            action = view::ModalAction::Confirm;
        }
        if (options.cancel_on_escape && ImGui::IsKeyPressed(ImGuiKey_Escape, false)) action = view::ModalAction::Cancel;
        if (options.cancel_on_click_outside && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
            const ImVec2 lo = ImGui::GetWindowPos();
            const ImVec2 size = ImGui::GetWindowSize();
            if (!ImGui::IsMouseHoveringRect(lo, ImVec2(lo.x + size.x, lo.y + size.y), false)) action = view::ModalAction::Cancel;
        }
    }
    if (!path_.empty()) {
        const std::string own = path_.back();
        popPath();
        const ImVec2 lo = ImGui::GetWindowPos();
        const ImVec2 size = ImGui::GetWindowSize();
        recordBox(own.c_str(), {lo.x, lo.y, size.x, size.y});
    }
    ended_modal_level_ = GImGui->BeginPopupStack.Size - 1;
    ImGui::EndPopup();
    return action;
}

bool ImGuiUi::menuItem(const char* id, const char* label, const char* shortcut, bool enabled) {
    pushItemId(id);
    const bool clicked = ImGui::MenuItem(labelOf(label).c_str(), shortcut, false, enabled);
    ImGui::PopID();
    finishItem(clicked, false);
    return clicked;
}

float ImGuiUi::splitter(const char* id, view::Box box, view::Direction direction) {
    if (box.empty()) return 0.f;
    const bool moves_x = direction == view::Direction::Left || direction == view::Direction::Right;
    ImGui::SetCursorScreenPos(ImVec2(box.x, box.y));
    pushItemId(id);
    ImGui::InvisibleButton("###w", ImVec2(box.w, box.h));
    ImGui::PopID();
    const bool hovered = ImGui::IsItemHovered();
    const bool active = ImGui::IsItemActive();
    if (hovered || active) ImGui::SetMouseCursor(moves_x ? ImGuiMouseCursor_ResizeEW : ImGuiMouseCursor_ResizeNS);
    // Tenka linka uprostred tahla; pri tahu v barve akcentu.
    const ImU32 color = active ? styled(view::Ink::Aqua) : styled(hovered ? view::Paint(view::Ink::Line) : view::Paint(view::Ink::LineSoft));
    ImDrawList* draw_list = ImGui::GetWindowDrawList();
    if (moves_x) draw_list->AddLine(ImVec2(box.cx(), box.y), ImVec2(box.cx(), box.bottom()), color, active ? 2.f : 1.f);
    else draw_list->AddLine(ImVec2(box.x, box.cy()), ImVec2(box.right(), box.cy()), color, active ? 2.f : 1.f);
    const ImVec2 delta = ImGui::GetIO().MouseDelta;
    finishItem(false, false);
    if (!active) return 0.f;
    return moves_x ? delta.x : delta.y;
}

// ====== tlacitka a volby ===========================================================================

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
        ImGui::PushStyleColor(ImGuiCol_Button, colorOf(view::Paint(style.ink, 0.55f)));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, colorOf(view::Paint(style.ink, 0.75f)));
        ImGui::PushStyleColor(ImGuiCol_ButtonActive, colorOf(view::Paint(style.ink, 0.95f)));
        pushed_colors = 3;
    }
    const ResolvedFont font = resolveFont(style.font);
    ImGui::PushFont(font.font);
    pushItemId(id);
    bool clicked = false;
    if (style.icon == view::Icon::None) {
        clicked = ImGui::Button(labelOf(label).c_str(), size);
    } else {
        // Ikona pred popiskem: prazdne tlacitko spravne velikosti a obsah dokresleny pres nej.
        const char* shown = label ? tr(label) : "";
        const ImGuiStyle& imgui_style = ImGui::GetStyle();
        const float text_width = ImGui::CalcTextSize(shown).x;
        const float icon_side = ImGui::GetFontSize();
        const float gap = text_width > 0.f ? S(6.f) : 0.f;
        const float content = icon_side + gap + text_width;
        if (size.x <= 0.f) size.x = content + 2.f * imgui_style.FramePadding.x;
        if (size.y <= 0.f) size.y = ImGui::GetFrameHeight();
        clicked = ImGui::Button("###w", size);
        const ImVec2 lo = ImGui::GetItemRectMin();
        const float x = lo.x + std::max(imgui_style.FramePadding.x, (size.x - content) * 0.5f);
        const ImU32 color = ImGui::GetColorU32(ImGuiCol_Text);
        ImDrawList* draw_list = ImGui::GetWindowDrawList();
        drawIcon(draw_list, style.icon, {x, lo.y + (size.y - icon_side) * 0.5f, icon_side, icon_side}, color);
        draw_list->AddText(ImVec2(x + icon_side + gap, lo.y + (size.y - ImGui::GetFontSize()) * 0.5f), color, shown);
    }
    ImGui::PopID();
    ImGui::PopFont();
    ImGui::PopStyleColor(pushed_colors);
    return finishItem(clicked, false);
}

view::Response ImGuiUi::iconButton(const char* id, view::Icon icon, const view::ButtonStyle& style) {
    ImVec2 size = prepareItem();
    const float side = style.height > 0.f ? style.height : ImGui::GetFrameHeight();
    if (!placed_) size = ImVec2(style.width > 0.f ? style.width : side, side);
    if (size.x <= 0.f) size.x = side;
    if (size.y <= 0.f) size.y = side;
    const Palette& p = palette();
    if (style.primary) ImGui::PushStyleColor(ImGuiCol_Button, colorOf(mixRgb(p.panel, p.aqua, 0.60f)));
    pushItemId(id);
    const bool clicked = ImGui::Button("###w", size);
    ImGui::PopID();
    if (style.primary) ImGui::PopStyleColor();
    const ImVec2 lo = ImGui::GetItemRectMin();
    const float icon_side = std::min(size.x, size.y) * 0.5f;
    drawIcon(ImGui::GetWindowDrawList(), icon, {lo.x + (size.x - icon_side) * 0.5f, lo.y + (size.y - icon_side) * 0.5f, icon_side, icon_side},
             ImGui::GetColorU32(ImGuiCol_Text));
    return finishItem(clicked, false);
}

// Rada chipu zalamovana do sirky `box`. Prave jeden z `selected` / `mask` neni nullptr.
view::Response ImGuiUi::chips(const char* id, view::Box box, const char* const* items, int count, int* selected, uint32_t* mask) {
    view::Response out;
    out.box = box;
    if (items == nullptr || count <= 0) return out;
    const ResolvedFont font = resolveFont(view::Font::Small);
    const Palette& p = palette();
    const float height = S(24.f);
    const float pad = S(10.f);
    const float gap = S(6.f);
    ImDrawList* draw_list = ImGui::GetWindowDrawList();
    float x = box.x;
    float y = box.y;
    pushItemId(id);
    for (int i = 0; i < count && i < 32; ++i) {
        const char* shown = items[i] ? tr(items[i]) : "";
        const float width = measureText(font, shown) + 2.f * pad;
        if (x > box.x && x + width > box.right()) {      // dalsi radek
            x = box.x;
            y += height + gap;
        }
        ImGui::SetCursorScreenPos(ImVec2(x, y));
        ImGui::PushID(i);
        const bool clicked = ImGui::InvisibleButton("###w", ImVec2(width, height));
        ImGui::PopID();
        recordPart(id, i);
        const bool hovered = ImGui::IsItemHovered();
        bool on = selected ? *selected == i : (*mask & (1u << i)) != 0;
        if (clicked) {
            out.clicked = true;
            if (selected) {
                if (*selected != i) out.changed = true;
                *selected = i;
            } else {
                *mask ^= (1u << i);
                out.changed = true;
            }
            on = selected ? true : (*mask & (1u << i)) != 0;
        }
        out.hovered = out.hovered || ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled);
        const ImVec2 lo(x, y);
        const ImVec2 hi(x + width, y + height);
        draw_list->AddRectFilled(lo, hi, on ? styledRgb(mixRgb(p.panel, p.aqua, hovered ? 0.75f : 0.60f)) : styledRgb(p.trough, hovered ? 1.f : 0.8f),
                                 height * 0.5f);
        draw_list->AddRect(lo, hi, styledRgb(p.hair, on ? 0.4f : 0.9f), height * 0.5f);
        draw_list->AddText(font.font, font.size, ImVec2(x + pad, y + (height - font.size) * 0.5f), styledRgb(on ? p.text_strong : p.muted), shown);
        x += width + gap;
    }
    ImGui::PopID();
    last_box_ = box;
    last_hovered_ = out.hovered;
    placed_.reset();
    item_id_.clear();
    recordBox(id, box);
    return out;
}

view::Response ImGuiUi::chipRow(const char* id, view::Box box, const char* const* items, int count, int& selected) {
    return chips(id, box, items, count, &selected, nullptr);
}

view::Response ImGuiUi::chipRowMask(const char* id, view::Box box, const char* const* items, int count, uint32_t& mask) {
    return chips(id, box, items, count, nullptr, &mask);
}

view::Response ImGuiUi::tabBar(const char* id, const char* const* labels, int count, int& selected) {
    // Lista zalozek: popisky vedle sebe, vybrana ma podtrzeni v barve akcentu.
    prepareItem();
    const ResolvedFont font = resolveFont(view::Font::Label);
    const Palette& p = palette();
    const float height = S(30.f);
    const float pad = S(12.f);
    bool changed = false;
    bool clicked_any = false;
    ImDrawList* draw_list = ImGui::GetWindowDrawList();
    pushItemId(id);
    ImGui::BeginGroup();
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0.f, 0.f));
    for (int i = 0; i < count; ++i) {
        const char* shown = labels && labels[i] ? tr(labels[i]) : "";
        const float width = measureText(font, shown) + 2.f * pad;
        if (i > 0) ImGui::SameLine();
        const ImVec2 lo = ImGui::GetCursorScreenPos();
        ImGui::PushID(i);
        const bool clicked = ImGui::InvisibleButton("###w", ImVec2(width, height));
        ImGui::PopID();
        recordPart(id, i);
        if (clicked) {
            clicked_any = true;
            if (selected != i) changed = true;
            selected = i;
        }
        const bool on = selected == i;
        const bool hovered = ImGui::IsItemHovered();
        draw_list->AddText(font.font, font.size, ImVec2(lo.x + pad, lo.y + (height - font.size) * 0.5f),
                           styledRgb(on ? p.text_strong : (hovered ? p.text : p.muted)), shown);
        if (on) draw_list->AddRectFilled(ImVec2(lo.x + pad * 0.5f, lo.y + height - S(3.f)), ImVec2(lo.x + width - pad * 0.5f, lo.y + height), styledRgb(p.aqua), S(1.5f));
    }
    ImGui::PopStyleVar();
    ImGui::EndGroup();
    ImGui::PopID();
    return finishItem(clicked_any, changed);
}

view::Response ImGuiUi::stepTabs(const char* id, const view::StepTab* steps, int count, int& selected) {
    // Zalozky kroku workflow: cislo kroku v krouzku (nebo ikona stavu), popisek a spojka k dalsimu
    // kroku. Zablokovany krok nejde vybrat a tooltip rekne proc.
    prepareItem();
    const ResolvedFont font = resolveFont(view::Font::Label);
    const ResolvedFont number_font = resolveFont(view::Font::Small);
    const Palette& p = palette();
    const float height = S(34.f);
    const float pad = S(10.f);
    const float badge = S(20.f);
    const float link = S(14.f);
    bool changed = false;
    bool clicked_any = false;
    ImDrawList* draw_list = ImGui::GetWindowDrawList();
    pushItemId(id);
    ImGui::BeginGroup();
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0.f, 0.f));
    for (int i = 0; steps != nullptr && i < count; ++i) {
        const view::StepTab& step = steps[i];
        const char* shown = step.label ? tr(step.label) : "";
        const float width = pad + badge + S(6.f) + measureText(font, shown) + pad;
        if (i > 0) {
            // Spojka mezi kroky.
            ImGui::SameLine();
            const ImVec2 at = ImGui::GetCursorScreenPos();
            draw_list->AddLine(ImVec2(at.x + S(2.f), at.y + height * 0.5f), ImVec2(at.x + link - S(2.f), at.y + height * 0.5f), styledRgb(p.hair));
            ImGui::Dummy(ImVec2(link, height));
            ImGui::SameLine();
        }
        const bool blocked = step.state == view::StepState::Blocked;
        const ImVec2 lo = ImGui::GetCursorScreenPos();
        ImGui::PushID(i);
        const bool clicked = ImGui::InvisibleButton("###w", ImVec2(width, height));
        ImGui::PopID();
        recordPart(id, i);
        const bool hovered = ImGui::IsItemHovered();
        if (clicked && !blocked) {
            clicked_any = true;
            if (selected != i) changed = true;
            selected = i;
        }
        if (hovered && blocked && step.blocked_reason != nullptr) ImGui::SetTooltip("%s", tr(step.blocked_reason));

        const bool on = selected == i;
        unsigned accent = p.muted;
        switch (step.state) {
            case view::StepState::Idle:    accent = p.muted; break;
            case view::StepState::Ready:   accent = p.cerulean; break;
            case view::StepState::Running: accent = p.aqua; break;
            case view::StepState::Done:    accent = p.sage; break;
            case view::StepState::Blocked: accent = p.faint; break;
            case view::StepState::Failed:  accent = p.coral; break;
        }
        const ImVec2 hi(lo.x + width, lo.y + height);
        if (on) draw_list->AddRectFilled(lo, hi, styledRgb(mixRgb(p.panel, p.aqua, 0.35f)), height * 0.5f);
        else if (hovered && !blocked) draw_list->AddRectFilled(lo, hi, styledRgb(p.trough, 0.8f), height * 0.5f);
        if (on) draw_list->AddRect(lo, hi, styledRgb(p.aqua, 0.8f), height * 0.5f);

        // Krouzek se stavem: cislo, zatrzitko (hotovo), vykricnik (chyba), zamek (blokovano).
        const ImVec2 center(lo.x + pad + badge * 0.5f, lo.y + height * 0.5f);
        float radius = badge * 0.5f;
        if (step.state == view::StepState::Running) radius += S(1.5f) * static_cast<float>(std::sin(shared_.frame.time * 5.0));   // pulz
        const bool filled = step.state == view::StepState::Done || step.state == view::StepState::Running || step.state == view::StepState::Failed;
        if (filled) draw_list->AddCircleFilled(center, radius, styledRgb(accent));
        else draw_list->AddCircle(center, radius, styledRgb(accent), 0, S(1.5f));
        const ImU32 mark = filled ? styledRgb(p.dark ? p.bezel : 0xFFFFFF) : styledRgb(accent);
        const view::Box icon_box{center.x - badge * 0.28f, center.y - badge * 0.28f, badge * 0.56f, badge * 0.56f};
        if (step.state == view::StepState::Done) {
            drawIcon(draw_list, view::Icon::Check, icon_box, mark);
        } else if (step.state == view::StepState::Failed) {
            drawIcon(draw_list, view::Icon::Close, icon_box, mark);
        } else if (blocked) {
            drawIcon(draw_list, view::Icon::Lock, icon_box, mark);
        } else {
            char number[8];
            std::snprintf(number, sizeof number, "%d", i + 1);
            const float number_width = measureText(number_font, number);
            draw_list->AddText(number_font.font, number_font.size, ImVec2(center.x - number_width * 0.5f, center.y - number_font.size * 0.5f), mark, number);
        }
        draw_list->AddText(font.font, font.size, ImVec2(lo.x + pad + badge + S(6.f), lo.y + (height - font.size) * 0.5f),
                           styledRgb(blocked ? p.faint : (on ? p.text_strong : p.text)), shown);
    }
    ImGui::PopStyleVar();
    ImGui::EndGroup();
    ImGui::PopID();
    return finishItem(clicked_any, changed);
}

// ====== posuvniky ==================================================================================

view::Response ImGuiUi::sliderCore(const char* id, const char* label, float& value, const SliderCore& core) {
    // Vlastni posuvnik: zahloubena draha, vypln od leveho okraje po hodnotu, tenky jezdec a cislo
    // uprostred (jezdec ho neprekryva). Tah = absolutni poloha; se Shift jemny krok (desetina posunu
    // mysi); dvojklik = vychozi hodnota; pravy klik hlasi Response::secondary_clicked.
    const ImGuiStyle& style = ImGui::GetStyle();
    ImVec2 size = prepareItem();
    const float width = size.x > 0.f ? size.x : ImGui::CalcItemWidth();
    float height = ImGui::GetFrameHeight();
    if (placed_ && placed_->h > 0.f) height = placed_->h;
    if (core.track_height > 0.f) height = core.track_height;
    const ImVec2 lo = ImGui::GetCursorScreenPos();

    pushItemId(id);
    ImGui::InvisibleButton("###w", ImVec2(width, height));
    const ImGuiID item = ImGui::GetItemID();
    ImGui::PopID();
    const bool active = ImGui::IsItemActive();
    const bool hovered = ImGui::IsItemHovered();
    const float before = value;

    if (ImGui::IsItemActivated()) shared_.slider_start[item] = value;
    if (active && width > 0.f) {
        const ImGuiIO& io = ImGui::GetIO();
        float t = toUnit(value, core.min, core.max, core.logarithmic);
        if (io.KeyShift) t += io.MouseDelta.x / width * 0.1f;                 // jemny krok
        else t = (io.MousePos.x - lo.x) / width;
        float next = fromUnit(t, core.min, core.max, core.logarithmic);
        if (core.integer) next = std::round(next);
        // Jemny krok u celych cisel by se zaokrouhlenim ztratil: sbira se, dokud neda cely krok.
        if (core.integer && io.KeyShift) {
            float& fraction = shared_.slider_fraction[item];
            fraction += io.MouseDelta.x / width * 0.1f * (core.max - core.min);
            const float whole = std::trunc(fraction);
            fraction -= whole;
            next = value + whole;
        }
        value = std::clamp(next, core.min, core.max);
    }
    view::Response out = finishItem(false, false);
    if (core.has_default && out.double_clicked) value = core.def;
    out.changed = value != before;
    if (out.deactivated) {
        const auto start = shared_.slider_start.find(item);
        out.edited = start != shared_.slider_start.end() && start->second != value;
        shared_.slider_fraction.erase(item);
    }

    // Kresleni.
    ImDrawList* draw_list = ImGui::GetWindowDrawList();
    const Palette& p = palette();
    const float radius = std::min(style.FrameRounding, height * 0.5f);
    const ImVec2 hi(lo.x + width, lo.y + height);
    const float t = toUnit(value, core.min, core.max, core.logarithmic);
    draw_list->AddRectFilled(lo, hi, styledRgb(p.trough, p.dark ? 0.80f : 0.85f), radius);
    const float fill_x = lo.x + width * t;
    if (fill_x > lo.x + 1.f) {
        view::Paint fill = core.accent;
        fill.alpha = core.accent.alpha * (active ? 0.60f : (hovered ? 0.50f : 0.40f));
        draw_list->PushClipRect(lo, ImVec2(fill_x, hi.y), true);
        draw_list->AddRectFilled(lo, hi, styled(fill), radius);
        draw_list->PopClipRect();
    }
    draw_list->AddRect(lo, hi, styledRgb(p.hair, hovered || active ? 1.f : 0.8f), radius);
    if (core.changed_mark) draw_list->AddCircleFilled(ImVec2(lo.x + S(5.f), lo.y + S(5.f)), S(2.5f), styled(core.accent));

    char text[64];
    if (core.integer) std::snprintf(text, sizeof text, core.format ? core.format : "%d", static_cast<int>(std::lround(value)));
    else std::snprintf(text, sizeof text, core.format ? core.format : "%.2f", static_cast<double>(value));
    const ImVec2 text_size = ImGui::CalcTextSize(text);
    // Jezdec: tenka svisla carka na konci vyplne; kresli se VZDY (stejny vzhled u vsech posuvniku).
    // Cislo hodnoty stoji uprostred; kdyby jim jezdec prochazel, cislo se posune tesne vedle
    // jezdce - prednostne vlevo do vyplne (jako kdyz je hodnota vpravo od stredu), jinak vpravo.
    const float grab_x = std::clamp(fill_x, lo.x + S(1.5f), hi.x - S(1.5f));
    const float gap = S(6.f);
    float text_x = lo.x + (width - text_size.x) * 0.5f;
    const bool crosses_text = grab_x > text_x - gap && grab_x < text_x + text_size.x + gap;
    if (crosses_text) {
        const float left_x = grab_x - gap - text_size.x;
        text_x = left_x >= lo.x + S(4.f) ? left_x : grab_x + gap;
    }
    draw_list->AddRectFilled(ImVec2(grab_x - S(1.5f), lo.y + S(3.f)), ImVec2(grab_x + S(1.5f), hi.y - S(3.f)), styled(core.accent), S(1.5f));
    draw_list->AddText(ImVec2(text_x, lo.y + (height - text_size.y) * 0.5f), ImGui::GetColorU32(ImGuiCol_Text), text);

    // Popisek vpravo od posuvniku (jako u ostatnich poli).
    const char* shown = label ? tr(label) : "";
    if (shown[0] != '\0') {
        const ImVec2 label_size = ImGui::CalcTextSize(shown);
        draw_list->AddText(ImVec2(hi.x + style.ItemInnerSpacing.x, lo.y + (height - label_size.y) * 0.5f), ImGui::GetColorU32(ImGuiCol_Text), shown);
        ImGui::SameLine(0.f, style.ItemInnerSpacing.x);
        ImGui::Dummy(ImVec2(label_size.x, height));
    }
    last_box_ = out.box;
    last_hovered_ = out.hovered;
    return out;
}

view::Response ImGuiUi::sliderFloat(const char* id, const char* label, float& value, const view::SliderSpec& spec) {
    SliderCore core;
    core.min = spec.min;
    core.max = spec.max;
    core.format = spec.format;
    core.logarithmic = spec.logarithmic;
    return sliderCore(id, label, value, core);
}

view::Response ImGuiUi::sliderInt(const char* id, const char* label, int& value, int min, int max, const char* format) {
    SliderCore core;
    core.min = static_cast<float>(min);
    core.max = static_cast<float>(max);
    core.format = format;
    core.integer = true;
    float as_float = static_cast<float>(value);
    view::Response out = sliderCore(id, label, as_float, core);
    value = static_cast<int>(std::lround(as_float));
    return out;
}

view::Response ImGuiUi::paramSlider(const char* id, const char* label, float& value, const view::SliderSpec& spec,
                                    const view::ParamSliderStyle& style) {
    SliderCore core;
    core.min = spec.min;
    core.max = spec.max;
    core.format = spec.format;
    core.logarithmic = spec.logarithmic;
    core.has_default = true;
    core.def = spec.def;
    core.accent = style.accent;
    core.changed_mark = style.changed_mark;
    core.track_height = style.track_height;
    return sliderCore(id, label, value, core);
}

void ImGuiUi::lamp(const char* label, float intensity, view::Paint paint) {
    // Kontrolka: tecka, ktera s intenzitou sviti a ma zari, a popisek.
    const ResolvedFont font = resolveFont(view::Font::Label);
    const char* shown = label ? tr(label) : "";
    const float k = std::clamp(intensity, 0.f, 1.f);
    const float row = lineRowHeight();
    const float radius = S(4.5f);
    ImVec2 pos = ImGui::GetCursorScreenPos();
    if (placed_) {
        pos = ImVec2(placed_->x, placed_->y);
        ImGui::SetCursorScreenPos(pos);
    }
    const ImVec2 center(pos.x + radius + S(2.f), pos.y + row * 0.5f);
    ImDrawList* draw_list = ImGui::GetWindowDrawList();
    view::Paint glow = paint;
    glow.alpha = paint.alpha * 0.25f * k;
    if (k > 0.02f) draw_list->AddCircleFilled(center, radius + S(3.f), styled(glow));
    draw_list->AddCircleFilled(center, radius, styled(view::Ink::Trough));
    view::Paint lit = paint;
    lit.alpha = paint.alpha * (0.15f + 0.85f * k);
    draw_list->AddCircleFilled(center, radius, styled(lit));
    draw_list->AddCircle(center, radius, styled(view::Ink::Line));
    const float text_width = measureText(font, shown);
    draw_list->AddText(font.font, font.size, ImVec2(center.x + radius + S(6.f), pos.y + (row - font.size) * 0.5f),
                       styled(k > 0.5f ? view::Paint(view::Ink::Text) : view::Paint(view::Ink::Label)), shown);
    ImGui::Dummy(ImVec2(2.f * radius + S(8.f) + text_width, row));
    rememberBox(boxOf(ImGui::GetItemRectMin(), ImGui::GetItemRectMax()));
}

// ====== seznamy ====================================================================================

view::Response ImGuiUi::itemRow(const char* id, const view::ItemRow& row) {
    // Radek seznamu: nahled vlevo, nadpis a podtitul, odznak vpravo.
    ImVec2 size = prepareItem();
    const bool two_lines = row.subtitle != nullptr && row.subtitle[0] != '\0';
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(ImGui::GetStyle().ItemSpacing.x, S(2.f)));   // radky seznamu tesne pod sebou
    if (size.x <= 0.f) size.x = std::max(1.f, ImGui::GetContentRegionAvail().x);
    if (size.y <= 0.f) size.y = S(two_lines ? 44.f : 28.f);
    const ImVec2 lo = ImGui::GetCursorScreenPos();
    ImGui::BeginDisabled(row.disabled);
    pushItemId(id);
    const bool clicked = ImGui::InvisibleButton("###w", size);
    ImGui::PopID();
    ImGui::PopStyleVar();
    const view::Response out = finishItem(clicked, false);

    ImDrawList* draw_list = ImGui::GetWindowDrawList();
    const Palette& p = palette();
    const ImVec2 hi(lo.x + size.x, lo.y + size.y);
    const bool hovered = out.hovered && !row.disabled;
    if (row.selected) draw_list->AddRectFilled(lo, hi, styledRgb(mixRgb(p.panel, p.aqua, hovered ? 0.50f : 0.38f)), S(6.f));
    else if (hovered) draw_list->AddRectFilled(lo, hi, styledRgb(p.trough, 0.9f), S(6.f));

    float x = lo.x + S(8.f);
    if (row.preview.valid()) {
        const float side = size.y - S(8.f);
        const ImTextureID texture = shared_.textureOf(row.preview);
        if (texture != ImTextureID{}) {
            draw_list->AddImageRounded(texture, ImVec2(x, lo.y + S(4.f)), ImVec2(x + side, lo.y + S(4.f) + side), ImVec2(0, 0), ImVec2(1, 1),
                                       ImGui::GetColorU32(IM_COL32_WHITE), S(4.f));
        }
        x += side + S(8.f);
    }
    float right = hi.x - S(8.f);
    if (row.badge != nullptr && row.badge[0] != '\0') {
        const ResolvedFont badge_font = resolveFont(view::Font::Small);
        const char* badge = tr(row.badge);
        const float badge_width = measureText(badge_font, badge) + S(14.f);
        const float badge_height = S(18.f);
        const ImVec2 badge_lo(right - badge_width, lo.y + (size.y - badge_height) * 0.5f);
        draw_list->AddRectFilled(badge_lo, ImVec2(right, badge_lo.y + badge_height), styledRgb(mixRgb(p.panel, p.cerulean, 0.45f)), badge_height * 0.5f);
        draw_list->AddText(badge_font.font, badge_font.size, ImVec2(badge_lo.x + S(7.f), badge_lo.y + (badge_height - badge_font.size) * 0.5f),
                           styledRgb(p.text_strong), badge);
        right = badge_lo.x - S(8.f);
    }
    const ResolvedFont title_font = resolveFont(view::Font::Body);
    const ResolvedFont sub_font = resolveFont(view::Font::Small);
    draw_list->PushClipRect(ImVec2(x, lo.y), ImVec2(std::max(x, right), hi.y), true);
    const float text_height = two_lines ? title_font.size + S(2.f) + sub_font.size : title_font.size;
    const float text_y = lo.y + (size.y - text_height) * 0.5f;
    draw_list->AddText(title_font.font, title_font.size, ImVec2(x, text_y), styledRgb(row.selected ? p.text_strong : p.text), row.title ? tr(row.title) : "");
    if (two_lines) draw_list->AddText(sub_font.font, sub_font.size, ImVec2(x, text_y + title_font.size + S(2.f)), styledRgb(p.muted), tr(row.subtitle));
    draw_list->PopClipRect();
    ImGui::EndDisabled();
    if (row.disabled && row.disabled_reason != nullptr && out.hovered) ImGui::SetTooltip("%s", tr(row.disabled_reason));
    return out;
}

view::ListRange ImGuiUi::listClip(int count, float row_height) {
    // Zabere misto pro vsechny radky a vrati ty, ktere jsou v okne videt; tok postavi na prvni z
    // nich. Seznam ma byt poslednim obsahem sve rolovaci oblasti (kontrakt nema "konec seznamu").
    view::ListRange range;
    if (count <= 0 || row_height <= 0.f) return range;
    const ImVec2 start = ImGui::GetCursorScreenPos();
    const float top = ImGui::GetWindowPos().y;
    const float bottom = top + ImGui::GetWindowSize().y;
    range.first = std::clamp(static_cast<int>(std::floor((top - start.y) / row_height)), 0, count);
    range.last = std::clamp(static_cast<int>(std::ceil((bottom - start.y) / row_height)), range.first, count);
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0.f, 0.f));
    ImGui::Dummy(ImVec2(0.f, static_cast<float>(count) * row_height));       // rozsah rolovani
    ImGui::PopStyleVar();
    ImGui::SetCursorScreenPos(ImVec2(start.x, start.y + static_cast<float>(range.first) * row_height));
    // Dalsi widgety zacinajici novy radek se stavi presne po radcich seznamu (nextListRow).
    list_.active = true;
    list_.window = ImGui::GetCurrentWindowRead()->ID;
    list_.x = start.x;
    list_.y = start.y + static_cast<float>(range.first) * row_height;
    list_.row_height = row_height;
    list_.next = 0;
    return range;
}

void ImGuiUi::logView(const char* id, const view::LogLine* lines, int count, view::Box box) {
    // Vypis logu: pismo Mono, kresli se jen viditelne radky, pri novych radcich se drzi konce
    // (dokud uzivatel neodroluje nahoru).
    finishCanvases();
    if (box.empty()) return;
    ImGui::SetCursorScreenPos(ImVec2(box.x, box.y));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(S(8.f), S(6.f)));
    ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, S(kFrameRadius));
    ImGui::PushStyleColor(ImGuiCol_ChildBg, colorOf(palette().trough, 0.75f));
    const bool visible = ImGui::BeginChild(id ? id : "log", ImVec2(box.w, box.h), ImGuiChildFlags_AlwaysUseWindowPadding | ImGuiChildFlags_Borders,
                                           ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_HorizontalScrollbar);
    ImGui::PopStyleColor();
    ImGui::PopStyleVar(2);
    if (visible && lines != nullptr && count > 0) {
        const ResolvedFont font = resolveFont(view::Font::Mono);
        ImGui::PushFont(font.font);
        const bool at_end = ImGui::GetScrollY() >= ImGui::GetScrollMaxY() - 1.f;
        ImGuiListClipper clipper;
        clipper.Begin(count);
        while (clipper.Step()) {
            for (int i = clipper.DisplayStart; i < clipper.DisplayEnd; ++i) {
                ImGui::PushStyleColor(ImGuiCol_Text, colorOf(view::Paint(lines[i].ink)));
                ImGui::TextUnformatted(lines[i].text ? lines[i].text : "");
                ImGui::PopStyleColor();
            }
        }
        if (at_end) ImGui::SetScrollHereY(1.f);
        ImGui::PopFont();
    }
    ImGui::EndChild();
    rememberBox(box);
}

// ====== obrazky ====================================================================================

void ImGuiUi::drawImage(view::ImageId image, view::Box box, const view::ImageStyle& style) {
    const ImTextureID texture = shared_.textureOf(image);
    if (texture == ImTextureID{} || box.empty() || shared_.images == nullptr) return;
    const view::Vec size = shared_.images->size(image);
    view::Box dst = box;
    // Vyrez zdroje v souradnicich 0..1; do nej se pocita i orez pri Cover.
    view::Box uv = style.src_uv;
    const float source_w = size.x * std::abs(uv.w);
    const float source_h = size.y * std::abs(uv.h);
    if (source_w > 0.f && source_h > 0.f && style.fit != view::ImageFit::Stretch) {
        const float image_aspect = source_w / source_h;
        const float box_aspect = box.w / box.h;
        if (style.fit == view::ImageFit::Contain) {
            if (image_aspect > box_aspect) {
                dst.h = box.w / image_aspect;
                dst.y = box.y + (box.h - dst.h) * 0.5f;
            } else {
                dst.w = box.h * image_aspect;
                dst.x = box.x + (box.w - dst.w) * 0.5f;
            }
        } else if (image_aspect > box_aspect) {
            const float visible = box_aspect / image_aspect;
            uv.x += uv.w * (1.f - visible) * 0.5f;
            uv.w *= visible;
        } else {
            const float visible = image_aspect / box_aspect;
            uv.y += uv.h * (1.f - visible) * 0.5f;
            uv.h *= visible;
        }
    }
    const ImU32 tint = ImGui::GetColorU32(IM_COL32(255, 255, 255, static_cast<int>(std::clamp(style.alpha, 0.f, 1.f) * 255.f + 0.5f)));
    ImDrawList* draw_list = ImGui::GetWindowDrawList();
    const ImVec2 uv0(uv.x, uv.y);
    const ImVec2 uv1(uv.right(), uv.bottom());
    if (style.radius > 0.f) draw_list->AddImageRounded(texture, toIm(dst.topLeft()), toIm(dst.bottomRight()), uv0, uv1, tint, style.radius);
    else draw_list->AddImage(texture, toIm(dst.topLeft()), toIm(dst.bottomRight()), uv0, uv1, tint);
}

void ImGuiUi::image(view::ImageId image, view::Box box, view::ImageFit fit) {
    view::ImageStyle style;
    style.fit = fit;
    drawImage(image, box, style);
    rememberBox(box);
}

void ImGuiUi::imageStyled(view::ImageId image, view::Box box, const view::ImageStyle& style) {
    drawImage(image, box, style);
    rememberBox(box);
}

view::Response ImGuiUi::imageButton(const char* id, view::ImageId image, view::Box box, bool selected) {
    if (box.empty()) return {};
    ImGui::SetCursorScreenPos(ImVec2(box.x, box.y));
    pushItemId(id);
    const bool clicked = ImGui::InvisibleButton("###w", ImVec2(box.w, box.h));
    ImGui::PopID();
    const view::Response out = finishItem(clicked, false);
    view::ImageStyle style;
    style.fit = view::ImageFit::Cover;
    style.radius = S(6.f);
    drawImage(image, box, style);
    ImDrawList* draw_list = ImGui::GetWindowDrawList();
    if (selected) draw_list->AddRect(toIm(box.topLeft()), toIm(box.bottomRight()), styled(view::Ink::Selected), S(6.f), 0, S(2.5f));
    else if (out.hovered) draw_list->AddRect(toIm(box.topLeft()), toIm(box.bottomRight()), styled(view::Ink::Line), S(6.f), 0, S(1.5f));
    return out;
}

// ====== hotove celky ================================================================================

view::Response ImGuiUi::prefsSwitch(const char* id, view::PrefsChoice& choice) {
    // Jazyk jako segmentovy prepinac, motiv jako rozbalovaci vyber; id "<id>/language", "<id>/theme".
    view::Response out;
    pushId(id);
    beginGroup();
    bool any = false;
    if (choice.languages != nullptr && choice.language_count > 0) {
        const view::Response language = segmented("language", choice.languages, choice.language_count, choice.language);
        out.changed = out.changed || language.changed;
        out.clicked = out.clicked || language.clicked;
        any = true;
    }
    if (choice.themes != nullptr && choice.theme_count > 0) {
        if (any) sameLine(-1.f);
        setNextWidth(S(190.f));
        const view::Response theme = combo("theme", nullptr, choice.theme, choice.themes, choice.theme_count);
        out.changed = out.changed || theme.changed;
    }
    out.box = endGroup();
    out.hovered = last_hovered_;
    popId();
    return out;
}

view::FolderBrowserEvent ImGuiUi::folderBrowser(const char* id, view::FolderBrowserState& state, view::Box box,
                                                const view::FolderDescribeFn& describe) {
    view::FolderBrowserEvent event;
    if (box.empty()) return event;
    namespace fs = std::filesystem;
    std::error_code ec;
    if (state.directory.empty()) {
        state.directory = util::u8str(fs::current_path(ec));
        if (state.directory.empty()) state.directory = "/";
    }

    view::PanelStyle panel;
    panel.border = true;
    panel.radius = S(kFrameRadius);
    panel.padding = S(8.f);
    if (!beginPanel(id, box, panel)) return event;
    const ImGuiID key = ImGui::GetID("cache");
    FolderCache& cache = shared_.folders[key];

    // Vypis slozky se cte z disku jen pri zmene slozky a pak nejvys jednou za 2 s (ne kazdy snimek).
    const double now = shared_.frame.time;
    if (cache.directory != state.directory || now - cache.listed_at > 2.0 || cache.listed_at < 0.0) {
        cache.directory = state.directory;
        cache.listed_at = now;
        cache.entries.clear();
        for (fs::directory_iterator it(util::u8path(state.directory), fs::directory_options::skip_permission_denied, ec), end; !ec && it != end;
             it.increment(ec)) {
            FolderEntry entry;
            entry.name = util::u8str(it->path().filename());
            if (entry.name.empty() || entry.name[0] == '.') continue;         // skryte polozky
            entry.path = util::u8str(it->path());
            std::error_code type_error;
            entry.is_directory = it->is_directory(type_error);
            if (describe) entry.info = describe(entry.path);
            cache.entries.push_back(std::move(entry));
        }
        std::sort(cache.entries.begin(), cache.entries.end(), [](const FolderEntry& a, const FolderEntry& b) {
            if (a.is_directory != b.is_directory) return a.is_directory;      // slozky napred
            return a.name < b.name;
        });
    }

    // Hlavicka: o uroven vys + aktualni cesta.
    const fs::path current = util::u8path(state.directory);
    const bool has_parent = current.has_parent_path() && current.parent_path() != current;
    beginDisabled(!has_parent);
    if (iconButton("up", view::Icon::Folder, view::ButtonStyle{}).clicked && has_parent) {
        state.directory = util::u8str(current.parent_path());
        state.selected.clear();
    }
    endDisabled();
    sameLine(-1.f);
    alignTextToFrame();
    view::TextStyle path_style;
    path_style.font = view::Font::Small;
    path_style.paint = view::Ink::Label;
    textFit(state.directory.c_str(), std::max(S(40.f), ImGui::GetContentRegionAvail().x), path_style);

    // Seznam polozek.
    const float footer = ImGui::GetFrameHeight() + ImGui::GetStyle().ItemSpacing.y;
    const ImVec2 list_pos = ImGui::GetCursorScreenPos();
    const ImVec2 avail = ImGui::GetContentRegionAvail();
    const FolderEntry* selected_entry = nullptr;
    std::string enter_directory;
    if (beginScroll("list", {list_pos.x, list_pos.y, avail.x, std::max(S(30.f), avail.y - footer)}, view::ScrollOptions{})) {
        if (cache.entries.empty()) hint("Empty folder");
        int index = 0;
        for (const FolderEntry& entry : cache.entries) {
            const std::string title = entry.is_directory ? entry.name + "/" : entry.name;
            view::ItemRow row;
            row.title = title.c_str();
            row.subtitle = entry.info.subtitle.empty() ? nullptr : entry.info.subtitle.c_str();
            row.badge = entry.info.badge.empty() ? nullptr : entry.info.badge.c_str();
            row.selected = state.selected == entry.path;
            row.disabled = entry.info.disabled;
            row.disabled_reason = entry.info.disabled_reason.empty() ? nullptr : entry.info.disabled_reason.c_str();
            row.preview = entry.info.preview;
            pushId(index++);
            const view::Response response = itemRow("row", row);
            popId();
            if (row.selected) selected_entry = &entry;
            if (response.clicked) {
                state.selected = entry.path;
                selected_entry = &entry;
            }
            if (response.double_clicked) {
                // Obycejna slozka (bez odznaku) se dvojklikem otevre; oznacena polozka se potvrdi.
                if (entry.is_directory && entry.info.badge.empty()) {
                    enter_directory = entry.path;
                } else {
                    event.chosen = true;
                    event.path = entry.path;
                }
            }
        }
        state.scroll = scrollY();
        endScroll();
    }
    if (!enter_directory.empty()) {
        state.directory = enter_directory;
        state.selected.clear();
        selected_entry = nullptr;
    }

    // Paticka: potvrzeni a zruseni. Zakazanou polozku potvrdit nejde.
    const bool can_choose = selected_entry != nullptr && !selected_entry->info.disabled;
    beginDisabled(!can_choose);
    view::ButtonStyle primary;
    primary.primary = true;
    const bool choose_clicked = button("choose", "Choose", primary).clicked;
    endDisabled();
    const bool enter_pressed = !shared_.input.text_input_active &&
                               (shared_.input.keyPressed(view::Key::Enter) || shared_.input.keyPressed(view::Key::KeypadEnter));
    if (can_choose && (choose_clicked || enter_pressed)) {
        event.chosen = true;
        event.path = selected_entry->path;
    }
    sameLine(-1.f);
    if (button("cancel", "Cancel", view::ButtonStyle{}).clicked) event.cancelled = true;
    endPanel();
    return event;
}

void ImGuiUi::statusBar(const char* text, view::StatusKind kind) {
    // Barevna tecka podle druhu zpravy a text; lezi v toku (typicky ve stavovem panelu) a svisle
    // se rovna s tim, co uz na radku je (odznak uloh).
    view::Paint paint = view::Ink::Label;
    switch (kind) {
        case view::StatusKind::Info:  paint = view::Ink::Label; break;
        case view::StatusKind::Ok:    paint = view::Ink::Sage; break;
        case view::StatusKind::Warn:  paint = view::Ink::Warn; break;
        case view::StatusKind::Error: paint = view::Ink::Error; break;
        case view::StatusKind::Busy:  paint = view::Ink::Aqua; break;
    }
    float row = lineRowHeight();
    ImVec2 pos = ImGui::GetCursorScreenPos();
    float max_width = -1.f;
    if (placed_) {
        // Presne umisteni z place(): obdelnik urcuje polohu, vysku radku a nejvetsi sirku textu.
        pos = ImVec2(placed_->x, placed_->y);
        ImGui::SetCursorScreenPos(pos);
        if (placed_->h > 0.f) row = placed_->h;
        if (placed_->w > 0.f) max_width = placed_->w;
    }
    float radius = S(4.f);
    if (kind == view::StatusKind::Busy) radius += S(1.2f) * static_cast<float>(std::sin(shared_.frame.time * 5.0));   // pulz
    ImGui::GetWindowDrawList()->AddCircleFilled(ImVec2(pos.x + S(6.f), pos.y + row * 0.5f), radius, styled(paint));
    const ResolvedFont font = resolveFont(view::Font::Small);
    const char* translated = text ? tr(text) : "";
    // V umistenem obdelniku se dlouhy text zkrati tremi teckami.
    const std::string shown = max_width > 0.f ? view::fitText(translated, std::max(0.f, max_width - S(16.f)),
                                                              [&](const char* candidate) { return measureText(font, candidate); })
                                              : std::string(translated);
    ImGui::GetWindowDrawList()->AddText(font.font, font.size, ImVec2(pos.x + S(16.f), pos.y + (row - font.size) * 0.5f),
                                        styled(view::Ink::TextDim), shown.c_str());
    ImGui::Dummy(ImVec2(max_width > 0.f ? max_width : S(16.f) + measureText(font, shown.c_str()), row));
    rememberBox(boxOf(ImGui::GetItemRectMin(), ImGui::GetItemRectMax()));
}

}  // namespace ithaca::gui
