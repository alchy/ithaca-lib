# Přímá cesta (M1c) – návrh

Stav: **posouzený návrh, staví se**. Cíl: dvě zařízení si po ověření posílají data přímo (UDP), když
to sítě dovolí; jinak přes relay. Uživatel nic nenastavuje.

## Zásady

- **Relay zůstává nedůvěryhodný** a neví o přímé cestě víc než dnes. Protokol služby se nemění.
- **Stejné ověření jako přes relay:** po přímé cestě jde celý apssh obal (Noise + podpisy, kontrola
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
   **vlastního relay**. Na odpověď A čeká nejvýš 3 s (stará verze pošle něco jiného nebo nic).
3. Obě strany zkoušejí cestu **přímo linkou** (datagramy se značkou, ne `APP1`): `probe` na všechny
   kandidáty, `probe_ack` zpět; A vybere první adresu s odpovědí a pošle `nominate`, B od té chvíle
   posílá na adresu, odkud `nominate` přišlo, a odpoví `nominate_ack`. Limit 3 s.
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
  zapnuté, okno 1024 segmentů, datagram i se značkou do 1200 B (pod MTU bez fragmentace).
- **Každý datagram nese značku:** `[HMAC-SHA-256 zkrácený na 16 B][typ 1 B][data]`; klíč pro každý
  směr zvlášť odvozený z klíče z `Offer` (ten znají jen dvě ověřená zařízení). Datagram s vadnou
  značkou se **zahodí bez odpovědi**. KCP tedy zpracuje jen pakety protějšku.
- Adresu protějšku určí `nominate`; za běhu se nemění.
- Typy: `probe`, `probe_ack`, `nominate`, `nominate_ack`, `data` (segment KCP), `ping` (každých 5 s
  ticha), `close` (kód; opakuje se 3×, až po potvrzení všech dat). Nic neplatného 20 s → linka skončí jako výpadek sítě.
- Šifrování dělá apssh obal uvnitř; značka je jen ochrana proti cizím paketům a utnutí.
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

## Rizika

- Protějšek (vlastní zařízení, třeba napadené) může v kandidátech uvést cizí adresu: pošle se na ni
  nejvýš 8 adres × 15 datagramů o 29 B. Přijatelné.
- Kandidáti prozrazují místní adresy; jdou jen vlastním zařízením, šifrovaně.
- Útočník na cestě může datagramy zahazovat nebo zdržovat → výpadek; číst ani měnit je nemůže.
- KCP zpracovává data ověřeného protějšku; zkoušet se bude i na vadné vstupy.
- Navázání trvá déle (relace `direct` + STUN + zkoušení); neúspěch řádově 5 s, jednou za 5 minut
  na zařízení a běžící program.

## Zkoušky

KCP linka v procesu (ztráty, přeházení, duplicity, cizí a vadné datagramy, velký přenos, zavření
z obou stran, ticho); dvě zařízení proti místnímu relay: relace jde přímo; UDP zakázané (test
volba) → relay; stará verze protějšku → relay.
