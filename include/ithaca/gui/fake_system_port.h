// @component gui
// @purpose   Falesny port systemove integrace pro testy: zaznamena ikonu a notifikace, ktere by sly do OS, a vyda podstrcene udalosti, necinnost a zamceni relace.
// @depends   -
// @thread    gui
//
// Pouziti v testu (nic se neukaze, zadny dotaz na opravneni):
//   auto port = std::make_shared<ithaca::gui::FakeSystemPort>();
//   spec.system_port = port;                 // AppSpec; funguje i pri behu bez okna
//   ... services.showNotification(n) ...
//   CHECK(port->notifications.back().body == "");   // co by videl OS
#pragma once

#include <ithaca/gui/system.h>

#include <optional>
#include <vector>

namespace ithaca::gui {

class FakeSystemPort final : public SystemPort {
public:
    // ---- co by videl operacni system --------------------------------------------------------------
    std::optional<TrayIcon>         tray;            // prave zobrazena ikona (nullopt = zadna)
    int                             tray_shows = 0;  // pocet volani showTray
    std::vector<SystemNotification> notifications;   // vsechny notifikace v poradi

    // ---- co test podstrci ------------------------------------------------------------------------
    Status                  tray_result = okStatus();          // vysledek showTray
    Status                  notification_result = okStatus();  // vysledek showNotification
    std::optional<uint64_t> idle_ms;                           // vysledek userIdleMilliseconds
    std::optional<bool>     locked = false;                    // vysledek sessionLocked
    std::vector<SystemEvent> pending;                          // vyda je pristi takeEvents

    // "Uzivatel zamkl / odemkl relaci OS": zmeni stav a prida udalost. Vlakno: GUI (test).
    void setLocked(bool value) {
        locked = value;
        pending.push_back({value ? SystemEventKind::SessionLocked : SystemEventKind::SessionUnlocked, {}});
    }

    Status showTray(const TrayIcon& icon) override {
        ++tray_shows;
        if (tray_result.ok()) tray = icon;
        return tray_result;
    }
    void hideTray() override { tray.reset(); }
    Status showNotification(const SystemNotification& notification) override {
        if (notification_result.ok()) notifications.push_back(notification);
        return notification_result;
    }
    std::optional<uint64_t> userIdleMilliseconds() const override { return idle_ms; }
    std::optional<bool> sessionLocked() const override { return locked; }
    void takeEvents(std::vector<SystemEvent>& out) override {
        out.insert(out.end(), pending.begin(), pending.end());
        pending.clear();
    }
};

}  // namespace ithaca::gui
