// @component view
// @purpose   Kontrakt ovladacich prvku (Ui): okamzity rezim, retezcova id, rozvrzeni, widgety, tabulky, platno, hotove celky.
// @depends   hooks
// @thread    gui
//
// Ui je JEDINA cesta, kterou stranka aplikace sklada ovladaci prvky. Aplikace nevola ImGui, SDL ani
// OpenGL; unikova cesta k nim zamerne neni. Chybi-li widget, zapise se pozadavek do orchestratoru
// (api-items, usek lib) a doplni se sem.
//
// Jak se s Ui pracuje (okamzity rezim):
//   * stranka dostane `Ui&` a KAZDY snimek popise, co ma byt videt;
//   * co uzivatel udelal, pozna z navratove hodnoty (Response), ne z dotazu na "posledni prvek";
//   * identita widgetu je retezec `id` (staly, anglicky, bez prekladu); popisek `label` je zvlast a
//     implementace ho prelozi (util/i18n.h). Stejne id smi byt na strance vickrat jen pod jinym
//     pushId() - uplne id je cesta "panel/skupina/id";
//   * rozmisteni: bud presny obdelnik z mrizky (place(box) pred widgetem), nebo tok shora dolu
//     (sameLine() da dalsi widget na stejny radek);
//   * begin*/end*: end* se vola JEN kdyz begin* vratil true (plati pro panel, rolovani, popup,
//     modal i tabulku);
//   * vsechny rozmery jsou v logickych bodech okna, osa y miri dolu.
//
// Tri implementace: nad ImGui (ithaca::gui, milniky M6-M7), zapisujici testkit::RecordingUi (testy
// bez okna) a headless nad ImGui bez okna.
#pragma once

#include <ithaca/hooks/jobs.h>
#include <ithaca/hooks/params.h>
#include <ithaca/hooks/service.h>
#include <ithaca/view/canvas.h>
#include <ithaca/view/format.h>
#include <ithaca/view/geometry.h>
#include <ithaca/view/input.h>
#include <ithaca/view/keyboard.h>
#include <ithaca/view/level_meter.h>
#include <ithaca/view/style.h>

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <functional>
#include <string>
#include <vector>

namespace ithaca::view {

// Co se s widgetem v tomto snimku stalo.
struct Response {
    bool clicked = false;             // leve tlacitko: stisk a pusteni na widgetu
    bool changed = false;             // hodnota se v tomto snimku zmenila
    bool hovered = false;             // mys je nad widgetem (i kdyz je zakazany)
    bool active = false;              // widget prave drzi mys nebo klavesnici
    bool activated = false;           // zacatek drzeni (stisk)
    bool deactivated = false;         // konec drzeni (pusteni)
    bool double_clicked = false;
    bool secondary_clicked = false;   // pravy klik na widget (napr. uceni CC na posuvniku)
    bool edited = false;              // uprava dokoncena A hodnota se zmenila (potvrzeni textu, pusteni posuvniku)
    Box  box;                         // kde widget lezi (drive GetItemRectMin/Max)

