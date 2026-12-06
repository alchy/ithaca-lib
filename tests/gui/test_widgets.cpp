// @component gui-tests
// @purpose   Test widgetu doplnenych v M7 pres vstriknuty vstup bez okna: popup, modal, tahlo, ikony, chipy, zalozky, kroky, posuvniky, seznamy, prohlizec slozek, meritko, sluzby okna.
// @depends   gui, view, io
// @thread    gui
//
// Kazdy widget lezi na pevnem miste (place / box), test na nej klikne vstriknutou mysi a overi,
// co widget vratil. Bezi nad skutecnou implementaci view::Ui (ImGui) bez SDL a OpenGL.
#include <doctest.h>

#include "gui_test_app.h"

#include <ithaca/gui/app.h>
#include <ithaca/gui/theme.h>
#include <ithaca/view/ui.h>

#include <chrono>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

using namespace ithaca;
using view::Box;

namespace {

constexpr Box kOpenMenu{20.f, 20.f, 100.f, 28.f};
constexpr Box kOpenModal{130.f, 20.f, 100.f, 28.f};
constexpr Box kSplitter{250.f, 20.f, 8.f, 100.f};
constexpr Box kIconButton{270.f, 20.f, 28.f, 28.f};
constexpr Box kIconLabelButton{310.f, 20.f, 120.f, 28.f};
constexpr Box kTabBar{450.f, 20.f, 300.f, 30.f};
constexpr Box kChips{20.f, 60.f, 220.f, 60.f};
constexpr Box kChipMask{20.f, 130.f, 220.f, 30.f};
constexpr Box kStepTabs{20.f, 170.f, 700.f, 34.f};
constexpr Box kLamp{450.f, 60.f, 120.f, 20.f};
constexpr Box kItemRow{450.f, 90.f, 180.f, 44.f};
constexpr Box kItemRowDisabled{450.f, 138.f, 180.f, 28.f};
constexpr Box kMultiline{640.f, 60.f, 200.f, 80.f};
constexpr Box kList{20.f, 220.f, 200.f, 100.f};
constexpr Box kLog{240.f, 220.f, 200.f, 100.f};
constexpr Box kImageButton{460.f, 220.f, 48.f, 48.f};
constexpr Box kPrefs{530.f, 220.f, 300.f, 28.f};
constexpr Box kParamSlider{20.f, 340.f, 200.f, 24.f};
constexpr Box kIntSlider{20.f, 372.f, 200.f, 24.f};
constexpr Box kPointer{240.f, 340.f, 200.f, 100.f};
constexpr Box kOverlayButton{280.f, 370.f, 80.f, 30.f};
constexpr Box kFolder{460.f, 290.f, 300.f, 260.f};

// Aplikace se vsemi widgety M7 na pevnych mistech; vse, co vratily, uklada pro test.
class GalleryApp final : public view::IApp {
public:
    // popup a modal
    bool popup_open = false;
    Box  menu_item_box;
    int  menu_clicks = 0;
    bool modal_open = false;
    view::ModalAction modal_action = view::ModalAction::None;
    int  modal_ok_clicks = 0;
    // ostatni
    float split_moved = 0.f;
    int   icon_clicks = 0;
    int   icon_label_clicks = 0;
    int   tab = 1;
    int   chip = 2;
    uint32_t chip_mask = 0;
    bool  chip_changed = false;
    int   step = 2;
    Box   step_box;
    bool  step_changed = false;
    Box   lamp_box;
    int   row_clicks = 0;
    int   disabled_row_clicks = 0;
    std::string multiline;
    view::ListRange list_range;
    int   list_clicked = -1;
    std::vector<std::string> log_text;
    int   image_clicks = 0;
    view::ImageId image;
    int   language = 1;
    int   theme = 0;
    bool  prefs_changed = false;
    float param = 50.f;
    view::Response param_response;
    bool  param_secondary = false;
    bool  param_edited = false;
    int   voices = 1;
    view::Pointer pointer;
    bool  pointer_clicked = false;
    int   overlay_clicks = 0;
    view::FolderBrowserState folder;
    view::FolderBrowserEvent folder_event;
    bool  folder_chosen = false;
    std::string folder_chosen_path;
    // meritko
    float ui_scale = 1.f;
    float text_width = 0.f;
    float line_height = 0.f;

