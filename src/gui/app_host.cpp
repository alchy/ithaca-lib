// @component gui
// @purpose   Okno a smycka aplikace (AppHost, runApp, runHeadless): SDL3, kontext OpenGL 3.3, ImGui, sluzby okna vcetne systemove integrace, snimek okna.
// @depends   log, util, io, render_api, render
// @thread    gui
//
// Jedine misto vrstvy gui, ktere mluvi se SDL. Kresleni widgetu jde pres backend ImGui pro
// OpenGL 3; textury obrazku a cile mimo obrazovku pres render::IRenderer. Ikonu v oznamovaci
// oblasti, notifikace, zamceni relace a necinnost obstarava SystemPort (system_ports.h); tady se
// jen overuje vstup, skryva text notifikace a udalosti se dorucuji obsluze na zacatku snimku.
//
// Beh bez okna (AppSpec::headless): kontext ImGui s postavenym atlasem pisem a rucne nastavenou
// velikosti plochy, zadne SDL ani OpenGL; renderer je render::MemoryRenderer.
#include "dialog_results.h"
#include "fonts.h"
#include "gui_context.h"
#include "imgui_ui.h"
#include "input_map.h"
#include "system_ports.h"
#include "theme_internal.h"

#include <ithaca/gui/app.h>
#include <ithaca/gui/texts.h>
#include <ithaca/io/flat_json.h>
#include <ithaca/io/native_vfs.h>
#include <ithaca/log/app_log.h>
#include <ithaca/log/log.h>
#include <ithaca/render/memory_renderer.h>
#include <ithaca/render/opengl.h>
#include <ithaca/util/config_dir.h>
#include <ithaca/util/utf8_path.h>

#include <SDL3/SDL.h>
#include <imgui.h>
#include <imgui_impl_opengl3.h>
#include <imgui_impl_sdl3.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <optional>
#include <system_error>
#include <thread>
#include <vector>

#if defined(__APPLE__)
#include <objc/message.h>
#include <objc/runtime.h>
#endif
#if defined(_WIN32)
#include <windows.h>
#endif

namespace ithaca::gui {

namespace {

using Clock = std::chrono::steady_clock;

float millisecondsSince(Clock::time_point start) { return std::chrono::duration<float, std::milli>(Clock::now() - start).count(); }

// Data jednoho otevreneho systemoveho dialogu. Zije od otevreni do zpetneho volani SDL, i kdyby
// okno mezitim zaniklo (vysledky drzi sdileny ukazatel).
struct DialogCall {
    std::shared_ptr<DialogResults> results;
    view::DialogId id = 0;
    std::vector<view::FileFilter> filters;           // retezce, na ktere ukazuji sdl_filters
    std::vector<SDL_DialogFileFilter> sdl_filters;
    std::string start;
};

// Zpetne volani SDL: muze prijit z libovolneho vlakna. Jen ulozi vysledek.
void SDLCALL onDialogDone(void* userdata, const char* const* files, int) {
    DialogCall* call = static_cast<DialogCall*>(userdata);
    std::vector<std::string> paths;
    // NULL (ne ukazatel na NULL) = chyba platformy; stranka ji uvidi jako zruseni, proto aspon log.
    if (files == nullptr) LOG_WARN("gui", "system dialog failed: %s", SDL_GetError());
    if (files != nullptr) {
        for (int i = 0; files[i] != nullptr; ++i) paths.emplace_back(files[i]);
    }
    call->results->complete(call->id, std::move(paths));
    delete call;
}

// Systemove dialogy pres SDL. Bez okna (window == nullptr) dialog otevrit nejde a vraci se 0.
class SdlDialogs final : public view::Dialogs {
public:
    void setWindow(SDL_Window* window) { window_ = window; }

    view::DialogId openFile(const std::vector<view::FileFilter>& filters, const std::string& start_dir, bool many) override {
        DialogCall* call = makeCall(filters, start_dir);
        if (call == nullptr) return 0;
        const view::DialogId id = call->id;
        SDL_ShowOpenFileDialog(onDialogDone, call, window_, call->sdl_filters.data(), static_cast<int>(call->sdl_filters.size()),
                               call->start.empty() ? nullptr : call->start.c_str(), many);
        return id;
    }
    view::DialogId openFolder(const std::string& start_dir) override {
        DialogCall* call = makeCall({}, start_dir);
        if (call == nullptr) return 0;
        const view::DialogId id = call->id;
        SDL_ShowOpenFolderDialog(onDialogDone, call, window_, call->start.empty() ? nullptr : call->start.c_str(), false);
        return id;
    }
    view::DialogId saveFile(const std::vector<view::FileFilter>& filters, const std::string& start_path) override {
        DialogCall* call = makeCall(filters, start_path);
        if (call == nullptr) return 0;
        const view::DialogId id = call->id;
        SDL_ShowSaveFileDialog(onDialogDone, call, window_, call->sdl_filters.data(), static_cast<int>(call->sdl_filters.size()),
                               call->start.empty() ? nullptr : call->start.c_str());
        return id;
    }
    bool take(view::DialogId id, std::vector<std::string>& paths) override { return results_->take(id, paths); }

private:
    DialogCall* makeCall(const std::vector<view::FileFilter>& filters, const std::string& start) {
        if (window_ == nullptr) {
            LOG_WARN("gui", "system dialog requested without a window (headless run)");
            return nullptr;
        }
        DialogCall* call = new DialogCall();
        call->results = results_;
        call->id = results_->begin();
        call->filters = filters;
        call->start = start;
        for (const view::FileFilter& filter : call->filters) {
            call->sdl_filters.push_back(SDL_DialogFileFilter{filter.name.c_str(), filter.pattern.c_str()});
        }
        return call;
    }

