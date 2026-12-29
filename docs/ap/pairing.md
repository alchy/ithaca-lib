# Párování se závazkem: QR a krátký kód (verze 2 a 4 řídicích zpráv)

Stav: **hotové v knihovně** (ap_secure, ap_control, ap_connection, ap_device, C API i Python;
v C API je párování se závazkem od `AP_API_VERSION` 10100, `*_confirm_pairing_sas` a
`require_pairing_commitment` od 10200). **Od `AP_API_VERSION` 10800 jde zařízení přidat jen ve
verzi 4** (párování se závazkem + vazba záznamu zařízení na účet, kap. 3a); verze 1–3 zařízení
nepřidají. Relay (`ap-relay`) musí doplnit svou část – kap. 8. Zprávy a pole:
[`../protocols/ap-messages.md`](../protocols/ap-messages.md), kap. 9.1; schéma
[`ap-messages.cddl`](../protocols/ap-messages.cddl).

## 1. Co to řeší

Ve verzi 1 se nové zařízení **B** přidává k účtu tak, že uživatel porovná **párovací kód**
(`pairing_code`, otisk klíče B a uživatelského klíče) na B a na schvalujícím počítači **A**.
Kód je dlouhý (opisuje se těžko) a je spočítaný jen z klíčů – kdyby ho uživatel nečetl celý,
útočník, který ovládá relay, by mohl hledat vlastní klíč s podobným kódem.

Verze 2 přidává:

1. **QR (hlavní cesta):** B ukáže QR, A ho naskenuje kamerou. A tím ověří, že klíče B, které
   dostal od relay, jsou opravdu klíče zařízení, které uživatel drží v ruce. Nic se neopisuje.
2. **Krátký kód SAS (záložní cesta):** 6 číslic (např. `042 917`), které ukáží obě zařízení.
   Uživatel je porovná očima. Kód je krátký, ale díky **závazku** (commitment) ho útočník nemůže
   „vyhledat“ – má jediný pokus s pravděpodobností úspěchu 1 : 1 000 000.
3. **Jediné otevření:** žádost smí otevřít (claim) jen jedno zařízení účtu; relay ji na něj sváže
   a ostatním pošle `device_add_claimed`.

`pairingCode()` (verze 1) zůstává beze změny a funguje dál; verze 2 se zapíná vyjednáním.

## 2. Jak se verze 2 / 4 zapne

Od `AP_API_VERSION` 11500 je **výchozí verzí řídicích zpráv verze 4** (`{4}`,
`require_pairing_commitment = true`), která obsahuje vše z verzí 2–4 včetně párování se závazkem
a účetní vazbou `ap-ka/2`. Pro běžné aplikace tedy není nutné `protocol_versions` nastavovat.
Explicitní nastavení (např. `{1, 2, 3, 4}` pro kompatibilitu se staršími klienty/testy):

| Vrstva | Výchozí / explicitní `protocol_versions` | Jak zjistit vyjednanou verzi |
|---|---|---|
| C++ `ControlClient` / `ControlServer` | výchozí `{4}` (explicitně `Config::protocol_versions`) | `ControlClient::protocolVersion()`, `HelloCompleted` |
| C++ `Device` | výchozí `{4}` (explicitně `Device::Options::protocol_versions`) | `DeviceStatus::protocol_version` |
| C API | výchozí `[4]` (explicitně `"protocol_versions"`) | stav zařízení `"protocol_version"` |
| Python | výchozí `[4]` (`ap.Device(...)`, `RelayCore.create_connection(...)`) | `dev.status().protocol_version` |

Při explicitním snížení pod verzi 2 vrací metody verze 2 chybu **`Unsupported`** (v Pythonu
`ap.UnsupportedError`). Protějšek, který verzi 2 nezná, nikdy nedostane zprávu verze 2 (relay mu
nepošle ani žádost se závazkem – takovou žádost může schválit jen zařízení verze 2+).

## 3. Průběh (krok za krokem)

```
 B (nové zařízení)                  relay                       A (schvalující počítač)
 ─────────────────                  ─────                       ──────────────────────
 losuje nonce_b (32 B)
 commit = H(klíče B, nonce_b)
 device_add_request{…, commit} ───►
 device_add_confirm{totp}      ───►  device_add_pending{…, commit} ───► (DeviceAddRequested, commitment=true)
 ◄── user_public_key
 ukáže QR "AP-PAIR:1:…"  ......... uživatel naskenuje QR na A ........► verifyPairingQr(pairing_id, qr)
                                                                       claimDeviceAdd(pairing_id):
                                                                         losuje nonce_a (32 B)
                                   ◄─── device_add_challenge{nonce_a}
                                   (relay sváže žádost s A, ostatním počítačům device_add_claimed)
 ◄── device_add_challenged{nonce_a}
 device_add_reveal{nonce_b}    ───►
 SAS = H(…, nonce_a, nonce_b)                                  ───► device_add_revealed{nonce_b}
 PairingSasReady{approver=false}                                    ověří commit; nesedí → sám zamítne
                                                                    PairingSasReady{approver=true}
 uživatel porovná SAS (na QR cestě stačí, že A ukázal „QR ověřeno“ – viz pravidlo níže)
 confirmPairingCode()                                               approveDeviceAdd(pairing_id)
 ◄── device_add_result{approved, …}                                 ───► device_add_approve
 DeviceAddCompleted
```

**Pravidlo pro QR cestu:** povinné je jen ověřené QR na A (`verifyPairingQr` ok); pak A schválí
bez porovnání SAS. B dostane `pairing_sas_ready` i na QR cestě a ukáže SAS s otázkou „Ukazuje
počítač ‚QR ověřeno‘ (nebo stejný kód)?“ – kanálem je uživatel, který vidí obě obrazovky; po jeho
potvrzení B volá `confirmPairingCode()`. Zobrazit SAS i na QR cestě a po
dokončení porovnat kód bezpečnosti účtu (`safety_code`) je **doporučení** pro UI (chrání B před
podstrčeným účtem, kap. 7), knihovna ho nevynucuje.

Pravidla, která hlídá knihovna sama (aplikace je nemusí psát):

- **B** odhalí `nonce_b` jen jednou a jen po `nonce_a`; druhé `device_add_challenged` odmítne.
- **B** u žádosti se závazkem (vyjednaná verze 2, `pairing_qr` neprázdné) nedovolí
  `confirmPairingCode()`, dokud SAS nezná (`InvalidArgument`). U žádosti **verze 1**
  (`pairing_qr` prázdné) platí dřívější pravidlo: potvrdit po porovnání `pairing_code`.
- **A** nedovolí `approveDeviceAdd()` u žádosti se závazkem, dokud: nebyl `claimDeviceAdd()`,
  nepřišlo `PairingSasReady`, QR neskončilo neshodou, žádost neotevřelo jiné zařízení **a zároveň**
  QR této žádosti neprošlo `verifyPairingQr()` (ok), nebo uživatel nepotvrdil shodu krátkého
  kódu `confirmPairingSas(pairing_id)` (vše `InvalidArgument`). Pojistkou tak není jen aplikace.
  `rejectDeviceAdd()` jde vždy (kromě žádosti otevřené jinde).
- **A – opakování schválení.** `confirmPairingSas()` je idempotentní: dokud rozhodnutí neodešlo,
  druhé volání vrátí `ok()` a nic nemění. Když relay schválení odmítne dočasně (`operation_failed`
  s `operation == "device_add_approve"` a chybou `unavailable` nebo `throttled`), rozhodnutí se
  nepočítá jako odeslané a `approveDeviceAdd()` jde na **stejném spojení** zavolat znovu; potvrzení
  kódu i ověřené QR platí dál. `Io` z `approveDeviceAdd()` nebo `confirmPairingSas()` znamená, že
  řídicí spojení neběží. Stav otevření (`claimDeviceAdd`, `nonce_a`, ověřené QR, potvrzený kód) je
  jen v paměti spojení a s ním **záměrně zaniká**: po novém připojení vrátí `confirmPairingSas()`
  i `approveDeviceAdd()` pro tuto žádost `InvalidArgument`. Žádost pak A zamítne
  (`rejectDeviceAdd`) nebo ji nechá vypršet a uživatel na B začne znovu. Důvod: relay žádost se
  závazkem po konci spojení stejně ukončí a `nonce_a` se pro jedno `pairing_id` nesmí losovat
  podruhé (relay by získal další pokus o shodu kódu).
- **A** při neshodě závazku sám pošle `device_add_reject` a vydá `PairingCommitMismatch`.
- **A** losuje `nonce_a` pro jedno `pairing_id` jen jednou. Po chybě relay u `device_add_challenge`
  (kromě `already_resolved` a `expired` – tehdy žádost skončila a nový claim nemá smysl) jde `claimDeviceAdd()` zavolat znovu, ale pošle **totéž** `nonce_a` –
  relay tím nezíská další pokus o shodu kódu.
- **A** nepřepíše žádost, kterou už zná: druhé `device_add_pending` se stejným `pairing_id`
  a stejnými klíči i závazkem se ignoruje (log `device_add_pending_ignored`, `duplicate`); s jinými
  klíči nebo závazkem knihovna žádost sama zamítne a vydá `PairingCommitMismatch` (log
  `device_add_rejected`, `pending_conflict`). Neshoda QR, `nonce_a` ani stav otevření se tím
  nevynulují. Pending k žádosti, která už skončila (rozhodnutá, vyřešená jinde), se ignoruje
  (`finished`); zařízení si na spojení pamatuje 256 žádostí (`limit`).
