// @component net
// @purpose   Mereni cesty k pocitaci (skoky po routerech, jako tracert) bez prav spravce a jmeno k adrese.
// @depends   core
// @thread    any
//
// Posila pakety s rostouci zivotnosti (TTL 1, 2, ...). Router, na kterem zivotnost skonci, odpovi a
// tim prozradi svou adresu; kdyz neodpovi, ma skok prazdnou adresu. Windows: ICMP pres iphlpapi.
// Linux: datagramovy ICMP soket, kdyz ho system nedovoli, UDP; odpovedi z fronty chyb soketu
// (IP_RECVERR). macOS: neprivilegovany datagramovy ICMP / ICMPv6 soket. Na ostatnich systemech vraci Unsupported.
//
//   auto route = net::traceRoute("relay.example.org", {});        // blokuje i desitky sekund
//   for (const net::RouteHop& hop : route.value().hops)           // hop.address: 4 / 16 B, nebo nic
//       print(hop.ttl, net::addressText(hop.address), hop.rtt_ms);
//
// Mereni konci: odpovedel cil, `max_silent` skoku po sobe mlcelo, doslo se na `max_hops`, vyprsel
// `total_timeout_ms`, nebo `cancelled` vratilo true. Mlcici skoky na konci se do vysledku nedavaji,
// kdyz cil neodpovedel.
#pragma once

#include <ithaca/core/result.h>

#include <cstdint>
#include <functional>
#include <span>
#include <string>
#include <vector>

namespace ithaca::net {

inline constexpr int kMaxRouteHops = 64;

struct RouteHop {
    uint8_t              ttl = 0;       // poradi skoku od 1
    std::vector<uint8_t> address;       // 4 (IPv4) nebo 16 bajtu (IPv6); prazdne = neodpovedel
    uint32_t             rtt_ms = 0;    // tam a zpet, prostredni z mereni; jen u odpovedi
};

struct Route {
    std::vector<uint8_t>  destination;       // adresa, ke ktere se merilo
    std::vector<RouteHop> hops;
    bool                  reached = false;   // odpovedel primo cil
};

struct RouteOptions {
    int                   max_hops = kMaxRouteHops;   // 1..64
    int                   probes = 3;                 // pokusu na skok, ktery odpovida (1..5)
    int                   probe_timeout_ms = 1000;
    int                   max_silent = 8;             // tolik mlcicich po sobe = dal uz nemerit
    int                   total_timeout_ms = 90000;
    std::function<bool()> cancelled;                  // smi byt prazdne
};

// `host` je jmeno nebo adresa; u vice adres se meri prvni. Chyby: InvalidArgument (meze voleb),
// NotFound (jmeno nejde prelozit), Io (soket), Cancelled, Unsupported.
Result<Route> traceRoute(const std::string& host, const RouteOptions& options);

// Adresa jako text ("192.0.2.1", "2001:db8::1"); jina delka nez 4 / 16 -> prazdny text.
std::string addressText(std::span<const uint8_t> address);

// Jmeno k adrese z DNS (PTR); prazdny text, kdyz zadne neni. Blokuje, ptá se resolveru systemu.
std::string reverseName(std::span<const uint8_t> address);

}  // namespace ithaca::net
