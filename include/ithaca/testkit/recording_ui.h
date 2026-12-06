// @component testkit
// @purpose   Zapisujici Ui (RecordingUi): prepis volani do textu a skriptovany vstup ("klik na widget s id X").
// @depends   view, hooks, util
// @thread    gui
//
// RecordingUi implementuje cele view::Ui bez okna, bez ImGui a bez SDL. Stranka se do nej vykresli
// stejne jako do skutecneho okna a test:
//   1. porovna TEXTOVY PREPIS volani (widget, uplne id, obdelnik, text) s ulozenym souborem
//      (testkit/golden.h) - prepis je citelny v diffu a nezavisi na verzi ImGui ani na pismu;
//   2. naskriptuje vstup pro dalsi snimek (click, setFloat, setText, pressKey ...) a overi, ze
//      stranka poslala spravny prikaz.
//
// Jeden snimek:
//     ui.click("jobs/7/cancel");      // skript plati pro PRISTI snimek
//     ui.beginFrame();
//     page.draw(ui, ui.area());
//     ui.endFrame();
//     CHECK(ui.unusedActions().empty());   // skript, ktery netrefil zadny widget, je chyba testu
//
// Uplne id widgetu je cesta slozena z pushId, panelu a vlastniho id: "params/list/master.gain".
// Skript smi uvest celou cestu nebo jen jeji konec od lomitka ("list/master.gain", "master.gain").
//
// Rozvrzeni je zamerne jednoduche a pevne (falesne metriky pisma z testkit/transcript.h): tok shora
// dolu, sameLine, place(box). Neni to vzhled skutecneho okna, jen stabilni obdelniky pro prepis.
#pragma once

#include <ithaca/hooks/jobs.h>
#include <ithaca/testkit/probe_canvas.h>
#include <ithaca/testkit/transcript.h>
#include <ithaca/util/i18n.h>
#include <ithaca/view/ui.h>

#include <algorithm>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

namespace ithaca::testkit {

class RecordingUi final : public view::Ui {
public:
    // Zapisujici Ui s plochou okna `area`. Vlakno: GUI (test). Chybu nehlasi.
    explicit RecordingUi(view::Box area = {0.f, 0.f, 1280.f, 720.f}) : area_(area) {
        // Priprava korenoveho kontejneru, aby slo Ui pouzit i pred prvnim beginFrame().
        beginFrame(0.f);
        frame_.index = 0;
    }

    // ====== snimek ===============================================================================
    // Zacne snimek: vymaze prepis, vrati rozvrzeni na zacatek a aktivuje naskriptovany vstup.
    // `delta` je delka snimku [s]; cas GUI roste o delta. Vlakno: GUI (test). Chybu nehlasi.
    void beginFrame(float delta = 1.f / 60.f) {
        lines_.clear();
        unused_.clear();
        blocked_ = 0;
        active_.swap(queued_);
        queued_.clear();
        input_ = next_input_;
        next_input_ = view::Input{};
        next_input_.mouse_pos = input_.mouse_pos;
        frame_.index += 1;
        frame_.delta = delta;
        frame_.time += static_cast<double>(delta);
        containers_.clear();
        id_stack_.clear();
        groups_.clear();
        disabled_depth_ = 0;
        disabled_stack_.clear();
        locks_.clear();
        popup_stack_.clear();
        has_place_ = false;
        next_width_ = 0.f;
        last_box_ = {};
        last_hovered_ = false;
        boxes_.clear();
        for (auto& entry : canvases_) entry.second->reset();
        Container root;
        root.kind = "root";
        root.content = area_;
        root.cursor = {area_.x, area_.y};
        root.row_y = area_.y;
        root.row_bottom = area_.y;
        root.last_right = area_.x;
        containers_.push_back(root);
    }
    // Ukonci snimek: skript, ktery netrefil zadny widget, zustane v unusedActions().
    // Vlakno: GUI (test). Chybu nehlasi.
    void endFrame() {
        for (const Action& action : active_) {
            if (!action.used) unused_.push_back(std::string(actionName(action.type)) + " " + action.id);
        }
        active_.clear();
    }

    // ====== prepis ===============================================================================
    // Radky prepisu posledniho snimku. Vlakno: GUI (test). Chybu nehlasi.
    const std::vector<std::string>& lines() const { return lines_; }
    // Cely prepis jako jeden text (radky oddelene '\n'). Vlakno: GUI (test). Chybu nehlasi.
    std::string transcript() const {
        std::string out;
        for (const std::string& line : lines_) {
            out += line;
            out += '\n';
        }
        return out;
    }
    // true = v poslednim snimku byl vykreslen widget s timto id (cela cesta nebo jeji konec).
    // Vlakno: GUI (test). Chybu nehlasi.
    bool has(const std::string& id) const { return findBox(id) != nullptr; }
    // Obdelnik widgetu z posledniho snimku; prazdny, kdyz widget nebyl vykreslen.
    // Vlakno: GUI (test). Chybu nehlasi.
    view::Box boxOf(const std::string& id) const {
        const view::Box* box = findBox(id);
        return box ? *box : view::Box{};
    }
    // Platno, ktere si stranka v poslednim snimku vyzadala (Ui::canvas); nullptr, kdyz ne.
    // Vlakno: GUI (test). Chybu nehlasi.
    ProbeCanvas* canvasOf(const std::string& id) {
        for (auto& entry : canvases_) {
            if (matches(entry.first, id)) return entry.second.get();
        }
        return nullptr;
    }

