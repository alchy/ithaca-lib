/* @component gui_c
 * @purpose   Ploche C11 ABI sdilene knihovny libithaca_gui pro Python (cffi/ctypes) a C aplikace: okno, AppHost, widgety, motivy, schranka, ochrana snimani a QR kod.
 * @depends   -
 * @thread    gui
 *
 * Jedine exportovane rozhrani sdilene knihovny `ithaca_gui` (libithaca_gui.dylib /
 * libithaca_gui.so / ithaca_gui.dll). Nad nim stoji Python balicek `ithaca.gui`
 * (python/ithaca/gui), ktery deklarace cte primo z tohoto souboru.
 *
 * Pravidla rozhrani:
 *   - Hlavicka je cista podmnozina C11 (zadne C++ typy, zadne ImGui / SDL / OpenGL).
 *   - Pres hranici nejde zadna vyjimka; funkce, ktere mohou selhat, vraceji kod chyby
 *     (ITHACA_GUI_OK = 0) a text posledni chyby vlakna vraci ithaca_gui_last_error().
 *   - Pamet vracena knihovnou je vzdy ithaca_gui_buffer; uvolnuje ji ithaca_gui_buffer_free().
 *   - Deklarace mezi znackami ITHACA-GUI-CDEF-BEGIN a ITHACA-GUI-CDEF-END musi zustat v ciste
 *     podmnozine C pro cffi (zadna podminena kompilace, zadna makra s parametry).
 */
#ifndef ITHACA_GUI_GUI_C_H
#define ITHACA_GUI_GUI_C_H

#include <stddef.h>
#include <stdint.h>

#if defined(ITHACA_GUI_STATIC)
#  define ITHACA_GUI_API
#elif defined(_WIN32)
#  if defined(ITHACA_GUI_BUILDING_SHARED)
#    define ITHACA_GUI_API __declspec(dllexport)
#  else
#    define ITHACA_GUI_API __declspec(dllimport)
#  endif
#elif defined(__GNUC__) || defined(__clang__)
#  define ITHACA_GUI_API __attribute__((visibility("default")))
#else
#  define ITHACA_GUI_API
#endif

