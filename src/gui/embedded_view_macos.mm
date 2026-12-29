// @component gui
// @purpose   macOS Metal implementace EmbeddedView: izolovany NSView/CAMetalLayer hostitel pro AUv3 / AU / VST3 (-fapplication-extension safe).
// @depends   core, log, util, io, view, render_api
// @thread    gui
//
// Objective-C++ s ARC, prisne bezpecne pro -fapplication-extension (zadne NSApplication / NSApp,
// NSStatusBar, UNUserNotificationCenter ani NSWorkspace). Kazda instance EmbeddedView vlastni svuj
// ImGuiContext*, GuiContextState, MetalRenderer, ImageStore, UiShared, ImGuiUi a MTLCommandQueue,
// takze vice otevrenych pluginu v jednom DAW procesu se nijak neovlivnuje.
#include "dialog_results.h"
#include "fonts.h"
#include "gui_context.h"
#include "imgui_ui.h"
#include "input_map.h"
#include "metal_renderer.h"
#include "theme_internal.h"

#include <ithaca/core/result.h>
#include <ithaca/gui/embedded_view.h>
#include <ithaca/gui/images.h>
#include <ithaca/gui/texts.h>
#include <ithaca/gui/theme.h>
#include <ithaca/io/image.h>
#include <ithaca/io/native_vfs.h>
#include <ithaca/log/log.h>
#include <ithaca/render/renderer.h>
#include <ithaca/util/config_dir.h>
#include <ithaca/util/utf8_path.h>
#include <ithaca/view/app.h>
#include <ithaca/view/dialogs.h>
#include <ithaca/view/geometry.h>
#include <ithaca/view/input.h>

#include <imgui.h>
#include <imgui_impl_metal.h>

#import <AppKit/AppKit.h>
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#import <QuartzCore/CADisplayLink.h>
#import <QuartzCore/CAMetalLayer.h>
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>

#include <algorithm>
#include <cfloat>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <system_error>
#include <vector>

namespace ithaca::gui {
struct EmbeddedMacHost;
}

// Oddeleny cil casovace / CADisplayLink zabranuje retain cyklu s NSView.
@interface IthacaEmbeddedTimerTarget : NSObject {
@public
    ithaca::gui::EmbeddedMacHost* impl;
}
- (void)onTick:(id)sender;
@end

// Dceriny NSView nad CAMetalLayer s plnou podporou vstupu a NSTextInputClient.
@interface IthacaEmbeddedMetalView : NSView <NSTextInputClient> {
@public
    ithaca::gui::EmbeddedMacHost* impl;
@private
    NSTrackingArea* _trackingArea;
    NSWindow*       _observedWindow;
    NSString*       _markedText;
    NSRange         _markedRange;
    NSRange         _selectedRange;
}
- (void)detachNotifications;
@end

namespace ithaca::gui {

namespace {

using Clock = std::chrono::steady_clock;

float millisecondsSince(Clock::time_point start) {
    return std::chrono::duration<float, std::milli>(Clock::now() - start).count();
}

NSString* toNs(const std::string& text) {
    NSString* out = [[NSString alloc] initWithBytes:text.data() length:text.size() encoding:NSUTF8StringEncoding];
    return out != nil ? out : @"";
}

std::string fromNs(NSString* text) {
    const char* raw = text != nil ? [text UTF8String] : nullptr;
    return raw != nullptr ? std::string(raw) : std::string();
}

std::string readPasteboardText() {
    @autoreleasepool {
        NSPasteboard* pb = [NSPasteboard generalPasteboard];
        NSString* str = [pb stringForType:NSPasteboardTypeString];
        return fromNs(str);
    }
}

void writePasteboardText(const std::string& text, bool sensitive) {
    @autoreleasepool {
        NSPasteboard* pb = [NSPasteboard generalPasteboard];
        [pb clearContents];
        [pb setString:toNs(text) forType:NSPasteboardTypeString];
        if (sensitive && !text.empty()) {
            NSData* empty = [NSData data];
            [pb setData:empty forType:@"org.nspasteboard.ConcealedType"];
            [pb setData:empty forType:@"org.nspasteboard.TransientType"];
        }
    }
}

// Prevod virtualniho kodu klavesy macOS (ANSI kVK_*) na ImGuiKey bez zavislosti na Carbon.
ImGuiKey macKeyCodeToImGuiKey(unsigned short key_code) {
    switch (key_code) {
        case 0x00: return ImGuiKey_A;
        case 0x0B: return ImGuiKey_B;
        case 0x08: return ImGuiKey_C;
        case 0x02: return ImGuiKey_D;
        case 0x0E: return ImGuiKey_E;
        case 0x03: return ImGuiKey_F;
        case 0x05: return ImGuiKey_G;
        case 0x04: return ImGuiKey_H;
        case 0x22: return ImGuiKey_I;
        case 0x26: return ImGuiKey_J;
        case 0x28: return ImGuiKey_K;
        case 0x25: return ImGuiKey_L;
        case 0x2E: return ImGuiKey_M;
        case 0x2D: return ImGuiKey_N;
        case 0x1F: return ImGuiKey_O;
        case 0x23: return ImGuiKey_P;
        case 0x0C: return ImGuiKey_Q;
        case 0x0F: return ImGuiKey_R;
        case 0x01: return ImGuiKey_S;
        case 0x11: return ImGuiKey_T;
        case 0x20: return ImGuiKey_U;
        case 0x09: return ImGuiKey_V;
        case 0x0D: return ImGuiKey_W;
        case 0x07: return ImGuiKey_X;
        case 0x10: return ImGuiKey_Y;
        case 0x06: return ImGuiKey_Z;

        case 0x1D: return ImGuiKey_0;
        case 0x12: return ImGuiKey_1;
        case 0x13: return ImGuiKey_2;
        case 0x14: return ImGuiKey_3;
        case 0x15: return ImGuiKey_4;
        case 0x17: return ImGuiKey_5;
        case 0x16: return ImGuiKey_6;
        case 0x1A: return ImGuiKey_7;
        case 0x1C: return ImGuiKey_8;
        case 0x19: return ImGuiKey_9;

        case 0x52: return ImGuiKey_Keypad0;
        case 0x53: return ImGuiKey_Keypad1;
        case 0x54: return ImGuiKey_Keypad2;
        case 0x55: return ImGuiKey_Keypad3;
        case 0x56: return ImGuiKey_Keypad4;
        case 0x57: return ImGuiKey_Keypad5;
        case 0x58: return ImGuiKey_Keypad6;
        case 0x59: return ImGuiKey_Keypad7;
        case 0x5B: return ImGuiKey_Keypad8;
        case 0x5C: return ImGuiKey_Keypad9;
        case 0x41: return ImGuiKey_KeypadDecimal;
        case 0x4B: return ImGuiKey_KeypadDivide;
        case 0x43: return ImGuiKey_KeypadMultiply;
        case 0x4E: return ImGuiKey_KeypadSubtract;
        case 0x45: return ImGuiKey_KeypadAdd;
        case 0x4C: return ImGuiKey_KeypadEnter;
        case 0x51: return ImGuiKey_KeypadEqual;

        case 0x7A: return ImGuiKey_F1;
        case 0x78: return ImGuiKey_F2;
        case 0x63: return ImGuiKey_F3;
        case 0x76: return ImGuiKey_F4;
        case 0x60: return ImGuiKey_F5;
        case 0x61: return ImGuiKey_F6;
        case 0x62: return ImGuiKey_F7;
        case 0x64: return ImGuiKey_F8;
        case 0x65: return ImGuiKey_F9;
        case 0x6D: return ImGuiKey_F10;
        case 0x67: return ImGuiKey_F11;
        case 0x6F: return ImGuiKey_F12;

        case 0x31: return ImGuiKey_Space;
        case 0x24: return ImGuiKey_Enter;
        case 0x35: return ImGuiKey_Escape;
        case 0x30: return ImGuiKey_Tab;
        case 0x33: return ImGuiKey_Backspace;
        case 0x75: return ImGuiKey_Delete;
        case 0x72: return ImGuiKey_Insert;
        case 0x7B: return ImGuiKey_LeftArrow;
        case 0x7C: return ImGuiKey_RightArrow;
        case 0x7E: return ImGuiKey_UpArrow;
        case 0x7D: return ImGuiKey_DownArrow;
        case 0x73: return ImGuiKey_Home;
        case 0x77: return ImGuiKey_End;
        case 0x74: return ImGuiKey_PageUp;
        case 0x79: return ImGuiKey_PageDown;

        case 0x1B: return ImGuiKey_Minus;
        case 0x18: return ImGuiKey_Equal;
        case 0x2B: return ImGuiKey_Comma;
        case 0x2F: return ImGuiKey_Period;
        case 0x2C: return ImGuiKey_Slash;
        case 0x29: return ImGuiKey_Semicolon;
        case 0x27: return ImGuiKey_Apostrophe;
        case 0x21: return ImGuiKey_LeftBracket;
        case 0x1E: return ImGuiKey_RightBracket;
        case 0x2A: return ImGuiKey_Backslash;
        case 0x32: return ImGuiKey_GraveAccent;
        case 0x39: return ImGuiKey_CapsLock;

        case 0x3B: return ImGuiKey_LeftCtrl;
        case 0x3E: return ImGuiKey_RightCtrl;
        case 0x38: return ImGuiKey_LeftShift;
        case 0x3C: return ImGuiKey_RightShift;
        case 0x3A: return ImGuiKey_LeftAlt;
        case 0x3D: return ImGuiKey_RightAlt;
        case 0x37: return ImGuiKey_LeftSuper;
        case 0x36: return ImGuiKey_RightSuper;
        default:   return ImGuiKey_None;
    }
}

void syncModifiersFromFlags(ImGuiIO& io, NSEventModifierFlags flags) {
    io.AddKeyEvent(ImGuiMod_Shift, (flags & NSEventModifierFlagShift) != 0);
    io.AddKeyEvent(ImGuiMod_Ctrl, (flags & NSEventModifierFlagControl) != 0);
    io.AddKeyEvent(ImGuiMod_Alt, (flags & NSEventModifierFlagOption) != 0);
    io.AddKeyEvent(ImGuiMod_Super, (flags & NSEventModifierFlagCommand) != 0);
}

NSCursor* cursorForImGui(ImGuiMouseCursor cursor) {
    switch (cursor) {
        case ImGuiMouseCursor_Arrow:       return [NSCursor arrowCursor];
        case ImGuiMouseCursor_TextInput:   return [NSCursor IBeamCursor];
        case ImGuiMouseCursor_ResizeAll:   return [NSCursor closedHandCursor];
        case ImGuiMouseCursor_ResizeNS:    return [NSCursor resizeUpDownCursor];
        case ImGuiMouseCursor_ResizeEW:    return [NSCursor resizeLeftRightCursor];
        case ImGuiMouseCursor_ResizeNESW:  return [NSCursor closedHandCursor];
        case ImGuiMouseCursor_ResizeNWSE:  return [NSCursor closedHandCursor];
        case ImGuiMouseCursor_Hand:        return [NSCursor pointingHandCursor];
        case ImGuiMouseCursor_NotAllowed:  return [NSCursor operationNotAllowedCursor];
        case ImGuiMouseCursor_Wait:
        case ImGuiMouseCursor_Progress:
        default:                           return [NSCursor arrowCursor];
    }
}

// Nastavi povolene typy souboru na NSSavePanel / NSOpenPanel podle filtru view::FileFilter.
void applyFiltersToPanel(NSSavePanel* panel, const std::vector<view::FileFilter>& filters) {
    if (filters.empty()) return;
    if (@available(macOS 11.0, *)) {
        NSMutableArray<UTType*>* types = [NSMutableArray array];
        bool wildcard = false;
        for (const view::FileFilter& filter : filters) {
            size_t pos = 0;
            while (pos < filter.pattern.size()) {
                size_t end = filter.pattern.find_first_of(";,", pos);
                if (end == std::string::npos) end = filter.pattern.size();
                std::string token = filter.pattern.substr(pos, end - pos);
                pos = end + 1;
                while (!token.empty() && (token.front() == ' ' || token.front() == '\t')) token.erase(token.begin());
                while (!token.empty() && (token.back() == ' ' || token.back() == '\t')) token.pop_back();
                if (token == "*" || token == "*.*") {
                    wildcard = true;
                    break;
                }
                if (token.size() >= 2 && token[0] == '*' && token[1] == '.') token.erase(0, 2);
                else if (!token.empty() && token[0] == '.') token.erase(0, 1);
                if (token.empty()) continue;
                UTType* type = [UTType typeWithFilenameExtension:toNs(token)];
                if (type != nil) [types addObject:type];
            }
            if (wildcard) break;
        }
        if (!wildcard && types.count > 0) {
            panel.allowedContentTypes = types;
        }
    }
}

// Asynchronni systemove dialogy pres NSOpenPanel / NSSavePanel s vysledkem v DialogResults.
class MacEmbeddedDialogs final : public view::Dialogs {
public:
    void setView(NSView* view) { view_ = view; }