    SDL_Window* window_ = nullptr;
    std::shared_ptr<DialogResults> results_ = std::make_shared<DialogResults>();
};

// Poloha a velikost okna ulozena v <slozka konfigurace>/<app>.window.json.
struct WindowState {
    bool has_position = false;
    int  x = 0;
    int  y = 0;
    int  width = 0;
    int  height = 0;
};

// Kdyz byl pri ulozeni pripojeny dalsi monitor a ted neni, muze byt poloha mimo viditelnou
// plochu. Okno musi s nekterym displejem sdilet aspon 100 x 100 bodu, jinak se poloha zahodi.
bool positionVisible(const WindowState& state) {
    int count = 0;
    SDL_DisplayID* displays = SDL_GetDisplays(&count);
    bool visible = false;
    for (int i = 0; displays != nullptr && i < count && !visible; ++i) {
        SDL_Rect bounds;
        if (!SDL_GetDisplayBounds(displays[i], &bounds)) continue;
        const int overlap_w = std::min(state.x + state.width, bounds.x + bounds.w) - std::max(state.x, bounds.x);
        const int overlap_h = std::min(state.y + state.height, bounds.y + bounds.h) - std::max(state.y, bounds.y);
        visible = overlap_w >= 100 && overlap_h >= 100;
    }
    SDL_free(displays);
    return visible;
}

// Nativni ochrana okna proti snimani obrazovky (Windows WDA_EXCLUDEFROMCAPTURE, macOS NSWindowSharingNone).
bool setNativeWindowCaptureProtection(SDL_Window* window, bool enabled) {
    if (window == nullptr) return false;
#if defined(__APPLE__)
    const SDL_PropertiesID props = SDL_GetWindowProperties(window);
    const id ns_window = static_cast<id>(SDL_GetPointerProperty(props, SDL_PROP_WINDOW_COCOA_WINDOW_POINTER, nullptr));
    if (ns_window == nullptr) return false;
    // NSWindowSharingNone = 0, NSWindowSharingReadOnly = 1.
    // Poznamka: u doposud nezobrazeneho (hidden) okna nema NSWindow jeste windowNumber na
    // WindowServeru, takze getter [nsWindow sharingType] vraci 0; NSWindow si ale nastavenou
    // hodnotu pamatuje a uplatni ji na WindowServeru. Overime proto respondsToSelector:.
    const SEL set_sel = sel_registerName("setSharingType:");
    const SEL responds_sel = sel_registerName("respondsToSelector:");
    auto send_responds = reinterpret_cast<signed char (*)(id, SEL, SEL)>(objc_msgSend);
    if (!send_responds(ns_window, responds_sel, set_sel)) return false;
    auto send_set = reinterpret_cast<void (*)(id, SEL, unsigned long)>(objc_msgSend);
    send_set(ns_window, set_sel, enabled ? 0UL : 1UL);
    return true;
#elif defined(_WIN32)
    const SDL_PropertiesID props = SDL_GetWindowProperties(window);
    HWND hwnd = static_cast<HWND>(SDL_GetPointerProperty(props, SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr));
    if (hwnd == nullptr) return false;
    constexpr DWORD kWdaNone = 0x00000000;
    constexpr DWORD kWdaExcludeFromCapture = 0x00000011;
    return SetWindowDisplayAffinity(hwnd, enabled ? kWdaExcludeFromCapture : kWdaNone) != FALSE;
#else
    (void)enabled;
    return false;
#endif
}

// Doplni do aktualni polozky systemove schranky priznaky proti archivaci ve spravcich schranky.
void markNativeClipboardSensitive() {
#if defined(__APPLE__)
    const Class pb_class = objc_getClass("NSPasteboard");
    const Class str_class = objc_getClass("NSString");
    const Class data_class = objc_getClass("NSData");
    if (pb_class == nullptr || str_class == nullptr || data_class == nullptr) return;
    auto send_id = reinterpret_cast<id (*)(id, SEL)>(objc_msgSend);
    auto send_str = reinterpret_cast<id (*)(id, SEL, const char*)>(objc_msgSend);
    auto send_set_data = reinterpret_cast<unsigned char (*)(id, SEL, id, id)>(objc_msgSend);
    const id pb = send_id(reinterpret_cast<id>(pb_class), sel_registerName("generalPasteboard"));
    const id empty_data = send_id(reinterpret_cast<id>(data_class), sel_registerName("data"));
    if (pb == nullptr || empty_data == nullptr) return;
    const SEL str_sel = sel_registerName("stringWithUTF8String:");
    const SEL set_sel = sel_registerName("setData:forType:");
    const id concealed = send_str(reinterpret_cast<id>(str_class), str_sel, "org.nspasteboard.ConcealedType");
    const id transient = send_str(reinterpret_cast<id>(str_class), str_sel, "org.nspasteboard.TransientType");
    if (concealed != nullptr) send_set_data(pb, set_sel, empty_data, concealed);
    if (transient != nullptr) send_set_data(pb, set_sel, empty_data, transient);
#elif defined(_WIN32)
    if (OpenClipboard(nullptr) != FALSE) {
        const UINT exclude_fmt = RegisterClipboardFormatW(L"ExcludeClipboardContentFromMonitorProcessing");
        const UINT history_fmt = RegisterClipboardFormatW(L"CanIncludeInClipboardHistory");
        if (exclude_fmt != 0) {
            HGLOBAL mem = GlobalAlloc(GMEM_MOVEABLE | GMEM_ZEROINIT, sizeof(DWORD));
            if (mem != nullptr && SetClipboardData(exclude_fmt, mem) == nullptr) GlobalFree(mem);
        }
        if (history_fmt != 0) {
            HGLOBAL mem = GlobalAlloc(GMEM_MOVEABLE | GMEM_ZEROINIT, sizeof(DWORD));
            if (mem != nullptr && SetClipboardData(history_fmt, mem) == nullptr) GlobalFree(mem);
        }
        CloseClipboard();
    }
#endif
}

}  // namespace

struct AppHost::Impl final : AppServices {
    AppSpec spec;
    bool    windowed = false;                    // true = SDL okno a OpenGL; false = beh bez okna
    bool    sdl_ready = false;
    bool    backends_ready = false;
    bool    closed = false;
    SDL_Window*             window = nullptr;
    SDL_GLContext           gl_context = nullptr;
    ImGuiContext*           imgui_ = nullptr;
    mutable GuiContextState gui_state_;
    float                   pixel_scale = 1.f;

    std::unique_ptr<render::IRenderer> renderer_owned;
    std::unique_ptr<ImageStore>        image_store;
    UiShared                           shared;
    std::unique_ptr<ImGuiUi>           ui;
    std::unique_ptr<view::IApp>        app;
    SdlDialogs                         system_dialogs;

    std::vector<std::function<void()>> deferred;
    std::vector<std::string>           drop_paths;       // prave sbirana sada pretazenych souboru
    std::vector<std::vector<std::string>> drops_ready;   // hotove sady pro IApp::onDrop
    std::string                        screenshot_path;
    std::string                        window_state_path; // prazdne = poloha okna se neuklada
    render::TargetId                   capture_target;
    view::FrameInfo                    frame_info;
    render::RendererStats              final_stats;
    bool    quit = false;
    bool    close_requested = false;
    bool    has_draw_data = false;
    FramePacing pacing;

    std::string       headless_clipboard;
    bool              sensitive_clipboard_pending = false;
    std::string       sensitive_clipboard_value;
    Clock::time_point sensitive_clipboard_deadline{};
    double            sensitive_clipboard_gui_deadline = 0.0;
    bool              screen_capture_protected_requested = false;
    bool              screen_capture_protected_active = false;

