// @component gui
// @purpose   Adapter SystemPort pro macOS: ikona v liste nabidek (NSStatusItem), lokalni notifikace (UNUserNotificationCenter, jen v balicku .app), zamceni relace (com.apple.screenIsLocked) a necinnost (CGEventSource).
// @depends   log
// @thread    gui
//
// Objective-C++ s ARC. Vsechny metody portu vola AppHost na hlavnim vlakne (vlakno GUI = hlavni
// vlakno procesu na macOS). Delegat notifikaci muze byt volan z jineho vlakna, proto udalosti
// jdou pres frontu chranenou zamkem (EventQueue).
#include "system_ports.h"

#include <ithaca/log/log.h>

#import <AppKit/AppKit.h>
#import <CoreGraphics/CoreGraphics.h>
#import <Foundation/Foundation.h>
#import <UserNotifications/UserNotifications.h>

#include <atomic>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace ithaca::gui {
namespace {

// Fronta udalosti sdilena portem, cilem menu a delegatem notifikaci (libovolne vlakno -> GUI).
struct EventQueue {
    std::mutex mutex;
    std::vector<SystemEvent> events;
    std::atomic<bool> locked{false};

    void push(SystemEventKind kind, std::string id = {}) {
        std::lock_guard<std::mutex> lock(mutex);
        events.push_back({kind, std::move(id)});
    }
};

NSString* toNs(const std::string& text) {
    NSString* out = [[NSString alloc] initWithBytes:text.data() length:text.size() encoding:NSUTF8StringEncoding];
    return out != nil ? out : @"";                   // neplatne UTF-8 = prazdny text, ne pad
}

std::string fromNs(NSString* text) {
    const char* raw = text != nil ? [text UTF8String] : nullptr;
    return raw != nullptr ? std::string(raw) : std::string();
}

// Obrazek RGBA8 -> NSImage s vyskou listy nabidek (18 bodu), sablona se nepouziva (barvy zustanou).
NSImage* makeImage(const io::Image& icon) {
    NSBitmapImageRep* rep = [[NSBitmapImageRep alloc] initWithBitmapDataPlanes:nullptr
                                                                    pixelsWide:icon.width
                                                                    pixelsHigh:icon.height
                                                                 bitsPerSample:8
                                                               samplesPerPixel:4
                                                                      hasAlpha:YES
                                                                      isPlanar:NO
                                                                colorSpaceName:NSDeviceRGBColorSpace
                                                                  bitmapFormat:NSBitmapFormatAlphaNonpremultiplied
                                                                   bytesPerRow:icon.width * 4
                                                                  bitsPerPixel:32];
    if (rep == nil || [rep bitmapData] == nullptr) return nil;
    for (int y = 0; y < icon.height; ++y) {
        memcpy([rep bitmapData] + static_cast<size_t>(y) * static_cast<size_t>(icon.width) * 4,
               icon.pixels.data() + static_cast<size_t>(y) * static_cast<size_t>(icon.stride), static_cast<size_t>(icon.width) * 4);
    }
    const CGFloat side = 18.0;
    NSImage* image = [[NSImage alloc] initWithSize:NSMakeSize(side * icon.width / icon.height, side)];
    [image addRepresentation:rep];
    return image;
}

}  // namespace
}  // namespace ithaca::gui

// Cil akci polozek menu ikony: tag polozky = index do ids.
@interface IthacaGuiTrayTarget : NSObject {
@public
    std::shared_ptr<ithaca::gui::EventQueue> queue;
    std::vector<std::string> ids;
}
- (void)selectItem:(id)sender;
@end

@implementation IthacaGuiTrayTarget
- (void)selectItem:(id)sender {
    const NSInteger tag = [(NSMenuItem*)sender tag];
    if (tag >= 0 && static_cast<size_t>(tag) < ids.size() && queue) {
        queue->push(ithaca::gui::SystemEventKind::TrayItemSelected, ids[static_cast<size_t>(tag)]);
    }
}
@end

// Delegat notifikaci: klik na notifikaci -> NotificationClicked; notifikace se ukaze i tehdy, kdyz
// je aplikace v popredi.
@interface IthacaGuiNotificationDelegate : NSObject <UNUserNotificationCenterDelegate> {
@public
    std::shared_ptr<ithaca::gui::EventQueue> queue;
}
@end

