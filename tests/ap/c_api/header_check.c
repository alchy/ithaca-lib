// @component apssh_c-tests
// @purpose   Overeni, ze hlavicka apssh_c.h jde prelozit cistym C a ze kody chyb maji ocekavane hodnoty.
// @depends   apssh_c
#include <ithaca/apssh/apssh_c.h>

// Vraci verzi rozhrani prectenou volanim z C; 0 = neco nesouhlasi.
unsigned int apssh_c_header_check(void) {
    apssh_buffer buffer = {0, 0};
    if (APSSH_OK != 0 || APSSH_VERIFICATION_FAILED != 11) return 0;
    if (apssh_last_error(&buffer) != APSSH_OK) return 0;
    apssh_buffer_free(&buffer);
    return apssh_api_version();
}