    view::DialogId openFile(const std::vector<view::FileFilter>& filters, const std::string& start_dir,
                            bool many) override {
        const view::DialogId id = results_->begin();
        std::shared_ptr<DialogResults> results = results_;
        @autoreleasepool {
            NSOpenPanel* panel = [NSOpenPanel openPanel];
            panel.canChooseFiles = YES;
            panel.canChooseDirectories = NO;
            panel.allowsMultipleSelection = many ? YES : NO;
            applyFiltersToPanel(panel, filters);
            if (!start_dir.empty()) {
                panel.directoryURL = [NSURL fileURLWithPath:toNs(start_dir) isDirectory:YES];
            }
            void (^handler)(NSModalResponse) = ^(NSModalResponse response) {
                std::vector<std::string> paths;
                if (response == NSModalResponseOK) {
                    for (NSURL* url in panel.URLs) {
                        if (url.path != nil) paths.push_back(fromNs(url.path));
                    }
                }
                results->complete(id, std::move(paths));
            };
            NSWindow* host_window = (view_ != nil) ? view_.window : nil;
            if (host_window != nil) {
                [panel beginSheetModalForWindow:host_window completionHandler:handler];
            } else {
                [panel beginWithCompletionHandler:handler];
            }
        }
        return id;
    }

    view::DialogId openFolder(const std::string& start_dir) override {
        const view::DialogId id = results_->begin();
        std::shared_ptr<DialogResults> results = results_;
        @autoreleasepool {
            NSOpenPanel* panel = [NSOpenPanel openPanel];
            panel.canChooseFiles = NO;
            panel.canChooseDirectories = YES;
            panel.allowsMultipleSelection = NO;
            panel.canCreateDirectories = YES;
            if (!start_dir.empty()) {
                panel.directoryURL = [NSURL fileURLWithPath:toNs(start_dir) isDirectory:YES];
            }
            void (^handler)(NSModalResponse) = ^(NSModalResponse response) {
                std::vector<std::string> paths;
                if (response == NSModalResponseOK && panel.URL != nil && panel.URL.path != nil) {
                    paths.push_back(fromNs(panel.URL.path));
                }
                results->complete(id, std::move(paths));
            };
            NSWindow* host_window = (view_ != nil) ? view_.window : nil;
            if (host_window != nil) {
                [panel beginSheetModalForWindow:host_window completionHandler:handler];
            } else {
                [panel beginWithCompletionHandler:handler];
            }
        }
        return id;
    }

    view::DialogId saveFile(const std::vector<view::FileFilter>& filters, const std::string& start_path) override {
        const view::DialogId id = results_->begin();
        std::shared_ptr<DialogResults> results = results_;
        @autoreleasepool {
            NSSavePanel* panel = [NSSavePanel savePanel];
            panel.canCreateDirectories = YES;
            applyFiltersToPanel(panel, filters);
            if (!start_path.empty()) {
                std::error_code ec;
                const std::filesystem::path target = util::u8path(start_path);
                if (std::filesystem::is_directory(target, ec)) {
                    panel.directoryURL = [NSURL fileURLWithPath:toNs(start_path) isDirectory:YES];
                } else {
                    const std::filesystem::path parent = target.parent_path();
                    if (!parent.empty()) {
                        panel.directoryURL = [NSURL fileURLWithPath:toNs(util::u8str(parent)) isDirectory:YES];
                    }
                    const std::string name = util::u8str(target.filename());
                    if (!name.empty()) {
                        panel.nameFieldStringValue = toNs(name);
                    }
                }
            }
            void (^handler)(NSModalResponse) = ^(NSModalResponse response) {
                std::vector<std::string> paths;
                if (response == NSModalResponseOK && panel.URL != nil && panel.URL.path != nil) {
                    paths.push_back(fromNs(panel.URL.path));
                }
                results->complete(id, std::move(paths));
            };
            NSWindow* host_window = (view_ != nil) ? view_.window : nil;
            if (host_window != nil) {
                [panel beginSheetModalForWindow:host_window completionHandler:handler];
            } else {
                [panel beginWithCompletionHandler:handler];
            }
        }
        return id;
    }

    bool take(view::DialogId id, std::vector<std::string>& paths) override { return results_->take(id, paths); }

private:
    __weak NSView*                 view_ = nil;
    std::shared_ptr<DialogResults> results_ = std::make_shared<DialogResults>();
};

}  // namespace

struct EmbeddedMacHost : AppServices {
    EmbeddedViewSpec spec;
    bool             attached = false;
    bool             torn_down = false;
    bool             quit = false;
    bool             paused = false;
    bool             has_draw_data = false;
    bool             metal_backend_ready = false;
    bool             fonts_dirty = false;
    bool             in_set_size = false;
    bool             mouse_inside = false;
    uint32_t         mouse_buttons_down = 0;
    ImGuiMouseCursor last_cursor = ImGuiMouseCursor_COUNT;

