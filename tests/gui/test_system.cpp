// @component gui-tests
// @purpose   Test systemove integrace pres AppServices nad falesnym portem (bez okna): ikona v oznamovaci oblasti, skryti textu notifikace podle urovne soukromi, udalosti okna a relace OS, necinnost, prazdny port.
// @depends   gui, view, log
// @thread    gui
//
// Zadny test nic neukazuje: beh bez okna a FakeSystemPort (gui/fake_system_port.h).
#include <doctest.h>

#include "gui_test_app.h"
#include "system_ports.h"

#include <ithaca/gui/app.h>
#include <ithaca/gui/fake_system_port.h>
#include <ithaca/log/log.h>
#include <ithaca/view/app.h>
#include <ithaca/view/ui.h>

#include <memory>
#include <string>
#include <vector>

using namespace ithaca;

namespace {

// Aplikace, ktera jen drzi sluzby a zaznamenava systemove udalosti.
struct SystemApp final : view::IApp {
    explicit SystemApp(gui::AppServices& s) : services(s) {
        services.setSystemEventHandler([this](const gui::SystemEvent& event) { events.push_back(event); });
    }
    void draw(view::Ui&) override {}
    gui::AppServices& services;
    std::vector<gui::SystemEvent> events;
};

struct Fixture {
    gui_test::TempDir dir;
    std::shared_ptr<gui::FakeSystemPort> port = std::make_shared<gui::FakeSystemPort>();
    SystemApp* app = nullptr;
    std::unique_ptr<gui::AppHost> host;

    explicit Fixture(bool with_port = true) {
        gui::AppSpec spec = gui_test::testSpec(dir, true);
        if (with_port) spec.system_port = port;
        Result<std::unique_ptr<gui::AppHost>> opened = gui::AppHost::open(spec, [this](gui::AppServices& services) {
            auto made = std::make_unique<SystemApp>(services);
            app = made.get();
            return made;
        });
        REQUIRE(opened.ok());
        host = opened.take();
    }
};

io::Image icon(int side) {
    io::Image image;
    image.width = side;
    image.height = side;
    image.stride = side * 4;
    image.pixels.assign(static_cast<size_t>(side * side * 4), 0x80);
    return image;
}

}  // namespace

TEST_CASE("system: ikona v oznamovaci oblasti se overi a menu vraci id polozky") {
    Fixture f;
    gui::TrayIcon tray;
    tray.icon = icon(32);
    tray.tooltip = "Ithaca";
    tray.menu = {{"open", "Otevrit"}, {"", "", true, false, true}, {"quit", "Konec"}};
    REQUIRE(f.app->services.setTrayIcon(tray).ok());
    REQUIRE(f.port->tray.has_value());
    CHECK(f.port->tray->menu.size() == 3);

    // Vyber polozky prijde jako udalost v dalsim snimku.
    f.port->pending.push_back({gui::SystemEventKind::TrayItemSelected, "quit"});
    f.host->frame();
    REQUIRE(f.app->events.size() == 1);
    CHECK(f.app->events[0].kind == gui::SystemEventKind::TrayItemSelected);
    CHECK(f.app->events[0].id == "quit");

    f.app->services.removeTrayIcon();
    CHECK_FALSE(f.port->tray.has_value());

    // Neplatne vstupy port vubec neuvidi.
    const int shows = f.port->tray_shows;
    gui::TrayIcon bad = tray;
    bad.icon = icon(8);
    CHECK(f.app->services.setTrayIcon(bad).code == ErrorCode::InvalidArgument);
    bad = tray;
    bad.menu.push_back({"open", "Znovu"});
    CHECK(f.app->services.setTrayIcon(bad).code == ErrorCode::InvalidArgument);   // zdvojene id
    bad = tray;
    bad.menu.push_back({"", "Bez id"});
    CHECK(f.app->services.setTrayIcon(bad).code == ErrorCode::InvalidArgument);
    bad = tray;
    bad.tooltip.assign(gui::kTrayTooltipMaxBytes + 1, 'x');
    CHECK(f.app->services.setTrayIcon(bad).code == ErrorCode::InvalidArgument);
    bad = tray;
    bad.menu.assign(gui::kTrayMenuMaxItems + 1, gui::TrayMenuItem{"", "", true, false, true});
    CHECK(f.app->services.setTrayIcon(bad).code == ErrorCode::InvalidArgument);
    CHECK(f.port->tray_shows == shows);

    // Chybu portu sluzba vrati beze zmeny.
    f.port->tray_result = makeError(ErrorCode::Device, "tray refused");
    CHECK(f.app->services.setTrayIcon(tray).code == ErrorCode::Device);
}

