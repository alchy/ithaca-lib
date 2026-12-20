// @component core
// @purpose   Spolecny tvar pameti a kodu chyb pro plocha C rozhrani (ap_buffer, AP_*) bez zavislosti na protokolu ap; v C++ pomocnici pro plneni a uvolneni bufferu a prevod ErrorCode na AP_*.
// @depends   -
// @thread    any
//
// Pro knihovny, ktere vystavuji vlastni C ABI (napr. enklava, aplikacni jadro) a nechteji kvuli
// jednomu typu a cislum chyb includovat cele ap_c.h. Tvar je TOTOZNY s ap_c.h: obe hlavicky smi
// byt v jednom prekladu v libovolnem poradi (ap_buffer se definuje jednou - straz
// ITHACA_AP_BUFFER_DEFINED; makra AP_* jsou v obou souborech shodna, coz C i C++ dovoli).
//
// Pravidla bufferu: pamet alokuje knihovna, ktera buffer naplnila, a uvolnuje ji jeji vlastni
// funkce *_buffer_free (v libap je to ap_buffer_free). Pomocnici nize alokuji pres malloc; knihovna,
// ktera je pouziva, ma vystavit uvolnovaci funkci, ktera vola releaseCBuffer (stejny alokator).
//
// Cista C cast je podmnozina C11 bez maker s parametry; jde prelozit i cistym C.
#ifndef ITHACA_CORE_C_BUFFER_H
#define ITHACA_CORE_C_BUFFER_H

#include <stddef.h>
#include <stdint.h>

// Kody chyb C rozhrani (shodne s ithaca::ErrorCode a s ap_c.h).
#define AP_OK 0
#define AP_INVALID_ARGUMENT 1
#define AP_NOT_FOUND 2
#define AP_IO 3
#define AP_FORMAT 4
#define AP_UNSUPPORTED 5
#define AP_BUSY 6
#define AP_CANCELLED 7
#define AP_TIMEOUT 8
#define AP_DEVICE 9
#define AP_INTERNAL 10
#define AP_VERIFICATION_FAILED 11

#ifndef ITHACA_AP_BUFFER_DEFINED
#define ITHACA_AP_BUFFER_DEFINED 1
// Pamet vracena knihovnou. Uvolnuje ji funkce knihovny, ktera ji naplnila.
typedef struct ap_buffer {
    uint8_t* data;
    size_t   size;
} ap_buffer;
#endif

#ifdef __cplusplus

#include <ithaca/core/result.h>

#include <cstdlib>
#include <cstring>
#include <string_view>

namespace ithaca {

// Kod AP_* pro ErrorCode (cisla jsou shodna; neznamy kod = AP_INTERNAL). Vlakno: libovolne, RT-SAFE.
inline int32_t cResultCode(ErrorCode code) noexcept {
    const auto value = static_cast<int32_t>(code);
    return value >= AP_OK && value <= AP_VERIFICATION_FAILED ? value : AP_INTERNAL;
}

// Vynuluje buffer na {NULL, 0} bez uvolneni (vystupni buffer pred volanim). NULL je dovoleny.
// Vlakno: libovolne. Chybu nehlasi.
inline void resetCBuffer(ap_buffer* out) noexcept {
    if (out == nullptr) return;
    out->data = nullptr;
    out->size = 0;
}

// Naplni buffer kopii dat (malloc; prazdna data = platny ukazatel a size 0). Pri chybe buffer
// zustane {NULL, 0}. Chyba: InvalidArgument (out je NULL, data NULL s nenulovou delkou),
// Internal (nedostatek pameti). Vlakno: libovolne mimo RT.
inline Status fillCBuffer(ap_buffer* out, const uint8_t* data, size_t size) {
    if (out == nullptr) return makeError(ErrorCode::InvalidArgument, "output buffer is NULL");
    resetCBuffer(out);
    if (data == nullptr && size != 0) return makeError(ErrorCode::InvalidArgument, "data is NULL with non-zero size");
    auto* memory = static_cast<uint8_t*>(std::malloc(size == 0 ? 1 : size));
    if (memory == nullptr) return makeError(ErrorCode::Internal, "out of memory");
    if (size != 0) std::memcpy(memory, data, size);
    out->data = memory;
    out->size = size;
    return okStatus();
}

// Text bez koncove nuly (size = delka textu). Chyby jako fillCBuffer.
inline Status fillCBuffer(ap_buffer* out, std::string_view text) {
    return fillCBuffer(out, reinterpret_cast<const uint8_t*>(text.data()), text.size());
}

// Prepise obsah nulami (nejde vypustit optimalizaci), uvolni pamet a vrati buffer na {NULL, 0}.
// Pro buffery naplnene fillCBuffer. NULL i prazdny buffer jsou dovolene. Vlakno: libovolne mimo RT.
inline void releaseCBuffer(ap_buffer* buffer) noexcept {
    if (buffer == nullptr) return;
    if (buffer->data != nullptr) {
        volatile uint8_t* bytes = buffer->data;
        for (size_t index = 0; index < buffer->size; ++index) bytes[index] = 0;
    }
    std::free(buffer->data);
    resetCBuffer(buffer);
}

}  // namespace ithaca

#endif  // __cplusplus

#endif  // ITHACA_CORE_C_BUFFER_H