    // ====== skriptovany vstup (plati pro PRISTI snimek) ============================================
    // Levy klik na widget. Vlakno: GUI (test). Chybu nehlasi (netrefeny skript = unusedActions).
    void click(const std::string& id) { queue(ActionType::Click, id); }
    // Pravy klik na widget (Response::secondary_clicked). Vlakno: GUI (test).
    void rightClick(const std::string& id) { queue(ActionType::RightClick, id); }
    // Dvojklik na widget. Vlakno: GUI (test).
    void doubleClick(const std::string& id) { queue(ActionType::DoubleClick, id); }
    // Mys nad widgetem (Response::hovered, lastHovered). Vlakno: GUI (test).
    void hover(const std::string& id) { queue(ActionType::Hover, id); }
    // Nastavi hodnotu posuvniku, pole pro cislo nebo tahla (splitter). Vlakno: GUI (test).
    void setFloat(const std::string& id, float value) { queue(ActionType::SetFloat, id).number = value; }
    // Nastavi cele cislo: posuvnik, pole, vybrany index (combo, tabBar, chipRow, segmented, stepTabs,
    // pager); u chipRowMask prepne bit `value`. Vlakno: GUI (test).
    void setInt(const std::string& id, int value) { queue(ActionType::SetInt, id).number = static_cast<float>(value); }
    // Vyber polozky podle indexu (totez co setInt, citelnejsi jmeno). Vlakno: GUI (test).
    void select(const std::string& id, int index) { setInt(id, index); }
    // Napise text do textoveho pole a potvrdi ho. Vlakno: GUI (test).
    void setText(const std::string& id, const std::string& text) { queue(ActionType::SetText, id).text = text; }
    // Stav ukazatele pro oblast Ui::pointer(id) nebo pro oblast platna "idPlatna/idOblasti".
    // Vlakno: GUI (test).
    void setPointer(const std::string& id, const view::Pointer& pointer) { queue(ActionType::Pointer, id).pointer = pointer; }
    // Klepnuti levym tlacitkem do oblasti (Ui::pointer nebo platno). Vlakno: GUI (test).
    void tap(const std::string& id) {
        view::Pointer pointer;
        pointer.hovered = pointer.clicked = pointer.released = true;
        Action& action = queue(ActionType::Pointer, id);
        action.pointer = pointer;
        action.center = true;
    }
    // Vysledek modalniho dialogu (Enter = Confirm, Esc = Cancel). Vlakno: GUI (test).
    void modal(const std::string& id, view::ModalAction result) { queue(ActionType::Modal, id).number = static_cast<float>(result); }
    // Potvrzeni vyberu v prohlizeci slozek. Vlakno: GUI (test).
    void chooseFolder(const std::string& id, const std::string& path) { queue(ActionType::ChooseFolder, id).text = path; }
    // Stisk klavesy s modifikatory v pristim snimku. Vlakno: GUI (test).
    void pressKey(view::Key key, uint8_t mods = view::ModNone) {
        const int index = static_cast<int>(key);
        if (index <= 0 || index >= view::kKeyCount) return;
        next_input_.key_pressed[index] = true;
        next_input_.key_down[index] = true;
        next_input_.mods = mods;
    }
    // Vstup pristiho snimku k prime uprave (mys, kolecko, text_input_active).
    // Vlakno: GUI (test). Chybu nehlasi.
    view::Input& nextInput() { return next_input_; }
    // Zmerene casy snimku, ktere Ui hlasi (FrameInfo::cpu_ms, present_ms). Vlakno: GUI (test).
    void setFrameTimes(float cpu_ms, float present_ms) {
        frame_.cpu_ms = cpu_ms;
        frame_.present_ms = present_ms;
    }
    // Skript z posledniho snimku, ktery netrefil zadny widget ("click jobs/9/cancel").
    // Vlakno: GUI (test). Chybu nehlasi.
    const std::vector<std::string>& unusedActions() const { return unused_; }
    // Kolik skriptu v poslednim snimku trefilo ZAKAZANY nebo ZAMCENY widget (nic se nestalo).
    // Vlakno: GUI (test). Chybu nehlasi.
    int blockedActions() const { return blocked_; }
    // true = popup nebo modal s timto id je otevreny. Vlakno: GUI (test). Chybu nehlasi.
    bool popupOpen(const std::string& id) const {
        for (const std::string& open : open_popups_) {
            if (matches(open, id)) return true;
        }
        return false;
    }
    // Posledni tvar kurzoru, o ktery stranka pozadala. Vlakno: GUI (test). Chybu nehlasi.
    view::CursorShape mouseCursor() const { return cursor_shape_; }

    // Vychozi hodnoty parametru se u prepsanych metod opakuji podle view/ui.h, aby sly volat i primo
    // na RecordingUi (vychozi hodnoty se v C++ berou ze statickeho typu, ne z rozhrani).

    // ====== view::Ui: prostredi ====================================================================
    view::Box area() const override { return area_; }
    float scale() const override { return 1.f; }
    const view::FrameInfo& frame() const override { return frame_; }
    const view::Input& input() const override { return input_; }
    // Formatovaci retezce se prekladaji jako v okne (popisky widgetu se v prepisu neprekladaji).
    const char* translate(const char* text) const override { return text ? util::i18n::tr(text) : text; }
    view::Metrics metrics() const override { return metrics_; }
    void setMouseCursor(view::CursorShape shape) override { cursor_shape_ = shape; }

    // ====== view::Ui: rozvrzeni ====================================================================
    void place(view::Box box) override {
        has_place_ = true;
        place_ = box;
    }
    view::Vec cursorPos() const override {
        const Container& c = containers_.back();
        if (c.same_line) return {c.last_right + c.same_gap, c.row_y};
        return c.cursor;
    }
    void setCursorPos(view::Vec pos) override {
        Container& c = containers_.back();
        c.cursor = pos;
        c.same_line = false;
        c.cursor_set = true;
    }
    void sameLine(float gap = -1.f) override {
        Container& c = containers_.back();
        c.same_line = true;
        c.same_gap = gap < 0.f ? metrics_.item_spacing_x : gap;
    }
    void sameLineAt(float offset) override {
        // Stejny radek, ale pevna vodorovna pozice: mezera se dopocita od posledniho widgetu.
        Container& c = containers_.back();
        c.same_line = true;
        c.same_gap = (c.content.x + offset) - c.last_right;
    }
    void newLine() override { containers_.back().same_line = false; }
    void spacing(float height = -1.f) override {
        Container& c = containers_.back();
        c.same_line = false;
        c.cursor.y += height < 0.f ? metrics_.item_spacing_y : height;
    }
    void indent(float width = -1.f) override {
        Container& c = containers_.back();
        const float step = width < 0.f ? 16.f : width;
        c.indent += step;
        c.cursor.x = c.content.x + c.indent;
    }
    void unindent(float width = -1.f) override {
        Container& c = containers_.back();
        const float step = width < 0.f ? 16.f : width;
        c.indent = (std::max)(0.f, c.indent - step);
        c.cursor.x = c.content.x + c.indent;
    }
    void setNextWidth(float width) override { next_width_ = width; }
    view::Vec available() const override {
        const Container& c = containers_.back();
        const view::Vec pos = cursorPos();
        return {(std::max)(0.f, c.content.right() - pos.x), (std::max)(0.f, c.content.bottom() - pos.y)};
    }
    float textWidth(const char* text, view::FontSpec font = view::Font::Body) const override { return fakeTextWidth(text, font); }
    float lineHeight(view::FontSpec font = view::Font::Body) const override { return fakeLineHeight(font); }
    void alignTextToFrame() override { align_text_ = true; }
    void beginGroup() override {
        Group group;
        group.id_depth = id_stack_.size();
        groups_.push_back(group);
    }
    view::Box endGroup() override {
        if (groups_.empty()) return {};
        const Group group = groups_.back();
        groups_.pop_back();
        if (!group.any) return {};
        const view::Box box = view::Box::fromCorners(group.x0, group.y0, group.x1, group.y1);
        Container& c = containers_.back();
        c.last_right = box.right();
        c.row_y = box.y;
        c.row_bottom = box.bottom();
        c.cursor = {c.content.x + c.indent, box.bottom() + metrics_.item_spacing_y};
        last_box_ = box;
        if (!groups_.empty()) grow(groups_.back(), box);
        return box;
    }
    void pushId(const char* id) override { id_stack_.push_back(id ? id : ""); }
    void pushId(int index) override { id_stack_.push_back(std::to_string(index)); }
    void popId() override {
        if (!id_stack_.empty()) id_stack_.pop_back();
    }
    void pushTextScope(const char* scope) override { line("textScope " + quote(scope)); }
    void popTextScope() override {}
    void focusNext() override { focus_next_ = true; }
    void beginDisabled(bool disabled = true) override { disabled_stack_.push_back(disabled); if (disabled) ++disabled_depth_; }
    void endDisabled() override {
        if (disabled_stack_.empty()) return;
        if (disabled_stack_.back()) --disabled_depth_;
        disabled_stack_.pop_back();
    }
    void beginLocked(const hooks::LockInfo& lock) override { locks_.push_back(lock); }
    void endLocked() override {
        if (!locks_.empty()) locks_.pop_back();
    }
    view::Box lastBox() const override { return last_box_; }
    bool lastHovered() const override { return last_hovered_; }