    std::shared_ptr<SystemPort>  system_port;          // nikdy nullptr po open()
    SystemEventHandler           system_handler;
    std::vector<SystemEvent>     system_events;        // z SDL a injectSystemEvent; port se pridava v frame()
    SystemState                  system_state;

    // ---- AppServices ------------------------------------------------------------------------------
    void setTitle(const std::string& title) override {
        if (window) SDL_SetWindowTitle(window, title.c_str());
    }
    void requestQuit() override { quit = true; }
    Status openUrl(const std::string& url) override {
        if (!windowed) return makeError(ErrorCode::Unsupported, "openUrl: no window (headless run)");
        if (!SDL_OpenURL(url.c_str())) return makeError(ErrorCode::Device, std::string("openUrl: ") + SDL_GetError());
        return okStatus();
    }
    Status revealInFileManager(const std::string& path) override {
        std::error_code ec;
        const std::filesystem::path target = util::u8path(path);
        if (path.empty() || !std::filesystem::exists(target, ec)) return makeError(ErrorCode::NotFound, "revealInFileManager: path does not exist");
        if (!windowed) return makeError(ErrorCode::Unsupported, "revealInFileManager: no window (headless run)");
        // Slozka se otevre sama, u souboru slozka, ve ktere lezi. Adresa file:// s kodovanim znaku.
        const std::filesystem::path folder = std::filesystem::is_directory(target, ec) ? target : target.parent_path();
        const std::string absolute = util::u8str(std::filesystem::absolute(folder, ec));
        std::string url = "file://";
        static const char* const kHex = "0123456789ABCDEF";
        for (const char raw : absolute) {
            const unsigned char c = static_cast<unsigned char>(raw);
            const bool plain = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '/' || c == '-' || c == '_' || c == '.' || c == '~';
            if (plain) {
                url += static_cast<char>(c);
            } else {
                url += '%';
                url += kHex[c >> 4];
                url += kHex[c & 15];
            }
        }
        if (!SDL_OpenURL(url.c_str())) return makeError(ErrorCode::Device, std::string("revealInFileManager: ") + SDL_GetError());
        return okStatus();
    }
    void setFramePacing(const FramePacing& new_pacing) override {
        pacing = new_pacing;
        if (windowed && !spec.hidden) SDL_GL_SetSwapInterval(std::max(0, pacing.swap_interval));
    }
    void setWindowSize(int width, int height) override {
        if (width <= 0 || height <= 0) return;
        width = std::max(width, spec.min_width);
        height = std::max(height, spec.min_height);
        if (windowed) SDL_SetWindowSize(window, width, height);
        spec.width = width;                          // beh bez okna: velikost plochy od dalsiho snimku
        spec.height = height;
    }
    void setClipboardText(const std::string& text) override {
        if (windowed) {
            SDL_SetClipboardText(text.c_str());
        } else {
            headless_clipboard = text;
        }
        if (sensitive_clipboard_pending && text != sensitive_clipboard_value) {
            sensitive_clipboard_pending = false;
            sensitive_clipboard_value.clear();
        }
    }
    std::string clipboardText() const override {
        if (!windowed) return headless_clipboard;
        char* raw = SDL_GetClipboardText();
        if (raw == nullptr) return {};
        std::string out(raw);
        SDL_free(raw);
        return out;
    }
    void setSensitiveClipboardText(const std::string& text, uint32_t clear_after_ms) override {
        setClipboardText(text);
        if (text.empty()) {
            sensitive_clipboard_pending = false;
            sensitive_clipboard_value.clear();
            return;
        }
        if (windowed) markNativeClipboardSensitive();
        sensitive_clipboard_pending = true;
        sensitive_clipboard_value = text;
        sensitive_clipboard_deadline = Clock::now() + std::chrono::milliseconds(clear_after_ms);
        double now_gui = 0.0;
        if (imgui_ != nullptr) {
            ScopedGuiContext ctx_guard(imgui_, gui_state_);
            now_gui = ImGui::GetTime();
        }
        sensitive_clipboard_gui_deadline = now_gui + static_cast<double>(clear_after_ms) / 1000.0;
    }
    bool setScreenCaptureProtected(bool enabled) override {
        screen_capture_protected_requested = enabled;
        if (!windowed || window == nullptr) {
            screen_capture_protected_active = false;
            return false;
        }
        if (setNativeWindowCaptureProtection(window, enabled)) {
            screen_capture_protected_active = enabled;
            return true;
        }
        screen_capture_protected_active = false;
        return false;
    }
    bool isScreenCaptureProtected() const override {
        return screen_capture_protected_active;
    }
    view::Dialogs& dialogs() override { return system_dialogs; }

    Status setTrayIcon(const TrayIcon& tray) override {
        Status status = validateTrayIcon(tray);
        if (status.ok()) status = system_port->showTray(tray);
        if (status.ok()) LOG_INFO("gui", "tray icon shown, %d menu items", static_cast<int>(tray.menu.size()));
        else LOG_WARN("gui", "tray icon not shown: %s", errorText(status).c_str());
        return status;
    }
    void removeTrayIcon() override { system_port->hideTray(); }
    Status showNotification(const Notification& notification) override {
        // Do logu jen uroven soukromi a vysledek: titulek, text i id mohou byt soukrome.
        const int privacy = static_cast<int>(notification.privacy);
        Result<SystemNotification> visible = applyNotificationPrivacy(notification, spec.title);
        const Status status = visible.ok() ? system_port->showNotification(visible.value()) : Status(visible.error());
        if (status.ok()) LOG_DEBUG("gui", "notification shown, privacy %d", privacy);
        else LOG_WARN("gui", "notification not shown, privacy %d: %s", privacy, errorText(status).c_str());
        return status;
    }
    void setSystemEventHandler(SystemEventHandler handler) override { system_handler = std::move(handler); }
    SystemState systemState() const override { return system_state; }
    std::optional<uint64_t> userIdleMilliseconds() const override { return system_port->userIdleMilliseconds(); }
    void setWindowVisible(bool visible) override {
        if (windowed && window != nullptr) {
            if (visible) {
                SDL_ShowWindow(window);
                SDL_RestoreWindow(window);
                SDL_RaiseWindow(window);
                activateCurrentProcessWindow();
            } else {
                SDL_HideWindow(window);
            }
        }
        system_state.window_visible = visible;      // SDL potvrdi udalosti SHOWN/HIDDEN
        if (visible) system_state.window_minimized = false;
    }
    Images& images() override { return *image_store; }
    void defer(std::function<void()> fn) override {
        if (fn) deferred.push_back(std::move(fn));
    }
    void requestScreenshot(const std::string& path) override { screenshot_path = path; }
    view::Vec windowSize() const override {
        if (imgui_ == nullptr) return {static_cast<float>(spec.width), static_cast<float>(spec.height)};
        ScopedGuiContext ctx_guard(imgui_, gui_state_);
        const ImVec2 size = ImGui::GetIO().DisplaySize;
        return {size.x, size.y};
    }
    float pixelScale() const override { return pixel_scale; }
    render::IRenderer& renderer() override { return *renderer_owned; }

