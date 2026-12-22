// @component ap_control-tests
// @purpose   Jedina definice pristupu testu k ControlClient (friend): stav parovani, kanal, obsluha challenge, oznameni a vysledky primo do klienta (relay, ktery pravidla nedodrzi). Sdilena vsemi testy, at nevznikne vic ruznych definic tehoz typu (ODR).
// @depends   ap_control, ap_secure
#pragma once

#include <ithaca/ap/control/control_client.h>
#include <ithaca/ap/secure/pairing.h>

#include <cstdint>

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