    // ====== view::Ui: kontejnery ====================================================================
    bool beginPanel(const char* id, view::Box box, const view::PanelStyle& style = {}) override {
        const std::string full = fullId(id);
        const float pad_x = style.padding < 0.f ? metrics_.panel_padding_x : style.padding;
        const float pad_y = style.padding < 0.f ? metrics_.panel_padding_y : style.padding;
        if (style.auto_height) {
            // Vyska se dozvi az na konci: do prepisu jde sirka a slovo "auto".
            line("panel " + full + " [" + num(box.x) + "," + num(box.y) + " " + num(box.w) + "xauto]");
            view::Box content = box.inset(pad_x, 0.f);
            content.y = box.y + pad_y;
            content.h = 1.0e6f;   // obsah neni shora omezen
            pushContainer("panel", id, full, box, content, false);
            containers_.back().auto_height = true;
            containers_.back().auto_pad = pad_y;
        } else {
            line("panel " + full + " " + boxText(box));
            pushContainer("panel", id, full, box, box.inset(pad_x, pad_y), style.scroll_y);
        }
        return true;
    }
    void endPanel() override {
        if (containers_.size() <= 1 || containers_.back().kind != "panel") {
            popContainer("panel");
            return;
        }
        const Container c = containers_.back();
        view::Box box = c.box;
        if (c.auto_height) box.h = (c.content_bottom - c.box.y) + c.auto_pad;
        popContainer("panel");
        if (c.auto_height) {
            line("panelEnd " + c.full_id + " " + boxText(box));
            for (auto& entry : boxes_) {
                if (entry.first == c.full_id) entry.second = box;
            }
        }
        last_box_ = box;
        last_hovered_ = take(ActionType::Hover, c.full_id) != nullptr;
    }
    view::Box card(const char* id, view::Box box, const char* title = nullptr, const view::CardStyle& style = {}) override {
        const std::string full = fullId(id);
        std::string text = "card " + full + " " + boxText(box);
        if (title) text += " " + quote(title);
        if (style.subtitle) text += " sub=" + quote(style.subtitle);
        line(text);
        remember(full, box);
        const float title_height = title ? fakeLineHeight(view::Font::Title) + 8.f : 0.f;
        view::Box inner = box.inset(16.f, 12.f);
        inner.y += title_height;
        inner.h = (std::max)(0.f, inner.h - title_height);
        return inner;
    }
    bool beginScroll(const char* id, view::Box box, const view::ScrollOptions& /*options*/ = {}) override {
        const std::string full = fullId(id);
        const float scroll = scroll_[full];
        line("scroll " + full + " " + boxText(box) + (scroll != 0.f ? " y=" + num(scroll) : std::string()));
        pushContainer("scroll", id, full, box, box, true);
        return true;
    }
    void endScroll() override { popContainer("scroll"); }
    float scrollY() const override {
        const Container* c = scrollContainer();
        if (!c) return 0.f;
        const auto it = scroll_.find(c->full_id);
        return it == scroll_.end() ? 0.f : it->second;
    }
    void setScrollY(float y) override {
        const Container* c = scrollContainer();
        if (c) scroll_[c->full_id] = (std::max)(0.f, y);
    }
    float scrollMaxY() const override {
        const Container* c = scrollContainer();
        if (!c) return 0.f;
        const auto it = scroll_max_.find(c->full_id);
        return it == scroll_max_.end() ? 0.f : it->second;
    }
    void setContentHeight(float height) override {
        Container& c = containers_.back();
        c.content_bottom = (std::max)(c.content_bottom, c.content_top + height);
    }
    void openPopup(const char* id) override { open_popups_.insert(fullId(id)); }
    bool beginPopup(const char* id) override {
        const std::string full = fullId(id);
        if (!open_popups_.count(full)) return false;
        line("popup " + full);
        popup_stack_.push_back(full);
        const view::Box box{containers_.back().cursor.x, containers_.back().cursor.y, 240.f, 320.f};
        pushContainer("popup", id, full, box, box, false);
        return true;
    }
    void endPopup() override {
        popContainer("popup");
        if (!popup_stack_.empty()) popup_stack_.pop_back();
    }
    void closePopup() override {
        if (!popup_stack_.empty()) open_popups_.erase(popup_stack_.back());
    }
    bool beginModal(const char* id, const char* title, const view::ModalOptions& options = {}) override {
        const std::string full = fullId(id);
        if (!open_popups_.count(full)) return false;
        const float w = options.width > 0.f ? options.width : 420.f;
        const float h = options.height > 0.f ? options.height : 240.f;
        const view::Box box{area_.cx() - w * 0.5f, area_.cy() - h * 0.5f, w, h};
        line("modal " + full + " " + boxText(box) + " " + quote(title));
        popup_stack_.push_back(full);
        pushContainer("modal", id, full, box, box.inset(metrics_.panel_padding_x, metrics_.panel_padding_y), false);
        return true;
    }
    view::ModalAction endModal() override {
        const std::string full = popup_stack_.empty() ? std::string() : popup_stack_.back();
        popContainer("modal");
        if (!popup_stack_.empty()) popup_stack_.pop_back();
        if (Action* action = take(ActionType::Modal, full)) return static_cast<view::ModalAction>(static_cast<int>(action->number));
        return view::ModalAction::None;
    }
    bool menuItem(const char* id, const char* label, const char* shortcut = nullptr, bool enabled = true) override {
        if (!enabled) beginDisabled(true);
        const float w = (std::max)(160.f, fakeTextWidth(label, view::Font::Body) + 2.f * metrics_.frame_padding_x);
        const view::Response response = widget("menuItem", id, label, w, metrics_.frame_height,
                                               shortcut ? " shortcut=" + quote(shortcut) : std::string());
        if (!enabled) endDisabled();
        return response.clicked;
    }
    float splitter(const char* id, view::Box box, view::Direction direction) override {
        place(box);
        const bool horizontal_move = direction == view::Direction::Left || direction == view::Direction::Right;
        const std::string full = fullId(id);
        widget("splitter", id, nullptr, box.w, box.h, horizontal_move ? " axis=x" : " axis=y");
        if (Action* action = takeValue(ActionType::SetFloat, full)) return action->number;
        return 0.f;
    }

    // ====== view::Ui: text ==========================================================================
    void text(const char* text_value) override { textLine("text", text_value, view::TextStyle{}); }
    void textStyled(const char* text_value, const view::TextStyle& style) override { textLine("text", text_value, style); }
    void textWrapped(const char* text_value, float width = 0.f) override {
        view::TextStyle style;
        style.wrap_width = width > 0.f ? width : available().x;
        textLine("textWrapped", text_value, style);
    }
    void textFit(const char* text_value, float max_width, const view::TextStyle& style = {}) override {
        if (!text_value) return;
        // Stejne zkraceni jako Canvas::textFit: po celych znacich UTF-8, tri tecky na konci.
        const std::string shown =
            view::fitText(text_value, max_width, [&](const char* candidate) { return fakeTextWidth(candidate, style.font); });
        textLine("textFit", shown.c_str(), style);
    }
    void eyebrow(const char* text_value) override {
        view::TextStyle style;
        style.paint = view::Ink::Label;
        style.font = view::Font::Label;
        textLine("eyebrow", text_value, style);
    }
    void hint(const char* text_value) override {
        view::TextStyle style;
        style.paint = view::Ink::Hint;
        style.font = view::Font::Small;
        textLine("hint", text_value, style);
    }
    void bullet(const char* text_value) override { textLine("bullet", text_value, view::TextStyle{}); }
    void separator() override { rule("separator", nullptr); }
    void separatorText(const char* text_value) override { rule("separatorText", text_value); }
    void hairline() override { rule("hairline", nullptr); }
    void tooltip(const char* text_value) override {
        line("tooltip " + quote(text_value) + (last_hovered_ ? " [shown]" : ""));
    }
    void brand(const char* text_value) override {
        view::TextStyle style;
        style.paint = view::Ink::Text;
        style.font = view::Font::Brand;
        textLine("brand", text_value, style);
    }

