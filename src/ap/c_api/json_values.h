// @component ap_c
// @purpose   Prevod hodnot ridiciho spojeni (udalosti, prikazy, vysledky, oznameni, konfigurace) mezi typy C++ a JSON pro C API.
// @depends   core, ap_control
// @thread    any
//
// Vnitrni hlavicka C API (neinstaluje se). Bajty jsou v JSON hex malymi pismeny; neznamy klic
// ve vstupnim objektu je chyba. Zadna funkce nevyhazuje vyjimku.
#pragma once

#include <ithaca/ap/ap_c_extension.h>
#include <ithaca/ap/control/control_client.h>
#include <ithaca/ap/control/control_server.h>
#include <ithaca/core/result.h>

#include <nlohmann/json.hpp>

#include <array>
#include <cstdint>
#include <set>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace ithaca::ap::c_api {

using Json = nlohmann::json;

// Cteni JSON (hexOf, parseObject, ObjectReader) je verejna cast rozsireni (ap_c_extension.h).
using c_extension::hexOf;
using c_extension::ObjectReader;
using c_extension::parseObject;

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
// Verze 2: zretezena 16B id polozek schranky (1..64 kusu overi automat) a jmeno platformy push.
Result<std::vector<control::MailboxItemId>> mailboxItemIds(const uint8_t* data, size_t size);
Result<control::PushPlatform>               pushPlatformArg(const char* platform);

}  // namespace ithaca::ap::c_api
