# ap – katalog zpráv (verze 1 až 4)

Zprávy mezi zařízením a `ap-relay` pro kroky 0 → V3.
Návrh: [`../ap/design.md`](../ap/design.md) (vrstva A).

**Závazné schéma je [`ap-messages.cddl`](ap-messages.cddl)** (CDDL, RFC 8610) – přesné typy,
délky a výčty; tento soubor je přehled a pravidla, která schéma nevyjádří. Příklad každé zprávy
v CBOR: `tests/fixtures/ap/messages.json`; celé toky (zprávy v pořadí a log obou stran):
`tests/fixtures/ap/control-flows.json`.

- Řídicí zprávy jsou **deterministické CBOR** (RFC 8949, §4.2.1), posílané uvnitř **obalu relay**
  ([`ap-protocol.md`](ap-protocol.md), kap. 4 a 6) po řídicím spojení (WebSocket přes TLS 443).
  Jedna zpráva = jeden rámec obalu, **nejvýš 65 519 B**.
- **Přísné dekódování:** neznámý nebo opakovaný klíč, nekanonický tvar nebo hodnota mimo schéma
  = `invalid`.
- **Názvy polí vždy celými slovy** (A1 bod 5). Klíče map jsou texty.
- Časy jsou sekundy od epochy (UTC), pole končí `_at`. Klíče, podpisy, id a tokeny jsou bajty.
- Veřejné API (kap. 2) je **JSON přes HTTPS**, bez obalu relay.
- **Časy a meze:** `session_token` platí 30 s; spárování nohou nejvýš 30 s; `ping` každých 25 s,
  bez odpovědi 60 s → spojení je mrtvé (relay drží umístění řídicího spojení v Redisu s TTL 90 s,
  obnovuje ho každý `ping`).

## 0. Typy polí

| Pole | Typ na drátě | Poznámka |
|---|---|---|
| `device_id`, `target_device_id`, `from_device_id`, … | bajty, 32 | otisk podpisového klíče (`ap-device/1`) |
| `signing_key`, `key_agreement_key`, `user_public_key` | bajty, 65 | P-256, nekomprimovaný bod |
| `key_agreement_signature` | bajty, 64 | `r ‖ s` |
| `user_id` | text | `u_` + 32 hex znaků malými písmeny (přiděluje relay) |
| `realm` | text | `[a-z][a-z0-9-]{0,31}` |
| `email` | text, nejvýš 254 znaků | jen ASCII **malými písmeny** (převádí odesílatel); část před `@` nejvýš 64 znaků |
| `device_name` | text, 1–64 B UTF-8 | NFC, bez řídicích znaků |
| `device_class` | `computer` · `phone` | |
| `role` | `client` · `server` · `both` | |
| `application` | text | `[a-z][a-z0-9]{0,31}` (`shell`, `chat`, `notes`, `remoteadmin`) |
| `request_id` | číslo 0 … 2³²−1 | odesílatel čísluje od 1, na spojení se neopakuje |
| `protocol_versions` | pole 1–8 čísel, vzestupně | verze řídicích zpráv, které zařízení umí (výchozí `[1]`; `[1, 2]` zapne kap. 9) |
| `registration_id`, `pairing_id`, `session_id` | bajty, 16 | náhodné (128 bitů), přiděluje relay |
| `registration_code` | text, 4 číslice | kód k porovnání se stránkou z e-mailu |
| `totp_code` | text, 6 číslic | |
| `session_token` | bajty, 32 | náhodný (256 bitů), jednorázový |
| `leg_node` | text `[a-z0-9]{1,16}` | uzel datové nohy (MVP `1`) |
| `client_address`, `address` | text | IPv4 tečkami nebo IPv6 podle RFC 5952 |
| `device_list` | pole `[list_bytes, signature]` | podepsaný seznam zařízení ([`ap-registry.md`](ap-registry.md)) |
| `wrapped_user_key` | bajty, 113 | obalený uživatelský klíč ([`ap-protocol.md`](ap-protocol.md), kap. 8) |

`registration_id` a `pairing_id` jsou jen jména operace: relay je přijme pouze od zařízení, které
operaci založilo (identitu zná z obalu relay), takže nejsou tajemstvím.

## 1. Obálka

