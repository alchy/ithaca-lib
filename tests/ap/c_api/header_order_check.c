// @component ap_c-tests
// @purpose   Overeni, ze core/c_buffer.h a ap_c.h jdou v cistem C includovat v poradi c_buffer.h, pak ap_c.h (opacne poradi kryje test_ap_c.cpp) a ze typ ap_buffer je jeden.
// @depends   core, ap_c
#include <ithaca/core/c_buffer.h>
#include <ithaca/ap/ap_c.h>

// Vraci 1, kdyz buffer z c_buffer.h jde predat funkci z ap_c.h; 0 = neco nesouhlasi.
int ap_c_header_order_check(void) {
    ap_buffer buffer = {0, 0};
    if (ap_last_error(&buffer) != AP_OK) return 0;
    ap_buffer_free(&buffer);
    return AP_VERIFICATION_FAILED == 11 && ITHACA_AP_BUFFER_DEFINED == 1;
}