- **A** na spojení verze 2 přijme jen žádost se závazkem: pending bez `commit` zamítne sám
  (`device_add_rejected`, `commitment_missing`) a vydá `operation_failed` s `operation ==
  "device_add_pending"` a chybou `version_incompatible` (žádost se aplikaci nezobrazí). Volba
  `require_pairing_commitment` (C++ `Config` / `Device::Options`, C a Python stejné jméno) totéž
  vynutí i na spojení verze 1 – nové aplikace bez zařízení verze 1 ji nastaví na `true`.
  **Jen spolu s `protocol_versions = {1, 2}`:** s výchozím `{1}` zařízení vyjedná verzi 1, relay
  mu pošle jen žádosti bez závazku a ty se všechny odmítnou (knihovna tuto kombinaci nehlídá).
- **A i B** přijmou z `hello` jen verzi, kterou samy nabídly; jinou relay vnutit nemůže (spojení
  skončí, `operation_failed` `hello` / `version_incompatible`).
- `device_add_claimed` k žádosti, kterou otevřelo toto zařízení, se ignoruje (log
  `device_add_claimed_ignored`); relay jí tak nezablokuje vlastní schválení.
- **B**: když `device_add_reveal` nejde odeslat (nebo SAS nejde spočítat), knihovna přidání hned
  ukončí (`device_add_ended`, důvod `reveal_failed` / `sas_failed`) – druhý challenge by B stejně
  ignorovalo. Neodhalené `nonce_b` se po každém konci žádosti vynuluje.
- Po výpadku spojení **i po restartu aplikace** B ztratí `nonce_b` (drží se jen v paměti, nikdy na
  disku) – rozpracovanou žádost se závazkem zahodí (`device_add_ended`, důvod `commitment_lost`)
  a uživatel začne znovu (`requestDeviceAdd`). Žádost verze 1 se po restartu naváže jako dřív.
  Žádost se závazkem je vázaná na spojení B, které ji založilo: **skončí-li toto spojení, relay
  žádost ukončí jako vypršelou** (A dostane `device_add_resolved`, `outcome == "expired"`), protože
  B bez `nonce_b` žádné nové `device_add_challenged` nedokončí. Při **výpadku spojení za běhu** (i po `disconnect()`) vydá
  knihovna B `commitment_lost` hned při konci spojení (od `AP_API_VERSION` 11100; automat hlásí
  `discard_reason` `link_closed`), i když relay na žádost ještě neodpověděl (`pairing_id` jsou pak nuly);
  po novém připojení fasáda žádný další konec téhož přidání nehlásí (ani `commitment_lost`, ani `rejected`
  z odpovědi na `hello`; tatáž žádost = stejné `pairing_id`, nebo jakákoli, když relay žádost před koncem
  spojení nepřijal). Konec jiné žádosti se hlásí. Platí jen pro protokol verze 2 a vyšší: ve verzi 1 závazek není a žádost po
  výpadku pokračuje z `hello.pending`. **Po restartu aplikace** vydá `commitment_lost` hned po
  novém připojení (relay v odpovědi na `hello` hlásí rozpracovanou žádost, kterou B bez `nonce_b` nedokončí). **Platí i pro žádost už schválenou**
  (relay ji v `hello` hlásí jako `approved`): výsledek schválení B po výpadku nepřijme, protože
  potvrzení SAS se neukládá. Relay proto po konci spojení B schválení nepřijme (`expired`, viz
  kap. 8) a zbývá jen úzké okno „relay schválení přijal, B spadlo dřív, než dostalo
  `device_add_result`“. Pak je B v seznamu zařízení účtu bez uživatelského klíče: A ho uvidí
  v `devices()`, nikdy se nepřipojí jako člen účtu; aplikace A ho odvolá (`revoke`) a B začne
  znovu. Zahození na B (`discardDeviceAdd`) po schválení dopadne stejně. Výpadek spojení A uprostřed otevřené
  žádosti: bez spojení nejde nic poslat (`Io`); po novém připojení A žádost zamítne
  (`rejectDeviceAdd`), nebo ji nechá vypršet (5 min). Uživatel pak na B začne znovu. **Restart
  procesu A** je totéž: stav otevření (`claimDeviceAdd`, `nonce_a`) a ověřené QR jsou jen v paměti,
  takže žádost otevřenou před restartem už A neschválí; v `pendingRequests()` ji po restartu
  může ještě vidět, ale jen ji zamítne nebo nechá vypršet. Nové párování pak začne skenem QR
  nové žádosti.

### Co je dovoleno kdy (matice)

| Kdo | Stav | Smí volat | Čeká na | Jinak |
|---|---|---|---|---|
| B | po `device_add_started` | `confirmDeviceAdd(totp)`, `discardDeviceAdd()` | `pairing_code_ready` | `operation_failed` `bad_code` → zeptat se na TOTP znovu; `throttled` / `unavailable` → `retry_after` s; `peer_offline` → žádný vhodný počítač online, zkusit `confirmDeviceAdd` znovu později (nový TOTP). Po všech čtyřech chybách zůstává `DeviceStatus::pending == DeviceAddWaitingCode` (`"device_add_waiting_code"`) |
| B (v2) | po `pairing_code_ready` s `pairing_qr` | `discardDeviceAdd()` | `pairing_sas_ready` | `confirmPairingCode()` = `InvalidArgument` |
| B (v1) | po `pairing_code_ready` bez `pairing_qr` | `confirmPairingCode()`, `discardDeviceAdd()` | `device_add_completed` | – |
| B (v2) | po `pairing_sas_ready` | `confirmPairingCode()`, `discardDeviceAdd()` | `device_add_completed` | – |
| A | `device_add_requested`, `commitment == false` | `approveDeviceAdd`, `rejectDeviceAdd` (po porovnání `pairing_code`) | `device_add_resolved` | – |
| A | `device_add_requested`, `commitment == true` | `verifyPairingQr` (při každém skenu, i opakovaně; událost přijde dřív, než B ukáže QR – `pairing_id` si držet), `claimDeviceAdd` (jednou: po shodě QR, nebo tlačítkem bez kamery), `rejectDeviceAdd` | `pairing_sas_ready` | `approveDeviceAdd` = `InvalidArgument` |
| A | po `pairing_sas_ready` (`approver`) | po ověřeném QR rovnou `approveDeviceAdd`; bez QR nejdřív `confirmPairingSas` (uživatel potvrdil shodu kódů), pak `approveDeviceAdd`; `rejectDeviceAdd` | `device_add_resolved` | `approveDeviceAdd` bez QR i bez `confirmPairingSas` = `InvalidArgument` (knihovna to hlídá sama) |
| A | po `device_add_claimed_elsewhere` | nic (žádost skrýt) | `device_add_resolved` | vše = `InvalidArgument` |

Odpověď na `confirmDeviceAdd`, která dorazí až po `discardDeviceAdd()` (nebo patří jinému `pairing_id`),
klient zahodí: nevznikne `pairing_code_ready` ani `operation_failed` a přidání zůstane ukončené
(log `device_add_reply_ignored`). Aplikace nic filtrovat nemusí – kontrolu dělá knihovna; po
`discardDeviceAdd()` (vrací chybu jen tehdy, když žádné přidání neběží) přijde `device_add_ended`
s `discarded` a další události tohoto přidání už ne. Log aplikace nečte; slouží k diagnostice, např.
`{"event":"device_add_reply_ignored","pairing_id":"…","reason":"wrong_step"}` (WARNING, `ap.service`).

Platnost žádosti: **5 minut** od `device_add_request` (`expires_at` v `device_add_started` a
`device_add_requested`, sekundy od epochy). Po ní B dostane `device_add_ended` s důvodem
`expired` a A `device_add_resolved` s `outcome == "expired"`. Zrušit smí B kdykoli
`discardDeviceAdd()`, A kdykoli `rejectDeviceAdd()` (kromě žádosti otevřené jinde).

### Smíšené verze

| B | Relay | A | Co se stane |
|---|---|---|---|
| v2 | v1 | libovolné | vyjedná se verze 1: B ukáže `pairing_code` (bez QR), párování verze 1 |
| v1 | v2 | v2 | žádost bez závazku A **zamítne** (`version_incompatible`, viz pravidla výše); B dostane `device_add_ended` s `rejected`. Starší zařízení verze 1 přidejte přes počítač, který vyjednal jen verzi 1 (bez `require_pairing_commitment`), nebo ho aktualizujte |
| v2 | v2 | jen v1 | relay žádost se závazkem zařízení verze 1 **nepošle**; je-li online jen schvalující zařízení verze 1, odpoví relay na `device_add_confirm` chybou **`peer_offline`** (B ji dostane hned jako `operation_failed`, `error == "peer_offline"`). UI B: „Žádný počítač, který umí párování QR, není online – aktualizujte schvalující aplikaci.“ Žádost zůstává (do 5 min): až je počítač verze 2 online, B zavolá znovu `confirmDeviceAdd` s novým TOTP; jinak `discardDeviceAdd()`. Totéž platí pro `peer_offline` u verze 1 (žádný počítač účtu online). |