    std::vector<DisplayInfo> displays() const override {
        std::vector<DisplayInfo> out;
        if (!sdl_ready) return out;
        int count = 0;
        SDL_DisplayID* ids = SDL_GetDisplays(&count);
        const SDL_DisplayID primary_id = SDL_GetPrimaryDisplay();
        for (int i = 0; ids != nullptr && i < count; ++i) {
            SDL_Rect bounds{};
            if (!SDL_GetDisplayBounds(ids[i], &bounds)) continue;
            DisplayInfo info;
            info.index = i;
            const char* raw_name = SDL_GetDisplayName(ids[i]);
            info.name = raw_name ? raw_name : ("Display " + std::to_string(i));
            info.x = bounds.x;
            info.y = bounds.y;
            info.width = bounds.w;
            info.height = bounds.h;
            info.primary = (ids[i] == primary_id);
            out.push_back(std::move(info));
        }
        SDL_free(ids);
        return out;
    }

    bool isFullscreen() const override {
        if (!windowed || window == nullptr) return false;
        return (SDL_GetWindowFlags(window) & SDL_WINDOW_FULLSCREEN) != 0;
    }

    void setFullscreen(bool enabled, int display_index = -1) override {
        if (!windowed || window == nullptr) return;
        if (display_index >= 0) {
            const auto list = displays();
            if (display_index < static_cast<int>(list.size())) {
                const auto& d = list[static_cast<size_t>(display_index)];
                if (isFullscreen()) SDL_SetWindowFullscreen(window, false);
                SDL_SetWindowPosition(window, d.x + 20, d.y + 20);
                if (!enabled) {
                    SDL_SetWindowSize(window, std::min(spec.width, d.width), std::min(spec.height, d.height));
                }
            }
        }
        SDL_SetWindowFullscreen(window, enabled);
        pixel_scale = SDL_GetWindowPixelDensity(window);
        if (pixel_scale <= 0.f) pixel_scale = 1.f;
    }

    // ---- stavba a uklid ------------------------------------------------------------------------------
    Status openWindow();
    Status openHeadless();
    void   loadWindowState(WindowState& state);
    void   saveWindowState();
    void   pollEvents();
    void   dispatchSystemEvents();
    Result<io::Image> capture();
    render::RendererStats close();
};

// Najde soubor s polohou okna a nacte ho. Chyby se jen zapisi do logu - okno se otevre ve vychozi
// poloze.
void AppHost::Impl::loadWindowState(WindowState& state) {
    if (!spec.remember_window) return;
    Result<util::AppDirs> dirs = util::appDirs(spec.app_id, spec.config_dir);
    if (!dirs.ok()) {
        LOG_WARN("gui", "window position is not remembered: %s", errorText(dirs.error()).c_str());
        return;
    }
    Result<std::string> path = util::configFile(dirs.value(), ".window.json");
    if (!path.ok()) return;
    window_state_path = path.value();
    Result<io::FlatJson> file = io::FlatJson::load(io::nativeVfs(), window_state_path);
    if (!file.ok()) return;                              // prvni spusteni: soubor jeste neni
    const io::FlatJson& json = file.value();
    state.width = json.i("width", 0);
    state.height = json.i("height", 0);
    state.has_position = json.has("x") && json.has("y");
    state.x = json.i("x", 0);
    state.y = json.i("y", 0);
}

void AppHost::Impl::saveWindowState() {
    if (window_state_path.empty() || window == nullptr) return;
    int x = 0, y = 0, width = 0, height = 0;
    SDL_GetWindowPosition(window, &x, &y);
    SDL_GetWindowSize(window, &width, &height);
    if (width <= 0 || height <= 0) return;
    io::FlatJsonWriter writer;
    writer.i("x", x);
    writer.i("y", y);
    writer.i("width", width);
    writer.i("height", height);
    const Status status = writer.save(io::nativeVfs(), window_state_path);
    if (!status.ok()) LOG_WARN("gui", "cannot save window position: %s", errorText(status).c_str());
}

Status AppHost::Impl::openWindow() {
    // Skryte okno (testy, snimky bez obsluhy) nema brat ikonu v Docku ani fokus.
    if (spec.hidden) SDL_SetHint(SDL_HINT_MAC_BACKGROUND_APP, "1");
    if (!SDL_Init(SDL_INIT_VIDEO)) return makeError(ErrorCode::Unsupported, std::string("SDL_Init: ") + SDL_GetError());
    sdl_ready = true;

    // OpenGL 3.3 core; "forward compatible" je nutne na macOS a jinde nevadi.
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS, SDL_GL_CONTEXT_FORWARD_COMPATIBLE_FLAG);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);

    WindowState state;
    loadWindowState(state);
    const int width = state.width >= spec.min_width ? state.width : spec.width;
    const int height = state.height >= spec.min_height ? state.height : spec.height;

    // Okno vznika skryte a ukaze se az na spravnem miste (jinak by probliklo jinde).
    SDL_WindowFlags flags = SDL_WINDOW_OPENGL | SDL_WINDOW_HIDDEN | SDL_WINDOW_HIGH_PIXEL_DENSITY;
    if (spec.resizable) flags |= SDL_WINDOW_RESIZABLE;
    window = SDL_CreateWindow(spec.title.c_str(), width, height, flags);
    if (window == nullptr) return makeError(ErrorCode::Unsupported, std::string("SDL_CreateWindow: ") + SDL_GetError());
    if (!spec.hidden && spec.window_icon.valid() && spec.window_icon.format == io::PixelFormat::Rgba8) {
        SDL_Surface* icon_surface = SDL_CreateSurfaceFrom(
            spec.window_icon.width, spec.window_icon.height, SDL_PIXELFORMAT_RGBA32,
            const_cast<uint8_t*>(spec.window_icon.pixels.data()), spec.window_icon.stride);
        if (icon_surface != nullptr) {
            SDL_SetWindowIcon(window, icon_surface);
            SDL_DestroySurface(icon_surface);
        }
        setProcessApplicationIcon(spec.window_icon);
    }
    if (spec.min_width > 0 && spec.min_height > 0) SDL_SetWindowMinimumSize(window, spec.min_width, spec.min_height);
    if (spec.display_index >= 0) {
        const auto list = displays();
        if (spec.display_index < static_cast<int>(list.size())) {
            const auto& d = list[static_cast<size_t>(spec.display_index)];
            SDL_SetWindowPosition(window, d.x + 20, d.y + 20);
        }
    } else if (state.has_position) {
        state.width = width;
        state.height = height;
        if (positionVisible(state)) SDL_SetWindowPosition(window, state.x, state.y);
    }
    if (spec.fullscreen && !spec.hidden) {
        SDL_SetWindowFullscreen(window, true);
    }

    gl_context = SDL_GL_CreateContext(window);
    if (gl_context == nullptr) return makeError(ErrorCode::Device, std::string("SDL_GL_CreateContext: ") + SDL_GetError());
    SDL_GL_MakeCurrent(window, gl_context);
    // Skryte okno neceka na obnovu obrazovky (testy maji byt rychle).
    SDL_GL_SetSwapInterval(spec.hidden ? 0 : spec.swap_interval);

    Result<std::unique_ptr<render::IRenderer>> gl = render::createOpenGlRenderer(reinterpret_cast<render::GlLoader>(SDL_GL_GetProcAddress));
    if (!gl.ok()) return gl.error();
    renderer_owned = gl.take();

    IMGUI_CHECKVERSION();
    imgui_ = ImGui::CreateContext();
    if (imgui_ == nullptr) return makeError(ErrorCode::Internal, "ImGui::CreateContext failed");
    ScopedGuiContext ctx_guard(imgui_, gui_state_);
    ImGuiIO& io = ImGui::GetIO();
    io.UserData = &gui_state_;
    io.IniFilename = nullptr;                        // rozvrzeni ImGui se neuklada (jedno korenove okno)
    io.LogFilename = nullptr;
    pixel_scale = SDL_GetWindowPixelDensity(window);
    if (pixel_scale <= 0.f) pixel_scale = 1.f;
    loadFonts(pixel_scale);
    if (!ImGui_ImplSDL3_InitForOpenGL(window, gl_context)) return makeError(ErrorCode::Device, "ImGui SDL3 backend failed to start");
    if (!ImGui_ImplOpenGL3_Init("#version 330 core")) {
        ImGui_ImplSDL3_Shutdown();
        return makeError(ErrorCode::Device, "ImGui OpenGL3 backend failed to start");
    }
    backends_ready = true;
    system_dialogs.setWindow(window);
    if (!spec.hidden) SDL_ShowWindow(window);
    LOG_INFO("gui", "window %dx%d points, pixel scale %.2f, video driver %s%s", width, height, static_cast<double>(pixel_scale),
             SDL_GetCurrentVideoDriver(), spec.hidden ? ", hidden" : "");
    return okStatus();
}

