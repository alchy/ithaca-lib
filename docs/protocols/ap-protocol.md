# ap – formáty vrstvy L2 (`ap::secure`), verze 1

Závazný popis bajt po bajtu: otisky, podpisy s kontextem, obal relay, ap obal, rámce, datová
noha a obalení tajemství. Návrh a důvody: [`../ap/design.md`](../ap/design.md), A4. Zprávy
uvnitř obalu relay: [`ap-messages.md`](ap-messages.md) a [`ap-messages.cddl`](ap-messages.cddl).
Seznam zařízení: [`ap-registry.md`](ap-registry.md). Zlaté vektory: `tests/fixtures/ap/`
(kap. 9).

## 1. Značení a společná pravidla

- `‖` je zřetězení bajtů. Texty v uvozovkách jsou ASCII bez koncové nuly. Čísla s délkou jsou
  **big-endian**, není-li řečeno jinak.
- **Klíče:** P-256 veřejný = nekomprimovaný bod SEC1, 65 B (`0x04 ‖ X ‖ Y`); jiný tvar nebo bod
  mimo křivku je chyba. P-256 soukromý = skalár 32 B. X25519 veřejný i soukromý = 32 B (RFC 7748).
- **Podpis** je vždy ECDSA P-256 se SHA-256 nad uvedenými bajty, tvar `r ‖ s` (2 × 32 B), `r` i `s`
  v rozsahu 1 … n−1. Hodnota `s` se **neupravuje** (žádné „low-S“) a ověřující přijme obě.
  Podpis se proto nikdy neporovnává ani nehashuje – jen ověřuje.
  - Klíč v čipu (podpisový klíč zařízení) podepisuje s náhodným `k`; jeho podpisy ve vektorech
    slouží jen k ověření.
  - Uživatelský klíč (software) podepisuje **deterministicky podle RFC 6979**; stejný vstup dá
    stejných 64 bajtů.
- **CBOR:** všechno CBOR protokolu je deterministické (RFC 8949, §4.2.1): nejkratší zápis čísel
  a délek, jen určité délky, klíče map seřazené podle bajtů zakódovaného klíče, žádné tagy, čísla
  s plovoucí čárkou ani `null`. Klíče map jsou texty. Příjemce dekóduje **přísně**: nekanonický
  tvar, opakovaný nebo neznámý klíč, bajty navíc za položkou nebo hodnota mimo schéma = chyba.
- **Id zařízení** `device_id` = otisk podpisového klíče (kap. 2), 32 B.

## 2. Otisky a párovací kód

```
otisk = SHA-256(role ‖ 0x00 ‖ klíč)
```

| Role (ASCII) | Klíč | Použití |
|---|---|---|
| `ap-device/1` | podpisový klíč zařízení, P-256, 65 B | `device_id`, otisk zařízení |
| `ap-user/1` | uživatelský klíč, P-256, 65 B | kód bezpečnosti |
| `ap-service/1` | `service_key` relay, X25519, 32 B | otisk klíče služby |

```
párovací kód = SHA-256("ap-pair/1" ‖ 0x00 ‖ signing_key ‖ user_public_key)
```

`signing_key` je podpisový klíč nového zařízení, `user_public_key` veřejný uživatelský klíč účtu
(oba 65 B).

**Zobrazení** (otisk i párovací kód): 64 hex znaků `0–9A–F` (velká písmena), 16 skupin po 4 znacích,
4 řádky po 4 skupinách; skupiny dělí jedna mezera, řádky `LF`. Porovnává se vždy celých 64 znaků.
**Zkrácený popisek** do seznamů: první 4 znaky, `…` (U+2026), poslední 4 znaky (`3F9A…0C21`);
nikdy k porovnání.

Vektory: `fingerprints.json`.

## 3. Podpisy s kontextem

Každý podpis začíná kontextem, takže stejný klíč nikdy nepodepíše stejné bajty pro dva účely.
Žádný kontext není předponou jiného.