#ifdef __cplusplus
extern "C" {
#endif

/* ITHACA-GUI-CDEF-BEGIN */

// Verze rozhrani: hlavni * 10000 + mensi * 100 + oprava.
#define ITHACA_GUI_API_VERSION 10100

// Kody chyb (shodne s ithaca::ErrorCode).
#define ITHACA_GUI_OK 0
#define ITHACA_GUI_INVALID_ARGUMENT 1
#define ITHACA_GUI_NOT_FOUND 2
#define ITHACA_GUI_IO 3
#define ITHACA_GUI_FORMAT 4
#define ITHACA_GUI_UNSUPPORTED 5
#define ITHACA_GUI_BUSY 6
#define ITHACA_GUI_CANCELLED 7
#define ITHACA_GUI_TIMEOUT 8
#define ITHACA_GUI_DEVICE 9
#define ITHACA_GUI_INTERNAL 10
#define ITHACA_GUI_VERIFICATION_FAILED 11

// Zavaznost diagnostickeho banneru (shodne s ithaca::view::DiagnosticKind).
#define ITHACA_GUI_DIAG_INFO 0
#define ITHACA_GUI_DIAG_SUCCESS 1
#define ITHACA_GUI_DIAG_WARNING 2
#define ITHACA_GUI_DIAG_DANGER_LOCKED 3

// Druh zpravy ve stavovem radku (shodne s ithaca::view::StatusKind).
#define ITHACA_GUI_STATUS_INFO 0
#define ITHACA_GUI_STATUS_OK 1
#define ITHACA_GUI_STATUS_WARN 2
#define ITHACA_GUI_STATUS_ERROR 3
#define ITHACA_GUI_STATUS_BUSY 4

// Uroven opravy chyb QR kodu (shodne s ithaca::view::QrEcc).
#define ITHACA_GUI_QR_ECC_AUTO 0
#define ITHACA_GUI_QR_ECC_LOW 1
#define ITHACA_GUI_QR_ECC_MEDIUM 2

// Tlacitka mysi pro inject_mouse_button.
#define ITHACA_GUI_MOUSE_LEFT 0
#define ITHACA_GUI_MOUSE_RIGHT 1
#define ITHACA_GUI_MOUSE_MIDDLE 2

// Uroven soukromi notifikace (shodne s ithaca::gui::NotificationPrivacy).
#define ITHACA_GUI_NOTIFY_FULL 0
#define ITHACA_GUI_NOTIFY_TITLE_ONLY 1
#define ITHACA_GUI_NOTIFY_GENERIC 2

// Druh systemove udalosti (shodne s ithaca::gui::SystemEventKind).
#define ITHACA_GUI_EVENT_WINDOW_FOCUS_GAINED 0
#define ITHACA_GUI_EVENT_WINDOW_FOCUS_LOST 1
#define ITHACA_GUI_EVENT_WINDOW_MINIMIZED 2
#define ITHACA_GUI_EVENT_WINDOW_RESTORED 3
#define ITHACA_GUI_EVENT_SESSION_LOCKED 4
#define ITHACA_GUI_EVENT_SESSION_UNLOCKED 5
#define ITHACA_GUI_EVENT_TRAY_ITEM_SELECTED 6
#define ITHACA_GUI_EVENT_NOTIFICATION_CLICKED 7

// Kolik systemovych udalosti hostitel drzi pro ithaca_gui_host_next_system_event (starsi se zahodi).
#define ITHACA_GUI_SYSTEM_EVENT_QUEUE_MAX 256

// Pamet vracena knihovnou. Uvolnuje ithaca_gui_buffer_free.
typedef struct ithaca_gui_buffer {
    uint8_t* data;
    size_t   size;
} ithaca_gui_buffer;

// Obdelnik v logickych bodech okna.
typedef struct ithaca_gui_box {
    float x;
    float y;
    float w;
    float h;
} ithaca_gui_box;

typedef struct ithaca_gui_host ithaca_gui_host;
typedef struct ithaca_gui_ui   ithaca_gui_ui;

// Zpetna volani aplikace na vlakne GUI.
typedef void (*ithaca_gui_frame_fn)(void* user_data);
typedef void (*ithaca_gui_draw_fn)(void* user_data, ithaca_gui_ui* ui);

// Konfigurace okna a hostitele aplikace.
typedef struct ithaca_gui_app_config {
    const char* app_id;
    const char* title;
    int32_t     width;
    int32_t     height;
    int32_t     min_width;
    int32_t     min_height;
    int32_t     resizable;
    int32_t     hidden;
    int32_t     headless;
    int32_t     remember_window;
    const char* config_dir;
    const char* theme;
} ithaca_gui_app_config;

// ---- Obecne a diagnostika ----

ITHACA_GUI_API uint32_t    ithaca_gui_api_version(void);
ITHACA_GUI_API void        ithaca_gui_buffer_free(ithaca_gui_buffer* buffer);
ITHACA_GUI_API int32_t     ithaca_gui_last_error(ithaca_gui_buffer* out_text);
ITHACA_GUI_API const char* ithaca_gui_error_name(int32_t code);

// ---- Motivy a meritko rozhrani ----

ITHACA_GUI_API int32_t     ithaca_gui_set_theme(const char* theme_key);
ITHACA_GUI_API const char* ithaca_gui_current_theme(void);
ITHACA_GUI_API int32_t     ithaca_gui_is_dark_theme(void);
ITHACA_GUI_API int32_t     ithaca_gui_theme_count(void);
ITHACA_GUI_API const char* ithaca_gui_theme_key_at(int32_t index);
ITHACA_GUI_API const char* ithaca_gui_theme_label_at(int32_t index);
ITHACA_GUI_API void        ithaca_gui_set_ui_scale(float scale);
ITHACA_GUI_API float       ithaca_gui_ui_scale(void);

// ---- Spusteni okna a krokovatelny AppHost ----

ITHACA_GUI_API void    ithaca_gui_app_config_init(ithaca_gui_app_config* out_config);
ITHACA_GUI_API int32_t ithaca_gui_run_app(const ithaca_gui_app_config* config,
                                          ithaca_gui_draw_fn draw_fn,
                                          ithaca_gui_frame_fn on_frame_begin_fn,
                                          void* user_data);

ITHACA_GUI_API int32_t ithaca_gui_host_open(const ithaca_gui_app_config* config,
                                            ithaca_gui_draw_fn draw_fn,
                                            ithaca_gui_frame_fn on_frame_begin_fn,
                                            void* user_data,
                                            ithaca_gui_host** out_host);
ITHACA_GUI_API int32_t ithaca_gui_host_frame(ithaca_gui_host* host, int32_t* out_running);
ITHACA_GUI_API int32_t ithaca_gui_host_close(ithaca_gui_host* host);
ITHACA_GUI_API void    ithaca_gui_host_free(ithaca_gui_host* host);

// ---- Sluzby okna na AppHost ----

ITHACA_GUI_API int32_t ithaca_gui_host_set_title(ithaca_gui_host* host, const char* title);
ITHACA_GUI_API int32_t ithaca_gui_host_set_clipboard(ithaca_gui_host* host, const char* text);
ITHACA_GUI_API int32_t ithaca_gui_host_set_sensitive_clipboard(ithaca_gui_host* host,
                                                               const char* text,
                                                               uint32_t clear_after_ms);
ITHACA_GUI_API int32_t ithaca_gui_host_get_clipboard(const ithaca_gui_host* host,
                                                     ithaca_gui_buffer* out_text);
ITHACA_GUI_API int32_t ithaca_gui_host_set_screen_capture_protected(ithaca_gui_host* host,
                                                                    int32_t enabled,
                                                                    int32_t* out_active);
ITHACA_GUI_API int32_t ithaca_gui_host_is_screen_capture_protected(const ithaca_gui_host* host,
                                                                   int32_t* out_active);
ITHACA_GUI_API int32_t ithaca_gui_host_request_quit(ithaca_gui_host* host);

// ---- Systemova integrace na AppHost (notifikace, necinnost, zamceni relace, udalosti) ----

ITHACA_GUI_API int32_t ithaca_gui_host_show_notification(ithaca_gui_host* host,
                                                         const char* id,
                                                         const char* title,
                                                         const char* body,
                                                         int32_t privacy,
                                                         const char* generic_title,
                                                         const char* generic_body);
ITHACA_GUI_API int32_t ithaca_gui_host_user_idle_ms(const ithaca_gui_host* host, uint64_t* out_ms);
ITHACA_GUI_API int32_t ithaca_gui_host_session_locked(const ithaca_gui_host* host, int32_t* out_locked);
ITHACA_GUI_API int32_t ithaca_gui_host_set_window_visible(ithaca_gui_host* host, int32_t visible);
ITHACA_GUI_API int32_t ithaca_gui_host_next_system_event(ithaca_gui_host* host,
                                                         int32_t* out_kind,
                                                         ithaca_gui_buffer* out_id);
ITHACA_GUI_API int32_t ithaca_gui_host_inject_system_event(ithaca_gui_host* host, int32_t kind, const char* id);

// ---- Testovaci a inspekcni metody AppHost ----

ITHACA_GUI_API int32_t ithaca_gui_host_last_box(const ithaca_gui_host* host,
                                                const char* id,
                                                ithaca_gui_box* out_box,
                                                int32_t* out_found);
ITHACA_GUI_API int32_t ithaca_gui_host_inject_mouse_move(ithaca_gui_host* host, float x, float y);
ITHACA_GUI_API int32_t ithaca_gui_host_inject_mouse_button(ithaca_gui_host* host, int32_t button, int32_t down);
ITHACA_GUI_API int32_t ithaca_gui_host_inject_mouse_wheel(ithaca_gui_host* host, float delta);
ITHACA_GUI_API int32_t ithaca_gui_host_inject_text(ithaca_gui_host* host, const char* utf8);
ITHACA_GUI_API int32_t ithaca_gui_host_inject_key(ithaca_gui_host* host, int32_t key, int32_t down);
ITHACA_GUI_API int32_t ithaca_gui_host_inject_key_name(ithaca_gui_host* host, const char* key_name, int32_t down);
ITHACA_GUI_API int32_t ithaca_gui_host_capture_frame_png(ithaca_gui_host* host, const char* path);

// ---- Sluzby okna na aktivnim snimku ithaca_gui_ui ----

ITHACA_GUI_API void    ithaca_gui_ui_window_size(const ithaca_gui_ui* ui, float* out_w, float* out_h);
ITHACA_GUI_API void    ithaca_gui_ui_set_title(ithaca_gui_ui* ui, const char* title);
ITHACA_GUI_API void    ithaca_gui_ui_set_clipboard(ithaca_gui_ui* ui, const char* text);
ITHACA_GUI_API void    ithaca_gui_ui_set_sensitive_clipboard(ithaca_gui_ui* ui,
                                                             const char* text,
                                                             uint32_t clear_after_ms);
ITHACA_GUI_API int32_t ithaca_gui_ui_get_clipboard(const ithaca_gui_ui* ui, ithaca_gui_buffer* out_text);
ITHACA_GUI_API int32_t ithaca_gui_ui_set_screen_capture_protected(ithaca_gui_ui* ui, int32_t enabled);
ITHACA_GUI_API int32_t ithaca_gui_ui_is_screen_capture_protected(const ithaca_gui_ui* ui);
ITHACA_GUI_API void    ithaca_gui_ui_request_quit(ithaca_gui_ui* ui);

// ---- Texty a nadpisy ----

ITHACA_GUI_API void ithaca_gui_ui_label(ithaca_gui_ui* ui, const char* text);
ITHACA_GUI_API void ithaca_gui_ui_heading(ithaca_gui_ui* ui, const char* text);
ITHACA_GUI_API void ithaca_gui_ui_eyebrow(ithaca_gui_ui* ui, const char* text);
ITHACA_GUI_API void ithaca_gui_ui_muted_text(ithaca_gui_ui* ui, const char* text);
ITHACA_GUI_API void ithaca_gui_ui_wrapped_text(ithaca_gui_ui* ui, const char* text, float width);
ITHACA_GUI_API void ithaca_gui_ui_monospace_text(ithaca_gui_ui* ui, const char* text);

// ---- Tlacitka (vraci 1 pri kliknuti, jinak 0) ----

ITHACA_GUI_API int32_t ithaca_gui_ui_button(ithaca_gui_ui* ui, const char* id, const char* label);
ITHACA_GUI_API int32_t ithaca_gui_ui_primary_button(ithaca_gui_ui* ui, const char* id, const char* label);
ITHACA_GUI_API int32_t ithaca_gui_ui_danger_button(ithaca_gui_ui* ui, const char* id, const char* label);
ITHACA_GUI_API int32_t ithaca_gui_ui_small_button(ithaca_gui_ui* ui, const char* id, const char* label);

// ---- Vstupy a ovladace ----

ITHACA_GUI_API int32_t ithaca_gui_ui_input_text(ithaca_gui_ui* ui,
                                                const char* id,
                                                const char* current_value,
                                                const char* hint,
                                                ithaca_gui_buffer* out_new_value,
                                                int32_t* out_changed);
ITHACA_GUI_API int32_t ithaca_gui_ui_input_password(ithaca_gui_ui* ui,
                                                    const char* id,
                                                    const char* current_value,
                                                    const char* hint,
                                                    ithaca_gui_buffer* out_new_value,
                                                    int32_t* out_changed);
ITHACA_GUI_API int32_t ithaca_gui_ui_checkbox(ithaca_gui_ui* ui,
                                              const char* id,
                                              const char* label,
                                              int32_t* inout_checked);
ITHACA_GUI_API int32_t ithaca_gui_ui_toggle(ithaca_gui_ui* ui,
                                            const char* id,
                                            const char* label,
                                            int32_t* inout_value);
ITHACA_GUI_API int32_t ithaca_gui_ui_slider_float(ithaca_gui_ui* ui,
                                                  const char* id,
                                                  const char* label,
                                                  float* inout_value,
                                                  float min_val,
                                                  float max_val,
                                                  const char* format);
ITHACA_GUI_API int32_t ithaca_gui_ui_combo(ithaca_gui_ui* ui,
                                           const char* id,
                                           const char* label,
                                           int32_t* inout_index,
                                           const char* const* items,
                                           int32_t item_count);
ITHACA_GUI_API void    ithaca_gui_ui_progress_bar(ithaca_gui_ui* ui,
                                                  float fraction,
                                                  const char* overlay,
                                                  float width);

// ---- Rozvrzeni a kontejnery ----

ITHACA_GUI_API void    ithaca_gui_ui_row_begin(ithaca_gui_ui* ui, float gap);
ITHACA_GUI_API void    ithaca_gui_ui_row_end(ithaca_gui_ui* ui);
ITHACA_GUI_API void    ithaca_gui_ui_same_line(ithaca_gui_ui* ui, float gap);
ITHACA_GUI_API int32_t ithaca_gui_ui_panel_begin(ithaca_gui_ui* ui,
                                                 const char* id,
                                                 ithaca_gui_box box,
                                                 int32_t border,
                                                 int32_t auto_height);
ITHACA_GUI_API void    ithaca_gui_ui_panel_end(ithaca_gui_ui* ui);
ITHACA_GUI_API int32_t ithaca_gui_ui_scroll_begin(ithaca_gui_ui* ui,
                                                  const char* id,
                                                  ithaca_gui_box box);
ITHACA_GUI_API void    ithaca_gui_ui_scroll_end(ithaca_gui_ui* ui);
ITHACA_GUI_API int32_t ithaca_gui_ui_tabs(ithaca_gui_ui* ui,
                                          const char* id,
                                          const char* const* labels,
                                          int32_t count,
                                          int32_t* inout_selected);
ITHACA_GUI_API void    ithaca_gui_ui_separator(ithaca_gui_ui* ui);
ITHACA_GUI_API void    ithaca_gui_ui_spacer(ithaca_gui_ui* ui, float height);
ITHACA_GUI_API void    ithaca_gui_ui_set_next_width(ithaca_gui_ui* ui, float width);
ITHACA_GUI_API void    ithaca_gui_ui_place(ithaca_gui_ui* ui, ithaca_gui_box box);
ITHACA_GUI_API void    ithaca_gui_ui_available(const ithaca_gui_ui* ui, float* out_w, float* out_h);
ITHACA_GUI_API void    ithaca_gui_ui_begin_disabled(ithaca_gui_ui* ui, int32_t disabled);
ITHACA_GUI_API void    ithaca_gui_ui_end_disabled(ithaca_gui_ui* ui);
ITHACA_GUI_API void    ithaca_gui_ui_push_id(ithaca_gui_ui* ui, const char* id);
ITHACA_GUI_API void    ithaca_gui_ui_pop_id(ithaca_gui_ui* ui);
ITHACA_GUI_API void    ithaca_gui_ui_status_bar(ithaca_gui_ui* ui, const char* text, int32_t kind);

// ---- Genericke sdilene komponenty (diagnosticky banner, pruvodce kroky, QR kod) ----

ITHACA_GUI_API int32_t ithaca_gui_ui_diagnostic_banner(ithaca_gui_ui* ui,
                                                       const char* id,
                                                       int32_t kind,
                                                       const char* title,
                                                       const char* message,
                                                       const char* action_label,
                                                       int32_t closable,
                                                       int32_t* out_action_clicked,
                                                       int32_t* out_closed);
ITHACA_GUI_API int32_t ithaca_gui_ui_step_header(ithaca_gui_ui* ui,
                                                 const char* id,
                                                 const char* const* labels,
                                                 int32_t count,
                                                 int32_t current_step);
ITHACA_GUI_API int32_t ithaca_gui_ui_qr_code(ithaca_gui_ui* ui,
                                             const char* id,
                                             const char* payload,
                                             float size_pt);
ITHACA_GUI_API int32_t ithaca_gui_encode_qr(const char* payload,
                                            size_t payload_len,
                                            int32_t ecc,
                                            int32_t* out_size,
                                            ithaca_gui_buffer* out_modules);
/* Dekodovani QR (view::decodeQrModules / decodeQrImageRgba). Vysledek = bajty obsahu v out_text
   (uvolnit ithaca_gui_buffer_free). modules: size*size bajtu (0 = svetly), size = 17 + 4*verze (1..20).
   rgba: RGBA8, stride_bytes 0 = width*4; rgba_len musi pokryt stride_bytes*(height-1) + width*4.
   Chyby: INVALID_ARGUMENT, NOT_FOUND (QR v obraze neni), FORMAT, VERIFICATION_FAILED, UNSUPPORTED. */
ITHACA_GUI_API int32_t ithaca_gui_decode_qr_modules(const uint8_t* modules,
                                                    size_t modules_len,
                                                    int32_t size,
                                                    ithaca_gui_buffer* out_text);
ITHACA_GUI_API int32_t ithaca_gui_decode_qr_rgba(const uint8_t* rgba,
                                                 size_t rgba_len,
                                                 int32_t width,
                                                 int32_t height,
                                                 int32_t stride_bytes,
                                                 ithaca_gui_buffer* out_text);

/* ITHACA-GUI-CDEF-END */

#ifdef __cplusplus
}
#endif

#endif /* ITHACA_GUI_GUI_C_H */