    // true = uzivatel na widget klikl nebo zmenil hodnotu: `if (ui.button(...)) { ... }`.
    // Vlakno: GUI. Chybu nehlasi.
    explicit operator bool() const { return clicked || changed; }
};

// Rozmery, ktere implementace pouziva pri toku (drive ImGui::GetStyle()).
struct Metrics {
    float item_spacing_x = 8.f;       // mezera mezi widgety na radku
    float item_spacing_y = 6.f;       // mezera mezi radky
    float frame_padding_x = 8.f;      // vnitrni okraj tlacitka a pole
    float frame_padding_y = 4.f;
    float panel_padding_x = 12.f;     // vnitrni okraj panelu
    float panel_padding_y = 10.f;
    float frame_height = 24.f;        // vyska tlacitka, pole, posuvniku
    float drag_threshold = 6.f;       // vychozi prah tahu
};

// Vzhled textu.
struct TextStyle {
    Paint    paint = Ink::TextDim;
    FontSpec font = Font::Body;
    Align    align = Align::Left;
    float    wrap_width = 0.f;        // > 0: zalamuj na tuto sirku
};

// Vzhled tlacitka: role barvy a velikost - bez pristupu ke stylu ImGui.
struct ButtonStyle {
    Ink      ink = Ink::Fill;         // barva plochy (Ink::Coral = varovna akce)
    bool     primary = false;         // zvyraznena hlavni akce
    float    width = 0.f;             // 0 = podle popisku
    float    height = 0.f;            // 0 = Metrics::frame_height
    FontSpec font = Font::Body;
    Icon     icon = Icon::None;       // ikona pred popiskem
};

// Vzhled panelu (drive priznaky ImGuiWindowFlags a PushStyleVar).
struct PanelStyle {
    bool  background = true;          // kreslit plochu panelu
    float background_alpha = 1.f;
    bool  border = false;
    float radius = 0.f;
    float padding = -1.f;             // vnitrni okraj; < 0 = podle Metrics
    bool  scroll_y = false;           // svisle rolovani obsahu
    bool  scrollbar = true;           // ukazat posuvnik rolovani
    bool  accepts_input = true;       // false = panel jen kresli, mys propousti dal
    bool  focus_on_appear = false;    // pri prvnim zobrazeni prevzit fokus
    bool  auto_height = false;        // vyska podle obsahu (box.h se nepouzije); vysledny obdelnik
                                      // vrati lastBox() po endPanel() - karta kolem obsahu v toku
};

// Vzhled karty (ramecek s nadpisem; neni to kontejner).
struct CardStyle {
    const char* subtitle = nullptr;   // maly text vedle nadpisu
    int         dot = 0;              // barevna tecka u nadpisu: 0 = zadna, 1.. = poradi akcentu motivu
};

// Volby rolovaci oblasti.
struct ScrollOptions {
    bool scrollbar = true;            // false = stranka si posuvnik kresli sama (scrollY / setScrollY)
    bool wheel = true;                // rolovat koleckem
    bool background = false;
};

// Volby modalniho dialogu uvnitr okna.
struct ModalOptions {
    float width = 0.f;                // 0 = podle obsahu
    float height = 0.f;
    bool  dim_background = true;      // ztmavit okno pod dialogem
    bool  cancel_on_escape = true;
    bool  confirm_on_enter = true;
    bool  cancel_on_click_outside = false;
};

// Co uzivatel v modalnim dialogu udelal klavesnici nebo klikem mimo.
enum class ModalAction : uint8_t { None, Confirm, Cancel };

// Rozsah a chovani posuvniku.
struct SliderSpec {
    float       min = 0.f;
    float       max = 1.f;
    float       def = 0.f;            // vychozi hodnota (dvojklik u paramSlider)
    const char* format = "%.2f";
    bool        logarithmic = false;
};

// Vzhled posuvniku parametru.
struct ParamSliderStyle {
    float track_height = 0.f;         // 0 = vychozi
    Paint accent = Ink::Aqua;         // barva vyplnene casti
    bool  changed_mark = false;       // znacka "hodnota se lisi od vychozi"
};

// Volby textoveho pole.
struct InputTextOptions {
    const char* hint = nullptr;       // sedy text v prazdnem poli
    bool commit_on_enter = false;     // true: Response::edited az po Enter
    bool read_only = false;
    bool password = false;
};

// Volby tabulky.
struct TableOptions {
    bool row_background = false;      // stridave pozadi radku
    bool borders_inner_h = false;
    bool borders_inner_v = false;
    bool scroll_y = false;            // telo tabulky roluje
    int  frozen_rows = 0;             // kolik hornich radku (hlavicka) pri rolovani zustava
    bool resizable = false;           // uzivatel smi menit sirku sloupcu
};

// Sloupec tabulky.
struct TableColumn {
    float width = 0.f;                // > 0: pevna sirka; 0: podil zbytku podle `weight`
    float weight = 1.f;
};

// Volby vybiratelneho radku.
struct SelectableOptions {
    bool  span_columns = false;       // pres vsechny sloupce tabulky
    bool  disabled = false;
    float height = 0.f;               // 0 = podle pisma
};

// Radek seznamu s nadpisem, podtitulem a odznakem.
struct ItemRow {
    const char* title = "";
    const char* subtitle = nullptr;
    const char* badge = nullptr;      // kratky stitek vpravo ("OK", "3 fits")
    bool        selected = false;
    bool        disabled = false;
    const char* disabled_reason = nullptr;   // tooltip u zakazane polozky
    ImageId     preview;              // volitelny nahled vlevo
};

// Rozsah viditelnych radku dlouheho seznamu: [first, last).
struct ListRange {
    int first = 0;
    int last = 0;
};

// Radek vypisu logu.
struct LogLine {
    Ink         ink = Ink::TextDim;   // barva podle zavaznosti
    const char* text = "";
};

// Stav kroku workflow v zalozkach kroku.
enum class StepState : uint8_t { Idle, Ready, Running, Done, Blocked, Failed };

// Zalozka kroku workflow.
struct StepTab {
    const char* label = "";
    StepState   state = StepState::Idle;
    const char* blocked_reason = nullptr;    // tooltip u Blocked
};

// Jak se obrazek vejde do obdelniku.
enum class ImageFit : uint8_t { Contain, Cover, Stretch };

// Vzhled obrazku pro Ui::imageStyled: vyrez zdroje, pruhlednost a zaobleni.
struct ImageStyle {
    ImageFit fit = ImageFit::Contain;
    float    alpha = 1.f;                         // 0..1
    Box      src_uv = {0.f, 0.f, 1.f, 1.f};       // vyrez zdroje v souradnicich 0..1 (zaporna sirka / vyska = prevraceni)
    float    radius = 0.f;                        // zaobleni rohu
};

// Druh zpravy ve stavovem radku.
enum class StatusKind : uint8_t { Info, Ok, Warn, Error, Busy };

// Prepinac jazyka a motivu. Seznamy dodava aplikace, widget vraci zmenene indexy.
struct PrefsChoice {
    const char* const* languages = nullptr;
    int                language_count = 0;
    int                language = 0;
    const char* const* themes = nullptr;
    int                theme_count = 0;
    int                theme = 0;
};

// Co prohlizec slozek ukaze u jedne polozky (dodava aplikace zpetnym volanim).
struct FolderItemInfo {
    std::string badge;                // odznak ("project")
    std::string subtitle;             // druhy radek ("saved 3 days ago - 2 sources")
    bool        disabled = false;
    std::string disabled_reason;
    ImageId     preview;
};

// Stav prohlizece slozek; drzi ho stranka mezi snimky.
struct FolderBrowserState {
    std::string directory;            // prave zobrazena slozka (UTF-8)
    std::string selected;             // oznacena polozka (cela cesta)
    float       scroll = 0.f;
};

// Co uzivatel v prohlizeci slozek udelal.
struct FolderBrowserEvent {
    bool        chosen = false;       // potvrdil vyber (dvojklik nebo Enter)
    bool        cancelled = false;
    std::string path;                 // vybrana cesta pri chosen
};

// Zpetne volani prohlizece slozek: popis polozky podle cele cesty. Vola se na vlakne GUI.
using FolderDescribeFn = std::function<FolderItemInfo(const std::string& path)>;

// Volby obecneho panelu parametru.
struct ParamPanelOptions {
    float extra_width = 0.f;          // volne misto vpravo od ovladacu, kam si aplikace dokresli vlastni obsah
    bool  show_enable = true;         // ukazat vypinac skupiny, kdyz ho sada ma
    bool  show_groups = true;         // nadpisy skupin
    bool  mark_changed = true;        // znacka u hodnoty odlisne od vychozi
};

// Co se v panelu parametru stalo.
struct ParamPanelEvent {
    static constexpr int kMaxRows = 64;