@implementation IthacaGuiNotificationDelegate
- (void)userNotificationCenter:(UNUserNotificationCenter*)center
    didReceiveNotificationResponse:(UNNotificationResponse*)response
             withCompletionHandler:(void (^)(void))completionHandler {
    (void)center;
    if ([response.actionIdentifier isEqualToString:UNNotificationDefaultActionIdentifier] && queue) {
        id raw = response.notification.request.content.userInfo[@"ithaca_id"];
        const std::string notification_id = [raw isKindOfClass:[NSString class]] ? ithaca::gui::fromNs((NSString*)raw) : std::string();
        queue->push(ithaca::gui::SystemEventKind::NotificationClicked, notification_id);
    }
    completionHandler();
}
- (void)userNotificationCenter:(UNUserNotificationCenter*)center
       willPresentNotification:(UNNotification*)notification
         withCompletionHandler:(void (^)(UNNotificationPresentationOptions))completionHandler {
    (void)center;
    (void)notification;
    if (@available(macOS 11.0, *)) {
        completionHandler(UNNotificationPresentationOptionBanner | UNNotificationPresentationOptionList |
                          UNNotificationPresentationOptionSound);
    } else {
        completionHandler(UNNotificationPresentationOptionSound);
    }
}
@end

namespace ithaca::gui {
namespace {

class MacSystemPort final : public SystemPort {
public:
    MacSystemPort() : queue_(std::make_shared<EventQueue>()) {
        // Zamceni relace hlasi distribuovane notifikace (jine nez UserNotifications, opravneni netreba).
        // queue:nil = blok bezi na vlakne, ktere notifikaci dorucuje (hlavni beh smycky).
        std::shared_ptr<EventQueue> queue = queue_;
        NSDistributedNotificationCenter* center = [NSDistributedNotificationCenter defaultCenter];
        lock_observer_ = [center addObserverForName:@"com.apple.screenIsLocked"
                                             object:nil
                                              queue:nil
                                         usingBlock:^(NSNotification*) {
                                             queue->locked = true;
                                             queue->push(SystemEventKind::SessionLocked);
                                         }];
        unlock_observer_ = [center addObserverForName:@"com.apple.screenIsUnlocked"
                                               object:nil
                                                queue:nil
                                           usingBlock:^(NSNotification*) {
                                               queue->locked = false;
                                               queue->push(SystemEventKind::SessionUnlocked);
                                           }];
    }

    ~MacSystemPort() override {
        NSDistributedNotificationCenter* center = [NSDistributedNotificationCenter defaultCenter];
        if (lock_observer_ != nil) [center removeObserver:lock_observer_];
        if (unlock_observer_ != nil) [center removeObserver:unlock_observer_];
        hideTray();
        if (notification_delegate_ != nil) [UNUserNotificationCenter currentNotificationCenter].delegate = nil;
    }

    Status showTray(const TrayIcon& tray) override {
        NSImage* image = makeImage(tray.icon);
        if (image == nil) return makeError(ErrorCode::Device, "tray icon: cannot create image");
        if (status_item_ == nil) {
            status_item_ = [[NSStatusBar systemStatusBar] statusItemWithLength:NSVariableStatusItemLength];
            if (status_item_ == nil) return makeError(ErrorCode::Device, "tray icon: status bar refused the item");
        }
        status_item_.button.image = image;
        status_item_.button.toolTip = tray.tooltip.empty() ? nil : toNs(tray.tooltip);

        tray_target_ = [[IthacaGuiTrayTarget alloc] init];
        tray_target_->queue = queue_;
        NSMenu* menu = [[NSMenu alloc] init];
        menu.autoenablesItems = NO;
        for (const TrayMenuItem& item : tray.menu) {
            if (item.separator) {
                [menu addItem:[NSMenuItem separatorItem]];
                continue;
            }
            NSMenuItem* entry = [[NSMenuItem alloc] initWithTitle:toNs(item.label) action:@selector(selectItem:) keyEquivalent:@""];
            entry.target = tray_target_;
            entry.tag = static_cast<NSInteger>(tray_target_->ids.size());
            entry.enabled = item.enabled ? YES : NO;
            entry.state = item.checked ? NSControlStateValueOn : NSControlStateValueOff;
            tray_target_->ids.push_back(item.id);
            [menu addItem:entry];
        }
        status_item_.menu = menu;
        return okStatus();
    }

    void hideTray() override {
        if (status_item_ != nil) [[NSStatusBar systemStatusBar] removeStatusItem:status_item_];
        status_item_ = nil;
        tray_target_ = nil;
    }