| Podpis | Klíč | Podepisované bajty |
|---|---|---|
| handshake obalu relay | podpisový klíč zařízení | `"ap/1 relay" ‖ 0x00 ‖ role ‖ 0x00 ‖ h` |
| handshake ap obalu | podpisový klíč zařízení | `"ap/1 e2e" ‖ 0x00 ‖ role ‖ 0x00 ‖ h` |
| `key_agreement_signature` (ap-ka/1, **neplatný** od `AP_API_VERSION` 10800) | podpisový klíč zařízení | `"ap-ka/1" ‖ device_id ‖ key_agreement_key` (7 + 32 + 65 B) |
| `key_agreement_signature` vázaný na účet (ap-ka/2) | podpisový klíč zařízení | `"ap-ka/2" ‖ device_id ‖ key_agreement_key ‖ L(realm) ‖ L(user_id)` |
| seznam zařízení | uživatelský klíč | `"ap-list/1" ‖ list_bytes` ([registry](ap-registry.md)) |
| účet pro nové zařízení při párování | uživatelský klíč | `"ap-add-account/1" ‖ pairing_id ‖ nonce_a ‖ nonce_b ‖ signing_key ‖ key_agreement_key ‖ L(realm) ‖ L(user_id)` |

- `role` = `init` (kdo handshake začal) nebo `resp`; `h` = **konečný** hash handshaku Noise (32 B,
  po poslední zprávě handshaku). Role (`init`, `resp`) má 4 B, `h` 32 B, takže vstup podpisu handshaku má 48 B
  (relay: 10 + 1 + 4 + 1 + 32) nebo 46 B (e2e: 8 + 1 + 4 + 1 + 32); viz zlatý vektor `handshake-signatures.json`.
- V obalu relay podepisuje jen zařízení (`init`); relay nic nepodepisuje.
- `key_agreement_signature` váže dohodový klíč k identitě zařízení: `device_id` je otisk
  podpisového klíče, kterým se podpis ověřuje. Varianta ap-ka/2 navíc váže klíč na účet
  (`realm`, `user_id`): záznam podepsaný pro jiný účet se v seznamu tohoto účtu neověří.
  **Od `AP_API_VERSION` 10800 platí jen ap-ka/2.** Podpis ap-ka/1 se nepřijme nikde (seznam
  zařízení, obalení, zapečetění) a ověřuje se se stejnou chybou jako neplatný podpis
  (`VerificationFailed`); záznam bez účtu by šel přenést do seznamu cizího účtu. Zařízení
  podepisuje ap-ka/2 při registraci pro svůj nový účet a při párování (verze 4,
  [`../ap/pairing.md`](../ap/pairing.md), kap. 3a) až po ověření podpisu účtu.
- `L(x)` = délka 2 B big-endian ‖ bajty `x` (ASCII). `realm` = `[a-z][a-z0-9-]{0,31}`, `user_id` =
  `"u_"` + 32 hex malými (stejně jako v seznamu zařízení); jiný tvar se nepodepíše ani neověří.
- Pevné délky: `device_id` 32 B, klíče P-256 SEC1 nekomprimované 65 B (`0x04 ‖ X ‖ Y`),
  `pairing_id` 16 B, `nonce_a` a `nonce_b` 32 B.
- Podpis účtu při párování dělá zařízení A (už v účtu) po ověřeném QR nebo potvrzeném SAS; `signing_key` a
  `key_agreement_key` jsou klíče nového zařízení B. B sestaví podepisované bajty z **vlastního**
  stavu párování (`pairing_id`, `nonce_a` z výzvy, svoje `nonce_b` a klíče), ze zprávy bere jen
  `realm` a `user_id`, a ověřuje klíčem uživatele, který vstoupil do SAS. Teprve potom podepíše ap-ka/2.
- Uživatelský klíč podepisuje jen kontexty `ap-list/1` a `ap-add-account/1`. Každý nový podpis
  uživatelským klíčem musí mít vlastní kontext, který není předponou žádného jiného.

Vektory: `handshake-signatures.json`, `key-agreement-signature.json`,
`key-agreement-signature-account.json`, `add-account-signature.json`.

## 4. Obal relay – `Noise_NK_25519_ChaChaPoly_SHA256`

Mezi zařízením (iniciátor) a relay (odpovídající) na řídicím spojení. Noise podle specifikace
rev. 34, bez úprav.

