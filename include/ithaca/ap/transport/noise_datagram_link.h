// @component ap_transport
// @purpose   Nizkolatencni nespolehlive sifrovane UDP datagramy (AEAD, 64paketove anti-replay okno, 0-RTT odvozeni klicu) bez KCP.
// @depends   core, crypto, net
// @thread    any
//
// Format datagramu na drate (nejvys 1224 B <= 1232 B bez IP fragmentace):
//   [verze 1 B = 0x01][priznaky 1 B = 0x00][stream_tag 2 B big-endian][seq 8 B big-endian]
//   [link_id 16 B = epoch_be64 (8 B) || nahodna sul (8 B)]
//   [sifrovy text 0..1180 B][AEAD znacka 16 B]
//
// Sifrovani: AEAD (vychozi ChaCha20-Poly1305, volitelne AES-256-GCM) s 32 B podklici odvozenymi
// pro kazdou instanci linky pres HKDF-SHA256 ze smerovych klicu (send_key / recv_key) a cerstveho
// 16 B `link_id` (nikdy nedojde k opakovani dvojice (AEAD klic, nonce) ani po Wi-Fi/LTE rebindu
// a opetovnem zalozeni linky nad stejnym tajemstvim hovoru), 12 B nonce = link_id[8..11] || le64(seq)
// a explicitnim AAD:
//   "ap/1 call-dgram" || session_id (16 B) || hlavicka (28 B).
// Sekvencni cislo `seq` zacina na 1, pri kazdem seal() striktne roste a pri UINT64_MAX se dalsi
// odeslani odmitne. Prijemce hlida 64paketove klouzave anti-replay okno a monotonni epochu linky;
// stav okna i epochy se meni az po uspesnem overeni AEAD.
//
// Cisty kodek bez I/O (`DatagramCipher`) je oddelen od UDP wrapperu (`NoiseDatagramLink`), ktery
// nad `net::UdpProbe` provadi primy nespolehlivy prenos bez retransmisi a head-of-line blockingu,
// s prisnou kontrolou `from == peer_` (nebo explicitni migraci jen po AEAD overeni paketu s vyssim
// `seq`). Vsechen klicovy material se nuluje pres `crypto::secureZero` v destruktoru i v `close()`.
// Vlakno: jedna instance patri jednomu vlastnickemu vlaknu (vcetne `close()`); jedina metoda
// bezpecna z jineho vlakna je `wake()`. Neni RT-SAFE.
#pragma once

#include <ithaca/ap/transport/link.h>
#include <ithaca/core/result.h>
#include <ithaca/crypto/aead.h>
#include <ithaca/crypto/secret_bytes.h>
#include <ithaca/net/punch.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace ithaca::ap::transport {

inline constexpr uint8_t          kDatagramVersion = 1;
inline constexpr size_t           kDatagramKeySize = crypto::kAeadKeySize;   // 32 B
inline constexpr size_t           kDatagramTagSize = crypto::kAeadTagSize;   // 16 B
inline constexpr size_t           kDatagramSessionIdSize = 16;
inline constexpr size_t           kDatagramLinkIdSize = 16;                  // epoch_be64(8) + random_salt(8)
inline constexpr size_t           kDatagramHeaderSize = 12 + kDatagramLinkIdSize;   // verze(1) + priznaky(1) + stream_tag(2) + seq(8) + link_id(16) = 28 B
inline constexpr size_t           kDatagramOverhead = kDatagramHeaderSize + kDatagramTagSize;   // 44 B
inline constexpr size_t           kMaxDatagramPayload = 1180;                // max payload (celkem <= 1224 B <= 1232 B)
inline constexpr size_t           kMaxDatagramWireSize = kMaxDatagramPayload + kDatagramOverhead;   // 1224 B
inline constexpr size_t           kDatagramReplayWindow = 64;
inline constexpr std::string_view kDatagramDomainSeparator = "ap/1 call-dgram";
inline constexpr std::string_view kDatagramSubkeyDomain = "ap/1 call-dgram-subkey";

using DatagramSessionId = std::array<uint8_t, kDatagramSessionIdSize>;
using DatagramLinkId = std::array<uint8_t, kDatagramLinkIdSize>;

// Smerove AEAD klice (32 B send_key, 32 B recv_key) s automatickym bezpecnym nulovanim.
struct DatagramKeys {
    std::array<uint8_t, kDatagramKeySize> send_key{};
    std::array<uint8_t, kDatagramKeySize> recv_key{};

    DatagramKeys() = default;
    DatagramKeys(const DatagramKeys&) = default;
    DatagramKeys& operator=(const DatagramKeys&) = default;
    DatagramKeys(DatagramKeys&& other) noexcept;
    DatagramKeys& operator=(DatagramKeys&& other) noexcept;
    ~DatagramKeys() { wipe(); }