TEST_CASE("system: notifikace - OS dostane jen text povoleny urovni soukromi") {
    Fixture f;
    gui::Notification n;
    n.id = "chat-7";
    n.title = "Alice";
    n.body = "tajna zprava";
    n.generic_title = "Nova zprava";
    n.generic_body = "Otevrete aplikaci";

    n.privacy = gui::NotificationPrivacy::Full;
    REQUIRE(f.app->services.showNotification(n).ok());
    n.privacy = gui::NotificationPrivacy::TitleOnly;
    REQUIRE(f.app->services.showNotification(n).ok());
    n.privacy = gui::NotificationPrivacy::Generic;
    REQUIRE(f.app->services.showNotification(n).ok());
    n.generic_title.clear();
    n.generic_body.clear();
    REQUIRE(f.app->services.showNotification(n).ok());

    REQUIRE(f.port->notifications.size() == 4);
    CHECK(f.port->notifications[0].title == "Alice");
    CHECK(f.port->notifications[0].body == "tajna zprava");
    CHECK(f.port->notifications[1].title == "Alice");
    CHECK(f.port->notifications[1].body == "Otevrete aplikaci");
    CHECK(f.port->notifications[2].title == "Nova zprava");
    CHECK(f.port->notifications[2].body == "Otevrete aplikaci");
    CHECK(f.port->notifications[3].title == "ithaca-lib gui test");   // AppSpec::title
    CHECK(f.port->notifications[3].body.empty());
    for (const gui::SystemNotification& shown : f.port->notifications) CHECK(shown.id == "chat-7");
    for (size_t i = 1; i < f.port->notifications.size(); ++i) {
        CHECK(f.port->notifications[i].body.find("tajna") == std::string::npos);
    }

    // Neznama uroven = nejprisnejsi.
    n.privacy = static_cast<gui::NotificationPrivacy>(9);
    n.generic_body = "obecne";
    REQUIRE(f.app->services.showNotification(n).ok());
    CHECK(f.port->notifications.back().body == "obecne");
    CHECK(f.port->notifications.back().title != "Alice");

    // Prilis dlouhe vstupy a chyba portu.
    gui::Notification longer = n;
    longer.privacy = gui::NotificationPrivacy::Full;
    longer.body.assign(gui::kNotificationBodyMaxBytes + 1, 'x');
    CHECK(f.app->services.showNotification(longer).code == ErrorCode::InvalidArgument);
    longer = n;
    longer.id.assign(gui::kNotificationIdMaxBytes + 1, 'i');
    CHECK(f.app->services.showNotification(longer).code == ErrorCode::InvalidArgument);
    f.port->notification_result = makeError(ErrorCode::Unsupported, "no bundle");
    CHECK(f.app->services.showNotification(n).code == ErrorCode::Unsupported);

    // Klik na notifikaci: udalost s id a okno je zase videt.
    f.app->services.setWindowVisible(false);
    CHECK_FALSE(f.app->services.systemState().window_visible);
    f.port->pending.push_back({gui::SystemEventKind::NotificationClicked, "chat-7"});
    f.host->frame();
    REQUIRE(f.app->events.size() == 1);
    CHECK(f.app->events[0].kind == gui::SystemEventKind::NotificationClicked);
    CHECK(f.app->events[0].id == "chat-7");
    CHECK(f.app->services.systemState().window_visible);
}