- **Statický klíč odpovídajícího** `rs` = `service_key` z `compat` (uložený v `ap.device.json`).
- **Prolog** = `"ap/1 relay"` (10 B).
- **Zprávy handshaku** (payload obou je prázdný):

  | # | Směr | Vzor | Obsah | Délka |
  |---|---|---|---|---|
  | 1 | zařízení → relay | `e, es` | `e` (32) ‖ značka (16) | 48 B |
  | 2 | relay → zařízení | `e, ee` | `e` (32) ‖ značka (16) | 48 B |

- Po zprávě 2 obě strany spočítají `h` a klíče směrů (`Split`: první klíč zařízení → relay, druhý
  relay → zařízení).
- **Ověřovací rámec:** první šifrovaný rámec zařízení (čítač 0) je `auth_frame` (kap. 5.2)
  s podpisem pro kontext `ap/1 relay` a roli `init`. Relay provede kontroly 1, 4 a 5 z kap. 5.3
  a tím zná `device_id` = otisk `signing_key`. Do ověření relay žádnou jinou zprávu nepřijme
  ani nepošle. Relay ověřovací rámec neposílá – prokázal se klíčem `rs`.
- Hned za ověřovacím rámcem posílá zařízení `hello` (čítač 1); každý další rámec nese právě jednu
  řídicí zprávu.

Vektory: `noise-nk.json`.

## 5. ap obal – `Noise_NN_25519_ChaChaPoly_SHA256`

Mezi dvěma zařízeními uvnitř datové nohy (kap. 7). Iniciátor (`init`) je **volající** – zařízení,
které poslalo `connect`; odpovídající (`resp`) je cíl.

### 5.1 Handshake

- **Prolog** = `"ap/1 e2e" ‖ 0x00 ‖ device_id volajícího ‖ device_id cíle ‖ 0x00 ‖ u16_be(délka application) ‖ application`
  (nejméně 8 + 1 + 32 + 32 + 1 + 2 = 76 B při prázdné `application`).
  Volající zná cíl i `application` z `connect`, cíl zná volajícího i `application` z
  `incoming_session`. Podstrčí-li relay jiné id nebo zamění aplikaci, prology se liší a handshake
  selže na značce zprávy 2.
- Před handshakem každá strana ověří, že `device_id` protějšku ≠ vlastní; jinak spojení neotevře.
- **Zprávy handshaku** (payload obou je prázdný):

  | # | Směr | Vzor | Obsah | Délka |
  |---|---|---|---|---|
  | 1 | volající → cíl | `e` | `e` (32) | 32 B |
  | 2 | cíl → volající | `e, ee` | `e` (32) ‖ značka (16) | 48 B |

- `Split`: první klíč volající → cíl, druhý cíl → volající.

### 5.2 Ověřovací rámec (`auth_frame`)

První šifrovaný rámec **každým směrem** (čítač 0). Obě strany ho pošlou hned po handshaku, na
protějšek nečekají. Otevřený text je CBOR mapa (schéma `auth_frame` v CDDL):

| Klíč | Typ | Význam |
|---|---|---|
| `signature` | bajty, 64 | podpis handshaku (kap. 3) rolí odesílatele |
| `signing_key` | bajty, 65 | podpisový klíč zařízení odesílatele |
| `protocol_versions` | pole 1–8 čísel 1…65535, vzestupně, bez opakování | verze obalu, které odesílatel umí (dnes `[1]`) |

Klíče jsou tu v pořadí, v jakém je řadí deterministické CBOR.

### 5.3 Kontroly ověřovacího rámce

Příjemce je provede **v tomto pořadí**; první neúspěch = zavřít spojení bez odpovědi (důvod jde
jen do logu):

| # | Kontrola | Důvod selhání |
|---|---|---|
| 1 | rámec je platné deterministické CBOR podle schématu, `signing_key` je platný bod | `auth_frame_invalid` |
| 2 | `signing_key` ≠ vlastní podpisový klíč (obrana proti odrazu vlastního rámce) | `peer_is_self` |
| 3 | otisk `signing_key` = `device_id` protějšku z prologu (volající tak ověří `target_device_id`) | `peer_mismatch` |
| 4 | podpis platí pro kontext obalu, **roli protějšku** a vlastní `h` | `signature_invalid` |
| 5 | verze z prologu (`1`) = nejvyšší společná verze z `protocol_versions` obou stran | `version_mismatch` |
| 6 | zařízení protějšku je v seznamu zařízení podepsaném uživatelským klíčem (po kap. 5.4) | `peer_unknown` |

