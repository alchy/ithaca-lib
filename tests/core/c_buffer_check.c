// @component core-tests
// @purpose   Overeni, ze hlavicka core/c_buffer.h jde prelozit cistym C (bez ap_c.h) a ze kody AP_* maji ocekavane hodnoty.
// @depends   core
#include <ithaca/core/c_buffer.h>

// 1 = hlavicka je v C pouzitelna a cisla sedi; 0 = neco nesouhlasi.
int ithaca_c_buffer_check(void) {
    ap_buffer buffer = {0, 0};
    if (buffer.data != 0 || buffer.size != 0) return 0;
    if (AP_OK != 0 || AP_INVALID_ARGUMENT != 1 || AP_INTERNAL != 10 || AP_VERIFICATION_FAILED != 11) return 0;
    return ITHACA_AP_BUFFER_DEFINED;
}