    explicit GalleryApp(gui::AppServices& services) {
        const Result<view::ImageId> created = services.images().create(gui_test::solidImage(8, 8, 255, 0, 0));
        if (created.ok()) image = created.value();
        for (int i = 0; i < 300; ++i) log_text.push_back("line " + std::to_string(i));
    }

    void draw(view::Ui& ui) override {
        using namespace ithaca::view;
        ui_scale = ui.scale();
        text_width = ui.textWidth("Hello");
        line_height = ui.lineHeight(Font::Body);

        // --- popup s polozkou nabidky ---
        ui.place(kOpenMenu);
        if (ui.button("open-menu", "Menu").clicked) ui.openPopup("menu");
        popup_open = ui.beginPopup("menu");
        if (popup_open) {
            if (ui.menuItem("first", "First item", "F1")) {
                ++menu_clicks;
                ui.closePopup();
            }
            menu_item_box = ui.lastBox();
            ui.menuItem("off", "Disabled item", nullptr, false);
            ui.endPopup();
        }

        // --- modal: Enter potvrzuje, Esc rusi; stranka ho zavira sama ---
        ui.place(kOpenModal);
        if (ui.button("open-modal", "Modal").clicked) ui.openPopup("ask");
        ModalOptions modal;
        modal.width = 300.f;
        modal.height = 160.f;
        modal_open = ui.beginModal("ask", "Question", modal);
        if (modal_open) {
            ui.text("Really?");
            if (ui.button("ok", "OK").clicked) {
                ++modal_ok_clicks;
                ui.closePopup();
            }
            const ModalAction action = ui.endModal();
            if (action != ModalAction::None) {
                modal_action = action;
                ui.closePopup();                         // hned po endModal: zavre prave ukonceny modal
            }
        }

        split_moved += ui.splitter("split", kSplitter, Direction::Right);
        ui.place(kIconButton);
        if (ui.iconButton("icon", Icon::Refresh).clicked) ++icon_clicks;
        ButtonStyle with_icon;
        with_icon.icon = Icon::Play;
        ui.place(kIconLabelButton);
        if (ui.button("icon-label", "Play", with_icon).clicked) ++icon_label_clicks;

        const char* const tabs[] = {"PLAY", "TONE", "LOG"};
        ui.place(kTabBar);
        ui.tabBar("tabs", tabs, 3, tab);

        const char* const chips[] = {"alpha", "beta", "gamma", "delta", "epsilon"};
        if (ui.chipRow("chips", kChips, chips, 5, chip).changed) chip_changed = true;
        ui.chipRowMask("mask", kChipMask, chips, 2, chip_mask);

        const StepTab steps[] = {{"Import", StepState::Done, nullptr},
                                 {"Fit", StepState::Running, nullptr},
                                 {"Texture", StepState::Ready, nullptr},
                                 {"Export", StepState::Blocked, "Texture is not finished"}};
        ui.place(kStepTabs);
        const Response step_response = ui.stepTabs("steps", steps, 4, step);
        step_box = step_response.box;
        if (step_response.changed) step_changed = true;

        ui.place(kLamp);
        ui.lamp("SUSTAIN", 1.f);
        lamp_box = ui.lastBox();

        ItemRow row;
        row.title = "Head fit";
        row.subtitle = "saved 3 days ago";
        row.badge = "OK";
        row.selected = true;
        row.preview = image;
        ui.place(kItemRow);
        if (ui.itemRow("row", row).clicked) ++row_clicks;
        ItemRow off;
        off.title = "Locked item";
        off.disabled = true;
        off.disabled_reason = "Not available";
        ui.place(kItemRowDisabled);
        if (ui.itemRow("row-off", off).clicked) ++disabled_row_clicks;

        ui.inputTextMultiline("notes", multiline, kMultiline);

        // --- dlouhy seznam: kresli se jen viditelne radky ---
        if (ui.beginScroll("list", kList)) {
            list_range = ui.listClip(1000, 20.f);
            for (int i = list_range.first; i < list_range.last; ++i) {
                ui.pushId(i);
                if (ui.selectable("row", format("row %d", i).c_str(), false).clicked) list_clicked = i;
                ui.popId();
            }
            ui.endScroll();
        }

        std::vector<LogLine> lines;
        for (const std::string& text : log_text) lines.push_back({Ink::TextDim, text.c_str()});
        ui.logView("log", lines.data(), static_cast<int>(lines.size()), kLog);

        if (ui.imageButton("image", image, kImageButton, true).clicked) ++image_clicks;

        const char* const languages[] = {"EN", "CZ"};
        const char* const themes[] = {"N1", "M1"};
        PrefsChoice prefs;
        prefs.languages = languages;
        prefs.language_count = 2;
        prefs.language = language;
        prefs.themes = themes;
        prefs.theme_count = 2;
        prefs.theme = theme;
        ui.place(kPrefs);
        if (ui.prefsSwitch("prefs", prefs).changed) prefs_changed = true;
        language = prefs.language;
        theme = prefs.theme;

        // --- posuvniky ---
        SliderSpec spec;
        spec.min = 0.f;
        spec.max = 100.f;
        spec.def = 33.f;
        spec.format = "%.1f";
        ui.place(kParamSlider);
        param_response = ui.paramSlider("param", nullptr, param, spec);
        if (param_response.secondary_clicked) param_secondary = true;
        if (param_response.edited) param_edited = true;
        ui.place(kIntSlider);
        ui.sliderInt("voices", nullptr, voices, 1, 17);

        // --- oblast ukazatele a tlacitko nakreslene pres ni ---
        pointer = ui.pointer("area", kPointer);
        if (pointer.clicked) pointer_clicked = true;
        ui.place(kOverlayButton);
        if (ui.button("overlay", "Over").clicked) ++overlay_clicks;

        // --- prohlizec slozek ---
        if (!folder.directory.empty()) {
            folder_event = ui.folderBrowser("folder", folder, kFolder, [](const std::string& path) {
                FolderItemInfo info;
                if (path.size() >= 5 && path.compare(path.size() - 5, 5, "alpha") == 0) info.badge = "project";
                return info;
            });
            if (folder_event.chosen) {
                folder_chosen = true;
                folder_chosen_path = folder_event.path;
            }
        }
    }
};

struct Gallery {
    gui_test::TempDir dir;
    GalleryApp* app = nullptr;
    std::unique_ptr<gui::AppHost> host;