Kontroly 2, 3 a 6 se týkají jen ap obalu. Dokud protějšek neprojde kontrolou 6, strana
neodešle ani nepřijme žádná data aplikace (SSH); smí poslat jen rámce z kap. 5.4.

**Vyjednání verze:** handshake běží ve verzi z prologu a kontextu (`ap/1`). Seznamy
`protocol_versions` jdou až uvnitř obalu, takže je prostředník nezmění; kontrola 5 odhalí, že obě
strany uměly vyšší verzi, než ve které handshake proběhl. Jiná verze než 1 zatím neexistuje.

### 5.4 Výměna stavu seznamu zařízení

Chrání před relayem, který zadrží nový seznam (A6). Po úspěšných kontrolách 1–5:

1. Každá strana pošle jako svůj **druhý rámec** (čítač 1) `list_state_frame`:
   `{device_list_version, device_list_hash}` – verze a SHA-256 nad `list_bytes` seznamu, který drží.
2. Porovnání:
   - stejná verze a stejný hash → nic;
   - stejná verze a jiný hash → rozdvojení, zavřít (`list_fork`), varování v UI;
   - protějšek má vyšší verzi → jeho **třetí rámec** (čítač 2) je `signed_device_list`
     (`[list_bytes, signature]`); příjemce na něj použije pravidla přijetí ([registry](ap-registry.md),
     kap. 4) a ověří, že verze a hash odpovídají ohlášeným. Výsledek jiný než `accepted` → zavřít
     (`list_rejected`);
   - rámec stavu seznamu není platné CBOR podle schématu → zavřít (`list_state_invalid`);
   - vlastní verze je vyšší → strana pošle svůj seznam jako třetí rámec.
3. Kontrola 6 proti seznamu, který strana drží po kroku 2.
4. Další rámce nesou proud bajtů SSH.

**Kdo seznam nedostane.** Strana s vyšší verzí provede kontrolu 6 hned po zařazení svého seznamu
k odeslání. Není-li protějšek v jejím (novějším) seznamu – typicky **odvolané zařízení** – zavře
spojení bez odpovědi (`peer_unknown`) a zařazený seznam **neodešle**: nový seznam dostane jen
zařízení, které v něm je. Odvolané zařízení tak z relace nezjistí, kdo je v účtu nově.

**Rozdvojení** pozná ta strana, která dostane stav protějšku jako první; zavře bez odpovědi
a druhá strana se o konci dozví jen od transportu (`closed`).

### 5.5 Zavření relace a utnutí

Relay (nebo kdokoli na cestě) umí spojení kdykoli přerušit. Aby příjemce rozeznal **řádný konec**
od **utnutí** dat, končí strana relaci **zavíracím rámcem**:

```
zavírací rámec = 0x0010 ‖ značka (16 B)        šifrovaný rámec s prázdným otevřeným textem
```

- Šifruje se jako každý jiný rámec směru (čítač `n` +1, výměna klíče podle kap. 6); je to jediný
  rámec s délkou 16.
- Platí **jen v ap obalu a až po ověření protějšku** (po kroku 3 kap. 5.4). Dřív, a v obalu
  relay vždy, je rámec délky 16 chyba (`message_length`).
- Odesílatel po něm v tomto směru **nic dalšího nepošle** a zavře transport. Data, která mu v tu
  chvíli jdou naproti, se zahodí – aplikace, která potřebuje potvrzení, si ho nese ve svém proudu
  (SSH má vlastní ukončení kanálu).
- Příjemce po zavíracím rámci relaci zavře **bez odpovědi** (svůj zavírací rámec neposílá)
  a další bajty zahodí. Konec je **řádný** (`clean = true`).
- **Konec transportu bez zavíracího rámce je utnutí** (`clean = false`): přijatá data jsou pravá
  (každý rámec má značku), ale proud nemusí být celý. Aplikace to nesmí vydávat za řádný konec.