Status AppHost::Impl::openHeadless() {
    renderer_owned = std::make_unique<render::MemoryRenderer>();
    IMGUI_CHECKVERSION();
    imgui_ = ImGui::CreateContext();
    if (imgui_ == nullptr) return makeError(ErrorCode::Internal, "ImGui::CreateContext failed");
    ScopedGuiContext ctx_guard(imgui_, gui_state_);
    ImGuiIO& io = ImGui::GetIO();
    io.UserData = &gui_state_;
    io.IniFilename = nullptr;
    io.LogFilename = nullptr;
    io.DisplaySize = ImVec2(static_cast<float>(spec.width), static_cast<float>(spec.height));
    io.DeltaTime = 1.f / 60.f;
    io.BackendFlags |= ImGuiBackendFlags_RendererHasVtxOffset;
    loadFonts(1.f);
    // Atlas pisem se musi postavit, i kdyz ho nikdo nenahraje do textury.
    unsigned char* pixels = nullptr;
    int atlas_width = 0;
    int atlas_height = 0;
    io.Fonts->GetTexDataAsRGBA32(&pixels, &atlas_width, &atlas_height);
    io.Fonts->SetTexID(static_cast<ImTextureID>(1));
    if (pixels == nullptr || atlas_width <= 0) return makeError(ErrorCode::Internal, "font atlas cannot be built");
    return okStatus();
}

void AppHost::Impl::pollEvents() {
    if (imgui_ == nullptr) return;
    ScopedGuiContext ctx_guard(imgui_, gui_state_);
    SDL_Event event;
    while (SDL_PollEvent(&event)) {
        ImGui_ImplSDL3_ProcessEvent(&event);
        switch (event.type) {
            case SDL_EVENT_QUIT:
                close_requested = true;
                break;
            case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
                if (event.window.windowID == SDL_GetWindowID(window)) close_requested = true;
                break;
            case SDL_EVENT_DROP_BEGIN:
                drop_paths.clear();
                break;
            case SDL_EVENT_DROP_FILE:
                if (event.drop.data != nullptr) drop_paths.emplace_back(event.drop.data);
                break;
            case SDL_EVENT_DROP_COMPLETE:
                if (!drop_paths.empty()) drops_ready.push_back(std::move(drop_paths));
                drop_paths.clear();
                break;
            case SDL_EVENT_WINDOW_FOCUS_GAINED:
            case SDL_EVENT_WINDOW_FOCUS_LOST:
            case SDL_EVENT_WINDOW_MINIMIZED:
            case SDL_EVENT_WINDOW_RESTORED:
            case SDL_EVENT_WINDOW_SHOWN:
            case SDL_EVENT_WINDOW_HIDDEN:
                if (event.window.windowID != SDL_GetWindowID(window)) break;
                if (event.type == SDL_EVENT_WINDOW_FOCUS_GAINED) system_events.push_back({SystemEventKind::WindowFocusGained, {}});
                if (event.type == SDL_EVENT_WINDOW_FOCUS_LOST) system_events.push_back({SystemEventKind::WindowFocusLost, {}});
                if (event.type == SDL_EVENT_WINDOW_MINIMIZED) system_events.push_back({SystemEventKind::WindowMinimized, {}});
                // RESTORED prichazi i po zmenseni z maximalizace: udalost jen po minimalizaci.
                if (event.type == SDL_EVENT_WINDOW_RESTORED && system_state.window_minimized) {
                    system_events.push_back({SystemEventKind::WindowRestored, {}});
                }
                if (event.type == SDL_EVENT_WINDOW_SHOWN) system_state.window_visible = true;
                if (event.type == SDL_EVENT_WINDOW_HIDDEN) system_state.window_visible = false;
                break;
            default:
                break;
        }
    }
}