    int  changed_index = -1;              // parametr, ktery uzivatel zmenil (uz je zapsany pres IParamSet::set)
    int  secondary_clicked_index = -1;    // parametr, na ktery klikl pravym tlacitkem (legacy: uceni CC)
    int  hovered_index = -1;
    bool enable_changed = false;          // prepnul vypinac skupiny (uz zapsano pres setEnabled)
    Box  extra_box;                       // cely volny sloupec vpravo (ParamPanelOptions::extra_width)
    int  row_count = 0;                   // kolik radku panel vykreslil (nejvys kMaxRows)
    int  row_index[kMaxRows] = {};        // index parametru v radku
    Box  row_extra[kMaxRows] = {};        // volne misto vedle radku (stejna vyska jako ovladac)
    Box  row_box[kMaxRows] = {};          // obdelnik ovladace v radku (posuvnik, prepinac, vyber)
};

// Co uzivatel v seznamu uloh udelal (0 = nic).
struct JobListAction {
    hooks::JobId cancel_id = 0;
    hooks::JobId dismiss_id = 0;
    hooks::JobId open_log_id = 0;
};

// Co uzivatel chce po sluzbe.
enum class ServiceAction : uint8_t { None, Start, Pause, Resume, Stop };

class Ui {
public:
    virtual ~Ui() = default;

    // ====== prostredi ==========================================================================
    // Cela plocha okna v logickych bodech. Vlakno: GUI. Chybu nehlasi.
    virtual Box area() const = 0;
    // Meritko rozhrani (1 = 100 %). Vlakno: GUI. Chybu nehlasi.
    virtual float scale() const = 0;
    // Casy snimku (cas GUI, delka minuleho snimku, zmereny cas CPU a prezentace). Vlakno: GUI.
    virtual const FrameInfo& frame() const = 0;
    // Stav mysi a klaves v tomto snimku. Vlakno: GUI. Chybu nehlasi.
    virtual const Input& input() const = 0;
    // Rozmery toku (mezery, okraje, vyska ramecku). Vlakno: GUI. Chybu nehlasi.
    virtual Metrics metrics() const = 0;
    // Nastavi tvar kurzoru mysi pro tento snimek. Vlakno: GUI. Chybu nehlasi.
    virtual void setMouseCursor(CursorShape shape) = 0;
    // Cas GUI [s] pro animace (zkratka za frame().time). Vlakno: GUI. Chybu nehlasi.
    double time() const { return frame().time; }
    // Preklad textu rozhrani (anglicky klic -> aktivni jazyk). Widgety prekladaji samy; tohle je
    // pro FORMATOVACI retezce, ktere se musi prelozit PRED dosazenim cisel:
    //   ui.text(format(ui.translate("%d running"), n).c_str());
    // Vychozi implementace vraci text beze zmeny (RecordingUi); okno vola util::i18n::tr.
    // Vlakno: GUI. Chybu nehlasi (nullptr vrati nullptr).
    virtual const char* translate(const char* text) const { return text; }

    // ====== rozvrzeni ============================================================================
    // Dalsi widget pujde PRESNE do tohoto obdelniku (jednorazove). Vlakno: GUI. Chybu nehlasi.
    virtual void place(Box box) = 0;
    // Poloha toku: kam by sel dalsi widget. Vlakno: GUI. Chybu nehlasi.
    virtual Vec cursorPos() const = 0;
    // Presune tok na dany bod (michani toku a presneho umisteni). Vlakno: GUI. Chybu nehlasi.
    virtual void setCursorPos(Vec pos) = 0;
    // Dalsi widget na stejny radek; `gap` < 0 = vychozi mezera. Vlakno: GUI. Chybu nehlasi.
    virtual void sameLine(float gap = -1.f) = 0;
    // Dalsi widget na stejny radek, na vodorovnou pozici `offset` bodu od leveho okraje obsahu
    // kontejneru (sloupce v toku: popisek vlevo, hodnota vzdy na stejnem miste).
    // Vlakno: GUI. Chybu nehlasi.
    virtual void sameLineAt(float offset) = 0;
    // Ukonci radek po sameLine() (dalsi widget pod nim). Vlakno: GUI. Chybu nehlasi.
    virtual void newLine() = 0;
    // Svisla mezera `height` bodu; < 0 = vychozi mezera mezi radky. Vlakno: GUI. Chybu nehlasi.
    virtual void spacing(float height = -1.f) = 0;
    // Odsadi tok doprava o `width`; < 0 = vychozi. Vlakno: GUI. Chybu nehlasi.
    virtual void indent(float width = -1.f) = 0;
    // Vrati odsazeni. Vlakno: GUI. Chybu nehlasi.
    virtual void unindent(float width = -1.f) = 0;
    // Sirka dalsiho widgetu (jednorazove). Vlakno: GUI. Chybu nehlasi.
    virtual void setNextWidth(float width) = 0;
    // Kolik mista zbyva v aktualnim kontejneru od polohy toku. Vlakno: GUI. Chybu nehlasi.
    virtual Vec available() const = 0;
    // Sirka textu v danem pismu (po prekladu). Vlakno: GUI. Chybu nehlasi (nullptr = 0).
    virtual float textWidth(const char* text, FontSpec font = Font::Body) const = 0;
    // Vyska radku daneho pisma. Vlakno: GUI. Chybu nehlasi.
    virtual float lineHeight(FontSpec font = Font::Body) const = 0;
    // Dalsi text na radku se svisle zarovna s tlacitky a poli. Vlakno: GUI. Chybu nehlasi.
    virtual void alignTextToFrame() = 0;
    // Zacatek skupiny widgetu (pro sameLine a zjisteni obdelniku celku). Vlakno: GUI. Chybu nehlasi.
    virtual void beginGroup() = 0;
    // Konec skupiny; vraci obdelnik, ktery skupina zabrala. Vlakno: GUI. Chybu nehlasi.
    virtual Box endGroup() = 0;
    // Prida uroven do cesty id (stejne widgety v cyklu). Vlakno: GUI. Chybu nehlasi.
    virtual void pushId(const char* id) = 0;
    // Totez s cislem (index polozky seznamu). Vlakno: GUI. Chybu nehlasi.
    virtual void pushId(int index) = 0;
    // Odebere uroven cesty id. Vlakno: GUI. Chyba: volani bez pushId je chyba volajiciho.
    virtual void popId() = 0;
    // Zapne oblast textu modulu: preklady modulu plati jen na jeho strankach. Vlakno: GUI.
    virtual void pushTextScope(const char* scope) = 0;
    // Vypne oblast textu. Vlakno: GUI. Chybu nehlasi.
    virtual void popTextScope() = 0;
    // Dalsi widget dostane klavesnicovy fokus. Vlakno: GUI. Chybu nehlasi.
    virtual void focusNext() = 0;
    // Widgety az do endDisabled() jsou sede a nereaguji (kdyz `disabled`). Vlakno: GUI. Chybu nehlasi.
    virtual void beginDisabled(bool disabled = true) = 0;
    // Konec zakazane skupiny. Vlakno: GUI. Chybu nehlasi.
    virtual void endDisabled() = 0;
    // Zamek skupiny ovladacu nad daty, ktera drzi bezici uloha: kdyz `lock.locked`, jsou widgety
    // sede, nereaguji a tooltip rekne, ktera uloha data drzi. Zbytek okna zustava zivy.
    // Vlakno: GUI. Chybu nehlasi.
    virtual void beginLocked(const hooks::LockInfo& lock) = 0;
    // Konec zamcene skupiny. Vlakno: GUI. Chybu nehlasi.
    virtual void endLocked() = 0;
    // Obdelnik posledniho widgetu nebo textu. Vlakno: GUI. Chybu nehlasi.
    virtual Box lastBox() const = 0;
    // true = mys je nad poslednim widgetem nebo textem. Vlakno: GUI. Chybu nehlasi.
    virtual bool lastHovered() const = 0;