    int   logical_width = 1;
    int   logical_height = 1;
    float pixel_scale = 1.f;

    id<MTLDevice>              device = nil;
    id<MTLCommandQueue>        command_queue = nil;
    CAMetalLayer*              metal_layer = nil;
    IthacaEmbeddedMetalView*   child_view = nil;
    IthacaEmbeddedTimerTarget* timer_target = nil;
    id                         display_link = nil;   // CADisplayLink* na macOS 14+
    NSTimer*                   fallback_timer = nil; // NSTimer* na macOS 13

    ImGuiContext*                      imgui_ctx = nullptr;
    GuiContextState                    gui_state;
    std::unique_ptr<render::IRenderer> renderer_owned;
    std::unique_ptr<ImageStore>        image_store;
    UiShared                           shared;
    std::unique_ptr<ImGuiUi>           ui;
    std::unique_ptr<view::IApp>        app;
    MacEmbeddedDialogs                 mac_dialogs;

    std::vector<std::function<void()>>    deferred;
    std::vector<std::vector<std::string>> drops_ready;
    std::string                           screenshot_path;
    render::TargetId                      capture_target;
    view::FrameInfo                       frame_info;
    render::RendererStats                 final_stats;
    FramePacing                           pacing;

    bool              has_prev_frame_time = false;
    Clock::time_point prev_frame_time{};

    std::string       clipboard_cache;
    bool              sensitive_clipboard_pending = false;
    std::string       sensitive_clipboard_value;
    Clock::time_point sensitive_clipboard_deadline{};
    bool              screen_capture_protected_active = false;

    SystemEventHandler       system_handler;
    std::vector<SystemEvent> system_events;
    SystemState              system_state;

    ~EmbeddedMacHost() override { detach(); }

    // ---- AppServices -----------------------------------------------------------------------------
    void setTitle(const std::string&) override {}
    void requestQuit() override { quit = true; }

    Status openUrl(const std::string&) override {
        return makeError(ErrorCode::Unsupported, "openUrl: not available in embedded view");
    }

    Status revealInFileManager(const std::string& path) override {
        std::error_code ec;
        const std::filesystem::path target = util::u8path(path);
        if (path.empty() || !std::filesystem::exists(target, ec)) {
            return makeError(ErrorCode::NotFound, "revealInFileManager: path does not exist");
        }
        return makeError(ErrorCode::Unsupported, "revealInFileManager: not available in embedded view");
    }

    void setClipboardText(const std::string& text) override {
        writePasteboardText(text, false);
        if (sensitive_clipboard_pending && text != sensitive_clipboard_value) {
            sensitive_clipboard_pending = false;
            sensitive_clipboard_value.clear();
        }
    }

    std::string clipboardText() const override { return readPasteboardText(); }

    void setSensitiveClipboardText(const std::string& text, uint32_t clear_after_ms) override {
        writePasteboardText(text, true);
        if (text.empty()) {
            sensitive_clipboard_pending = false;
            sensitive_clipboard_value.clear();
            return;
        }
        sensitive_clipboard_pending = true;
        sensitive_clipboard_value = text;
        sensitive_clipboard_deadline = Clock::now() + std::chrono::milliseconds(clear_after_ms);
    }

    bool setScreenCaptureProtected(bool enabled) override {
        if (child_view == nil || child_view.window == nil) {
            screen_capture_protected_active = false;
            return false;
        }
        child_view.window.sharingType = enabled ? NSWindowSharingNone : NSWindowSharingReadOnly;
        screen_capture_protected_active = enabled;
        return true;
    }

    bool isScreenCaptureProtected() const override { return screen_capture_protected_active; }

    view::Dialogs& dialogs() override { return mac_dialogs; }
    Images& images() override { return *image_store; }
    void defer(std::function<void()> fn) override {
        if (fn) deferred.push_back(std::move(fn));
    }
    void requestScreenshot(const std::string& path) override { screenshot_path = path; }
    void setFramePacing(const FramePacing& new_pacing) override { pacing = new_pacing; }

    void setWindowSize(int width, int height) override {
        if (width <= 0 || height <= 0) return;
        const int clamped_w = std::max(width, spec.min_width);
        const int clamped_h = std::max(height, spec.min_height);
        applyLogicalSize(clamped_w, clamped_h, true);
        if (spec.on_resize_request) spec.on_resize_request(clamped_w, clamped_h);
    }

    view::Vec windowSize() const override {
        return {static_cast<float>(logical_width), static_cast<float>(logical_height)};
    }
    float pixelScale() const override { return pixel_scale; }
    render::IRenderer& renderer() override { return *renderer_owned; }

    void setSystemEventHandler(SystemEventHandler handler) override { system_handler = std::move(handler); }
    SystemState systemState() const override { return system_state; }

    // ---- vnitrni pomocne metody ------------------------------------------------------------------
    render::PixelSize currentPixelSize() const {
        if (logical_width <= 0 || logical_height <= 0) return {};
        const int pw = std::max(1, static_cast<int>(static_cast<float>(logical_width) * pixel_scale));
        const int ph = std::max(1, static_cast<int>(static_cast<float>(logical_height) * pixel_scale));
        return {pw, ph};
    }

    void syncDrawableSize() {
        if (metal_layer == nil) return;
        const CGFloat scale = static_cast<CGFloat>(pixel_scale);
        if (std::abs(metal_layer.contentsScale - scale) > 1e-4) {
            metal_layer.contentsScale = scale;
        }
        const render::PixelSize px = currentPixelSize();
        const CGSize wanted = CGSizeMake(static_cast<CGFloat>(std::max(1, px.width)),
                                         static_cast<CGFloat>(std::max(1, px.height)));
        const CGSize current = metal_layer.drawableSize;
        if (std::abs(current.width - wanted.width) > 0.5 || std::abs(current.height - wanted.height) > 0.5) {
            metal_layer.drawableSize = wanted;
        }
    }

    void applyLogicalSize(int width, int height, bool update_view_frame);
    void onViewResized(NSSize new_size);
    void onBackingScaleChanged(float new_scale);
    void startTimer();
    void stopTimer();
    void onTimerTick();
    void dispatchSystemEvents();
    void updateMouseCursor();
    bool renderFrame();
    Result<io::Image> capture();
    render::RendererStats detach();
};

struct EmbeddedView::Impl final : EmbeddedMacHost {};

namespace {

const char* imguiGetClipboard(ImGuiContext* ctx) {
    (void)ctx;
    auto* impl = static_cast<EmbeddedMacHost*>(ImGui::GetPlatformIO().Platform_ClipboardUserData);
    if (impl == nullptr) return "";
    impl->clipboard_cache = readPasteboardText();
    return impl->clipboard_cache.c_str();
}

void imguiSetClipboard(ImGuiContext* ctx, const char* text) {
    (void)ctx;
    auto* impl = static_cast<EmbeddedMacHost*>(ImGui::GetPlatformIO().Platform_ClipboardUserData);
    const std::string value = text ? std::string(text) : std::string();
    if (impl != nullptr) impl->setClipboardText(value);
    else writePasteboardText(value, false);
}

}  // namespace

}  // namespace ithaca::gui

@implementation IthacaEmbeddedTimerTarget
- (void)onTick:(id)sender {
    (void)sender;
    if (impl != nullptr) impl->onTimerTick();
}
@end

@implementation IthacaEmbeddedMetalView

- (instancetype)initWithFrame:(NSRect)frameRect {
    if ((self = [super initWithFrame:frameRect])) {
        self.wantsLayer = YES;
        _markedRange = NSMakeRange(NSNotFound, 0);
        _selectedRange = NSMakeRange(0, 0);
        [self registerForDraggedTypes:@[NSPasteboardTypeFileURL]];
    }
    return self;
}

- (void)dealloc {
    [self detachNotifications];
}

- (CALayer*)makeBackingLayer {
    CAMetalLayer* layer = [CAMetalLayer layer];
    layer.pixelFormat = MTLPixelFormatBGRA8Unorm;
    layer.framebufferOnly = YES;
    return layer;
}

- (BOOL)wantsUpdateLayer {
    return YES;
}

- (BOOL)acceptsFirstResponder {
    return YES;
}

- (BOOL)acceptsFirstMouse:(NSEvent*)event {
    (void)event;
    return YES;
}

- (void)detachNotifications {
    if (_observedWindow != nil) {
        [[NSNotificationCenter defaultCenter] removeObserver:self name:nil object:_observedWindow];
        _observedWindow = nil;
    }
}

