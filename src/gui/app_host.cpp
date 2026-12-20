// @component gui
// @purpose   Okno a smycka aplikace (AppHost, runApp, runHeadless): SDL3, kontext OpenGL 3.3, ImGui, HiDPI meritko, bezpecna schranka, ochrana snimani a snimek okna.
// @depends   log, util, io, render_api, render
// @thread    gui
//
// Jedine misto vrstvy gui, ktere mluvi se SDL. Kresleni widgetu jde pres backend ImGui pro
// OpenGL 3; textury obrazku a cile mimo obrazovku pres render::IRenderer.
//
// Beh bez okna (AppSpec::headless): kontext ImGui s postavenym atlasem pisem a rucne nastavenou
// velikosti plochy, zadne SDL ani OpenGL; renderer je render::MemoryRenderer.
#include "dialog_results.h"
#include "fonts.h"
#include "imgui_ui.h"
#include "input_map.h"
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
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <string_view>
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

struct ClipboardToken {
    uint64_t h1 = 0;
    uint64_t h2 = 0;
    size_t   len = 0;

    bool operator==(const ClipboardToken& other) const noexcept {
        return h1 == other.h1 && h2 == other.h2 && len == other.len;
    }
    bool operator!=(const ClipboardToken& other) const noexcept { return !(*this == other); }
};

void secureWipeString(std::string& text) {
    volatile char* p = text.data();
    for (size_t i = 0; i < text.size(); ++i) p[i] = '\0';
    text.clear();
}

uint64_t makeClipboardSeed(const void* instance_addr) {
    const uint64_t ticks = static_cast<uint64_t>(Clock::now().time_since_epoch().count());
    const uint64_t addr = static_cast<uint64_t>(reinterpret_cast<uintptr_t>(instance_addr));
    uint64_t x = ticks ^ (addr * 0x9E3779B97F4A7C15ULL);
    x ^= x >> 30;
    x *= 0xBF58476D1CE4E5B9ULL;
    x ^= x >> 27;
    x *= 0x94D049BB133111EBULL;
    x ^= x >> 31;
    return x;
}

ClipboardToken computeClipboardToken(uint64_t seed, std::string_view text) {
    uint64_t h1 = 14695981039346656037ULL ^ seed;
    uint64_t h2 = 11400714819323198485ULL ^ (seed * 0x9E3779B97F4A7C15ULL + 0xBF58476D1CE4E5B9ULL);
    for (const unsigned char b : text) {
        h1 ^= static_cast<uint64_t>(b);
        h1 *= 1099511628211ULL;
        h2 ^= static_cast<uint64_t>(b) + 0x9E3779B97F4A7C15ULL + (h2 << 6) + (h2 >> 2);
    }
    h1 ^= h1 >> 33;
    h1 *= 0xFF51AFD7ED558CCDULL;
    h1 ^= h1 >> 33;
    h2 ^= h2 >> 30;
    h2 *= 0xBF58476D1CE4E5B9ULL;
    h2 ^= h2 >> 27;
    return {h1, h2, text.size()};
}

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

