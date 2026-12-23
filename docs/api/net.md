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
  `resolve_name = true` i jméno (použije se první adresa z `getaddrinfo`); `port` – 0 = vybere
  systém; `options` – `ListenOptions`; `error` – smí být `nullptr`, jinak dostane `None` při úspěchu
  a druh chyby při selhání.
- **Soket:** Linux a macOS `SO_REUSEADDR` (port jde po zavřeném spojení hned znovu použít; dva
  naslouchající sokety na stejné adrese a portu dál nejdou), Windows `SO_EXCLUSIVEADDRUSE` (port
  nepřevezme jiný proces). U adresy IPv6 `IPV6_V6ONLY = 0` s `dual_stack`, jinak `1`.
- **Chyby:**

  | Kód | `ListenError` | Kdy |
  |---|---|---|
  | `InvalidArgument` | `AddressUnavailable` | prázdná adresa; jméno bez `resolve_name` |
  | `NotFound` | `AddressUnavailable` | jméno nejde přeložit (`resolve_name`) |
  | `Io` | `AddressInUse` | port drží jiný soket (`EADDRINUSE` / `WSAEADDRINUSE`) |
  | `Io` | `PermissionDenied` | bez oprávnění (`EACCES`, `EPERM` / `WSAEACCES`): nízký port na Linuxu, sandbox, vyhrazený port Windows |
  | `Io` | `AddressUnavailable` | adresa není rozhraním počítače nebo rodina není k dispozici (`EADDRNOTAVAIL`, `EAFNOSUPPORT` / `WSAEADDRNOTAVAIL`, `WSAEAFNOSUPPORT`) |
  | `Io` | `Other` | jiná chyba systému |

  Text chyby nese číslo chyby systému, nikdy adresu ani jméno.
- **Vlákno:** libovolné mimo RT; s `resolve_name` blokuje v resolveru.

```cpp
#include <ithaca/net/socket.h>

using namespace ithaca;

net::ListenOptions options;                 // dual_stack = true: "::" přijme i IPv4
net::ListenError   why = net::ListenError::None;
auto listener = net::TcpListener::listen("::", 0, options, &why);
if (!listener.ok()) {
    if (why == net::ListenError::AddressInUse) { /* port obsazen */ }
    return listener.error();
}
uint16_t port = listener.value().port();     // port od systému
auto client = listener.value().accept(1000);  // Timeout, Cancelled, Io
```

Python: komponenta `net` nemá vazbu do Pythonu (sokety Pythonu má knihovna jazyka); to platí i pro
tuto funkci.

## Chyby

| Kód | Kdy |
|---|---|
| `InvalidArgument` | prázdné jméno, port 0, nečíselná adresa pro naslouchání (bez `resolve_name`) |
| `NotFound` | jméno nejde přeložit |
| `Timeout` | vypršela mez spojení nebo přijetí |
| `Io` | žádná adresa spojení nepřijala (text nese poslední chybu systému), chyba soketu |
| `Cancelled` | přerušeno budíkem |

## Příklad

Přeložený příklad (spojení na `127.0.0.1` a jedna zpráva) je `tests/net/example_net.cpp`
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
naslouchání s volbami (`AddressInUse` u druhého naslouchání na týž port, `AddressUnavailable` u
`192.0.2.1`, prázdné adresy a jména, `resolve_name` s `localhost`, `::` s `dual_stack` přijme i
`127.0.0.1` a bez něj ne, na Linuxu bez root nízký port = `PermissionDenied`) a převod
`listenErrorFromSystem`; přenos oběma směry
a řádný konec (`Closed`), pár spojených soketů (`pair`, `release`), port, na kterém nikdo neposlouchá (`Io`), špatné parametry, budík při
čekání na soket i při spojování (`Cancelled`). Meze otevření a jméno s více adresami (`localhost`)
zkoušejí testy transportu (`test_ap_network_websocket_link`). Nepřeložitelné jméno test nemá –
dotaz na DNS by šel mimo `127.0.0.1`.

## Přenositelnost

Ověřeno překladem a testy na Windows 11 (MSVC). Větev pro BSD sokety (Linux, macOS) je napsaná
podle stejného rozhraní a **zatím ověřená jen čtením kódu** – na Linuxu a macOS je třeba pustit
`test_net_socket`.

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