TEST_CASE("system: zamceni relace, fokus, minimalizace a necinnost") {
    Fixture f;
    CHECK(f.app->services.systemState().session_locked == std::optional<bool>(false));
    CHECK_FALSE(f.app->services.userIdleMilliseconds().has_value());
    f.port->idle_ms = 61000;
    CHECK(f.app->services.userIdleMilliseconds() == std::optional<uint64_t>(61000));

    f.port->setLocked(true);
    f.host->injectSystemEvent({gui::SystemEventKind::WindowFocusGained, {}});
    f.host->injectSystemEvent({gui::SystemEventKind::WindowMinimized, {}});
    f.host->frame();
    gui::SystemState state = f.app->services.systemState();
    CHECK(state.session_locked == std::optional<bool>(true));
    CHECK(state.window_focused);
    CHECK(state.window_minimized);
    REQUIRE(f.app->events.size() == 3);
    // Udalosti okna (SDL a vstrik) jdou pred udalostmi portu.
    CHECK(f.app->events[0].kind == gui::SystemEventKind::WindowFocusGained);
    CHECK(f.app->events[1].kind == gui::SystemEventKind::WindowMinimized);
    CHECK(f.app->events[2].kind == gui::SystemEventKind::SessionLocked);

    f.port->setLocked(false);
    f.host->injectSystemEvent({gui::SystemEventKind::WindowRestored, {}});
    f.host->injectSystemEvent({gui::SystemEventKind::WindowFocusLost, {}});
    f.host->frame();
    state = f.app->services.systemState();
    CHECK(state.session_locked == std::optional<bool>(false));
    CHECK_FALSE(state.window_focused);
    CHECK_FALSE(state.window_minimized);
    CHECK(f.app->events.back().kind == gui::SystemEventKind::SessionUnlocked);

    // Zrusena obsluha: udalosti se zahodi, stav se dal promita.
    f.app->services.setSystemEventHandler(nullptr);
    const size_t before = f.app->events.size();
    f.port->setLocked(true);
    f.host->frame();
    CHECK(f.app->events.size() == before);
    CHECK(f.app->services.systemState().session_locked == std::optional<bool>(true));
}

TEST_CASE("system: beh bez okna bez portu - prazdny port, nic se neukaze") {
    Fixture f(false);
    gui::TrayIcon tray;
    tray.icon = icon(16);
    CHECK(f.app->services.setTrayIcon(tray).code == ErrorCode::Unsupported);
    gui::Notification n;
    n.title = "x";
    CHECK(f.app->services.showNotification(n).code == ErrorCode::Unsupported);
    CHECK_FALSE(f.app->services.userIdleMilliseconds().has_value());
    const gui::SystemState state = f.app->services.systemState();
    CHECK_FALSE(state.session_locked.has_value());   // zamek aplikace nesmi predpokladat "odemceno"
    CHECK_FALSE(state.window_visible);
    f.app->services.removeTrayIcon();                 // bez ikony nic nedela

    // Vstriknuta udalost projde i bez portu (testy aplikaci).
    f.host->injectSystemEvent({gui::SystemEventKind::SessionLocked, {}});
    f.host->frame();
    REQUIRE(f.app->events.size() == 1);
    CHECK(f.app->services.systemState().session_locked == std::optional<bool>(true));
}