// M-40: Nativni ochrana okna proti snimani obrazovky:
//   - macOS: NSWindowSharingNone (0) / NSWindowSharingReadOnly (1) s kontrolou u zobrazeneho okna;
//   - Windows: WDA_EXCLUDEFROMCAPTURE (0x11) s fallbackem na WDA_MONITOR (0x01) pro starsi Win10,
//     vraci true VYHRADNE pokud Win32 API vratilo TRUE;
//   - Linux / X11 / Wayland: OS ochranu neposkytuje -> poctive vraci false.
bool setNativeWindowCaptureProtection(SDL_Window* window, bool enabled) {
    if (window == nullptr) return false;
#if defined(__APPLE__)
    const SDL_PropertiesID props = SDL_GetWindowProperties(window);
    const id ns_window = static_cast<id>(SDL_GetPointerProperty(props, SDL_PROP_WINDOW_COCOA_WINDOW_POINTER, nullptr));
    if (ns_window == nullptr) return false;
    const SEL set_sel = sel_registerName("setSharingType:");
    const SEL responds_sel = sel_registerName("respondsToSelector:");
    auto send_responds = reinterpret_cast<signed char (*)(id, SEL, SEL)>(objc_msgSend);
    if (!send_responds(ns_window, responds_sel, set_sel)) return false;
    auto send_set = reinterpret_cast<void (*)(id, SEL, unsigned long)>(objc_msgSend);
    send_set(ns_window, set_sel, enabled ? 0UL : 1UL);
    // U viditelneho okna ([nsWindow isVisible] == YES) navic overime skutecny stav z WindowServeru;
    // u skryteho okna (isVisible == NO) vraci AppKit getter sharingType vzdy 0 a hodnotu uplatni
    // az pri zobrazeni okna.
    const SEL vis_sel = sel_registerName("isVisible");
    const SEL get_sel = sel_registerName("sharingType");
    if (send_responds(ns_window, responds_sel, vis_sel) && send_responds(ns_window, responds_sel, get_sel)) {
        auto send_vis = reinterpret_cast<signed char (*)(id, SEL)>(objc_msgSend);
        auto send_get = reinterpret_cast<unsigned long (*)(id, SEL)>(objc_msgSend);
        if (send_vis(ns_window, vis_sel)) {
            const unsigned long actual = send_get(ns_window, get_sel);
            return enabled ? (actual == 0UL) : (actual != 0UL);
        }
    }
    return true;
#elif defined(_WIN32)
    const SDL_PropertiesID props = SDL_GetWindowProperties(window);
    HWND hwnd = static_cast<HWND>(SDL_GetPointerProperty(props, SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr));
    if (hwnd == nullptr) return false;
    constexpr DWORD kWdaNone = 0x00000000;
    constexpr DWORD kWdaMonitor = 0x00000001;
    constexpr DWORD kWdaExcludeFromCapture = 0x00000011;
    if (!enabled) {
        return SetWindowDisplayAffinity(hwnd, kWdaNone) != FALSE;
    }
    if (SetWindowDisplayAffinity(hwnd, kWdaExcludeFromCapture) != FALSE) {
        return true;
    }
    return SetWindowDisplayAffinity(hwnd, kWdaMonitor) != FALSE;
#else
    (void)enabled;
    return false;
#endif
}