Verze 4 (kap. 3a) – přidání zařízení běží jen na verzi 4 u B, relay i A. Nižší verzi spojení
vyjednat může, přidání se pak ale nezahájí (`Unsupported`) nebo ho relay odmítne
(`version_incompatible`); přidání se nikdy nepřepne na nižší verzi:

| B | Relay | A | Co se stane |
|---|---|---|---|
| v4 | v4 | v4 | párování verze 4 (kap. 3a) |
| nabízí jen 4 | jen 1–3 | libovolné | `hello` skončí chybou `version_incompatible`; B se k relay nepřipojí |
| nabízí i 1–3 | jen 1–3 | libovolné | vyjedná se nižší verze; `startDeviceAdd()` / `requestDeviceAdd()` vrátí `Unsupported` |
| jen 1–3 | v4 | libovolné | relay odpoví na `device_add_request` chybou `version_incompatible` (audit `device_add` krok `request`) |
| v4 | v4 | jen 1–3 | `device_add_pending` bez podpisu dostanou jen spojení verze 4; bez takového počítače online odpoví relay na `device_add_confirm` chybou `peer_offline` (jako u verze 2 výše) |

Pravidlo nasazení: verzi 2 zapínejte na nových zařízeních až poté, co ji umí schvalující počítače
účtu (nejdřív aktualizovat počítače). Vědomě **není** přechod zpět na verzi 1 u téže žádosti –
relay by jím mohl vynutit slabší cestu (downgrade).

Verzi poznáte: `DeviceStatus::protocol_version` (`0` = ještě nevyjednáno, `1`, `2`) – rozhodujte
až po události `connected`. B pozná verzi 2 také podle neprázdného `pairing_qr`.

### Co uvidí B při podvrhu

Když A zamítne kvůli neshodě závazku nebo QR, B dostane jen `device_add_ended` s důvodem
`rejected` – stejně jako při ručním zamítnutí (relay je nedůvěryhodný, B mu důvod nevěří).
Varování ukazuje A: při neshodě závazku událost `pairing_commit_mismatch` (knihovna žádost sama
zamítla); při neshodě QR jen návratová hodnota `verifyPairingQr` = `VerificationFailed` –
**žádost knihovna sama nezamítá**, aplikace zavolá `rejectDeviceAdd` (schválit ji už nepůjde).
V kontextu párování znamená `VerificationFailed` / `VerificationFailedError` vždy podvrh QR.

Kdo ověřuje `nonce_b`: **obojí**. Relay postavený na knihovně (`ControlServer`) odmítne reveal,
který nesedí se závazkem (`invalid`; B dostane `operation_failed` s `operation ==
"device_add_reveal"` – UI B: „Párování selhalo, začněte znovu“ a `discardDeviceAdd()`). A ověřuje
znovu sám; `pairing_commit_mismatch` tedy uvidí jen tehdy, když relay kontrolu vynechal
(starý nebo podvržený relay). Bezpečnost na relay nestojí: bez sedícího reveal A nedostane
`pairing_sas_ready` a schválit nejde.

### Odmítnutí od relay

`operation_failed` nese od `AP_API_VERSION` 10400 `pairing_id` odmítnuté žádosti v poli
`request_ref` (C++ `OperationFailed::id`, 16 B), takže A chybu přiřadí i při více otevřeních
(`claimDeviceAdd`) najednou. Starší knihovna pole nemá; tam platí: nejvýš jedno nevyřízené otevření
najednou – výsledek patří poslední otevírané žádosti. Nové zařízení B zná `pairing_id` vlastní
žádosti ze `status().pairing_id` (od `device_add_started` do konce žádosti, i po obnovení spojení),
takže ho po restartu spáruje s událostmi A i s `request_ref`.
`not_allowed` u `device_add_challenge` = tato žádost je už otevřená tímto zařízením nebo jde
o žádost verze 1. `already_resolved` u
`device_add_challenge` = žádost otevřelo jiné zařízení (přijde i `device_add_claimed_elsewhere`
s `pairing_id`); `expired` = žádost vypršela; `peer_offline` = B nemá spojení.

## 3a. Verze 4: záznam zařízení vázaný na účet

**Proč.** Ve verzích 1–3 podepisovalo B svůj dohodovací klíč bez účtu (ap-ka/1:
`"ap-ka/1" ‖ device_id ‖ key_agreement_key`). Takový záznam zařízení platil v seznamu
**libovolného** účtu: kdo záznam viděl (relay, kontakt), mohl ho vložit do seznamu jiného účtu
a zařízení by se tvářilo jako jeho člen. Od verze 4 B podepisuje dohodovací klíč **pro jeden
účet** (ap-ka/2: `"ap-ka/2" ‖ device_id ‖ key_agreement_key ‖ L(realm) ‖ L(user_id)`, `L` =
délka u16 big-endian a bajty textu). Podepíše ho, až když ví, ke kterému účtu se přidává: podle
podpisu účtu `user_sig` (ap-add-account/1, kap. 4), který udělal uživatelský klíč ověřený přes QR
nebo krátký kód. `ka_sig` ve schématu níže = tento podpis ap-ka/2.

**Jak se zapne.** Od `AP_API_VERSION` 11500 je verze 4 (`{4}`, `require_pairing_commitment = true`)
**výchozí** v C++, C API i Pythonu – funguje bez další konfigurace. Verze 4 obsahuje vše z verzí 2
a 3 (závazek, QR, SAS, pozvánky, schránka, push). Bez vyjednané verze 4 (při explicitním snížení na
verze 1–3):

- B: `startDeviceAdd()` / `requestDeviceAdd()` vrátí **`Unsupported`** (nic se nepošle);
- relay postavený na knihovně odpoví na `device_add_request` chybou **`version_incompatible`**;
- ap-ka/1 se nepřijme nikde (seznam zařízení, obal klíče, zapečetění pro kontakt) – staré
  zařízení musí aktualizovat knihovnu a projít přidáním znovu.

**Průběh** (navazuje na kap. 3 – po `PairingSasReady` na obou stranách):

```
 B (nové zařízení)                  relay                       A (schvalující počítač)
 device_add_request{…, commit}      (bez key_agreement_signature)
 … confirm, QR, challenge, reveal, SAS jako ve verzi 2 …
                                                                approveDeviceAdd(pairing_id):
                                                                  user_sig = podpis uživ. klíčem
                                                                  (ap-add-account/1, kap. 4)
                                                                  sealed = zapečetit pro B
                                   ◄─── device_add_account{pairing_id, sealed}
 ◄── device_add_account_delivered{pairing_id, sealed}
 otevře sealed, ověří realm,
 nonce_a a user_sig proti
 user_public_key ze SAS/QR
 ka_sig = ap-ka/2(realm, user_id)
 device_add_signed{pairing_id, ka_sig} ───►  relay ověří ap-ka/2
                                             pro (realm, user_id z confirm)
                                   ───► device_add_signature{pairing_id, ka_sig}
                                                                ověří ap-ka/2 pro svůj účet;
                                                                zapíše B do seznamu, obalí klíč
                                   ◄─── device_add_approve{…}
 ◄── device_add_result{approved, …}
 přijme seznam jen tohoto účtu
 DeviceAddCompleted
```

`sealed` = `secure::sealToDevice` pro dohodovací klíč B (AD = `"ap-add-account/1" ‖ pairing_id`).
B ještě nemá podpis ap-ka/2, proto A zapečetí na klíč ověřený závazkem: `commit` váže
`signing_key` a `key_agreement_key` B a A ho ověřilo při reveal spolu s QR nebo SAS. Je to jediná
výjimka z pravidla „zapečetit jen na klíč s ověřeným ap-ka/2“ (ap-protocol kap. 8.1). Zapečetěný obsah:
CBOR `{realm, user_id, nonce_a, user_sig}`; velikost 83–512 B. Relay obsah nevidí a změnit
ho neumí (B by ho neotevřelo).

**API se nemění.** Aplikace volá stejné metody jako ve verzi 2: A `approveDeviceAdd()` (knihovna
nejdřív pošle účet a schválení odešle sama, až dorazí a ověří se podpis B), B `confirmPairingCode()`.
Druhé `approveDeviceAdd()` před příchodem podpisu vrátí `InvalidArgument`. Při chybě relay u
`device_add_account` jde `approveDeviceAdd()` zavolat znovu.

Pravidla, která hlídá knihovna sama:

- **B** podepíše dohodovací klíč pro účet **jen** z otevřeného `sealed`, jehož `realm` je realm
  konfigurace B, `nonce_a` je to z této žádosti a `user_sig` ověří uživatelský klíč, ze kterého
  B počítalo SAS/QR. Jinak nic nepodepíše a přidání zahodí (`device_add_ended`, důvod
  **`account_invalid`**).
- **B** přijme výsledek přidání (`device_add_result` i schválený výsledek v `hello`) jen pro
  párování, ve kterém podepsalo, a jen se seznamem právě toho účtu (`user_id` a `realm`); jinak
  důvod **`account_mismatch`**. Nepodaří-li se odeslat `device_add_signed`, důvod
  **`signed_failed`**.
