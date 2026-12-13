// @component apssh_transport
// @purpose   Adresa relay (jmeno nebo adresa IP a port) a cesty sluzby, ktere si zarizeni sklada samo.
// @depends   core
// @thread    any
//
// Zarizeni zna jen adresu relay z konfigurace; cesty (`/apssh/v1/control`, `/apssh/v1/leg/<uzel>`,
// `/apssh/v1/compat`) si sklada samo. Relay posila jen cislo uzlu nohy - s tokenem tak zarizeni
// nejde poslat jinam (docs/apssh/design.md, A7).
#pragma once

#include <ithaca/core/result.h>

#include <cstdint>
#include <string>
#include <string_view>

namespace ithaca::apssh::transport {

inline constexpr uint16_t kDefaultRelayPort = 443;

struct RelayAddress {
    std::string host;                       // DNS jmeno nebo adresa IP (IPv6 bez zavorek)
    uint16_t    port = kDefaultRelayPort;

    // "relay.example.org", "relay.example.org:8443", "203.0.113.7:443", "[2001:db8::1]:443".
    // Chyba: InvalidArgument (prazdne, znaky mimo jmeno hostitele, spatny port, cesta nebo schema).
    static Result<RelayAddress> parse(std::string_view text);

    // Hodnota hlavicky Host (port jen kdyz neni 443; IPv6 v zavorkach).
    std::string hostHeader() const;
    // "host:port" pro log (pole `relay` katalogu udalosti).
    std::string display() const;

    bool operator==(const RelayAddress&) const = default;
};

inline constexpr const char* kControlPath = "/apssh/v1/control";
inline constexpr const char* kCompatPath = "/apssh/v1/compat";
// Cesta datove nohy pro uzel od relay. Chyba: InvalidArgument (uzel neni 1-16 znaku a-z, 0-9 -
// stejne pravidlo jako `map` v nginx; uzel prichazi od neduveryhodneho relay).
Result<std::string> legPath(std::string_view leg_node);

}  // namespace ithaca::apssh::transport
