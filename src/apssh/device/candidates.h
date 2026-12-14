// @component apssh_device
// @purpose   Adresy pro primou cestu: sber (mistni a podle STUN vlastniho relay) a jejich kodek.
// @depends   core, net, apssh_codec, apssh_transport
// @thread    any
#pragma once

#include <ithaca/apssh/codec/cbor.h>
#include <ithaca/apssh/transport/relay_address.h>
#include <ithaca/core/result.h>
#include <ithaca/net/punch.h>
#include <ithaca/net/system_proxy.h>

#include <algorithm>
#include <optional>
#include <string>
#include <vector>

namespace ithaca::apssh::device {

inline constexpr uint16_t kStunPort = 3478;

struct Candidates {
    std::vector<net::Endpoint>   all;      // mistni a (je-li) vnejsi
    std::optional<net::Endpoint> mapped;   // vnejsi podle STUN; prazdne = neodpovedel
};

// STUN jen vlastniho relay (stejny stroj, port UDP 3478); na cizi servery se neptame.
inline Candidates gatherCandidates(net::UdpProbe& probe, const std::string& relay, int stun_timeout_ms) {
    Candidates found;
    found.all = probe.localCandidates();
    const Result<transport::RelayAddress> address = transport::RelayAddress::parse(relay);
    if (!address.ok() || net::isLoopbackHost(address.value().host)) return found;   // relay na tomto pocitaci: zadny NAT
    const Result<net::Endpoint> mapped = probe.stunMapped(address.value().host, kStunPort, stun_timeout_ms);
    if (!mapped.ok()) return found;
    found.mapped = mapped.value();
    if (std::find(found.all.begin(), found.all.end(), mapped.value()) == found.all.end() && found.all.size() < net::kPunchCandidateMax)
        found.all.push_back(mapped.value());
    return found;
}

inline codec::CborValue encodeCandidates(const std::vector<net::Endpoint>& candidates) {
    codec::CborValue list = codec::CborValue::array();
    for (const net::Endpoint& endpoint : candidates) {
        codec::CborValue item = codec::CborValue::map();
        item.set("address", codec::CborValue::bytes(std::vector<uint8_t>(endpoint.address.begin(), endpoint.address.end())));
        item.set("port", codec::CborValue::unsignedInteger(endpoint.port));
        list.append(std::move(item));
    }
    return list;
}

// false = vadny seznam (cely se odmitne).
inline bool decodeCandidates(const codec::CborValue& list, std::vector<net::Endpoint>& out) {
    if (!list.isArray() || list.size() > net::kPunchCandidateMax) return false;
    for (size_t i = 0; i < list.size(); ++i) {
        const codec::CborValue& item = list.at(i);
        if (!item.hasExactKeys({"address", "port"})) return false;
        const codec::CborValue& address = *item.find("address");
        const codec::CborValue& port = *item.find("port");
        if (!address.isBytesOfSize(4) || !port.isUnsigned() || port.asUnsigned() == 0 || port.asUnsigned() > 65535) return false;
        net::Endpoint endpoint;
        std::copy(address.asBytes().begin(), address.asBytes().end(), endpoint.address.begin());
        endpoint.port = static_cast<uint16_t>(port.asUnsigned());
        // Jen adresy jednoho pocitace: ne nulova, ne hromadna ani broadcast (paket by sel vic strojum).
        if (endpoint.address[0] == 0 || endpoint.address[0] >= 224) return false;
        out.push_back(endpoint);
    }
    return true;
}

}  // namespace ithaca::apssh::device