// Prevezme udalosti portu, promitne vsechny do system_state a preda je obsluze (vlakno GUI).
void AppHost::Impl::dispatchSystemEvents() {
    system_port->takeEvents(system_events);
    if (system_events.empty()) return;
    std::vector<SystemEvent> events;
    events.swap(system_events);                      // obsluha muze volat sluzby, ktere pridaji dalsi
    for (const SystemEvent& event : events) {
        switch (event.kind) {
            case SystemEventKind::WindowFocusGained: system_state.window_focused = true; break;
            case SystemEventKind::WindowFocusLost: system_state.window_focused = false; break;
            case SystemEventKind::WindowMinimized: system_state.window_minimized = true; break;
            case SystemEventKind::WindowRestored: system_state.window_minimized = false; break;
            case SystemEventKind::SessionLocked:
                system_state.session_locked = true;
                LOG_INFO("gui", "OS session locked");
                break;
            case SystemEventKind::SessionUnlocked:
                system_state.session_locked = false;
                LOG_INFO("gui", "OS session unlocked");
                break;
            case SystemEventKind::NotificationClicked:
                setWindowVisible(true);              // klik na notifikaci vraci uzivatele do okna
                break;
            case SystemEventKind::TrayItemSelected:
                break;
        }
        if (system_handler) {
            const SystemEventHandler handler = system_handler;   // obsluha se smi sama vymenit
            handler(event);
        }
    }
}

Result<io::Image> AppHost::Impl::capture() {
    if (!windowed) return makeError(ErrorCode::Unsupported, "captureFrame: no window (headless run)");
    if (!has_draw_data) return makeError(ErrorCode::InvalidArgument, "captureFrame: no frame has been drawn yet");
    if (imgui_ == nullptr) return makeError(ErrorCode::Internal, "captureFrame: ImGui context is not ready");
    if (window != nullptr && gl_context != nullptr) SDL_GL_MakeCurrent(window, gl_context);
    ScopedGuiContext ctx_guard(imgui_, gui_state_);
    int width = 0;
    int height = 0;
    SDL_GetWindowSizeInPixels(window, &width, &height);
    if (width <= 0 || height <= 0) return makeError(ErrorCode::Device, "captureFrame: window has no size");
    render::IRenderer& renderer = *renderer_owned;
    if (!capture_target.valid()) {
        Result<render::TargetId> target = renderer.createTarget(width, height, false);
        if (!target.ok()) return target.error();
        capture_target = target.value();
    } else {
        const Status resized = renderer.resizeTarget(capture_target, width, height);
        if (!resized.ok()) return resized;
    }
    // Stejna kreslici data jako na obrazovce, jen do cile mimo obrazovku: funguje i u skryteho okna.
    const Palette& p = palette();
    const ImVec4 clear = ImGui::ColorConvertU32ToFloat4(colorOf(p.canvas_warm));
    const float clear_rgba[4] = {clear.x, clear.y, clear.z, 1.f};
    const Status began = renderer.beginTarget(capture_target, clear_rgba);
    if (!began.ok()) return began;
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
    renderer.endTarget();
    return renderer.readTarget(capture_target);
}

render::RendererStats AppHost::Impl::close() {
    if (closed) return final_stats;
    closed = true;
    ImGuiContext* ctx_to_destroy = nullptr;
    {
        if (windowed && window != nullptr && gl_context != nullptr) SDL_GL_MakeCurrent(window, gl_context);
        std::optional<ScopedGuiContext> ctx_guard;
        if (imgui_ != nullptr) ctx_guard.emplace(imgui_, gui_state_);
        if (app) app->onShutdown();
        if (windowed) saveWindowState();
        system_handler = nullptr;                        // obsluha drzi odkazy do aplikace
        app.reset();
        system_port.reset();                             // adapter OS odebere ikonu a odhlasi se (pred SDL_Quit)
        ui.reset();
        shared.releaseBrushTextures();                   // textury stetce (zrno, skvrny)
        image_store.reset();                             // uvolni textury obrazku
        if (renderer_owned) {
            if (capture_target.valid()) renderer_owned->destroyTarget(capture_target);
            final_stats = renderer_owned->stats();
            if (final_stats.textures != 0 || final_stats.targets != 0 || final_stats.meshes != 0) {
                LOG_WARN("gui", "resource leak at window close: %d textures, %d targets, %d meshes", final_stats.textures,
                         final_stats.targets, final_stats.meshes);
            }
        }
        if (backends_ready) {
            ImGui_ImplOpenGL3_Shutdown();
            ImGui_ImplSDL3_Shutdown();
            backends_ready = false;
        }
        if (imgui_ != nullptr) {
            ImGui::GetIO().UserData = nullptr;
            ctx_to_destroy = imgui_;
            imgui_ = nullptr;
        }
    }
    if (ctx_to_destroy != nullptr) {
        ImGui::DestroyContext(ctx_to_destroy);
    }
    renderer_owned.reset();                          // pred zanikem kontextu grafiky
    if (gl_context) SDL_GL_DestroyContext(gl_context);
    gl_context = nullptr;
    if (window) SDL_DestroyWindow(window);
    window = nullptr;
    if (sdl_ready) {
        SDL_QuitSubSystem(SDL_INIT_VIDEO);
        if (SDL_WasInit(0) == 0) SDL_Quit();
    }
    sdl_ready = false;
    return final_stats;
}

// ====== AppHost =======================================================================================

AppHost::AppHost() : impl_(std::make_unique<Impl>()) {}

AppHost::~AppHost() { impl_->close(); }