    Status showNotification(const SystemNotification& notification) override {
        // UNUserNotificationCenter mimo balicek .app vyhodi vyjimku (proces bez identity balicku).
        NSBundle* bundle = [NSBundle mainBundle];
        if (bundle.bundleIdentifier == nil || ![bundle.bundlePath hasSuffix:@".app"]) {
            return makeError(ErrorCode::Unsupported, "notification: process is not an .app bundle");
        }
        UNUserNotificationCenter* center = [UNUserNotificationCenter currentNotificationCenter];
        if (notification_delegate_ == nil) {
            notification_delegate_ = [[IthacaGuiNotificationDelegate alloc] init];
            notification_delegate_->queue = queue_;
            center.delegate = notification_delegate_;
            // Prvni notifikace se zepta na opravneni; zamitnuti jen zalogujeme (OS notifikace zahodi).
            [center requestAuthorizationWithOptions:(UNAuthorizationOptionAlert | UNAuthorizationOptionSound)
                                  completionHandler:^(BOOL granted, NSError* error) {
                                      if (error != nil) {
                                          LOG_WARN("gui", "notification authorization failed: code %ld", static_cast<long>(error.code));
                                      } else if (!granted) {
                                          LOG_WARN("gui", "notification authorization denied by user");
                                      }
                                  }];
        }
        UNMutableNotificationContent* content = [[UNMutableNotificationContent alloc] init];
        content.title = toNs(notification.title);
        content.body = toNs(notification.body);
        content.sound = [UNNotificationSound defaultSound];
        content.userInfo = @{@"ithaca_id" : toNs(notification.id)};
        // Stejne id nahradi starsi notifikaci; bez id kazda notifikace vlastni identifikator.
        NSString* identifier = notification.id.empty() ? [[NSUUID UUID] UUIDString] : toNs("ithaca." + notification.id);
        UNNotificationRequest* request = [UNNotificationRequest requestWithIdentifier:identifier content:content trigger:nil];
        [center addNotificationRequest:request
                 withCompletionHandler:^(NSError* error) {
                     if (error != nil) LOG_WARN("gui", "notification rejected by OS: code %ld", static_cast<long>(error.code));
                 }];
        return okStatus();
    }

    std::optional<uint64_t> userIdleMilliseconds() const override {
        const double seconds = CGEventSourceSecondsSinceLastEventType(kCGEventSourceStateCombinedSessionState, kCGAnyInputEventType);
        if (!(seconds >= 0.0)) return std::nullopt;   // NaN nebo zaporne = system nehlasi
        return static_cast<uint64_t>(seconds * 1000.0);
    }

    // Pri startu se predpoklada odemcena relace: aplikaci spustil uzivatel v odemcene relaci.
    std::optional<bool> sessionLocked() const override { return queue_->locked.load(); }

    void takeEvents(std::vector<SystemEvent>& out) override {
        std::lock_guard<std::mutex> lock(queue_->mutex);
        out.insert(out.end(), queue_->events.begin(), queue_->events.end());
        queue_->events.clear();
    }

private:
    std::shared_ptr<EventQueue> queue_;
    NSStatusItem* status_item_ = nil;
    IthacaGuiTrayTarget* tray_target_ = nil;
    IthacaGuiNotificationDelegate* notification_delegate_ = nil;
    id lock_observer_ = nil;
    id unlock_observer_ = nil;
};

}  // namespace

std::unique_ptr<SystemPort> makeNativeSystemPort() { return std::make_unique<MacSystemPort>(); }

void activateCurrentProcessWindow() {
    if (NSApp == nil) return;
    [NSApp setActivationPolicy:NSApplicationActivationPolicyRegular];
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
    [NSApp activateIgnoringOtherApps:YES];
#pragma clang diagnostic pop
}

void setProcessApplicationIcon(const io::Image& icon) {
    if (NSApp == nil || !icon.valid() || icon.format != io::PixelFormat::Rgba8) return;
    NSBitmapImageRep* rep = [[NSBitmapImageRep alloc] initWithBitmapDataPlanes:nullptr
                                                                    pixelsWide:icon.width
                                                                    pixelsHigh:icon.height
                                                                 bitsPerSample:8
                                                               samplesPerPixel:4
                                                                      hasAlpha:YES
                                                                      isPlanar:NO
                                                                colorSpaceName:NSDeviceRGBColorSpace
                                                                  bitmapFormat:NSBitmapFormatAlphaNonpremultiplied
                                                                   bytesPerRow:icon.width * 4
                                                                  bitsPerPixel:32];
    if (rep == nil || [rep bitmapData] == nullptr) return;
    for (int y = 0; y < icon.height; ++y) {
        memcpy([rep bitmapData] + static_cast<size_t>(y) * static_cast<size_t>(icon.width) * 4,
               icon.pixels.data() + static_cast<size_t>(y) * static_cast<size_t>(icon.stride),
               static_cast<size_t>(icon.width) * 4);
    }
    NSImage* image = [[NSImage alloc] initWithSize:NSMakeSize(icon.width, icon.height)];
    [image addRepresentation:rep];
    [NSApp setApplicationIconImage:image];
}

}  // namespace ithaca::gui