    // ====== view::Ui: tlacitka a volby ==============================================================
    view::Response button(const char* id, const char* label, const view::ButtonStyle& style = {}) override {
        const float w = style.width > 0.f ? style.width : fakeTextWidth(label, style.font) + 2.f * metrics_.frame_padding_x;
        const float h = style.height > 0.f ? style.height : metrics_.frame_height;
        std::string extra;
        if (style.primary) extra += " primary";
        if (style.ink != view::Ink::Fill) extra += std::string(" ink=") + inkName(style.ink);
        return widget("button", id, label, w, h, extra);
    }
    view::Response smallButton(const char* id, const char* label) override {
        return widget("smallButton", id, label, fakeTextWidth(label, view::Font::Small) + 8.f, 18.f, {});
    }
    view::Response arrowButton(const char* id, view::Direction direction) override {
        return widget("arrowButton", id, nullptr, metrics_.frame_height, metrics_.frame_height,
                      std::string(" dir=") + directionName(direction));
    }
    view::Response iconButton(const char* id, view::Icon icon, const view::ButtonStyle& style = {}) override {
        const float side = style.height > 0.f ? style.height : metrics_.frame_height;
        return widget("iconButton", id, nullptr, style.width > 0.f ? style.width : side, side,
                      " icon=" + std::to_string(static_cast<int>(icon)));
    }
    view::Response toggle(const char* id, const char* label, bool& value) override { return boolWidget("toggle", id, label, value); }
    view::Response checkbox(const char* id, const char* label, bool& value) override { return boolWidget("checkbox", id, label, value); }
    view::Response radio(const char* id, const char* label, int& value, int option) override {
        const bool before = value == option;
        const float w = fakeTextWidth(label, view::Font::Body) + metrics_.frame_height + 6.f;
        view::Response response = widget("radio", id, label, w, metrics_.frame_height, before ? " on" : " off");
        if (response.clicked && !before) {
            value = option;
            response.changed = true;
        }
        return response;
    }
    view::Response chipRow(const char* id, view::Box box, const char* const* items, int count, int& selected) override {
        place(box);
        return indexWidget("chipRow", id, items, count, selected, box.w, box.h);
    }
    view::Response chipRowMask(const char* id, view::Box box, const char* const* items, int count, uint32_t& mask) override {
        place(box);
        const std::string full = fullId(id);
        std::string extra = " mask=" + std::to_string(mask) + itemsText(items, count);
        view::Response response = widget("chipRowMask", id, nullptr, box.w, box.h, extra);
        if (Action* action = takeValue(ActionType::SetInt, full)) {
            const int bit = static_cast<int>(action->number);
            if (bit >= 0 && bit < count && bit < 32) {
                mask ^= (1u << bit);
                response.changed = true;
            }
        }
        return response;
    }
    view::Response tabBar(const char* id, const char* const* labels, int count, int& selected) override {
        return indexWidget("tabBar", id, labels, count, selected, available().x, 32.f);
    }
    view::Response segmented(const char* id, const char* const* labels, int count, int& selected) override {
        float w = 0.f;
        for (int i = 0; i < count; ++i) w += fakeTextWidth(labels[i], view::Font::Body) + 2.f * metrics_.frame_padding_x;
        return indexWidget("segmented", id, labels, count, selected, w, metrics_.frame_height);
    }
    view::Response stepTabs(const char* id, const view::StepTab* steps, int count, int& selected) override {
        const std::string full = fullId(id);
        std::string extra = " selected=" + std::to_string(selected) + " [";
        for (int i = 0; i < count; ++i) {
            if (i) extra += ", ";
            extra += quote(steps[i].label) + ":" + stepStateName(steps[i].state);
        }
        extra += "]";
        view::Response response = widget("stepTabs", id, nullptr, available().x, 36.f, extra);
        if (Action* action = takeValue(ActionType::SetInt, full)) {
            const int index = static_cast<int>(action->number);
            // Zablokovany krok nejde vybrat.
            if (index >= 0 && index < count && index != selected && steps[index].state != view::StepState::Blocked) {
                selected = index;
                response.changed = true;
            }
        }
        return response;
    }
    view::Response pager(const char* id, int& page, int page_count) override {
        const std::string full = fullId(id);
        view::Response response = widget("pager", id, nullptr, 120.f, metrics_.frame_height,
                                         " page=" + std::to_string(page) + "/" + std::to_string(page_count));
        if (Action* action = takeValue(ActionType::SetInt, full)) {
            const int wanted = (std::clamp)(static_cast<int>(action->number), 0, (std::max)(0, page_count - 1));
            if (wanted != page) {
                page = wanted;
                response.changed = true;
            }
        }
        return response;
    }

    // ====== view::Ui: hodnoty =======================================================================
    view::Response sliderFloat(const char* id, const char* label, float& value, const view::SliderSpec& spec) override {
        return floatWidget("sliderFloat", id, label, value, spec, false, {});
    }
    view::Response sliderInt(const char* id, const char* label, int& value, int min, int max, const char* /*format*/ = "%d") override {
        const std::string full = fullId(id);
        view::Response response = widget("sliderInt", id, label, valueWidth(), metrics_.frame_height,
                                         " value=" + std::to_string(value) + " range=" + std::to_string(min) + ".." + std::to_string(max));
        if (Action* action = takeValue(ActionType::SetInt, full)) {
            const int wanted = (std::clamp)(static_cast<int>(action->number), min, max);
            if (wanted != value) {
                value = wanted;
                response.changed = response.edited = true;
            }
        }
        return response;
    }
    view::Response paramSlider(const char* id, const char* label, float& value, const view::SliderSpec& spec,
                               const view::ParamSliderStyle& style = {}) override {
        return floatWidget("paramSlider", id, label, value, spec, true, style.changed_mark ? " changed" : "");
    }
    view::Response inputText(const char* id, std::string& value, const view::InputTextOptions& options = {}) override {
        return textWidget("inputText", id, value, valueWidth(), metrics_.frame_height, options);
    }
    view::Response inputTextMultiline(const char* id, std::string& value, view::Box box,
                                      const view::InputTextOptions& options = {}) override {
        place(box);
        return textWidget("inputTextMultiline", id, value, box.w, box.h, options);
    }
    view::Response inputInt(const char* id, const char* label, int& value, int /*step*/ = 1) override {
        const std::string full = fullId(id);
        view::Response response = widget("inputInt", id, label, valueWidth(), metrics_.frame_height, " value=" + std::to_string(value));
        if (Action* action = takeValue(ActionType::SetInt, full)) {
            const int wanted = static_cast<int>(action->number);
            if (wanted != value) {
                value = wanted;
                response.changed = response.edited = true;
            }
        }
        return response;
    }
    view::Response inputFloat(const char* id, const char* label, float& value, float /*step*/ = 0.f,
                              const char* /*format*/ = "%.3f") override {
        const std::string full = fullId(id);
        view::Response response = widget("inputFloat", id, label, valueWidth(), metrics_.frame_height, " value=" + num(value));
        if (Action* action = takeValue(ActionType::SetFloat, full)) {
            if (action->number != value) {
                value = action->number;
                response.changed = response.edited = true;
            }
        }
        return response;
    }
    view::Response combo(const char* id, const char* label, int& index, const char* const* items, int count) override {
        const std::string full = fullId(id);
        std::string extra = " index=" + std::to_string(index);
        if (index >= 0 && index < count) extra += " " + quote(items[index]);
        extra += " of " + std::to_string(count);
        view::Response response = widget("combo", id, label, valueWidth(), metrics_.frame_height, extra);
        if (Action* action = takeValue(ActionType::SetInt, full)) {
            const int wanted = static_cast<int>(action->number);
            if (wanted >= 0 && wanted < count && wanted != index) {
                index = wanted;
                response.changed = response.edited = true;
            }
        }
        return response;
    }
    void progressBar(float fraction, const char* overlay = nullptr, float width = 0.f) override {
        const view::Box box = takeBox(width > 0.f ? width : valueWidth(), 14.f);
        std::string text = "progressBar " + boxText(box);
        text += fraction < 0.f ? " indeterminate" : " " + num(fraction);
        if (overlay) text += " " + quote(overlay);
        line(text);
    }
    void lamp(const char* label, float intensity, view::Paint paint = view::Ink::Aqua) override {
        const view::Box box = takeBox(fakeTextWidth(label, view::Font::Label) + 18.f, 16.f);
        line("lamp " + boxText(box) + " " + quote(label) + " " + num(intensity) + " " + paintText(paint));
    }
    void meter(view::Box box, float value, view::Paint paint = view::Ink::Fill) override {
        place(box);
        const view::Box taken = takeBox(box.w, box.h);
        line("meter " + boxText(taken) + " " + num(value) + " " + paintText(paint));
    }
    view::Response valueField(const char* id, const char* text_value, bool selected = false, float width = 0.f) override {
        const float w = width > 0.f ? width : fakeTextWidth(text_value, view::Font::Body) + 2.f * metrics_.frame_padding_x;
        return widget("valueField", id, text_value, w, metrics_.frame_height, selected ? " selected" : "");
    }