| Druh | Tvar | Poznámka |
|---|---|---|
| požadavek | `{type, request_id, …pole}` | |
| odpověď – úspěch | `{reply_to, result: {…}}` | `reply_to` = `request_id` požadavku |
| odpověď – chyba | `{reply_to, error: {code, retry_after?}}` | `code` z kap. 8; `retry_after` (1 … 86 400 s) povinně a jen u `throttled` a `unavailable` |
| oznámení | `{type, …pole}` | bez `request_id`, neodpovídá se na ně |
| `ping` | `{type: "ping", request_id}` → `{reply_to, result: {}}` | keepalive v obou směrech |
| `bye` | `{type: "bye", reason}` | oznámení před zavřením spojení, v obou směrech; `reason` = `shutdown` · `replaced` (zařízení otevřelo nové řídicí spojení) · `revoked` (zařízení už k účtu nepatří) · `invalid` (chybná zpráva) · `expired` (neregistrované spojení přes 35 minut) |

- Požadavky posílá zařízení; relay posílá jako požadavek jen `ping`.
- Požadavek s neznámým `type` → chyba `unknown_type`. Chybné pole → `invalid`. Zpráva, kterou
  zařízení v daném stavu nesmí poslat (např. neregistrované zařízení `connect`, cokoli před
  `hello`) → `not_allowed`.
- Zpráva, kterou nejde dekódovat, je delší než mez, je odpovědí na neexistující požadavek nebo
  je neznámým oznámením → `bye` s `reason: "invalid"` a zavření spojení.
- Každý požadavek může skončit i chybou `invalid`, `not_allowed`, `throttled` nebo `unavailable`;
  tabulky níže uvádějí jen chyby navíc.

**Kdo co smí poslat** (jinak `not_allowed`; stav je `device_state` z posledního `hello`):

| Stav zařízení | Dovolené požadavky |
|---|---|
| před `hello` | jen `hello` (a `ping`) |
| `unregistered` | `hello`, `register`, `register_confirm`, `account_init`, `register_cancel`, `device_add_request`, `device_add_confirm`, `ping`; verze 2: `device_add_reveal`; verze 4: `device_add_signed` |
| `registered` | `hello`, `device_add_approve`, `device_add_reject`, `connect`, `invite_*`, `contact_remove`, `group_edges_sync`, `ping`; verze 2: `device_add_challenge`, `push_register`, `push_unregister`, `mailbox_put`, `mailbox_fetch`, `mailbox_ack`; verze 4: `device_add_account` |

- Registrované zařízení **nesmí** poslat `register` ani `device_add_request` (účet se resetuje
  jen ze zařízení bez účtu, R3).
- `hello` smí přijít na jednom spojení znovu (se stejným `realm`, jinak `invalid`): zařízení jím
  předá nový seznam a relay podle něj znovu určí `device_state`.
- Stav se během spojení mění jen dvěma způsoby: úspěšným `account_init` (zařízení je hned
  `registered`) a novým `hello`. Schválené přidání stav samo nemění – nové zařízení zůstává
  `unregistered` s `pending.state = approved`, dokud nepošle `hello` se seznamem, ve kterém je.

## 2. Veřejné API (HTTPS, JSON, bez přihlášení)

| Volání | Odpověď | Krok |
|---|---|---|
| `GET /ap/v1/compat?client_version=1.4.2` | `{compatible, relay_version, minimum_client_version, service_key}` | 2 |
| `GET /ap/v1/realms` | `[{name, slots_total, slots_free, locked}]` | 3 |

Verze jsou texty `hlavní.menší.oprava`. `service_key` = veřejný klíč relay pro obal relay (X25519,
32 B) v base64 s výplní (44 znaků); zařízení ho uloží do `ap.device.json`. Relay nic
nepodepisuje (žádný klíč pro tokeny). Limit podle IP → HTTP 429 s `Retry-After`.
Schéma: `compat_response`, `realms_response`.

## 3. Řídicí spojení (krok 4)

| Zpráva | Směr | Pole | Výsledek | Chyby |
|---|---|---|---|---|
| `hello` | zařízení → relay | `realm`, `protocol_versions`, `device_info`, `device_list?` | `{device_state, user_id?, protocol_version, pending?}` | `version_incompatible`, `realm_unknown` |

