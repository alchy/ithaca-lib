// @component ap_control-tests
// @purpose   Jedina definice pristupu testu k ControlClient (friend): stav parovani, kanal, obsluha challenge, libovolny pozadavek na drat, oznameni a vysledky primo do klienta (relay, ktery pravidla nedodrzi). Sdilena vsemi testy, at nevznikne vic ruznych definic tehoz typu (ODR).
// @depends   ap_control, ap_secure
#pragma once

#include <ithaca/ap/control/control_client.h>
#include <ithaca/ap/secure/pairing.h>

#include <cstdint>
#include <utility>
#include <vector>

namespace ithaca::ap::control {

struct ControlClientTestAccess {
    static const secure::PairingNonce& nonceB(const ControlClient& client) { return client.pairing_nonce_b_; }
    static void closeChannelOnly(ControlClient& client) { client.channel_->transportClosed(); }
    static void challenged(ControlClient& client, const DeviceAddChallenged& message, uint64_t now_ms) {
        client.handleChallenged(message, now_ms);
    }
    // Oznameni primo do klienta, jako by ho poslal relay (bez gatingu verze na strane relay).
    static void notification(ControlClient& client, const Notification& notification, uint64_t now_ms) {
        client.handleNotification(notification, now_ms);
    }
    // Libovolny pozadavek na drat (relay ho dostane, i kdyz by ho automat sam neposlal).
    static Result<uint32_t> send(ControlClient& client, RequestBody body, std::vector<uint8_t> id, uint64_t now_ms) {
        return client.sendRequest(std::move(body), std::move(id), now_ms);
    }
    // Vysledek invite_fetch primo do klienta (bez kontroly verze na strane relay).
    static void fetchResult(ControlClient& client, const InviteHandle& handle, const InviteFetchResult& result,
                            uint64_t now_ms) {
        ControlClient::OutstandingRequest request;
        request.type = MessageType::InviteFetch;
        request.id.assign(handle.begin(), handle.end());
        client.handleResult(request, ResultBody{result}, now_ms);
    }
    // Vysledek invite_status primo do klienta (bez kontroly verze na strane relay).
    static void statusResult(ControlClient& client, const InviteHandle& handle, const InviteStatusResult& result,
                             uint64_t now_ms) {
        ControlClient::OutstandingRequest request;
        request.type = MessageType::InviteStatus;
        request.id.assign(handle.begin(), handle.end());
        client.handleResult(request, ResultBody{result}, now_ms);
    }
};

}  // namespace ithaca::ap::control
