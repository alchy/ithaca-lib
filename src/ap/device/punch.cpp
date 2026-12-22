// @component ap_device
// @purpose   Zkouska prime cesty: kodek zpravy `punch`, sber adres a obe strany vymeny.
// @depends   core, net, crypto, ap_codec, ap_transport
// @thread    any
#include <ithaca/ap/device/punch.h>

#include "candidates.h"
#include "frame.h"

#include <ithaca/ap/codec/cbor.h>
#include <ithaca/ap/transport/relay_address.h>
#include <ithaca/core/result.h>
#include <ithaca/crypto/random.h>
#include <ithaca/net/punch.h>

#include <algorithm>
#include <chrono>
#include <optional>
#include <thread>

namespace ithaca::ap::device {
namespace {

constexpr int    kOpenMs = 20000;      // druha strana se mezitim pta STUN
constexpr size_t kMessageMax = 512;

struct Offer {
    std::vector<net::Endpoint>             candidates;
    std::optional<std::array<uint8_t, 16>> token;
};

std::vector<uint8_t> encode(const Offer& offer) {
    codec::CborValue message = codec::CborValue::map();
    message.set("type", codec::CborValue::text("punch"));
    message.set("candidates", encodeCandidates(offer.candidates));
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
    if (!type.isText() || type.asText() != "punch") return std::nullopt;
    Offer offer;
    if (!decodeCandidates(list, offer.candidates)) return std::nullopt;
    if (with_token) {
        const codec::CborValue& token = *message.find("token");
        if (!token.isBytesOfSize(16)) return std::nullopt;
        offer.token.emplace();
        std::copy(token.asBytes().begin(), token.asBytes().end(), offer.token->begin());
    }
    return offer;
}

void gather(net::UdpProbe& probe, const std::string& relay, PunchReport& report) {
    Candidates found = gatherCandidates(probe, relay, 3000);
    report.mine = std::move(found.all);
    report.mapped = found.mapped;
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

    // Bezi-li k protejsku jiny pokus o spojeni (napr. vymena `route` na pozadi), pockat a zkusit znovu
    // v mezi kOpenMs (25 ms, zdvojnasobovat do 400 ms) - jinak by zkouska skoncila hned chybou Busy.
    const auto       deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(kOpenMs);
    ConnectFailure   failure = ConnectFailure::None;
    Result<std::unique_ptr<Session>> opened = device.connectTo(peer, kPunchApplication, kOpenMs, failure);
    for (int delay_ms = 25; !opened.ok() && failure == ConnectFailure::InProgress; delay_ms = std::min(delay_ms * 2, 400)) {
        const auto left = std::chrono::duration_cast<std::chrono::milliseconds>(deadline - std::chrono::steady_clock::now()).count();
        if (left <= delay_ms) break;
        std::this_thread::sleep_for(std::chrono::milliseconds(delay_ms));
        failure = ConnectFailure::None;
        opened = device.connectTo(peer, kPunchApplication, static_cast<int>(left - delay_ms), failure);
    }
    if (!opened.ok()) {
        report.error = opened.error().message;
        return report;
    }
    const std::unique_ptr<Session> session = opened.take();
    const Status opened_session = session->waitOpen(kOpenMs);
    if (!opened_session.ok() || !sendFrame(*session, encode(offer)).ok()) {
        // Druha strana test potvrzuje rucne; pri vyprseni limitu je to nejspis cekajici dialog.
        report.error = opened_session.code == ErrorCode::Timeout
                           ? "the other computer did not accept the test connection within 20 s (a confirmation may be waiting there)"
                           : "the other computer did not answer";
        session->close();
        return report;
    }
    const Result<std::vector<uint8_t>> body = readFrame(*session, kMessageMax, kOpenMs);
    const std::optional<Offer>         theirs = body.ok() ? decode(body.value()) : std::nullopt;
    // Odpoved token nenese; s tokenem je to nase nabidka, kterou starsi verze jen vratila (ozvena).
    if (!theirs || theirs->token) {
        report.error = "the other computer did not answer (is it running a new enough version?)";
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
    // Zkouska prime cesty `punch` je vyhradne pro vlastni ucet; cizi kontakty se vzdy odmitnou.
    if (session.peerAccountFp().has_value()) {
        session.close();
        return;
    }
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

}  // namespace ithaca::ap::device
