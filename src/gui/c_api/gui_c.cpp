// @component gui_c
// @purpose   Implementace plocheho C11 ABI libithaca_gui nad ithaca::gui a ithaca::view.
// @depends   core, log, gui, io, view
// @thread    gui
#include <ithaca/gui/gui_c.h>

#include <ithaca/core/result.h>
#include <ithaca/gui/app.h>
#include <ithaca/gui/theme.h>
#include <ithaca/io/image.h>
#include <ithaca/io/native_vfs.h>
#include <ithaca/log/log.h>
#include <ithaca/view/qr_code.h>
#include <ithaca/view/qr_decode.h>
#include <ithaca/view/widgets_ext.h>

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace {

using namespace ithaca;

thread_local std::string g_last_error;

int32_t clearError() {
    g_last_error.clear();
    return ITHACA_GUI_OK;
}

int32_t fail(int32_t code, std::string message) {
    g_last_error = std::move(message);
    return code;
}

int32_t failStatus(const Status& status) {
    if (status.ok()) return clearError();
    g_last_error = status.message.empty() ? errorCodeName(status.code) : status.message;
    return static_cast<int32_t>(status.code);
}

int32_t fillBuffer(const void* bytes, size_t size, ithaca_gui_buffer* out) {
    if (out == nullptr) return fail(ITHACA_GUI_INVALID_ARGUMENT, "output buffer pointer is null");
    out->data = nullptr;
    out->size = 0;
    if (size == 0) return clearError();
    auto* allocated = static_cast<uint8_t*>(std::malloc(size));
    if (allocated == nullptr) return fail(ITHACA_GUI_INTERNAL, "out of memory allocating buffer");
    std::memcpy(allocated, bytes, size);
    out->data = allocated;
    out->size = size;
    return clearError();
}

int32_t fillStringBuffer(std::string_view text, ithaca_gui_buffer* out) {
    return fillBuffer(text.data(), text.size(), out);
}

std::string lowerAscii(std::string_view input) {
    std::string out(input);
    for (char& ch : out) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    return out;
}

std::optional<gui::ThemeId> resolveThemeKey(const char* raw_key) {
    if (raw_key == nullptr || raw_key[0] == '\0') return std::nullopt;
    const std::string wanted = lowerAscii(raw_key);
    for (int i = 0; i < gui::kThemeCount; ++i) {
        const auto id = static_cast<gui::ThemeId>(i);
        if (wanted == gui::themeKey(id)) return id;
    }
    return std::nullopt;
}

Result<gui::AppSpec> buildSpec(const ithaca_gui_app_config* cfg) {
    gui::AppSpec spec;
    spec.app_id = "ithaca-app";
    spec.title = "Ithaca";
    spec.width = 1100;
    spec.height = 720;
    spec.min_width = 320;
    spec.min_height = 240;
    spec.resizable = true;
    spec.hidden = false;
    spec.headless = false;
    spec.remember_window = true;
    spec.theme = gui::ThemeId::TerracottaDark;

    if (cfg != nullptr) {
        if (cfg->app_id != nullptr && cfg->app_id[0] != '\0') spec.app_id = cfg->app_id;
        if (cfg->title != nullptr) spec.title = cfg->title;
        if (cfg->width > 0) spec.width = cfg->width;
        if (cfg->height > 0) spec.height = cfg->height;
        if (cfg->min_width > 0) spec.min_width = std::min(cfg->min_width, spec.width);
        else spec.min_width = std::min(320, spec.width);
        if (cfg->min_height > 0) spec.min_height = std::min(cfg->min_height, spec.height);
        else spec.min_height = std::min(240, spec.height);
        spec.resizable = cfg->resizable != 0;
        spec.hidden = cfg->hidden != 0;
        spec.headless = cfg->headless != 0;
        spec.remember_window = cfg->remember_window != 0;
        if (cfg->config_dir != nullptr && cfg->config_dir[0] != '\0') spec.config_dir = cfg->config_dir;
        if (cfg->theme != nullptr && cfg->theme[0] != '\0') {
            const std::optional<gui::ThemeId> parsed = resolveThemeKey(cfg->theme);
            if (!parsed.has_value()) {
                return makeError(ErrorCode::InvalidArgument, std::string("unknown theme key: ") + cfg->theme);
            }
            spec.theme = *parsed;
        }
    }
    if (spec.headless || spec.hidden) {
        if (cfg == nullptr || cfg->remember_window == 0) spec.remember_window = false;
    }
    return spec;
}

std::optional<view::Key> parseKeyName(std::string_view raw) {
    const std::string name = lowerAscii(raw);
    if (name == "enter" || name == "return") return view::Key::Enter;
    if (name == "escape" || name == "esc") return view::Key::Escape;
    if (name == "tab") return view::Key::Tab;
    if (name == "space") return view::Key::Space;
    if (name == "backspace") return view::Key::Backspace;
    if (name == "delete" || name == "del") return view::Key::Delete;
    if (name == "insert") return view::Key::Insert;
    if (name == "left") return view::Key::Left;
    if (name == "right") return view::Key::Right;
    if (name == "up") return view::Key::Up;
    if (name == "down") return view::Key::Down;
    if (name == "home") return view::Key::Home;
    if (name == "end") return view::Key::End;
    if (name == "pageup" || name == "page_up") return view::Key::PageUp;
    if (name == "pagedown" || name == "page_down") return view::Key::PageDown;
    if (name.size() == 1) {
        const char c = name[0];
        if (c >= 'a' && c <= 'z') {
            return static_cast<view::Key>(static_cast<int>(view::Key::A) + (c - 'a'));
        }
        if (c >= '0' && c <= '9') {
            return static_cast<view::Key>(static_cast<int>(view::Key::Num0) + (c - '0'));
        }
    }
    if (name.size() >= 2 && name[0] == 'f') {
        const int fn = std::atoi(name.c_str() + 1);
        if (fn >= 1 && fn <= 12) {
            return static_cast<view::Key>(static_cast<int>(view::Key::F1) + (fn - 1));
        }
    }
    return std::nullopt;
}

struct ContainerLevel {
    bool  is_row = false;
    bool  has_items = false;
    float gap = -1.f;
};

}  // namespace

