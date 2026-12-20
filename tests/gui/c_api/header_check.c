// @component gui_c-tests
// @purpose   Overeni, ze hlavicku gui_c.h prelozi cisty C11 prekladac a ze zakladni volani vraceji ocekavanou verzi a stav.
// @depends   gui_c
#include <ithaca/gui/gui_c.h>

unsigned int ithaca_gui_c_header_check(void) {
    ithaca_gui_buffer buffer = {0, 0};
    ithaca_gui_app_config cfg;
    ithaca_gui_app_config_init(&cfg);
    if (ITHACA_GUI_OK != 0 || ITHACA_GUI_VERIFICATION_FAILED != 11) return 0;
    if (cfg.width <= 0 || cfg.height <= 0) return 0;
    if (ITHACA_GUI_EVENT_NOTIFICATION_CLICKED != 7 || ITHACA_GUI_NOTIFY_GENERIC != 2) return 0;
    if (ithaca_gui_last_error(&buffer) != ITHACA_GUI_OK) return 0;
    ithaca_gui_buffer_free(&buffer);
    return ithaca_gui_api_version();
}