    // ====== kontejnery ===========================================================================
    // Panel v obdelniku `box` s vlastnim tokem a orezem. Vraci true, kdyz je videt; endPanel() se
    // vola jen po true. Vlakno: GUI. Chybu nehlasi.
    virtual bool beginPanel(const char* id, Box box, const PanelStyle& style = {}) = 0;
    // Konec panelu. Po nem lastBox() vraci obdelnik panelu (u auto_height se skutecnou vyskou) a
    // lastHovered() rika, zda je mys nad panelem. Vlakno: GUI. Chybu nehlasi.
    virtual void endPanel() = 0;
    // Karta: ramecek s nadpisem (prelozi se). Neni to kontejner - vraci vnitrni plochu, do ktere
    // stranka umisti obsah (place, mrizka, platno). Vlakno: GUI. Chybu nehlasi.
    virtual Box card(const char* id, Box box, const char* title = nullptr, const CardStyle& style = {}) = 0;
    // Rolovaci oblast. Vraci true, kdyz je videt; endScroll() jen po true. Vlakno: GUI. Chybu nehlasi.
    virtual bool beginScroll(const char* id, Box box, const ScrollOptions& options = {}) = 0;
    // Konec rolovaci oblasti. Vlakno: GUI. Chybu nehlasi.
    virtual void endScroll() = 0;
    // Svisle odrolovani aktualni rolovaci oblasti [body]. Vlakno: GUI. Chybu nehlasi.
    virtual float scrollY() const = 0;
    // Nastavi odrolovani (vlastni posuvnik, skok na polozku). Vlakno: GUI. Chybu nehlasi (orizne se).
    virtual void setScrollY(float y) = 0;
    // Nejvetsi mozne odrolovani (vyska obsahu - vyska oblasti). Vlakno: GUI. Chybu nehlasi.
    virtual float scrollMaxY() const = 0;
    // Oznami vysku obsahu, ktery stranka kresli sama (platno v rolovaci oblasti).
    // Vlakno: GUI. Chybu nehlasi.
    virtual void setContentHeight(float height) = 0;
    // Otevre popup s danym id (zobrazi se od dalsiho beginPopup). Vlakno: GUI. Chybu nehlasi.
    virtual void openPopup(const char* id) = 0;
    // Popup (nabidka u kurzoru). Vraci true, kdyz je otevreny; endPopup() jen po true. Vlakno: GUI.
    virtual bool beginPopup(const char* id) = 0;
    // Konec popupu. Vlakno: GUI. Chybu nehlasi.
    virtual void endPopup() = 0;
    // Zavre prave kresleny popup nebo modal. Vlakno: GUI. Chybu nehlasi.
    virtual void closePopup() = 0;
    // Modalni dialog uvnitr okna (ztmavi pozadi). Otevira se pres openPopup(id). Vraci true, kdyz
    // je otevreny; endModal() jen po true. Pro bezici ulohu se NEPOUZIVA (uloha nezamyka okno).
    // Vlakno: GUI. Chybu nehlasi.
    virtual bool beginModal(const char* id, const char* title, const ModalOptions& options = {}) = 0;
    // Konec modalu; vraci, zda uzivatel potvrdil (Enter) nebo zrusil (Esc, klik mimo). Dialog se
    // sam nezavira - stranka zavola closePopup(). Vlakno: GUI. Chybu nehlasi.
    virtual ModalAction endModal() = 0;
    // Polozka nabidky v popupu; `shortcut` je jen text vpravo. Vlakno: GUI. Chybu nehlasi.
    virtual bool menuItem(const char* id, const char* label, const char* shortcut = nullptr, bool enabled = true) = 0;
    // Tahlo mezi dvema panely v obdelniku `box`: `direction` Left/Right = svisle tahlo menici sirku,
    // Up/Down = vodorovne. Vraci posun mysi v tomto snimku ve smeru osy (0 = netahne se).
    // Vlakno: GUI. Chybu nehlasi.
    virtual float splitter(const char* id, Box box, Direction direction) = 0;

