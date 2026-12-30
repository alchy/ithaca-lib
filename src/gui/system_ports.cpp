// @component gui
// @purpose   Prazdny port systemove integrace a pravidla nad portem (kontrola ikony, skryti textu notifikace podle urovne soukromi).
// @depends   -
// @thread    gui
#include "system_ports.h"

#include <set>

namespace ithaca::gui {

namespace {

// Port pro systemy bez adapteru, skryte okno a beh bez okna.
class NullSystemPort final : public SystemPort {
public:
    Status showTray(const TrayIcon&) override { return makeError(ErrorCode::Unsupported, "tray icon: not supported here"); }
    void hideTray() override {}
    Status showNotification(const SystemNotification&) override {
        return makeError(ErrorCode::Unsupported, "notification: not supported here");
    }
    std::optional<uint64_t> userIdleMilliseconds() const override { return std::nullopt; }
    std::optional<bool> sessionLocked() const override { return std::nullopt; }
    void takeEvents(std::vector<SystemEvent>&) override {}
};

}  // namespace

std::unique_ptr<SystemPort> makeNullSystemPort() { return std::make_unique<NullSystemPort>(); }

#if !defined(__APPLE__)
void activateCurrentProcessWindow() {}
void setProcessApplicationIcon(const io::Image&) {}
#endif

#if !defined(__APPLE__) && !defined(_WIN32)
// Linux a ostatni: adapter zatim neni (tray pres StatusNotifierItem a notifikace pres D-Bus by
// potrebovaly dalsi zavislost); aplikace dostane Unsupported a zachova se podle toho.
std::unique_ptr<SystemPort> makeNativeSystemPort() { return makeNullSystemPort(); }
#endif

Status validateTrayIcon(const TrayIcon& tray) {
    const io::Image& icon = tray.icon;
    if (!icon.valid() || icon.format != io::PixelFormat::Rgba8) {
        return makeError(ErrorCode::InvalidArgument, "tray icon: image must be valid RGBA8");
    }
    if (icon.width < 16 || icon.height < 16 || icon.width > 256 || icon.height > 256) {
        return makeError(ErrorCode::InvalidArgument, "tray icon: image must be 16 to 256 pixels per side");
    }
    if (tray.tooltip.size() > kTrayTooltipMaxBytes) return makeError(ErrorCode::InvalidArgument, "tray icon: tooltip too long");
    if (tray.menu.size() > kTrayMenuMaxItems) return makeError(ErrorCode::InvalidArgument, "tray icon: too many menu items");
    std::set<std::string> ids;
    for (const TrayMenuItem& item : tray.menu) {
        if (item.separator) continue;
        if (item.id.empty() || item.label.empty()) return makeError(ErrorCode::InvalidArgument, "tray icon: menu item needs id and label");
        if (item.label.size() > kNotificationTitleMaxBytes) return makeError(ErrorCode::InvalidArgument, "tray icon: menu label too long");
        if (!ids.insert(item.id).second) return makeError(ErrorCode::InvalidArgument, "tray icon: duplicate menu item id");
    }
    return okStatus();
}

Result<SystemNotification> applyNotificationPrivacy(const Notification& notification, const std::string& app_title) {
    if (notification.id.size() > kNotificationIdMaxBytes) return makeError(ErrorCode::InvalidArgument, "notification: id too long");
    SystemNotification out;
    out.id = notification.id;
    switch (notification.privacy) {
        case NotificationPrivacy::Full:
            out.title = notification.title;
            out.body = notification.body;
            break;
        case NotificationPrivacy::TitleOnly:
            out.title = notification.title;
            out.body = notification.generic_body;
            break;
        case NotificationPrivacy::Generic:
        default:                                     // neznama hodnota = nejprisnejsi uroven
            out.title = notification.generic_title;
            out.body = notification.generic_body;
            break;
    }
    if (out.title.empty()) out.title = app_title;
    if (out.title.empty()) return makeError(ErrorCode::InvalidArgument, "notification: empty title");
    if (out.title.size() > kNotificationTitleMaxBytes) return makeError(ErrorCode::InvalidArgument, "notification: title too long");
    if (out.body.size() > kNotificationBodyMaxBytes) return makeError(ErrorCode::InvalidArgument, "notification: body too long");
    return out;
}

}  // namespace ithaca::gui
