/* @component cb11_c-tests
 * @purpose   Overeni, ze hlavicku cb11_c.h lze prelozit v cistem C11 bez C++ rozsireni.
 * @depends   cb11_c
 * @thread    any
 */
#include <ithaca/cb11/cb11_c.h>

uint32_t cb11_test_c_header_abi(void) {
    return cb11_abi_version();
}
