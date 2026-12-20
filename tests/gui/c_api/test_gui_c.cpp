// @component gui_c-tests
// @purpose   Test plocheho C11 ABI libithaca_gui: C11 header check, bezokenni AppHost, widgety, motivy, QR kod, banner a schranka.
// @depends   gui_c
#include <doctest.h>

#include <ithaca/gui/gui_c.h>

#include <cstring>
#include <string>

extern "C" unsigned int ithaca_gui_c_header_check(void);

namespace {

struct TestState {
    int         frames = 0;
    int         clicks = 0;
    int         action_clicks = 0;
    int32_t     checked = 0;
    float       slider = 0.25f;
    int32_t     tab = 0;
    std::string text = "init";
};

void onFrame(void* user_data) {
    auto* state = static_cast<TestState*>(user_data);
    ++state->frames;
}

void onDraw(void* user_data, ithaca_gui_ui* ui) {
    auto* state = static_cast<TestState*>(user_data);

    ithaca_gui_ui_heading(ui, "Test Heading");
    const char* const steps[3] = {"Step 1", "Step 2", "Step 3"};
    ithaca_gui_ui_step_header(ui, "steps", steps, 3, 1);

    int32_t action = 0;
    int32_t closed = 0;
    ithaca_gui_ui_diagnostic_banner(ui, "danger", ITHACA_GUI_DIAG_DANGER_LOCKED, "SECURITY",
                                    "Verification required", "Verify", 1, &action, &closed);
    if (action) ++state->action_clicks;
    CHECK(closed == 0);

    ithaca_gui_buffer new_val = {nullptr, 0};
    int32_t changed = 0;
    if (ithaca_gui_ui_input_text(ui, "name_input", state->text.c_str(), "Enter name", &new_val, &changed) == ITHACA_GUI_OK &&
        changed != 0) {
        state->text.assign(reinterpret_cast<const char*>(new_val.data), new_val.size);
        ithaca_gui_buffer_free(&new_val);
    }

    ithaca_gui_ui_checkbox(ui, "agree", "Agree", &state->checked);
    ithaca_gui_ui_slider_float(ui, "vol", "Volume", &state->slider, 0.f, 1.f, "%.2f");

    const char* const tabs[2] = {"Main", "Extra"};
    ithaca_gui_ui_tabs(ui, "tabs", tabs, 2, &state->tab);

    ithaca_gui_ui_row_begin(ui, -1.f);
    if (ithaca_gui_ui_primary_button(ui, "confirm_btn", "Confirm") != 0) {
        ++state->clicks;
    }
    ithaca_gui_ui_danger_button(ui, "cancel_btn", "Cancel");
    ithaca_gui_ui_row_end(ui);

    ithaca_gui_ui_qr_code(ui, "qr_box", "https://example.org/qr", 140.f);
}

void clickWidget(ithaca_gui_host* host, const char* id) {
    ithaca_gui_box box{};
    int32_t found = 0;
    REQUIRE(ithaca_gui_host_last_box(host, id, &box, &found) == ITHACA_GUI_OK);
    REQUIRE(found == 1);
    const float cx = box.x + box.w * 0.5f;
    const float cy = box.y + box.h * 0.5f;
    int32_t running = 0;
    REQUIRE(ithaca_gui_host_inject_mouse_move(host, cx, cy) == ITHACA_GUI_OK);
    REQUIRE(ithaca_gui_host_frame(host, &running) == ITHACA_GUI_OK);
    REQUIRE(ithaca_gui_host_inject_mouse_button(host, ITHACA_GUI_MOUSE_LEFT, 1) == ITHACA_GUI_OK);
    REQUIRE(ithaca_gui_host_frame(host, &running) == ITHACA_GUI_OK);
    REQUIRE(ithaca_gui_host_inject_mouse_button(host, ITHACA_GUI_MOUSE_LEFT, 0) == ITHACA_GUI_OK);
    REQUIRE(ithaca_gui_host_frame(host, &running) == ITHACA_GUI_OK);
    REQUIRE(ithaca_gui_host_frame(host, &running) == ITHACA_GUI_OK);
}

}  // namespace