// M-42: Atomicky zapise citlivy text do systemove schranky V JEDINE transakci spolu s priznaky
// proti archivaci v historii schranky, clipboard monitorech a cloudove synchronizaci, aby zadny
// spravce schranky nevidel neoznacene okno mezi dvema otevrenimi schranky.
void setNativeSensitiveClipboard(SDL_Window* window, const std::string& text) {
#if defined(__APPLE__)
    (void)window;
    const Class pb_class = objc_getClass("NSPasteboard");
    const Class str_class = objc_getClass("NSString");
    const Class data_class = objc_getClass("NSData");
    const Class arr_class = objc_getClass("NSArray");
    if (pb_class == nullptr || str_class == nullptr || data_class == nullptr || arr_class == nullptr) {
        SDL_SetClipboardText(text.c_str());
        return;
    }
    auto send_id = reinterpret_cast<id (*)(id, SEL)>(objc_msgSend);
    auto send_str = reinterpret_cast<id (*)(id, SEL, const char*)>(objc_msgSend);
    auto send_arr = reinterpret_cast<id (*)(id, SEL, const id*, unsigned long)>(objc_msgSend);
    auto send_declare = reinterpret_cast<long (*)(id, SEL, id, id)>(objc_msgSend);
    auto send_set_obj = reinterpret_cast<signed char (*)(id, SEL, id, id)>(objc_msgSend);

    const id pb = send_id(reinterpret_cast<id>(pb_class), sel_registerName("generalPasteboard"));
    const id empty_data = send_id(reinterpret_cast<id>(data_class), sel_registerName("data"));
    if (pb == nullptr || empty_data == nullptr) {
        SDL_SetClipboardText(text.c_str());
        return;
    }
    const SEL str_sel = sel_registerName("stringWithUTF8String:");
    const id ns_text = send_str(reinterpret_cast<id>(str_class), str_sel, text.c_str());
    const id t_utf8 = send_str(reinterpret_cast<id>(str_class), str_sel, "public.utf8-plain-text");
    const id t_concealed = send_str(reinterpret_cast<id>(str_class), str_sel, "org.nspasteboard.ConcealedType");
    const id t_transient = send_str(reinterpret_cast<id>(str_class), str_sel, "org.nspasteboard.TransientType");
    const id t_autogen = send_str(reinterpret_cast<id>(str_class), str_sel, "org.nspasteboard.AutoGeneratedType");
    if (ns_text == nullptr || t_utf8 == nullptr || t_concealed == nullptr || t_transient == nullptr || t_autogen == nullptr) {
        SDL_SetClipboardText(text.c_str());
        return;
    }
    const id types_raw[4] = {t_concealed, t_transient, t_autogen, t_utf8};
    const id types_arr = send_arr(reinterpret_cast<id>(arr_class), sel_registerName("arrayWithObjects:count:"), types_raw, 4UL);
    if (types_arr == nullptr) {
        SDL_SetClipboardText(text.c_str());
        return;
    }
    // declareTypes:owner: v jedinem kroku smaze predchozi obsah a deklaruje vsechny 4 typy na
    // nove polozce; data ochrannych typu nastavime jeste pred samotnym textem.
    (void)send_declare(pb, sel_registerName("declareTypes:owner:"), types_arr, nullptr);
    const SEL set_data_sel = sel_registerName("setData:forType:");
    (void)send_set_obj(pb, set_data_sel, empty_data, t_concealed);
    (void)send_set_obj(pb, set_data_sel, empty_data, t_transient);
    (void)send_set_obj(pb, set_data_sel, empty_data, t_autogen);
    (void)send_set_obj(pb, sel_registerName("setString:forType:"), ns_text, t_utf8);
#elif defined(_WIN32)
    HWND hwnd = nullptr;
    if (window != nullptr) {
        const SDL_PropertiesID props = SDL_GetWindowProperties(window);
        hwnd = static_cast<HWND>(SDL_GetPointerProperty(props, SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr));
    }
    const int wide_len = text.empty() ? 0 : MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0);
    std::wstring wide(static_cast<size_t>(std::max(0, wide_len)), L'\0');
    if (wide_len > 0) {
        MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), wide.data(), wide_len);
    }

    const BOOL opened = (hwnd != nullptr && OpenClipboard(hwnd) != FALSE) || (OpenClipboard(nullptr) != FALSE);
    if (opened != FALSE) {
        EmptyClipboard();
        auto set_dword_format = [](const wchar_t* format_name, DWORD value) {
            const UINT fmt = RegisterClipboardFormatW(format_name);
            if (fmt == 0) return;
            HGLOBAL mem = GlobalAlloc(GMEM_MOVEABLE, sizeof(DWORD));
            if (mem == nullptr) return;
            void* locked = GlobalLock(mem);
            if (locked == nullptr) {
                GlobalFree(mem);
                return;
            }
            std::memcpy(locked, &value, sizeof(DWORD));
            GlobalUnlock(mem);
            if (SetClipboardData(fmt, mem) == nullptr) {
                GlobalFree(mem);
            }
        };
        // Vsechny 3 ochranne formaty i CF_UNICODETEXT se nastavi pred jedinym CloseClipboard()
        // (teprve CloseClipboard() odesle WM_CLIPBOARDUPDATE posluchacum v systemu).
        set_dword_format(L"ExcludeClipboardContentFromMonitorProcessing", 0u);
        set_dword_format(L"CanIncludeInClipboardHistory", 0u);
        set_dword_format(L"CanUploadToCloudClipboard", 0u);

        const size_t bytes = (wide.size() + 1u) * sizeof(wchar_t);
        HGLOBAL text_mem = GlobalAlloc(GMEM_MOVEABLE, bytes);
        if (text_mem != nullptr) {
            void* locked = GlobalLock(text_mem);
            if (locked != nullptr) {
                if (!wide.empty()) std::memcpy(locked, wide.data(), wide.size() * sizeof(wchar_t));
                static_cast<wchar_t*>(locked)[wide.size()] = L'\0';
                GlobalUnlock(text_mem);
                if (SetClipboardData(CF_UNICODETEXT, text_mem) == nullptr) {
                    GlobalFree(text_mem);
                }
            } else {
                GlobalFree(text_mem);
            }
        }
        CloseClipboard();
    }
    if (!wide.empty()) {
        SecureZeroMemory(wide.data(), wide.size() * sizeof(wchar_t));
    }