    // ====== text ==================================================================================
    // Bezny text (prelozi se). Vlakno: GUI. Chybu nehlasi (nullptr nekresli nic).
    virtual void text(const char* text) = 0;
    // Text s barvou, pismem, zarovnanim a zalamovanim. Vlakno: GUI. Chybu nehlasi.
    virtual void textStyled(const char* text, const TextStyle& style) = 0;
    // Text zalamovany na `width` (0 = sirka kontejneru). Vlakno: GUI. Chybu nehlasi.
    virtual void textWrapped(const char* text, float width = 0.f) = 0;
    // Text zkraceny tremi teckami na `max_width`; cely text je v tooltipu. Vlakno: GUI. Chybu nehlasi.
    virtual void textFit(const char* text, float max_width, const TextStyle& style = {}) = 0;
    // Nadpis skupiny (male prostrkane pismo). Vlakno: GUI. Chybu nehlasi.
    virtual void eyebrow(const char* text) = 0;
    // Napoveda (nejslabsi text). Vlakno: GUI. Chybu nehlasi.
    virtual void hint(const char* text) = 0;
    // Odrazka s textem. Vlakno: GUI. Chybu nehlasi.
    virtual void bullet(const char* text) = 0;
    // Vodorovny oddelovac pres sirku kontejneru. Vlakno: GUI. Chybu nehlasi.
    virtual void separator() = 0;
    // Oddelovac s textem. Vlakno: GUI. Chybu nehlasi.
    virtual void separatorText(const char* text) = 0;
    // Vlasova linka (jemnejsi nez separator). Vlakno: GUI. Chybu nehlasi.
    virtual void hairline() = 0;
    // Tooltip k POSLEDNIMU widgetu nebo textu (ukaze se, kdyz je nad nim mys - i nad zakazanym).
    // Vlakno: GUI. Chybu nehlasi.
    virtual void tooltip(const char* text) = 0;
    // Jmeno aplikace pismem znacky. Vlakno: GUI. Chybu nehlasi.
    virtual void brand(const char* text) = 0;
    // Text s roli barvy (zkratka za textStyled). Vlakno: GUI. Chybu nehlasi.
    void textInk(Paint paint, const char* text_value) {
        TextStyle style;
        style.paint = paint;
        textStyled(text_value, style);
    }
    // Text s pismem (zkratka za textStyled). Vlakno: GUI. Chybu nehlasi.
    void textFont(FontSpec font, const char* text_value, Paint paint = Ink::TextDim) {
        TextStyle style;
        style.font = font;
        style.paint = paint;
        textStyled(text_value, style);
    }

    // ====== tlacitka a volby =======================================================================
    // Tlacitko. Vlakno: GUI. Chybu nehlasi.
    virtual Response button(const char* id, const char* label, const ButtonStyle& style = {}) = 0;
    // Male tlacitko do radku textu. Vlakno: GUI. Chybu nehlasi.
    virtual Response smallButton(const char* id, const char* label) = 0;
    // Tlacitko se sipkou. Vlakno: GUI. Chybu nehlasi.
    virtual Response arrowButton(const char* id, Direction direction) = 0;
    // Tlacitko s ikonou knihovny. Vlakno: GUI. Chybu nehlasi.
    virtual Response iconButton(const char* id, Icon icon, const ButtonStyle& style = {}) = 0;
    // Prepinac zapnuto / vypnuto (popisek se zvyrazni). Pri kliknuti zmeni `value`. Vlakno: GUI.
    virtual Response toggle(const char* id, const char* label, bool& value) = 0;
    // Zaskrtavaci policko. Vlakno: GUI. Chybu nehlasi.
    virtual Response checkbox(const char* id, const char* label, bool& value) = 0;
    // Prepinac jedne z moznosti: pri kliknuti nastavi `value = option`. Vlakno: GUI. Chybu nehlasi.
    virtual Response radio(const char* id, const char* label, int& value, int option) = 0;
    // Rada chipu, vybran prave jeden (`selected`); zalamuje se do sirky `box`. Vlakno: GUI.
    virtual Response chipRow(const char* id, Box box, const char* const* items, int count, int& selected) = 0;
    // Rada chipu, vybrano vice (bit i v `mask` = polozka i). Nejvys 32 polozek. Vlakno: GUI.
    virtual Response chipRowMask(const char* id, Box box, const char* const* items, int count, uint32_t& mask) = 0;
    // Lista zalozek; `selected` je index vybrane. Vlakno: GUI. Chybu nehlasi.
    virtual Response tabBar(const char* id, const char* const* labels, int count, int& selected) = 0;
    // Segmentovy prepinac (jedna z N vedle sebe). Vlakno: GUI. Chybu nehlasi.
    virtual Response segmented(const char* id, const char* const* labels, int count, int& selected) = 0;
    // Zalozky kroku workflow se stavem kazdeho kroku. Vlakno: GUI. Chybu nehlasi.
    virtual Response stepTabs(const char* id, const StepTab* steps, int count, int& selected) = 0;
    // Strankovani: sipky a "page / page_count"; `page` je od 0. Vlakno: GUI. Chybu nehlasi.
    virtual Response pager(const char* id, int& page, int page_count) = 0;

