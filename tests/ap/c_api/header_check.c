// @component ap_c-tests
// @purpose   Overeni, ze hlavicka ap_c.h jde prelozit cistym C a ze kody chyb maji ocekavane hodnoty.
// @depends   ap_c
#include <ithaca/ap/ap_c.h>

// Vraci verzi rozhrani prectenou volanim z C; 0 = neco nesouhlasi.
unsigned int ap_c_header_check(void) {
    ap_buffer buffer = {0, 0};
    if (AP_OK != 0 || AP_VERIFICATION_FAILED != 11) return 0;
    if (ap_last_error(&buffer) != AP_OK) return 0;
    ap_buffer_free(&buffer);
    return ap_api_version();
}
