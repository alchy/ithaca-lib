// @component apssh_c
// @purpose   Rozsireni C API v jine sdilene knihovne nad stejnymi objekty: prevod chyb a bufferu jako u apssh_*, zarizeni za apssh_device a vazba zavislych objektu (zavrou se pred apssh_device_free).
// @depends   core, apssh_device
// @thread    any
//
// Pro aplikace, ktere staveji vlastni sdilenou knihovnu z C API knihovny (cil ithaca::apssh_c,
// objektova knihovna) a pridavaji do ni sve funkce - napr. apchat (chat nad protokolem ap): jeho
// funkce berou apssh_device* a vraceji chyby a buffery stejne jako apssh_* (apssh_last_error,
// apssh_buffer_free), takze nad nimi funguje i balicek Pythonu apssh.
//
//   int32_t apchat_open(apssh_device* device, apchat** out) {
//       return ithaca::apssh::c_extension::guardedCall([&]() -> ithaca::Status {
//           ithaca::apssh::device::Device* target = ithaca::apssh::c_extension::deviceOf(device);
//           ...
//       });
//   }
//
// Zavisly objekt (sluzba nad zarizenim) se zaregistruje ve vazbe zarizeni (linkOf): apssh_device_free
// pod zamkem vazby nastavi alive = false a zavola vsechna `closers`; pak teprve zarizeni zanikne.
// Uvolneni zavisleho objektu bere stejny zamek, takze se s apssh_device_free nepotka.
#pragma once

#include <ithaca/apssh/apssh_c.h>
#include <ithaca/apssh/device/device.h>
#include <ithaca/core/result.h>

#include <nlohmann/json.hpp>

#include <cstdint>
#include <exception>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <string_view>

namespace ithaca::apssh::c_extension {

using Json = nlohmann::json;

// Zapamatuje text chyby pro apssh_last_error (vlakno volajiciho) a vrati kod APSSH_*.
int32_t finishCall(const Status& status);

// Spusti telo funkce C API; zadna vyjimka neprojde pres hranici.
template <typename Body>
int32_t guardedCall(Body&& body) noexcept {
    try {
        return finishCall(body());
    } catch (const std::exception& error) {
        try {
            return finishCall(makeError(ErrorCode::Internal, std::string("unexpected exception: ") + error.what()));
        } catch (...) {
            return APSSH_INTERNAL;
        }
    } catch (...) {
        return APSSH_INTERNAL;
    }
}

// Naplni buffer (uvolnuje apssh_buffer_free). Chyba: InvalidArgument (NULL), Internal.
Status giveBytes(apssh_buffer* out, const uint8_t* data, size_t size);
Status giveText(apssh_buffer* out, std::string_view text);
Status giveJson(apssh_buffer* out, const Json& value);   // UTF-8, neplatne bajty nahrazene
void   resetBuffer(apssh_buffer* out) noexcept;

// Vazba zarizeni na zavisle objekty.
struct DeviceLink {
    std::mutex                                 mutex;
    bool                                       alive = true;   // false = apssh_device_free uz probehlo
    uint64_t                                   next = 1;
    std::map<uint64_t, std::function<void()>>  closers;        // klic = token z pridani
};

// Zarizeni za objektem; nullptr pro NULL.
device::Device* deviceOf(apssh_device* device) noexcept;
// Vazba zarizeni (zije dele nez zarizeni, dokud ji nekdo drzi); nullptr pro NULL.
std::shared_ptr<DeviceLink> linkOf(apssh_device* device) noexcept;

}  // namespace ithaca::apssh::c_extension
