// @component ap_device
// @purpose   Zkouska prime cesty mezi dvema pocitaci uctu: vymena adres sifrovanou relaci a oslovovani UDP.
// @depends   net
// @thread    any
//
// Aplikace `punch`. Volajici posle svuj nahodny token a adresy, volany odpovi svymi adresami; pak obe
// strany soucasne posilaji zkusebni UDP pakety. Data po prime ceste zatim netecou - jde jen o
// zjisteni, jestli by to slo. Ramec: delka (2 B) || deterministicke CBOR
//   {"type": "punch", "candidates": [ {"address": bytes 4, "port": uint} ], ? "token": bytes 16}
// Vnejsi adresu zjistuje kazda strana u STUN sveho relay (port UDP 3478).
#pragma once

#include <ithaca/ap/device/device.h>
#include <ithaca/net/punch.h>

#include <optional>
#include <string>
#include <vector>

namespace ithaca::ap::device {

inline constexpr const char* kPunchApplication = "punch";

struct PunchReport {
    std::string                error;              // prazdne = zkouska probehla
    std::vector<net::Endpoint> mine;               // nase adresy (mistni a vnejsi)
    std::vector<net::Endpoint> theirs;             // adresy protejsku
    std::optional<net::Endpoint> mapped;           // vnejsi adresa podle STUN relay; prazdne = neodpovedel
    net::PunchResult           result;
};

// Volajici strana; trva nekolik sekund. Bezi-li k protejsku jiny pokus o spojeni (napr. vymena
// `route`), pocka na nej (nejvys 20 s) misto okamzite chyby.
PunchReport punchDevice(Device& device, const control::DeviceId& peer);
// Volana strana: obslouzi prijatou relaci a zavre ji.
void answerPunch(Device& device, Session& session, const std::function<bool()>& cancelled = {});   // `cancelled` = program konci

}  // namespace ithaca::ap::device