TEST_CASE("system: vychozi AppServices bez prepisu = nepodporovano") {
    // Cizi implementace sluzeb (napr. starsi testovaci dvojnik) nove metody nemusi prepsat.
    // Obrazky a renderer si pujci od skutecneho hostitele bez okna.
    Fixture f(false);
    struct MinimalServices final : gui::AppServices {
        explicit MinimalServices(gui::AppServices& real) : real_(real) {}
        void setTitle(const std::string&) override {}
        void requestQuit() override {}
        Status openUrl(const std::string&) override { return okStatus(); }
        Status revealInFileManager(const std::string&) override { return okStatus(); }
        void setClipboardText(const std::string&) override {}
        view::Dialogs& dialogs() override { return dialogs_; }
        gui::Images& images() override { return real_.images(); }
        void defer(std::function<void()>) override {}
        void requestScreenshot(const std::string&) override {}
        void setFramePacing(const gui::FramePacing&) override {}
        void setWindowSize(int, int) override {}
        view::Vec windowSize() const override { return {}; }
        float pixelScale() const override { return 1.f; }
        render::IRenderer& renderer() override { return real_.renderer(); }
        gui::AppServices& real_;
        testkit::FakeDialogs dialogs_;
    } services(f.app->services);
    CHECK(services.setTrayIcon({}).code == ErrorCode::Unsupported);
    CHECK(services.showNotification({}).code == ErrorCode::Unsupported);
    CHECK_FALSE(services.userIdleMilliseconds().has_value());
    CHECK_FALSE(services.systemState().session_locked.has_value());
    services.setSystemEventHandler([](const gui::SystemEvent&) {});
    services.setWindowVisible(true);
    services.removeTrayIcon();
}

TEST_CASE("system: pravidla nad portem primo") {
    gui::Notification n;
    n.privacy = gui::NotificationPrivacy::Full;
    CHECK(gui::applyNotificationPrivacy(n, "").error().code == ErrorCode::InvalidArgument);   // bez titulku
    Result<gui::SystemNotification> out = gui::applyNotificationPrivacy(n, "App");
    REQUIRE(out.ok());
    CHECK(out.value().title == "App");
    gui::TrayIcon tray;
    CHECK(gui::validateTrayIcon(tray).code == ErrorCode::InvalidArgument);   // prazdny obrazek
    tray.icon = icon(256);
    CHECK(gui::validateTrayIcon(tray).ok());
    tray.icon = icon(257);
    CHECK(gui::validateTrayIcon(tray).code == ErrorCode::InvalidArgument);
}

TEST_CASE("system: nativni adapter vznikne a zanikne bez cehokoli viditelneho") {
    // Jen dotazy, ktere nic neukazuji: ikonu ani notifikaci test nevola (krome macOS, kde proces
    // testu neni balicek .app a notifikace se proto odmitne drive, nez by dosla k OS).
    std::unique_ptr<gui::SystemPort> port = gui::makeNativeSystemPort();
    REQUIRE(port != nullptr);
    std::vector<gui::SystemEvent> events;
    port->takeEvents(events);
    CHECK(events.empty());
#if defined(__APPLE__) || defined(_WIN32)
    CHECK(port->userIdleMilliseconds().has_value());
#else
    CHECK_FALSE(port->userIdleMilliseconds().has_value());
    CHECK_FALSE(port->sessionLocked().has_value());
#endif
#if defined(__APPLE__)
    CHECK(port->sessionLocked() == std::optional<bool>(false));
    CHECK(port->showNotification({"id", "titulek", "text"}).code == ErrorCode::Unsupported);
#endif
    port->hideTray();                                 // bez ikony nic nedela
}

namespace {

// Kopie ukazky z docs/api/gui.md (oddil Systemova integrace).
// Aplikace s ikonou v oznamovaci oblasti, zavrenim do ikony a zamkem pri zamceni relace OS nebo
// po minute necinnosti.
class TrayApp final : public ithaca::view::IApp {
public:
    explicit TrayApp(ithaca::gui::AppServices& services, ithaca::io::Image icon) : services_(services) {
        ithaca::gui::TrayIcon tray;
        tray.icon = std::move(icon);                   // RGBA8, 16..256 bodu
        tray.tooltip = "Ukazka";
        tray.menu = {{"show", "Otevrit"}, {"", "", true, false, true}, {"quit", "Konec"}};
        const ithaca::Status shown = services_.setTrayIcon(tray);
        // Bez ikony (Linux, beh bez okna) se okno pri zavreni neskryva, ale zavre.
        tray_available_ = shown.ok();
        if (!shown.ok()) LOG_WARN("app", "no tray icon: %s", ithaca::errorText(shown).c_str());
        services_.setSystemEventHandler([this](const ithaca::gui::SystemEvent& event) { onSystemEvent(event); });
    }