- **A** ověří ap-ka/2 od B pro **svůj** `realm` a `user_id`. Neplatný podpis = A žádost samo
  zamítne (`device_add_reject`, log `device_add_rejected` s důvodem
  `key_agreement_signature_invalid`) a do seznamu nic nezapíše. Protože relay podpis před předáním
  ověřil, zapíše A navíc **`device_add_signature_forged`** (ERROR): podezření na podvrh relay,
  ne běžná chyba zařízení B. Od 11300 dostane aplikace na A navíc událost
  **`pairing_signature_invalid`** (`pairing_id`), aby mohla ukázat bezpečnostní upozornění.
- **Relay** (`ControlServer`) přijme `device_add_account` jen od zařízení, které žádost otevřelo
  a dostalo reveal, a jen do prvního výsledku `ok` (po `not_allowed`, `peer_offline` nebo
  `unavailable` smí A účet poslat znovu); `device_add_signed` jen od B, po doručení účtu, s ap-ka/2
  platným pro `realm` spojení a `user_id` z `device_add_confirm` – jediný pokus (neplatný podpis
  = `invalid`, další pokus = `not_allowed`; ani po výsledku `peer_offline` nebo `unavailable` se
  podpis znovu nepřijme – B přidání stejně zahodí jako `signed_failed`). Podpis ověřuje podpisovým klíčem B z obalu relay
  (`signing_key` spojení B). `user_id` je účet, ke kterému relay žádost přiřadil, když ověřil kód
  z telefonu v `device_add_confirm`. Schválení (`device_add_approve`) přijme až poté, co vázanému A
  doručil podpis B (`device_add_signature`).

**Výpadek spojení B po schválení (verze 4).** Stav párování B (`nonce_b`, podpis pro účet) je jen
v paměti spojení. Když spojení B skončí poté, co relay schválení přijal, ale dřív, než B dostalo
`device_add_result`, B po novém připojení žádost zahodí (`device_add_ended`, důvod
`commitment_lost`) a nic si neuloží. V seznamu účtu ale B už je, i když nemá uživatelský klíč. Je to
stejné úzké okno jako ve verzi 2 (kap. 3). **Náprava:**

1. A ukáže v seznamu zařízení (`devices()`) i toto zařízení. UI na A ho nesmí skrýt, protože
   jinak by ho uživatel nemohl odvolat.
2. Uživatel na A zařízení odvolá (`revoke`).
3. Na B se párování zopakuje od začátku (`requestDeviceAdd`).

Knihovna sama nic neodvolává: rozhodnutí patří uživateli na A.

**Hrozby, které verze 4 zavírá:** relay ani kontakt nemohou vložit záznam zařízení do seznamu
cizího účtu (podpis platí jen pro jeden `realm` + `user_id`); relay nemůže B podstrčit jiný účet,
než jehož uživatelský klíč B ověřilo krátkým kódem (`user_sig`), ani přehrát `user_sig` z jiného
párování (podpis váže `pairing_id`, `nonce_a`, `nonce_b` a klíče B).

## 4. Kryptografie (závazné; ověřeno zlatým vektorem `tests/fixtures/ap/pairing-sas.json`)

`‖` = spojení bajtů, `H` = SHA-256. Klíče jsou nekomprimované body P-256 (65 B), `pairing_id`
16 B, `nonce_a` a `nonce_b` po 32 B z kryptografického generátoru.

| Hodnota | Výpočet |
|---|---|
| `commit` (32 B) | `H("ap-pair-commit/1" ‖ signing_key_B ‖ key_agreement_key_B ‖ nonce_b)` |
| SAS digest | `H("ap-pair-sas/1" ‖ pairing_id ‖ signing_key_B ‖ key_agreement_key_B ‖ user_public_key ‖ nonce_a ‖ nonce_b)` |
| `pairing_sas` | prvních 8 B digestu jako u64 big-endian, `mod 1 000 000`, 6 číslic s nulami zleva (`"042917"`; zobrazení `"042 917"`) |
| QR tag | `H("ap-pair-qr/1" ‖ pairing_id ‖ signing_key_B ‖ key_agreement_key_B ‖ user_public_key ‖ commit)` |
| `user_sig` (verze 4, 64 B) | ECDSA-P256 uživatelským klíčem nad `"ap-add-account/1" ‖ pairing_id ‖ nonce_a ‖ nonce_b ‖ signing_key_B ‖ key_agreement_key_B ‖ L(realm) ‖ L(user_id)` (zlatý vektor `add-account-signature.json`) |
| `key_agreement_signature` (verze 4, ap-ka/2, 64 B) | ECDSA-P256 podpisovým klíčem B nad `"ap-ka/2" ‖ device_id_B ‖ key_agreement_key_B ‖ L(realm) ‖ L(user_id)` (zlatý vektor `key-agreement-signature-account.json`) |

`L(x)` = délka textu jako u16 big-endian a jeho bajty UTF-8. `realm` a `user_id` musí mít tvar
podle registru (jinak `InvalidArgument`).

### Formát QR

```
AP-PAIR:1:<pairing_id 32 hex>:<tag 64 hex>
```

- Přesně **107 znaků**, hex **velkými písmeny**, bez mezer a konce řádku. Všechny znaky patří do
  alfanumerického režimu QR (menší kód).
- `1` = verze formátu. Jiná verze = `Unsupported`; cokoli jiného (malá písmena, jiná délka,
  jiný prefix) = `Format`.
- **Nic tajného**: `pairing_id` je jen jméno operace, tag je otisk veřejných hodnot. Vyfocený QR
  útočníkovi nepomůže – tag platí jen pro tuto žádost a tyto klíče.
- `user_public_key` v tagu je ten, který **B dostal od relay** v `device_add_confirm`. A ho porovná
  se svým – tím odhalí i relay, který B podstrčil cizí účet.

Čtečka QR: text předejte **beze změny velikosti písmen**; odřízněte jen bílé znaky na začátku a
konci (některé čtečky přidají konec řádku). Malá písmena nebo jiná délka = `Format`.

Výsledky ověření QR (`verifyPairingQr`): `ok` = sedí; `VerificationFailed` = stejná žádost, jiné
klíče (podvrh – žádost zamítnout); `InvalidArgument` = QR patří jiné žádosti (uživatel naskenoval
starý kód); `Format` / `Unsupported` = není to QR párování.

## 5. API po vrstvách

### 5.1 Fasáda `Device` (doporučeno)

**Předpoklady schvalujícího počítače A:** profil je registrovaný v účtu a drží uživatelský klíč
(počítač, kterým se účet založil, nebo už přidaný počítač), je připojený k relay (`connect()` a
`waitConnected()` prošly) a vyjednal verzi 2. Jinak mu relay žádost nepošle a ta po 5 minutách
vyprší (`device_add_ended` / `expired` na B). Když `connect` nebo `waitConnected` selže, A žádné
žádosti nedostane – aplikace ukáže chybu spojení a zkusí to znovu (spojení se jinak obnovuje samo).
Otevření a připojení A:

<!-- doc-check
#include <ithaca/ap/device/device.h>
using namespace ithaca;
using namespace ithaca::ap;
-->
```cpp
Status open_approver(std::unique_ptr<device::Device>& out) {
    device::Device::Options options;
    options.directory = "/cesta/k/profilu";
    options.protocol_versions = {1, 2};
    options.require_pairing_commitment = true;      // žádost bez závazku knihovna sama odmítne
    auto opened = device::Device::open(std::move(options));
    if (!opened.ok()) return opened.error();
    device::Device& me = *opened.value();
    if (Status s = me.setSetting("relay", "relay.example.org"); !s.ok()) return s;
    if (Status s = me.connect(); !s.ok()) return s;
    if (Status s = me.waitConnected(20000); !s.ok()) return s;
    out = std::move(opened.value());
    return okStatus();
}
```

**Vlákna:** smyčku událostí (`waitEvents`) a obsluhu UI (sken QR, tlačítko) aplikace často volá
z různých vláken. Metody `Device` smí volat víc vláken, ale vlastní stav aplikace (níže `waiting`,
`qr_ok`, v Pythonu `cekajici`, `qr_ok`) musí aplikace chránit sama (mutex), nebo obsluhu UI předat
do vlákna událostí.

**Nové zařízení B (C++):**

