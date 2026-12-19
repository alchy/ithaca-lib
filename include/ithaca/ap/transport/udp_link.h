// @component ap_transport
// @purpose   Link po prime ceste UDP: nalezeni cesty, KCP pro spolehlivost, kazdy datagram se znackou HMAC.
// @depends   core, crypto, net
// @thread    any
//
// Datagram: [znacka 16 B][poradi 8 B big-endian][typ 1 B][obsah]. Znacka = HMAC-SHA-256 (zkraceny)
// nad poradim, typem a obsahem klicem smeru odvozenym z klice, ktery znaji jen obe overena zarizeni;
// vadny nebo prehrany datagram se zahodi bez odpovedi, takze KCP zpracuje jen pakety protejsku.
//
// Nalezeni cesty (obe strany se obsluhuji pres poll()): `probe` na vsechny kandidaty, zpet
// `probe_ack`; volajici vybere prvni adresu s odpovedi a posle `nominate`, volany od te chvile
// posila na adresu, odkud prislo, a odpovi `nominate_ack`. Pak je ready(). Mez cekani ma volajici
// kodu. Dal typy `data` (segment KCP), `ping` (udrzovani) a `close` (kod; az po potvrzeni vsech dat).
// Vlakno: jako kazda Link.
#pragma once

#include <ithaca/ap/transport/link.h>
#include <ithaca/core/result.h>
#include <ithaca/crypto/secret_bytes.h>
#include <ithaca/net/punch.h>

#include <array>
#include <memory>
#include <vector>

namespace ithaca::ap::transport {

struct UdpLinkOptions {
    std::shared_ptr<net::UdpProbe> socket;               // otevreny; z nej byly sebrany kandidati
    std::vector<net::Endpoint>     candidates;           // adresy protejsku
    std::array<uint8_t, 32>        key{};                // spolecny, z overene relace `direct`
    bool                           initiator = false;    // volajici: vybira cestu
    bool                           drop_first_message = false;   // prvni zprava relace je token nohy relay
    bool                           allow_loopback = false;       // jen pro mistni testy (jinak se 127.0.0.0/8 odmita)
    int                            probe_interval_ms = 100;
    int                            ping_interval_ms = 5000;
    int                            dead_after_ms = 20000;

    UdpLinkOptions() = default;
    UdpLinkOptions(const UdpLinkOptions&) = default;
    UdpLinkOptions& operator=(const UdpLinkOptions&) = default;
    UdpLinkOptions(UdpLinkOptions&&) noexcept = default;
    UdpLinkOptions& operator=(UdpLinkOptions&&) noexcept = default;
    ~UdpLinkOptions() { crypto::secureZero(key.data(), key.size()); }
};

class UdpLink : public Link {
public:
    // Cesta je nalezena a potvrzena z obou stran.
    virtual bool          ready() const noexcept = 0;
    virtual net::Endpoint peer() const noexcept = 0;   // vybrana adresa; port 0 = jeste zadna
    // Pristi send() se zahodi (token nohy relay, ktery protejsek necte).
    virtual void          dropNextMessage() noexcept = 0;
};

// Chyba: InvalidArgument (bez soketu nebo kandidatu), Io (budik).
Result<std::unique_ptr<UdpLink>> createUdpLink(UdpLinkOptions options);

}  // namespace ithaca::ap::transport