    // ====== hodnoty ==================================================================================
    // Posuvnik realneho cisla. Vlakno: GUI. Chybu nehlasi (hodnota se orizne do rozsahu).
    virtual Response sliderFloat(const char* id, const char* label, float& value, const SliderSpec& spec) = 0;
    // Posuvnik celeho cisla. Vlakno: GUI. Chybu nehlasi.
    virtual Response sliderInt(const char* id, const char* label, int& value, int min, int max, const char* format = "%d") = 0;
    // Posuvnik parametru: jemny krok se Shift, dvojklik = spec.def, pravy klik hlasi
    // Response::secondary_clicked. Vlakno: GUI. Chybu nehlasi.
    virtual Response paramSlider(const char* id, const char* label, float& value, const SliderSpec& spec,
                                 const ParamSliderStyle& style = {}) = 0;
    // Jednoradkove textove pole. Vlakno: GUI. Chybu nehlasi.
    virtual Response inputText(const char* id, std::string& value, const InputTextOptions& options = {}) = 0;
    // Viceradkove textove pole v obdelniku `box`. Vlakno: GUI. Chybu nehlasi.
    virtual Response inputTextMultiline(const char* id, std::string& value, Box box, const InputTextOptions& options = {}) = 0;
    // Pole pro cele cislo s krokem. Vlakno: GUI. Chybu nehlasi.
    virtual Response inputInt(const char* id, const char* label, int& value, int step = 1) = 0;
    // Pole pro realne cislo. Vlakno: GUI. Chybu nehlasi.
    virtual Response inputFloat(const char* id, const char* label, float& value, float step = 0.f, const char* format = "%.3f") = 0;
    // Rozbalovaci vyber jedne z polozek; `label` smi byt nullptr. Vlakno: GUI. Chybu nehlasi.
    virtual Response combo(const char* id, const char* label, int& index, const char* const* items, int count) = 0;
    // Pruh prubehu 0..1; `fraction` < 0 = neznamy rozsah (bezici pruh). `overlay` je text v pruhu.
    // Vlakno: GUI. Chybu nehlasi.
    virtual void progressBar(float fraction, const char* overlay = nullptr, float width = 0.f) = 0;
    // Kontrolka s popiskem; `intensity` 0..1. Vlakno: GUI. Chybu nehlasi.
    virtual void lamp(const char* label, float intensity, Paint paint = Ink::Aqua) = 0;
    // Mekky meric urovne 0..1 v obdelniku `box`. Vlakno: GUI. Chybu nehlasi.
    virtual void meter(Box box, float value, Paint paint = Ink::Fill) = 0;
    // Hodnota v ramecku jen pro cteni ("invField", bunka); `selected` ji zvyrazni. Vlakno: GUI.
    virtual Response valueField(const char* id, const char* text, bool selected = false, float width = 0.f) = 0;

    // ====== seznamy a tabulky ==========================================================================
    // Tabulka o `columns` sloupcich v obdelniku `box` (prazdny box = sirka kontejneru, vyska podle
    // obsahu). Vraci true, kdyz je videt; endTable() jen po true. Vlakno: GUI. Chybu nehlasi.
    virtual bool beginTable(const char* id, int columns, const TableOptions& options = {}, Box box = {}) = 0;
    // Popis dalsiho sloupce (vola se `columns`-krat hned po beginTable). Vlakno: GUI. Chybu nehlasi.
    virtual void tableColumn(const char* label, const TableColumn& column = {}) = 0;
    // Vykresli radek hlavicky z popisu sloupcu. Vlakno: GUI. Chybu nehlasi.
    virtual void tableHeader() = 0;
    // Dalsi radek. Vlakno: GUI. Chybu nehlasi.
    virtual void tableNextRow() = 0;
    // Dalsi bunka; false = bunka neni videt (obsah lze preskocit). Vlakno: GUI. Chybu nehlasi.
    virtual bool tableNextColumn() = 0;
    // Konec tabulky. Vlakno: GUI. Chybu nehlasi.
    virtual void endTable() = 0;
    // Text bunky zkraceny na sirku bunky (tri tecky); cely text ukaze napoveda pri najeti
    // (zkratka za textFit se sirkou available().x). Vlakno: GUI. Chybu nehlasi.
    void tableCellText(const char* text_value, const TextStyle& style = {}) { textFit(text_value, available().x, style); }
    // Vybiratelny radek s textem. Vlakno: GUI. Chybu nehlasi.
    virtual Response selectable(const char* id, const char* label, bool selected, const SelectableOptions& options = {}) = 0;
    // Radek seznamu s nadpisem, podtitulem, odznakem a nahledem. Vlakno: GUI. Chybu nehlasi.
    virtual Response itemRow(const char* id, const ItemRow& row) = 0;
    // Dlouhy seznam `count` radku vysky `row_height`: zabere misto pro vsechny a vrati rozsah, ktery
    // je videt - stranka kresli jen ten. Vlakno: GUI. Chybu nehlasi.
    virtual ListRange listClip(int count, float row_height) = 0;
    // Vypis logu (pismo Mono, drzi se konce pri novych radcich). Vlakno: GUI. Chybu nehlasi.
    virtual void logView(const char* id, const LogLine* lines, int count, Box box) = 0;

    // ====== platno, ukazatel, grafy =======================================================================
    // Platno pro vlastni kresleni v obdelniku `box`. Odkaz plati do konce snimku.
    // Vlakno: GUI. Chybu nehlasi.
    virtual Canvas& canvas(const char* id, Box box) = 0;
    // Platno ZA vsemi widgety pres cele okno (vlna na pozadi). Odkaz plati do konce snimku.
    // Vlakno: GUI. Chybu nehlasi.
    virtual Canvas& backgroundCanvas() = 0;
    // Neviditelna oblast s plnym stavem ukazatele (leve i prave tlacitko, tah, kolecko). Pouziva
    // ji i view3d::Viewport. `drag_threshold` < 0 = vychozi prah. Vlakno: GUI. Chybu nehlasi.
    virtual Pointer pointer(const char* id, Box box, float drag_threshold = -1.f) = 0;
    // Klaviatura v obdelniku `box` (platno `id`, oblast mysi "keys"): svitici noty z `options`,
    // klik a tah mysi vrati noty a silu. Drzenou klavesu nese `state` (stav stranky).
    // Vlakno: GUI. Chybu nehlasi. Podrobnosti v view/keyboard.h.
    KeyboardEvent keyboard(const char* id, Box box, KeyboardState& state, const KeyboardOptions& options = {}) {
        Canvas& surface = canvas(id, box);
        return drawKeyboard(surface, "keys", box, state, options);
    }
    // Stereo meric hladiny se stupnici dB, drzenim spicky a prebuzenim: prevezme spicky tohoto
    // snimku (linearni, 1 = 0 dB) do `state` a vykresli ho. Vlakno: GUI. Chybu nehlasi.
    // Podrobnosti v view/level_meter.h.
    void levelMeter(const char* id, Box box, LevelMeterState& state, float peak_l, float peak_r, const LevelMeterOptions& options = {}) {
        state.update(peak_l, peak_r, frame().delta, options);
        Canvas& surface = canvas(id, box);
        drawLevelMeter(surface, box, state, options);
    }
    // Maly graf prubehu bez os: `count` hodnot v kruhovem bufferu od `start`, rozsah lo..hi.
    // Vlakno: GUI. Chybu nehlasi.
    virtual void sparkline(Box box, const float* values, int count, int start, float lo, float hi,
                           Paint line_paint = Ink::Sage, Paint fill_paint = Ink::Apricot) = 0;