    void wipe() noexcept;
};

// Deterministicke 0-RTT odvozeni smerovych klicu (send_key, recv_key) z 32 B sdileneho tajemstvi
// (napr. export z E2E/Noise relace) pres HKDF-SHA256 s domenovym separatorem "ap/1 call-dgram"
// a soli `session_id`. Iniciator a responder dostanou zrcadlove smerove klice.
// Chyba: InvalidArgument (delka shared_secret != 32 B nebo nulove tajemstvi), Internal.
Result<DatagramKeys> deriveDatagramKeys(ByteView shared_secret, const DatagramSessionId& session_id, bool initiator);

// Telemetrie datagramove vrstvy (bytes_sent / bytes_received pocitaji bajty na drate).
struct DatagramStats {
    uint64_t packets_sent = 0;
    uint64_t packets_received = 0;
    uint64_t packets_dropped_replay = 0;
    uint64_t packets_dropped_auth = 0;
    uint64_t bytes_sent = 0;
    uint64_t bytes_received = 0;
};

// Vysledek desifrovani jednoho datagramu.
struct DecryptedDatagram {
    uint64_t             seq = 0;
    uint16_t             stream_tag = 0;
    std::vector<uint8_t> payload;
};

struct DatagramCipherConfig {
    DatagramKeys          keys;
    DatagramSessionId     session_id{};
    crypto::AeadAlgorithm algorithm = crypto::AeadAlgorithm::ChaCha20Poly1305;

    DatagramCipherConfig() = default;
    DatagramCipherConfig(const DatagramCipherConfig&) = default;
    DatagramCipherConfig& operator=(const DatagramCipherConfig&) = default;
    DatagramCipherConfig(DatagramCipherConfig&&) noexcept = default;
    DatagramCipherConfig& operator=(DatagramCipherConfig&&) noexcept = default;
    ~DatagramCipherConfig() { keys.wipe(); }
};

// Cisty bez-I/O kryptograficky kodek pro nespolehlive datagramy (AEAD + 64paketove anti-replay okno).
// Jeden objekt patri jednomu vlaknu.
class DatagramCipher {
public:
    // Vytvori kodek a bezpecne vynuluje predane klice v `config`.
    // Chyba: InvalidArgument (nulovy send_key/recv_key nebo send_key == recv_key).
    static Result<DatagramCipher> create(DatagramCipherConfig config);

    DatagramCipher() noexcept = default;
    ~DatagramCipher();
    DatagramCipher(DatagramCipher&& other) noexcept;
    DatagramCipher& operator=(DatagramCipher&& other) noexcept;
    DatagramCipher(const DatagramCipher&) = delete;
    DatagramCipher& operator=(const DatagramCipher&) = delete;

    // Zasifruje payload (0 .. kMaxDatagramPayload B) s volitelnym `stream_tag` a striktne rostoucim `seq`.
    // Chyba: InvalidArgument (zavreno, payload > kMaxDatagramPayload), Internal (vycerpane seq / krypto).
    Result<std::vector<uint8_t>> seal(ByteView payload, uint16_t stream_tag = 0);

    // Overi hlavicku, anti-replay okno a AEAD znacku a vrati desifrovany datagram.
    // Neplatny paket nemeni stav anti-replay okna.
    // Chyba: InvalidArgument (zavreno), Format (delka / verze / priznaky / seq == 0),
    // VerificationFailed (replay nebo neplatna AEAD znacka).
    Result<DecryptedDatagram> open(ByteView packet);

    // Bezpecne vynuluje vsechny klice a zakaze dalsi operace.
    void close() noexcept;

    bool                 isClosed() const noexcept { return closed_; }
    uint64_t             sendSeq() const noexcept { return send_seq_; }
    uint64_t             maxReceivedSeq() const noexcept { return replay_max_; }
    bool                 hasReceived() const noexcept { return replay_initialized_; }
    const DatagramStats& stats() const noexcept { return stats_; }

    // Zkontroluje, zda by dane `seq` proslo aktualnim anti-replay oknem (bez zmeny stavu).
    bool canAcceptSequence(uint64_t seq) const noexcept;
    // Zkontroluje, zda surovy paket splnuje podminku pro migraci adresy protejsku pred AEAD overenim
    // (vyssi `seq` v aktualni epose linky, nebo striktne vyssi epocha linky po rebindu).
    bool canMigratePeer(ByteView packet) const noexcept;
    const DatagramLinkId& sendLinkId() const noexcept { return send_link_id_; }

private:
    void commitSequence(uint64_t seq) noexcept;

