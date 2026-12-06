// @component gui-tests
// @purpose   Test stavoveho radku s place() (okno i RecordingUi) a prekladu textu knihovny: formatovaci retezce odznaku uloh pres Ui::translate, vychozi ceske texty knihovny s prednosti prekladu aplikace.
// @depends   gui, view, hooks, util, testkit
// @thread    gui
#include <doctest.h>

#include "gui_test_app.h"

#include <ithaca/gui/app.h>
#include <ithaca/gui/texts.h>
#include <ithaca/hooks/jobs.h>
#include <ithaca/testkit/recording_ui.h>
#include <ithaca/util/i18n.h>
#include <ithaca/view/app.h>
#include <ithaca/view/ui.h>

#include <cstring>
#include <memory>
#include <string>
#include <vector>

using namespace ithaca;
namespace i18n = ithaca::util::i18n;

namespace {

constexpr view::Box kStatusBox{300.f, 400.f, 240.f, 30.f};

struct StatusLog {
    view::Box status_box;
    view::Box after_box;            // tlacitko v toku po stavovem radku
    std::string translated;
};

class StatusApp final : public view::IApp {
public:
    explicit StatusApp(StatusLog& log) : log_(log) {}
    void draw(view::Ui& ui) override {
        ui.place(kStatusBox);
        ui.statusBar("A rather long status message that does not fit into the placed box at all", view::StatusKind::Ok);
        log_.status_box = ui.lastBox();
        log_.after_box = ui.button("after", "After").box;
        log_.translated = ui.translate("%d running");
    }

private:
    StatusLog& log_;
};

// Ui, ktere zaznamena popisek odznaku uloh (smallButton) - pro kontrolu prekladu.
std::string badgeText(testkit::RecordingUi& ui, int running) {
    std::vector<hooks::JobInfo> jobs(static_cast<size_t>(running));
    for (hooks::JobInfo& job : jobs) job.state = hooks::JobState::Running;
    ui.beginFrame();
    ui.jobBadge("jobs", jobs.data(), running);
    ui.endFrame();
    return ui.transcript();
}

}  // namespace

TEST_CASE("statusBar: respektuje place() - poloha, vyska a zkraceni do sirky obdelniku") {
    gui_test::TempDir dir;
    StatusLog log;
    Result<std::unique_ptr<gui::AppHost>> opened =
        gui::AppHost::open(gui_test::testSpec(dir, true), [&log](gui::AppServices&) { return std::make_unique<StatusApp>(log); });
    REQUIRE_MESSAGE(opened.ok(), errorText(opened.error()));
    std::unique_ptr<gui::AppHost> host = opened.take();
    host->frame();
    host->frame();
    CHECK(log.status_box.x == doctest::Approx(kStatusBox.x));
    CHECK(log.status_box.y == doctest::Approx(kStatusBox.y));
    CHECK(log.status_box.w <= kStatusBox.w + 0.5f);
    CHECK(log.status_box.h == doctest::Approx(kStatusBox.h));
    // Umisteni se spotrebovalo: dalsi widget uz neni v obdelniku stavoveho radku.
    CHECK_FALSE(log.after_box.x == doctest::Approx(kStatusBox.x));
    host->close();

    // RecordingUi umisteni take spotrebuje a obdelnik zapise do prepisu.
    testkit::RecordingUi ui;
    ui.beginFrame();
    ui.place(kStatusBox);
    ui.statusBar("Ready", view::StatusKind::Ok);
    CHECK(ui.lastBox().x == doctest::Approx(kStatusBox.x));
    CHECK(ui.lastBox().y == doctest::Approx(kStatusBox.y));
    ui.endFrame();
    CHECK(ui.transcript().find("statusBar ok \"Ready\" [300,400 240x30]") != std::string::npos);
}

TEST_CASE("preklad: odznak uloh prekladá formatovaci retezec, vychozi texty knihovny a prednost aplikace") {
    i18n::clearForTests();
    // Aplikace si "Cancel" prelozila po svem DRIV, nez knihovna zaregistrovala sve texty.
    i18n::add("Cancel", "Storno");
    gui::addLibraryTranslations();
    i18n::setLang(i18n::Lang::Cz);
    CHECK(std::strcmp(i18n::tr("Cancel"), "Storno") == 0);           // aplikace ma prednost
    CHECK(std::strcmp(i18n::tr("No jobs"), "Žádné úlohy") == 0);      // vychozi text knihovny
    gui::addLibraryTranslations();                                    // opakovane volani nic nezmeni
    CHECK(std::strcmp(i18n::tr("Cancel"), "Storno") == 0);

    testkit::RecordingUi ui;
    const std::string transcript = badgeText(ui, 2);
    CHECK_MESSAGE(transcript.find("běží 2") != std::string::npos, transcript);

    // Okno: Ui::translate vola i18n::tr.
    gui_test::TempDir dir;
    StatusLog log;
    Result<std::unique_ptr<gui::AppHost>> opened =
        gui::AppHost::open(gui_test::testSpec(dir, true), [&log](gui::AppServices&) { return std::make_unique<StatusApp>(log); });
    REQUIRE(opened.ok());
    std::unique_ptr<gui::AppHost> host = opened.take();
    host->frame();
    CHECK(log.translated == "běží %d");
    host->close();

    // Kazdy klic knihovny ma cesky preklad.
    for (const char* const* key = gui::libraryTextKeys(); *key != nullptr; ++key) {
        const bool translated = std::strcmp(i18n::tr(*key), *key) != 0 || std::strcmp(*key, "Log") == 0;
        CHECK_MESSAGE(translated, *key);
    }
    i18n::clearForTests();
}
