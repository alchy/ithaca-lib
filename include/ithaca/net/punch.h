// @component net
// @purpose   Zkouska prime cesty UDP: mistni adresy, vnejsi adresa (STUN) a vzajemne oslovovani s overenim.
// @depends   core
// @thread    any
//
// Obe strany znaji stejny nahodny `token` (dostaly ho sifrovanym kanalem) a adresy protejsku. Posilaji
// na ne kratke pakety; paket bez spravneho tokenu se zahodi bez odpovedi. Prijaty "ping" se vraci jako
// "pong" na adresu, odkud prisel (i kdyz v seznamu neni). Prijaty pong = cesta funguje oboma smery.
// Jen IPv4.
#pragma once

#include <ithaca/core/result.h>

#include <array>
#include <cstdint>
#include <functional>
#include <span>
#include <string>
#include <vector>

namespace ithaca::net {

class Waker;

inline constexpr size_t kPunchCandidateMax = 8;

struct Endpoint {
    std::array<uint8_t, 4> address{};
    uint16_t               port = 0;

    bool        operator==(const Endpoint&) const = default;
    std::string text() const;   // "192.0.2.1:4000"
};

// Overi, ze cizi kandidat neni port 0 ani nebezpecna IPv4 adresa (0/8, 127/8, 169.254/16, 224/4, 240/4).
// `allow_loopback` je urceno jen pro lokalni testy. Vlakno: libovolne, RT-SAFE.
bool isAllowedPeerCandidate(const Endpoint& endpoint, bool allow_loopback = false) noexcept;

struct PunchOptions {
    std::array<uint8_t, 16> token{};
    int                     duration_ms = 8000;
    int                     interval_ms = 200;
    bool                    allow_loopback = false;   // jen pro mistni testy (jinak se 127.0.0.0/8 odmita)
    std::function<bool()>   cancelled;
};

struct PunchResult {
    bool     connected = false;   // prisel pong: tam i zpet
    bool     heard = false;       // prisel aspon ping: od protejsku k nam
    Endpoint peer;                // odkud prisel prvni pong (jinak ping)
    uint32_t rtt_ms = 0;          // nejmensi namerena odezva
    uint32_t sent = 0;
    uint32_t received = 0;
};

class UdpProbe {
public:
    UdpProbe() = default;
    ~UdpProbe();
    UdpProbe(const UdpProbe&) = delete;
    UdpProbe& operator=(const UdpProbe&) = delete;

    Status   open();             // 0.0.0.0, port prideli system
    void     close() noexcept;   // zavre soket (bezpecne i opakovane)
    uint16_t localPort() const;

    // Adresy sitovych rozhrani tohoto pocitace (bez smycky) s portem soketu.
    std::vector<Endpoint> localCandidates() const;
    // Vnejsi adresa podle serveru STUN (RFC 8489, Binding). Chyby: NotFound, Timeout, Format.
    Result<Endpoint> stunMapped(const std::string& host, uint16_t port, int timeout_ms);
    PunchResult      punch(std::span<const Endpoint> peers, const PunchOptions& options);

    // Soket po zkousce nese dalsi provoz (prima cesta).
    void sendDatagram(const Endpoint& to, std::span<const uint8_t> data);
    // Ceka nejdele `timeout_ms` na datagram nebo probuzeni `waker` (smi byt nullptr). Vraci delku
    // datagramu (> 0); 0 = nic (cas nebo probuzeni - pak `*woken` = true a budik je zruseny);
    // < 0 = skutecna chyba soketu.
    int receiveDatagram(std::span<uint8_t> buffer, Endpoint& from, int timeout_ms, Waker* waker, bool* woken);

private:
    intptr_t socket_ = -1;
    uint16_t port_ = 0;
};

}  // namespace ithaca::net