- Posílá se hned po ověřovacím rámci obalu relay; identitu zařízení relay zná z něj. Smí přijít
  znovu (kap. 1).
- `protocol_versions` / `protocol_version` = verze **řídicích zpráv** (tohoto katalogu); relay vybere
  nejvyšší společnou, jinak `version_incompatible`. Verze obalu se vyjednává zvlášť v obalu.
- `device_list` = podepsaný seznam, který zařízení drží (registrované zařízení vždy); relay na
  něj použije pravidla přijetí a převezme jen `accepted` (i po obnově Redisu ze zálohy).
- `device_info` = `{device_name, device_class, role, os_account, os_version, ap_version}`
  (`os_account` 1–128 B, `os_version` 1–64 B, `ap_version` text verze).
  `connect` na zařízení s rolí `client` → `not_allowed`, kromě aplikací `chat` a `direct` (zařízení samo přijme jen ty, které mu dovolí jeho aplikace)
  (ty smí na zařízení s libovolnou rolí).
- `device_state`: `unregistered` – smí jen registraci nebo přidání (kap. 4, 5); `registered` – vše.
  `user_id` je ve výsledku právě u `registered`.
- `pending` = rozpracovaná operace tohoto zařízení, kterou relay ještě drží – po výpadku
  spojení se podle ní naváže (oznámení se neopakují): `{kind, id, state, expires_at, …}`.

  | `kind` | `id` | `state` | Pole navíc |
  |---|---|---|---|
  | `registration` | `registration_id` | `waiting_email` · `waiting_code` | – |
  | `registration` | `registration_id` | `waiting_account_init` | `user_id` |
  | `device_add` | `pairing_id` | `waiting_code` · `rejected` | – |
  | `device_add` | `pairing_id` | `waiting_approval` | `user_public_key` |
  | `device_add` | `pairing_id` | `approved` | `user_public_key`, `device_list`, `wrapped_user_key?` (obsah `device_add_result`) |

## 4. Registrace (kroky 5–8)

| Zpráva | Směr | Pole | Výsledek | Chyby |
|---|---|---|---|---|
| `register` | zařízení → relay | `email`, `device_name`, `device_class`, `realm` | `{registration_id, registration_code, expires_at}` | `realm_full`, `realm_locked`, `realm_unknown` |
| `register_email_confirmed` | relay → zařízení (oznámení) | `registration_id`, `expires_at` | – | – |
| `register_expired` | relay → zařízení (oznámení) | `registration_id` | – | – |
| `register_confirm` | zařízení → relay | `registration_id`, `totp_code` | `{user_id}` | `bad_code`, `expired`, `realm_full`, `realm_locked` |
| `account_init` | zařízení → relay | `user_public_key`, `device_list` | `{}` | `expired` |
| `register_cancel` | zařízení → relay | `registration_id` | `{}` | – |

- `register`: `realm`, `device_name` a `device_class` musí být shodné s `hello`, jinak `invalid`.
  Odpověď je stejná, ať účet s e-mailem existuje, nebo ne (A7). U existujícího aktivního účtu je
  to **reset účtu** (R3): `register_confirm` nese kód ze stávajícího autentikátoru, `account_init`
  založí nový uživatelský klíč a seznam verze 1; starý registr relay smaže.
- `expires_at` u `register` = konec platnosti odkazu z e-mailu (30 minut).
- **Meze registrace:** podle adresy a podle e-mailu (A7); překročení = `throttled` s `retry_after`.
- **E-mail se nepodařilo odeslat:** `register` skončí chybou `unavailable` s `retry_after`
  (zařízení to zkusí znovu); relay zapíše auditní událost `email_failed`. Vlastní chybový kód
  pro to není – klient by s ním nenaložil jinak.
- `register_email_confirmed`: e-mail byl potvrzen na stránce `/reg`. Od teď běží 5 minut
  (`expires_at`) na kód z telefonu.
- `account_init`: `device_list` je seznam **verze 1** podepsaný klíčem `user_public_key`, s jediným
  zařízením = tímto (jeho `signing_key` z obalu relay), `user_id` z `register_confirm` a realmem
  z `hello`; jinak `invalid`. Jde opakovat, dokud běží 5 minut.

## 5. Přidání zařízení (P1–P4)