- Zavírací rámec nejde podvrhnout ani přehrát (značka, čítač); zahodit ho relay může – to je
  právě utnutí.

Vektory: `noise-nn.json` (včetně negativních případů kontrol 1–5 a zavíracího rámce
`closing_frame`).

## 6. Rámce

Obal běží nad spolehlivým proudem bajtů. Stejné pro oba obaly a pro handshake i data.

```
rámec = délka (2 B, big-endian) ‖ zpráva Noise (délka bajtů)
```

- **Handshake:** délka musí být přesně podle tabulek v kap. 4 a 5.1; jiná → zavřít (`message_length`).
- **Šifrovaný rámec:** zpráva Noise = šifrový text ‖ značka (16 B), přidaná data prázdná.
  Otevřený text má **1 až 65 519 B**, délka v rámci tedy 17 až 65 535; jiná → zavřít. Jedinou
  výjimkou je zavírací rámec ap obalu (prázdný otevřený text, délka 16; kap. 5.5).
- **Nonce:** čítač Noise `n` (64 bitů), pro každý směr zvlášť od 0, +1 za každý rámec; nonce
  ChaCha20-Poly1305 = 4 nulové bajty ‖ `n` jako 8 B little-endian. Čítač se nepřenáší.
- **Chyba dešifrování** (neplatná značka) = okamžitě zavřít spojení, bez odpovědi a bez dalšího
  pokusu (`decrypt_failed`). Stav šifry se dál nepoužije.
- **Výměna klíče (rekey):** po zpracování rámce s čítačem `n`, pro který `(n + 1) mod 65536 = 0`,
  odesílatel i příjemce nahradí klíč tohoto směru: `k = REKEY(k)` podle Noise (prvních 32 B
  z `ENCRYPT(k, 2⁶⁴−1, prázdná AD, 32 nul)`). Čítač běží dál. Nic se nesignalizuje.
- **Časová mez:** od otevření spojení do ověření protějšku (kap. 4, 5.3) nejvýš 30 s, jinak zavřít
  (`timeout`). U datové nohy běží od založení relace, zahrnuje tedy i čekání na druhou nohu
  (kap. 7). Mez je vlastnost strany, ne formátu: implementace ji smí nastavit jinak (výchozí 30 s).
- **Řídicí zpráva** (obal relay) = právě jeden rámec, proto má nejvýš 65 519 B. **Proud SSH**
  (ap obal) se dělí do rámců libovolně.
- **WebSocket:** bajty proudu jdou v binárních zprávách WebSocketu; hranice zpráv nenesou význam
  (příjemce je skládá do proudu). Výjimkou je první zpráva datové nohy (kap. 7).

## 7. Datová noha

1. Po `connect` / `incoming_session` obě strany otevřou WebSocket
   `wss://<relay>/ap/v1/leg/<leg_node>` – **na stejný host a port jako řídicí spojení**; adresu
   od relay klient nepřebírá, jen `leg_node`.
2. **První binární zpráva WebSocketu** každé strany je přesně 32 B: její `session_token` – sám,
   bez dalších bajtů ve stejné zprávě. Token není v URL ani v hlavičkách a do logu se nepíše.
3. Relay tokeny spáruje a dál jen přelévá bajty mezi oběma nohama, nic nepřidává ani nečte.
   Neplatný, použitý nebo prošlý token → zavření WebSocketu s kódem **4001**; druhá noha nepřišla
   do 30 s → kód **4002**. Do spárování relay drží nejvýš 4 KiB přijatých dat; **pošle-li strana
   před spárováním víc**, relay její nohu zavře kódem **1009** (zpráva je příliš velká) a do
   auditu zapíše `protocol_error`. Stejným kódem **1009** končí noha, která pošle zprávu
   WebSocketu delší než **64 KiB** – odesílatel proto proud dělí do zpráv nejvýš 65 536 B
   (hranice zpráv nenesou význam, kap. 6).
4. Hned za tokenem jde handshake ap obalu (kap. 5), už jako proud (kap. 6): volající pošle
   zprávu 1 **další zprávou WebSocketu** a na nic nečeká (ani na druhou nohu – relay ji podrží);
   cíl po tokenu čeká na zprávu 1.