#else
    (void)window;
    SDL_SetClipboardText(text.c_str());
#endif
}

void clearNativeClipboard(SDL_Window* window) {
#if defined(_WIN32)
    HWND hwnd = nullptr;
    if (window != nullptr) {
        const SDL_PropertiesID props = SDL_GetWindowProperties(window);
        hwnd = static_cast<HWND>(SDL_GetPointerProperty(props, SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr));
    }
    if ((hwnd != nullptr && OpenClipboard(hwnd) != FALSE) || (OpenClipboard(nullptr) != FALSE)) {
        EmptyClipboard();
        CloseClipboard();
        return;
    }
#else
    (void)window;
#endif
    SDL_SetClipboardText("");
}

}  // namespace

struct AppHost::Impl final : AppServices {
    AppSpec spec;
    bool    windowed = false;                    // true = SDL okno a OpenGL; false = beh bez okna
    bool    sdl_ready = false;
    bool    imgui_ready = false;
    bool    backends_ready = false;
    bool    closed = false;
    SDL_Window*   window = nullptr;
    SDL_GLContext gl_context = nullptr;
    float   pixel_scale = 1.f;
    float   display_scale = 1.f;
    float   content_ui_scale = 1.f;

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
    uint64_t          clipboard_token_seed = makeClipboardSeed(this);
    bool              sensitive_clipboard_pending = false;
    ClipboardToken    sensitive_clipboard_token{};
    Clock::time_point sensitive_clipboard_deadline{};
    double            sensitive_clipboard_gui_deadline = 0.0;
    bool              screen_capture_protected_requested = false;
    bool              screen_capture_protected_active = false;

    void clearClipboardNow() {
        if (windowed) {
            if (sdl_ready) clearNativeClipboard(window);
        } else {
            secureWipeString(headless_clipboard);
        }
    }

    void clearSensitiveClipboardIfArmed() {
        if (!sensitive_clipboard_pending) return;
        const ClipboardToken expected = sensitive_clipboard_token;
        sensitive_clipboard_pending = false;
        sensitive_clipboard_token = {};
        if (expected.len == 0) return;
        std::string current = clipboardText();
        const bool matches = (computeClipboardToken(clipboard_token_seed, current) == expected);
        secureWipeString(current);
        if (matches) {
            clearClipboardNow();
        }
    }