| Zpráva | Směr | Pole | Výsledek | Chyby |
|---|---|---|---|---|
| `device_add_request` | nové zařízení → relay | `email`, `device_name`, `device_class`, `key_agreement_key`, `key_agreement_signature` (jen verze 1–3) | `{pairing_id, expires_at}` | – |
| `device_add_confirm` | nové zařízení → relay | `pairing_id`, `totp_code` | `{user_public_key}` | `bad_code`, `expired`, `peer_offline` |
| `device_add_pending` | relay → počítače účtu (oznámení) | `pairing_id`, `device_name`, `device_class`, `signing_key`, `key_agreement_key`, `key_agreement_signature` (jen verze 1–3), `requested_at`, `expires_at`, `client_address`, `replaces_device_id?` | – | – |
| `device_add_approve` | počítač → relay | `pairing_id`, `device_list`, `wrapped_user_key?` | `{}` | `expired`, `already_resolved`, `stale_list` |
| `device_add_reject` | počítač → relay | `pairing_id` | `{}` | `expired`, `already_resolved` |
| `device_add_result` | relay → nové zařízení (oznámení) | `pairing_id`, `outcome`, `device_list?`, `wrapped_user_key?` | – | – |
| `device_add_resolved` | relay → ostatní počítače účtu (oznámení) | `pairing_id`, `outcome`, `resolved_by_device_id?` | – | – |

- **Od verze 4 se zařízení přidává jen ve verzi 4 (kap. 11)**; `device_add_request` po spojení
  nižší verze relay odmítne `version_incompatible`. Odstavce níže popisují verze 1–3 (podpis
  ap-ka/1 v žádosti); knihovna od `AP_API_VERSION` 10800 ap-ka/1 nikde nepřijme.
- `device_add_request`: `device_name` a `device_class` shodné s `hello`. Nové zařízení tu posílá
  svůj dohodový klíč a jeho podpis (`key_agreement_signature`, [`ap-protocol.md`](ap-protocol.md),
  kap. 3); relay podpis ověří klíčem `signing_key` z obalu relay (neplatný → `invalid`) a oba
  předá v `device_add_pending`. Odpověď je stejná, ať účet existuje, nebo ne. Neexistující účet se
  projeví až jako `bad_code` u `device_add_confirm`.
- **Párovací kód** (R2) = `SHA-256("ap-pair/1" ‖ 0x00 ‖ signing_key ‖ user_public_key)`. Nové
  zařízení ho počítá z `user_public_key` z `device_add_confirm`, počítač ze `signing_key`
  v `device_add_pending` a ze svého uživatelského klíče. Uživatel ho porovná jednou a potvrdí
  na obou.
- **Schvalující počítač před `device_add_approve`:** po potvrzení kódu ověří
  `key_agreement_signature` klíčem `signing_key`; `wrapped_user_key` obalí **jen** na tento dohodový
  klíč (A4); nahrazované zařízení určí sám ze svého seznamu ([registry](ap-registry.md), kap. 5).
- `wrapped_user_key` je povinný pro nové zařízení třídy `computer`; u `phone` chybí.
- `stale_list`: relay mezitím přijal jinou verzi seznamu; počítač podepíše novou nad seznamem
  z `device_list_update` a pošle `device_add_approve` znovu.
- `pairing_id` platí 5 minut a je jednorázové (R2). Podepsaný párovací token není – relay je
  nedůvěryhodný, jeho podpis by nic nepřidal.
- `peer_offline`: žádný počítač účtu nemá otevřené řídicí spojení.
- `replaces_device_id`: nápověda relay – v účtu už je zařízení se stejným `device_name`; přidání
  ho **nahradí** (MVP nemá odebrání, R3). Schvalující počítač shodu ověří sám.
- `device_add_pending` dostanou všechny počítače účtu online; `expires_at` = konec platnosti
  žádosti (počítač podle něj ukáže odpočet a žádost sám uklidí). Platí první rozhodnutí, ostatní
  dostanou `device_add_resolved`. `resolved_by_device_id` = počítač, který rozhodl; u výsledku
  `expired` nerozhodl nikdo a pole **chybí**.
- **Meze přidání:** kódy z telefonu se počítají na dvojici e-mail × zařízení (i když účet neexistuje), žádosti podle adresy.
  Mez **žádostí** jen podle e-mailu tu není; špatné kódy mají navíc měkkou mez na e-mail (viz design).