5. Zavření jedné nohy zavře druhou. Řádný konec relace od utnutí odliší zavírací rámec (kap. 5.5),
   ne způsob zavření WebSocketu.
6. Zařízení čeká na ověření protějšku nejvýš 30 s od založení relace (kap. 6). Kód **4001** od
   relay znamená konec z důvodu `token_invalid`, kód **4002** `pair_timeout`; jiný konec před
   ověřením protějšku (i kód **1009**) je `closed`.

Datová noha nemá obal relay; `session_token` je jen brána, zařízení prokáže až ap obal.

## 8. Obalení tajemství

Tajemství pro jedno zařízení (v MVP uživatelský klíč). Obaluje se **jen** na dohodový klíč, jehož
`key_agreement_signature` (ap-ka/2 pro účet, do kterého tajemství patří) odesílatel ověřil
podpisovým klíčem příjemce.

```
e, E          jednorázový pár P-256 odesílatele (pro každé obalení nový)
Z           = ECDH(e, key_agreement_key příjemce)          souřadnice X, 32 B
info        = "ap-wrap/1" ‖ L(user_id) ‖ L(device_id příjemce) ‖ L(účel) ‖ L(E) ‖ L(key_agreement_key)
klíč        = HKDF-SHA256(sůl prázdná, IKM = Z, info, délka 32 B)
výstup      = E (65 B) ‖ AES-256-GCM(klíč, nonce = 12 nul, AAD prázdná, tajemství) ‖ značka (16 B)
```

- `L(x)` = délka `x` jako 2 B big-endian ‖ `x`. `user_id` a účel jsou ASCII; `E`
  a `key_agreement_key` 65 B.
- Klíč se použije právě jednou (nový `e` pro každé obalení), proto je nonce pevný.
- **Účel** je text `[a-z0-9./-]`, 1–64 znaků. V MVP jediný: `user-key` – tajemstvím je soukromý
  uživatelský klíč, skalár 32 B big-endian; výstup má 113 B (`wrapped_user_key`).
- **Rozbalení:** příjemce ověří, že `E` je platný bod, spočítá totéž se svým dohodovým klíčem
  (v čipu) a dešifruje; neplatná značka = obal se zahodí.
- **Obal neříká, kdo ho vyrobil.** Příjemce uživatelského klíče proto po rozbalení spočítá veřejný
  klíč a přijme ho jen při shodě s `user_public_key`, který zná (z párovacího kódu, R2); jinak
  vše zahodí.

Vektory: `secret-wrap.json`.

### 8.1 Zapečetění pro zařízení

Data pro jedno zařízení, která čekají u prostředníka (schránka u relay), dokud se zařízení
nepřipojí. Stejná stavba jako obalení tajemství, ale s přidruženými daty volajícího a bez účelu;
data smějí mít libovolnou délku 0 B až 16 MiB.

```
e, E          jednorázový pár P-256 odesílatele (pro každé zapečetění nový)
Z           = ECDH(e, key_agreement_key příjemce)          souřadnice X, 32 B
info        = "ap-seal/1" ‖ L(device_id příjemce) ‖ L(E) ‖ L(key_agreement_key)
klíč        = HKDF-SHA256(sůl prázdná, IKM = Z, info, délka 32 B)
výstup      = 0x01 ‖ E (65 B) ‖ AES-256-GCM(klíč, nonce = 12 nul, AAD = přidružená data volajícího, data) ‖ značka (16 B)
```

- První bajt je verze formátu (`0x01`); jiná verze = chyba formátu. Režie je vždy
  **82 B** (`1 + 65 + 16`, `kSealToDeviceOverheadBytes`), i pro prázdná data.
- Přidružená data se nešifrují ani neukládají – příjemce je musí znát sám a předat tatáž. Aplikace
  do nich dává vše, co svazuje box s kontextem (popisek formátu, `device_id` odesílatele…), aby
  prostředník nemohl box přesunout jinam.