    Gallery() {
        Result<std::unique_ptr<gui::AppHost>> opened = gui::AppHost::open(gui_test::testSpec(dir, true), [this](gui::AppServices& services) {
            auto created = std::make_unique<GalleryApp>(services);
            app = created.get();
            return created;
        });
        REQUIRE_MESSAGE(opened.ok(), errorText(opened.error()));
        host = opened.take();
        frames(2);
    }
    void frames(int count) {
        for (int i = 0; i < count; ++i) host->frame();
    }
    void move(view::Vec pos) {
        host->injectMouseMove(pos);
        host->frame();
    }
    void press(int button = view::MouseLeft) {
        host->injectMouseButton(button, true);
        host->frame();
    }
    void release(int button = view::MouseLeft) {
        host->injectMouseButton(button, false);
        host->frame();
    }
    // Klik: pohyb, stisk, pusteni a snimek navic (ImGui zpracuje jednu udalost tlacitka za snimek).
    void click(view::Vec pos, int button = view::MouseLeft) {
        move(pos);
        press(button);
        release(button);
        host->frame();
    }
    void key(view::Key key) {
        host->injectKey(key, true);
        host->frame();
        host->injectKey(key, false);
        host->frame();
    }
};

bool endsWith(const std::string& text, const std::string& tail) {
    return text.size() >= tail.size() && text.compare(text.size() - tail.size(), tail.size(), tail) == 0;
}

}  // namespace

TEST_CASE("M7: popup s polozkou nabidky se otevre, klik na polozku ho zavre") {
    Gallery g;
    CHECK_FALSE(g.app->popup_open);
    g.click(kOpenMenu.center());
    CHECK(g.app->popup_open);
    REQUIRE(g.app->menu_item_box.w > 10.f);
    g.click(g.app->menu_item_box.center());
    CHECK(g.app->menu_clicks == 1);
    CHECK_FALSE(g.app->popup_open);
}