- `outcome` = `approved` · `rejected` · `expired`. Při `approved` nese `device_add_result` seznam
  a (počítači) zamčený uživatelský klíč; u ostatních výsledků žádné pole navíc. Nové zařízení je
  uloží jen po potvrzení párovacího kódu a po kontrolách v [registry](ap-registry.md), kap. 6.

## 6. (zrušeno)

Pravidlo „nová adresa → kód z telefonu“ a zpráva `address_verify` nejsou; adresa je jen údaj
v auditu a v `devices_status` (A7).

## 7. Spojení a stav účtu (V1, info blok)

| Zpráva | Směr | Pole | Výsledek | Chyby |
|---|---|---|---|---|
| `connect` | zařízení → relay | `target_device_id`, `application` | `{session_id, session_token, leg_node}` | `peer_offline` |
| `incoming_session` | relay → cílové zařízení (oznámení) | `session_id`, `from_device_id`, `application`, `session_token`, `leg_node` | – | – |
| `device_list_update` | relay → zařízení účtu (oznámení) | `device_list` | – | – |
| `devices_status` | relay → zařízení účtu (oznámení) | `devices: [{device_id, online, device_info, recent_addresses}]` | – | – |

- `connect` na **sebe** (`target_device_id` = vlastní `device_id`) → `not_allowed`. `connect` na
  zařízení, které není v seznamu účtu volajícího → `not_allowed` (pokud `application` není výslovně povolena politikou realmu `cross_account_applications`); relay
  tím neprozradí, zda takové zařízení existuje. Cíl v seznamu bez řídicího spojení →
  `peer_offline`.
- `connect` + `incoming_session`: každá strana dostane **vlastní** `session_token`. Obě otevřou
  datovou nohu `wss://<relay>/ap/v1/leg/<leg_node>` – na host řídicího spojení, adresu od
  relay nepřebírají – a v první zprávě pošlou token ([`ap-protocol.md`](ap-protocol.md),
  kap. 7). Pak už žádné řídicí zprávy – rovnou ap obal, který prokáže zařízení; volající
  ověří, že protějšek = `target_device_id`.
- `device_list_update`: po každém `hello` a po každé změně seznamu. Pravidla přijetí:
  [`ap-registry.md`](ap-registry.md), kap. 4.
- `devices_status`: data pro info blok a seznam zařízení (1–64 zařízení). `recent_addresses` =
  nejvýš 5 záznamů `{address, seen_at}` od nejnovějšího. Jsou to jen metadata od relay a důvěru
  nenesou (zásada E).

### 7.1 Zpráva `route` (mezi zařízeními, přes relaci aplikace `route`)

Relay ji nevidí: jde uvnitř ap obalu mezi dvěma ověřenými počítači téhož účtu. Každý počítač
jednou za 5 minut změří svou cestu k relay a otevře relaci s každým online počítačem účtu. Obě
strany pošlou **stejnou** zprávu se svou poslední cestou, přijmou jednu a relaci zavřou. Dotaz
neexistuje – příchozí zpráva nic nespouští. Heslo pro vzdálený přístup se tu nevyžaduje.

Rámec: délka (2 B, big-endian, 1–4096) a deterministické CBOR:

| Pole | Typ | Meze |
|---|---|---|
| `type` | text | `route` |
| `measured_at` | uint | unix s; 0 = ještě nezměřeno (příjemce si nechá, co má) |
| `reached` | bool | poslední skok je relay |
| `hops` | pole map | 0–64 položek, `ttl` ostře vzestupně |
| `hops[].ttl` | uint | 1–64 |
| `hops[].address` | bytes | 4 nebo 16 B; u mlčícího skoku chybí spolu s `rtt_ms` |
| `hops[].rtt_ms` | uint | 0–60000 |

Jiná nebo chybějící pole → zpráva se zahodí. Údaje jsou tvrzení protějšku, slouží jen k zobrazení
(stránka je vkládá jako text). Jména k adresám si zjišťuje ten, kdo se dívá.

### 7.2 Zpráva `punch` (zkouška přímé cesty, relace aplikace `punch`)

