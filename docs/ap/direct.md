# Přímá cesta (M1c) – návrh

Stav: **posouzený návrh, staví se**. Cíl: dvě zařízení si po ověření posílají data přímo (UDP), když
to sítě dovolí; jinak přes relay. Uživatel nic nenastavuje.

## Zásady

- **Relay zůstává nedůvěryhodný** a neví o přímé cestě víc než dnes. Protokol služby se nemění.
- **Stejné ověření jako přes relay:** po přímé cestě jde celý ap obal (Noise + podpisy, kontrola
  seznamu zařízení). Přímá cesta je jen jiná `transport::Link` pod `SessionConnection`.
- **Čím méně logiky, tím bezpečněji:** jedna přímá cesta pro jednu relaci, žádný trvalý stav mezi
  zařízeními, žádné přepínání cesty za běhu.

## Průběh

O cestě rozhoduje **jen volající**, pro každou relaci zvlášť. Volaný se nic nedomlouvá – poslouchá
na obou cestách a bere tu, po které přijdou první bajty handshaku (v Noise NN mluví první volající).
Strany se proto nemohou rozejít.

1. A pošle relay běžné `connect` a dostane `session_id`.
2. Je-li `direct` = `auto`, aplikace není `direct` / `route` / `punch` a s B to nedávno neselhalo,
   otevře A přes relay krátkou relaci aplikace **`direct`** a pošle `offer{session_id, kandidáti,
   klíč 32 B}`. B odpoví `answer{kandidáti}`. Kandidáti: místní adresy a veřejná podle STUN
   **vlastního relay**. Pomocná žádost a otevření relace `direct` mají po 8 s (dvě nohy přes relay
   a handshake obalu, na vytížené lince vteřiny), na odpověď A čeká nejvýš 5 s (B před ní sbírá STUN
   až 1,5 s; stará verze pošle něco jiného nebo nic).
3. Obě strany zkoušejí cestu **přímo linkou** (datagramy se značkou, ne `APP1`): `probe` na všechny
   kandidáty, `probe_ack` zpět; A vybere první adresu s odpovědí a pošle `nominate`, B od té chvíle
   posílá na adresu, odkud `nominate` přišlo, a odpoví `nominate_ack`. Limit 4 s.
4. Uspěla-li linka, A jde s relací po ní a nohu relay neotvírá (první zpráva, token nohy, se
   zahodí). Jinak A otevře nohu relay jako dosud a selhání si 5 minut pamatuje.
5. B otevře nohu relay jako dosud a k ní připojenou linku pro stejné `session_id`, je-li. Přijde-li
   první zpráva po lince, nohu relay zavře; po relay, zahodí linku.

Než B relaci přijme (schválení uživatelem), drží linku naživu vlákno, které ji dojednalo, nejvýš
30 s; data zatím čekají v KCP.

Relaci `direct` obsluhuje knihovna sama, aplikacím se nehlásí (ani mezi čekajícími, ani
v seznamu relací). Jméno `direct` je vyhrazené. Volající dojednává s jedním protějškem jen jednu cestu
naráz; volaný jich drží nejvýš čtyři na protějšek a osm celkem; `disconnect()` je zruší a počká na ně.

Přímý provoz relay **nevidí a nepočítá**; o relaci má jen založení (a u B nohu s 0 bajty).

## Přenos po UDP

- Spolehlivost a pořadí: **KCP** (`3rd-party/kcp`, MIT, beze změn), proud bajtů, řízení zahlcení
  zapnuté (práh pomalého startu nastavený na okno, výchozí 2 segmenty by okno nechal růst o segment za
  RTT), okno 1024 segmentů, datagram i se značkou do 1200 B (pod MTU bez fragmentace).
- Propustnost (test `throughput of the direct path ...` v `test_udp_link`, `session_connection: relace
  nad primou linkou UDP`): na jednom počítači po loopbacku 8 MiB oběma směry jde asi 9 MiB/s linkou a
  asi 7 MiB/s celou relací; limit je procesor, z velké části značka datagramu (HMAC-SHA-256 nad 1200 B
  asi 15 µs, ~80 MiB/s, na straně odesílání i příjmu).
- **Každý datagram nese značku a sekvenční číslo:**
  `[HMAC-SHA-256 zkrácený na 16 B][sekvenční číslo 8 B big-endian][typ 1 B][data]`; klíč pro každý
  směr zvlášť odvozený z klíče z `Offer` (ten znají jen dvě ověřená zařízení; klíče se při zániku
  mažou přes `crypto::secureZero`). Datagram s vadnou značkou se **zahodí bez odpovědi**. Příjemce
  drží **64paketové posuvné anti-replay okno** nad sekvenčními čísly (duplicitní nebo příliš staré
  pakety se zahodí dřív, než ovlivní časovač či KCP). KCP tedy zpracuje jen čerstvé pakety protějšku.