TEST_CASE("gui_c: C11 header check, motivy a samostatny QR koder") {
    CHECK(ithaca_gui_c_header_check() == ITHACA_GUI_API_VERSION);
    CHECK(ithaca_gui_theme_count() >= 14);

    CHECK(ithaca_gui_set_theme("terracotta_dark") == ITHACA_GUI_OK);
    CHECK(std::string(ithaca_gui_current_theme()) == "terracotta_dark");
    CHECK(ithaca_gui_is_dark_theme() == 1);

    CHECK(ithaca_gui_set_theme("terracotta_light") == ITHACA_GUI_OK);
    CHECK(std::string(ithaca_gui_current_theme()) == "terracotta_light");
    CHECK(ithaca_gui_is_dark_theme() == 0);

    CHECK(ithaca_gui_set_theme("nonexistent_theme") == ITHACA_GUI_INVALID_ARGUMENT);
    ithaca_gui_buffer err = {nullptr, 0};
    REQUIRE(ithaca_gui_last_error(&err) == ITHACA_GUI_OK);
    CHECK(err.size > 0);
    ithaca_gui_buffer_free(&err);

    int32_t qr_size = 0;
    ithaca_gui_buffer qr_buf = {nullptr, 0};
    REQUIRE(ithaca_gui_encode_qr("hello-qr", 8, ITHACA_GUI_QR_ECC_AUTO, &qr_size, &qr_buf) == ITHACA_GUI_OK);
    CHECK(qr_size == 21);
    CHECK(qr_buf.size == static_cast<size_t>(qr_size * qr_size));
    ithaca_gui_buffer_free(&qr_buf);

    ithaca_gui_set_theme("n1");
}

TEST_CASE("gui_c: bezokenni AppHost, klik na tlacitko, vstup textu a citliva schranka") {
    TestState state;
    ithaca_gui_app_config cfg;
    ithaca_gui_app_config_init(&cfg);
    cfg.app_id = "ithaca-gui-c-test";
    cfg.headless = 1;
    cfg.remember_window = 0;
    cfg.theme = "terracotta_dark";

    ithaca_gui_host* host = nullptr;
    REQUIRE(ithaca_gui_host_open(&cfg, &onDraw, &onFrame, &state, &host) == ITHACA_GUI_OK);
    REQUIRE(host != nullptr);

    int32_t running = 0;
    REQUIRE(ithaca_gui_host_frame(host, &running) == ITHACA_GUI_OK);
    CHECK(running == 1);
    CHECK(state.frames == 1);

    //DangerLocked nesmi mit close tlacitko, ale ma action tlacitko.
    ithaca_gui_box box{};
    int32_t found = 0;
    REQUIRE(ithaca_gui_host_last_box(host, "danger/close", &box, &found) == ITHACA_GUI_OK);
    CHECK(found == 0);
    clickWidget(host, "danger/action");
    CHECK(state.action_clicks == 1);

    // Klik na tlacitko v radku.
    clickWidget(host, "confirm_btn");
    CHECK(state.clicks == 1);

    // Klik do textoveho pole a vlozeni textu.
    clickWidget(host, "name_input");
    REQUIRE(ithaca_gui_host_inject_text(host, "-ok") == ITHACA_GUI_OK);
    REQUIRE(ithaca_gui_host_frame(host, &running) == ITHACA_GUI_OK);
    REQUIRE(ithaca_gui_host_frame(host, &running) == ITHACA_GUI_OK);
    CHECK(state.text.find("-ok") != std::string::npos);

    // Citliva schranka s automatickym vymazanim.
    REQUIRE(ithaca_gui_host_set_sensitive_clipboard(host, "c-secret", 35) == ITHACA_GUI_OK);
    ithaca_gui_buffer clip = {nullptr, 0};
    REQUIRE(ithaca_gui_host_get_clipboard(host, &clip) == ITHACA_GUI_OK);
    CHECK(std::string(reinterpret_cast<const char*>(clip.data), clip.size) == "c-secret");
    ithaca_gui_buffer_free(&clip);

    for (int i = 0; i < 4; ++i) REQUIRE(ithaca_gui_host_frame(host, &running) == ITHACA_GUI_OK);
    REQUIRE(ithaca_gui_host_get_clipboard(host, &clip) == ITHACA_GUI_OK);
    CHECK(clip.size == 0);
    ithaca_gui_buffer_free(&clip);

    REQUIRE(ithaca_gui_host_close(host) == ITHACA_GUI_OK);
    ithaca_gui_host_free(host);
    ithaca_gui_set_theme("n1");
}