    crypto::SecretBytes   send_subkey_;
    crypto::SecretBytes   base_recv_key_;
    crypto::SecretBytes   active_recv_subkey_;
    DatagramSessionId     session_id_{};
    DatagramLinkId        send_link_id_{};
    DatagramLinkId        recv_link_id_{};
    uint64_t              recv_epoch_ = 0;
    bool                  has_recv_link_id_ = false;
    crypto::AeadAlgorithm algorithm_ = crypto::AeadAlgorithm::ChaCha20Poly1305;
    uint64_t              send_seq_ = 0;
    bool                  replay_initialized_ = false;
    uint64_t              replay_max_ = 0;
    uint64_t              replay_window_ = 0;
    bool                  closed_ = true;
    DatagramStats         stats_{};
};

// Nastaveni primych sifrovanych UDP datagramu.
struct NoiseDatagramLinkOptions {
    std::shared_ptr<net::UdpProbe> socket;                         // otevreny UDP soket (po STUN / punch)
    net::Endpoint                  peer{};                         // overena adresa protejsku
    DatagramKeys                   keys;                           // 32 B send_key + 32 B recv_key
    DatagramSessionId              session_id{};                   // 16 B ID relace / hovoru (soucast AAD)
    crypto::AeadAlgorithm          algorithm = crypto::AeadAlgorithm::ChaCha20Poly1305;
    // Migrace `peer_` po uspesnem AEAD overeni paketu s vyssim `seq` (vychozi false).
    // Pozor: pri true muze on-path utocnik, ktery preposle pravy paket s vyssim `seq` z jine
    // zdrojove adresy, presmerovat odchozi provoz na tuto adresu (bez zmeny kryptograficke duvery).
    bool                           allow_peer_migration = false;
    bool                           allow_loopback = false;         // jen pro mistni testy (jinak se 127.0.0.0/8 odmita)

    NoiseDatagramLinkOptions() = default;
    NoiseDatagramLinkOptions(const NoiseDatagramLinkOptions&) = default;
    NoiseDatagramLinkOptions& operator=(const NoiseDatagramLinkOptions&) = default;
    NoiseDatagramLinkOptions(NoiseDatagramLinkOptions&&) noexcept = default;
    NoiseDatagramLinkOptions& operator=(NoiseDatagramLinkOptions&&) noexcept = default;
    ~NoiseDatagramLinkOptions() { keys.wipe(); }
};

// Prijaty a overeny UDP datagram.
struct ReceivedDatagram {
    uint64_t             seq = 0;
    uint16_t             stream_tag = 0;
    std::vector<uint8_t> payload;
    net::Endpoint        from{};
};

// Nespolehlivy sifrovany UDP datagramovy kanal bez KCP (zadne retransmise, zadny head-of-line blocking).
class NoiseDatagramLink {
public:
    virtual ~NoiseDatagramLink() = default;

    // Zasifruje a ihned odesle jeden UDP datagram na aktualni peer() (best-effort bez retransmisi;
    // zahozene datagramy v jadre/siti se nehlasí jako chyba).
    // Chyba: InvalidArgument (payload > kMaxDatagramPayload), Io (linka je zavrena), Internal.
    virtual Status send(ByteView payload, uint16_t stream_tag = 0) = 0;

    // Ceka nejdele `timeout_ms` (< 0 = bez meze, 0 = neblokujici) na jeden platny overeny datagram.
    // Neplatne, prehrane nebo cizi datagramy se tise zahodi (zapocitaji se do stats()) a cekani pokracuje.
    // Chyba: Timeout (vyprsel cas), Cancelled (preruseno wake()), Io (linka je zavrena).
    virtual Result<ReceivedDatagram> receive(int timeout_ms) = 0;

    // Prerusi cekajici nebo pristi receive(). Jedina metoda bezpecna z jineho vlakna.
    virtual void wake() noexcept = 0;

    // Zavre linku a bezpecne vynuluje klice (crypto::secureZero). Smi se volat VYHRADNE z
    // vlastnickeho vlakna (z jineho vlakna zavolej pouze wake() a pote close() na vlastnickem).
    virtual void close() noexcept = 0;

    virtual bool          isClosed() const noexcept = 0;
    virtual net::Endpoint peer() const noexcept = 0;
    virtual DatagramStats stats() const noexcept = 0;
    virtual std::string   description() const = 0;
};

// Vytvori datagramovy kanal nad otevrenym `UdpProbe`.
// Chyba: InvalidArgument (chybi soket nebo nepovolena adresa `peer`), Io (budik), Internal.
Result<std::unique_ptr<NoiseDatagramLink>> createNoiseDatagramLink(NoiseDatagramLinkOptions options);

}  // namespace ithaca::ap::transport
