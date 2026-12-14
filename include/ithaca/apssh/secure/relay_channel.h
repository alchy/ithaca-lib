// @component apssh_secure
// @purpose   Obal relay (Noise NK + podpis cipem): stavove automaty zarizeni (RelayChannelClient) a relay (RelayChannelServer) bez I/O.
// @depends   core, crypto, log
// @thread    any
//
// Obal relay bezi na ridicim spojeni mezi zarizenim (iniciator) a relay (odpovidajici);
// apssh-protocol.md, kap. 4 a 6. Je to jen brana ke sluzbe - duveru mezi zarizenimi nenese.
//
//   zarizeni -> relay   e, es                 48 B
//   relay -> zarizeni   e, ee                 48 B
//   zarizeni -> relay   overovaci ramec (citac 0): podpis "apssh/1 relay", role init
//   dal: kazdy ramec = prave jedna ridici zprava (1 .. 65 519 B)
//
// Automat je bez I/O: bajty prijate ze site se predaji do receive(), bajty k odeslani se
// vyzvednou z takeOutput(), desifrovane zpravy z takeMessages(). Cas se predava (milisekundy
// libovolnych monotonnich hodin). Od vzniku automatu do overeni protejsku smi ubehnout nejvys
// 30 s (kHandshakeTimeoutMs).
//
// Po selhani je stav Closed, duvod je ve failure(), nic dalsiho se neposila (zadna odpoved
// protejsku) a kazde dalsi volani vraci chybu. Kody chyb: Format (delka), VerificationFailed
// (znacka, podpis, kontroly ramce), Timeout, InvalidArgument (volani ve spatnem stavu), Internal.
// Vlakno: jedna instance patri jednomu vlaknu; mimo RT (podpis cipem smi blokovat).
#pragma once

#include <ithaca/apssh/secure/frame.h>
#include <ithaca/apssh/secure/noise.h>
#include <ithaca/apssh/secure/random_source.h>
#include <ithaca/apssh/secure/types.h>
#include <ithaca/core/result.h>
#include <ithaca/crypto/device_keys.h>
#include <ithaca/crypto/secret_bytes.h>
#include <ithaca/crypto/x25519.h>
#include <ithaca/log/log.h>

#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

namespace ithaca::apssh::secure {

// Strana zarizeni. Loguje udalosti relay_handshake_started / _completed / _failed (kanal
// apssh.secure), je-li zadan logger.
class RelayChannelClient {
public:
    struct Config {
        crypto::X25519PublicKey service_key{};           // verejny klic relay z `compat`
        crypto::DeviceKeys*     device_keys = nullptr;   // identita zarizeni (cip); musi prezit automat
        RandomSource*           random = nullptr;        // nahoda pro jednorazovy klic; nullptr = system
        log::Logger*            logger = nullptr;        // nullptr = nelogovat
        std::vector<uint16_t>   protocol_versions = {kProtocolVersion};
        uint64_t                handshake_timeout_ms = kHandshakeTimeoutMs;   // od vzniku do overeni protejsku
    };

    // Zalozi automat a pripravi prvni zpravu handshaku (takeOutput()).
    // Chyba: InvalidArgument (chybi device_keys, spatne protocol_versions), Internal.
    static Result<std::unique_ptr<RelayChannelClient>> create(const Config& config, uint64_t now_ms);

    // Bajty prijate ze site. Po zprave 2 automat sam pripravi overovaci ramec a stav je Open.
    Status receive(ByteView bytes, uint64_t now_ms);
    // Zasifruje jednu ridici zpravu (1 .. 65 519 B) do jednoho ramce. Jen ve stavu Open.
    Status sendMessage(ByteView message);
    // Bajty k odeslani do site (vyprazdni frontu).
    std::vector<uint8_t> takeOutput();
    // Prijate ridici zpravy v poradi (vyprazdni frontu).
    std::vector<std::vector<uint8_t>> takeMessages();

    // Zkontroluje casovou mez handshaku. Chyba: Timeout (automat se zavrel).
    Status checkTimeout(uint64_t now_ms);
    // Transport skoncil. Pred overenim protejsku je to selhani `closed`.
    void transportClosed();