TEST_CASE("gui_c: systemova integrace bez okna - notifikace nepodporovana, udalosti pres frontu") {
    TestState state;
    ithaca_gui_app_config cfg;
    ithaca_gui_app_config_init(&cfg);
    cfg.app_id = "ithaca-gui-c-system-test";
    cfg.headless = 1;
    cfg.remember_window = 0;
    ithaca_gui_host* host = nullptr;
    REQUIRE(ithaca_gui_host_open(&cfg, &onDraw, &onFrame, &state, &host) == ITHACA_GUI_OK);

    CHECK(ithaca_gui_host_show_notification(host, "n1", "Titulek", "text", ITHACA_GUI_NOTIFY_GENERIC, "", "") ==
          ITHACA_GUI_UNSUPPORTED);
    CHECK(ithaca_gui_host_show_notification(host, "n1", "Titulek", "text", 3, nullptr, nullptr) == ITHACA_GUI_INVALID_ARGUMENT);
    uint64_t idle = 0;
    CHECK(ithaca_gui_host_user_idle_ms(host, &idle) == ITHACA_GUI_UNSUPPORTED);
    CHECK(ithaca_gui_host_user_idle_ms(host, nullptr) == ITHACA_GUI_INVALID_ARGUMENT);
    int32_t locked = -1;
    CHECK(ithaca_gui_host_session_locked(host, &locked) == ITHACA_GUI_UNSUPPORTED);

    int32_t kind = -1;
    ithaca_gui_buffer id = {nullptr, 0};
    CHECK(ithaca_gui_host_next_system_event(host, &kind, &id) == ITHACA_GUI_NOT_FOUND);
    CHECK(ithaca_gui_host_inject_system_event(host, 8, nullptr) == ITHACA_GUI_INVALID_ARGUMENT);
    REQUIRE(ithaca_gui_host_inject_system_event(host, ITHACA_GUI_EVENT_TRAY_ITEM_SELECTED, "quit") == ITHACA_GUI_OK);
    REQUIRE(ithaca_gui_host_inject_system_event(host, ITHACA_GUI_EVENT_SESSION_LOCKED, nullptr) == ITHACA_GUI_OK);
    int32_t running = 0;
    REQUIRE(ithaca_gui_host_frame(host, &running) == ITHACA_GUI_OK);

    REQUIRE(ithaca_gui_host_next_system_event(host, &kind, &id) == ITHACA_GUI_OK);
    CHECK(kind == ITHACA_GUI_EVENT_TRAY_ITEM_SELECTED);
    CHECK(std::string(reinterpret_cast<const char*>(id.data), id.size) == "quit");
    ithaca_gui_buffer_free(&id);
    REQUIRE(ithaca_gui_host_next_system_event(host, &kind, &id) == ITHACA_GUI_OK);
    CHECK(kind == ITHACA_GUI_EVENT_SESSION_LOCKED);
    CHECK(id.size == 0);
    CHECK(ithaca_gui_host_session_locked(host, &locked) == ITHACA_GUI_OK);
    CHECK(locked == 1);
    CHECK(ithaca_gui_host_set_window_visible(host, 0) == ITHACA_GUI_OK);

    // Fronta je omezena: starsi udalosti se zahodi.
    for (int i = 0; i < ITHACA_GUI_SYSTEM_EVENT_QUEUE_MAX + 10; ++i) {
        REQUIRE(ithaca_gui_host_inject_system_event(host, ITHACA_GUI_EVENT_WINDOW_FOCUS_LOST, nullptr) == ITHACA_GUI_OK);
    }
    REQUIRE(ithaca_gui_host_frame(host, &running) == ITHACA_GUI_OK);
    int count = 0;
    while (ithaca_gui_host_next_system_event(host, &kind, &id) == ITHACA_GUI_OK) {
        ithaca_gui_buffer_free(&id);
        ++count;
    }
    CHECK(count == ITHACA_GUI_SYSTEM_EVENT_QUEUE_MAX);

    ithaca_gui_host_free(host);
}
