// @component gui
// @purpose   Systemova integrace okna: ikona v oznamovaci oblasti, lokalni notifikace se skrytim textu, udalosti okna a relace OS, necinnost uzivatele; port SystemPort pro adaptery OS a testy.
// @depends   core, io
// @thread    gui
//
// Aplikace tyto funkce vola pres gui::AppServices (setTrayIcon, showNotification,
// setSystemEventHandler, systemState, userIdleMilliseconds). SystemPort je rozhrani, za kterym
// stoji adapter OS (macOS, Windows) nebo prazdna implementace (ostatni systemy, skryte okno, beh
// bez okna). Testy podstrci vlastni port pres AppSpec::system_port (gui/fake_system_port.h).
//
// Soukromi notifikaci: uroven (NotificationPrivacy) uplatni AppHost DRIV, nez notifikace dojde k
// portu. Port, a tedy ani operacni system, skryty text nikdy nedostane.
#pragma once

#include <ithaca/core/result.h>
#include <ithaca/io/image.h>

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace ithaca::gui {

// Polozka menu ikony v oznamovaci oblasti.
struct TrayMenuItem {
    std::string id;                  // vraci se v SystemEvent::id po vyberu; u oddelovace se nepouziva
    std::string label;               // text polozky (UTF-8)
    bool enabled = true;
    bool checked = false;            // zatrzeni vedle textu
    bool separator = false;          // vodorovna cara; id a label se ignoruji
};

// Ikona v oznamovaci oblasti (macOS: lista nabidek, Windows: oblast oznameni na hlavnim panelu).
struct TrayIcon {
    io::Image icon;                  // RGBA8, 16 az 256 bodu na stranu (macOS ji zmensi na vysku listy)
    std::string tooltip;             // nejvys kTrayTooltipMaxBytes bajtu UTF-8
    std::vector<TrayMenuItem> menu;  // nejvys kTrayMenuMaxItems polozek; kliknuti na ikonu menu otevre
};

inline constexpr size_t kTrayTooltipMaxBytes = 127;
inline constexpr size_t kTrayMenuMaxItems = 32;

// Kolik textu notifikace smi videt operacni system (a tedy kazdy, kdo vidi obrazovku).
enum class NotificationPrivacy : uint8_t {
    Full = 0,        // titulek i text
    TitleOnly = 1,   // titulek; misto textu generic_body (prazdne = bez textu)
    Generic = 2,     // misto titulku generic_title (prazdne = AppSpec::title), misto textu generic_body
};

// Lokalni notifikace.
struct Notification {
    std::string id;                  // vraci se v SystemEvent::id po kliknuti; nova notifikace se
                                     // stejnym id nahradi starsi (macOS); nejvys 128 bajtu
    std::string title;               // nejvys kNotificationTitleMaxBytes bajtu UTF-8
    std::string body;                // nejvys kNotificationBodyMaxBytes bajtu UTF-8
    NotificationPrivacy privacy = NotificationPrivacy::Full;
    std::string generic_title;       // nahrada titulku pri Generic
    std::string generic_body;        // nahrada textu pri TitleOnly a Generic
};

inline constexpr size_t kNotificationIdMaxBytes = 128;
inline constexpr size_t kNotificationTitleMaxBytes = 256;
inline constexpr size_t kNotificationBodyMaxBytes = 2048;

// Notifikace po uplatneni urovne soukromi: jen to, co smi videt operacni system.
struct SystemNotification {
    std::string id;
    std::string title;
    std::string body;
};

// Druh systemove udalosti.
enum class SystemEventKind : uint8_t {
    WindowFocusGained = 0,
    WindowFocusLost = 1,
    WindowMinimized = 2,
    WindowRestored = 3,              // z minimalizace zpet
    SessionLocked = 4,               // uzivatel zamkl relaci OS (macOS com.apple.screenIsLocked, Windows WTS_SESSION_LOCK)
    SessionUnlocked = 5,
    TrayItemSelected = 6,            // id = TrayMenuItem::id
    NotificationClicked = 7,         // id = Notification::id
};

struct SystemEvent {
    SystemEventKind kind = SystemEventKind::WindowFocusGained;
    std::string id;                  // jen u TrayItemSelected a NotificationClicked
};

// Obsluha udalosti. Vola se na vlakne GUI na zacatku snimku (AppHost::frame, krok 1).
using SystemEventHandler = std::function<void(const SystemEvent&)>;

// Okamzity stav okna a relace OS.
struct SystemState {
    bool window_focused = false;
    bool window_minimized = false;
    bool window_visible = false;
    // Zamcena relace OS. nullopt = system zamceni nehlasi (Linux, skryte okno, beh bez okna) -
    // zamek aplikace pak nesmi predpokladat "odemceno".
    std::optional<bool> session_locked;
};

// Port systemove integrace. Implementace: adapter macOS (system_macos.mm), Windows
// (system_windows.cpp), prazdny port (ostatni systemy, skryte okno, beh bez okna) a FakeSystemPort.
// Vsechny metody vola AppHost na vlakne GUI.
class SystemPort {
public:
    virtual ~SystemPort() = default;

    // Ukaze nebo zmeni ikonu v oznamovaci oblasti. Vstup uz je overeny (AppHost).
    // Chyba: Unsupported (system ikonu nema), Device (OS ikonu odmitl).
    virtual Status showTray(const TrayIcon& tray) = 0;
    // Odebere ikonu. Bez ikony nic nedela. Chybu nehlasi.
    virtual void hideTray() = 0;
    // Ukaze notifikaci (text uz je skryty podle urovne soukromi).
    // Chyba: Unsupported (macOS mimo balicek .app, Linux), Device (OS notifikaci odmitl).
    virtual Status showNotification(const SystemNotification& notification) = 0;
    // Doba od posledniho vstupu uzivatele (mys, klavesnice) v celem systemu, ne jen v okne.
    // nullopt = system to nehlasi. Chybu nehlasi.
    virtual std::optional<uint64_t> userIdleMilliseconds() const = 0;
    // Zamcena relace OS; nullopt = system zamceni nehlasi. Chybu nehlasi.
    virtual std::optional<bool> sessionLocked() const = 0;
    // Prida do `out` udalosti od minuleho volani (vyber v menu ikony, klik na notifikaci, zamceni a
    // odemceni relace). Udalosti okna (fokus, minimalizace) hlasi AppHost sam. Chybu nehlasi.
    virtual void takeEvents(std::vector<SystemEvent>& out) = 0;
};

}  // namespace ithaca::gui