Result<std::unique_ptr<AppHost>> AppHost::open(const AppSpec& spec, const AppFactory& make) {
    if (!util::isValidAppId(spec.app_id)) return makeError(ErrorCode::InvalidArgument, "AppSpec::app_id is not a valid application id");
    if (spec.width <= 0 || spec.height <= 0) return makeError(ErrorCode::InvalidArgument, "AppSpec: window size must be positive");
    if (!make) return makeError(ErrorCode::InvalidArgument, "AppHost::open: application factory is empty");
    // Vychozi ceske texty knihovny (preklad aplikace ma prednost; po prvnim volani se nic nezapisuje).
    addLibraryTranslations();

    std::unique_ptr<AppHost> host(new AppHost());
    Impl& impl = *host->impl_;
    impl.spec = spec;
    impl.gui_state_.theme = spec.theme;
    impl.windowed = !spec.headless;
    const Status opened = impl.windowed ? impl.openWindow() : impl.openHeadless();
    if (!opened.ok()) return opened;                 // destruktor hostitele uklidi, co uz vzniklo

    ScopedGuiContext ctx_guard(impl.imgui_, impl.gui_state_);
    setUiScale(1.f);                                 // kazda instance zacina od vychoziho meritka a zvoleneho motivu
    setTheme(spec.theme);
    impl.pacing.swap_interval = spec.swap_interval;
    impl.image_store = std::make_unique<ImageStore>(*impl.renderer_owned);
    impl.shared.images = impl.image_store.get();
    impl.shared.renderer = impl.renderer_owned.get();
    impl.ui = std::make_unique<ImGuiUi>(impl.shared);
    // Adapter OS jen u viditelneho okna: skryte okno a beh bez okna (testy) nic neukazuji.
    if (spec.system_port) impl.system_port = spec.system_port;
    else if (impl.windowed && !spec.hidden) impl.system_port = makeNativeSystemPort();
    else impl.system_port = makeNullSystemPort();
    impl.system_state.window_visible = impl.windowed && !spec.hidden;
    impl.system_state.window_focused =
        impl.window != nullptr && (SDL_GetWindowFlags(impl.window) & SDL_WINDOW_INPUT_FOCUS) != 0;
    impl.system_state.session_locked = impl.system_port->sessionLocked();
    impl.app = make(impl);
    if (!impl.app) return makeError(ErrorCode::Internal, "application factory returned nullptr");
    return host;
}

bool AppHost::frame() {
    Impl& impl = *impl_;
    if (impl.closed || impl.quit || impl.imgui_ == nullptr) return false;
    if (impl.windowed && impl.window != nullptr && impl.gl_context != nullptr) {
        SDL_GL_MakeCurrent(impl.window, impl.gl_context);
    }
    ScopedGuiContext ctx_guard(impl.imgui_, impl.gui_state_);
    const Clock::time_point frame_start = Clock::now();

    // 1. Udalosti okna a zadost o zavreni.
    if (impl.windowed) impl.pollEvents();
    if (impl.close_requested) {
        impl.close_requested = false;
        if (impl.app->allowClose()) impl.quit = true;
    }
    for (std::vector<std::string>& paths : impl.drops_ready) impl.app->onDrop(paths);
    impl.drops_ready.clear();
    impl.dispatchSystemEvents();

    // 2. Odlozene funkce z minuleho snimku (zmeny struktury mimo kresleni).
    std::vector<std::function<void()>> deferred;
    deferred.swap(impl.deferred);
    for (std::function<void()>& fn : deferred) fn();

    // 3. Cekajici aktualizace obrazku z jinych vlaken, v ramci rozpoctu snimku.
    impl.image_store->pumpUploads();

    // 4. Novy snimek ImGui.
    ImGuiIO& io = ImGui::GetIO();
    if (impl.windowed) {
        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplSDL3_NewFrame();
    } else {
        io.DisplaySize = ImVec2(static_cast<float>(impl.spec.width), static_cast<float>(impl.spec.height));
        io.DeltaTime = 1.f / 60.f;
    }
    ImGui::NewFrame();

    // 5. Casovac citlive schranky, hooky aplikace a kresleni.
    ++impl.frame_info.index;
    impl.frame_info.time = ImGui::GetTime();
    impl.frame_info.delta = io.DeltaTime;
    if (impl.sensitive_clipboard_pending) {
        const bool wall_expired = Clock::now() >= impl.sensitive_clipboard_deadline;
        const bool gui_expired = !impl.windowed && impl.frame_info.time >= impl.sensitive_clipboard_gui_deadline;
        if (wall_expired || gui_expired) {
            const std::string target = impl.sensitive_clipboard_value;
            impl.sensitive_clipboard_pending = false;
            impl.sensitive_clipboard_value.clear();
            if (!target.empty() && impl.clipboardText() == target) {
                impl.setClipboardText("");
            }
        }
    }
    impl.app->onFrameBegin(impl.frame_info);
    impl.ui->beginFrame(impl.frame_info);
    impl.app->draw(*impl.ui);
    impl.ui->endFrame();
    ImGui::Render();
    impl.has_draw_data = true;

    // 6. Vykresleni, snimek okna na zadost a prezentace.
    if (impl.windowed) {
        int width = 0;
        int height = 0;
        SDL_GetWindowSizeInPixels(impl.window, &width, &height);
        const ImVec4 clear = ImGui::ColorConvertU32ToFloat4(colorOf(palette().canvas_warm));
        const float clear_rgba[4] = {clear.x, clear.y, clear.z, 1.f};
        impl.renderer_owned->beginFrame(width, height, clear_rgba);
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
    } else {
        const float clear_rgba[4] = {0.f, 0.f, 0.f, 1.f};
        impl.renderer_owned->beginFrame(impl.spec.width, impl.spec.height, clear_rgba);
    }
    if (!impl.screenshot_path.empty()) {
        Result<io::Image> image = impl.capture();
        const Status saved = image.ok() ? io::savePng(io::nativeVfs(), impl.screenshot_path, image.value()) : image.error();
        if (saved.ok()) LOG_INFO("gui", "screenshot saved: %s", impl.screenshot_path.c_str());
        else LOG_ERROR("gui", "screenshot failed (%s): %s", impl.screenshot_path.c_str(), errorText(saved).c_str());
        impl.screenshot_path.clear();
    }
    impl.frame_info.cpu_ms = millisecondsSince(frame_start);
    if (impl.windowed) {
        const Clock::time_point present_start = Clock::now();
        SDL_GL_SwapWindow(impl.window);
        impl.frame_info.present_ms = millisecondsSince(present_start);
    }

    // Strop snimku za sekundu: zbytek casu snimku se prospi (jen tempo kresleni, ne cekani na vypocet).
    // U skryteho okna (napr. --ipc-stdio helper cekajici na open_ui) SDL_GL_SwapWindow neblokuje na VSync,
    // takze se tempo vzdy zastropuje aspon na 30 FPS (0 % zbytecne spotreby CPU).
    const float effective_max_fps =
        (impl.windowed && !impl.system_state.window_visible && impl.pacing.max_fps <= 0.f) ? 30.f : impl.pacing.max_fps;
    if (effective_max_fps > 0.f) {
        const float budget_ms = 1000.f / effective_max_fps;
        const float spent_ms = millisecondsSince(frame_start);
        if (spent_ms < budget_ms) std::this_thread::sleep_for(std::chrono::duration<float, std::milli>(budget_ms - spent_ms));
    }

    if (impl.app->quitRequested()) impl.quit = true;
    return !impl.quit;
}

AppServices& AppHost::services() { return *impl_; }
render::IRenderer& AppHost::renderer() { return *impl_->renderer_owned; }
const view::FrameInfo& AppHost::lastFrame() const { return impl_->frame_info; }