Na vyžádání (`punchDevice(device, peer)`). Rámec jako u `route`, nejvýš 512 B: `{"type": "punch",
"candidates": [{"address": bytes 4, "port": 1–65535}] (nejvýš 8), ? "token": bytes 16}`. Volající
posílá `token` a své adresy, volaný své adresy. Adresy 0.x a 224.0.0.0 a vyšší se odmítnou. Obě
strany pak 8 s posílají každých 200 ms na adresy protějšku UDP paket `"APP1" | druh (1 ping,
2 pong) | token | čas odesílatele (8 B)`; na paket bez správného tokenu se neodpovídá. Data po
přímé cestě zatím netečou. Vnější adresu zjišťují strany u STUN svého relay (UDP 3478).

## 8. Chybové kódy

| `code` | Význam |
|---|---|
| `version_incompatible` | zařízení a relay nemají společnou verzi řídicích zpráv |
| `realm_unknown` | realm na relay neexistuje |
| `realm_full` | realm nemá volný slot (jen registrace) |
| `realm_locked` | realm je zamčený pro nové registrace |
| `bad_code` | špatný kód z telefonu; po 3. pokusu `throttled` na 15 min |
| `throttled` | limit nebo blokace; pole `retry_after` |
| `expired` | registrace, párování nebo žádost vypršely |
| `peer_offline` | protistrana nemá řídicí spojení |
| `already_resolved` | o přidání už rozhodl jiný počítač |
| `stale_list` | seznam v `device_add_approve` nenavazuje na ten, který relay drží |
| `not_allowed` | zpráva není v tomto stavu zařízení povolená |
| `invalid` | chybná nebo nepodepsaná data |
| `unknown_type` | neznámý `type` |
| `unavailable` | relay dočasně nemůže (Redis, přetížení); pole `retry_after` |
| `invite_invalid`, `invite_expired`, `contact_limit` | pozvánky a kontakty |
| `mailbox_full` | verze 2: schránka cíle je plná (512 položek, 4 MiB, nebo 128 od tohoto odesílatele) |
| `group_limit` | verze 2: účet má nejvýš 128 skupin |
| `group_member_limit` | verze 2: skupina má nejvýš 32 členů |

Podrobný důvod chyby jde jen do auditu relay, ne klientovi. Zasáhne-li mez a realm je znám, nese
auditní událost (`register`, `device_add`) pole `limit` = která mez to byla; bez známého realmu
jde omezení do provozního logu (`request_throttled`). Viz [`ap-log-events.md`](ap-log-events.md).

## 9. Verze 2: párování se závazkem, offline schránka, push

Verze 2 **jen přidává**: nové zprávy a volitelná pole. (Verze 4 naopak mění přidání zařízení –
kap. 11.) Posílají se jen po spojení, které
v `hello` vyjednalo verzi 2 (`protocol_versions` obou stran obsahuje 2). Zpráva verze 2 po spojení
verze 1 = `unknown_type`; protějšek bez verze 2 = `version_incompatible` (jen když verzi 2 vyžaduje).
Příklady v CBOR: `tests/fixtures/ap/messages.json`, pole `version_2`.

### 9.1 Párování se závazkem (QR a krátký kód)

Průběh, kryptografie, formát QR a rozbor hrozeb: [`../ap/pairing.md`](../ap/pairing.md).

| Zpráva | Směr | Pole | Výsledek | Chyby |
|---|---|---|---|---|
| `device_add_request` | B → relay | + `commit` (32 B) – **povinné** při vyjednané verzi 2 | beze změny | `invalid` (chybí / navíc u verze 1) |
| `device_add_pending` | relay → A | + `commit` – jen spojením verze 2 | – | – |
| `device_add_challenge` | A → relay | `pairing_id`, `nonce_a` (32 B) | `{}` | `expired`, `already_resolved` (otevřelo jiné zařízení), `not_allowed` (bez závazku, už otevřená), `peer_offline` (B nemá spojení), `unavailable` |
| `device_add_challenged` | relay → B (oznámení) | `pairing_id`, `nonce_a` | – | – |
| `device_add_reveal` | B → relay | `pairing_id`, `nonce_b` (32 B) | `{}` | `invalid` (nesedí se závazkem), `expired`, `not_allowed` |
| `device_add_revealed` | relay → A (oznámení) | `pairing_id`, `nonce_b` | – | – |
| `device_add_claimed` | relay → ostatní počítače účtu (oznámení) | `pairing_id`, `claimed_by_device_id` | – | – |

