// @component core
// @purpose   Implementace funkci vracejicich verzi knihovny.
// @depends   -
// @thread    any
#include <ithaca/core/version.h>

// Dvoukrokove makro: nejdriv se rozvine hodnota (napr. 0), pak se z ni udela retezec ("0").
#define ITHACA_LIB_STRINGIFY_STEP(value) #value
#define ITHACA_LIB_STRINGIFY(value) ITHACA_LIB_STRINGIFY_STEP(value)

namespace ithaca::core {

const char* versionString() noexcept {
    return ITHACA_LIB_STRINGIFY(ITHACA_LIB_VERSION_MAJOR) "."
           ITHACA_LIB_STRINGIFY(ITHACA_LIB_VERSION_MINOR) "."
           ITHACA_LIB_STRINGIFY(ITHACA_LIB_VERSION_PATCH);
}

int versionMajor() noexcept { return ITHACA_LIB_VERSION_MAJOR; }
int versionMinor() noexcept { return ITHACA_LIB_VERSION_MINOR; }
int versionPatch() noexcept { return ITHACA_LIB_VERSION_PATCH; }

}  // namespace ithaca::core
