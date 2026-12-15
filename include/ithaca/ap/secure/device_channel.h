// @component ap_secure
// @purpose   ap obal (Noise NN + podpisy cipem obou stran): stavovy automat sifry od konce ke konci mezi dvema zarizenimi, bez I/O.
// @depends   core, crypto, log
// @thread    any
//
// ap obal bezi uvnitr datove nohy mezi volajicim (iniciator, "init") a cilem (odpovidajici,
// "resp"); ap-protocol.md, kap. 5 a 6. Tady vznika duvera mezi zarizenimi - relay ji nepodvrhne.
//
//   volajici -> cil   e                       32 B     prolog "ap/1 e2e" || 0x00 || id volajiciho || id cile
//   cil -> volajici   e, ee                   48 B
//   oba smery, citac 0   overovaci ramec (podpis "ap/1 e2e", vlastni role)   kontroly 1-5
//   oba smery, citac 1   list_state_frame {device_list_version, device_list_hash}
//   citac 2 strany s vyssi verzi seznamu:   signed_device_list
//   kontrola 6 (protejsek je v seznamu), pak proud bajtu aplikace (SSH)
//
// Relace mezi ucty (Config::contact): po overovacim ramci (citac 1) vzdy odchazi vlastni signed_device_list a
// ocekava se seznam protejsku; ten projde pravidly prijeti proti pripnutemu klici kontaktu a kontrola 6 se
// dela proti nemu. list_state_frame se nepouzije (verze seznamu dvou ruznych uctu spolu nesouvisi).
//   konec: zaviraci ramec (prazdny otevreny text, zprava Noise 16 B) = radne zavreni; transport,
//   ktery skonci bez nej, je utnuti (kap. 5.5)
//
// Automat je bez I/O: receive() dostava bajty ze site, takeOutput() vydava bajty do site,
// takeReceived() desifrovana data aplikace; cas se predava. Od vzniku do overeni protejsku
// (kontrola 6) nejvys 30 s. Dokud protejsek neprojde kontrolou 6, zadna data aplikace se
// neposlou ani neprijmou.
//
// Zmeni-li se drzeny seznam mezi ohlasenim stavu a jeho porovnanim (napr. mezitim prisel novy
// seznam od relay), automat se zavre s duvodem `closed` - volajici spojeni otevre znovu.
//
// Po selhani je stav Closed, duvod ve failure(), nic se uz neposila a kazde dalsi volani vraci
// chybu. Kody chyb: Format (delka), VerificationFailed (znacka, podpis, kontroly, seznam),
// Timeout, InvalidArgument (volani ve spatnem stavu), Internal.
//
// Log (je-li zadan logger): e2e_handshake_started / _completed / _failed (ap.secure) a
// device_list_state_exchanged (ap.identity). Prijeti seznamu loguje vrstva identity.
// Vlakno: jedna instance patri jednomu vlaknu; mimo RT (podpis cipem smi blokovat).
#pragma once