- `commit = SHA-256("ap-pair-commit/1" ‖ signing_key ‖ key_agreement_key ‖ nonce_b)`;
  `pairing_sas` (6 číslic) a text QR viz `pairing.md`, kap. 4.
- `device_add_challenge` smí poslat jen počítač účtu online; relay žádost atomicky sváže s prvním
  zařízením, které ji otevřelo. `device_add_approve` žádosti se závazkem přijme jen od něj a až
  po `device_add_reveal`.
- B pošle `device_add_reveal` jen jednou a jen po `device_add_challenged`.

### 9.2 Offline schránka a push

Zásady, meze a povinnosti relay: [`../ap/mailbox.md`](../ap/mailbox.md).

| Zpráva | Směr | Pole | Výsledek | Chyby |
|---|---|---|---|---|
| `push_register` | zařízení → relay | `platform` (`fcm` · `apns`), `token` (1–4096 tisknutelných ASCII znaků; tajemství) | `{}` | `not_allowed`, `throttled` |
| `push_unregister` | zařízení → relay | – | `{}` | `not_allowed` |
| `mailbox_put` | zařízení → relay | `target_device_id`, `box` (1–32 768 B, neprůhledný), `expires_in` (1–604 800 s) | `{item_id (16 B), expires_at}` | `mailbox_full`, `not_allowed`, `throttled`, `unavailable` |
| `mailbox_fetch` | zařízení → relay | `max_items` (1–64) | `{items: [{item_id, from_device_id, box, stored_at, expires_at}], more}` | `not_allowed`, `unavailable` |
| `mailbox_ack` | zařízení → relay | `item_ids` (1–64 různých 16B id) | `{}` | `not_allowed` |
| `mailbox_available` | relay → zařízení (oznámení) | `pending_items` (1–512) | – | – |

- Jen registrované zařízení. `target_device_id` nesmí být toto zařízení.
- Odpověď `mailbox_fetch` se vejde do jedné zprávy (65 519 B): relay vrátí méně položek a
  `more = true`; položky jdou od nejstarší. Položka zmizí až po `mailbox_ack` nebo vypršení.
- `from_device_id` je tvrzení relay; původ ověřuje obsah boxu.

## 10. Verze 3: box výsledku pozvánky, oznámení o obnově účtu

Verze 3 **jen přidává**, stejně jako verze 2. Platí jen po spojení, které v `hello` vyjednalo
verzi 3. Spojení s nižší verzí nedostane nic z toho, co je níže. Podrobnosti, povinnosti relay
a rozhraní: [`../ap/invite-notices.md`](../ap/invite-notices.md).

| Zpráva | Směr | Pole | Výsledek | Chyby |
|---|---|---|---|---|
| `invite_done` | tvůrce pozvánky → relay | + `box` (1–256 B, neprůhledný), nepovinné | beze změny | `invalid` (box po spojení nižší verze) |
| `invite_result` | relay → příjemce (oznámení) | + `box`, jen s `outcome = "done"` | – | – |
| výsledek `invite_status` | relay → příjemce | + `box`, jen s `outcome = "done"` | – | – |
| `contact_account_reset` | relay → zařízení kontaktu (oznámení) | `user_id` účtu, který si obnovil identitu | – | – |

- Bez boxu mají `invite_done`, `invite_result` i výsledek `invite_status` stejné bajty jako
  ve verzi 2.
- `contact_account_reset` je **neověřené tvrzení relay**: nenese nový klíč, kontakt se jen
  označí. Může přijít opakovaně.


## 11. Verze 4: přidání zařízení vázané na účet

Verze 4 obsahuje vše z verze 2 a 3 a **mění** přidání zařízení: záznam zařízení se podepisuje
pro jeden účet (ap-ka/2). Zařízení jde přidat jen po spojení, které v `hello` vyjednalo verzi 4;
`device_add_request` po nižší verzi = `version_incompatible`. Průběh, kryptografie a hrozby:
[`../ap/pairing.md`](../ap/pairing.md), kap. 3a. Příklady v CBOR: `tests/fixtures/ap/messages.json`,
pole `version_2` (zprávy verze 4 jsou na jeho konci).

