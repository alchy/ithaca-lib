// @component ap_c
// @purpose   Rozsireni C API v jine sdilene knihovne nad stejnymi objekty: prevod chyb a bufferu jako u ap_*, cteni parametru JSON (ObjectReader), zarizeni za ap_device, vazba zavislych objektu (zavrou se pred ap_device_free) a adapter klicu zarizeni nad C zpetnymi volanimi.
// @depends   core, crypto, ap_device
// @thread    any
//
// Pro aplikace, ktere staveji vlastni sdilenou knihovnu z C API knihovny (cil ithaca::ap_c,
// objektova knihovna) a pridavaji do ni sve funkce - napr. chat nad protokolem ap: jeho
// funkce berou ap_device* a vraceji chyby a buffery stejne jako ap_* (ap_last_error,
// ap_buffer_free), takze nad nimi funguje i balicek Pythonu ap.
//
//   int32_t app_open(ap_device* device, app_handle** out) {
//       return ithaca::ap::c_extension::guardedCall([&]() -> ithaca::Status {
//           ithaca::ap::device::Device* target = ithaca::ap::c_extension::deviceOf(device);
//           ...
//       });
//   }
//
// Zavisly objekt (sluzba nad zarizenim) se zaregistruje ve vazbe zarizeni (linkOf): ap_device_free
// pod zamkem vazby nastavi alive = false a zavola vsechna `closers`; pak teprve zarizeni zanikne.
// Uvolneni zavisleho objektu bere stejny zamek, takze se s ap_device_free nepotka.
#pragma once

#include <ithaca/ap/ap_c.h>
#include <ithaca/ap/device/device.h>
#include <ithaca/core/result.h>
#include <ithaca/crypto/device_keys.h>

#include <nlohmann/json.hpp>

#include <array>
#include <cstdint>
#include <exception>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace ithaca::ap::c_extension {

using Json = nlohmann::json;

// Zapamatuje text chyby pro ap_last_error (vlakno volajiciho) a vrati kod AP_*.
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
            return AP_INTERNAL;
        }
    } catch (...) {
        return AP_INTERNAL;
    }
}

// Naplni buffer (uvolnuje ap_buffer_free). Chyba: InvalidArgument (NULL), Internal.
Status giveBytes(ap_buffer* out, const uint8_t* data, size_t size);
Status giveText(ap_buffer* out, std::string_view text);
Status giveJson(ap_buffer* out, const Json& value);   // UTF-8, neplatne bajty nahrazene
void   resetBuffer(ap_buffer* out) noexcept;

// ---- Cteni parametru JSON (stejna pravidla jako ap_*) ----

// Hex malymi pismeny.
std::string hexOf(std::span<const uint8_t> bytes);

// Rozebere text JSON na objekt. Chyba: InvalidArgument (neni to JSON objekt v UTF-8).
Result<Json> parseObject(std::span<const uint8_t> text, const char* what);

// Cteni objektu JSON s kontrolou typu a neznamych klicu. Prvni chyba se zapamatuje, dalsi cteni
// pak vraci vychozi hodnoty; vysledek da finish(). Bajty jsou v JSON hex malymi pismeny.
class ObjectReader {
public:
    ObjectReader(const Json& value, std::string what);

    bool has(const char* key) const;
    std::string text(const char* key);
    std::string textOr(const char* key, std::string fallback);
    uint64_t    number(const char* key);
    uint64_t    numberOr(const char* key, uint64_t fallback);
    bool        booleanOr(const char* key, bool fallback);
    std::vector<uint8_t> bytes(const char* key);
    std::vector<uint8_t> bytesOr(const char* key);              // chybi nebo null = prazdne
    template <size_t N>
    std::array<uint8_t, N> fixed(const char* key) {
        std::array<uint8_t, N> out{};
        copyFixed(key, out.data(), N, true);
        return out;
    }
    // Chybi nebo null = false (out se nemeni).
    template <size_t N>
    bool optionalFixed(const char* key, std::array<uint8_t, N>& out) { return copyFixed(key, out.data(), N, false); }
    // Vnoreny objekt nebo pole; nullptr = chybi nebo null.
    const Json* object(const char* key);
    const Json* array(const char* key);

    void   fail(const std::string& message);
    bool   failed() const noexcept { return !error_.empty(); }
    // Chyba: InvalidArgument (spatny typ, chybejici klic, klic navic).
    Status finish();

private:
    const Json* take(const char* key, bool required);
    bool        copyFixed(const char* key, uint8_t* out, size_t size, bool required);

    const Json*           value_ = nullptr;
    std::string           what_;
    std::set<std::string> seen_;
    std::string           error_;
};

// Vazba zarizeni na zavisle objekty.
struct DeviceLink {
    std::mutex                                 mutex;
    bool                                       alive = true;   // false = ap_device_free uz probehlo
    uint64_t                                   next = 1;
    std::map<uint64_t, std::function<void()>>  closers;        // klic = token z pridani
};

// ---- Klice zarizeni nad C zpetnymi volanimi ----

// Adapter crypto::DeviceKeys nad tabulkou ap_device_keys_callbacks (HW uloziste: Keystore, Secure
// Enclave, TPM) - stejny, jaky pouziva ap_device_open_with_keys. Pro vlastni C funkce aplikace, ktere
// prijimaji ap_device_keys_callbacks a otviraji Device samy (Device::Options::device_keys).
// Hned zavola signing_public_key a agreement_public_key a overi body P-256; `out_key_store_name`
// = jmeno z key_store_name, jinak "external" (pro Device::Options::external_key_store_name).
// Adapter je NEOZBROJENY: callbacks->destroy(user_data) se pri jeho zaniku zavola jen tehdy, kdyz
// volajici predtim zavolal `out_arm()` - to se dela az po uspesnem dokonceni otevirani. Kdyz
// otevirani selze, destroy se nezavola a user_data uklidi volajici (stejne pravidlo jako ap_*).
// Tabulka se kopiruje; podpis se normalizuje na low-S, docasne citlive buffery se nuluji.
// Chyba: InvalidArgument (NULL, chybi povinne volani, neplatny verejny klic), Device (zpetne
// volani vratilo chybu). Vlakno: libovolne; adapter smi volat vice vlaken, pokud to snese user_data.
Result<std::shared_ptr<crypto::DeviceKeys>> makeCallbackDeviceKeys(const ap_device_keys_callbacks* callbacks,
                                                                   std::string& out_key_store_name,
                                                                   std::function<void()>& out_arm);

// Zarizeni za objektem; nullptr pro NULL.
device::Device* deviceOf(ap_device* device) noexcept;
// Vazba zarizeni (zije dele nez zarizeni, dokud ji nekdo drzi); nullptr pro NULL.
std::shared_ptr<DeviceLink> linkOf(ap_device* device) noexcept;

}  // namespace ithaca::ap::c_extension
