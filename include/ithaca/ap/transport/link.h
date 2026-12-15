// @component apssh_transport
// @purpose   Port Link: spolehliva trubka binarnich zprav k protejsku (posli, pockej na udalost, zavri s kodem) a typy jejich udalosti.
// @depends   core
// @thread    any
//
// L1 protokolu apssh (docs/apssh/design.md, A3). Link nic nevi o identite ani obsahu; nese
// binarni zpravy tam i zpet a rekne, proc skoncil. Adaptery:
//   WebSocket pres TLS   websocket_link.h (provoz: relay na portu 443)
//   trubka v pameti      memory_link.h (testy celeho spojeni v procesu)
//   WebSocket pres proxy prijde v M1b (spike S7) - dalsi adapter tehoz portu, viz docs/api/apssh_transport.md
//
// Model vlaken: Link patri JEDNOMU vlaknu, ktere na nem ceka v poll(); nema vlastni vlakno ani
// zpetna volani. Jedina metoda pro cizi vlakna je wake() - prerusi poll(), aby vlakno spojeni
// obslouzilo prikaz aplikace. Vlakno spojeni dava LinkRunner (link_runner.h).
// Hranice zprav protokol apssh nepouziva (nese proud bajtu), krome prvni zpravy datove nohy.
#pragma once

#include <ithaca/core/result.h>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <span>
#include <string>
#include <vector>

namespace ithaca::net {
class Waker;
}

namespace ithaca::apssh::transport {

using ByteView = std::span<const uint8_t>;

// Proc se spojeni nepodarilo otevrit (vycet connect_failure katalogu logu).
enum class ConnectFailure : uint8_t {
    None,
    Dns,           // jmeno nejde prelozit
    Tcp,           // zadna adresa spojeni neprijala
    Tls,           // handshake TLS selhal
    Certificate,   // certifikat serveru neprosel overenim
    WebSocket,     // odpoved HTTP neni platny prechod na WebSocket (i jiny stav nez 101)
    Timeout,       // vyprsela mez otevreni
    Proxy,         // HTTP proxy nedostupna, odmitla nebo chce udaje, ktere nemame
};
// "dns", "tcp", "tls", "certificate", "websocket", "timeout"; pro None prazdny text. RT-SAFE.
const char* connectFailureName(ConnectFailure failure) noexcept;

// Kdo nebo co linku ukoncilo.
enum class LinkCloseCause : uint8_t {
    Local,              // zavrela ji tato strana (close())
    Peer,               // protejsek poslal zaviraci ramec
    Network,            // spojeni spadlo nebo skoncilo bez zaviraciho ramce, vyprsel keepalive
    ProtocolViolation,  // protejsek porusil protokol transportu (textova zprava, vadny ramec, prilis velka zprava)
};
// "local", "peer", "network", "protocol". RT-SAFE.
const char* linkCloseCauseName(LinkCloseCause cause) noexcept;

// Kody zavreni WebSocketu, ktere protokol apssh pouziva (RFC 6455, 7.4; 4xxx = relay).
inline constexpr uint16_t kCloseNormal = 1000;
inline constexpr uint16_t kCloseProtocolError = 1002;
inline constexpr uint16_t kCloseUnsupportedData = 1003;
inline constexpr uint16_t kCloseNoStatus = 1005;        // zaviraci ramec bez kodu (jen v udalosti, neposila se)
inline constexpr uint16_t kCloseAbnormal = 1006;        // spojeni skoncilo bez zaviraciho ramce (jen v udalosti)
inline constexpr uint16_t kCloseMessageTooBig = 1009;
inline constexpr uint16_t kCloseTokenInvalid = 4001;    // datova noha: relay odmitl session_token
inline constexpr uint16_t kClosePairTimeout = 4002;     // datova noha: druha noha neprisla

struct LinkClosed {
    LinkCloseCause cause = LinkCloseCause::Network;
    uint16_t       code = kCloseAbnormal;   // kod zavreni (u Peer kod protejsku, u Local nas)
    std::string    detail;                  // anglicky pro log; bez tajemstvi
};

struct LinkEvent {
    enum class Kind : uint8_t {
        None,      // uplynul cas, nebo se behem cekani uvolnila fronta k odeslani (zpetny tlak)
        Woken,     // nekdo zavolal wake()
        Message,   // prisla binarni zprava (`message`)
        Closed,    // linka skoncila (`closed`); dalsi poll() vraci totez
    };
    Kind                 kind = Kind::None;
    std::vector<uint8_t> message;
    LinkClosed           closed;
};

class Link {
public:
    virtual ~Link() = default;

    // Zaradi binarni zpravu k odeslani a odesle, co jde hned; zbytek odchazi behem poll().
    // Chyba: InvalidArgument (prazdna nebo prilis velka zprava), Io (linka je zavrena).
    virtual Status send(ByteView message) = 0;
    // Odesila cekajici data a ceka na udalost nejdele `timeout_ms` (< 0 = bez meze).
    virtual LinkEvent poll(int timeout_ms) = 0;
    // Zahaji radne zavreni s kodem; konec ohlasi poll() udalosti Closed (nejpozdeji za par sekund,
    // i kdyz protejsek neodpovi). Opakovane volani nic nedela.
    virtual void close(uint16_t code = kCloseNormal) = 0;
    // Prerusi poll() (ted nebo pristi). JEDINA metoda volatelna z jineho vlakna; neblokuje.
    virtual void wake() noexcept = 0;
    // Pozastavi / obnovi prijem: pozastavena linka necte ze site (zpetny tlak dela TCP).
    virtual void setReceiving(bool receiving) = 0;
    // Bajty zarazene k odeslani, ktere jeste neodesly do site.
    virtual size_t pendingBytes() const noexcept = 0;
    // Popis protejsku pro log ("203.0.113.7:443, TLSv1.3"); smi byt prazdny.
    virtual std::string description() const = 0;
};

// Vysledek otevreni linky: bud `link`, nebo duvod.
struct LinkOpenResult {
    std::unique_ptr<Link> link;
    ConnectFailure        failure = ConnectFailure::None;
    Error                 error;   // text pro log (u WebSocket napr. "HTTP status 404")
};

// Otevre novou linku (blokuje nejdele po mez adapteru). `cancel`: probuzeni budiku pokus ukonci
// (vysledek je pak chyba Cancelled s ConnectFailure::Timeout). Vola se z vlakna spojeni, pro
// kazdy pokus znovu.
using LinkOpener = std::function<LinkOpenResult(net::Waker* cancel)>;

}  // namespace ithaca::apssh::transport