    // ====== obrazky =======================================================================================
    // Obrazek v obdelniku. Vlakno: GUI. Chybu nehlasi (neplatne ImageId nekresli nic).
    virtual void image(ImageId image, Box box, ImageFit fit = ImageFit::Contain) = 0;
    // Obrazek s vyrezem zdroje, pruhlednosti a zaoblenim. Vychozi implementace kresli jako image()
    // (jen `fit`); skutecne okno respektuje cely styl. Vlakno: GUI. Chybu nehlasi.
    virtual void imageStyled(ImageId image_id, Box box, const ImageStyle& style) { image(image_id, box, style.fit); }
    // Obrazek jako tlacitko; `selected` ho oramuje. Vlakno: GUI. Chybu nehlasi.
    virtual Response imageButton(const char* id, ImageId image, Box box, bool selected = false) = 0;

    // ====== hotove celky ====================================================================================
    // Prepinac jazyka a motivu; pri zmene upravi indexy v `choice`. Vlakno: GUI. Chybu nehlasi.
    virtual Response prefsSwitch(const char* id, PrefsChoice& choice) = 0;
    // Prohlizec slozek uvnitr okna. `describe` (smi byt prazdne) doda k polozce odznak, podtitul,
    // zakaz s duvodem a nahled. Vlakno: GUI. Chybu nehlasi (necitelna slozka = prazdny seznam).
    virtual FolderBrowserEvent folderBrowser(const char* id, FolderBrowserState& state, Box box,
                                             const FolderDescribeFn& describe = {}) = 0;
    // Stavovy radek: jedna zprava s druhem (barva, ikona). Vlakno: GUI. Chybu nehlasi.
    virtual void statusBar(const char* text, StatusKind kind = StatusKind::Info) = 0;

