# `ithaca::net` – sokety TCP (komponenta `net`)

Cíl CMake `ithaca::net` (statická knihovna). Staví se jen s volbou `ITHACA_LIB_WITH_AP=ON`.
Je to nejnižší síťová vrstva knihovny (L0 protokolu ap, [ap/design.md](../ap/design.md),
kap. A2 a A3) – první kód knihovny, který sahá na síť.

## Účel

Jedno malé rozhraní nad sokety systému se stejným chováním na Windows (Winsock), Linuxu a macOS
(BSD sokety):

- spojení TCP podle jména (IPv4 i IPv6, adresy v pořadí resolveru) s časovou mezí,
- **neblokující** čtení a zápis – operace se hned vrátí, čeká se jen na jednom místě (`wait`),
- **budík** (`Waker`): jiné vlákno čekání přeruší, takže vlákno spojení obslouží síť i příkazy
  aplikace bez dotazování v krátkých intervalech,
- naslouchání (`TcpListener`) pro testy a pozdější přímou cestu.

Komponenta nic neví o TLS, WebSocketu ani o protokolu ap; TLS je v [`crypto`](crypto.md)
(`TlsClient` nad portem `ByteStream`), WebSocket v [`ap_transport`](ap_transport.md).

## Závislosti

- Komponenta `core` (`Result<T>`, `Status`).
- Systém: Windows `ws2_32` (Winsock 2, inicializuje se při prvním použití); Linux a macOS jen libc.
- Připojení: `target_link_libraries(muj-cil PRIVATE ithaca::net)`, `#include <ithaca/net/socket.h>`.

## Vlákna a real-time

- Jeden soket patří jednomu vláknu. `Waker::wake()` smí volat kdokoli, i opakovaně.
- **Nic není `RT-SAFE`** (systémová volání, DNS). Nevolat z audio vlákna.
- Překlad jména (`getaddrinfo`) blokuje a přerušit nejde – trvá nejdéle, kolik dovolí resolver
  systému. Do meze `ConnectOptions::timeout_ms` se nepočítá.

## Hlavičky

| Hlavička | Obsah |
|---|---|
| `ithaca/net/socket.h` | `TcpSocket`, `TcpListener`, `Waker`, `ConnectOptions`, `ListenOptions`, `ListenError`, `listenErrorFromSystem`, `IoStatus` / `IoResult`, `WaitResult` |
| `ithaca/net/punch.h` | `UdpProbe`, `Endpoint`, `PunchOptions`, `PunchResult`, `isAllowedPeerCandidate` – UDP průzkum a STUN s OS CSPRNG, porovnáním tokenu v konstantním čase a filtrací nebezpečných cizích kandidátů (port `0`, `0.0.0.0/8`, `127.0.0.0/8`, `169.254.0.0/16`, `224.0.0.0/4`, `240.0.0.0/4`; `allow_loopback = false` ve výchozím nastavení) |

## Klíčové typy