struct ithaca_gui_ui {
    ithaca::view::Ui*          ui = nullptr;
    ithaca::gui::AppServices*  services = nullptr;
    std::vector<ContainerLevel> containers;

    void beforeWidget() {
        if (!containers.empty() && containers.back().is_row) {
            if (containers.back().has_items) {
                ui->sameLine(containers.back().gap);
            }
            containers.back().has_items = true;
        }
    }
};

namespace {

class CCallbackApp final : public view::IApp {
public:
    CCallbackApp(gui::AppServices& services,
                 ithaca_gui_draw_fn draw_fn,
                 ithaca_gui_frame_fn on_frame_begin_fn,
                 void* user_data)
        : services_(services),
          draw_fn_(draw_fn),
          on_frame_begin_fn_(on_frame_begin_fn),
          user_data_(user_data) {}

    void onFrameBegin(const view::FrameInfo&) override {
        if (on_frame_begin_fn_ != nullptr) {
            on_frame_begin_fn_(user_data_);
        }
    }

    void draw(view::Ui& ui) override {
        if (draw_fn_ == nullptr) return;
        ithaca_gui_ui wrapper;
        wrapper.ui = &ui;
        wrapper.services = &services_;
        draw_fn_(user_data_, &wrapper);
        // Pojistka proti neuzavrenym skupinam radku z uzivatelskeho callbacku.
        while (!wrapper.containers.empty()) {
            if (wrapper.containers.back().is_row) ui.endGroup();
            wrapper.containers.pop_back();
        }
    }

private:
    gui::AppServices&   services_;
    ithaca_gui_draw_fn  draw_fn_ = nullptr;
    ithaca_gui_frame_fn on_frame_begin_fn_ = nullptr;
    void*               user_data_ = nullptr;
};

}  // namespace

struct ithaca_gui_host {
    std::unique_ptr<ithaca::gui::AppHost> inner;
    // Systemove udalosti pro ithaca_gui_host_next_system_event (nejvys ITHACA_GUI_SYSTEM_EVENT_QUEUE_MAX).
    std::deque<ithaca::gui::SystemEvent> system_events;
};

