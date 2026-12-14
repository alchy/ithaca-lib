// @component apssh_connection
// @purpose   Dotaz na verejne API relay `GET /apssh/v1/compat`: kompatibilita verzi a verejny klic sluzby pro obal relay.
// @depends   core, crypto, apssh_transport
// @thread    any
//
// Prvni krok zarizeni po zadani adresy relay (docs/apssh/design.md, A7 krok 2): o kompatibilite
// rozhoduje relay; odpoved nese jeho verzi, nejnizsi prijimanou verzi klienta a `service_key`
// (X25519), ktery zarizeni ulozi do profilu a pouzije v ControlClient::Config. Otisk klice
// (secure::fingerprintOf, role sluzby) je to, co se ukazuje uzivateli a porovnava s hodnotou z
// instalace - TLS po ceste muze byt prohlizene, klic sluzby tim podstrcit nejde jen tehdy, kdyz
// ho zarizeni zna predem.
// Blokuje nejdele TransportOptions::open_timeout_ms (+ preklad jmena). NENI RT-SAFE.
#pragma once

#include <ithaca/apssh/transport/link.h>
#include <ithaca/apssh/transport/relay_address.h>
#include <ithaca/apssh/transport/transport_options.h>
#include <ithaca/core/result.h>
#include <ithaca/crypto/x25519.h>

#include <string>
#include <string_view>

namespace ithaca::apssh::connection {

struct Compat {
    bool                    compatible = false;        // rozhodnuti relay pro danou verzi klienta
    std::string             relay_version;
    std::string             minimum_client_version;
    crypto::X25519PublicKey service_key{};             // verejny klic sluzby (handshake obalu relay)
};

// `client_version` = verze vydani klienta "hlavni.mensi.oprava" (napr. "0.1.0").
// `failure` (smi byt nullptr) dostane duvod selhani spojeni podle katalogu logu.
// Chyba: InvalidArgument (verze nema tvar x.y.z nebo ji relay odmitl), NotFound (jmeno relay),
// Io (spojeni, jiny stav HTTP nez 200), Timeout, VerificationFailed (certifikat), Busy (relay
// omezuje pocet dotazu - stav 429), Format (odpoved neni ocekavany JSON).
Result<Compat> fetchCompat(const transport::RelayAddress& relay, std::string_view client_version,
                           const transport::TransportOptions& options = {}, transport::ConnectFailure* failure = nullptr);

}  // namespace ithaca::apssh::connection