- (void)viewWillMoveToWindow:(NSWindow*)newWindow {
    [super viewWillMoveToWindow:newWindow];
    if (_observedWindow != nil && _observedWindow != newWindow) {
        [self detachNotifications];
    }
}

- (void)viewDidMoveToWindow {
    [super viewDidMoveToWindow];
    NSWindow* win = self.window;
    if (win != nil && win != _observedWindow) {
        _observedWindow = win;
        NSNotificationCenter* nc = [NSNotificationCenter defaultCenter];
        [nc addObserver:self selector:@selector(onWindowDidBecomeKey:) name:NSWindowDidBecomeKeyNotification object:win];
        [nc addObserver:self selector:@selector(onWindowDidResignKey:) name:NSWindowDidResignKeyNotification object:win];
        [nc addObserver:self selector:@selector(onWindowDidMiniaturize:) name:NSWindowDidMiniaturizeNotification object:win];
        [nc addObserver:self selector:@selector(onWindowDidDeminiaturize:) name:NSWindowDidDeminiaturizeNotification object:win];
        [nc addObserver:self selector:@selector(onWindowOcclusionChanged:) name:NSWindowDidChangeOcclusionStateNotification object:win];
    }
    if (impl != nullptr && impl->attached) {
        impl->system_state.window_visible = (win != nil && win.isVisible);
        impl->system_state.window_focused = (win != nil && win.isKeyWindow);
        impl->system_state.window_minimized = (win != nil && win.isMiniaturized);
        if (win != nil && win.backingScaleFactor > 0.0) {
            impl->onBackingScaleChanged(static_cast<float>(win.backingScaleFactor));
        }
    }
}

- (void)onWindowDidBecomeKey:(NSNotification*)note {
    (void)note;
    if (impl == nullptr || !impl->attached) return;
    impl->system_events.push_back({ithaca::gui::SystemEventKind::WindowFocusGained, {}});
    ithaca::gui::ScopedGuiContext guard(impl->imgui_ctx, impl->gui_state);
    ImGui::GetIO().AddFocusEvent(true);
}

- (void)onWindowDidResignKey:(NSNotification*)note {
    (void)note;
    if (impl == nullptr || !impl->attached) return;
    impl->system_events.push_back({ithaca::gui::SystemEventKind::WindowFocusLost, {}});
    ithaca::gui::ScopedGuiContext guard(impl->imgui_ctx, impl->gui_state);
    ImGui::GetIO().AddFocusEvent(false);
}

- (void)onWindowDidMiniaturize:(NSNotification*)note {
    (void)note;
    if (impl == nullptr || !impl->attached) return;
    impl->system_events.push_back({ithaca::gui::SystemEventKind::WindowMinimized, {}});
}

- (void)onWindowDidDeminiaturize:(NSNotification*)note {
    (void)note;
    if (impl == nullptr || !impl->attached) return;
    impl->system_events.push_back({ithaca::gui::SystemEventKind::WindowRestored, {}});
}

- (void)onWindowOcclusionChanged:(NSNotification*)note {
    (void)note;
    if (impl == nullptr || !impl->attached || self.window == nil) return;
    impl->system_state.window_visible = (self.window.occlusionState & NSWindowOcclusionStateVisible) != 0;
}

- (void)updateTrackingAreas {
    [super updateTrackingAreas];
    if (_trackingArea != nil) {
        [self removeTrackingArea:_trackingArea];
        _trackingArea = nil;
    }
    const NSTrackingAreaOptions opts = NSTrackingMouseMoved | NSTrackingMouseEnteredAndExited |
                                       NSTrackingCursorUpdate | NSTrackingActiveAlways | NSTrackingInVisibleRect;
    _trackingArea = [[NSTrackingArea alloc] initWithRect:self.bounds options:opts owner:self userInfo:nil];
    [self addTrackingArea:_trackingArea];
}

- (void)setFrameSize:(NSSize)newSize {
    [super setFrameSize:newSize];
    if (impl != nullptr && impl->attached && !impl->in_set_size) {
        impl->onViewResized(newSize);
    }
}

- (void)viewDidChangeBackingProperties {
    [super viewDidChangeBackingProperties];
    if (impl == nullptr || !impl->attached) return;
    CGFloat scale = (self.window != nil) ? self.window.backingScaleFactor : self.layer.contentsScale;
    if (scale > 0.0) {
        impl->onBackingScaleChanged(static_cast<float>(scale));
    }
}

- (NSPoint)localImGuiPoint:(NSEvent*)event {
    NSPoint p = [self convertPoint:event.locationInWindow fromView:nil];
    if (![self isFlipped]) {
        p.y = self.bounds.size.height - p.y;
    }
    return p;
}

- (void)feedMousePosFromEvent:(NSEvent*)event {
    if (impl == nullptr || !impl->attached) return;
    const NSPoint p = [self localImGuiPoint:event];
    ithaca::gui::ScopedGuiContext guard(impl->imgui_ctx, impl->gui_state);
    ImGuiIO& io = ImGui::GetIO();
    io.AddMouseSourceEvent(ImGuiMouseSource_Mouse);
    io.AddMousePosEvent(static_cast<float>(p.x), static_cast<float>(p.y));
}

- (void)feedMouseButton:(int)button down:(BOOL)down event:(NSEvent*)event {
    if (impl == nullptr || !impl->attached) return;
    if (button < 0 || button >= ImGuiMouseButton_COUNT) return;
    if (down && self.window != nil && self.window.firstResponder != self) {
        [self.window makeFirstResponder:self];
    }
    if (down) impl->mouse_buttons_down |= (1u << static_cast<unsigned>(button));
    else impl->mouse_buttons_down &= ~(1u << static_cast<unsigned>(button));

    const NSPoint p = [self localImGuiPoint:event];
    ithaca::gui::ScopedGuiContext guard(impl->imgui_ctx, impl->gui_state);
    ImGuiIO& io = ImGui::GetIO();
    ithaca::gui::syncModifiersFromFlags(io, event.modifierFlags);
    io.AddMouseSourceEvent(ImGuiMouseSource_Mouse);
    io.AddMousePosEvent(static_cast<float>(p.x), static_cast<float>(p.y));
    io.AddMouseButtonEvent(button, down ? true : false);
}

- (void)mouseEntered:(NSEvent*)event {
    if (impl != nullptr && impl->attached) impl->mouse_inside = true;
    [self feedMousePosFromEvent:event];
}

- (void)mouseExited:(NSEvent*)event {
    (void)event;
    if (impl == nullptr || !impl->attached) return;
    impl->mouse_inside = false;
    if (impl->last_cursor != ImGuiMouseCursor_Arrow && impl->last_cursor != ImGuiMouseCursor_COUNT) {
        [[NSCursor arrowCursor] set];
    }
    impl->last_cursor = ImGuiMouseCursor_COUNT;
    if (impl->mouse_buttons_down == 0) {
        ithaca::gui::ScopedGuiContext guard(impl->imgui_ctx, impl->gui_state);
        ImGui::GetIO().AddMousePosEvent(-FLT_MAX, -FLT_MAX);
    }
}

- (void)cursorUpdate:(NSEvent*)event {
    (void)event;
    if (impl == nullptr || !impl->attached) return;
    impl->last_cursor = ImGuiMouseCursor_COUNT;
    ithaca::gui::ScopedGuiContext guard(impl->imgui_ctx, impl->gui_state);
    impl->updateMouseCursor();
}

- (void)mouseMoved:(NSEvent*)event {
    if (impl != nullptr && impl->attached) impl->mouse_inside = true;
    [self feedMousePosFromEvent:event];
}

- (void)mouseDragged:(NSEvent*)event {
    [self feedMousePosFromEvent:event];
}

- (void)rightMouseDragged:(NSEvent*)event {
    [self feedMousePosFromEvent:event];
}

- (void)otherMouseDragged:(NSEvent*)event {
    [self feedMousePosFromEvent:event];
}

- (void)mouseDown:(NSEvent*)event {
    [self feedMouseButton:ImGuiMouseButton_Left down:YES event:event];
}

- (void)mouseUp:(NSEvent*)event {
    [self feedMouseButton:ImGuiMouseButton_Left down:NO event:event];
}

- (void)rightMouseDown:(NSEvent*)event {
    [self feedMouseButton:ImGuiMouseButton_Right down:YES event:event];
}

- (void)rightMouseUp:(NSEvent*)event {
    [self feedMouseButton:ImGuiMouseButton_Right down:NO event:event];
}

- (void)otherMouseDown:(NSEvent*)event {
    [self feedMouseButton:static_cast<int>(event.buttonNumber) down:YES event:event];
}

- (void)otherMouseUp:(NSEvent*)event {
    [self feedMouseButton:static_cast<int>(event.buttonNumber) down:NO event:event];
}

