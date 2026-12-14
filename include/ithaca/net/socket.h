// @component net
// @purpose   Sokety TCP nad Winsock a BSD sokety: spojeni podle jmena s casovou mezi, neblokujici cteni a zapis, cekani s budikem, naslouchani, par spojenych soketu.
// @depends   core
// @thread    any
//
// Nejnizsi sitova vrstva knihovny (L0). Jedno rozhrani, dva adaptery v jednom souboru zdroje
// (Winsock na Windows, BSD sokety na Linuxu a macOS). Nic nevi o TLS ani o protokolech nad sebou.
//
//   auto socket = net::TcpSocket::connect("relay.example.org", 443, {});   // getaddrinfo, adresy po rade
//   socket.value().send(bytes);                                            // neblokuje: Ok / WouldBlock / ...
//   socket.value().wait(true, false, 1000, &waker);                        // ceka na data, budik nebo cas
//
// Soket je po spojeni vzdy NEBLOKUJICI: send() a receive() se hned vrati (IoStatus::WouldBlock,
// kdyz by cekaly) a ceka se jen ve wait(). Cekani jde z jineho vlakna prerusit budikem (Waker) -
// tak vlakno spojeni obslouzi zaroven sit i prikazy aplikace bez dotazovani v kratkych intervalech.
//
// Vlakno: jeden soket patri jednomu vlaknu; Waker::wake() smi volat kdokoli. NENI RT-SAFE
// (systemova volani, DNS). Preklad jmena (getaddrinfo) blokuje a prerusit nejde - trva nejdele,
// kolik dovoli resolver systemu.
// Chyby: Result / Status s kody NotFound (jmeno nejde prelozit), Timeout, Io (soket), Cancelled
// (preruseno budikem), InvalidArgument.
#pragma once

#include <ithaca/core/result.h>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <utility>

namespace ithaca::net {

// Popisovac soketu systemu (SOCKET na Windows, int jinde) v jednom typu; -1 = zadny.
using SocketHandle = intptr_t;
inline constexpr SocketHandle kNoSocket = -1;

// Vysledek neblokujici operace.
enum class IoStatus : uint8_t {
    Ok,          // preneseno `bytes` bajtu (aspon 1)
    WouldBlock,  // ted to nejde; pockej ve wait()
    Closed,      // protejsek radne zavrel svuj smer (jen receive)
    Failed,      // chyba soketu (spojeni spadlo)
};
struct IoResult {
    IoStatus status = IoStatus::Failed;
    size_t   bytes = 0;
};

// Budik: prerusi wait() jineho vlakna. Vlakno: wake() libovolne (i opakovane), ostatni vlastnik.
class Waker {
public:
    // Chyba: Io (system nedal rouru / soket).
    static Result<std::unique_ptr<Waker>> create();
    ~Waker();
    Waker(const Waker&) = delete;
    Waker& operator=(const Waker&) = delete;

    // Probudi cekajici wait(); kdyz nikdo neceka, probudi pristi. Neblokuje, chybu nehlasi.
    void wake() noexcept;
    // Zrusi cekajici probuzeni (vola vlastnik po navratu z wait()).
    void reset() noexcept;
    // Ceka jen na probuzeni, nejdele timeout_ms (< 0 = bez meze). true = prislo probuzeni (a je
    // zruseno), false = uplynul cas. Vlakno: vlastnik.
    bool wait(int timeout_ms) noexcept;
    // Popisovac, na kterem wait() ceka na probuzeni.
    SocketHandle waitHandle() const noexcept { return read_; }

private:
    Waker() = default;
    SocketHandle read_ = kNoSocket;
    SocketHandle write_ = kNoSocket;
};

// Co se stalo behem wait().
struct WaitResult {
    bool readable = false;
    bool writable = false;
    bool woken = false;     // budik
    bool timed_out = false;
    bool failed = false;    // chyba cekani (soket je zavreny nebo vadny)
};

struct ConnectOptions {
    int  timeout_ms = 10000;   // mez pro VSECHNY adresy dohromady (DNS se do ni nepocita)
    bool no_delay = true;      // TCP_NODELAY: male ramce odchazeji hned (Nagle vypnuty)
    bool keep_alive = true;    // SO_KEEPALIVE: mrtve spojeni pozna i system
};

// Spojeny soket TCP. Prenositelny (move), nekopirovatelny; destruktor soket zavre.
class TcpSocket {
public:
    TcpSocket() noexcept = default;
    ~TcpSocket();
    TcpSocket(TcpSocket&& other) noexcept;
    TcpSocket& operator=(TcpSocket&& other) noexcept;
    TcpSocket(const TcpSocket&) = delete;
    TcpSocket& operator=(const TcpSocket&) = delete;