    void refreshWindowScales(bool update_ui_scale) {
        if (window == nullptr) return;
        pixel_scale = SDL_GetWindowPixelDensity(window);
        if (pixel_scale <= 0.f) pixel_scale = 1.f;
        display_scale = SDL_GetWindowDisplayScale(window);
        if (display_scale <= 0.f) display_scale = pixel_scale;
        const float target_ui_scale = spec.hidden ? 1.f : computeDisplayUiScale(pixel_scale, display_scale);
        if (update_ui_scale && std::abs(target_ui_scale - content_ui_scale) > 0.01f) {
            content_ui_scale = target_ui_scale;
            setUiScale(content_ui_scale);
        } else if (!update_ui_scale) {
            content_ui_scale = target_ui_scale;
        }
    }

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
            if (text.empty()) clearNativeClipboard(window);
            else SDL_SetClipboardText(text.c_str());
        } else {
            secureWipeString(headless_clipboard);
            headless_clipboard = text;
        }
        if (sensitive_clipboard_pending && computeClipboardToken(clipboard_token_seed, text) != sensitive_clipboard_token) {
            sensitive_clipboard_pending = false;
            sensitive_clipboard_token = {};
        }
    }
    std::string clipboardText() const override {
        if (!windowed) return headless_clipboard;
        if (!sdl_ready) return {};
        char* raw = SDL_GetClipboardText();
        if (raw == nullptr) return {};
        std::string out(raw);
        volatile char* p = raw;
        for (size_t i = 0; i < out.size(); ++i) p[i] = '\0';
        SDL_free(raw);
        return out;
    }
    void setSensitiveClipboardText(const std::string& text, uint32_t clear_after_ms) override {
        if (text.empty()) {
            sensitive_clipboard_pending = false;
            sensitive_clipboard_token = {};
            clearClipboardNow();
            return;
        }
        if (windowed) {
            setNativeSensitiveClipboard(window, text);
        } else {
            secureWipeString(headless_clipboard);
            headless_clipboard = text;
        }
        sensitive_clipboard_token = computeClipboardToken(clipboard_token_seed, text);
        sensitive_clipboard_pending = true;
        sensitive_clipboard_deadline = Clock::now() + std::chrono::milliseconds(clear_after_ms);
        const double now_gui = imgui_ready ? ImGui::GetTime() : 0.0;
        sensitive_clipboard_gui_deadline = now_gui + static_cast<double>(clear_after_ms) / 1000.0;
    }
    bool setScreenCaptureProtected(bool enabled) override {
        screen_capture_protected_requested = enabled;
        if (!windowed || window == nullptr) {
            screen_capture_protected_active = false;
            return false;
        }
        if (enabled) {
            const bool applied = setNativeWindowCaptureProtection(window, true);
            screen_capture_protected_active = applied;
            return applied;
        }
        const bool cleared = setNativeWindowCaptureProtection(window, false);
        if (cleared) {
            screen_capture_protected_active = false;
            return true;
        }
#if defined(_WIN32)
        const SDL_PropertiesID props = SDL_GetWindowProperties(window);
        HWND hwnd = static_cast<HWND>(SDL_GetPointerProperty(props, SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr));
        DWORD affinity = 0;
        if (hwnd != nullptr && GetWindowDisplayAffinity(hwnd, &affinity) != FALSE) {
            screen_capture_protected_active = (affinity != 0);
        } else {
            screen_capture_protected_active = false;
        }
#else
        screen_capture_protected_active = false;
#endif
        return false;
    }
    bool isScreenCaptureProtected() const override {
        return screen_capture_protected_active;
    }
    view::Dialogs& dialogs() override { return system_dialogs; }
    Images& images() override { return *image_store; }
    void defer(std::function<void()> fn) override {
        if (fn) deferred.push_back(std::move(fn));
    }
    void requestScreenshot(const std::string& path) override {
#if defined(ITHACA_DISABLE_TEST_CAPTURE)
        (void)path;
        LOG_WARN("gui", "requestScreenshot ignored: test capture is disabled in this build");
#else
        screenshot_path = path;
#endif
    }
    view::Vec windowSize() const override {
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
        refreshWindowScales(true);
    }

    // ---- stavba a uklid ------------------------------------------------------------------------------
    Status openWindow();
    Status openHeadless();
    void   loadWindowState(WindowState& state);
    void   saveWindowState();
    void   pollEvents();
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
    const bool has_saved_size = (state.width >= spec.min_width && state.height >= spec.min_height);
    int width = has_saved_size ? state.width : spec.width;
    int height = has_saved_size ? state.height : spec.height;

    // Okno vznika skryte a ukaze se az na spravnem miste (jinak by probliklo jinde).
    SDL_WindowFlags flags = SDL_WINDOW_OPENGL | SDL_WINDOW_HIDDEN | SDL_WINDOW_HIGH_PIXEL_DENSITY;
    if (spec.resizable) flags |= SDL_WINDOW_RESIZABLE;
    window = SDL_CreateWindow(spec.title.c_str(), width, height, flags);
    if (window == nullptr) return makeError(ErrorCode::Unsupported, std::string("SDL_CreateWindow: ") + SDL_GetError());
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

    // M-43: Zjistime jak hustotu pixelu (macOS Retina = 2, Win32/X11 = 1), tak meritko displeje
    // (SDL_GetWindowDisplayScale = 1.5..2.0 na HiDPI Windows/Linux). Kdyz jsou souradnice okna ve
    // fyzickych pixelech (content_ui_scale > 1), zvetsime i vychozi rozmer viditelneho okna.
    refreshWindowScales(false);
    if (spec.min_width > 0 && spec.min_height > 0) {
        const int min_w = static_cast<int>(std::lround(static_cast<float>(spec.min_width) * content_ui_scale));
        const int min_h = static_cast<int>(std::lround(static_cast<float>(spec.min_height) * content_ui_scale));
        SDL_SetWindowMinimumSize(window, min_w, min_h);
    }
    if (!spec.hidden && !has_saved_size && content_ui_scale > 1.01f) {
        width = static_cast<int>(std::lround(static_cast<float>(width) * content_ui_scale));
        height = static_cast<int>(std::lround(static_cast<float>(height) * content_ui_scale));
        SDL_SetWindowSize(window, width, height);
    }
    if (spec.fullscreen && !spec.hidden) {
        SDL_SetWindowFullscreen(window, true);
        refreshWindowScales(false);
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
    ImGui::CreateContext();
    imgui_ready = true;
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;                        // rozvrzeni ImGui se neuklada (jedno korenove okno)
    io.LogFilename = nullptr;
    const float font_raster_scale = computeFontRasterScale(pixel_scale, spec.hidden ? pixel_scale : display_scale);
    loadFonts(font_raster_scale);
    if (!ImGui_ImplSDL3_InitForOpenGL(window, gl_context)) return makeError(ErrorCode::Device, "ImGui SDL3 backend failed to start");
    if (!ImGui_ImplOpenGL3_Init("#version 330 core")) {
        ImGui_ImplSDL3_Shutdown();
        return makeError(ErrorCode::Device, "ImGui OpenGL3 backend failed to start");
    }
    backends_ready = true;
    system_dialogs.setWindow(window);
    if (!spec.hidden) SDL_ShowWindow(window);
    LOG_INFO("gui", "window %dx%d points, pixel scale %.2f, display scale %.2f, ui scale %.2f, video driver %s%s",
             width, height, static_cast<double>(pixel_scale), static_cast<double>(display_scale),
             static_cast<double>(content_ui_scale), SDL_GetCurrentVideoDriver(), spec.hidden ? ", hidden" : "");
    return okStatus();
}