- (void)scrollWheel:(NSEvent*)event {
    if (impl == nullptr || !impl->attached) return;
    double wheel_dx = 0.0;
    double wheel_dy = 0.0;
    if ([event hasPreciseScrollingDeltas]) {
        wheel_dx = [event scrollingDeltaX] * 0.1;
        wheel_dy = [event scrollingDeltaY] * 0.1;
    } else {
        wheel_dx = [event scrollingDeltaX];
        wheel_dy = [event scrollingDeltaY];
    }
    if (wheel_dx == 0.0 && wheel_dy == 0.0) return;
    ithaca::gui::ScopedGuiContext guard(impl->imgui_ctx, impl->gui_state);
    ImGuiIO& io = ImGui::GetIO();
    ithaca::gui::syncModifiersFromFlags(io, event.modifierFlags);
    io.AddMouseSourceEvent(ImGuiMouseSource_Mouse);
    io.AddMouseWheelEvent(static_cast<float>(wheel_dx), static_cast<float>(wheel_dy));
}

- (void)flagsChanged:(NSEvent*)event {
    if (impl == nullptr || !impl->attached) {
        [super flagsChanged:event];
        return;
    }
    ithaca::gui::ScopedGuiContext guard(impl->imgui_ctx, impl->gui_state);
    ImGuiIO& io = ImGui::GetIO();
    const NSEventModifierFlags flags = event.modifierFlags;
    ithaca::gui::syncModifiersFromFlags(io, flags);
    const ImGuiKey key = ithaca::gui::macKeyCodeToImGuiKey(event.keyCode);
    switch (key) {
        case ImGuiKey_LeftShift:
        case ImGuiKey_RightShift:
            io.AddKeyEvent(key, (flags & NSEventModifierFlagShift) != 0);
            break;
        case ImGuiKey_LeftCtrl:
        case ImGuiKey_RightCtrl:
            io.AddKeyEvent(key, (flags & NSEventModifierFlagControl) != 0);
            break;
        case ImGuiKey_LeftAlt:
        case ImGuiKey_RightAlt:
            io.AddKeyEvent(key, (flags & NSEventModifierFlagOption) != 0);
            break;
        case ImGuiKey_LeftSuper:
        case ImGuiKey_RightSuper:
            io.AddKeyEvent(key, (flags & NSEventModifierFlagCommand) != 0);
            break;
        case ImGuiKey_CapsLock:
            io.AddKeyEvent(key, (flags & NSEventModifierFlagCapsLock) != 0);
            break;
        default:
            break;
    }
}

- (BOOL)performKeyEquivalent:(NSEvent*)event {
    if (impl == nullptr || !impl->attached) return [super performKeyEquivalent:event];
    if (self.window == nil || self.window.firstResponder != self) {
        return [super performKeyEquivalent:event];
    }
    bool handled = false;
    {
        ithaca::gui::ScopedGuiContext guard(impl->imgui_ctx, impl->gui_state);
        ImGuiIO& io = ImGui::GetIO();
        if (io.WantTextInput || impl->spec.capture_keyboard_when_idle) {
            ithaca::gui::syncModifiersFromFlags(io, event.modifierFlags);
            const ImGuiKey key = ithaca::gui::macKeyCodeToImGuiKey(event.keyCode);
            if (key != ImGuiKey_None) {
                io.AddKeyEvent(key, true);
                if ((event.modifierFlags & NSEventModifierFlagCommand) != 0) {
                    // macOS pri drzenem Cmd neposila keyUp: okamzite uvolnit (trickle queue doruci v dalsim snimku).
                    io.AddKeyEvent(key, false);
                }
            }
            handled = true;
        }
    }
    if (handled) return YES;
    return [super performKeyEquivalent:event];
}

- (void)keyDown:(NSEvent*)event {
    if (impl == nullptr || !impl->attached) {
        [super keyDown:event];
        return;
    }
    bool pass_to_host = false;
    {
        ithaca::gui::ScopedGuiContext guard(impl->imgui_ctx, impl->gui_state);
        ImGuiIO& io = ImGui::GetIO();
        ithaca::gui::syncModifiersFromFlags(io, event.modifierFlags);
        const ImGuiKey key = ithaca::gui::macKeyCodeToImGuiKey(event.keyCode);

        const bool popup_or_modal_open =
            ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopupId | ImGuiPopupFlags_AnyPopupLevel);
        const bool escape_in_modal = (key == ImGuiKey_Escape && popup_or_modal_open);
        const bool capture = io.WantTextInput || impl->spec.capture_keyboard_when_idle || escape_in_modal;

        if (capture) {
            if (key != ImGuiKey_None) {
                io.AddKeyEvent(key, true);
            }
            const NSEventModifierFlags non_text_mods = NSEventModifierFlagCommand | NSEventModifierFlagControl;
            if (io.WantTextInput && (event.modifierFlags & non_text_mods) == 0) {
                [self interpretKeyEvents:@[event]];
            }
        } else {
            pass_to_host = true;
        }
    }
    if (pass_to_host) {
        [super keyDown:event];
    }
}

- (void)keyUp:(NSEvent*)event {
    if (impl == nullptr || !impl->attached) {
        [super keyUp:event];
        return;
    }
    bool pass_to_host = false;
    {
        ithaca::gui::ScopedGuiContext guard(impl->imgui_ctx, impl->gui_state);
        ImGuiIO& io = ImGui::GetIO();
        ithaca::gui::syncModifiersFromFlags(io, event.modifierFlags);
        const ImGuiKey key = ithaca::gui::macKeyCodeToImGuiKey(event.keyCode);
        if (key != ImGuiKey_None) {
            io.AddKeyEvent(key, false);
        }
        if (!io.WantTextInput && !impl->spec.capture_keyboard_when_idle) {
            pass_to_host = true;
        }
    }
    if (pass_to_host) {
        [super keyUp:event];
    }
}

// ---- Drag & Drop ---------------------------------------------------------------------------------
- (NSDragOperation)draggingEntered:(id<NSDraggingInfo>)sender {
    if (impl == nullptr || !impl->attached) return NSDragOperationNone;
    NSPasteboard* pb = [sender draggingPasteboard];
    if ([pb canReadObjectForClasses:@[[NSURL class]] options:@{NSPasteboardURLReadingFileURLsOnlyKey : @YES}]) {
        return NSDragOperationCopy;
    }
    return NSDragOperationNone;
}

- (BOOL)performDragOperation:(id<NSDraggingInfo>)sender {
    if (impl == nullptr || !impl->attached) return NO;
    NSPasteboard* pb = [sender draggingPasteboard];
    NSArray* urls =
        [pb readObjectsForClasses:@[[NSURL class]] options:@{NSPasteboardURLReadingFileURLsOnlyKey : @YES}];
    std::vector<std::string> paths;
    for (id obj in urls) {
        if ([obj isKindOfClass:[NSURL class]]) {
            NSURL* url = (NSURL*)obj;
            if (url.path != nil) paths.push_back(ithaca::gui::fromNs(url.path));
        }
    }
    if (paths.empty()) return NO;
    impl->drops_ready.push_back(std::move(paths));
    return YES;
}

// ---- NSTextInputClient ---------------------------------------------------------------------------
- (void)insertText:(id)string replacementRange:(NSRange)replacementRange {
    (void)replacementRange;
    _markedText = nil;
    _markedRange = NSMakeRange(NSNotFound, 0);
    if (impl == nullptr || !impl->attached) return;

    NSString* text = [string isKindOfClass:[NSAttributedString class]] ? [(NSAttributedString*)string string]
                                                                       : (NSString*)string;
    if (text == nil || text.length == 0) return;

    // Preskocit ridici znaky a privatni funkcn klavesy AppKit (sipky, F1..F12 apod.).
    const unichar first = [text characterAtIndex:0];
    if (first < 0x20 || first == 0x7F || (first >= 0xF700 && first <= 0xF8FF)) return;

    const char* utf8 = [text UTF8String];
    if (utf8 == nullptr || utf8[0] == '\0') return;
    ithaca::gui::ScopedGuiContext guard(impl->imgui_ctx, impl->gui_state);
    ImGui::GetIO().AddInputCharactersUTF8(utf8);
}

- (void)doCommandBySelector:(SEL)selector {
    (void)selector;
}

- (void)setMarkedText:(id)string selectedRange:(NSRange)selectedRange replacementRange:(NSRange)replacementRange {
    (void)replacementRange;
    NSString* text = [string isKindOfClass:[NSAttributedString class]] ? [(NSAttributedString*)string string]
                                                                       : (NSString*)string;
    if (text != nil && text.length > 0) {
        _markedText = [text copy];
        _markedRange = NSMakeRange(0, _markedText.length);
        _selectedRange = selectedRange;
    } else {
        _markedText = nil;
        _markedRange = NSMakeRange(NSNotFound, 0);
        _selectedRange = NSMakeRange(0, 0);
    }
}

- (void)unmarkText {
    _markedText = nil;
    _markedRange = NSMakeRange(NSNotFound, 0);
}