extern "C" {

// ---- Obecne a diagnostika -------------------------------------------------------------------------

uint32_t ithaca_gui_api_version(void) {
    return ITHACA_GUI_API_VERSION;
}

void ithaca_gui_buffer_free(ithaca_gui_buffer* buffer) {
    if (buffer == nullptr) return;
    if (buffer->data != nullptr) {
        volatile uint8_t* p = buffer->data;
        for (size_t i = 0; i < buffer->size; ++i) p[i] = 0;
        std::free(buffer->data);
    }
    buffer->data = nullptr;
    buffer->size = 0;
}

int32_t ithaca_gui_last_error(ithaca_gui_buffer* out_text) {
    if (out_text == nullptr) return ITHACA_GUI_INVALID_ARGUMENT;
    out_text->data = nullptr;
    out_text->size = 0;
    if (g_last_error.empty()) return ITHACA_GUI_OK;
    auto* copy = static_cast<uint8_t*>(std::malloc(g_last_error.size()));
    if (copy == nullptr) return ITHACA_GUI_INTERNAL;
    std::memcpy(copy, g_last_error.data(), g_last_error.size());
    out_text->data = copy;
    out_text->size = g_last_error.size();
    return ITHACA_GUI_OK;
}

const char* ithaca_gui_error_name(int32_t code) {
    if (code < 0 || code > static_cast<int32_t>(ErrorCode::VerificationFailed)) return "Unknown";
    return errorCodeName(static_cast<ErrorCode>(code));
}

// ---- Motivy a meritko rozhrani --------------------------------------------------------------------

int32_t ithaca_gui_set_theme(const char* theme_key) {
    const std::optional<gui::ThemeId> id = resolveThemeKey(theme_key);
    if (!id.has_value()) {
        return fail(ITHACA_GUI_INVALID_ARGUMENT,
                    std::string("ithaca_gui_set_theme: unknown theme key '") + (theme_key ? theme_key : "") + "'");
    }
    gui::setTheme(*id);
    return clearError();
}

const char* ithaca_gui_current_theme(void) {
    return gui::themeKey(gui::currentTheme());
}

int32_t ithaca_gui_is_dark_theme(void) {
    return gui::isDarkTheme() ? 1 : 0;
}

int32_t ithaca_gui_theme_count(void) {
    return gui::kThemeCount;
}

const char* ithaca_gui_theme_key_at(int32_t index) {
    if (index < 0 || index >= gui::kThemeCount) return "";
    return gui::themeKey(static_cast<gui::ThemeId>(index));
}

const char* ithaca_gui_theme_label_at(int32_t index) {
    if (index < 0 || index >= gui::kThemeCount) return "";
    return gui::themeLabel(static_cast<gui::ThemeId>(index));
}

void ithaca_gui_set_ui_scale(float scale) {
    gui::setUiScale(scale);
}

float ithaca_gui_ui_scale(void) {
    return gui::uiScale();
}

// ---- Spusteni okna a AppHost ----------------------------------------------------------------------

void ithaca_gui_app_config_init(ithaca_gui_app_config* out_config) {
    if (out_config == nullptr) return;
    out_config->app_id = "ithaca-app";
    out_config->title = "Ithaca";
    out_config->width = 1100;
    out_config->height = 720;
    out_config->min_width = 640;
    out_config->min_height = 420;
    out_config->resizable = 1;
    out_config->hidden = 0;
    out_config->headless = 0;
    out_config->remember_window = 1;
    out_config->config_dir = nullptr;
    out_config->theme = "terracotta_dark";
}

int32_t ithaca_gui_host_open(const ithaca_gui_app_config* config,
                             ithaca_gui_draw_fn draw_fn,
                             ithaca_gui_frame_fn on_frame_begin_fn,
                             void* user_data,
                             ithaca_gui_host** out_host) {
    if (out_host == nullptr) return fail(ITHACA_GUI_INVALID_ARGUMENT, "out_host is null");
    *out_host = nullptr;
    if (draw_fn == nullptr) return fail(ITHACA_GUI_INVALID_ARGUMENT, "draw_fn is null");

    Result<gui::AppSpec> spec = buildSpec(config);
    if (!spec.ok()) return failStatus(spec.error());

    Result<std::unique_ptr<gui::AppHost>> opened = gui::AppHost::open(
        spec.value(), [draw_fn, on_frame_begin_fn, user_data](gui::AppServices& services) {
            return std::make_unique<CCallbackApp>(services, draw_fn, on_frame_begin_fn, user_data);
        });
    if (!opened.ok()) return failStatus(opened.error());

    auto* wrapper = new (std::nothrow) ithaca_gui_host();
    if (wrapper == nullptr) return fail(ITHACA_GUI_INTERNAL, "out of memory allocating host");
    wrapper->inner = opened.take();
    wrapper->inner->services().setSystemEventHandler([wrapper](const gui::SystemEvent& event) {
        if (wrapper->system_events.size() >= ITHACA_GUI_SYSTEM_EVENT_QUEUE_MAX) {
            LOG_WARN("gui", "C API system event queue full, oldest event dropped");
            wrapper->system_events.pop_front();
        }
        wrapper->system_events.push_back(event);
    });
    *out_host = wrapper;
    return clearError();
}

int32_t ithaca_gui_run_app(const ithaca_gui_app_config* config,
                           ithaca_gui_draw_fn draw_fn,
                           ithaca_gui_frame_fn on_frame_begin_fn,
                           void* user_data) {
    ithaca_gui_host* host = nullptr;
    const int32_t rc = ithaca_gui_host_open(config, draw_fn, on_frame_begin_fn, user_data, &host);
    if (rc != ITHACA_GUI_OK) return rc;
    while (host->inner->frame()) {
        // smycka snimku bezi do zavreni okna nebo requestQuit()
    }
    host->inner->close();
    ithaca_gui_host_free(host);
    return clearError();
}

int32_t ithaca_gui_host_frame(ithaca_gui_host* host, int32_t* out_running) {
    if (host == nullptr || !host->inner) return fail(ITHACA_GUI_INVALID_ARGUMENT, "host is null");
    const bool alive = host->inner->frame();
    if (out_running != nullptr) *out_running = alive ? 1 : 0;
    return clearError();
}

int32_t ithaca_gui_host_close(ithaca_gui_host* host) {
    if (host == nullptr || !host->inner) return fail(ITHACA_GUI_INVALID_ARGUMENT, "host is null");
    host->inner->close();
    return clearError();
}

void ithaca_gui_host_free(ithaca_gui_host* host) {
    if (host == nullptr) return;
    if (host->inner) host->inner->close();
    delete host;
}

// ---- Sluzby okna na AppHost -----------------------------------------------------------------------

int32_t ithaca_gui_host_set_title(ithaca_gui_host* host, const char* title) {
    if (host == nullptr || !host->inner) return fail(ITHACA_GUI_INVALID_ARGUMENT, "host is null");
    host->inner->services().setTitle(title ? title : "");
    return clearError();
}

int32_t ithaca_gui_host_set_clipboard(ithaca_gui_host* host, const char* text) {
    if (host == nullptr || !host->inner) return fail(ITHACA_GUI_INVALID_ARGUMENT, "host is null");
    host->inner->services().setClipboardText(text ? text : "");
    return clearError();
}

int32_t ithaca_gui_host_set_sensitive_clipboard(ithaca_gui_host* host,
                                                const char* text,
                                                uint32_t clear_after_ms) {
    if (host == nullptr || !host->inner) return fail(ITHACA_GUI_INVALID_ARGUMENT, "host is null");
    host->inner->services().setSensitiveClipboardText(text ? text : "", clear_after_ms);
    return clearError();
}

int32_t ithaca_gui_host_get_clipboard(const ithaca_gui_host* host, ithaca_gui_buffer* out_text) {
    if (host == nullptr || !host->inner) return fail(ITHACA_GUI_INVALID_ARGUMENT, "host is null");
    const std::string clip = host->inner->services().clipboardText();
    return fillStringBuffer(clip, out_text);
}

int32_t ithaca_gui_host_set_screen_capture_protected(ithaca_gui_host* host,
                                                     int32_t enabled,
                                                     int32_t* out_active) {
    if (host == nullptr || !host->inner) return fail(ITHACA_GUI_INVALID_ARGUMENT, "host is null");
    const bool ok = host->inner->services().setScreenCaptureProtected(enabled != 0);
    if (out_active != nullptr) *out_active = ok ? 1 : 0;
    return clearError();
}

int32_t ithaca_gui_host_is_screen_capture_protected(const ithaca_gui_host* host,
                                                    int32_t* out_active) {
    if (host == nullptr || !host->inner || out_active == nullptr) {
        return fail(ITHACA_GUI_INVALID_ARGUMENT, "invalid host or out_active pointer");
    }
    *out_active = host->inner->services().isScreenCaptureProtected() ? 1 : 0;
    return clearError();
}

int32_t ithaca_gui_host_show_notification(ithaca_gui_host* host,
                                          const char* id,
                                          const char* title,
                                          const char* body,
                                          int32_t privacy,
                                          const char* generic_title,
                                          const char* generic_body) {
    if (host == nullptr || !host->inner) return fail(ITHACA_GUI_INVALID_ARGUMENT, "host is null");
    if (privacy < ITHACA_GUI_NOTIFY_FULL || privacy > ITHACA_GUI_NOTIFY_GENERIC) {
        return fail(ITHACA_GUI_INVALID_ARGUMENT, "notification privacy must be 0..2");
    }
    gui::Notification notification;
    notification.id = id ? id : "";
    notification.title = title ? title : "";
    notification.body = body ? body : "";
    notification.privacy = static_cast<gui::NotificationPrivacy>(privacy);
    notification.generic_title = generic_title ? generic_title : "";
    notification.generic_body = generic_body ? generic_body : "";
    return failStatus(host->inner->services().showNotification(notification));
}

int32_t ithaca_gui_host_user_idle_ms(const ithaca_gui_host* host, uint64_t* out_ms) {
    if (host == nullptr || !host->inner || out_ms == nullptr) return fail(ITHACA_GUI_INVALID_ARGUMENT, "invalid host or out_ms pointer");
    const std::optional<uint64_t> idle = host->inner->services().userIdleMilliseconds();
    if (!idle) return fail(ITHACA_GUI_UNSUPPORTED, "user idle time is not reported here");
    *out_ms = *idle;
    return clearError();
}

int32_t ithaca_gui_host_session_locked(const ithaca_gui_host* host, int32_t* out_locked) {
    if (host == nullptr || !host->inner || out_locked == nullptr) {
        return fail(ITHACA_GUI_INVALID_ARGUMENT, "invalid host or out_locked pointer");
    }
    const std::optional<bool> locked = host->inner->services().systemState().session_locked;
    if (!locked) return fail(ITHACA_GUI_UNSUPPORTED, "session lock is not reported here");
    *out_locked = *locked ? 1 : 0;
    return clearError();
}

int32_t ithaca_gui_host_set_window_visible(ithaca_gui_host* host, int32_t visible) {
    if (host == nullptr || !host->inner) return fail(ITHACA_GUI_INVALID_ARGUMENT, "host is null");
    host->inner->services().setWindowVisible(visible != 0);
    return clearError();
}

int32_t ithaca_gui_host_next_system_event(ithaca_gui_host* host, int32_t* out_kind, ithaca_gui_buffer* out_id) {
    if (host == nullptr || !host->inner || out_kind == nullptr || out_id == nullptr) {
        return fail(ITHACA_GUI_INVALID_ARGUMENT, "invalid arguments to next_system_event");
    }
    out_id->data = nullptr;
    out_id->size = 0;
    if (host->system_events.empty()) return fail(ITHACA_GUI_NOT_FOUND, "no system event");
    const gui::SystemEvent event = host->system_events.front();
    const int32_t rc = fillStringBuffer(event.id, out_id);
    if (rc != ITHACA_GUI_OK) return rc;              // udalost zustava ve fronte
    host->system_events.pop_front();
    *out_kind = static_cast<int32_t>(event.kind);
    return clearError();
}

int32_t ithaca_gui_host_inject_system_event(ithaca_gui_host* host, int32_t kind, const char* id) {
    if (host == nullptr || !host->inner) return fail(ITHACA_GUI_INVALID_ARGUMENT, "host is null");
    if (kind < ITHACA_GUI_EVENT_WINDOW_FOCUS_GAINED || kind > ITHACA_GUI_EVENT_NOTIFICATION_CLICKED) {
        return fail(ITHACA_GUI_INVALID_ARGUMENT, "system event kind must be 0..7");
    }
    host->inner->injectSystemEvent({static_cast<gui::SystemEventKind>(kind), id ? id : ""});
    return clearError();
}

int32_t ithaca_gui_host_request_quit(ithaca_gui_host* host) {
    if (host == nullptr || !host->inner) return fail(ITHACA_GUI_INVALID_ARGUMENT, "host is null");
    host->inner->services().requestQuit();
    return clearError();
}

// ---- Testovaci a inspekcni metody AppHost ---------------------------------------------------------

int32_t ithaca_gui_host_last_box(const ithaca_gui_host* host,
                                 const char* id,
                                 ithaca_gui_box* out_box,
                                 int32_t* out_found) {
    if (host == nullptr || !host->inner || id == nullptr || out_found == nullptr) {
        return fail(ITHACA_GUI_INVALID_ARGUMENT, "invalid arguments to ithaca_gui_host_last_box");
    }
    const std::optional<view::Box> found = host->inner->lastBox(id);
    if (!found.has_value()) {
        *out_found = 0;
        if (out_box != nullptr) *out_box = {0.f, 0.f, 0.f, 0.f};
        return clearError();
    }
    *out_found = 1;
    if (out_box != nullptr) *out_box = {found->x, found->y, found->w, found->h};
    return clearError();
}

int32_t ithaca_gui_host_inject_mouse_move(ithaca_gui_host* host, float x, float y) {
    if (host == nullptr || !host->inner) return fail(ITHACA_GUI_INVALID_ARGUMENT, "host is null");
    host->inner->injectMouseMove({x, y});
    return clearError();
}

int32_t ithaca_gui_host_inject_mouse_button(ithaca_gui_host* host, int32_t button, int32_t down) {
    if (host == nullptr || !host->inner) return fail(ITHACA_GUI_INVALID_ARGUMENT, "host is null");
    if (button < 0 || button > 2) return fail(ITHACA_GUI_INVALID_ARGUMENT, "mouse button must be 0..2");
    host->inner->injectMouseButton(button, down != 0);
    return clearError();
}

int32_t ithaca_gui_host_inject_mouse_wheel(ithaca_gui_host* host, float delta) {
    if (host == nullptr || !host->inner) return fail(ITHACA_GUI_INVALID_ARGUMENT, "host is null");
    host->inner->injectMouseWheel(delta);
    return clearError();
}

int32_t ithaca_gui_host_inject_text(ithaca_gui_host* host, const char* utf8) {
    if (host == nullptr || !host->inner || utf8 == nullptr) {
        return fail(ITHACA_GUI_INVALID_ARGUMENT, "host or utf8 text is null");
    }
    host->inner->injectText(utf8);
    return clearError();
}

int32_t ithaca_gui_host_inject_key(ithaca_gui_host* host, int32_t key, int32_t down) {
    if (host == nullptr || !host->inner) return fail(ITHACA_GUI_INVALID_ARGUMENT, "host is null");
    if (key <= 0 || key >= view::kKeyCount) {
        return fail(ITHACA_GUI_INVALID_ARGUMENT, "key code out of range");
    }
    host->inner->injectKey(static_cast<view::Key>(key), down != 0);
    return clearError();
}

int32_t ithaca_gui_host_inject_key_name(ithaca_gui_host* host, const char* key_name, int32_t down) {
    if (host == nullptr || !host->inner || key_name == nullptr) {
        return fail(ITHACA_GUI_INVALID_ARGUMENT, "host or key_name is null");
    }
    const std::optional<view::Key> parsed = parseKeyName(key_name);
    if (!parsed.has_value()) {
        return fail(ITHACA_GUI_INVALID_ARGUMENT, std::string("unknown key name: ") + key_name);
    }
    host->inner->injectKey(*parsed, down != 0);
    return clearError();
}

int32_t ithaca_gui_host_capture_frame_png(ithaca_gui_host* host, const char* path) {
    if (host == nullptr || !host->inner || path == nullptr || path[0] == '\0') {
        return fail(ITHACA_GUI_INVALID_ARGUMENT, "host or output PNG path is null");
    }
    Result<io::Image> image = host->inner->captureFrame();
    if (!image.ok()) return failStatus(image.error());
    return failStatus(io::savePng(io::nativeVfs(), path, image.value()));
}

// ---- Sluzby okna na aktivnim snimku ithaca_gui_ui -------------------------------------------------

void ithaca_gui_ui_window_size(const ithaca_gui_ui* ui, float* out_w, float* out_h) {
    if (ui == nullptr || ui->ui == nullptr) {
        if (out_w) *out_w = 0.f;
        if (out_h) *out_h = 0.f;
        return;
    }
    const view::Box area = ui->ui->area();
    if (out_w) *out_w = area.w;
    if (out_h) *out_h = area.h;
}

void ithaca_gui_ui_set_title(ithaca_gui_ui* ui, const char* title) {
    if (ui == nullptr || ui->services == nullptr) return;
    ui->services->setTitle(title ? title : "");
}

void ithaca_gui_ui_set_clipboard(ithaca_gui_ui* ui, const char* text) {
    if (ui == nullptr || ui->services == nullptr) return;
    ui->services->setClipboardText(text ? text : "");
}

void ithaca_gui_ui_set_sensitive_clipboard(ithaca_gui_ui* ui,
                                           const char* text,
                                           uint32_t clear_after_ms) {
    if (ui == nullptr || ui->services == nullptr) return;
    ui->services->setSensitiveClipboardText(text ? text : "", clear_after_ms);
}

int32_t ithaca_gui_ui_get_clipboard(const ithaca_gui_ui* ui, ithaca_gui_buffer* out_text) {
    if (ui == nullptr || ui->services == nullptr) {
        return fail(ITHACA_GUI_INVALID_ARGUMENT, "ui is null");
    }
    return fillStringBuffer(ui->services->clipboardText(), out_text);
}

int32_t ithaca_gui_ui_set_screen_capture_protected(ithaca_gui_ui* ui, int32_t enabled) {
    if (ui == nullptr || ui->services == nullptr) return 0;
    return ui->services->setScreenCaptureProtected(enabled != 0) ? 1 : 0;
}

int32_t ithaca_gui_ui_is_screen_capture_protected(const ithaca_gui_ui* ui) {
    if (ui == nullptr || ui->services == nullptr) return 0;
    return ui->services->isScreenCaptureProtected() ? 1 : 0;
}

void ithaca_gui_ui_request_quit(ithaca_gui_ui* ui) {
    if (ui == nullptr || ui->services == nullptr) return;
    ui->services->requestQuit();
}

// ---- Texty a nadpisy ------------------------------------------------------------------------------

void ithaca_gui_ui_label(ithaca_gui_ui* ui, const char* text) {
    if (ui == nullptr || ui->ui == nullptr || text == nullptr) return;
    ui->beforeWidget();
    ui->ui->textFont(view::Font::Body, text, view::Ink::Text);
}

void ithaca_gui_ui_heading(ithaca_gui_ui* ui, const char* text) {
    if (ui == nullptr || ui->ui == nullptr || text == nullptr) return;
    ui->beforeWidget();
    ui->ui->textFont(view::FontSpec(view::Font::Title, 1.f, view::FontWeight::Bold), text, view::Ink::Text);
}

void ithaca_gui_ui_eyebrow(ithaca_gui_ui* ui, const char* text) {
    if (ui == nullptr || ui->ui == nullptr || text == nullptr) return;
    ui->beforeWidget();
    ui->ui->eyebrow(text);
}

void ithaca_gui_ui_muted_text(ithaca_gui_ui* ui, const char* text) {
    if (ui == nullptr || ui->ui == nullptr || text == nullptr) return;
    ui->beforeWidget();
    ui->ui->textFont(view::Font::Body, text, view::Ink::Label);
}

void ithaca_gui_ui_wrapped_text(ithaca_gui_ui* ui, const char* text, float width) {
    if (ui == nullptr || ui->ui == nullptr || text == nullptr) return;
    ui->beforeWidget();
    ui->ui->textWrapped(text, width);
}

void ithaca_gui_ui_monospace_text(ithaca_gui_ui* ui, const char* text) {
    if (ui == nullptr || ui->ui == nullptr || text == nullptr) return;
    ui->beforeWidget();
    ui->ui->textFont(view::Font::Mono, text, view::Ink::Text);
}

// ---- Tlacitka -------------------------------------------------------------------------------------

int32_t ithaca_gui_ui_button(ithaca_gui_ui* ui, const char* id, const char* label) {
    if (ui == nullptr || ui->ui == nullptr) return 0;
    ui->beforeWidget();
    return ui->ui->button(id ? id : "btn", label ? label : "").clicked ? 1 : 0;
}

int32_t ithaca_gui_ui_primary_button(ithaca_gui_ui* ui, const char* id, const char* label) {
    if (ui == nullptr || ui->ui == nullptr) return 0;
    ui->beforeWidget();
    view::ButtonStyle style;
    style.primary = true;
    return ui->ui->button(id ? id : "btn", label ? label : "", style).clicked ? 1 : 0;
}

int32_t ithaca_gui_ui_danger_button(ithaca_gui_ui* ui, const char* id, const char* label) {
    if (ui == nullptr || ui->ui == nullptr) return 0;
    ui->beforeWidget();
    view::ButtonStyle style;
    style.ink = view::Ink::Coral;
    return ui->ui->button(id ? id : "btn", label ? label : "", style).clicked ? 1 : 0;
}

int32_t ithaca_gui_ui_small_button(ithaca_gui_ui* ui, const char* id, const char* label) {
    if (ui == nullptr || ui->ui == nullptr) return 0;
    ui->beforeWidget();
    return ui->ui->smallButton(id ? id : "btn", label ? label : "").clicked ? 1 : 0;
}

// ---- Vstupy a ovladace ----------------------------------------------------------------------------

namespace {

int32_t runInputText(ithaca_gui_ui* ui,
                     const char* id,
                     const char* current_value,
                     const char* hint,
                     bool password,
                     ithaca_gui_buffer* out_new_value,
                     int32_t* out_changed) {
    if (ui == nullptr || ui->ui == nullptr || out_new_value == nullptr || out_changed == nullptr) {
        return fail(ITHACA_GUI_INVALID_ARGUMENT, "invalid arguments to input_text");
    }
    out_new_value->data = nullptr;
    out_new_value->size = 0;
    *out_changed = 0;

    ui->beforeWidget();
    std::string value = current_value ? current_value : "";
    view::InputTextOptions opts;
    if (hint != nullptr && hint[0] != '\0') opts.hint = hint;
    opts.password = password;
    const view::Response resp = ui->ui->inputText(id ? id : "input", value, opts);
    if (resp.changed) {
        *out_changed = 1;
        return fillStringBuffer(value, out_new_value);
    }
    return clearError();
}

}  // namespace

int32_t ithaca_gui_ui_input_text(ithaca_gui_ui* ui,
                                 const char* id,
                                 const char* current_value,
                                 const char* hint,
                                 ithaca_gui_buffer* out_new_value,
                                 int32_t* out_changed) {
    return runInputText(ui, id, current_value, hint, false, out_new_value, out_changed);
}

int32_t ithaca_gui_ui_input_password(ithaca_gui_ui* ui,
                                     const char* id,
                                     const char* current_value,
                                     const char* hint,
                                     ithaca_gui_buffer* out_new_value,
                                     int32_t* out_changed) {
    return runInputText(ui, id, current_value, hint, true, out_new_value, out_changed);
}

int32_t ithaca_gui_ui_checkbox(ithaca_gui_ui* ui,
                               const char* id,
                               const char* label,
                               int32_t* inout_checked) {
    if (ui == nullptr || ui->ui == nullptr || inout_checked == nullptr) return 0;
    ui->beforeWidget();
    bool value = (*inout_checked != 0);
    const view::Response resp = ui->ui->checkbox(id ? id : "check", label ? label : "", value);
    *inout_checked = value ? 1 : 0;
    return resp.changed ? 1 : 0;
}

int32_t ithaca_gui_ui_toggle(ithaca_gui_ui* ui,
                             const char* id,
                             const char* label,
                             int32_t* inout_value) {
    if (ui == nullptr || ui->ui == nullptr || inout_value == nullptr) return 0;
    ui->beforeWidget();
    bool value = (*inout_value != 0);
    const view::Response resp = ui->ui->toggle(id ? id : "toggle", label ? label : "", value);
    *inout_value = value ? 1 : 0;
    return resp.changed ? 1 : 0;
}

int32_t ithaca_gui_ui_slider_float(ithaca_gui_ui* ui,
                                   const char* id,
                                   const char* label,
                                   float* inout_value,
                                   float min_val,
                                   float max_val,
                                   const char* format) {
    if (ui == nullptr || ui->ui == nullptr || inout_value == nullptr) return 0;
    ui->beforeWidget();
    view::SliderSpec spec;
    spec.min = min_val;
    spec.max = max_val;
    spec.def = min_val;
    spec.format = (format != nullptr && format[0] != '\0') ? format : "%.2f";
    const view::Response resp = ui->ui->sliderFloat(id ? id : "slider", label ? label : "", *inout_value, spec);
    return resp.changed ? 1 : 0;
}

int32_t ithaca_gui_ui_combo(ithaca_gui_ui* ui,
                            const char* id,
                            const char* label,
                            int32_t* inout_index,
                            const char* const* items,
                            int32_t item_count) {
    if (ui == nullptr || ui->ui == nullptr || inout_index == nullptr || items == nullptr || item_count <= 0) return 0;
    ui->beforeWidget();
    int idx = static_cast<int>(*inout_index);
    const view::Response resp = ui->ui->combo(id ? id : "combo", label, idx, items, static_cast<int>(item_count));
    *inout_index = static_cast<int32_t>(idx);
    return resp.changed ? 1 : 0;
}

void ithaca_gui_ui_progress_bar(ithaca_gui_ui* ui, float fraction, const char* overlay, float width) {
    if (ui == nullptr || ui->ui == nullptr) return;
    ui->beforeWidget();
    ui->ui->progressBar(fraction, (overlay != nullptr && overlay[0] != '\0') ? overlay : nullptr, width);
}

// ---- Rozvrzeni a kontejnery -----------------------------------------------------------------------

void ithaca_gui_ui_row_begin(ithaca_gui_ui* ui, float gap) {
    if (ui == nullptr || ui->ui == nullptr) return;
    ui->beforeWidget();
    ui->ui->beginGroup();
    ui->containers.push_back({true, false, gap});
}

void ithaca_gui_ui_row_end(ithaca_gui_ui* ui) {
    if (ui == nullptr || ui->ui == nullptr) return;
    if (!ui->containers.empty() && ui->containers.back().is_row) {
        ui->containers.pop_back();
        ui->ui->endGroup();
    }
}

void ithaca_gui_ui_same_line(ithaca_gui_ui* ui, float gap) {
    if (ui == nullptr || ui->ui == nullptr) return;
    ui->ui->sameLine(gap);
}

int32_t ithaca_gui_ui_panel_begin(ithaca_gui_ui* ui,
                                  const char* id,
                                  ithaca_gui_box box,
                                  int32_t border,
                                  int32_t auto_height) {
    if (ui == nullptr || ui->ui == nullptr) return 0;
    ui->beforeWidget();
    const view::Vec pos = ui->ui->cursorPos();
    const view::Vec avail = ui->ui->available();
    view::Box target{
        box.w > 0.f ? box.x : pos.x,
        box.w > 0.f ? box.y : pos.y,
        box.w > 0.f ? box.w : std::max(60.f, avail.x),
        box.h > 0.f ? box.h : std::max(40.f, avail.y),
    };
    view::PanelStyle style;
    style.border = (border != 0);
    style.auto_height = (auto_height != 0);
    style.radius = 8.f;
    const bool visible = ui->ui->beginPanel(id ? id : "panel", target, style);
    if (visible) {
        ui->containers.push_back({false, false, -1.f});
    }
    return visible ? 1 : 0;
}

void ithaca_gui_ui_panel_end(ithaca_gui_ui* ui) {
    if (ui == nullptr || ui->ui == nullptr) return;
    if (!ui->containers.empty() && !ui->containers.back().is_row) {
        ui->containers.pop_back();
    }
    ui->ui->endPanel();
}

int32_t ithaca_gui_ui_scroll_begin(ithaca_gui_ui* ui, const char* id, ithaca_gui_box box) {
    if (ui == nullptr || ui->ui == nullptr) return 0;
    ui->beforeWidget();
    const view::Vec pos = ui->ui->cursorPos();
    const view::Vec avail = ui->ui->available();
    view::Box target{
        box.w > 0.f ? box.x : pos.x,
        box.h > 0.f ? box.y : pos.y,
        box.w > 0.f ? box.w : std::max(60.f, avail.x),
        box.h > 0.f ? box.h : std::max(60.f, avail.y),
    };
    const bool visible = ui->ui->beginScroll(id ? id : "scroll", target);
    if (visible) {
        ui->containers.push_back({false, false, -1.f});
    }
    return visible ? 1 : 0;
}

void ithaca_gui_ui_scroll_end(ithaca_gui_ui* ui) {
    if (ui == nullptr || ui->ui == nullptr) return;
    if (!ui->containers.empty() && !ui->containers.back().is_row) {
        ui->containers.pop_back();
    }
    ui->ui->endScroll();
}

int32_t ithaca_gui_ui_tabs(ithaca_gui_ui* ui,
                           const char* id,
                           const char* const* labels,
                           int32_t count,
                           int32_t* inout_selected) {
    if (ui == nullptr || ui->ui == nullptr || labels == nullptr || count <= 0 || inout_selected == nullptr) return 0;
    ui->beforeWidget();
    int sel = static_cast<int>(*inout_selected);
    const view::Response resp = ui->ui->tabBar(id ? id : "tabs", labels, static_cast<int>(count), sel);
    *inout_selected = static_cast<int32_t>(sel);
    return resp.changed ? 1 : 0;
}

void ithaca_gui_ui_separator(ithaca_gui_ui* ui) {
    if (ui == nullptr || ui->ui == nullptr) return;
    ui->ui->separator();
}

void ithaca_gui_ui_spacer(ithaca_gui_ui* ui, float height) {
    if (ui == nullptr || ui->ui == nullptr) return;
    ui->ui->spacing(height);
}

void ithaca_gui_ui_set_next_width(ithaca_gui_ui* ui, float width) {
    if (ui == nullptr || ui->ui == nullptr) return;
    ui->ui->setNextWidth(width);
}

void ithaca_gui_ui_place(ithaca_gui_ui* ui, ithaca_gui_box box) {
    if (ui == nullptr || ui->ui == nullptr) return;
    ui->ui->place({box.x, box.y, box.w, box.h});
}

void ithaca_gui_ui_available(const ithaca_gui_ui* ui, float* out_w, float* out_h) {
    if (ui == nullptr || ui->ui == nullptr) {
        if (out_w) *out_w = 0.f;
        if (out_h) *out_h = 0.f;
        return;
    }
    const view::Vec avail = ui->ui->available();
    if (out_w) *out_w = avail.x;
    if (out_h) *out_h = avail.y;
}

void ithaca_gui_ui_begin_disabled(ithaca_gui_ui* ui, int32_t disabled) {
    if (ui == nullptr || ui->ui == nullptr) return;
    ui->ui->beginDisabled(disabled != 0);
}

void ithaca_gui_ui_end_disabled(ithaca_gui_ui* ui) {
    if (ui == nullptr || ui->ui == nullptr) return;
    ui->ui->endDisabled();
}

void ithaca_gui_ui_push_id(ithaca_gui_ui* ui, const char* id) {
    if (ui == nullptr || ui->ui == nullptr) return;
    ui->ui->pushId(id ? id : "");
}

void ithaca_gui_ui_pop_id(ithaca_gui_ui* ui) {
    if (ui == nullptr || ui->ui == nullptr) return;
    ui->ui->popId();
}

void ithaca_gui_ui_status_bar(ithaca_gui_ui* ui, const char* text, int32_t kind) {
    if (ui == nullptr || ui->ui == nullptr) return;
    view::StatusKind sk = view::StatusKind::Info;
    if (kind >= 0 && kind <= static_cast<int32_t>(view::StatusKind::Busy)) {
        sk = static_cast<view::StatusKind>(kind);
    }
    ui->beforeWidget();
    ui->ui->statusBar(text ? text : "", sk);
}

// ---- Genericke sdilene komponenty -----------------------------------------------------------------

int32_t ithaca_gui_ui_diagnostic_banner(ithaca_gui_ui* ui,
                                        const char* id,
                                        int32_t kind,
                                        const char* title,
                                        const char* message,
                                        const char* action_label,
                                        int32_t closable,
                                        int32_t* out_action_clicked,
                                        int32_t* out_closed) {
    if (ui == nullptr || ui->ui == nullptr) return fail(ITHACA_GUI_INVALID_ARGUMENT, "ui is null");
    if (kind < ITHACA_GUI_DIAG_INFO || kind > ITHACA_GUI_DIAG_DANGER_LOCKED) {
        return fail(ITHACA_GUI_INVALID_ARGUMENT, "invalid diagnostic banner kind");
    }
    ui->beforeWidget();
    view::DiagnosticBannerOptions opts;
    opts.title = (title != nullptr && title[0] != '\0') ? title : nullptr;
    opts.action_label = (action_label != nullptr && action_label[0] != '\0') ? action_label : nullptr;
    opts.closable = (closable != 0);
    const view::DiagnosticBannerResult res = view::diagnosticBanner(
        *ui->ui, id ? id : "banner", static_cast<view::DiagnosticKind>(kind), message ? message : "", opts);
    if (out_action_clicked != nullptr) *out_action_clicked = res.action_clicked ? 1 : 0;
    if (out_closed != nullptr) *out_closed = res.closed ? 1 : 0;
    return clearError();
}

int32_t ithaca_gui_ui_step_header(ithaca_gui_ui* ui,
                                  const char* id,
                                  const char* const* labels,
                                  int32_t count,
                                  int32_t current_step) {
    if (ui == nullptr || ui->ui == nullptr || count < 0 || (count > 0 && labels == nullptr)) {
        return fail(ITHACA_GUI_INVALID_ARGUMENT, "invalid arguments to step_header");
    }
    ui->beforeWidget();
    view::stepHeader(*ui->ui, id ? id : "steps", labels, static_cast<int>(count), static_cast<int>(current_step));
    return clearError();
}

int32_t ithaca_gui_ui_qr_code(ithaca_gui_ui* ui,
                              const char* id,
                              const char* payload,
                              float size_pt) {
    if (ui == nullptr || ui->ui == nullptr || payload == nullptr) {
        return fail(ITHACA_GUI_INVALID_ARGUMENT, "ui or payload is null");
    }
    ui->beforeWidget();
    return failStatus(view::qrCodeWidget(*ui->ui, id ? id : "qr", payload, size_pt));
}

int32_t ithaca_gui_encode_qr(const char* payload,
                             size_t payload_len,
                             int32_t ecc,
                             int32_t* out_size,
                             ithaca_gui_buffer* out_modules) {
    if (payload == nullptr || out_size == nullptr || out_modules == nullptr) {
        return fail(ITHACA_GUI_INVALID_ARGUMENT, "null pointer in ithaca_gui_encode_qr");
    }
    if (ecc < ITHACA_GUI_QR_ECC_AUTO || ecc > ITHACA_GUI_QR_ECC_MEDIUM) {
        return fail(ITHACA_GUI_INVALID_ARGUMENT, "invalid QR ECC mode");
    }
    *out_size = 0;
    out_modules->data = nullptr;
    out_modules->size = 0;

    const Result<view::QrMatrix> qr = view::encodeQrCode(
        std::string_view(payload, payload_len), static_cast<view::QrEcc>(ecc));
    if (!qr.ok()) return failStatus(qr.error());

    *out_size = static_cast<int32_t>(qr.value().size);
    return fillBuffer(qr.value().modules.data(), qr.value().modules.size(), out_modules);
}

int32_t ithaca_gui_decode_qr_modules(const uint8_t* modules, size_t modules_len, int32_t size, ithaca_gui_buffer* out_text) {
    if (modules == nullptr || out_text == nullptr) return fail(ITHACA_GUI_INVALID_ARGUMENT, "null pointer in ithaca_gui_decode_qr_modules");
    out_text->data = nullptr;
    out_text->size = 0;
    if (size <= 0 || modules_len != static_cast<size_t>(size) * static_cast<size_t>(size)) {
        return fail(ITHACA_GUI_INVALID_ARGUMENT, "modules_len does not match size * size");
    }
    const Result<std::string> text = view::decodeQrModules(modules, size);
    if (!text.ok()) return failStatus(text.error());
    return fillBuffer(text.value().data(), text.value().size(), out_text);
}

int32_t ithaca_gui_decode_qr_rgba(const uint8_t* rgba, size_t rgba_len, int32_t width, int32_t height, int32_t stride_bytes,
                                  ithaca_gui_buffer* out_text) {
    if (rgba == nullptr || out_text == nullptr) return fail(ITHACA_GUI_INVALID_ARGUMENT, "null pointer in ithaca_gui_decode_qr_rgba");
    out_text->data = nullptr;
    out_text->size = 0;
    if (width < 21 || height < 21 || width > view::kQrMaxImageSide || height > view::kQrMaxImageSide || stride_bytes < 0) {
        return fail(ITHACA_GUI_INVALID_ARGUMENT, "invalid image dimensions");
    }
    // Delka bufferu se overi tady: C++ funkce delku nezna a cetla by mimo.
    const size_t row = static_cast<size_t>(stride_bytes == 0 ? width * 4 : stride_bytes);
    if (row < static_cast<size_t>(width) * 4u || rgba_len < row * static_cast<size_t>(height - 1) + static_cast<size_t>(width) * 4u) {
        return fail(ITHACA_GUI_INVALID_ARGUMENT, "rgba buffer is shorter than width, height and stride require");
    }
    const Result<std::string> text = view::decodeQrImageRgba(rgba, width, height, stride_bytes);
    if (!text.ok()) return failStatus(text.error());
    return fillBuffer(text.value().data(), text.value().size(), out_text);
}

}  // extern "C"