Status AppHost::Impl::openHeadless() {
    renderer_owned = std::make_unique<render::MemoryRenderer>();
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    imgui_ready = true;
    ImGuiIO& io = ImGui::GetIO();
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
            case SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED:
            case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
                if (window != nullptr && event.window.windowID == SDL_GetWindowID(window)) {
                    refreshWindowScales(true);
                }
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
            default:
                break;
        }
    }
}

Result<io::Image> AppHost::Impl::capture() {
#if defined(ITHACA_DISABLE_TEST_CAPTURE)
    return makeError(ErrorCode::Unsupported, "captureFrame: test capture is disabled in this build");
#else
    if (!windowed) return makeError(ErrorCode::Unsupported, "captureFrame: no window (headless run)");
    if (screen_capture_protected_active) {
        return makeError(ErrorCode::Unsupported, "captureFrame: window has screen capture protection enabled");
    }
    if (!has_draw_data) return makeError(ErrorCode::InvalidArgument, "captureFrame: no frame has been drawn yet");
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
#endif
}

render::RendererStats AppHost::Impl::close() {
    if (closed) return final_stats;
    closed = true;
    if (app) app->onShutdown();
    // M-42: Pokud je pri ukonceni okna stale aktivni citliva polozka schranky zapsana touto
    // instanci AppHost, okamzite ji pred zavrenim SDL vymazeme.
    clearSensitiveClipboardIfArmed();
    if (windowed) saveWindowState();
    app.reset();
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
    if (imgui_ready) {
        ImGui::DestroyContext();
        imgui_ready = false;
    }
    renderer_owned.reset();                          // pred zanikem kontextu grafiky
    if (gl_context) SDL_GL_DestroyContext(gl_context);
    gl_context = nullptr;
    if (window) SDL_DestroyWindow(window);
    window = nullptr;
    if (sdl_ready) SDL_Quit();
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
    impl.windowed = !spec.headless;
    const Status opened = impl.windowed ? impl.openWindow() : impl.openHeadless();
    if (!opened.ok()) return opened;                 // destruktor hostitele uklidi, co uz vzniklo

    // Motiv a meritko jsou globalni: kazde okno zacina od meritka daneho displejem (1.0 na macOS
    // Retina a headless, 1.5..2.0 na HiDPI Windows/X11).
    setUiScale(impl.windowed ? impl.content_ui_scale : 1.f);
    setTheme(spec.theme);
    impl.pacing.swap_interval = spec.swap_interval;
    impl.image_store = std::make_unique<ImageStore>(*impl.renderer_owned);
    impl.shared.images = impl.image_store.get();
    impl.shared.renderer = impl.renderer_owned.get();
    impl.ui = std::make_unique<ImGuiUi>(impl.shared);
    impl.app = make(impl);
    if (!impl.app) return makeError(ErrorCode::Internal, "application factory returned nullptr");
    return host;
}

