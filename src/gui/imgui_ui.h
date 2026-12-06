// @component gui
// @purpose   Vnitrni deklarace implementace view::Ui nad ImGui (ImGuiUi).
// @depends   util, view
// @thread    gui
//
// Vnitrni hlavicka vrstvy gui. Rozsah milniku M6: funkce, ktere pouziva ukazkova stranka a zkusebni
// prepis M3b. Zbyle funkce kontraktu jsou prepsane, ale jen ohlasi "neimplementovano" (jednou do
// logu, v kazdem snimku zastupny text) - doplni je milnik M7. Seznam je v docs/api/gui.md.
#pragma once

#include "imgui_canvas.h"

#include <ithaca/util/i18n.h>
#include <ithaca/view/ui.h>

#include <list>
#include <memory>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace ithaca::gui {

class ImGuiUi final : public view::Ui {
public:
    // `shared` musi zit dele nez Ui. Vlakno: GUI. Chybu nehlasi.
    explicit ImGuiUi(UiShared& shared);

    // Zacatek snimku: vola se po ImGui::NewFrame. Naplni vstup a otevre korenove okno pres celou
    // plochu, do ktereho stranka kresli. Vlakno: GUI. Chybu nehlasi.
    void beginFrame(const view::FrameInfo& frame);
    // Konec snimku: uzavre platna a korenove okno (pred ImGui::Render). Vlakno: GUI. Chybu nehlasi.
    void endFrame();
    // Obdelnik prvku z NAPOSLEDY dokonceneho snimku podle uplneho id ("panel/table/3/go") nebo
    // jeho konce ("go", kdyz je jednoznacny). Vlakno: GUI. Chybu nehlasi (nenalezeno = nullopt).
    std::optional<view::Box> findBox(const std::string& id) const;

    // ---- prostredi ----
    view::Box area() const override;
    float scale() const override;
    const view::FrameInfo& frame() const override { return shared_.frame; }
    const view::Input& input() const override { return shared_.input; }
    view::Metrics metrics() const override;
    void setMouseCursor(view::CursorShape shape) override;
    const char* translate(const char* text) const override { return text ? util::i18n::tr(text) : text; }

    // ---- rozvrzeni ----
    void place(view::Box box) override;
    view::Vec cursorPos() const override;
    void setCursorPos(view::Vec pos) override;
    void sameLine(float gap) override;
    void sameLineAt(float offset) override;
    void newLine() override;
    void spacing(float height) override;
    void indent(float width) override;
    void unindent(float width) override;
    void setNextWidth(float width) override;
    view::Vec available() const override;
    float textWidth(const char* text, view::FontSpec font) const override;
    float lineHeight(view::FontSpec font) const override;
    void alignTextToFrame() override;
    void beginGroup() override;
    view::Box endGroup() override;
    void pushId(const char* id) override;
    void pushId(int index) override;
    void popId() override;
    void pushTextScope(const char* scope) override;
    void popTextScope() override;
    void focusNext() override;
    void beginDisabled(bool disabled) override;
    void endDisabled() override;
    void beginLocked(const hooks::LockInfo& lock) override;
    void endLocked() override;
    view::Box lastBox() const override { return last_box_; }
    bool lastHovered() const override { return last_hovered_; }

    // ---- kontejnery ----
    bool beginPanel(const char* id, view::Box box, const view::PanelStyle& style) override;
    void endPanel() override;
    view::Box card(const char* id, view::Box box, const char* title, const view::CardStyle& style) override;
    bool beginScroll(const char* id, view::Box box, const view::ScrollOptions& options) override;
    void endScroll() override;
    float scrollY() const override;
    void setScrollY(float y) override;
    float scrollMaxY() const override;
    void setContentHeight(float height) override;
    void openPopup(const char* id) override;
    bool beginPopup(const char* id) override;
    void endPopup() override;
    void closePopup() override;
    bool beginModal(const char* id, const char* title, const view::ModalOptions& options) override;
    view::ModalAction endModal() override;
    bool menuItem(const char* id, const char* label, const char* shortcut, bool enabled) override;
    float splitter(const char* id, view::Box box, view::Direction direction) override;

    // ---- text ----
    void text(const char* text) override;
    void textStyled(const char* text, const view::TextStyle& style) override;
    void textWrapped(const char* text, float width) override;
    void textFit(const char* text, float max_width, const view::TextStyle& style) override;
    void eyebrow(const char* text) override;
    void hint(const char* text) override;
    void bullet(const char* text) override;
    void separator() override;
    void separatorText(const char* text) override;
    void hairline() override;
    void tooltip(const char* text) override;
    void brand(const char* text) override;

