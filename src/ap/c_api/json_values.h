// @component apssh_c
// @purpose   Prevod hodnot ridiciho spojeni (udalosti, prikazy, vysledky, oznameni, konfigurace) mezi typy C++ a JSON pro C API.
// @depends   core, apssh_control
// @thread    any
//
// Vnitrni hlavicka C API (neinstaluje se). Bajty jsou v JSON hex malymi pismeny; neznamy klic
// ve vstupnim objektu je chyba. Zadna funkce nevyhazuje vyjimku.
#pragma once

#include <ithaca/apssh/control/control_client.h>
#include <ithaca/apssh/control/control_server.h>
#include <ithaca/core/result.h>

#include <nlohmann/json.hpp>

#include <array>
#include <cstdint>
#include <set>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace ithaca::apssh::c_api {

using Json = nlohmann::json;

// Hex malymi pismeny.
std::string hexOf(crypto::ByteView bytes);

// Rozebere text JSON na objekt. Chyba: InvalidArgument (neni to JSON objekt v UTF-8).
Result<Json> parseObject(crypto::ByteView text, const char* what);

// Cteni objektu JSON s kontrolou typu a neznamych klicu. Prvni chyba se zapamatuje, dalsi cteni
// pak vraci vychozi hodnoty; vysledek da finish().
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

// ---- Hodnoty -> JSON ----
Json deviceInfoJson(const control::DeviceInfo& info);
Json pendingJson(const control::Pending& pending);
Json clientEventJson(const control::ClientEvent& event);
Json sessionEventJson(const control::SessionEvent& event);
Json commandJson(const control::ServerCommand& command);
// `outgoing_is_device`: true u automatu zarizeni (odchozi zpravy posila zarizeni), false u automatu relay.
Json wireMessagesJson(const std::vector<control::WireMessage>& messages, bool outgoing_is_device);
// Jmeno duvodu konce spojeni pro API ("none", "handshake_failed", jinak jako v katalogu logu).
const char* closeReasonText(control::CloseReason reason) noexcept;

// ---- JSON -> hodnoty ---- (vsechny: Chyba InvalidArgument)
Result<control::DeviceInfo>    deviceInfoFromJson(const Json& value);
Result<control::Pending>       pendingFromJson(const Json& value);
Result<control::CommandResult> commandResultFromJson(const Json& value);
Result<control::Notification>  notificationFromJson(const Json& value);
Status timingFromJson(const Json& value, control::ControlTiming& timing);
Status protocolVersionsFromJson(const Json& value, std::vector<uint16_t>& versions);
// Duvod konce transportu ridiciho spojeni: "peer", "network", "protocol".
Result<control::CloseReason>   transportCloseReason(std::string_view name);
// Duvod konce datove nohy: navic "token_invalid" (kod 4001) a "pair_timeout" (kod 4002).
Result<control::CloseReason>   legCloseReason(std::string_view name);
Result<control::ByeReason>     byeReasonFromName(std::string_view name);
// Udalost automatu, ze ktere vznika relace: "connect_accepted" (volajici) nebo
// "incoming_session_received" (cil) tak, jak ji vydal clientEventJson.
using SessionRequest = std::variant<control::ConnectAccepted, control::IncomingSessionReceived>;
Result<SessionRequest>         sessionRequestFromJson(const Json& value);

}  // namespace ithaca::apssh::c_api