<!-- doc-check
#include <ithaca/ap/secure/fingerprint.h>
#include <ithaca/ap/secure/pairing.h>
std::string totp_from_user; std::string ask_totp_again(); bool user_says_codes_match();
void show_qr(const std::string&); void show_code(const std::string&); void show_sas(const std::string&); void report(const std::string&);
-->
```cpp
#include <ithaca/ap/device/device.h>
using namespace ithaca::ap;

device::Device::Options options;
options.directory = "/cesta/k/profilu";
options.protocol_versions = {1, 2};                  // nabídnout verzi 2
auto opened = device::Device::open(std::move(options));
if (!opened.ok()) return;                            // chyba profilu (Busy, Format, Io)
device::Device& me = *opened.value();
me.setSetting("relay", "relay.example.org");
if (!me.connect().ok() || !me.waitConnected(20000).ok()) return;

me.requestDeviceAdd("jana@example.org");
for (bool done = false; !done;) {
    for (const device::Event& event : me.waitEvents(1000)) {
        if (std::holds_alternative<device::DeviceAddStarted>(event)) {
            me.confirmDeviceAdd(totp_from_user);                 // kód z telefonu, nikdy do logu
        } else if (const auto* ready = std::get_if<device::PairingCodeReady>(&event)) {
            if (!ready->pairing_qr.empty()) {
                show_qr(ready->pairing_qr);                               // verze 2: ukázat QR, čekat na SAS
            } else {                                                      // relay umí jen verzi 1
                show_code(secure::fingerprintDisplay(ready->pairing_code));  // dlouhý párovací kód (secure/fingerprint.h)
                if (user_says_codes_match()) me.confirmPairingCode();     // verze 1: potvrdit hned
                else me.discardDeviceAdd();
            }
        } else if (const auto* sas = std::get_if<device::PairingSasReady>(&event)) {
            show_sas(secure::pairingSasDisplay(sas->pairing_sas));        // "042 917"
            if (user_says_codes_match()) me.confirmPairingCode();
            else me.discardDeviceAdd();
        } else if (std::holds_alternative<device::DeviceAddCompleted>(event)) {
            done = true;                                         // zařízení je v účtu
        } else if (const auto* ended = std::get_if<device::DeviceAddEnded>(&event)) {
            report(ended->reason);   // "rejected" | "expired" | "discarded" | "commitment_lost"
            done = true;
        } else if (const auto* failed = std::get_if<device::OperationFailed>(&event)) {
            if (failed->error == "bad_code") me.confirmDeviceAdd(ask_totp_again());   // špatný TOTP
        }
    }
}
```

**Schvalující počítač A (C++).** `device_add_requested` přijde dřív, než B ukáže QR – A si proto
`pairing_id` drží a ověřuje až při skenu. Záložní cesta bez kamery (krok 3 ukázky) `verifyPairingQr`
vynechá: po `claimDeviceAdd` A ukáže SAS, uživatel ho porovná s B a teprve pak A volá
`confirmPairingSas` a `approveDeviceAdd` (B `confirmPairingCode`). Otevřená (`claimDeviceAdd`) je
vždy nejvýš jedna žádost, protože `operation_failed` nenese `pairing_id`.

<!-- doc-check
#include <set>
#include <ithaca/ap/device/device.h>
#include <ithaca/ap/secure/fingerprint.h>
#include <ithaca/ap/secure/pairing.h>
using namespace ithaca;
using namespace ithaca::ap;
bool user_confirms_code(const std::string&); bool user_says_codes_match(); void show_request(const control::Id16&); void hide_request(const control::Id16&);
void show_sas(const std::string&); void warn_user(const std::string&); std::string trim(const std::string&);
-->
```cpp
// Stav A: žádosti se závazkem čekající na sken / tlačítko a žádosti s ověřeným QR.
std::set<control::Id16> waiting, qr_ok;           // control::Id16 = 16 B (std::array)

// Každý Status kontrolovat: chybu ukázat uživateli (a zapsat do logu aplikace), nic nezahodit.
static bool check(const Status& status, const char* what) {
    if (!status.ok()) warn_user(std::string(what) + ": " + status.message);
    return status.ok();
}

// 1) Události (smyčka událostí; volá se opakovaně z vlákna aplikace)
void on_events(device::Device& me) {
    for (const device::Event& event : me.waitEvents(1000)) {
        if (const auto* requested = std::get_if<device::DeviceAddRequested>(&event)) {
            if (!requested->commitment) {                    // žádost verze 1 (jen bez require_pairing_commitment): porovnat dlouhý pairing_code
                if (user_confirms_code(secure::fingerprintDisplay(requested->pairing_code)))
                    check(me.approveDeviceAdd(requested->pairing_id), "approve");
                else
                    check(me.rejectDeviceAdd(requested->pairing_id), "reject");
                continue;
            }
            waiting.insert(requested->pairing_id);           // verze 2: NIC neotevírat, čekat na sken QR nebo tlačítko
            show_request(requested->pairing_id);             // UI: „Naskenujte QR“ + tlačítko „Porovnat kódem“
        } else if (const auto* sas = std::get_if<device::PairingSasReady>(&event); sas && sas->approver) {
            const bool verified = qr_ok.erase(sas->pairing_id) > 0;   // QR ověřené pro TUTO žádost
            show_sas(secure::pairingSasDisplay(sas->pairing_sas));
            // PRAVIDLO: schválit jen po ověřeném QR této žádosti, nebo po potvrzení SAS uživatelem
            // (bez QR knihovna schválení bez confirmPairingSas odmítne)
            if (verified) {
                check(me.approveDeviceAdd(sas->pairing_id), "approve");
            } else if (user_says_codes_match()) {
                if (check(me.confirmPairingSas(sas->pairing_id), "confirm")) check(me.approveDeviceAdd(sas->pairing_id), "approve");
            } else {
                check(me.rejectDeviceAdd(sas->pairing_id), "reject");
            }
        } else if (const auto* bad = std::get_if<device::PairingCommitMismatch>(&event)) {
            waiting.erase(bad->pairing_id); qr_ok.erase(bad->pairing_id);
            warn_user("Možný podvrh: žádost byla zamítnuta");        // knihovna už poslala reject
        } else if (const auto* other = std::get_if<device::DeviceAddClaimedElsewhere>(&event)) {
            waiting.erase(other->pairing_id); hide_request(other->pairing_id);   // řeší jiné zařízení účtu
        } else if (const auto* resolved = std::get_if<device::DeviceAddResolved>(&event)) {
            waiting.erase(resolved->pairing_id); qr_ok.erase(resolved->pairing_id);   // outcome: approved | rejected | expired
        } else if (const auto* failed = std::get_if<device::OperationFailed>(&event)) {
            // "device_add_challenge": already_resolved | expired | peer_offline | not_allowed | unavailable
            if (failed->operation == "device_add_challenge") warn_user(failed->error);
        }
    }
}

// 2) Sken QR (volá kamera, kdykoli přečte text; QR přijde až PO device_add_requested)
void on_scan(device::Device& me, const std::string& text) {
    for (auto it = waiting.begin(); it != waiting.end(); ++it) {
        const control::Id16 id = *it;
        Status qr = me.verifyPairingQr(id, trim(text));  // jen okrajové bílé znaky
        if (qr.code == ErrorCode::InvalidArgument) continue;       // QR jiné žádosti (nebo žádost skončila: není v pendingRequests()) -> zkusit další
        waiting.erase(it);
        if (qr.code == ErrorCode::VerificationFailed) { check(me.rejectDeviceAdd(id), "reject"); return; }   // podvrh: zamítá aplikace
        if (!qr.ok()) { waiting.insert(id); return; }    // Format / Unsupported / Io: skenovat znovu
        qr_ok.insert(id);
        check(me.claimDeviceAdd(id), "claim");           // -> PairingSasReady (approver)
        return;
    }
}

// 3) Záloha bez kamery: tlačítko „Porovnat kódem“
void on_compare_button(device::Device& me, const control::Id16& id) {
    if (waiting.erase(id)) check(me.claimDeviceAdd(id), "claim");   // pak uživatel porovná 6 číslic s B
}
```

Po restartu A obnoví seznam čekajících žádostí z `pendingRequests()` (pole `commitment`). Žádost,
kterou A otevřel (`claimDeviceAdd`) před restartem, z ní nepozná – stav otevření je jen v paměti.
Aplikace si proto ukládá `pairing_id` otevřených žádostí sama a po restartu je zamítne
(`rejectDeviceAdd`); ostatní žádosti nabídne znovu ke skenu.