#include <ithaca/ap/secure/auth_frame.h>
#include <ithaca/ap/secure/device_list_port.h>
#include <ithaca/ap/secure/frame.h>
#include <ithaca/ap/secure/noise.h>
#include <ithaca/ap/secure/random_source.h>
#include <ithaca/ap/secure/types.h>
#include <ithaca/core/result.h>
#include <ithaca/crypto/device_keys.h>
#include <ithaca/log/log.h>

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace ithaca::ap::secure {

class DeviceChannel {
public:
    struct Config {
        HandshakeRole         role = HandshakeRole::Initiator;   // Initiator = volajici (poslal connect)
        DeviceId              peer_device_id{};          // ocekavany protejsek (z connect / incoming_session)
        SessionId             session_id{};              // jen do logu
        crypto::DeviceKeys*   device_keys = nullptr;     // identita tohoto zarizeni; musi prezit automat
        DeviceListPort*       device_list = nullptr;     // vrstva identity; musi prezit automat
        RandomSource*         random = nullptr;          // nullptr = system
        log::Logger*          logger = nullptr;          // nullptr = nelogovat
        std::vector<uint16_t> protocol_versions = {kProtocolVersion};
        uint64_t              handshake_timeout_ms = kHandshakeTimeoutMs;   // od vzniku do overeni protejsku
        // Jmeno aplikace relace: je v prologu handshaku, takze ho obe strany musi znat stejne (jinak se
        // handshake neotevre, `decrypt_failed`). Prazdne = prolog bez aplikace (vektory, zkousky obalu).
        std::string           application;
        // Relace mezi ucty (kontakt): protejsek se overuje proti seznamu kontaktu (viz ContactListPort),
        // `device_list` je tu seznam VLASTNIHO uctu a odchazi protejsku. Vyzaduje `application`.
        ContactListPort*      contact = nullptr;
    };

    // Zalozi automat; volajici ma hned v takeOutput() prvni zpravu handshaku.
    // Chyba: InvalidArgument (chybi device_keys nebo device_list, strana nedrzi zadny seznam,
    // spatne protocol_versions), VerificationFailed (device_id protejsku = vlastni - spojeni se
    // neotevre), Internal.
    static Result<std::unique_ptr<DeviceChannel>> create(const Config& config, uint64_t now_ms);

    // Bajty prijate ze site.
    Status receive(ByteView bytes, uint64_t now_ms);
    // Data aplikace (proud SSH); rozdeli se do ramcu po nejvys 65 519 B. Jen ve stavu Open.
    Status send(ByteView data);
    // Bajty k odeslani do site (vyprazdni frontu).
    std::vector<uint8_t> takeOutput();
    // Prijata data aplikace (vyprazdni frontu).
    std::vector<uint8_t> takeReceived();

    Status checkTimeout(uint64_t now_ms);
    void transportClosed();
    // Radne zavreni (kap. 5.5): posle zaviraci ramec (takeOutput()) a obal zavre. Jen ve stavu
    // Open; jinak InvalidArgument. Po nem uz strana nic neposila ani neprijima.
    Status close();
    // Kdy se ma nejpozdeji zavolat checkTimeout(): mez overeni protejsku (plati ve stavu Handshake).
    uint64_t deadlineMs() const noexcept { return deadline_ms_; }

    ChannelState         state() const noexcept { return state_; }
    // Obal skoncil radne: protejsek poslal zaviraci ramec (closedByPeer) nebo ho poslala tato
    // strana (closedLocally). Zavreny obal bez jednoho z nich byl utnut nebo selhal (failure()).
    bool                 closedByPeer() const noexcept { return closed_by_peer_; }
    bool                 closedLocally() const noexcept { return closed_locally_; }
    // Protejsek byl overen (obal byl aspon chvili Open) - plati i po zavreni.
    bool                 wasOpen() const noexcept { return was_open_; }
    HandshakeFailure     failure() const noexcept { return failure_; }
    HandshakeRole        role() const noexcept { return role_; }
    const DeviceId&      ownDeviceId() const noexcept { return own_device_id_; }
    const DeviceId&      peerDeviceId() const noexcept { return peer_device_id_; }
    // Konecny hash handshaku (plati po zpracovani obou zprav handshaku).
    const HandshakeHash& handshakeHash() const noexcept { return handshake_hash_; }

private:
    // Kde je overovani protejsku.
    enum class Phase : uint8_t { Handshake, AuthFrame, ListState, PeerList, ContactList, Data };

    DeviceChannel() = default;
    Status fail(HandshakeFailure failure, ErrorCode code, const char* message);
    Status startTransport();
    Status handleMessage(ByteView message);
    Status handleAuthFrame(ByteView plaintext);
    Status handleListState(ByteView plaintext);
    Status handlePeerList(ByteView plaintext);
    Status handleContactList(ByteView plaintext);
    Status completeHandshake();
    Status queueFrame(ByteView plaintext);

    ChannelState                  state_ = ChannelState::Handshake;
    Phase                         phase_ = Phase::Handshake;
    HandshakeFailure              failure_ = HandshakeFailure::None;
    HandshakeRole                 role_ = HandshakeRole::Initiator;
    crypto::DeviceKeys*           device_keys_ = nullptr;
    DeviceListPort*               device_list_ = nullptr;
    ContactListPort*              contact_ = nullptr;
    log::Logger*                  logger_ = nullptr;
    std::vector<uint16_t>         protocol_versions_;
    SessionId                     session_id_{};
    DeviceId                      own_device_id_{};
    DeviceId                      peer_device_id_{};
    crypto::P256PublicKey         own_signing_key_{};
    crypto::P256PublicKey         peer_signing_key_{};
    ListState                     own_list_state_{};    // stav ohlaseny protejsku
    ListState                     peer_list_state_{};
    uint64_t                      deadline_ms_ = 0;
    std::optional<NoiseHandshake> handshake_;
    HandshakeHash                 handshake_hash_{};
    FrameAssembler                assembler_;
    FrameCipher                   outgoing_;
    FrameCipher                   incoming_;
    std::vector<uint8_t>          output_;
    std::vector<uint8_t>          received_;
    bool                          closed_by_peer_ = false;
    bool                          closed_locally_ = false;
    bool                          was_open_ = false;
};

}  // namespace ithaca::ap::secure