    bool allowClose() override {
        if (!tray_available_) return true;
        services_.setWindowVisible(false);             // zavreni = jen skryti do ikony
        return false;
    }
    bool quitRequested() const override { return quit_; }
    bool locked() const { return locked_; }

    void onFrameBegin(const ithaca::view::FrameInfo&) override {
        const std::optional<uint64_t> idle = services_.userIdleMilliseconds();
        // nullopt = system necinnost nehlasi: zamknout bezpecne (fail-closed).
        if (!idle || *idle >= 60000) locked_ = true;
    }
    void draw(ithaca::view::Ui& ui) override { ui.text(locked_ ? "Zamceno" : "Odemceno"); }

    // Notifikace bez obsahu zpravy: OS uvidi jen obecny titulek a text.
    void notifyNewMessage(const std::string& sender, const std::string& text) {
        ithaca::gui::Notification n;
        n.id = "message";
        n.title = sender;
        n.body = text;
        n.privacy = ithaca::gui::NotificationPrivacy::Generic;
        n.generic_title = "Nova zprava";
        n.generic_body = "Otevrete aplikaci";
        const ithaca::Status shown = services_.showNotification(n);
        if (!shown.ok()) LOG_WARN("app", "notification not shown: %s", ithaca::errorText(shown).c_str());
    }

private:
    void onSystemEvent(const ithaca::gui::SystemEvent& event) {
        using Kind = ithaca::gui::SystemEventKind;
        if (event.kind == Kind::SessionLocked) locked_ = true;
        if (event.kind == Kind::TrayItemSelected && event.id == "show") services_.setWindowVisible(true);
        if (event.kind == Kind::TrayItemSelected && event.id == "quit") quit_ = true;
        // NotificationClicked: okno uz ukazala knihovna; tady by se otevrela konverzace event.id.
    }

    ithaca::gui::AppServices& services_;
    bool tray_available_ = false;
    bool locked_ = false;
    bool quit_ = false;
};

}  // namespace

TEST_CASE("system: ukazka TrayApp z dokumentace") {
    gui_test::TempDir dir;
    auto port = std::make_shared<gui::FakeSystemPort>();
    gui::AppSpec spec = gui_test::testSpec(dir, true);
    port->idle_ms = 0;                                  // jinak ukazka zamkne hned (nullopt = fail-closed)
    spec.system_port = port;
    TrayApp* app = nullptr;
    Result<std::unique_ptr<gui::AppHost>> opened = gui::AppHost::open(spec, [&](gui::AppServices& services) {
        auto made = std::make_unique<TrayApp>(services, icon(32));
        app = made.get();
        return made;
    });
    REQUIRE(opened.ok());
    std::unique_ptr<gui::AppHost> host = opened.take();
    REQUIRE(port->tray.has_value());

    host->injectCloseRequest();                         // zavreni = skryti do ikony
    CHECK(host->frame());
    CHECK_FALSE(host->services().systemState().window_visible);
    port->pending.push_back({gui::SystemEventKind::TrayItemSelected, "show"});
    CHECK(host->frame());
    CHECK(host->services().systemState().window_visible);

    app->notifyNewMessage("Alice", "tajna zprava");
    REQUIRE(port->notifications.size() == 1);
    CHECK(port->notifications[0].title == "Nova zprava");
    CHECK(port->notifications[0].body == "Otevrete aplikaci");

    CHECK_FALSE(app->locked());
    port->idle_ms = 60000;
    CHECK(host->frame());
    CHECK(app->locked());

    port->pending.push_back({gui::SystemEventKind::TrayItemSelected, "quit"});
    host->frame();
    CHECK_FALSE(host->frame());
}