| Typ | Co dělá |
|---|---|
| `TcpSocket::connect(host, port, options, cancel)` | přeloží jméno a zkouší adresy po řadě, dokud se jedna nespojí nebo nevyprší mez; budík `cancel` pokus ukončí |
| `TcpSocket::send` / `receive` | neblokující; `IoStatus::Ok` (přeneseno aspoň 1 B), `WouldBlock`, `Closed` (protějšek zavřel svůj směr), `Failed` |
| `TcpSocket::wait(want_read, want_write, timeout_ms, waker)` | čeká na čtení, zápis, budík nebo čas |
| `TcpSocket::shutdownSend`, `close`, `peerAddress` | zavření odchozího směru (FIN), zavření, adresa protějšku pro log |
| `TcpSocket::pair()` | dva navzájem spojené neblokující sokety v jednom procesu (most pro knihovnu, která chce popisovač soketu – např. libssh). Linux a macOS: `socketpair(AF_UNIX)`; Windows: spojení přes `127.0.0.1` na port od systému, naslouchání se hned zavře a ověří se, že přijatý soket je druhý konec našeho spojení |
| `TcpSocket::release()` | vzdá se popisovače a vrátí ho (soket ho už nezavře – vlastníkem je volající) |
| `Waker` | budík: `wake()` z libovolného vlákna, `wait(timeout_ms)`, `reset()` |
| `TcpListener::listen(address, port)` / `accept(timeout_ms, waker)` | naslouchání na číselné adrese; port 0 vybere systém (`port()`) |
| `TcpListener::listen(address, port, options, &error)` | totéž s volbami `ListenOptions` a druhem chyby `ListenError` (viz [Naslouchání s druhem chyby](#naslouchání-s-druhem-chyby)) |
| `TcpListener::handle()` | popisovač naslouchání (`kNoSocket` = zavřeno) pro cizí smyčku událostí (`poll`, libssh `ssh_event_add_fd`); když hlásí čtení, `accept(0)` spojení převezme (viz [Naslouchání v cizí smyčce](#naslouchání-v-cizí-smyčce)) |
| `ListenOptions` | `dual_stack` (výchozí `true`: adresa IPv6 jako `::` přijímá i IPv4), `resolve_name` (výchozí `false`: smí být jméno, např. `localhost`; překlad blokuje), `backlog` (16) |
| `ListenError` | `None`, `AddressInUse`, `PermissionDenied`, `AddressUnavailable`, `Other` |
| `listenErrorFromSystem(code)` | čistá funkce: kód chyby systému z `bind`/`listen` (errno, na Windows `WSAGetLastError`) → `ListenError` |
| `ConnectOptions` | `timeout_ms` (10 s pro všechny adresy dohromady), `no_delay` (Nagle vypnutý – malé rámce odcházejí hned), `keep_alive` |

Spojený soket je vždy neblokující, s `TCP_NODELAY` a `SO_KEEPALIVE` (obojí jde volbou vypnout).
Na Linuxu a macOS se neposílá `SIGPIPE` (`MSG_NOSIGNAL`, resp. `SO_NOSIGPIPE`) a popisovače se
nedědí do potomků (`CLOEXEC`).

## Měření cesty

`route.h`: `traceRoute(host, options)` vrátí skoky po routerech k počítači (`ttl`, adresa 4 / 16 B
nebo nic, prostřední odezva v ms) a zda odpověděl sám cíl. Nepotřebuje práva správce na všech třech
platformách: Windows `IcmpSendEcho` / `Icmp6SendEcho2`, Linux datagramový ICMP soket (nebo UDP) s
frontou chyb soketu (`IP_RECVERR`), macOS / BSD neprivilegovaný datagramový `SOCK_DGRAM` +
`IPPROTO_ICMP` / `IPPROTO_ICMPV6` s `IP_TTL` / `IPV6_UNICAST_HOPS` a `poll()` + `recvfrom()`. Na
ostatních systémech vrací `Unsupported`. Volání blokuje; mlčící routery ho prodlužují, meze jsou v
`RouteOptions` (nejvýš 64 skoků, po 8 mlčících za sebou konec, celkem 90 s). `addressText` a
`reverseName` převedou adresu na text a na jméno z DNS.

## Naslouchání s druhem chyby

Kdo potřebuje rozlišit, **proč** naslouchání selhalo (obsazený port, chybějící oprávnění, adresa,
která není rozhraním počítače), volá `TcpListener::listen` se čtyřmi argumenty. Původní
`listen(address, port)` se nemění.

- **Parametry:** `address` – číselná adresa (`"127.0.0.1"`, `"::"`, `"0.0.0.0"`) nebo s
  `resolve_name = true` i jméno (použije se první adresa z `getaddrinfo`; číselná adresa funguje
  i s `resolve_name`); `port` – 0 = vybere
  systém; `options` – `ListenOptions`; `error` – smí být `nullptr`, jinak dostane `None` při úspěchu
  a druh chyby při selhání.
- **Soket:** Linux a macOS `SO_REUSEADDR` (port jde po zavřeném spojení hned znovu použít; dva
  naslouchající sokety na stejné adrese a portu dál nejdou), Windows `SO_EXCLUSIVEADDRUSE` (port
  nepřevezme jiný proces; po zavření naslouchání s otevřenými spojeními může nové `listen` na
  týž port chvíli vracet `AddressInUse`, typicky do 2–4 minut; pomůže zkusit později nebo jiný port).
  U adresy IPv6 `IPV6_V6ONLY = 0` s `dual_stack` (soket přijme IPv4 i IPv6), jinak `1` (jen IPv6).
- **Volba soketu nejde nastavit:** když systém nedovolí `IPV6_V6ONLY` nebo (Windows) `SO_EXCLUSIVEADDRUSE`,
  `listen` selže s kódem `Io` a druhem `Other` (ne `PermissionDenied`: to je jen chyba `bind`, viz
  tabulka). Neslouchá se tedy nikdy se slabší ochranou nebo jinou rodinou adres, než volby slibují.
  `Other` záměrně nerozlišuje, která volba selhala (volající to nemá jak opravit); číslo chyby
  systému je v textu chyby (`error.message` z `Result`, např. „setsockopt failed (system error 10022)“).
- **Překrývající se naslouchání** = stejný port, jedna adresa obecná (`0.0.0.0`, nebo `::` s
  `dual_stack`), druhá konkrétní IPv4 (`127.0.0.1`). Pro `::` bez `dual_stack` platí totéž jen
  s konkrétní adresou IPv6 (`::1`). Chování podle systému:

  „Druhý soket“ = jakýkoli jiný soket na týž port: jiný proces, nebo i další `listen` téhož programu.

  | Systém | druhý soket na `127.0.0.1:P`, pak naše `0.0.0.0:P` / `::` | naše `0.0.0.0:P` / `::`, pak druhý soket na `127.0.0.1:P` |
  |---|---|---|
  | Linux | `AddressInUse` | druhý `bind` selže (přes `listen` této knihovny: `AddressInUse`) |
  | Windows | selže: `AddressInUse`, nebo `PermissionDenied`, drží-li druhý soket port výhradně (`SO_EXCLUSIVEADDRUSE`) | druhý `bind` selže (náš `SO_EXCLUSIVEADDRUSE`); `AddressInUse` nebo `PermissionDenied` |
  | macOS / BSD | **uspěje** (náš soket má `SO_REUSEADDR`) | druhý `bind` **uspěje**, když druhý soket má `SO_REUSEADDR` (`listen` této knihovny ho má vždy) |

  Na Windows proto pro překryv kontrolujte obě hodnoty (který kód Winsock vrátí, testy neověřují).
  Na macOS tedy port „obsazený“ jinou adresou chybu nehlásí (`AddressInUse` jen u stejné adresy
  a portu) a spojení na `127.0.0.1:P` dostane soket s konkrétní adresou (ten cizí), ostatní ten
  náš. Stejně se na macOS chová i `ssh -L` z OpenSSH.
- **Rozhraní:** `"::"` a `"0.0.0.0"` = **všechna** rozhraní, port je vidět ze sítě. Jen pro tento
  počítač: `"127.0.0.1"` nebo `"::1"` (obojí najednou = dva objekty `TcpListener`).
- **Chyby:**

  | Kód | `ListenError` | Kdy |
  |---|---|---|
  | `InvalidArgument` | `AddressUnavailable` | prázdná adresa; jméno bez `resolve_name` |
  | `NotFound` | `AddressUnavailable` | jméno nejde přeložit (`resolve_name`); patří sem i dočasně nedostupné DNS – nerozlišuje se |
  | `Io` | `AddressInUse` | port drží jiný soket (`EADDRINUSE` / `WSAEADDRINUSE`); na Windows to bývá i port, který jiný proces drží výhradně (pak ale může přijít `WSAEACCES` = `PermissionDenied`, o řádek níž) |
  | `Io` | `PermissionDenied` | `bind` bez oprávnění (`EACCES`, `EPERM` / `WSAEACCES`): port pod 1024 na Linuxu bez root (macOS od verze 10.14 Mojave nízké porty běžnému uživateli dovolí), sandbox, vyhrazený port Windows. Na Windows `WSAEACCES` znamená i port, který jiný proces drží výhradně (`SO_EXCLUSIVEADDRUSE`), nebo port z rozsahu vyhrazeného systémem (např. Hyper-V; seznam ukáže `netsh int ipv4 show excludedportrange protocol=tcp`). Z chyby se to rozlišit nedá; uživateli poradit jiný port |
  | `Io` | `AddressUnavailable` | adresa není rozhraním počítače nebo rodina není k dispozici (`EADDRNOTAVAIL`, `EAFNOSUPPORT` / `WSAEADDRNOTAVAIL`, `WSAEAFNOSUPPORT`); neplatná adresa pro `bind` (`EINVAL` / `WSAEINVAL`, např. link-local IPv6 bez scope) |
  | `Io` | `Other` | jiná chyba systému |

  Text chyby nese číslo chyby systému, nikdy adresu ani jméno.
- **Návrat:** `Result<TcpListener>` (komponenta `core`, [core.md](core.md)): `ok()`, `value()`,
  `error()` (typ `Status` = `ithaca::Error` s polem `code` typu `ErrorCode`; úspěch funkce bez
  hodnoty vrací `okStatus()`).
- **Port:** `uint16_t port() const` – skutečný port (i když se předal 0).
- **Vlastník:** `TcpListener` jen přesouvat (kopírovat nejde); výchozí konstruktor dá prázdný
  objekt, který nenaslouchá (`accept` na něm i po `close()` vrátí `InvalidArgument`). Naslouchání trvá, dokud objekt žije
  – destruktor nebo `close()` port uvolní. Kdo chce naslouchat dál, drží objekt (např. jako člen
  třídy), funkce, která vrací jen `Status`, ho nesmí nechat zaniknout.
- **Jméno:** s `resolve_name` se naslouchá jen na **jedné** adrese – první z `getaddrinfo`. Pro
  `localhost` to bývá `::1` (jen IPv6, `dual_stack` se smyčky IPv4 netýká) nebo `127.0.0.1` podle
  systému – klient na druhou rodinu pak dostane odmítnuté spojení. Kdo chce `localhost` pro
  IPv4 i IPv6 (jako OpenSSH `-L`), otevře dva objekty: `127.0.0.1` a `::1`.
- **Přijetí:** `accept(timeout_ms, waker = nullptr)` vrací `Result<TcpSocket>` (přijaté spojení
  vlastní volající; zničením se zavře); chyba `Timeout` (jen když se nikdo nespojil v mezi),
  `Cancelled` (budík), `InvalidArgument` (zavřené naslouchání), `Io`. Rozlišuje se podle
  `result.error().code == ErrorCode::Timeout`.
- **Vlákno:** libovolné mimo RT; s `resolve_name` blokuje v resolveru.

```cpp
#include <ithaca/net/socket.h>

using namespace ithaca;

net::ListenOptions options;                 // dual_stack = true: "::" přijme i IPv4
net::ListenError   why = net::ListenError::None;
// "::" = všechna rozhraní (IPv4 i IPv6) – port je vidět ze sítě; jen místně "127.0.0.1" / "::1".
auto listener = net::TcpListener::listen("::", 0, options, &why);
if (!listener.ok()) {
    if (why == net::ListenError::AddressInUse) { /* port obsazen */ }
    return listener.error();
}
uint16_t port = listener.value().port();     // port od systému
auto client = listener.value().accept(1000);  // Timeout, Cancelled, Io
if (!client.ok() && client.error().code == ErrorCode::Timeout) { /* nikdo se nespojil */ }

net::ListenOptions by_name;
by_name.resolve_name = true;                  // "localhost": jedna adresa, první z resolveru
auto local = net::TcpListener::listen("localhost", 8080, by_name, &why);
```

Python: komponenta `net` nemá vazbu do Pythonu (sokety Pythonu má knihovna jazyka); to platí i pro
tuto funkci.

## Chyby

Obecné kódy (`connect`, `accept`, `wait`). Naslouchání s druhem chyby má vlastní tabulku v části
„Naslouchání s druhem chyby“.

| Kód | Kdy |
|---|---|
| `InvalidArgument` | prázdné jméno, port 0 u `connect` (u `listen` port 0 = port vybere systém), nečíselná adresa pro naslouchání (bez `resolve_name`) |
| `NotFound` | jméno nejde přeložit |
| `Timeout` | vypršela mez spojení nebo přijetí |
| `Io` | žádná adresa spojení nepřijala (text nese poslední chybu systému), chyba soketu |
| `Cancelled` | přerušeno budíkem |

## Příklad

Přeložený příklad (spojení na `127.0.0.1` a jedna zpráva; naslouchání s druhem chyby) je `tests/net/example_net.cpp`
(test `test_net_example`); zkráceně:

```cpp
#include <ithaca/net/socket.h>

using namespace ithaca;

auto waker = net::Waker::create();                                   // budík pro přerušení čekání
auto socket = net::TcpSocket::connect("relay.example.org", 443, {}, waker.value().get());
if (!socket.ok()) return socket.error();                             // NotFound, Timeout, Io, Cancelled

const uint8_t request[] = {'h', 'i'};
net::IoResult sent = socket.value().send(request);                   // neblokuje
net::WaitResult ready = socket.value().wait(true, false, 1000, waker.value().get());
if (ready.readable) {
    uint8_t buffer[4096];
    net::IoResult received = socket.value().receive(buffer);         // Ok / WouldBlock / Closed / Failed
}
```

## Testy

`tests/net/` (`test_net_socket`, `test_net_listen_error`, `test_net_example`), vše na smyčce:
naslouchání s volbami (`AddressInUse` u druhého naslouchání na stejnou adresu a port, `AddressUnavailable` u
`192.0.2.1`, prázdné adresy a jména, `resolve_name` s `localhost`, `::` s `dual_stack` přijme i
`127.0.0.1` a bez něj ne, na Linuxu bez root nízký port = `PermissionDenied`) a převod
`listenErrorFromSystem`; přenos oběma směry a řádný konec (`Closed`), pár spojených soketů
(`pair`, `release`), port, na kterém nikdo neposlouchá (`Io`), špatné parametry, budík při čekání
na soket i při spojování (`Cancelled`). Časové limity spojování a jméno s více adresami
(`localhost`) zkoušejí testy transportu (`test_ap_network_websocket_link`).
Netestuje se: nepřeložitelné jméno (dotaz na DNS by šel mimo počítač); na Windows
`PermissionDenied` (test nízkého portu běží jen na Linuxu bez root); selhání voleb `IPV6_V6ONLY` a
`SO_EXCLUSIVEADDRUSE` (nejde vyvolat bez zásahu do systému); překrývající se naslouchání (chování
závisí na systému, viz výše).

## Přenositelnost

Ověřeno překladem a testy na Windows 11 (MSVC). Na macOS procházejí `test_net_socket`,
`test_net_listen_error` a `test_net_example`; naslouchání s druhem chyby (`ListenOptions`) je na
Windows zatím ověřené jen překladem (mingw, `-fsyntax-only`).

## Hooky

Žádné – komponenta nemá uživatelské rozhraní ani služby.

## Co zatím chybí

- UDP (přijde s přímou cestou, krok M1c) a zjištění změny sítě.
- Přerušitelný překlad jména (dnes blokuje podle resolveru systému).

## Zkouška přímé cesty (`punch.h`)

`UdpProbe` (jen IPv4): `open()`, `localCandidates()`, `stunMapped(host, port, timeout_ms)` a
`punch(peers, options)`, které oslovuje adresy protějšku pakety se společným tokenem a odpovídá na
jeho. `connected` = přišla odpověď (cesta tam i zpět), `heard` = dorazil jen paket od protějšku.

## Volba proxy (`system_proxy.h`)

`proxySteps(host, port, setting, timeout_ms, cancel)` vrací kroky (proxy se zdrojem nebo napřímo):
z nastavení programu, z `HTTPS_PROXY` / `NO_PROXY`, na Windows z nastavení uživatele (ruční, PAC,
WPAD). `parseProxySetting`, `parseProxyList`, `proxyBypassed`, `environmentProxy`, `forgetProxies`.
Pravidla: [`../ap/proxy.md`](../ap/proxy.md).

## Naslouchání v cizí smyčce

Kdo už čeká na více popisovačů najednou (vlastní `poll`, smyčka libssh `ssh_event`), nemusí kvůli
naslouchání pouštět vlákno s blokujícím `accept`. `TcpListener::handle()` vrátí popisovač
naslouchání; smyčka ho sleduje na čtení a po probuzení zavolá `accept(0)`:

- `accept(0)` nečeká: vrátí spojení, nebo `Timeout`, když mezitím žádné není (spojení zaniklo
  dřív, než se převzalo). Víc spojení najednou = volat `accept(0)`, dokud nevrátí `Timeout`
  (rozumně s horní mezí na jeden průchod smyčky).
- Popisovač dál vlastní `TcpListener`: volající ho nezavírá a ze smyčky ho odebere dřív, než
  zavolá `close()` nebo objekt zanikne (jinak by smyčka čekala na zavřený popisovač).
- Soket naslouchání je neblokující; `handle()` jen čte hodnotu (libovolné vlákno, které neběží souběžně
  s `close()`).
- Spojení, které zaniklo dřív, než se převzalo (protějšek poslal RST: `ECONNABORTED`, na Linuxu i `EPROTO`,
  `ENETDOWN` a další podle accept(2), na Windows `WSAECONNRESET` a `WSAENETDOWN`), `accept` přeskočí – výsledek je pak
  `Timeout`, ne `Io` (po uplynutí `timeout_ms` nebo po 64 takových pokusech vrátí `accept`
  `Timeout`, netočí se donekonečna). `Io` znamená trvalejší potíž (např. `EMFILE`, došly popisovače).
- Typ: `net::SocketHandle` (`intptr_t`); zavřené naslouchání = `net::kNoSocket` (obojí v `ithaca/net/socket.h`).

Příklad je pro Linux a macOS (`poll`); na Windows totéž dělá `WSAPoll` s `SOCKET`.

```cpp
#include <ithaca/net/socket.h>
#include <poll.h>
namespace net = ithaca::net;

int main() {
    ithaca::Result<net::TcpListener> listener = net::TcpListener::listen("127.0.0.1", 0);
    if (!listener.ok()) return 1;
    // handle() vrací net::SocketHandle (intptr_t); poll chce int, Windows WSAPoll SOCKET.
    const net::SocketHandle handle = listener.value().handle();
    pollfd watch{static_cast<int>(handle), POLLIN, 0};
    // Klient pro ukázku; cancel (4. argument) smí být nullptr.
    auto client = net::TcpSocket::connect("127.0.0.1", listener.value().port(), net::ConnectOptions{}, nullptr);
    if (client.ok() && poll(&watch, 1, 1000) == 1) {
        // Smí se volat opakovaně v témže průchodu, dokud nevrátí Timeout.
        ithaca::Result<net::TcpSocket> accepted = listener.value().accept(0);
        if (accepted.ok()) { /* accepted.value() je neblokující TcpSocket */ }
    }
    // Nejdřív odebrat popisovač z cizí smyčky (tady poll nic nedrží), pak zavřít.
    listener.value().close();
    return listener.value().handle() == net::kNoSocket ? 0 : 1;   // kNoSocket = zavřeno
}
```

Python: modul `net` nemá vazbu do Pythonu (žádná třída soketů v `python/ithaca`); `handle()` se tam
proto nepřidává.