    // ---- tlacitka a volby ----
    view::Response button(const char* id, const char* label, const view::ButtonStyle& style) override;
    view::Response smallButton(const char* id, const char* label) override;
    view::Response arrowButton(const char* id, view::Direction direction) override;
    view::Response iconButton(const char* id, view::Icon icon, const view::ButtonStyle& style) override;
    view::Response toggle(const char* id, const char* label, bool& value) override;
    view::Response checkbox(const char* id, const char* label, bool& value) override;
    view::Response radio(const char* id, const char* label, int& value, int option) override;
    view::Response chipRow(const char* id, view::Box box, const char* const* items, int count, int& selected) override;
    view::Response chipRowMask(const char* id, view::Box box, const char* const* items, int count, uint32_t& mask) override;
    view::Response tabBar(const char* id, const char* const* labels, int count, int& selected) override;
    view::Response segmented(const char* id, const char* const* labels, int count, int& selected) override;
    view::Response stepTabs(const char* id, const view::StepTab* steps, int count, int& selected) override;
    view::Response pager(const char* id, int& page, int page_count) override;

    // ---- hodnoty ----
    view::Response sliderFloat(const char* id, const char* label, float& value, const view::SliderSpec& spec) override;
    view::Response sliderInt(const char* id, const char* label, int& value, int min, int max, const char* format) override;
    view::Response paramSlider(const char* id, const char* label, float& value, const view::SliderSpec& spec,
                               const view::ParamSliderStyle& style) override;
    view::Response inputText(const char* id, std::string& value, const view::InputTextOptions& options) override;
    view::Response inputTextMultiline(const char* id, std::string& value, view::Box box, const view::InputTextOptions& options) override;
    view::Response inputInt(const char* id, const char* label, int& value, int step) override;
    view::Response inputFloat(const char* id, const char* label, float& value, float step, const char* format) override;
    view::Response combo(const char* id, const char* label, int& index, const char* const* items, int count) override;
    void progressBar(float fraction, const char* overlay, float width) override;
    void lamp(const char* label, float intensity, view::Paint paint) override;
    void meter(view::Box box, float value, view::Paint paint) override;
    view::Response valueField(const char* id, const char* text, bool selected, float width) override;

    // ---- seznamy a tabulky ----
    bool beginTable(const char* id, int columns, const view::TableOptions& options, view::Box box) override;
    void tableColumn(const char* label, const view::TableColumn& column) override;
    void tableHeader() override;
    void tableNextRow() override;
    bool tableNextColumn() override;
    void endTable() override;
    view::Response selectable(const char* id, const char* label, bool selected, const view::SelectableOptions& options) override;
    view::Response itemRow(const char* id, const view::ItemRow& row) override;
    view::ListRange listClip(int count, float row_height) override;
    void logView(const char* id, const view::LogLine* lines, int count, view::Box box) override;

    // ---- platno, ukazatel, grafy ----
    view::Canvas& canvas(const char* id, view::Box box) override;
    view::Canvas& backgroundCanvas() override;
    view::Pointer pointer(const char* id, view::Box box, float drag_threshold) override;
    void sparkline(view::Box box, const float* values, int count, int start, float lo, float hi, view::Paint line_paint,
                   view::Paint fill_paint) override;

    // ---- obrazky ----
    void image(view::ImageId image, view::Box box, view::ImageFit fit) override;
    void imageStyled(view::ImageId image, view::Box box, const view::ImageStyle& style) override;
    view::Response imageButton(const char* id, view::ImageId image, view::Box box, bool selected) override;