Hlavičky a typy C++: `<ithaca/ap/device/device.h>` (vkládá `control/messages.h`, `core/result.h`),
pro `std::string secure::pairingSasDisplay(std::string_view sas)` (`"042917"` → `"042 917"`; jiný
vstup než 6 číslic vrátí beze změny) navíc `<ithaca/ap/secure/pairing.h>` a pro
`secure::fingerprintDisplay(const secure::Fingerprint&) -> std::string` `<ithaca/ap/secure/fingerprint.h>`. `Device::open` vrací
`Result<std::unique_ptr<Device>>` (`opened.ok()`; `opened.value()` je `std::unique_ptr<Device>&`,
tedy `device::Device& me = *opened.value();`; při chybě `opened.error()` → `const Error&` s `code` a
`message`); metody `Status` (= `ithaca::Error`: `ok()`, `code` = `ErrorCode`, `message`);
`waitEvents(timeout_ms)` → `std::vector<device::Event>`; `pendingRequests()` → `std::vector<device::PendingRequest>`.
Události jsou struktury ve `std::variant` `device::Event`: `PairingCodeReady{pairing_code
(`secure::Fingerprint`, 32 B), pairing_qr, pairing_sas (std::string)}`, `PairingSasReady{pairing_id (16 B),
pairing_sas (std::string, 6 číslic), approver (bool)}`, `DeviceAddRequested{pairing_id, device_name,
…, pairing_code, commitment, pairing_sas}`, `PairingCommitMismatch{pairing_id, new_device_id}`,
`DeviceAddClaimedElsewhere{pairing_id, claimed_by_device_id}`, `DeviceAddEnded{reason}`,
`OperationFailed{operation, error, retry_after}` (texty, sekundy). Úplná tabulka událostí s typy C++:
[`../api/ap_device.md`](../api/ap_device.md#události-waitevents).

Chyby metod (C++ `ErrorCode` / Python výjimka):

| Metoda | Chyba hned | Kdy |
|---|---|---|
| `claimDeviceAdd` / `claim_device_add` | `InvalidArgument` / `InvalidArgumentError` | neznámé `pairing_id`, žádost bez závazku, už otevřená, otevřená jinde, rozhodnutá |
| | `Unsupported` / `ApError` (`name == "Unsupported"`) | relay nevyjednal verzi 2 |
| | `Io` / `ApError` (`name == "Io"`) | spojení s relay není otevřené |
| `verifyPairingQr` / `verify_pairing_qr` | `VerificationFailed` / `VerificationFailedError` | podvrh – zamítnout |
| | `InvalidArgument` / `InvalidArgumentError` | QR jiné žádosti, neznámé `pairing_id`, žádost bez závazku |
| | `Format` / `FormatError`; `Unsupported` / `ApError` | není to QR párování; jiná verze QR |
| `approveDeviceAdd` / `approve_device_add` | `InvalidArgument` / `InvalidArgumentError` | žádost se závazkem před `pairing_sas_ready`, bez ověřeného QR a bez `confirmPairingSas`, po neshodě QR, otevřená jinde, už rozhodnutá, zamítnutá knihovnou |
| `confirmPairingSas` / `confirm_pairing_sas` | `InvalidArgument` / `InvalidArgumentError` | neznámé `pairing_id`, žádost bez závazku, před `pairing_sas_ready`, po neshodě QR, už rozhodnutá, po výpadku spojení (stav otevření zanikl) |
| `rejectDeviceAdd` / `reject_device_add` | `InvalidArgument` | neznámá nebo už rozhodnutá žádost |
| `confirmPairingCode` / `confirm_pairing_code` | `InvalidArgument` | žádná žádost; v2 před `pairing_sas_ready` |
| všechny | `Io` | spojení s relay není otevřené (u `approveDeviceAdd` a `confirmPairingSas` viz „opakování schválení“ v kap. 3) |

Pozor na pořadí argumentů v Pythonu: `Device.verify_pairing_qr(pairing_id, qr_text)` (fasáda zná
klíče žádosti sama) × `core.verify_pairing_qr(qr_text, pairing_id, signing_key, key_agreement_key,
user_public_key, commit)` (čistá funkce, vše se předává).

**Totéž v Pythonu:**

```python
from ithaca import ap

# Nové zařízení B
with ap.Device("/cesta/k/profilu", protocol_versions=[1, 2]) as novy:
    novy.set_setting("relay", "relay.example.org")
    novy.connect()
    novy.wait_connected(20000)
    novy.request_device_add("jana@example.org")
    done = False
    while not done:
        for event in novy.wait_events(timeout_ms=1000):
            if event.event == "device_add_started":
                novy.confirm_device_add(input("TOTP: ").strip())
            elif event.event == "pairing_code_ready":
                if event.pairing_qr:                       # verze 2: čekat na pairing_sas_ready
                    show_qr(event.pairing_qr)              # text "AP-PAIR:1:..." -> obrázek QR
                else:                                      # relay umí jen verzi 1: potvrdit hned
                    print(event.pairing_code_display)
                    if input("Souhlasí kód? [a/n] ") == "a":
                        novy.confirm_pairing_code()
                    else:
                        novy.discard_device_add()
            elif event.event == "operation_failed" and event.error == "bad_code":
                novy.confirm_device_add(input("Špatný kód, TOTP znovu: ").strip())
            elif event.event == "pairing_sas_ready":       # approver == False na B
                print("Kód:", event.pairing_sas[:3], event.pairing_sas[3:])   # str, 6 číslic
                if input("Souhlasí kód na obou zařízeních? [a/n] ") == "a":
                    novy.confirm_pairing_code()
                else:
                    novy.discard_device_add()
            elif event.event in ("device_add_completed", "device_add_ended"):
                done = True

# Schvalující počítač A (pocitac = ap.Device(..., protocol_versions=[1, 2]))
cekajici, qr_ok = set(), set()                        # pairing_id čekající na sken / s ověřeným QR

def na_sken(text):                                    # volá kamera; QR přijde až PO device_add_requested
    for pid in list(cekajici):
        try:
            pocitac.verify_pairing_qr(pid, text.strip())   # při shodě vrátí None
        except ap.InvalidArgumentError:
            continue                                   # QR jiné žádosti: zkusit další
        except ap.VerificationFailedError:
            cekajici.discard(pid)
            pocitac.reject_device_add(pid)             # klíče nesedí - podvrh
            return
        except ap.ApError as err:                      # Format = není QR, Unsupported = jiná verze, Io = bez spojení
            print("QR nejde ověřit:", err.name)
            return                                     # skenovat znovu
        cekajici.discard(pid)
        qr_ok.add(pid)
        pocitac.claim_device_add(pid)                  # -> pairing_sas_ready (approver)
        return

def na_tlacitko(pid):                                 # záloha bez kamery: „Porovnat kódem“
    if pid in cekajici:
        cekajici.discard(pid)
        pocitac.claim_device_add(pid)

for event in pocitac.wait_events(timeout_ms=1000):
    if event.event == "device_add_requested" and not event.commitment:   # žádost verze 1
        print(event.pairing_code_display)
        if input("Souhlasí kód? [a/n] ") == "a":
            pocitac.approve_device_add(event.pairing_id)
        else:
            pocitac.reject_device_add(event.pairing_id)
    elif event.event == "device_add_requested":           # verze 2: nic neotevírat, čekat na sken / tlačítko
        cekajici.add(event.pairing_id)
    elif event.event == "pairing_sas_ready" and event.approver:
        overeno = event.pairing_id in qr_ok
        qr_ok.discard(event.pairing_id)
        print("Kód:", event.pairing_sas)
        # PRAVIDLO: schválit jen po ověřeném QR této žádosti, nebo po potvrzení SAS uživatelem
        if overeno:
            pocitac.approve_device_add(event.pairing_id)
        elif input("Souhlasí kód s novým zařízením? [a/n] ") == "a":
            pocitac.confirm_pairing_sas(event.pairing_id)   # bez toho knihovna schválení odmítne
            pocitac.approve_device_add(event.pairing_id)
        else:
            pocitac.reject_device_add(event.pairing_id)
    elif event.event == "pairing_commit_mismatch":
        cekajici.discard(event.pairing_id); qr_ok.discard(event.pairing_id)
        print("Možný podvrh, žádost zamítnuta:", event.new_device_id.hex())
    elif event.event in ("device_add_claimed_elsewhere", "device_add_resolved"):
        cekajici.discard(event.pairing_id); qr_ok.discard(event.pairing_id)   # resolved: outcome approved|rejected|expired
    elif event.event == "operation_failed" and event.operation == "device_add_challenge":
        print("Žádost nejde otevřít:", event.error)        # already_resolved | expired | peer_offline | not_allowed | unavailable
    elif event.event == "operation_failed" and event.operation in ("device_add_approve", "device_add_reject"):
        print("Rozhodnutí relay nepřijal:", event.error)   # already_resolved | expired | stale_list (viz níže)
```

V Pythonu jsou události `Record` (slovník čitelný i atributy), `pairing_id` a další id jsou `bytes`,
`pairing_sas` je `str` (6 číslic; zobrazení `sas[:3] + " " + sas[3:]`), `pairing_code_display`
je dlouhý kód verze 1 rozdělený do skupin.

`pending_requests()` (`pendingRequests()`) nese u každé žádosti `commitment` a po
`pairing_sas_ready` i `pairing_sas`. `status()` nového zařízení nese `pairing_qr`, `pairing_sas`
a `protocol_version`.

### 5.2 Události

| Událost | Kdo ji dostane | Pole | Co s ní |
|---|---|---|---|
| `pairing_code_ready` (`PairingCodeReady`) | B | `pairing_code`, `pairing_qr` (verze 2, jinak prázdné), `pairing_sas` (zde vždy prázdné) | ukázat QR |
| `device_add_requested` (`DeviceAddRequested`) | A | dosavadní pole + `commitment` (bool), `pairing_sas` (prázdné) | QR / `claimDeviceAdd` |
| `pairing_sas_ready` (`PairingSasReady`) | A i B | `pairing_id`, `pairing_sas` (6 číslic), `approver` (true = A) | ukázat kód; A pak smí schválit, B potvrdit |
| `pairing_commit_mismatch` (`PairingCommitMismatch`) | A | `pairing_id`, `new_device_id` | varovat; žádost je už zamítnutá |
| `device_add_claimed_elsewhere` (`DeviceAddClaimedElsewhere`; ze zprávy relay `device_add_claimed`) | ostatní počítače | `pairing_id`, `claimed_by_device_id` | žádost skrýt |
| `operation_failed` | A | `operation = "device_add_challenge"`, `error` (`already_resolved` = otevřelo jiné zařízení, `expired`) | |
| `device_add_ended` | B | `reason` = `commitment_lost` (výpadek spojení před koncem: hned při konci spojení, po restartu po `hello`) | začít znovu |

Zprávy `device_add_challenged` a `device_add_revealed` zpracuje knihovna sama (B odhalí
`nonce_b`, A ověří závazek) – aplikace je jako události nedostává, vidí až `pairing_sas_ready`.
Jména zpráv na drátě (`device_add_claimed`) a jména událostí pro aplikaci
(`device_add_claimed_elsewhere`) se liší záměrně: událost říká, co to znamená pro toto zařízení.
`outcome` v `device_add_resolved`: `approved` · `rejected` · `expired`. Otevření (`claimDeviceAdd`)
platnost žádosti nemění. Chyby ostatních metod přidání (`requestDeviceAdd`, `confirmDeviceAdd`,
`discardDeviceAdd`) se verzí 2 nemění – viz [`../api/ap_device.md`](../api/ap_device.md).

### 5.3 Nižší vrstvy

- **`ithaca::ap::secure` (`<ithaca/ap/secure/pairing.h>`)** – čisté funkce bez I/O:
  `pairingCommit`, `verifyPairingCommit`, `pairingSasDigest`, `pairingSas`, `pairingSasDisplay`,
  `validPairingSas`, `pairingQrTag`, `pairingQrText`, `pairingQrTextFromTag`, `parsePairingQr`,
  `verifyPairingQr`. Vlákno: libovolné, souběžně. Chyby viz kap. 4 a [`../api/ap_secure.md`](../api/ap_secure.md).
- **`ControlClient`** (automat bez I/O): `claimDeviceAdd(pairing_id, now_ms)`,
  `verifyPairingQr(pairing_id, qr, now_ms)`, `confirmPairingSas(pairing_id, now_ms)`, `protocolVersion()`,
  volba `Config::require_pairing_commitment`; nové události viz 5.2
  (`device_add_code_ready` nese `pairing_qr`). Náhodu (`nonce_a`, `nonce_b`) bere z
  `Config::random` (32 B na nonce).
- **`ControlServer`** (relay): příkazy `DeviceAddChallengeCmd` (relay sváže žádost s prvním
  zařízením, které ji otevřelo; další dostane `already_resolved`), `DeviceAddRevealCmd` (automat
  sám ověří `nonce_b` proti závazku, pokud žádost vznikla na tomto spojení), `StartDeviceAdd::commit`.
  Notifikace `DeviceAddChallenged`, `DeviceAddRevealed`, `DeviceAddClaimed` posílá relay přes `notify`.
- **`Connection`** (`ap_connection`): stejné metody bez `now_ms`.
- **C API:** `ap_pairing_commit`, `ap_pairing_verify_commit`, `ap_pairing_sas`, `ap_pairing_qr_text`,
  `ap_pairing_qr_parse`, `ap_pairing_qr_verify`; `ap_{client,connection,device}_claim_device_add`,
  `ap_{client,connection,device}_verify_pairing_qr`. Viz [`../api/ap_c.md`](../api/ap_c.md).
- **Python `ithaca.ap.core`:** `pairing_commit`, `verify_pairing_commit`, `pairing_sas`,
  `pairing_qr_text`, `parse_pairing_qr` (→ `Record(version, pairing_id, tag)`), `verify_pairing_qr`;
  `ControlClient.claim_device_add`, `.verify_pairing_qr`; `Connection` totéž.

```python
import ithaca.ap.core as core
qr = core.pairing_qr_text(pairing_id, signing_key, key_agreement_key, user_public_key, commit)
core.verify_pairing_qr(qr, pairing_id, signing_key, key_agreement_key, user_public_key, commit)  # nebo výjimka
sas = core.pairing_sas(pairing_id, signing_key, key_agreement_key, user_public_key, nonce_a, nonce_b)
```

<!-- doc-check
#include <ithaca/ap/secure/pairing.h>
using namespace ithaca;
using namespace ithaca::ap;
ithaca::crypto::P256PublicKey signing_key, key_agreement_key, user_public_key; secure::PairingId pairing_id; secure::PairingCommit commit;
-->
```cpp
Result<std::string> qr = secure::pairingQrText(pairing_id, signing_key, key_agreement_key, user_public_key, commit);
Status checked = secure::verifyPairingQr(qr.value(), pairing_id, signing_key, key_agreement_key, user_public_key, commit);
```

### 5.4 Vlákna

Stejně jako zbytek vrstvy: funkce `secure::pairing*` libovolné vlákno; `ControlClient` jedno
vlákno zároveň (volající ho zamyká); `Device` a `Connection` libovolné vlákno, události čte
`waitEvents`. Nic neblokuje kromě čekání na události.

## 6. Log a audit

Knihovna zapisuje pevně pojmenované události ([`../protocols/ap-log-events.md`](../protocols/ap-log-events.md)):

- zařízení (INFO, není-li řečeno jinak): `pairing_challenge_sent`, `pairing_challenge_received`, `pairing_sas_ready`,
  `pairing_commit_mismatch` (**ERROR**), `device_add_discarded` (ERROR, `reason` = `commitment_lost`, …),
  `pairing_qr_checked` (`outcome` = `match` · `mismatch` ·
  `other_request` · `malformed` · `unsupported`), `device_add_claimed_received`;
- nové zařízení B (WARNING): `device_add_reply_ignored` (`reason` = `other_pairing` · `wrong_step` ·
  `stale_request`) – odpověď relay na `device_add_confirm`, která už nepatří probíhajícímu přidání (přišla
  po `discardDeviceAdd`, nebo nese jiné `pairing_id`), se zahodí: neohlásí `pairing_code_ready` ani
  `operation_failed` a krok přidání nezmění. Totéž platí pro odpověď (i chybu) na starší
  `device_add_request`, kterou `discardDeviceAdd` zahodil a nahradila ji nová žádost (`stale_request`):
  neohlásí `device_add_started`, kód z telefonu tak jde vždy k poslední žádosti;
- relay (audit): `device_add` s krokem `challenge` a `reveal`;
- verze 4 (INFO, `ap.service`): `device_add_account_sent` (A poslalo účet pro B),
  `device_add_key_signed` (B podepsalo dohodovací klíč pro účet), `device_add_signature_received`
  (A ověřilo podpis B); dále (ERROR, jako výše) `device_add_discarded` s `reason` =
  `account_invalid` · `account_mismatch` · `signed_failed` (aplikace dostane `device_add_ended` se
  stejným důvodem); `device_add_rejected` s `key_agreement_signature_invalid` a k němu `device_add_signature_forged`
  (podezření na podvrh relay); audit relay
  `device_add` s kroky `account` a `signed`. `sealed`, `user_sig` ani `realm`/`user_id` z obsahu
  `sealed` se nelogují.

Audit relay verze 4 (`ControlServer`, událost `device_add`, pole kroku a výsledku):

| Krok | Výsledek | Kdy |
|---|---|---|
| `account` | `expired` · `already_resolved` · `not_allowed` | kontrola žádosti v `ControlServer` (jako u `approve`): žádost neexistuje nebo vypršela, už je rozhodnutá, nebo posílající zařízení není počítač v seznamu účtu, nebo žádost se závazkem otevřelo jiné zařízení |
| `account` | `not_allowed` | kontrola `ControlServer`: posílá zařízení, které žádost neotevřelo nebo nedostalo reveal, nebo účet už jednou dostal výsledek `ok` (první `ok` další pokusy ukončí) |
| `account` | `ok` · `expired` · `not_allowed` · `peer_offline` · `unavailable` | výsledek příkazu `DeviceAddAccountCmd` od relay (B offline = `peer_offline`); po jiném výsledku než `ok` smí A účet poslat znovu (`approveDeviceAdd()`), po `expired` je žádost pryč |
| `signed` | `expired` | na tomto spojení B neběží žádost s tímto `pairing_id` |
| `signed` | `not_allowed` | špatný krok (bez reveal nebo bez doručeného účtu), druhý pokus |
| `signed` | `invalid` | podpis ap-ka/2 neplatí pro `realm` spojení a `user_id` z `device_add_confirm` |
| `signed` | `ok` · `expired` · `not_allowed` · `peer_offline` · `unavailable` | výsledek příkazu `DeviceAddSignedCmd` od relay |

Bez auditu jen odpoví `not_allowed`: `device_add_account` na neregistrovaném spojení a `device_add_signed` na registrovaném spojení (zprávu poslala nesprávná strana).

Odpověď relay na `device_add_signed` jiná než výsledek `ok` (`invalid`, `expired`, `not_allowed`,
`peer_offline`, `unavailable`) znamená pro B konec přidání: B zapíše `device_add_failed` s krokem
`signed` a kódem chyby a přidání zahodí jako `device_add_discarded` / `device_add_ended` s důvodem
`signed_failed`. Podpis se posílá jen jednou, proto ani `peer_offline` nebo `unavailable` nevede
k opakování (relay by druhý pokus odmítl `not_allowed`). Odmítnutí `device_add_account` zapíše A
jako `device_add_failed` s krokem `account`; `approveDeviceAdd()` jde pak zavolat znovu.

**Nikdy se neloguje:** `pairing_sas`, `nonce_a`, `nonce_b`, `commit`, text QR, TOTP kód.
Neshoda závazku je `pairing_commit_mismatch` (ERROR), neshoda QR `pairing_qr_checked` s
`outcome == "mismatch"` – v logu je to stopa možného útoku, stejně jako `device_add_rejected`
s důvodem `pending_conflict` / `commitment_missing`, `device_add_pending_ignored` a
`device_add_claimed_ignored`. Odmítnutí rozhodnutí od relay (`already_resolved`, `expired`) zapisuje
knihovna událostí `device_add_approve_failed` (WARNING, pole `error_code`); chybu
`device_add_challenge` a `device_add_reveal` událostí `device_add_failed` s krokem `challenge` /
`reveal`. Potvrzení shody kódu je `pairing_sas_confirmed` (kód se nezapisuje).

## 7. Rozbor hrozeb

Model: relay je **nedůvěryhodný** (může číst, měnit, zahazovat a podvrhovat zprávy řídicího
spojení). Uživatel drží obě zařízení v ruce a vidí obě obrazovky. Útočník nezná TOTP účtu
(bez něj se žádost k A vůbec nedostane) – kromě relay.

| Hrozba | Obrana | Zbytkové riziko |
|---|---|---|
| Relay podstrčí A své klíče místo klíčů B (MITM) | QR: tag váže klíče B, `pairing_id`, `user_public_key` a závazek; A tag přepočítá z toho, co dostal od relay → `VerificationFailed`. SAS: digest obsahuje klíče B; útočník musí svůj klíč zvolit **před** `nonce_a` (závazek), takže SAS na A a B se shodne s pravděpodobností 10⁻⁶. | Uživatel, který QR neskenuje a SAS nečte („klikne ano“). |
| Hledání shody krátkého kódu (grinding) | Závazek: B (i podvržené B) je vázané na `nonce_b` dřív, než zná `nonce_a`; A losuje `nonce_a` až po přijetí závazku. Jeden pokus = jedna žádost (5 min, meze relay na žádosti a TOTP). | 1 : 1 000 000 na pokus. |
| Relay odhalí jiné `nonce_b` (podvrh po zjištění `nonce_a`) | A ověří `nonce_b` proti závazku → `PairingCommitMismatch`, automatické zamítnutí, varovná událost. | – |
| Relay pošle B víc `nonce_a` a zkouší, které dá vhodný SAS | B přijme `device_add_challenged` **jen jednou** a odhalí `nonce_b` jen jednou. | – |
| Dvě zařízení účtu otevřou žádost současně | Relay sváže žádost s prvním (`device_add_challenge`), ostatním pošle `device_add_claimed`; A schválí jen žádost, kterou sám otevřel. | Poctivý relay je nutný jen pro pohodlí, ne pro bezpečnost (schválení stejně podepisuje A). |
| Relay podstrčí B cizí účet (jiný `user_public_key`) | Tag QR i SAS obsahují `user_public_key`, jak ho vidí B; A má jiný → neshoda. | Na čistě QR cestě je ochrana B nepřímá: B má potvrdit až když A ukáže úspěch. Doporučení UI: ukázat SAS i na QR cestě a po dokončení porovnat kód bezpečnosti účtu (`safety_code`). |
| Downgrade na verzi 1 (relay „neumí“ verzi 2, vnutí verzi mimo nabídku, nebo odstraní `commit` z pending) | Klient přijme jen verzi z vlastní nabídky; na spojení verze 2 je `commit` povinný (pending bez něj = `version_incompatible`, zamítnutí). Volba `require_pairing_commitment` zakáže žádost bez závazku i na spojení verze 1 – týká se **každé** žádosti, ne jen relay bez verze 2. Verze 1 bez volby dál chrání dlouhým párovacím kódem. | Účet se zařízením verze 1 a bez `require_pairing_commitment`: relay smí A předložit „zařízení verze 1“, pokud A vyjednalo jen verzi 1; neopatrný uživatel kód nečte celý. |
| Relay pošle pending znovu (vynulovat neshodu QR, získat nový `nonce_a`, vyměnit klíče po ověření QR) | Známé `pairing_id` se nepřepíše: stejné klíče = ignorovat, jiné = zamítnutí a `PairingCommitMismatch`; ukončené `pairing_id` se ignoruje; `nonce_a` je pro `pairing_id` jen jedno. | – |
| Relay opakovaně vrací chybu na `device_add_challenge` (další pokusy o SAS) | Opakovaný `claimDeviceAdd` posílá totéž `nonce_a`. | – |
| Únik obsahu QR (foto, kamera v místnosti) | QR neobsahuje tajemství; tag platí jen pro tyto klíče a toto `pairing_id`. | – |
| Ztráta spojení uprostřed | `nonce_b` není na disku; B žádost zahodí (`commitment_lost`) a začne znovu. Starý závazek nejde dokončit. | Uživatel musí párovat znovu. |
| Útok na B bez potvrzení | B nic nepřijme bez `confirmPairingCode()` a bez kontrol seznamu (registry kap. 6). | – |

## 8. Co musí udělat relay

- Uložit `commit` z `device_add_request` u žádosti a poslat ho v `device_add_pending` **jen**
  spojením verze 2; zařízením verze 1 žádost se závazkem **neposílat** (nemohou ji bezpečně schválit).
- `device_add_challenge`: atomicky svázat žádost s prvním zařízením (např. Redis `SET NX`);
  další → `already_resolved`. Poslat B `device_add_challenged`, ostatním počítačům účtu
  `device_add_claimed`.
- `device_add_reveal`: ověřit `nonce_b` proti uloženému `commit` (nesedí → `invalid`) a přeposlat
  ho vázanému zařízení jako `device_add_revealed`. A ověřuje znovu sám; kontrola na relay je
  první vrstva (kap. 3, „Co uvidí B při podvrhu“).
- `device_add_approve` u žádosti se závazkem přijmout jen od vázaného zařízení a jen po reveal.
- `device_add_confirm` žádosti se závazkem: není-li online žádný počítač účtu s verzí 2 →
  `peer_offline` (B to hned ukáže; žádosti verze 1 se to netýká). U žádosti verze 4 platí totéž
  pro počítače s verzí 4: `device_add_pending` bez podpisu dohodového klíče dostanou jen spojení verze 4.
- Skončí-li spojení B, které žádost se závazkem založilo, žádost ukončit jako `expired`
  (`device_add_resolved` ostatním počítačům); `device_add_approve` přišlé potom odmítnout
  `expired` (zabrání zařízení v seznamu bez klíče).
- Audit `device_add` s kroky `challenge` a `reveal`; `protocol_versions` nabízet `[1, 2]`.
- **Verze 4** (kap. 3a): nabízet `[1, 2, 3, 4]`. `device_add_request` bez podpisu, uložený
  podpis u žádosti je prázdný. `device_add_account` (jen od vázaného A, B offline = `peer_offline`)
  přeposlat B jako `device_add_account_delivered`; `device_add_signed` (podpis už ověřilo
  `ControlServer`) uložit u žádosti a poslat vázanému A jako `device_add_signature`. Při nasazení
  smazat nebo zneplatnit uložené seznamy, žádosti a pozvánky s ap-ka/1 (nejde je převést).
- Audit `device_add` s kroky `account` a `signed` (výsledky v kap. 6).
- **Trvalé `user_id` (požadavek na relay):** `user_id` se nikdy nepřidělí znovu – ani po smazání účtu, uvolnění slotu
  nebo nedokončené registraci. Vydané `user_id` si relay pamatuje (náhrobek) a nově vylosované
  kontroluje proti živým účtům i náhrobkům; reset účtu `user_id` zachová. Důvod: podpis ap-ka/2
  platí pro (`realm`, `user_id`) i po smazání účtu; kdyby `user_id` dostal jiný účet, šlo by staré
  zařízení zařadit do jeho seznamu.

Knihovna (`ControlServer`) to na jednom spojení hlídá sama – viz [`../api/ap_control.md`](../api/ap_control.md).

## 9. Testy

- `tests/ap/secure/test_pairing.cpp` – zlatý vektor, přísné čtení QR, okrajové případy.
- `tests/ap/control/test_messages_v2.cpp` – kodek zpráv, příklady z `messages.json` (`version_2`).
- `tests/ap/control/test_flows_v2.cpp` – celý tok, neshoda závazku, neshoda QR, jediné otevření,
  protějšek verze 1; obrana proti relay (revize gate 0): druhé pending (stejné / jiné klíče /
  ukončená žádost), stejné `nonce_a` po chybě challenge, pending bez závazku a
  `require_pairing_commitment`, schválení až po `confirmPairingSas`, `reveal_failed`, nulování
  `nonce_b`, `device_add_claimed` k vlastnímu otevření.
- `tests/ap/control/test_client.cpp` – verze z `hello` mimo nabídku klienta.
- `python/tests/ap_api/test_pairing_mailbox.py` – shoda C++ = Python (QR vytvořené v C++ ověřené
  nezávislou implementací v Pythonu a naopak, SAS na náhodných vstupech) a tok přes Python;
  opakování `confirm_pairing_sas` a `approve_device_add` po `unavailable` a zánik potvrzení po
  výpadku spojení.
- `python/tests/ap_api/test_device.py` – `peer_offline` u `confirm_device_add`: fasáda drží
  `pending == "device_add_waiting_code"` a potvrzení jde zopakovat.