TEST_CASE("M7: modal - Enter potvrdi, Esc zrusi, tlacitko uvnitr funguje a pozadi je zamcene") {
    Gallery g;
    g.click(kOpenModal.center());
    CHECK(g.app->modal_open);
    // Widget pod modalem nereaguje (modal je vylucny).
    g.click(kIconButton.center());
    CHECK(g.app->icon_clicks == 0);
    g.key(view::Key::Enter);
    CHECK(g.app->modal_action == view::ModalAction::Confirm);
    g.frames(1);
    CHECK_FALSE(g.app->modal_open);                    // stranka zavrela modal volanim closePopup po endModal

    g.click(kOpenModal.center());
    CHECK(g.app->modal_open);
    g.key(view::Key::Escape);
    CHECK(g.app->modal_action == view::ModalAction::Cancel);
    g.frames(1);
    CHECK_FALSE(g.app->modal_open);
    // Po zavreni je okno zase zive.
    g.click(kIconButton.center());
    CHECK(g.app->icon_clicks == 1);
}

TEST_CASE("M7: tahlo vraci posun mysi, tlacitka s ikonou reaguji") {
    Gallery g;
    g.move(kSplitter.center());
    g.press();
    g.move({kSplitter.cx() + 30.f, kSplitter.cy()});
    g.release();
    CHECK(g.app->split_moved == doctest::Approx(30.f));
    g.move({kSplitter.cx() + 60.f, kSplitter.cy()});      // po pusteni uz se nic nepricita
    CHECK(g.app->split_moved == doctest::Approx(30.f));

    g.click(kIconButton.center());
    g.click(kIconLabelButton.center());
    CHECK(g.app->icon_clicks == 1);
    CHECK(g.app->icon_label_clicks == 1);
}

TEST_CASE("M7: chipy (jeden z N, vice z N se zalomenim), lista zalozek a prepinac jazyka") {
    Gallery g;
    g.click({kChips.x + 12.f, kChips.y + 12.f});          // prvni chip
    CHECK(g.app->chip == 0);
    CHECK(g.app->chip_changed);
    g.click({kChips.x + 12.f, kChips.y + 24.f + 6.f + 12.f});   // prvni chip DRUHEHO radku (rada se zalomila)
    CHECK(g.app->chip >= 1);
    CHECK(g.app->chip <= 4);

    g.click({kChipMask.x + 12.f, kChipMask.y + 12.f});
    CHECK(g.app->chip_mask == 1u);
    g.click({kChipMask.x + 12.f, kChipMask.y + 12.f});
    CHECK(g.app->chip_mask == 0u);

    CHECK(g.app->tab == 1);
    g.click({kTabBar.x + 14.f, kTabBar.cy()});
    CHECK(g.app->tab == 0);

    CHECK(g.app->language == 1);
    g.click({kPrefs.x + 10.f, kPrefs.y + 12.f});          // prvni segment = prvni jazyk
    CHECK(g.app->language == 0);
    CHECK(g.app->prefs_changed);
}

TEST_CASE("M7: zalozky kroku workflow - vyber kroku, zablokovany krok vybrat nejde") {
    Gallery g;
    CHECK(g.app->step == 2);
    REQUIRE(g.app->step_box.w > 100.f);
    CHECK(g.app->step_box.x == doctest::Approx(kStepTabs.x));
    g.click({g.app->step_box.x + 16.f, g.app->step_box.cy()});                 // prvni krok
    CHECK(g.app->step == 0);
    CHECK(g.app->step_changed);
    g.click({g.app->step_box.right() - 16.f, g.app->step_box.cy()});           // posledni krok je Blocked
    CHECK(g.app->step == 0);
}

TEST_CASE("M7: radek seznamu, zakazany radek, obrazek jako tlacitko, kontrolka, viceradkove pole") {
    Gallery g;
    g.click(kItemRow.center());
    CHECK(g.app->row_clicks == 1);
    g.click(kItemRowDisabled.center());
    CHECK(g.app->disabled_row_clicks == 0);
    g.click(kImageButton.center());
    CHECK(g.app->image_clicks == 1);
    CHECK(g.app->lamp_box.x == doctest::Approx(kLamp.x));
    CHECK(g.app->lamp_box.w > 30.f);                       // tecka + popisek

    g.click(kMultiline.center());
    g.host->injectText("first");
    g.frames(2);
    g.key(view::Key::Enter);                               // ve viceradkovem poli je Enter novy radek
    g.host->injectText("second");
    g.frames(2);
    CHECK(g.app->multiline == "first\nsecond");
}