- Adresu protějšku určí `nominate`; za běhu se nemění. Po nominaci (`ready() == true`) se pakety z
  jiné zdrojové adresy (`from != peer_`) zahazují ještě před kontrolou anti-replay okna.
- **Filtrace cizích kandidátů:** při průzkumu (`UdpLinkImpl::probe` i `net::UdpProbe::punch`) se
  odmítají kandidáti s portem `0` a v rozsazích `0.0.0.0/8`, `127.0.0.0/8`, `169.254.0.0/16`,
  `224.0.0.0/4`, `240.0.0.0/4` (včetně `255.255.255.255`). Lokální testy mohou `127.0.0.0/8`
  výslovně povolit volbou `allow_loopback = true` (v produkci vždy `false`).
- Typy: `probe`, `probe_ack`, `nominate`, `nominate_ack`, `data` (segment KCP), `ping` (každých 5 s
  ticha), `close` (kód; opakuje se 3×, až po potvrzení všech dat). Nic neplatného 20 s → linka skončí jako výpadek sítě.
- Šifrování dělá ap obal uvnitř; značka je jen ochrana proti cizím paketům a utnutí.
- Zpětný tlak: `pendingBytes` = neodeslaná data v KCP (v bajtech); pozastavený příjem = KCP se
  nevybírá, okno se zavře, soket se čte dál (potvrzení, ping).
- Windows: `SIO_UDP_CONNRESET` vypnuté (odmítnutý port mrtvého kandidáta nesmí nic shodit), velké
  buffery soketu.

## Selhání za běhu

Když přímá cesta spadne během relace, relace skončí jako při výpadku sítě. Stejná aplikace ji
otevře znovu; selhání se pamatuje, takže půjde přes relay. Plynulé přepnutí cesty zatím není
(odchylka od design.md A3, kde se objemné proudy po změně cesty otevírají znovu).

## Co je vidět

`Session::path()` = `direct` (s adresou) nebo `relay`. Program a stránka to u spojení ukazují.
Nastavení `direct` = `auto` | `off`.

Když data jdou přes relay, řekne proč `Session::pathReason()` (kód) a `pathDetail()` (krátká anglická
věta s čísly), v JSON relace `path_reason` a `path_detail`; stejné dvojice jsou v události logu
`direct_path_not_used` (a `direct_path_used` při přímé cestě). Kódy (výčet `direct_reason`):
`off` (nastavení), `not_eligible` (pomocné relace `direct` / `route` / `punch`; do logu nejde),
`recent_failure` (nedávný neúspěch s tímto zařízením, píše, za kolik vteřin se zkusí znovu), `busy`
(jiný pokus běží), `helper_refused` (pomocná žádost nedostala odpověď nebo byla odmítnuta),
`helper_not_opened`, `no_answer` (nabídka bez odpovědi), `no_address` (odpověď bez adresy), `no_path`
(žádný průzkum nedostal odpověď), `internal`, `cancelled`; u volaného `not_offered` (volající přímou
cestu nenabídl nebo se nenašla včas) a `relay_first` (první data přišla po relay, i když linka byla
připravena). Volaný se cestu dozví až s prvními bajty, do té doby je důvod prázdný.

## Rizika

- Protějšek (vlastní zařízení, třeba napadené) může v kandidátech uvést cizí adresu: pošle se na ni
  nejvýš 8 adres × 15 datagramů o 29 B. Přijatelné.
- Kandidáti prozrazují místní adresy; jdou jen vlastním zařízením, šifrovaně.
- Útočník na cestě může datagramy zahazovat nebo zdržovat → výpadek; číst ani měnit je nemůže.
- KCP zpracovává data ověřeného protějšku; zkoušet se bude i na vadné vstupy.
- Navázání trvá déle (relace `direct` + STUN + zkoušení); neúspěch řádově 5 až 20 s, jednou za
  5 minut na zařízení a běžící program. Jeden neúspěch (třeba zpomalená linka při pomocné relaci)
  tedy pošle dalších 5 minut spojení přes relay; `recent_failure` v `path_reason` to říká.

## Zkoušky

KCP linka v procesu (ztráty, přeházení, duplicity, cizí a vadné datagramy, velký přenos, zavření
z obou stran, ticho); dvě zařízení proti místnímu relay: relace jde přímo; UDP zakázané (test
volba) → relay; stará verze protějšku → relay.