| Zpráva | Směr | Pole | Výsledek | Chyby |
|---|---|---|---|---|
| `device_add_request` | B → relay | `email`, `device_name`, `device_class`, `key_agreement_key`, `commit` – **bez** `key_agreement_signature` | `{pairing_id, expires_at}` | `invalid` (podpis navíc, chybí `commit`, klíč není bod), `version_incompatible` |
| `device_add_pending` | relay → A | jako ve verzi 2, **bez** `key_agreement_signature` | – | – |
| `device_add_account` | A → relay | `pairing_id`, `sealed` (83–512 B) | `{}` | `not_allowed` (žádost neotevřelo toto zařízení, chybí reveal, účet už poslán), `expired`, `already_resolved`, `peer_offline` (B nemá spojení), `unavailable` |
| `device_add_account_delivered` | relay → B (oznámení) | `pairing_id`, `sealed` | – | – |
| `device_add_signed` | B → relay | `pairing_id`, `key_agreement_signature` (ap-ka/2) | `{}` | `invalid` (podpis neplatí pro účet), `not_allowed` (před doručením účtu, druhý pokus), `expired`, `peer_offline`, `unavailable` |
| `device_add_signature` | relay → A (oznámení) | `pairing_id`, `key_agreement_signature` | – | – |

- `sealed` = zapečetěno pro dohodovací klíč B (`secure::sealToDevice`, AD = `"ap-add-account/1" ‖
  pairing_id`), uvnitř CBOR `{realm, user_id, nonce_a, user_sig}`. Relay ho jen přeposílá. Mez
  83–512 B je mez této zprávy: 82 B režie zapečetění + obsah (CBOR s textem realm ≤ 32 B, `user_id`
  34 B, `nonce_a` 32 B, `user_sig` 64 B) s rezervou; obecná mez zapečetění v ap-protocol kap. 8.1
  je vyšší.
- `key_agreement_signature` v `device_add_signed` = ap-ka/2 pro `realm` spojení a `user_id`, ke
  kterému relay žádost přiřadil při `device_add_confirm`. Relay ho ověří (jediný pokus) a uloží
  k žádosti. A ho zapíše do záznamu B v seznamu zařízení.
- `device_add_approve` relay přijme až po doručení `device_add_signature` vázanému A.
- `device_add_account` smí poslat jen zařízení, které žádost otevřelo (`device_add_challenge`) a
  dostalo `device_add_revealed`, a jen jednou.

### 11.1 Účet protějšku pozvánky (od `AP_API_VERSION` 11000)

Ve verzi 4 relay připojí k pozvánce účet protějšku tak, jak ho zná sám:

| Zpráva | Směr | Pole | Povinné |
|---|---|---|---|
| výsledek `invite_fetch` | relay → příjemce | + `peer_user_id` = účet tvůrce pozvánky (`"u_"` + 32 hex malými) | ve verzi 4 ano |
| `invite_request` | relay → tvůrce (oznámení) | + `peer_user_id` = účet příjemce, který pozvánku přijal | ve verzi 4 ano |

- Relay bere účet jen ze svých záznamů: účet tvůrce ze záznamu pozvánky (zapsaný při
  `invite_create` z ověřeného spojení), účet příjemce z ověřeného spojení, které poslalo
  `invite_accept`. Nikdy ne z boxu ani z jiného pole zprávy.
- Box pozvánky nese podepsaný seznam zařízení. Seznam podepisuje jen klíč uživatele protějšku,
  takže jeho `user_id` relay nijak nepotvrzuje. Aplikace má po otevření boxu porovnat `user_id`
  seznamu s `peer_user_id` a při neshodě pozvánku odmítnout.
- Klient verze 4 výsledek `invite_fetch` nebo oznámení `invite_request` bez `peer_user_id` (nebo
  s hodnotou jiného tvaru) odmítne jako neplatné a spojení ukončí (`invalid`). `ControlServer` ve
  verzi 4 výsledek ani oznámení bez platného `peer_user_id` neodešle (chyba volajícího).
- Spojení s verzí nižší než 4 pole nedostane. Když ho přesto dostane, klient platnou hodnotu
  ignoruje; hodnota jiného tvaru je chyba dekódování v každé verzi (kodek pole čte vždy). Bez pole
  mají zprávy stejné bajty jako dříve.