TEST_CASE("M7: dlouhy seznam kresli jen viditelne radky a klik trefi spravny radek") {
    Gallery g;
    CHECK(g.app->list_range.first == 0);
    CHECK(g.app->list_range.last >= 5);                    // 100 bodu / 20 na radek
    CHECK(g.app->list_range.last <= 6);
    // Treti radek (index 2): radky lezi presne po 20 bodech od horniho okraje oblasti.
    g.click({kList.x + 30.f, kList.y + 2.f + 2.f * 20.f + 10.f});
    CHECK(g.app->list_clicked == 2);

    // Kolecko odroluje: prvni viditelny radek uz neni nulty a klik trefi radek podle odrolovani.
    g.move(kList.center());
    g.host->injectMouseWheel(-10.f);
    g.frames(3);
    const int first = g.app->list_range.first;
    CHECK(first > 0);
    CHECK(g.app->list_range.last - first <= 7);
    g.app->list_clicked = -1;
    g.click(kList.center());
    CHECK(g.app->list_clicked >= first);
    CHECK(g.app->list_clicked < g.app->list_range.last);
}

TEST_CASE("M7: posuvnik parametru - klik, jemny krok se Shift, dvojklik na vychozi, pravy klik, cela cisla") {
    Gallery g;
    // Klik do ctvrtiny drahy nastavi 25 z rozsahu 0..100.
    g.click({kParamSlider.x + 50.f, kParamSlider.cy()});
    CHECK(g.app->param == doctest::Approx(25.f).epsilon(0.02));
    CHECK(g.app->param_edited);                            // uprava dokoncena pustenim

    // Tah se Shift: 20 bodu mysi = desetina = 1 % rozsahu (bez Shift by to bylo 10 %).
    g.move({kParamSlider.x + 100.f, kParamSlider.cy()});
    g.press();
    CHECK(g.app->param == doctest::Approx(50.f).epsilon(0.02));
    g.host->injectModifiers(view::ModShift);
    g.host->frame();
    g.move({kParamSlider.x + 120.f, kParamSlider.cy()});
    CHECK(g.app->param == doctest::Approx(51.f).epsilon(0.01));
    g.host->injectModifiers(view::ModNone);
    g.release();

    // Pravy klik hlasi secondary_clicked a hodnotu nemeni.
    const float before = g.app->param;
    g.click({kParamSlider.x + 10.f, kParamSlider.cy()}, view::MouseRight);
    CHECK(g.app->param_secondary);
    CHECK(g.app->param == doctest::Approx(before));

    // Dvojklik vraci vychozi hodnotu (33).
    g.move({kParamSlider.x + 150.f, kParamSlider.cy()});
    g.press();
    g.release();
    g.press();
    g.release();
    CHECK(g.app->param == doctest::Approx(33.f));

    // Celociselny posuvnik 1..17: klik doprostred = 9.
    g.click(kIntSlider.center());
    CHECK(g.app->voices == 9);
}

TEST_CASE("M7: oblast ukazatele je pod mysi hned a tlacitko nakreslene pres ni ma prednost") {
    Gallery g;
    g.move({kPointer.x + 10.f, kPointer.y + 10.f});
    CHECK(g.app->pointer.hovered);                         // uz v prvnim snimku po prijezdu mysi
    g.click({kPointer.x + 10.f, kPointer.y + 10.f});
    CHECK(g.app->pointer_clicked);

    g.app->pointer_clicked = false;
    g.click(kOverlayButton.center());                      // tlacitko lezi PRES oblast ukazatele
    CHECK(g.app->overlay_clicks == 1);
    CHECK_FALSE(g.app->pointer_clicked);
}