    // Prelozi jmeno (IPv4 i IPv6) a zkousi adresy v poradi resolveru, dokud se jedna nespoji nebo
    // nevyprsi mez. `cancel` (smi byt nullptr): probuzeni budiku pokus ukonci.
    // Chyba: InvalidArgument (prazdne jmeno, port 0), NotFound (jmeno nejde prelozit), Timeout,
    // Io (zadna adresa neprijala spojeni; text nese posledni chybu), Cancelled.
    static Result<TcpSocket> connect(const std::string& host, uint16_t port, const ConnectOptions& options,
                                     Waker* cancel = nullptr);
    // Dva navzajem spojene sokety v jednom procesu (proud bajtu obema smery), oba neblokujici. Pro
    // knihovny, ktere chteji popisovac soketu misto vlastniho proudu (SSH nad relaci apssh).
    // POSIX: socketpair(AF_UNIX) - zadna adresa, nikdo cizi se pripojit nemuze. Windows: spojeni TCP
    // pres 127.0.0.1 na port vybrany systemem; naslouchani trva jen po dobu vzniku paru a prijaty
    // protejsek se overi proti adrese vlastniho konce (cizi proces, ktery by se stihl pripojit, je
    // odmitnut a vraci se chyba). Chyba: Io.
    static Result<std::pair<TcpSocket, TcpSocket>> pair();

    bool isOpen() const noexcept { return handle_ != kNoSocket; }
    // Neblokujici zapis a cteni. Prazdny vstup = Ok s 0 bajty.
    IoResult send(std::span<const uint8_t> data) noexcept;
    IoResult receive(std::span<uint8_t> buffer) noexcept;
    // Ceka, az pujde cist / psat, prijde budik (`waker` smi byt nullptr), nebo uplyne cas
    // (timeout_ms < 0 = bez meze). Kdyz neni o co zadat (oba priznaky false), ceka jen na budik a cas.
    WaitResult wait(bool want_read, bool want_write, int timeout_ms, Waker* waker) noexcept;
    // Zavre odchozi smer (FIN); cist jde dal.
    void shutdownSend() noexcept;
    // Zavre soket. Opakovane volani je dovolene.
    void close() noexcept;

    // Adresa protejsku ("203.0.113.7:443", "[2001:db8::1]:443"); prazdne, kdyz soket neni otevreny.
    const std::string& peerAddress() const noexcept { return peer_address_; }
    SocketHandle handle() const noexcept { return handle_; }
    // Vzda se popisovace a vrati ho (soket uz nezavre - vlastnikem je volajici); kNoSocket, kdyz
    // soket neni otevreny.
    SocketHandle release() noexcept;

private:
    friend class TcpListener;
    SocketHandle handle_ = kNoSocket;
    std::string  peer_address_;
};

// Naslouchajici soket (testy, pozdeji prima cesta). Prijata spojeni jsou neblokujici TcpSocket.
class TcpListener {
public:
    TcpListener() noexcept = default;
    ~TcpListener();
    TcpListener(TcpListener&& other) noexcept;
    TcpListener& operator=(TcpListener&& other) noexcept;
    TcpListener(const TcpListener&) = delete;
    TcpListener& operator=(const TcpListener&) = delete;

    // Nasloucha na adrese ("127.0.0.1", "::1", "0.0.0.0") a portu; port 0 = vybere system (port()).
    // Chyba: InvalidArgument (adresa neni ciselna), Io.
    static Result<TcpListener> listen(const std::string& address, uint16_t port);
    // Prijme jedno spojeni; ceka nejdele timeout_ms. Chyba: Timeout, Cancelled (budik), Io.
    Result<TcpSocket> accept(int timeout_ms, Waker* waker = nullptr);
    uint16_t port() const noexcept { return port_; }
    void close() noexcept;

private:
    SocketHandle handle_ = kNoSocket;
    uint16_t     port_ = 0;
};

}  // namespace ithaca::net