    // ====== view::Ui: seznamy a tabulky ==============================================================
    bool beginTable(const char* id, int columns, const view::TableOptions& /*options*/ = {}, view::Box box = {}) override {
        const std::string full = fullId(id);
        view::Box table_box = box;
        if (box.empty()) {
            const view::Vec pos = cursorPos();
            table_box = {pos.x, pos.y, available().x, 0.f};
        }
        line("table " + full + " " + boxText(table_box) + " columns=" + std::to_string(columns));
        pushContainer("table", id, full, table_box, table_box, false);
        Container& c = containers_.back();
        c.table_columns = columns;
        c.table_explicit_box = !box.empty();
        c.table_row_y = table_box.y;
        c.table_row_bottom = table_box.y;
        c.table_col = -1;
        return true;
    }
    void tableColumn(const char* label, const view::TableColumn& column = {}) override {
        Container& c = containers_.back();
        c.table_labels.push_back(label ? label : "");
        c.table_specs.push_back(column);
    }
    void tableHeader() override {
        Container& c = containers_.back();
        resolveColumns(c);
        std::string text = "header";
        for (size_t i = 0; i < c.table_labels.size(); ++i) {
            text += " " + quote(c.table_labels[i].c_str()) + ":" + num(i < c.table_widths.size() ? c.table_widths[i] : 0.f);
        }
        line(text);
        c.table_row_bottom = c.table_row_y + metrics_.frame_height;
    }
    void tableNextRow() override {
        Container& c = containers_.back();
        resolveColumns(c);
        commitCell(c);
        c.table_row_y = c.table_row_bottom;
        c.table_col = -1;
        line("row");
    }
    bool tableNextColumn() override {
        Container& c = containers_.back();
        resolveColumns(c);
        commitCell(c);
        c.table_col += 1;
        if (c.table_col >= c.table_columns) {
            c.table_row_y = c.table_row_bottom;
            c.table_col = 0;
            line("row");
        }
        float x = c.box.x;
        for (int i = 0; i < c.table_col; ++i) x += c.table_widths[static_cast<size_t>(i)];
        c.content.x = x;
        c.content.w = c.table_widths[static_cast<size_t>(c.table_col)];
        c.cursor = {x, c.table_row_y};
        c.row_y = c.table_row_y;
        c.row_bottom = c.table_row_y;
        c.last_right = x;
        c.same_line = false;
        return true;
    }
    void endTable() override {
        Container& c = containers_.back();
        commitCell(c);
        const view::Box box = c.box;
        const float bottom = c.table_row_bottom;
        const bool explicit_box = c.table_explicit_box;
        popContainer("table");
        if (!explicit_box) {
            // Tabulka v toku: zabere v rodici misto podle sve vysky (tok rodice stal na jejim zacatku).
            takeBox(box.w, bottom - box.y);
        }
    }
    view::Response selectable(const char* id, const char* label, bool selected,
                              const view::SelectableOptions& options = {}) override {
        const float h = options.height > 0.f ? options.height : fakeLineHeight(view::Font::Body);
        const float w = options.span_columns ? spanWidth() : (std::max)(fakeTextWidth(label, view::Font::Body), available().x);
        if (options.disabled) beginDisabled(true);
        const view::Response response = widget("selectable", id, label, w, h, selected ? " selected" : "");
        if (options.disabled) endDisabled();
        return response;
    }
    view::Response itemRow(const char* id, const view::ItemRow& row) override {
        std::string extra;
        if (row.subtitle) extra += " sub=" + quote(row.subtitle);
        if (row.badge) extra += " badge=" + quote(row.badge);
        if (row.selected) extra += " selected";
        if (row.preview.valid()) extra += " preview=#" + std::to_string(row.preview.value);
        if (row.disabled && row.disabled_reason) extra += " reason=" + quote(row.disabled_reason);
        if (row.disabled) beginDisabled(true);
        const view::Response response = widget("itemRow", id, row.title, available().x, row.subtitle ? 44.f : 28.f, extra);
        if (row.disabled) endDisabled();
        return response;
    }
    view::ListRange listClip(int count, float row_height) override {
        Container& c = containers_.back();
        const view::Vec pos = cursorPos();
        view::ListRange range;
        if (count <= 0 || row_height <= 0.f) return range;
        const float top = c.box.y;
        const float bottom = c.box.bottom();
        range.first = (std::clamp)(static_cast<int>(std::floor((top - pos.y) / row_height)), 0, count);
        range.last = (std::clamp)(static_cast<int>(std::ceil((bottom - pos.y) / row_height)), range.first, count);
        line("listClip count=" + std::to_string(count) + " rowHeight=" + num(row_height) + " visible=" +
             std::to_string(range.first) + ".." + std::to_string(range.last));
        c.content_bottom = (std::max)(c.content_bottom, pos.y + static_cast<float>(count) * row_height);
        c.cursor = {c.content.x + c.indent, pos.y + static_cast<float>(range.first) * row_height};
        c.same_line = false;
        c.list_row_height = row_height;
        return range;
    }
    void logView(const char* id, const view::LogLine* log_lines, int count, view::Box box) override {
        const std::string full = fullId(id);
        line("logView " + full + " " + boxText(box) + " lines=" + std::to_string(count));
        remember(full, box);
        // Do prepisu jdou jen posledni tri radky - cely log by prepis zahltil.
        for (int i = (std::max)(0, count - 3); i < count; ++i) {
            line(std::string("  ") + inkName(log_lines[i].ink) + " " + quote(log_lines[i].text));
        }
    }