    // ---- hotove celky ----
    view::Response prefsSwitch(const char* id, view::PrefsChoice& choice) override;
    view::FolderBrowserEvent folderBrowser(const char* id, view::FolderBrowserState& state, view::Box box,
                                           const view::FolderDescribeFn& describe) override;
    void statusBar(const char* text, view::StatusKind kind) override;

private:
    // Spolecne jadro posuvniku (sliderFloat, sliderInt, paramSlider).
    struct SliderCore {
        float       min = 0.f;
        float       max = 1.f;
        const char* format = nullptr;             // nullptr = "%.2f" (cele cislo "%d")
        bool        logarithmic = false;
        bool        integer = false;              // hodnota se zaokrouhluje na cela cisla
        bool        has_default = false;          // dvojklik vraci `def`
        float       def = 0.f;
        view::Paint accent = view::Ink::Aqua;
        bool        changed_mark = false;
        float       track_height = 0.f;           // 0 = vyska ramecku
    };
    view::Response sliderCore(const char* id, const char* label, float& value, const SliderCore& core);
    // Rada chipu (chipRow i chipRowMask): prave jeden z `selected` / `mask` neni nullptr.
    view::Response chips(const char* id, view::Box box, const char* const* items, int count, int* selected, uint32_t* mask);
    // Nakresli obrazek do obdelniku podle stylu (bez zmeny "posledniho widgetu").
    void drawImage(view::ImageId image, view::Box box, const view::ImageStyle& style);
    // Vyska radku, na kterem tok pokracuje (po sameLine vyska predchoziho prvku), jinak vyska ramecku.
    float lineRowHeight() const;

    // Postavi widget na dalsi radek dlouheho seznamu (po listClip); vraci vysku radku, 0 mimo seznam.
    float nextListRow();

    // Pripravi polohu a sirku dalsiho widgetu (place / setNextWidth). Vraci velikost pro tlacitka.
    ImVec2 prepareItem();
    // Slozi Response z posledniho prvku ImGui a zapamatuje si jeho obdelnik.
    view::Response finishItem(bool clicked, bool changed);
    // Zapamatuje obdelnik kresleneho celku (text, karta, meric) jako "posledni widget".
    void rememberBox(view::Box box);
    // Vykresli prelozeny text v toku nebo v obdelniku z place().
    void drawText(const char* translated, const view::TextStyle& style);
    // Uzavre vrstvy vsech platen tohoto snimku.
    void finishCanvases();
    // Novy objekt platna pro tento snimek (odkazy na predchozi platna zustavaji platne).
    ImGuiCanvas& nextCanvas();

    // ---- uplna id prvku pro AppHost::lastBox (stejna cesta jako testkit::RecordingUi) ----
    // Nastavi id prave kresleneho widgetu a vlozi ho do zasobniku id ImGui (misto ImGui::PushID).
    void pushItemId(const char* id);
    // Uplne id: cesta z pushId a kontejneru + `id`.
    std::string pathOf(const char* id) const;
    // Zapamatuje obdelnik prvku s relativnim id v tomto snimku.
    void recordBox(const char* id, view::Box box);
    // Obdelnik posledniho prvku ImGui jako cast widgetu `id` ("<id>/<index>": zalozka, chip).
    void recordPart(const char* id, int index);
    // Kontejner (panel, rolovani, tabulka, popup, modal) prida / odebere uroven cesty.
    void pushPath(const char* id) { path_.emplace_back(id ? id : ""); }
    void popPath() { if (!path_.empty()) path_.pop_back(); }

    std::vector<std::string> path_;                 // cesta id (pushId a kontejnery)
    std::string              item_id_;              // id widgetu, jehoz obdelnik prijde v finishItem
    std::unordered_map<std::string, view::Box> boxes_;        // tento snimek
    std::unordered_map<std::string, view::Box> boxes_done_;   // naposledy dokonceny snimek
    UiShared&                shared_;
    std::optional<view::Box> placed_;
    float                    next_width_ = -1.f;
    bool                     align_text_ = false;
    view::Box                last_box_;
    bool                     last_hovered_ = false;
    std::vector<std::unique_ptr<ImGuiCanvas>> canvases_;
    size_t                   canvas_count_ = 0;
    ImGuiCanvas              background_canvas_;
    std::list<std::string>   scope_names_;
    std::vector<std::unique_ptr<util::i18n::Scope>> scopes_;
    std::vector<hooks::LockInfo> locks_;
    int                      table_frozen_rows_ = 0;
    std::vector<view::ModalOptions> modals_;      // volby prave otevrenych modalu (pro endModal)
    // Dlouhy seznam po listClip: kde zacina, vyska radku a kolikaty viditelny radek prijde.
    struct ListState {
        bool    active = false;
        ImGuiID window = 0;
        float   x = 0.f;
        float   y = 0.f;
        float   row_height = 0.f;
        int     next = 0;
    };
    ListState                list_;
    view::Box                popup_anchor_;               // widget, ktery naposledy otevrel popup
    int                      ended_modal_level_ = -1;     // uroven modalu ukonceneho v tomto snimku (closePopup po endModal)
    bool                     multiline_active_ = false;   // v tomto snimku se pise do viceradkoveho pole
};

}  // namespace ithaca::gui