bool AppHost::frame() {
    Impl& impl = *impl_;
    if (impl.closed || impl.quit) return false;
    const Clock::time_point frame_start = Clock::now();

    // 1. Udalosti okna a zadost o zavreni.
    if (impl.windowed) impl.pollEvents();
    if (impl.close_requested) {
        impl.close_requested = false;
        if (impl.app->allowClose()) impl.quit = true;
    }
    for (std::vector<std::string>& paths : impl.drops_ready) impl.app->onDrop(paths);
    impl.drops_ready.clear();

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
            impl.clearSensitiveClipboardIfArmed();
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
#if !defined(ITHACA_DISABLE_TEST_CAPTURE)
    if (!impl.screenshot_path.empty()) {
        Result<io::Image> image = impl.capture();
        const Status saved = image.ok() ? io::savePng(io::nativeVfs(), impl.screenshot_path, image.value()) : image.error();
        if (saved.ok()) LOG_INFO("gui", "screenshot saved: %s", impl.screenshot_path.c_str());
        else LOG_ERROR("gui", "screenshot failed (%s): %s", impl.screenshot_path.c_str(), errorText(saved).c_str());
        impl.screenshot_path.clear();
    }
#else
    impl.screenshot_path.clear();
#endif
    impl.frame_info.cpu_ms = millisecondsSince(frame_start);
    if (impl.windowed) {
        const Clock::time_point present_start = Clock::now();
        SDL_GL_SwapWindow(impl.window);
        impl.frame_info.present_ms = millisecondsSince(present_start);
    }

    // Strop snimku za sekundu: zbytek casu snimku se prospi (jen tempo kresleni, ne cekani na vypocet).
    if (impl.pacing.max_fps > 0.f) {
        const float budget_ms = 1000.f / impl.pacing.max_fps;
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

void AppHost::injectMouseMove(view::Vec pos) { ImGui::GetIO().AddMousePosEvent(pos.x, pos.y); }
void AppHost::injectMouseButton(int button, bool down) {
    if (button >= 0 && button < 3) ImGui::GetIO().AddMouseButtonEvent(button, down);
}
void AppHost::injectMouseWheel(float delta) { ImGui::GetIO().AddMouseWheelEvent(0.f, delta); }
void AppHost::injectKey(view::Key key, bool down) {
    const ImGuiKey imgui_key = toImGuiKey(key);
    if (imgui_key != ImGuiKey_None) ImGui::GetIO().AddKeyEvent(imgui_key, down);
}
void AppHost::injectModifiers(uint8_t mods) {
    sendModsToImGui(ImGui::GetIO(), mods);
}
void AppHost::injectText(const std::string& utf8) { ImGui::GetIO().AddInputCharactersUTF8(utf8.c_str()); }
void AppHost::injectCloseRequest() { impl_->close_requested = true; }
void AppHost::injectDrop(const std::vector<std::string>& paths) {
    if (!paths.empty()) impl_->drops_ready.push_back(paths);
}

// ====== runApp, runHeadless =============================================================================

#if !defined(ITHACA_DISABLE_TEST_CAPTURE)
namespace {

// Cele kladne cislo z textu; nula pri chybe.
int positiveInt(const char* text) {
    if (text == nullptr) return 0;
    const int value = std::atoi(text);
    return value > 0 ? value : 0;
}

}  // namespace
#endif

int runApp(const AppSpec& spec, const AppFactory& make, int argc, char** argv) {
    AppSpec run_spec = spec;
    int frames = 0;                                  // 0 = bezet do zavreni okna
    int screenshot_frame = 0;
    std::string screenshot;

#if !defined(ITHACA_DISABLE_TEST_CAPTURE)
    const bool allow_hooks = spec.allow_test_capture_hooks;
#else
    const bool allow_hooks = false;
#endif

    if (!allow_hooks) {
        // H-11: V produkcnim / vychozim rezimu (allow_test_capture_hooks == false nebo
        // ITHACA_DISABLE_TEST_CAPTURE) se testovaci parametry --screenshot, --frames a --hidden
        // odmitnou s chybou a promenne prostredi ITHACA_SCREENSHOT* / ITHACA_QUIT_FRAME se
        // vubec nectou.
        for (int i = 1; i < argc; ++i) {
            if (argv == nullptr || argv[i] == nullptr) continue;
            const std::string arg = argv[i];
            if (arg == "--screenshot" || arg.rfind("--screenshot=", 0) == 0 ||
                arg == "--frames" || arg.rfind("--frames=", 0) == 0 ||
                arg == "--hidden") {
                LOG_ERROR("gui", "test capture/headless flag '%s' is disabled", arg.c_str());
                std::fprintf(stderr, "%s: option '%s' is disabled\n", run_spec.app_id.c_str(), arg.c_str());
                return 1;
            }
        }
    }
#if !defined(ITHACA_DISABLE_TEST_CAPTURE)
    else {
        // Promenne prostredi (beh bez obsluhy v testech s explicitnim allow_test_capture_hooks = true).
        if (const char* path = std::getenv("ITHACA_SCREENSHOT")) screenshot = path;
        screenshot_frame = positiveInt(std::getenv("ITHACA_SCREENSHOT_FRAME"));
        frames = positiveInt(std::getenv("ITHACA_QUIT_FRAME"));
        bool frames_from_args = false;
        for (int i = 1; i < argc; ++i) {
            if (argv == nullptr || argv[i] == nullptr) continue;
            const std::string arg = argv[i];
            if (arg == "--hidden") {
                run_spec.hidden = true;
            } else if (arg == "--frames") {
                if (i + 1 >= argc || argv[i + 1] == nullptr) return 1;
                frames = positiveInt(argv[++i]);
                frames_from_args = true;
            } else if (arg == "--screenshot") {
                if (i + 1 >= argc || argv[i + 1] == nullptr || argv[i + 1][0] == '\0') return 1;
                screenshot = argv[++i];
                screenshot_frame = 0;
            }
        }
        if (!screenshot.empty()) {
            // Snimek se bere na poslednim snimku behu; bez --frames po 30. snimku (resp. podle promenne).
            if (screenshot_frame <= 0) screenshot_frame = frames > 0 ? frames : 30;
            if (frames <= 0 || (!frames_from_args && frames < screenshot_frame)) frames = screenshot_frame;
            if (screenshot_frame > frames) screenshot_frame = frames;
        }
    }
#endif

    const bool unattended = frames > 0 || !screenshot.empty();
    if (unattended) run_spec.remember_window = false;   // beh bez obsluhy nic neuklada do konfigurace

    // Log do souboru jen pri beznem behu; beh bez obsluhy pise jen na konzoli.
    if (!unattended && !run_spec.headless) {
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