    // ====== view::Ui: platno, ukazatel, grafy ==========================================================
    view::Canvas& canvas(const char* id, view::Box box) override {
        const std::string full = fullId(id);
        line("canvas " + full + " " + boxText(box));
        remember(full, box);
        return prepareCanvas(full, box);
    }
    view::Canvas& backgroundCanvas() override {
        line("backgroundCanvas");
        return prepareCanvas("#background", area_);
    }
    view::Pointer pointer(const char* id, view::Box box, float /*drag_threshold*/ = -1.f) override {
        const std::string full = fullId(id);
        line("pointer " + full + " " + boxText(box) + stateSuffix());
        remember(full, box);
        Action* action = take(ActionType::Pointer, full);
        if (!action) return {};
        if (blocked()) { ++blocked_; return {}; }
        view::Pointer pointer = action->pointer;
        if (action->center) pointer.pos = box.center();
        return pointer;
    }
    void sparkline(view::Box box, const float* values, int count, int start, float lo, float hi,
                   view::Paint line_paint = view::Ink::Sage, view::Paint /*fill_paint*/ = view::Ink::Apricot) override {
        (void)values;
        line("sparkline " + boxText(box) + " n=" + std::to_string(count) + " start=" + std::to_string(start) + " range=" + num(lo) +
             ".." + num(hi) + " " + paintText(line_paint));
    }

    // ====== view::Ui: obrazky ===========================================================================
    void image(view::ImageId image_id, view::Box box, view::ImageFit fit = view::ImageFit::Contain) override {
        place(box);
        const view::Box taken = takeBox(box.w, box.h);
        const char* fit_name = fit == view::ImageFit::Contain ? "contain" : fit == view::ImageFit::Cover ? "cover" : "stretch";
        line("image #" + std::to_string(image_id.value) + " " + boxText(taken) + " " + fit_name);
    }
    view::Response imageButton(const char* id, view::ImageId image_id, view::Box box, bool selected = false) override {
        place(box);
        return widget("imageButton", id, nullptr, box.w, box.h,
                      " #" + std::to_string(image_id.value) + (selected ? " selected" : ""));
    }

    // ====== view::Ui: hotove celky =======================================================================
    view::Response prefsSwitch(const char* id, view::PrefsChoice& choice) override {
        // Dva vybery pod spolecnym id: "<id>/language" a "<id>/theme".
        pushId(id);
        view::Response response = indexWidget("prefsLanguage", "language", choice.languages, choice.language_count, choice.language,
                                              90.f, metrics_.frame_height);
        sameLine();
        const view::Response theme = indexWidget("prefsTheme", "theme", choice.themes, choice.theme_count, choice.theme, 90.f,
                                                 metrics_.frame_height);
        popId();
        response.changed = response.changed || theme.changed;
        return response;
    }
    view::FolderBrowserEvent folderBrowser(const char* id, view::FolderBrowserState& state, view::Box box,
                                           const view::FolderDescribeFn& describe = {}) override {
        const std::string full = fullId(id);
        line("folderBrowser " + full + " " + boxText(box) + " dir=" + quote(state.directory.c_str()));
        remember(full, box);
        view::FolderBrowserEvent event;
        if (Action* action = take(ActionType::ChooseFolder, full)) {
            // Zakazanou polozku nejde potvrdit - stejne jako ve skutecnem okne.
            const view::FolderItemInfo info = describe ? describe(action->text) : view::FolderItemInfo{};
            if (info.disabled) {
                ++blocked_;
            } else {
                state.selected = action->text;
                event.chosen = true;
                event.path = action->text;
            }
        }
        if (Action* action = take(ActionType::Click, full + "/cancel")) {
            (void)action;
            event.cancelled = true;
        }
        return event;
    }
    void statusBar(const char* text_value, view::StatusKind kind = view::StatusKind::Info) override {
        static const char* const kNames[] = {"info", "ok", "warn", "error", "busy"};
        // Jako okno: respektuje place() (jinak radek v toku).
        const view::Box box = takeBox(fakeTextWidth(text_value, view::Font::Small) + 16.f, metrics_.frame_height);
        line(std::string("statusBar ") + kNames[static_cast<int>(kind)] + " " + quote(text_value) + " " + boxText(box));
    }

private:
    enum class ActionType { Click, RightClick, DoubleClick, Hover, SetFloat, SetInt, SetText, Pointer, Modal, ChooseFolder };

    struct Action {
        ActionType    type = ActionType::Click;
        std::string   id;
        float         number = 0.f;
        std::string   text;
        view::Pointer pointer;
        bool          center = false;
        bool          used = false;
    };

    struct Group {
        bool   any = false;
        float  x0 = 0.f, y0 = 0.f, x1 = 0.f, y1 = 0.f;
        size_t id_depth = 0;
    };

    // Kontejner s vlastnim tokem (koren okna, panel, rolovaci oblast, popup, modal, tabulka).
    struct Container {
        std::string kind;
        std::string full_id;
        view::Box   box;                 // vnejsi obdelnik
        view::Box   content;             // kam jde tok (po odecteni okraju)
        view::Vec   cursor;              // kam pujde dalsi widget na novem radku
        float       indent = 0.f;
        float       row_y = 0.f;         // horni hrana aktualniho radku
        float       row_bottom = 0.f;    // spodni hrana aktualniho radku
        float       last_right = 0.f;    // prava hrana posledniho widgetu (pro sameLine)
        bool        same_line = false;
        float       same_gap = 0.f;
        bool        cursor_set = false;
        float       content_top = 0.f;
        float       content_bottom = 0.f;
        bool        scrolls = false;
        bool        pushed_id = false;
        float       list_row_height = 0.f;
        bool        auto_height = false;
        float       auto_pad = 0.f;
        // tabulka
        int         table_columns = 0;
        int         table_col = -1;
        bool        table_explicit_box = false;
        float       table_row_y = 0.f;
        float       table_row_bottom = 0.f;
        std::vector<std::string>       table_labels;
        std::vector<view::TableColumn> table_specs;
        std::vector<float>             table_widths;
    };

    static const char* actionName(ActionType type) {
        switch (type) {
            case ActionType::Click:        return "click";
            case ActionType::RightClick:   return "rightClick";
            case ActionType::DoubleClick:  return "doubleClick";
            case ActionType::Hover:        return "hover";
            case ActionType::SetFloat:     return "setFloat";
            case ActionType::SetInt:       return "setInt";
            case ActionType::SetText:      return "setText";
            case ActionType::Pointer:      return "pointer";
            case ActionType::Modal:        return "modal";
            case ActionType::ChooseFolder: return "chooseFolder";
        }
        return "?";
    }
    static const char* directionName(view::Direction direction) {
        switch (direction) {
            case view::Direction::Left:  return "left";
            case view::Direction::Right: return "right";
            case view::Direction::Up:    return "up";
            case view::Direction::Down:  return "down";
        }
        return "?";
    }
    static const char* stepStateName(view::StepState state) {
        switch (state) {
            case view::StepState::Idle:    return "idle";
            case view::StepState::Ready:   return "ready";
            case view::StepState::Running: return "running";
            case view::StepState::Done:    return "done";
            case view::StepState::Blocked: return "blocked";
            case view::StepState::Failed:  return "failed";
        }
        return "?";
    }
    static std::string itemsText(const char* const* items, int count) {
        std::string text = " [";
        for (int i = 0; i < count; ++i) {
            if (i) text += ", ";
            text += quote(items ? items[i] : nullptr);
        }
        return text + "]";
    }
    // true = `full` je `wanted`, nebo konci na "/wanted".
    static bool matches(const std::string& full, const std::string& wanted) {
        if (full == wanted) return true;
        if (wanted.empty() || full.size() <= wanted.size()) return false;
        const size_t start = full.size() - wanted.size();
        return full.compare(start, wanted.size(), wanted) == 0 && full[start - 1] == '/';
    }

