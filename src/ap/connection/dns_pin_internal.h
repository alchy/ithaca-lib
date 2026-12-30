// @component ap_connection
// @purpose   Vnitrni cast dotazu DoH na pin DNS TXT: seznam resolveru jako parametr (testy ho miri na testovaci server).
// @depends   ap_transport
// @thread    worker
//
// Neni verejne API: pouziva dns_pin.cpp a sitovy test tests/ap/network/test_dns_pin_doh.cpp.
// lookupDnsServiceKeyPin vola lookupDnsPinVia s Cloudflare a Google a se systemovou duverou TLS.
#pragma once

#include <ithaca/ap/connection/dns_pin.h>
#include <ithaca/ap/transport/relay_address.h>
#include <ithaca/ap/transport/transport_options.h>

#include <span>
#include <string>

namespace ithaca::ap::connection::detail {

// Hlavicka Accept dotazu DoH (JSON API Cloudflare a Google).
inline constexpr const char* kDohAccept = "application/dns-json";

struct DohEndpoint {
    transport::RelayAddress address;            // resolver (host, port) pro TLS SNI, overeni certifikatu a Host
    std::string             path_before_name;   // napr. "/dns-query?name="; za jmeno se prida "&type=TXT"
    std::string             connect_host{};     // volitelna IP pro TCP (napr. "1.1.1.1"); prazdne = preklad address.host
};

// Zkousi resolvery po rade; dalsi jen pri Unavailable (chyba spojeni, stav != 200, vadna odpoved).
// Duvody selhani predchozich resolveru zustanou v `detail` i u vysledku dalsiho. Blokuje.
DnsPinLookup lookupDnsPinVia(const std::string& fqdn, const transport::TransportOptions& doh_options,
                             std::span<const DohEndpoint> endpoints);

}  // namespace ithaca::ap::connection::detail