- Odesílatel zapečetí jen na dohodový klíč, jehož `key_agreement_signature` ověřil jako ap-ka/2
  pro účet příjemce (vlastní seznam zařízení, u kontaktu `realm` a `user_id` z připnutého záznamu).
  **Jediná výjimka je párování (verze 4):** nové zařízení B ještě žádný ap-ka/2 nemá, protože ho
  podepíše až po přijetí účtu. A proto zapečetí účet (`device_add_account`) na dohodový klíč B,
  který ověřil závazkem: `commit` váže `signing_key` a `key_agreement_key` B a A ho ověřilo spolu
  s QR nebo krátkým kódem ([`../ap/pairing.md`](../ap/pairing.md), kap. 3a). Dělá to knihovna sama
  (`secure::sealToDevice`), fasáda `Device::sealToDevice` tuto výjimku nemá.
- **Zapečetění neříká, kdo ho vyrobil** a příjemce nemá dopřednou bezpečnost (jeho dohodový klíč je
  dlouhodobý). Odesílatele musí ověřit obsah (podpis uvnitř dat); data mají krátkou dobu života.
- **Otevření:** příjemce zkontroluje verzi a že `E` je platný bod, spočítá totéž se svým dohodovým
  klíčem (v čipu) a dešifruje; neplatná značka = box se zahodí.

Vektory: `tests/fixtures/ap/seal-to-device.json` (0 B, 1 B, 100 B a pět záporných případů).

## 9. Zlaté vektory a kontrola

Vektory jsou v `tests/fixtures/ap/*.json` (bajty jako hex malými písmeny, každý soubor má
`description` a popis polí `fields`). Vyrábí je referenční generátor `tools/ap/generate.py`
z pevných semínek `SHA-256("ap-test-vector/1 " ‖ popisek)`; je to nezávislá kontrola formátu
v Pythonu, ne implementace protokolu.

| Soubor | Obsah |
|---|---|
| `fingerprints.json` | otisky, zobrazení, párovací kód |
| `handshake-signatures.json` | podpisy handshaku – oba kontexty, obě role |
| `key-agreement-signature.json` | `key_agreement_signature` ap-ka/1 – bajty podpisu pro kontrolu formátu; od 10800 všechny `valid: false` |
| `key-agreement-signature-account.json` | `key_agreement_signature` ap-ka/2 vázaný na účet, i neplatné (jiný účet, ap-ka/1, cizí klíč) |
| `add-account-signature.json` | podpis účtu při párování (ap-add-account/1), i neplatné (jiný uživatel, jiný účet, jiné párování) |
| `noise-public.json` | veřejné vektory Noise NN a NK (cacophony) |
| `noise-nk.json` | obal relay: handshake, ověřovací rámec, řídicí zprávy, výměna klíče |
| `noise-nn.json` | ap obal: handshake, ověřovací rámce, výměna stavu seznamu, data, zavírací rámec, negativní případy |
| `secret-wrap.json` | obalení tajemství, `ap.user_key.wrapped`, negativní případy |
| `seal-to-device.json` | zapečetění pro zařízení (kap. 8.1), negativní případy |
| `primitives.json` | primitiva pod protokolem – Base32, Crockford, Base45, SHA-256, BLAKE2b, HMAC-SHA1/512, Argon2id – z nezávislých implementací Pythonu (`tools/ap/ap_primitives.py`) pro test shody C++ = Python |
| `device-list.json` | seznam zařízení verze 1–3 a pravidla přijetí |
| `messages.json` | příklad každé řídicí zprávy, rámců L2 a veřejného API |
| `log-events.json` | katalog událostí logu a zlaté zprávy |
| `control-flows.json` | toky řídicího spojení (registrace, přidání zařízení, spojení, výpadek): zprávy každého spojení v pořadí a log zařízení i relay; vyrábí `tools/ap/ap_flows.py`, každou zprávu ověří proti CDDL |

```
python -m venv .venv && .venv/bin/pip install -r tools/ap/requirements.txt    (Windows: .venv\Scripts\pip)
.venv/bin/python tools/ap/generate.py            # vyrobí vektory znovu
.venv/bin/python tools/ap/generate.py --check    # ověří uložené vektory, příklady proti CDDL a katalog logu
```

`--check` navíc ověří generátor sám: podpis proti vektoru RFC 6979 (A.2.5), primitiva proti vektorům RFC 4648, 9285 a 9106, Noise proti veřejným
vektorům, vlastní kodér CBOR proti `cbor2` a příklady zpráv dvěma validátory CDDL.