    Action& queue(ActionType type, const std::string& id) {
        Action action;
        action.type = type;
        action.id = id;
        queued_.push_back(action);
        return queued_.back();
    }
    // Najde nepouzity skript daneho druhu pro widget `full`, oznaci ho jako pouzity a vrati.
    Action* take(ActionType type, const std::string& full) {
        for (Action& action : active_) {
            if (action.used || action.type != type || !matches(full, action.id)) continue;
            action.used = true;
            return &action;
        }
        return nullptr;
    }

    std::string fullId(const char* id) const {
        std::string full;
        for (const std::string& part : id_stack_) {
            full += part;
            full += '/';
        }
        full += id ? id : "";
        return full;
    }
    bool blocked() const {
        if (disabled_depth_ > 0) return true;
        for (const hooks::LockInfo& lock : locks_) {
            if (lock.locked) return true;
        }
        return false;
    }
    std::string stateSuffix() const {
        std::string text;
        if (disabled_depth_ > 0) text += " [disabled]";
        for (const hooks::LockInfo& lock : locks_) {
            if (lock.locked) {
                text += " [locked by " + quote(lock.job_label.c_str()) + "]";
                break;
            }
        }
        return text;
    }
    void line(const std::string& text) {
        // Odsazeni podle hloubky kontejneru (koren = 0).
        lines_.push_back(std::string((containers_.empty() ? 0 : containers_.size() - 1) * 2, ' ') + text);
    }
    void remember(const std::string& full, view::Box box) { boxes_.emplace_back(full, box); }
    const view::Box* findBox(const std::string& id) const {
        for (const auto& entry : boxes_) {
            if (matches(entry.first, id)) return &entry.second;
        }
        return nullptr;
    }
    static void grow(Group& group, view::Box box) {
        if (!group.any) {
            group.any = true;
            group.x0 = box.x; group.y0 = box.y; group.x1 = box.right(); group.y1 = box.bottom();
            return;
        }
        group.x0 = (std::min)(group.x0, box.x);
        group.y0 = (std::min)(group.y0, box.y);
        group.x1 = (std::max)(group.x1, box.right());
        group.y1 = (std::max)(group.y1, box.bottom());
    }
    float valueWidth() const { return next_width_ > 0.f ? next_width_ : (std::min)(240.f, (std::max)(40.f, available().x)); }
    float spanWidth() const {
        const Container& c = containers_.back();
        return c.table_columns > 0 ? c.box.right() - cursorPos().x : available().x;
    }

    // Vyhradi obdelnik pro dalsi widget: presne misto (place), nebo dalsi misto v toku.
    view::Box takeBox(float w, float h) {
        Container& c = containers_.back();
        view::Box box;
        if (has_place_) {
            box = place_;
            has_place_ = false;
            next_width_ = 0.f;
        } else {
            if (next_width_ > 0.f) {
                w = next_width_;
                next_width_ = 0.f;
            }
            if (c.same_line) {
                box = {c.last_right + c.same_gap, c.row_y, w, h};
                c.same_line = false;
            } else {
                box = {c.cursor.x, c.cursor.y, w, h};
                c.row_y = box.y;
                c.row_bottom = box.y;
            }
            c.last_right = box.right();
            c.row_bottom = (std::max)(c.row_bottom, box.bottom());
            c.cursor = {c.content.x + c.indent, c.row_bottom + metrics_.item_spacing_y};
            c.cursor_set = false;
            c.content_bottom = (std::max)(c.content_bottom, box.bottom());
        }
        align_text_ = false;
        last_box_ = box;
        last_hovered_ = false;
        if (!groups_.empty()) grow(groups_.back(), box);
        return box;
    }

    // Spolecna cast vsech interaktivnich widgetu: misto, radek prepisu a odpoved na skript.
    view::Response widget(const char* kind, const char* id, const char* label, float w, float h, const std::string& extra) {
        const std::string full = fullId(id);
        view::Response response;
        response.box = takeBox(w, h);
        std::string text = std::string(kind) + " " + full + " " + boxText(response.box);
        if (label) text += " " + quote(label);
        text += extra;
        if (focus_next_) {
            text += " [focus]";
            focus_next_ = false;
        }
        text += stateSuffix();
        line(text);
        remember(full, response.box);

        const bool is_blocked = blocked();
        if (take(ActionType::Hover, full)) response.hovered = true;
        if (take(ActionType::Click, full)) {
            response.hovered = true;
            if (is_blocked) ++blocked_;
            else response.clicked = response.activated = response.deactivated = true;
        }
        if (take(ActionType::DoubleClick, full)) {
            response.hovered = true;
            if (is_blocked) ++blocked_;
            else response.clicked = response.double_clicked = true;
        }
        if (take(ActionType::RightClick, full)) {
            response.hovered = true;
            if (is_blocked) ++blocked_;
            else response.secondary_clicked = true;
        }
        last_hovered_ = response.hovered;
        return response;
    }
    // Vrati skript hodnoty pro widget; u zakazaneho widgetu ho spotrebuje a zapocita jako blokovany.
    Action* takeValue(ActionType type, const std::string& full) {
        Action* action = take(type, full);
        if (action && blocked()) {
            ++blocked_;
            return nullptr;
        }
        return action;
    }
    view::Response boolWidget(const char* kind, const char* id, const char* label, bool& value) {
        const float w = fakeTextWidth(label, view::Font::Body) + metrics_.frame_height + 6.f;
        view::Response response = widget(kind, id, label, w, metrics_.frame_height, value ? " on" : " off");
        if (response.clicked) {
            value = !value;
            response.changed = true;
        }
        return response;
    }
    view::Response indexWidget(const char* kind, const char* id, const char* const* items, int count, int& selected, float w, float h) {
        const std::string full = fullId(id);
        view::Response response = widget(kind, id, nullptr, w, h, " selected=" + std::to_string(selected) + itemsText(items, count));
        if (Action* action = takeValue(ActionType::SetInt, full)) {
            const int wanted = static_cast<int>(action->number);
            if (wanted >= 0 && wanted < count && wanted != selected) {
                selected = wanted;
                response.changed = true;
            }
        }
        return response;
    }
    view::Response floatWidget(const char* kind, const char* id, const char* label, float& value, const view::SliderSpec& spec,
                               bool param, const std::string& extra) {
        const std::string full = fullId(id);
        std::string text = " value=" + num(value) + " range=" + num(spec.min) + ".." + num(spec.max);
        if (param) text += " def=" + num(spec.def);
        if (spec.logarithmic) text += " log";
        view::Response response = widget(kind, id, label, valueWidth(), metrics_.frame_height, text + extra);
        if (Action* action = takeValue(ActionType::SetFloat, full)) {
            const float wanted = (std::clamp)(action->number, spec.min, spec.max);
            if (wanted != value) {
                value = wanted;
                response.changed = response.edited = true;
            }
        }
        // Posuvnik parametru: dvojklik vraci vychozi hodnotu.
        if (param && response.double_clicked && value != spec.def) {
            value = spec.def;
            response.changed = response.edited = true;
        }
        return response;
    }
    view::Response textWidget(const char* kind, const char* id, std::string& value, float w, float h,
                              const view::InputTextOptions& options) {
        const std::string full = fullId(id);
        std::string extra = " value=" + quote(options.password ? "***" : value.c_str());
        if (options.hint) extra += " hint=" + quote(options.hint);
        if (options.read_only) extra += " readonly";
        view::Response response = widget(kind, id, nullptr, w, h, extra);
        if (Action* action = takeValue(ActionType::SetText, full)) {
            if (!options.read_only && action->text != value) {
                value = action->text;
                response.changed = response.edited = true;
            }
        }
        return response;
    }
    void textLine(const char* kind, const char* text_value, const view::TextStyle& style) {
        if (!text_value) return;
        float w = fakeTextWidth(text_value, style.font);
        float h = fakeLineHeight(style.font);
        if (style.wrap_width > 0.f && w > style.wrap_width) {
            // Zalomeni: pocet radku podle pevne sirky znaku.
            const int rows = static_cast<int>(std::ceil(w / style.wrap_width));
            h *= static_cast<float>(rows);
            w = style.wrap_width;
        }
        const bool aligned = align_text_;
        view::Box box = takeBox(w, aligned ? (std::max)(h, metrics_.frame_height) : h);
        std::string text = std::string(kind) + " " + boxText(box) + " " + quote(text_value);
        // Vychozi vzhled (TextDim, Body) se do prepisu nepise - prepis zustane kratky. Druhy textu s
        // pevnym vzhledem (eyebrow, hint, brand, bullet) ho nepisi nikdy: rika ho uz jejich jmeno.
        const view::TextStyle plain;
        const bool styled_kind = std::string(kind).rfind("text", 0) == 0;
        if (!styled_kind) {
            line(text);
            if (take(ActionType::Hover, std::string("text:") + text_value)) last_hovered_ = true;
            return;
        }
        const bool default_paint = !style.paint.from_data && style.paint.ink == plain.paint.ink && style.paint.alpha == 1.f;
        if (!default_paint) text += " " + paintText(style.paint);
        if (style.font.role != plain.font.role || style.font.scale != 1.f || style.font.size_px > 0.f ||
            style.font.weight != view::FontWeight::Regular) {
            text += " " + fontText(style.font);
        }
        if (style.align == view::Align::Center) text += " center";
        if (style.align == view::Align::Right) text += " right";
        line(text);
        // Skript hover("text:<obsah>") umi najet mysi i na text (tooltip nad textem).
        if (take(ActionType::Hover, std::string("text:") + text_value)) last_hovered_ = true;
    }
    void rule(const char* kind, const char* text_value) {
        const Container& c = containers_.back();
        const view::Box box = takeBox((std::max)(0.f, c.content.right() - c.cursor.x), text_value ? 18.f : 1.f);
        line(std::string(kind) + " " + boxText(box) + (text_value ? " " + quote(text_value) : std::string()));
    }