- (NSRange)selectedRange {
    return _selectedRange;
}

- (NSRange)markedRange {
    return _markedRange;
}

- (BOOL)hasMarkedText {
    return _markedRange.location != NSNotFound;
}

- (NSAttributedString*)attributedSubstringForProposedRange:(NSRange)range actualRange:(NSRangePointer)actualRange {
    (void)range;
    if (actualRange != nullptr) *actualRange = NSMakeRange(NSNotFound, 0);
    return nil;
}

- (NSArray<NSAttributedStringKey>*)validAttributesForMarkedText {
    return @[];
}

- (NSRect)firstRectForCharacterRange:(NSRange)range actualRange:(NSRangePointer)actualRange {
    (void)range;
    if (actualRange != nullptr) *actualRange = NSMakeRange(0, 0);
    if (self.window == nil) return NSZeroRect;
    const NSRect in_window = [self convertRect:NSMakeRect(0.0, 0.0, 1.0, 1.0) toView:nil];
    return [self.window convertRectToScreen:in_window];
}

- (NSUInteger)characterIndexForPoint:(NSPoint)point {
    (void)point;
    return NSNotFound;
}

@end

namespace ithaca::gui {

void EmbeddedMacHost::applyLogicalSize(int width, int height, bool update_view_frame) {
    logical_width = std::max(1, width);
    logical_height = std::max(1, height);
    if (update_view_frame && child_view != nil) {
        in_set_size = true;
        [child_view setFrameSize:NSMakeSize(static_cast<CGFloat>(logical_width),
                                            static_cast<CGFloat>(logical_height))];
        in_set_size = false;
    }
    syncDrawableSize();
}

void EmbeddedMacHost::onViewResized(NSSize new_size) {
    if (new_size.width <= 0.0 || new_size.height <= 0.0) return;
    logical_width = std::max(1, static_cast<int>(std::lround(new_size.width)));
    logical_height = std::max(1, static_cast<int>(std::lround(new_size.height)));
    syncDrawableSize();
}

void EmbeddedMacHost::onBackingScaleChanged(float new_scale) {
    const float clamped = std::clamp(new_scale, 0.5f, 4.f);
    if (std::abs(clamped - pixel_scale) <= 1e-4f) return;
    pixel_scale = clamped;
    fonts_dirty = true;
    syncDrawableSize();
}

void EmbeddedMacHost::startTimer() {
    if (spec.target_fps <= 0.f || child_view == nil) return;
    stopTimer();
    timer_target = [[IthacaEmbeddedTimerTarget alloc] init];
    timer_target->impl = this;

    if (@available(macOS 14.0, *)) {
        CADisplayLink* link = [child_view displayLinkWithTarget:timer_target selector:@selector(onTick:)];
        const float fps = std::clamp(spec.target_fps, 1.f, 240.f);
        link.preferredFrameRateRange = CAFrameRateRangeMake(fps, fps, fps);
        link.paused = paused ? YES : NO;
        [link addToRunLoop:[NSRunLoop mainRunLoop] forMode:NSRunLoopCommonModes];
        display_link = link;
    } else {
        const NSTimeInterval interval = 1.0 / static_cast<double>(std::clamp(spec.target_fps, 1.f, 240.f));
        fallback_timer = [NSTimer timerWithTimeInterval:interval
                                                 target:timer_target
                                               selector:@selector(onTick:)
                                               userInfo:nil
                                                repeats:YES];
        [[NSRunLoop mainRunLoop] addTimer:fallback_timer forMode:NSRunLoopCommonModes];
    }
}

void EmbeddedMacHost::stopTimer() {
    if (timer_target != nil) {
        timer_target->impl = nullptr;
    }
    if (display_link != nil) {
        if (@available(macOS 14.0, *)) {
            [(CADisplayLink*)display_link invalidate];
        }
        display_link = nil;
    }
    if (fallback_timer != nil) {
        [fallback_timer invalidate];
        fallback_timer = nil;
    }
    timer_target = nil;
}

void EmbeddedMacHost::onTimerTick() {
    if (!attached || quit || paused) return;
    if (child_view != nil && child_view.window != nil) {
        if ((child_view.window.occlusionState & NSWindowOcclusionStateVisible) == 0) {
            return;
        }
    }
    renderFrame();
}

void EmbeddedMacHost::dispatchSystemEvents() {
    if (system_events.empty()) return;
    std::vector<SystemEvent> events;
    events.swap(system_events);
    for (const SystemEvent& event : events) {
        switch (event.kind) {
            case SystemEventKind::WindowFocusGained: system_state.window_focused = true; break;
            case SystemEventKind::WindowFocusLost:   system_state.window_focused = false; break;
            case SystemEventKind::WindowMinimized:   system_state.window_minimized = true; break;
            case SystemEventKind::WindowRestored:    system_state.window_minimized = false; break;
            case SystemEventKind::SessionLocked:     system_state.session_locked = true; break;
            case SystemEventKind::SessionUnlocked:   system_state.session_locked = false; break;
            case SystemEventKind::NotificationClicked:
            case SystemEventKind::TrayItemSelected:  break;
        }
        if (system_handler) {
            const SystemEventHandler handler = system_handler;
            handler(event);
        }
    }
}

void EmbeddedMacHost::updateMouseCursor() {
    if (!mouse_inside) return;
    const ImGuiIO& io = ImGui::GetIO();
    if ((io.ConfigFlags & ImGuiConfigFlags_NoMouseCursorChange) != 0) return;
    const ImGuiMouseCursor cursor = ImGui::GetMouseCursor();
    if (cursor == last_cursor) return;
    last_cursor = cursor;
    [cursorForImGui(cursor) set];
}

bool EmbeddedMacHost::renderFrame() {
    if (!attached || quit || imgui_ctx == nullptr) return false;
    const Clock::time_point frame_start = Clock::now();
    float dt = 1.f / 60.f;
    if (has_prev_frame_time) {
        const float elapsed = std::chrono::duration<float>(frame_start - prev_frame_time).count();
        dt = std::clamp(elapsed, 1.f / 1000.f, 0.25f);
    }
    prev_frame_time = frame_start;
    has_prev_frame_time = true;

    ScopedGuiContext guard(imgui_ctx, gui_state);

    @autoreleasepool {
        // 0. Pri zmene DPI / meritka pixelu prebudovat atlas pisem pred NewFrame.
        if (fonts_dirty) {
            fonts_dirty = false;
            ImGui_ImplMetal_DestroyFontsTexture();
            ImGui::GetIO().Fonts->Clear();
            loadFonts(pixel_scale);
            ImGui_ImplMetal_CreateFontsTexture(device);
        }

        // 1. Vstup, pretazene soubory a systemove udalosti.
        if (!drops_ready.empty()) {
            std::vector<std::vector<std::string>> drops;
            drops.swap(drops_ready);
            for (const std::vector<std::string>& paths : drops) {
                app->onDrop(paths);
            }
        }
        dispatchSystemEvents();

        // 2. Odlozene funkce (defer).
        if (!deferred.empty()) {
            std::vector<std::function<void()>> run_deferred;
            run_deferred.swap(deferred);
            for (std::function<void()>& fn : run_deferred) fn();
        }

        // 3. Cekajici nahravani obrazku v ramci rozpoctu snimku.
        image_store->pumpUploads();

        // 4. Novy snimek ImGui.
        ImGuiIO& io = ImGui::GetIO();
        io.DisplaySize = ImVec2(static_cast<float>(logical_width), static_cast<float>(logical_height));
        io.DisplayFramebufferScale = ImVec2(pixel_scale, pixel_scale);
        io.DeltaTime = dt;
        ImGui::NewFrame();

        // 5. Casovac citlive schranky, onFrameBegin, draw, endFrame, ImGui::Render.
        ++frame_info.index;
        frame_info.time = ImGui::GetTime();
        frame_info.delta = io.DeltaTime;
        if (sensitive_clipboard_pending && Clock::now() >= sensitive_clipboard_deadline) {
            const std::string target = sensitive_clipboard_value;
            sensitive_clipboard_pending = false;
            sensitive_clipboard_value.clear();
            if (!target.empty() && clipboardText() == target) {
                setClipboardText("");
            }
        }

        app->onFrameBegin(frame_info);
        ui->beginFrame(frame_info);
        app->draw(*ui);
        ui->endFrame();
        updateMouseCursor();
        ImGui::Render();
        has_draw_data = true;

        // 6. Vykresleni do CAMetalLayer (pokud je k dispozici okno a drawable).
        frame_info.present_ms = 0.f;
        ImDrawData* draw_data = ImGui::GetDrawData();
        if (metal_layer != nil && child_view != nil && child_view.window != nil && draw_data != nullptr) {
            syncDrawableSize();
            id<CAMetalDrawable> drawable = [metal_layer nextDrawable];
            if (drawable != nil) {
                MTLRenderPassDescriptor* pass = [MTLRenderPassDescriptor renderPassDescriptor];
                pass.colorAttachments[0].texture = drawable.texture;
                pass.colorAttachments[0].loadAction = MTLLoadActionClear;
                pass.colorAttachments[0].storeAction = MTLStoreActionStore;
                const ImVec4 clear = ImGui::ColorConvertU32ToFloat4(colorOf(palette().canvas_warm));
                pass.colorAttachments[0].clearColor =
                    MTLClearColorMake(static_cast<double>(clear.x), static_cast<double>(clear.y),
                                      static_cast<double>(clear.z), 1.0);

                ImGui_ImplMetal_NewFrame(pass);
                id<MTLCommandBuffer> cmd = [command_queue commandBuffer];
                if (cmd != nil) {
                    id<MTLRenderCommandEncoder> enc = [cmd renderCommandEncoderWithDescriptor:pass];
                    if (enc != nil) {
                        if (draw_data->TotalVtxCount > 0 && draw_data->TotalIdxCount > 0) {
                            ImGui_ImplMetal_RenderDrawData(draw_data, cmd, enc);
                        }
                        [enc endEncoding];
                    }
                    const Clock::time_point present_start = Clock::now();
                    [cmd presentDrawable:drawable];
                    [cmd commit];
                    frame_info.present_ms = millisecondsSince(present_start);
                }
            }
        }

        // Snimek okna na zadost (requestScreenshot).
        if (!screenshot_path.empty()) {
            Result<io::Image> image = capture();
            const Status saved =
                image.ok() ? io::savePng(io::nativeVfs(), screenshot_path, image.value()) : image.error();
            if (saved.ok()) LOG_INFO("gui", "embedded screenshot saved: %s", screenshot_path.c_str());
            else LOG_ERROR("gui", "embedded screenshot failed (%s): %s", screenshot_path.c_str(),
                           errorText(saved).c_str());
            screenshot_path.clear();
        }
    }

    frame_info.cpu_ms = millisecondsSince(frame_start);
    if (app->quitRequested()) quit = true;
    return !quit;
}

Result<io::Image> EmbeddedMacHost::capture() {
    if (!attached) return makeError(ErrorCode::InvalidArgument, "captureFrame: embedded view is detached");
    if (!has_draw_data || imgui_ctx == nullptr) {
        return makeError(ErrorCode::InvalidArgument, "captureFrame: no frame has been drawn yet");
    }

    ScopedGuiContext guard(imgui_ctx, gui_state);
    ImDrawData* draw_data = ImGui::GetDrawData();
    if (draw_data == nullptr) {
        return makeError(ErrorCode::InvalidArgument, "captureFrame: no draw data available");
    }

    const int width = static_cast<int>(draw_data->DisplaySize.x * draw_data->FramebufferScale.x);
    const int height = static_cast<int>(draw_data->DisplaySize.y * draw_data->FramebufferScale.y);
    if (width <= 0 || height <= 0) {
        return makeError(ErrorCode::Device, "captureFrame: view has no size");
    }

    render::IRenderer& r = *renderer_owned;
    if (!capture_target.valid()) {
        Result<render::TargetId> created = r.createTarget(width, height, false);
        if (!created.ok()) return created.error();
        capture_target = created.value();
    } else {
        const Status resized = r.resizeTarget(capture_target, width, height);
        if (!resized.ok()) return resized;
    }

    void* raw_tex = metalTargetTexture(r, capture_target);
    if (raw_tex == nullptr) {
        return makeError(ErrorCode::Device, "captureFrame: Metal target texture is unavailable");
    }

    @autoreleasepool {
        id<MTLTexture> target_tex = (__bridge id<MTLTexture>)raw_tex;
        MTLRenderPassDescriptor* pass = [MTLRenderPassDescriptor renderPassDescriptor];
        pass.colorAttachments[0].texture = target_tex;
        pass.colorAttachments[0].loadAction = MTLLoadActionClear;
        pass.colorAttachments[0].storeAction = MTLStoreActionStore;
        const ImVec4 clear = ImGui::ColorConvertU32ToFloat4(colorOf(palette().canvas_warm));
        pass.colorAttachments[0].clearColor =
            MTLClearColorMake(static_cast<double>(clear.x), static_cast<double>(clear.y),
                              static_cast<double>(clear.z), 1.0);

        ImGui_ImplMetal_NewFrame(pass);
        id<MTLCommandBuffer> cmd = [command_queue commandBuffer];
        if (cmd == nil) return makeError(ErrorCode::Device, "captureFrame: failed to create MTLCommandBuffer");
        id<MTLRenderCommandEncoder> enc = [cmd renderCommandEncoderWithDescriptor:pass];
        if (enc == nil) {
            return makeError(ErrorCode::Device, "captureFrame: failed to create MTLRenderCommandEncoder");
        }
        if (draw_data->TotalVtxCount > 0 && draw_data->TotalIdxCount > 0) {
            ImGui_ImplMetal_RenderDrawData(draw_data, cmd, enc);
        }
        [enc endEncoding];
        [cmd commit];
        [cmd waitUntilCompleted];
    }

    return r.readTarget(capture_target);
}

render::RendererStats EmbeddedMacHost::detach() {
    if (torn_down) return final_stats;
    torn_down = true;
    attached = false;

    stopTimer();
    mac_dialogs.setView(nil);

    if (child_view != nil) {
        child_view->impl = nullptr;
        [child_view detachNotifications];
    }

    if (imgui_ctx != nullptr) {
        {
            ScopedGuiContext guard(imgui_ctx, gui_state);
            if (app) app->onShutdown();
            system_handler = nullptr;
            app.reset();
            ui.reset();
            shared.releaseBrushTextures();
            image_store.reset();
            if (renderer_owned) {
                if (capture_target.valid()) {
                    renderer_owned->destroyTarget(capture_target);
                    capture_target = {};
                }
                final_stats = renderer_owned->stats();
                if (final_stats.textures != 0 || final_stats.targets != 0 || final_stats.meshes != 0) {
                    LOG_WARN("gui", "resource leak at EmbeddedView::detach: %d textures, %d targets, %d meshes",
                             final_stats.textures, final_stats.targets, final_stats.meshes);
                }
            }
            if (metal_backend_ready) {
                ImGui_ImplMetal_Shutdown();
                metal_backend_ready = false;
            }
        }
        ImGui::DestroyContext(imgui_ctx);
        imgui_ctx = nullptr;
    } else {
        system_handler = nullptr;
        app.reset();
        ui.reset();
        shared.releaseBrushTextures();
        image_store.reset();
        if (renderer_owned) {
            if (capture_target.valid()) {
                renderer_owned->destroyTarget(capture_target);
                capture_target = {};
            }
            final_stats = renderer_owned->stats();
        }
    }

    renderer_owned.reset();
    if (child_view != nil) {
        [child_view removeFromSuperview];
        child_view = nil;
    }
    metal_layer = nil;
    command_queue = nil;
    device = nil;
    return final_stats;
}

// ====== EmbeddedView ==============================================================================

EmbeddedView::EmbeddedView() : impl_(std::make_unique<Impl>()) {}

EmbeddedView::~EmbeddedView() { impl_->detach(); }

Result<std::unique_ptr<EmbeddedView>> EmbeddedView::attach(NativeViewHandle parent, const EmbeddedViewSpec& spec,
                                                           const AppFactory& make) {
    if (!parent.valid()) {
        return makeError(ErrorCode::InvalidArgument, "EmbeddedView::attach: parent view handle is null");
    }
    if (!util::isValidAppId(spec.app_id)) {
        return makeError(ErrorCode::InvalidArgument, "EmbeddedView::attach: app_id is not a valid application id");
    }
    if (spec.width <= 0 || spec.height <= 0 || spec.min_width <= 0 || spec.min_height <= 0) {
        return makeError(ErrorCode::InvalidArgument, "EmbeddedView::attach: view dimensions must be positive");
    }
    if (!make) {
        return makeError(ErrorCode::InvalidArgument, "EmbeddedView::attach: application factory is empty");
    }

    addLibraryTranslations();

    std::unique_ptr<EmbeddedView> view(new EmbeddedView());
    Impl& impl = *view->impl_;
    impl.spec = spec;

    @autoreleasepool {
        impl.device = MTLCreateSystemDefaultDevice();
        if (impl.device == nil) {
            return makeError(ErrorCode::Device, "EmbeddedView::attach: no Metal device available");
        }
        impl.command_queue = [impl.device newCommandQueue];
        if (impl.command_queue == nil) {
            return makeError(ErrorCode::Device, "EmbeddedView::attach: failed to create MTLCommandQueue");
        }

        Result<std::unique_ptr<render::IRenderer>> metal =
            createMetalRenderer((__bridge void*)impl.device);
        if (!metal.ok()) return metal.error();
        impl.renderer_owned = metal.take();

        NSView* parent_view = (__bridge NSView*)parent.ptr;
        const NSRect parent_bounds = parent_view.bounds;
        const bool has_parent_bounds = (parent_bounds.size.width > 0.0 && parent_bounds.size.height > 0.0);
        const NSRect initial_frame =
            has_parent_bounds
                ? parent_bounds
                : NSMakeRect(0.0, 0.0, static_cast<CGFloat>(spec.width), static_cast<CGFloat>(spec.height));

        impl.logical_width = std::max(1, static_cast<int>(std::lround(initial_frame.size.width)));
        impl.logical_height = std::max(1, static_cast<int>(std::lround(initial_frame.size.height)));

        CGFloat backing_scale = 1.0;
        if (parent_view.window != nil && parent_view.window.backingScaleFactor > 0.0) {
            backing_scale = parent_view.window.backingScaleFactor;
        }
        impl.pixel_scale = std::clamp(static_cast<float>(backing_scale), 0.5f, 4.f);

        impl.child_view = [[IthacaEmbeddedMetalView alloc] initWithFrame:initial_frame];
        impl.child_view.autoresizingMask = NSViewWidthSizable | NSViewHeightSizable;
        impl.child_view->impl = &impl;
        impl.metal_layer = (CAMetalLayer*)impl.child_view.layer;
        if (impl.metal_layer == nil) {
            return makeError(ErrorCode::Device, "EmbeddedView::attach: failed to create CAMetalLayer");
        }
        impl.metal_layer.device = impl.device;
        impl.metal_layer.pixelFormat = MTLPixelFormatBGRA8Unorm;
        impl.metal_layer.framebufferOnly = YES;
        impl.syncDrawableSize();

        [parent_view addSubview:impl.child_view];
        impl.mac_dialogs.setView(impl.child_view);

        IMGUI_CHECKVERSION();
        impl.imgui_ctx = ImGui::CreateContext();
        if (impl.imgui_ctx == nullptr) {
            return makeError(ErrorCode::Internal, "EmbeddedView::attach: ImGui::CreateContext failed");
        }
        impl.gui_state.theme = spec.theme;
        impl.gui_state.ui_scale = std::clamp(spec.ui_scale, 0.5f, 3.0f);

        {
            ScopedGuiContext guard(impl.imgui_ctx, impl.gui_state);
            ImGuiIO& io = ImGui::GetIO();
            io.IniFilename = nullptr;
            io.LogFilename = nullptr;
            io.ConfigMacOSXBehaviors = true;
            io.BackendPlatformName = "ithaca_embedded_macos";
            io.BackendFlags |= ImGuiBackendFlags_HasMouseCursors;
            io.DisplaySize = ImVec2(static_cast<float>(impl.logical_width), static_cast<float>(impl.logical_height));
            io.DisplayFramebufferScale = ImVec2(impl.pixel_scale, impl.pixel_scale);

            ImGuiPlatformIO& pio = ImGui::GetPlatformIO();
            pio.Platform_ClipboardUserData = &impl;
            pio.Platform_GetClipboardTextFn = &imguiGetClipboard;
            pio.Platform_SetClipboardTextFn = &imguiSetClipboard;

            if (!ImGui_ImplMetal_Init(impl.device)) {
                return makeError(ErrorCode::Device, "EmbeddedView::attach: ImGui_ImplMetal_Init failed");
            }
            impl.metal_backend_ready = true;

            setUiScale(impl.gui_state.ui_scale);
            setTheme(impl.gui_state.theme);
            loadFonts(impl.pixel_scale);
            if (!ImGui_ImplMetal_CreateDeviceObjects(impl.device)) {
                return makeError(ErrorCode::Device, "EmbeddedView::attach: ImGui_ImplMetal_CreateDeviceObjects failed");
            }

            impl.image_store = std::make_unique<ImageStore>(*impl.renderer_owned);
            impl.shared.images = impl.image_store.get();
            impl.shared.renderer = impl.renderer_owned.get();
            impl.ui = std::make_unique<ImGuiUi>(impl.shared);

            impl.system_state.window_visible = (impl.child_view.window != nil && impl.child_view.window.isVisible);
            impl.system_state.window_focused = (impl.child_view.window != nil && impl.child_view.window.isKeyWindow);
            impl.system_state.window_minimized =
                (impl.child_view.window != nil && impl.child_view.window.isMiniaturized);

            impl.app = make(impl);
            if (!impl.app) {
                return makeError(ErrorCode::Internal, "EmbeddedView::attach: application factory returned nullptr");
            }
        }

        impl.attached = true;
        impl.startTimer();
    }

    LOG_INFO("gui", "EmbeddedView attached (%s): %dx%d points, scale %.2f, target_fps %.1f", spec.app_id.c_str(),
             impl.logical_width, impl.logical_height, static_cast<double>(impl.pixel_scale),
             static_cast<double>(spec.target_fps));
    return view;
}

render::RendererStats EmbeddedView::detach() { return impl_->detach(); }

bool EmbeddedView::isAttached() const noexcept { return impl_->attached; }

void EmbeddedView::setSize(int width, int height) {
    if (!impl_->attached) return;
    const int clamped_w = std::max(width, impl_->spec.min_width);
    const int clamped_h = std::max(height, impl_->spec.min_height);
    impl_->applyLogicalSize(clamped_w, clamped_h, true);
}

void EmbeddedView::setPixelScale(float scale) {
    if (!impl_->attached || scale <= 0.f) return;
    impl_->onBackingScaleChanged(scale);
}

void EmbeddedView::setPaused(bool paused) {
    impl_->paused = paused;
    if (impl_->display_link != nil) {
        if (@available(macOS 14.0, *)) {
            ((CADisplayLink*)impl_->display_link).paused = paused ? YES : NO;
        }
    }
}

bool EmbeddedView::isPaused() const noexcept { return impl_->paused; }

bool EmbeddedView::renderFrame() { return impl_->renderFrame(); }

AppServices& EmbeddedView::services() { return *impl_; }

render::IRenderer& EmbeddedView::renderer() { return *impl_->renderer_owned; }

const view::FrameInfo& EmbeddedView::lastFrame() const { return impl_->frame_info; }

render::PixelSize EmbeddedView::framePixelSize() const { return impl_->currentPixelSize(); }

Result<io::Image> EmbeddedView::captureFrame() { return impl_->capture(); }

std::optional<view::Box> EmbeddedView::lastBox(const std::string& id) const {
    if (!impl_->attached || !impl_->ui) return std::nullopt;
    return impl_->ui->findBox(id);
}

void EmbeddedView::injectMouseMove(view::Vec pos) {
    if (!impl_->attached || impl_->imgui_ctx == nullptr) return;
    ScopedGuiContext guard(impl_->imgui_ctx, impl_->gui_state);
    ImGui::GetIO().AddMousePosEvent(pos.x, pos.y);
}

void EmbeddedView::injectMouseButton(int button, bool down) {
    if (!impl_->attached || impl_->imgui_ctx == nullptr) return;
    if (button < 0 || button >= 3) return;
    ScopedGuiContext guard(impl_->imgui_ctx, impl_->gui_state);
    ImGui::GetIO().AddMouseButtonEvent(button, down);
}

void EmbeddedView::injectMouseWheel(float delta) {
    if (!impl_->attached || impl_->imgui_ctx == nullptr) return;
    ScopedGuiContext guard(impl_->imgui_ctx, impl_->gui_state);
    ImGui::GetIO().AddMouseWheelEvent(0.f, delta);
}

void EmbeddedView::injectKey(view::Key key, bool down) {
    if (!impl_->attached || impl_->imgui_ctx == nullptr) return;
    const ImGuiKey imgui_key = toImGuiKey(key);
    if (imgui_key == ImGuiKey_None) return;
    ScopedGuiContext guard(impl_->imgui_ctx, impl_->gui_state);
    ImGui::GetIO().AddKeyEvent(imgui_key, down);
}

void EmbeddedView::injectModifiers(uint8_t mods) {
    if (!impl_->attached || impl_->imgui_ctx == nullptr) return;
    ScopedGuiContext guard(impl_->imgui_ctx, impl_->gui_state);
    sendModsToImGui(ImGui::GetIO(), mods);
}

void EmbeddedView::injectText(const std::string& utf8) {
    if (!impl_->attached || impl_->imgui_ctx == nullptr) return;
    ScopedGuiContext guard(impl_->imgui_ctx, impl_->gui_state);
    ImGui::GetIO().AddInputCharactersUTF8(utf8.c_str());
}

void EmbeddedView::injectDrop(const std::vector<std::string>& paths) {
    if (!impl_->attached || paths.empty()) return;
    impl_->drops_ready.push_back(paths);
}

void EmbeddedView::injectSystemEvent(const SystemEvent& event) {
    if (!impl_->attached) return;
    impl_->system_events.push_back(event);
}

}  // namespace ithaca::gui
