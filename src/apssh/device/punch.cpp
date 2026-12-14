// @component apssh_device
// @purpose   Zkouska prime cesty: kodek zpravy `punch`, sber adres a obe strany vymeny.
// @depends   core, net, crypto, apssh_codec, apssh_transport
// @thread    any
#include <ithaca/apssh/device/punch.h>

#include "frame.h"

#include <ithaca/apssh/codec/cbor.h>
#include <ithaca/apssh/transport/relay_address.h>
#include <ithaca/core/result.h>
#include <ithaca/crypto/random.h>
#include <ithaca/net/punch.h>

#include <algorithm>
#include <chrono>
#include <optional>

namespace ithaca::apssh::device {
namespace {

constexpr int    kOpenMs = 20000;      // druha strana se mezitim pta STUN
constexpr size_t kMessageMax = 512;
constexpr uint16_t kStunPort = 3478;

struct Offer {
    std::vector<net::Endpoint>             candidates;
    std::optional<std::array<uint8_t, 16>> token;
};

std::vector<uint8_t> encode(const Offer& offer) {
    codec::CborValue list = codec::CborValue::array();
    for (const net::Endpoint& endpoint : offer.candidates) {
        codec::CborValue item = codec::CborValue::map();
        item.set("address", codec::CborValue::bytes(std::vector<uint8_t>(endpoint.address.begin(), endpoint.address.end())));
        item.set("port", codec::CborValue::unsignedInteger(endpoint.port));
        list.append(std::move(item));
    }
    codec::CborValue message = codec::CborValue::map();
    message.set("type", codec::CborValue::text("punch"));
    message.set("candidates", std::move(list));
    if (offer.token) message.set("token", codec::CborValue::bytes(std::vector<uint8_t>(offer.token->begin(), offer.token->end())));
    return codec::encodeCbor(message);
}

std::optional<Offer> decode(std::span<const uint8_t> data) {
    const Result<codec::CborValue> parsed = codec::decodeCbor(data);
    if (!parsed.ok()) return std::nullopt;
    const codec::CborValue& message = parsed.value();
    const bool with_token = message.hasExactKeys({"type", "candidates", "token"});
    if (!with_token && !message.hasExactKeys({"type", "candidates"})) return std::nullopt;
    const codec::CborValue& type = *message.find("type");
    const codec::CborValue& list = *message.find("candidates");
    if (!type.isText() || type.asText() != "punch" || !list.isArray() || list.size() > net::kPunchCandidateMax) return std::nullopt;
    Offer offer;
    for (size_t i = 0; i < list.size(); ++i) {
        const codec::CborValue& item = list.at(i);
        if (!item.hasExactKeys({"address", "port"})) return std::nullopt;
        const codec::CborValue& address = *item.find("address");
        const codec::CborValue& port = *item.find("port");
        if (!address.isBytesOfSize(4) || !port.isUnsigned() || port.asUnsigned() == 0 || port.asUnsigned() > 65535) return std::nullopt;
        net::Endpoint endpoint;
        std::copy(address.asBytes().begin(), address.asBytes().end(), endpoint.address.begin());
        endpoint.port = static_cast<uint16_t>(port.asUnsigned());
        // Jen adresy jednoho pocitace: ne nulova, ne hromadna ani broadcast (paket by sel vic strojum).
        if (endpoint.address[0] == 0 || endpoint.address[0] >= 224) return std::nullopt;
        offer.candidates.push_back(endpoint);
    }
    if (with_token) {
        const codec::CborValue& token = *message.find("token");
        if (!token.isBytesOfSize(16)) return std::nullopt;
        offer.token.emplace();
        std::copy(token.asBytes().begin(), token.asBytes().end(), offer.token->begin());
    }
    return offer;
}

void gather(net::UdpProbe& probe, const std::string& relay, PunchReport& report) {
    report.mine = probe.localCandidates();
    // STUN vlastniho relay (stejny stroj, port UDP 3478); na cizi servery se neptame.
    const Result<transport::RelayAddress> address = transport::RelayAddress::parse(relay);
    if (!address.ok()) return;
    const Result<net::Endpoint> mapped = probe.stunMapped(address.value().host, kStunPort, 3000);
    if (!mapped.ok()) return;
    report.mapped = mapped.value();
    if (std::find(report.mine.begin(), report.mine.end(), mapped.value()) == report.mine.end() &&
        report.mine.size() < net::kPunchCandidateMax)
        report.mine.push_back(mapped.value());
}

}  // namespace

PunchReport punchDevice(Device& device, const control::DeviceId& peer) {
    PunchReport   report;
    net::UdpProbe probe;
    if (!probe.open().ok()) {
        report.error = "cannot open a UDP socket";
        return report;
    }
    Offer offer;
    offer.token.emplace();
    if (!crypto::randomBytes(*offer.token).ok()) {
        report.error = "no random numbers";
        return report;
    }
    gather(probe, device.status().settings.relay, report);
    offer.candidates = report.mine;

    Result<std::unique_ptr<Session>> opened = device.connectTo(peer, kPunchApplication, kOpenMs);
    if (!opened.ok()) {
        report.error = opened.error().message;
        return report;
    }
    const std::unique_ptr<Session> session = opened.take();
    if (!session->waitOpen(kOpenMs).ok() || !sendFrame(*session, encode(offer)).ok()) {
        report.error = "the other computer did not answer";
        session->close();
        return report;
    }
    const Result<std::vector<uint8_t>> body = readFrame(*session, kMessageMax, kOpenMs);
    const std::optional<Offer>         theirs = body.ok() ? decode(body.value()) : std::nullopt;
    if (!theirs) {
        report.error = "the other computer did not answer (is it running a new enough apssh?)";
        session->close();
        return report;
    }
    report.theirs = theirs->candidates;
    net::PunchOptions options;
    options.token = *offer.token;
    report.result = probe.punch(report.theirs, options);
    session->close();
    return report;
}

void answerPunch(Device& device, Session& session, const std::function<bool()>& cancelled) {
    const auto stop = [&] { return cancelled && cancelled(); };
    // Cekani po castech, at konec programu neceka na cely limit.
    bool open = false;
    for (int waited = 0; !open && waited < kOpenMs && !stop(); waited += 200) {
        const Status status = session.waitOpen(200);
        if (!status.ok() && status.code != ErrorCode::Timeout) break;
        open = status.ok();
    }
    if (open) {
        const Result<std::vector<uint8_t>> body = readFrame(session, kMessageMax, kOpenMs, cancelled);
        const std::optional<Offer>         theirs = body.ok() ? decode(body.value()) : std::nullopt;
        net::UdpProbe                      probe;
        if (theirs && theirs->token && !stop() && probe.open().ok()) {
            PunchReport report;
            gather(probe, device.status().settings.relay, report);
            Offer offer;
            offer.candidates = report.mine;
            if (sendFrame(session, encode(offer)).ok()) {
                net::PunchOptions options;
                options.token = *theirs->token;
                options.cancelled = cancelled;
                (void)probe.punch(theirs->candidates, options);
                // Zavira volajici, az dozkousi.
                const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
                while (std::chrono::steady_clock::now() < deadline && !stop() && !session.receive(200).closed) {}
            }
        }
    }
    session.close();
}

}  // namespace ithaca::apssh::device