    void pushContainer(const char* kind, const char* id, const std::string& full, view::Box box, view::Box content, bool scrolls) {
        remember(full, box);
        Container c;
        c.kind = kind;
        c.full_id = full;
        c.box = box;
        c.content = content;
        c.scrolls = scrolls;
        const float scroll = scrolls ? scroll_[full] : 0.f;
        c.cursor = {content.x, content.y - scroll};
        c.row_y = c.cursor.y;
        c.row_bottom = c.cursor.y;
        c.last_right = content.x;
        c.content_top = c.cursor.y;
        c.content_bottom = c.cursor.y;
        c.pushed_id = true;
        containers_.push_back(c);
        id_stack_.push_back(id ? id : "");
    }
    void popContainer(const char* kind) {
        if (containers_.size() <= 1 || containers_.back().kind != kind) {
            // Chyba stranky (end bez begin): zapise se do prepisu, aby ji golden test ukazal.
            lines_.push_back(std::string("!! unbalanced end of ") + kind);
            return;
        }
        const Container& c = containers_.back();
        if (c.scrolls) scroll_max_[c.full_id] = (std::max)(0.f, (c.content_bottom - c.content_top) - c.box.h);
        if (c.pushed_id && !id_stack_.empty()) id_stack_.pop_back();
        containers_.pop_back();
    }
    const Container* scrollContainer() const {
        for (size_t i = containers_.size(); i-- > 0;) {
            if (containers_[i].scrolls) return &containers_[i];
        }
        return nullptr;
    }
    void resolveColumns(Container& c) {
        if (!c.table_widths.empty() || c.table_columns <= 0) return;
        c.table_widths.assign(static_cast<size_t>(c.table_columns), 0.f);
        float fixed = 0.f;
        float weight = 0.f;
        for (int i = 0; i < c.table_columns; ++i) {
            const view::TableColumn spec = static_cast<size_t>(i) < c.table_specs.size() ? c.table_specs[static_cast<size_t>(i)] : view::TableColumn{};
            if (spec.width > 0.f) fixed += spec.width;
            else weight += spec.weight > 0.f ? spec.weight : 1.f;
        }
        const float free_space = (std::max)(0.f, c.box.w - fixed);
        for (int i = 0; i < c.table_columns; ++i) {
            const view::TableColumn spec = static_cast<size_t>(i) < c.table_specs.size() ? c.table_specs[static_cast<size_t>(i)] : view::TableColumn{};
            const float w = spec.width > 0.f ? spec.width : (weight > 0.f ? free_space * (spec.weight > 0.f ? spec.weight : 1.f) / weight : 0.f);
            c.table_widths[static_cast<size_t>(i)] = w;
        }
    }
    // Zapocita vysku prave dokoncene bunky do vysky radku.
    void commitCell(Container& c) {
        if (c.table_col < 0) return;
        c.table_row_bottom = (std::max)(c.table_row_bottom, c.row_bottom);
    }
    ProbeCanvas& prepareCanvas(const std::string& full, view::Box box) {
        std::unique_ptr<ProbeCanvas>& slot = canvases_[full];
        if (!slot) slot = std::make_unique<ProbeCanvas>(box);
        slot->setArea(box);
        slot->setTime(frame_.time);
        slot->setSink(&lines_, std::string(containers_.size() * 2, ' '));
        // Skripty ukazatele "idPlatna/idOblasti" predame platnu (zakazane platno je nedostane).
        for (Action& action : active_) {
            if (action.used || action.type != ActionType::Pointer) continue;
            const size_t slash = action.id.rfind('/');
            if (slash == std::string::npos) continue;
            const std::string canvas_part = action.id.substr(0, slash);
            if (!matches(full, canvas_part)) continue;
            action.used = true;
            if (blocked()) { ++blocked_; continue; }
            const std::string area_id = action.id.substr(slash + 1);
            if (action.center) slot->tap(area_id);
            else slot->setPointer(area_id, action.pointer);
        }
        return *slot;
    }

    view::Box       area_;
    view::Metrics   metrics_;
    view::FrameInfo frame_;
    view::Input     input_;
    view::Input     next_input_;
    view::CursorShape cursor_shape_ = view::CursorShape::Arrow;

    std::vector<std::string> lines_;
    std::vector<Action>      queued_;
    std::vector<Action>      active_;
    std::vector<std::string> unused_;
    int                      blocked_ = 0;

    std::vector<Container>   containers_;
    std::vector<std::string> id_stack_;
    std::vector<Group>       groups_;
    std::vector<bool>        disabled_stack_;
    int                      disabled_depth_ = 0;
    std::vector<hooks::LockInfo> locks_;
    std::vector<std::string> popup_stack_;
    std::set<std::string>    open_popups_;
    std::map<std::string, float> scroll_;
    std::map<std::string, float> scroll_max_;
    std::map<std::string, std::unique_ptr<ProbeCanvas>> canvases_;
    std::vector<std::pair<std::string, view::Box>> boxes_;

    bool      has_place_ = false;
    view::Box place_;
    float     next_width_ = 0.f;
    bool      align_text_ = false;
    bool      focus_next_ = false;
    view::Box last_box_;
    bool      last_hovered_ = false;
};

}  // namespace ithaca::testkit
