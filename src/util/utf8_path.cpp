// @component util
// @purpose   Overeni, ze proces pracuje s uzkymi retezci v UTF-8 (Windows: manifest).
// @depends   -
// @thread    any
#include <ithaca/util/utf8_path.h>

#if defined(_WIN32)
// Jedina funkce z Windows API; deklarace primo, aby se sem netahal cely <windows.h>.
extern "C" __declspec(dllimport) unsigned int __stdcall GetACP(void);
#endif

namespace ithaca::util {

bool processIsUtf8() noexcept {
#if defined(_WIN32)
    return GetACP() == 65001u;   // 65001 = kodova stranka UTF-8
#else
    return true;
#endif
}

}  // namespace ithaca::util