    // Obecny panel parametru: vykresli ovladace podle ParamKind, vypinac skupiny, jmena hodnot,
    // dvojklik = defaultOf. Zmenu zapise HNED pres IParamSet::set (okamzita cesta).
    // Vychozi implementace je slozena z widgetu vyse; implementace ji smi nahradit hezci.
    // Vlakno: GUI. Chybu nehlasi.
    virtual ParamPanelEvent paramPanel(const char* id, hooks::IParamSet& params, Box box, const ParamPanelOptions& options = {});
    // Seznam bezicich a cekajicich uloh: popisek, stav, prubeh, Zrusit (jen u cancellable), Odklidit,
    // Log. Widget bere jen data z hooks, spravce uloh nezna. Vlakno: GUI. Chybu nehlasi.
    virtual JobListAction jobList(const char* id, const hooks::JobInfo* jobs, int count, Box box);
    // Kompaktni odznak do stavoveho radku ("3 jobs"); klik = otevrit seznam uloh. Vlakno: GUI.
    virtual Response jobBadge(const char* id, const hooks::JobInfo* jobs, int count);
    // Ovladani sluzby: Start / Pauza / Pokracovat / Stop + stav. Vraci, co uzivatel chce; stranka
    // to preda IServiceControl. Vlakno: GUI. Chybu nehlasi.
    virtual ServiceAction serviceControls(const char* id, const hooks::ServiceStatus& status);
};

// ---------------------------------------------------------------------------------------------------
// Vychozi implementace hotovych celku. Jsou slozene jen z widgetu Ui, takze je ma kazda implementace
// (i zapisujici RecordingUi) zadarmo a testy v nich umi klikat na jednotlive ovladace podle id.
// ---------------------------------------------------------------------------------------------------

// Vychozi panel parametru (popis u deklarace Ui::paramPanel). Vlakno: GUI. Chybu nehlasi.
inline ParamPanelEvent Ui::paramPanel(const char* id, hooks::IParamSet& params, Box box, const ParamPanelOptions& options) {
    ParamPanelEvent event;
    const float extra = options.extra_width > 0.f ? options.extra_width : 0.f;
    Box controls = box;
    controls.w = box.w - extra > 0.f ? box.w - extra : 0.f;
    event.extra_box = {controls.right(), box.y, extra, box.h};

    pushId(id);
    if (beginScroll("list", controls)) {
        if (options.show_enable && params.hasEnable()) {
            bool on = params.enabled();
            if (toggle("enable", "ENABLED", on).changed) {
                params.setEnabled(on);
                event.enable_changed = true;
            }
        }
        const bool group_on = !params.hasEnable() || params.enabled();
        const char* last_group = "";
        const int count = params.count();
        for (int i = 0; i < count; ++i) {
            const hooks::ParamInfo info = params.info(i);
            if (info.flags & hooks::kParamHidden) continue;
            if (options.show_groups && info.group && info.group[0] && std::strcmp(info.group, last_group) != 0) {
                eyebrow(info.group);
                last_group = info.group;
            }
            const bool read_only = (info.flags & hooks::kParamReadOnly) != 0;
            const float default_value = params.defaultOf(i);
            float value = params.get(i);
            Response response;

            beginDisabled(!group_on || read_only);
            if (info.kind == hooks::ParamKind::Toggle) {
                bool on = value >= 0.5f;
                response = toggle(info.id, info.label, on);
                value = on ? 1.f : 0.f;
            } else if (info.kind == hooks::ParamKind::Choice && params.valueName(i, static_cast<int>(info.min)) != nullptr) {
                // Vyber se jmeny hodnot. Chybi-li nektere jmeno, ukaze se "?".
                const int first = static_cast<int>(info.min);
                const int n = static_cast<int>(info.max) - first + 1;
                std::vector<const char*> names(static_cast<size_t>(n > 0 ? n : 0));
                for (int k = 0; k < n; ++k) {
                    const char* name = params.valueName(i, first + k);
                    names[static_cast<size_t>(k)] = name ? name : "?";
                }
                int index = static_cast<int>(std::lround(value)) - first;
                response = combo(info.id, info.label, index, names.data(), n);
                value = static_cast<float>(first + index);
            } else if (info.kind == hooks::ParamKind::Int || info.kind == hooks::ParamKind::Choice) {
                int whole = static_cast<int>(std::lround(value));
                response = sliderInt(info.id, info.label, whole, static_cast<int>(info.min), static_cast<int>(info.max));
                value = static_cast<float>(whole);
            } else {
                SliderSpec spec;
                spec.min = info.min;
                spec.max = info.max;
                spec.def = default_value;
                spec.format = info.format;
                spec.logarithmic = (info.flags & hooks::kParamLog) != 0;
                ParamSliderStyle style;
                style.changed_mark = options.mark_changed && value != default_value;
                response = paramSlider(info.id, info.label, value, spec, style);
            }
            endDisabled();

            // Dvojklik vraci vychozi hodnotu i u prepinace a vyberu (posuvnik parametru to dela sam).
            if (response.double_clicked && info.kind != hooks::ParamKind::Float && !read_only && group_on) {
                value = default_value;
                response.changed = true;
            }
            if (response.changed && params.set(i, value)) event.changed_index = i;
            if (response.secondary_clicked) event.secondary_clicked_index = i;
            if (response.hovered) event.hovered_index = i;
            if (event.row_count < ParamPanelEvent::kMaxRows) {
                event.row_index[event.row_count] = i;
                event.row_extra[event.row_count] = {event.extra_box.x, response.box.y, extra, response.box.h};
                event.row_box[event.row_count] = response.box;
                ++event.row_count;
            }
        }
        endScroll();
    }
    popId();
    return event;
}

// Vychozi seznam uloh (popis u deklarace Ui::jobList). Vlakno: GUI. Chybu nehlasi.
inline JobListAction Ui::jobList(const char* id, const hooks::JobInfo* jobs, int count, Box box) {
    JobListAction action;
    pushId(id);
    if (beginScroll("list", box)) {
        if (count <= 0) hint("No jobs");
        for (int i = 0; i < count; ++i) {
            const hooks::JobInfo& job = jobs[i];
            const bool finished = hooks::jobFinished(job.state);
            pushId(static_cast<int>(job.id));

            textFont(Font::Body, job.label.c_str(), Ink::Text);
            sameLine();
            Paint state_paint = Ink::Label;
            if (job.state == hooks::JobState::Failed) state_paint = Ink::Error;
            if (job.state == hooks::JobState::Succeeded) state_paint = Ink::Sage;
            if (job.state == hooks::JobState::Running) state_paint = Ink::Aqua;
            textFont(Font::Small, hooks::jobStateName(job.state), state_paint);

            if (job.state == hooks::JobState::Queued && !job.waiting_for.empty()) hint(job.waiting_for.c_str());
            if (job.state == hooks::JobState::Running || job.state == hooks::JobState::Cancelling) {
                const float fraction = job.progress.total > 0 ? hooks::progressFraction(job.progress) : -1.f;
                progressBar(fraction, job.progress.phase[0] ? job.progress.phase : nullptr);
                if (job.progress.message[0]) hint(job.progress.message);
            }
            if (job.state == hooks::JobState::Failed && !job.error.empty()) textInk(Ink::Error, job.error.c_str());

            bool has_button = false;
            if (!finished && job.cancellable && job.state != hooks::JobState::Cancelling) {
                if (smallButton("cancel", "Cancel").clicked) action.cancel_id = job.id;
                has_button = true;
            }
            if (finished) {
                if (has_button) sameLine();
                if (smallButton("dismiss", "Dismiss").clicked) action.dismiss_id = job.id;
                has_button = true;
            }
            if (!job.log_path.empty()) {
                if (has_button) sameLine();
                if (smallButton("log", "Log").clicked) action.open_log_id = job.id;
            }
            hairline();
            popId();
        }
        endScroll();
    }
    popId();
    return action;
}

// Vychozi odznak uloh (popis u deklarace Ui::jobBadge). Vlakno: GUI. Chybu nehlasi.
inline Response Ui::jobBadge(const char* id, const hooks::JobInfo* jobs, int count) {
    int running = 0;
    int queued = 0;
    for (int i = 0; i < count; ++i) {
        if (jobs[i].state == hooks::JobState::Running || jobs[i].state == hooks::JobState::Cancelling) ++running;
        if (jobs[i].state == hooks::JobState::Queued) ++queued;
    }
    // Formatovaci retezec se prelozi pred dosazenim cisel ("0 running" by se uz neprelozilo).
    const std::string label = queued > 0 ? format(translate("%d running, %d queued"), running, queued)
                                         : format(translate("%d running"), running);
    return smallButton(id, label.c_str());
}

// Vychozi ovladani sluzby (popis u deklarace Ui::serviceControls). Vlakno: GUI. Chybu nehlasi.
inline ServiceAction Ui::serviceControls(const char* id, const hooks::ServiceStatus& status) {
    ServiceAction action = ServiceAction::None;
    const bool alive = status.phase == hooks::ServicePhase::Running || status.phase == hooks::ServicePhase::Waiting;
    pushId(id);
    beginGroup();
    if (!alive) {
        if (button("start", "Start").clicked) action = ServiceAction::Start;
    } else {
        if (status.paused) {
            if (button("resume", "Resume").clicked) action = ServiceAction::Resume;
        } else {
            if (button("pause", "Pause").clicked) action = ServiceAction::Pause;
        }
        sameLine();
        if (button("stop", "Stop").clicked) action = ServiceAction::Stop;
    }
    sameLine();
    alignTextToFrame();
    const char* phase = status.paused && alive ? "Paused" : hooks::servicePhaseName(status.phase);
    textInk(status.phase == hooks::ServicePhase::Failed ? Paint(Ink::Error) : Paint(Ink::Label), phase);
    if (status.phase == hooks::ServicePhase::Failed && !status.error.empty()) textInk(Ink::Error, status.error.c_str());
    endGroup();
    popId();
    return action;
}

}  // namespace ithaca::view