TEST_CASE("M7: prohlizec slozek - vyber, potvrzeni klavesou Enter, dvojklik otevre slozku") {
    Gallery g;
    // Docasny strom: alpha/ (odznak "project"), beta/ (obycejna slozka), soubor a skryta polozka.
    const std::filesystem::path root = g.dir.path / "tree";
    std::filesystem::create_directories(root / "alpha");
    std::filesystem::create_directories(root / "beta" / "inner");
    std::ofstream(root / "notes.txt") << "x";
    std::ofstream(root / ".hidden") << "x";
    g.app->folder.directory = root.string();
    g.frames(2);

    // Radky zacinaji pod hlavickou prohlizece; kazdy ma 28 bodu + 2 body mezery. Poradi: slozky, soubory.
    const float first_row_y = kFolder.y + 8.f + 25.f + 6.f + 2.f;
    const view::Vec alpha{kFolder.cx(), first_row_y + 14.f};
    const view::Vec beta{kFolder.cx(), first_row_y + 30.f + 14.f};
    g.click(alpha);
    CHECK(endsWith(g.app->folder.selected, "alpha"));
    CHECK_FALSE(g.app->folder_chosen);
    g.key(view::Key::Enter);
    CHECK(g.app->folder_chosen);
    CHECK(endsWith(g.app->folder_chosen_path, "alpha"));

    // Dvojklik na obycejnou slozku do ni vstoupi (nepotvrzuje).
    g.app->folder_chosen = false;
    g.move(beta);
    g.press();
    g.release();
    g.press();
    g.release();
    g.frames(1);
    CHECK(endsWith(g.app->folder.directory, "beta"));
    CHECK_FALSE(g.app->folder_chosen);
    CHECK(g.app->folder.selected.empty());
}

TEST_CASE("M7: meritko rozhrani nasobi pisma a rozmery; nove okno zacina od 1") {
    {
        Gallery g;
        CHECK(g.app->ui_scale == doctest::Approx(1.f));
        const float width = g.app->text_width;
        const float height = g.app->line_height;
        REQUIRE(width > 0.f);
        gui::setUiScale(2.f);
        g.frames(1);
        CHECK(g.app->ui_scale == doctest::Approx(2.f));
        CHECK(g.app->text_width == doctest::Approx(2.f * width).epsilon(0.02));
        CHECK(g.app->line_height == doctest::Approx(2.f * height));
        // Widgety zustavaji na miste stranky a reaguji i ve zvetsenem rozhrani.
        g.click(kIconButton.center());
        CHECK(g.app->icon_clicks == 1);
        gui::setUiScale(100.f);                            // orizne se
        CHECK(gui::uiScale() == doctest::Approx(3.f));
    }
    Gallery fresh;
    CHECK(fresh.app->ui_scale == doctest::Approx(1.f));
}

TEST_CASE("M7: sluzby okna - velikost, tempo snimku, spravce souboru (bez okna jen chybove cesty)") {
    Gallery g;
    gui::AppServices& services = g.host->services();
    services.setWindowSize(1200, 800);
    g.frames(1);
    CHECK(services.windowSize().x == 1200.f);
    CHECK(services.windowSize().y == 800.f);
    services.setWindowSize(10, 10);                        // neklesne pod minimum z AppSpec
    g.frames(1);
    CHECK(services.windowSize().x == 800.f);
    CHECK(services.windowSize().y == 500.f);
    services.setWindowSize(0, -5);                         // nesmysl se ignoruje
    CHECK(services.windowSize().x == 800.f);

    // Strop 100 snimku za sekundu: 5 snimku trva aspon 40 ms (jen dolni mez).
    gui::FramePacing pacing;
    pacing.max_fps = 100.f;
    services.setFramePacing(pacing);
    const auto start = std::chrono::steady_clock::now();
    g.frames(5);
    const double elapsed_ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
    CHECK(elapsed_ms >= 40.0);
    services.setFramePacing(gui::FramePacing{});

    // Spravce souboru se v testu NEOTVIRA: neexistujici cesta a beh bez okna vraci chybu drive.
    CHECK(services.revealInFileManager((g.dir.path / "missing.txt").string()).code == ErrorCode::NotFound);
    CHECK(services.revealInFileManager("").code == ErrorCode::NotFound);
    CHECK(services.revealInFileManager(g.dir.path.string()).code == ErrorCode::Unsupported);
}