    ChannelState         state() const noexcept { return state_; }
    HandshakeFailure     failure() const noexcept { return failure_; }
    const DeviceId&      deviceId() const noexcept { return device_id_; }
    // Konecny hash handshaku (plati od stavu Open).
    const HandshakeHash& handshakeHash() const noexcept { return handshake_hash_; }

private:
    RelayChannelClient() = default;
    Status fail(HandshakeFailure failure, ErrorCode code, const char* message);
    Status finishHandshake(ByteView message);

    ChannelState                      state_ = ChannelState::Handshake;
    HandshakeFailure                  failure_ = HandshakeFailure::None;
    crypto::DeviceKeys*               device_keys_ = nullptr;
    log::Logger*                      logger_ = nullptr;
    std::vector<uint16_t>             protocol_versions_;
    Fingerprint                       service_key_fingerprint_{};
    DeviceId                          device_id_{};
    uint64_t                          deadline_ms_ = 0;
    std::optional<NoiseHandshake>     handshake_;
    HandshakeHash                     handshake_hash_{};
    FrameAssembler                    assembler_;
    FrameCipher                       outgoing_;
    FrameCipher                       incoming_;
    std::vector<uint8_t>              output_;
    std::vector<std::vector<uint8_t>> messages_;
};

// Strana relay. Nic nepodepisuje - prokazuje se statickym klicem sluzby. Neloguje: relay si
// udalost relay_handshake_rejected (s uzlem a adresou klienta) pise sam podle failure().
class RelayChannelServer {
public:
    struct Config {
        ByteView              service_private_key;     // soukromy klic sluzby X25519 (32 B); zkopiruje se
        RandomSource*         random = nullptr;        // nullptr = system
        std::vector<uint16_t> protocol_versions = {kProtocolVersion};
        uint64_t              handshake_timeout_ms = kHandshakeTimeoutMs;   // od vzniku do overeni protejsku
    };

    // Chyba: InvalidArgument (delka klice, spatne protocol_versions), Internal.
    static Result<std::unique_ptr<RelayChannelServer>> create(const Config& config, uint64_t now_ms);

    // Bajty prijate ze site. Po zprave 1 pripravi zpravu 2; prvni ramec musi byt overovaci ramec
    // (kontroly 1, 4 a 5) - po nem je stav Open a deviceId() znamy. Do te doby automat zadnou
    // jinou zpravu neprijme ani neposle.
    Status receive(ByteView bytes, uint64_t now_ms);
    // Zasifruje jednu ridici zpravu (1 .. 65 519 B). Jen ve stavu Open.
    Status sendMessage(ByteView message);
    std::vector<uint8_t> takeOutput();
    std::vector<std::vector<uint8_t>> takeMessages();

    Status checkTimeout(uint64_t now_ms);
    void transportClosed();

    ChannelState                 state() const noexcept { return state_; }
    HandshakeFailure             failure() const noexcept { return failure_; }
    // Id overeneho zarizeni a jeho podpisovy klic (plati od stavu Open).
    const DeviceId&              deviceId() const noexcept { return device_id_; }
    const crypto::P256PublicKey& deviceSigningKey() const noexcept { return device_signing_key_; }
    // Verze, ktere zarizeni ohlasilo (plati od stavu Open).
    const std::vector<uint16_t>& deviceProtocolVersions() const noexcept { return device_protocol_versions_; }
    const HandshakeHash&         handshakeHash() const noexcept { return handshake_hash_; }

private:
    RelayChannelServer() = default;
    Status fail(HandshakeFailure failure, ErrorCode code, const char* message);
    Status readFirstMessage(ByteView message);
    Status readAuthFrame(ByteView message);

    ChannelState                      state_ = ChannelState::Handshake;
    HandshakeFailure                  failure_ = HandshakeFailure::None;
    std::vector<uint16_t>             protocol_versions_;
    DeviceId                          device_id_{};
    crypto::P256PublicKey             device_signing_key_{};
    std::vector<uint16_t>             device_protocol_versions_;
    uint64_t                          deadline_ms_ = 0;
    std::optional<NoiseHandshake>     handshake_;
    HandshakeHash                     handshake_hash_{};
    FrameAssembler                    assembler_;
    FrameCipher                       outgoing_;
    FrameCipher                       incoming_;
    std::vector<uint8_t>              output_;
    std::vector<std::vector<uint8_t>> messages_;
};

}  // namespace ithaca::apssh::secure
