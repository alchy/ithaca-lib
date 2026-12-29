// @component ap_c-tests
// @purpose   Overeni, ze core/c_buffer.h, crypto/c_device_keys.h a ap_c.h jdou v cistem C includovat v poradi c_buffer.h + c_device_keys.h, pak ap_c.h (opacne poradi kryje test_ap_c.cpp) a ze typy ap_buffer i ap_device_keys_callbacks jsou jedine.
// @depends   core, crypto, ap_c
#include <ithaca/core/c_buffer.h>
#include <ithaca/crypto/c_device_keys.h>
#include <ithaca/ap/ap_c.h>

// Vraci 1, kdyz buffer z c_buffer.h a vtable z c_device_keys.h jdou predat funkcim z ap_c.h; 0 = neco nesouhlasi.
int ap_c_header_order_check(void) {
    ap_buffer buffer = {0, 0};
    ap_device_keys_callbacks callbacks = {0};
    ap_device_keys* keys = 0;
    if (ap_last_error(&buffer) != AP_OK) return 0;
    ap_buffer_free(&buffer);
    if (ap_device_keys_from_callbacks(&callbacks, &keys) != AP_INVALID_ARGUMENT) return 0;
    return AP_VERIFICATION_FAILED == 11 && ITHACA_AP_BUFFER_DEFINED == 1 && ITHACA_AP_DEVICE_KEYS_CALLBACKS_DEFINED == 1;
}