render::PixelSize AppHost::framePixelSize() const {
    render::PixelSize size;
    if (impl_->windowed) SDL_GetWindowSizeInPixels(impl_->window, &size.width, &size.height);
    else size = {impl_->spec.width, impl_->spec.height};
    return size;
}

Result<io::Image> AppHost::captureFrame() { return impl_->capture(); }
std::optional<view::Box> AppHost::lastBox(const std::string& id) const {
    if (!impl_->ui) return std::nullopt;
    return impl_->ui->findBox(id);
}
render::RendererStats AppHost::close() { return impl_->close(); }

void AppHost::injectMouseMove(view::Vec pos) {
    if (impl_->closed || impl_->imgui_ == nullptr) return;
    ScopedGuiContext ctx_guard(impl_->imgui_, impl_->gui_state_);
    ImGui::GetIO().AddMousePosEvent(pos.x, pos.y);
}
void AppHost::injectMouseButton(int button, bool down) {
    if (impl_->closed || impl_->imgui_ == nullptr) return;
    if (button >= 0 && button < 3) {
        ScopedGuiContext ctx_guard(impl_->imgui_, impl_->gui_state_);
        ImGui::GetIO().AddMouseButtonEvent(button, down);
    }
}
void AppHost::injectMouseWheel(float delta) {
    if (impl_->closed || impl_->imgui_ == nullptr) return;
    ScopedGuiContext ctx_guard(impl_->imgui_, impl_->gui_state_);
    ImGui::GetIO().AddMouseWheelEvent(0.f, delta);
}
void AppHost::injectKey(view::Key key, bool down) {
    if (impl_->closed || impl_->imgui_ == nullptr) return;
    const ImGuiKey imgui_key = toImGuiKey(key);
    if (imgui_key != ImGuiKey_None) {
        ScopedGuiContext ctx_guard(impl_->imgui_, impl_->gui_state_);
        ImGui::GetIO().AddKeyEvent(imgui_key, down);
    }
}
void AppHost::injectModifiers(uint8_t mods) {
    if (impl_->closed || impl_->imgui_ == nullptr) return;
    ScopedGuiContext ctx_guard(impl_->imgui_, impl_->gui_state_);
    sendModsToImGui(ImGui::GetIO(), mods);
}
void AppHost::injectText(const std::string& utf8) {
    if (impl_->closed || impl_->imgui_ == nullptr) return;
    ScopedGuiContext ctx_guard(impl_->imgui_, impl_->gui_state_);
    ImGui::GetIO().AddInputCharactersUTF8(utf8.c_str());
}
void AppHost::injectCloseRequest() { impl_->close_requested = true; }
void AppHost::injectDrop(const std::vector<std::string>& paths) {
    if (!paths.empty()) impl_->drops_ready.push_back(paths);
}

void AppHost::injectSystemEvent(const SystemEvent& event) { impl_->system_events.push_back(event); }

// ====== runApp, runHeadless =============================================================================

namespace {

// Cele kladne cislo z textu; nula pri chybe.
int positiveInt(const char* text) {
    if (text == nullptr) return 0;
    const int value = std::atoi(text);
    return value > 0 ? value : 0;
}

}  // namespace

int runApp(const AppSpec& spec, const AppFactory& make, int argc, char** argv) {
    AppSpec run_spec = spec;
    int frames = 0;                                  // 0 = bezet do zavreni okna
    int screenshot_frame = 0;
    std::string screenshot;

    // Promenne prostredi (beh bez obsluhy bez zasahu do parametru).
    if (const char* path = std::getenv("ITHACA_SCREENSHOT")) screenshot = path;
    screenshot_frame = positiveInt(std::getenv("ITHACA_SCREENSHOT_FRAME"));
    frames = positiveInt(std::getenv("ITHACA_QUIT_FRAME"));
    bool frames_from_args = false;
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--hidden") {
            run_spec.hidden = true;
        } else if (arg == "--frames" && i + 1 < argc) {
            frames = positiveInt(argv[++i]);
            frames_from_args = true;
        } else if (arg == "--screenshot" && i + 1 < argc) {
            screenshot = argv[++i];
            screenshot_frame = 0;
        }
    }
    const bool unattended = frames > 0 || !screenshot.empty();
    if (!screenshot.empty()) {
        // Snimek se bere na poslednim snimku behu; bez --frames po 30. snimku (resp. podle promenne).
        if (screenshot_frame <= 0) screenshot_frame = frames > 0 ? frames : 30;
        if (frames <= 0 || (!frames_from_args && frames < screenshot_frame)) frames = screenshot_frame;
        if (screenshot_frame > frames) screenshot_frame = frames;
    }
    if (unattended) run_spec.remember_window = false;   // beh bez obsluhy nic neuklada do konfigurace

    // Log do souboru jen pri beznem behu; beh bez obsluhy pise jen na konzoli.
    if (!unattended) {
        log::AppLogOptions log_options;
        log_options.app = run_spec.app_id;
        log_options.config_dir = run_spec.config_dir;
        const Result<std::string> log_path = log::openAppLog(log_options);
        if (!log_path.ok()) std::fprintf(stderr, "%s: log file is not available: %s\n", run_spec.app_id.c_str(), errorText(log_path.error()).c_str());
    }

    Result<std::unique_ptr<AppHost>> opened = AppHost::open(run_spec, make);
    if (!opened.ok()) {
        LOG_ERROR("gui", "cannot start: %s", errorText(opened.error()).c_str());
        std::fprintf(stderr, "%s: cannot start: %s\n", run_spec.app_id.c_str(), errorText(opened.error()).c_str());
        return opened.error().code == ErrorCode::Unsupported ? 2 : 1;
    }
    std::unique_ptr<AppHost> host = opened.take();
    int frame_number = 0;
    for (;;) {
        ++frame_number;
        if (!screenshot.empty() && frame_number == screenshot_frame) host->services().requestScreenshot(screenshot);
        if (!host->frame()) break;
        if (frames > 0 && frame_number >= frames) break;
    }
    host->close();
    return 0;
}

Status runHeadless(const AppSpec& spec, const AppFactory& make, int frames) {
    if (frames < 0) return makeError(ErrorCode::InvalidArgument, "runHeadless: frames must not be negative");
    AppSpec run_spec = spec;
    run_spec.headless = true;
    run_spec.remember_window = false;
    Result<std::unique_ptr<AppHost>> opened = AppHost::open(run_spec, make);
    if (!opened.ok()) return opened.error();
    std::unique_ptr<AppHost> host = opened.take();
    for (int i = 0; i < frames; ++i) {
        if (!host->frame()) break;
    }
    host->close();
    return okStatus();
}

}  // namespace ithaca::gui
