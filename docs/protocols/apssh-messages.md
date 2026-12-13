# apssh – katalog zpráv (verze 1, 2026-12-12)

Zprávy mezi zařízením a `apssh-relay` pro kroky 0 → V3 (stránka [apssh `docs/architektura.html`](https://github.com/alchy/apssh/blob/main/docs/architektura.html), část K).
Návrh: [`../apssh/design.md`](../apssh/design.md) (vrstva A). Kódování a jména:

- Řídicí zprávy jsou **CBOR**, posílané uvnitř **obalu relay** (Noise NK + podpis čipem, A4) po
  řídicím spojení (WebSocket přes TLS 443).
- **Názvy polí vždy celými slovy** (A1 bod 5).
- Časy jsou sekundy od epochy (UTC), pole končí `_at`. Klíče a podpisy jsou bajty (CBOR byte string).
- Veřejné API (kroky 2–3) je **JSON přes HTTPS**, bez obalu relay.
- **Schéma:** přesné typy všech zpráv jsou v `docs/protocols/apssh-messages.cddl` (CDDL, RFC 8610)
  – vznikne jako první úkol stavby a pak je závazné; tato tabulka je přehled. Výčty: `device_class` = `computer` · `phone`;
  `role` = `client` · `server` · `both`; `outcome` = `approved` · `rejected` · `expired`.
- **Limity:** řídicí zpráva nejvýš 64 KiB (jinak `invalid` a zavření); `session_token` platí
  30 s; spárování nohou nejvýš 30 s; `ping` každých 25 s, bez odpovědi 60 s → spojení je mrtvé
  (relay drží umístění řídicího spojení v Redisu s TTL 90 s, obnovuje ho každý `ping`).

## 1. Obálka

| Druh | Tvar | Poznámka |
|---|---|---|
| požadavek | `{type, request_id, …pole}` | `request_id` = číslo, které odesílatel nepoužil na tomto spojení |
| odpověď – úspěch | `{reply_to, result: {…}}` | `reply_to` = `request_id` požadavku |
| odpověď – chyba | `{reply_to, error: {code, retry_after?}}` | `code` z kap. 8; `retry_after` (s) jen u `throttled` |
| oznámení | `{type, …pole}` | bez `request_id`, neodpovídá se na ně |

| `ping` / `pong` | `{type: "ping", request_id}` → `{reply_to, result: {}}` | keepalive v obou směrech |
| zavření | `{type: "bye", reason}` | před zavřením spojení; `reason` = `shutdown` · `replaced` · `revoked` |

Neznámý `type` → chyba `unknown_type`. Chybné pole → `invalid`. Zpráva, kterou zařízení
v daném stavu nesmí poslat (např. neregistrované zařízení `connect`) → `not_allowed`.

## 2. Veřejné API (HTTPS, JSON, bez přihlášení)

| Volání | Odpověď | Krok |
|---|---|---|
| `GET /apssh/v1/compat?client_version=1.4.2` | `{compatible, relay_version, minimum_client_version, service_key}` | 2 |
| `GET /apssh/v1/realms` | `[{name, slots_total, slots_free, locked}]` | 3 |

`service_key` = veřejný klíč relay pro obal relay (X25519), base64; zařízení ho uloží do
`apssh.device.json`. Relay nic nepodepisuje (žádný klíč pro tokeny).
Limit podle IP → HTTP 429 s `Retry-After`.

## 3. Řídicí spojení (krok 4)

| Zpráva | Směr | Pole | Výsledek | Chyby |
|---|---|---|---|---|
| `hello` | zařízení → relay | `realm`, `protocol_versions`, `device_info`, `device_list?` | `{device_state, user_id?, protocol_version, pending?}` | `version_incompatible`, `realm_unknown`, `invalid` |

- Posílá se hned po handshaku obalu relay; identitu zařízení relay zná z handshaku.
- `device_list` = aktuální podepsaný seznam, který zařízení drží (registrované zařízení vždy);
  relay převezme vyšší platnou verzi (i po obnově Redisu ze zálohy, L4).
- `device_info` = `{device_name, device_class, role, os_account, os_version, apssh_version}`;
  `role` = `client` · `server` · `both`. `connect` na zařízení s rolí `client` → `not_allowed`.
- `pending` = rozpracovaná operace tohoto zařízení, kterou relay ještě drží – po výpadku
  spojení se podle ní naváže (oznámení se neopakují): `{kind, id, state, expires_at}`, `kind` =
  `registration` · `device_add`; `state` u registrace `waiting_email` · `waiting_code` ·
  `waiting_account_init`, u přidání `waiting_code` · `waiting_approval` · `approved` (pak nese
  i pole `device_add_result`) · `rejected`.
- `device_state`:
  - `unregistered` – smí jen registraci nebo přidání (kap. 4, 5),
  - `registered` – vše,

## 4. Registrace (kroky 5–8)

| Zpráva | Směr | Pole | Výsledek | Chyby |
|---|---|---|---|---|
| `register` | zařízení → relay | `email`, `device_name`, `device_class`, `realm` | `{registration_id, registration_code, expires_at}` | `realm_full`, `realm_locked`, `realm_unknown`, `throttled` |
| `register_email_confirmed` | relay → zařízení (oznámení) | `registration_id`, `expires_at` | – | – |
| `register_expired` | relay → zařízení (oznámení) | `registration_id` | – | – |
| `register_confirm` | zařízení → relay | `registration_id`, `totp_code` | `{user_id}` | `bad_code`, `expired`, `throttled`, `realm_full`, `realm_locked` |
| `account_init` | zařízení → relay | `user_public_key`, `device_list` | `{}` | `invalid`, `expired` |
| `register_cancel` | zařízení → relay | `registration_id` | `{}` | – |

- `register`: odpověď je stejná, ať účet s e-mailem existuje, nebo ne (A7). U existujícího
  aktivního účtu je to **reset účtu** (R3): `register_confirm` nese kód ze stávajícího
  autentikátoru, `account_init` založí nový uživatelský klíč a seznam verze 1; starý registr relay smaže.
- `register_email_confirmed`: e-mail byl potvrzen na stránce `/reg`. Od teď běží 5 minut na kód z telefonu.
- `device_list` = podepsaný seznam zařízení (deterministické CBOR + podpis, L4), verze 1.

## 5. Přidání zařízení (P1–P4)

| Zpráva | Směr | Pole | Výsledek | Chyby |
|---|---|---|---|---|
| `device_add_request` | nové zařízení → relay | `email`, `device_name`, `device_class` | `{pairing_id, expires_at}` | `throttled` |
| `device_add_confirm` | nové zařízení → relay | `pairing_id`, `totp_code` | `{user_public_key}` | `bad_code`, `expired`, `throttled`, `peer_offline` |
| `device_add_pending` | relay → počítače účtu (oznámení) | `pairing_id`, `device_name`, `device_class`, `signing_key`, `key_agreement_key`, `key_agreement_signature`, `requested_at`, `client_address`, `replaces_device_id?` | – | – |
| `device_add_approve` | počítač → relay | `pairing_id`, `device_list`, `wrapped_user_key` | `{}` | `expired`, `invalid`, `already_resolved` |
| `device_add_reject` | počítač → relay | `pairing_id` | `{}` | `expired`, `already_resolved` |
| `device_add_result` | relay → nové zařízení (oznámení) | `pairing_id`, `outcome`, `device_list?`, `wrapped_user_key?` | – | – |
| `device_add_resolved` | relay → ostatní počítače účtu (oznámení) | `pairing_id`, `outcome`, `resolved_by_device_id` | – | – |

- `device_add_request`: odpověď je stejná, ať účet existuje, nebo ne. Neexistující účet se projeví
  až jako `bad_code` u `device_add_confirm`.
- **Párovací kód** (R2) = `SHA-256("apssh-pair/1" ‖ 0x00 ‖ signing_key ‖ user_public_key)`. Nové
  zařízení ho počítá z `user_public_key` z `device_add_confirm`, počítač ze `signing_key`
  v `device_add_pending` a ze svého uživatelského klíče. Uživatel ho porovná jednou a potvrdí
  na obou.
- **Schvalující počítač před `device_add_approve`:** po potvrzení kódu ověří
  `key_agreement_signature` = `ECDSA-P256-SHA256("apssh-ka/1" ‖ device_id ‖ key_agreement_key)`
  klíčem `signing_key`; `wrapped_user_key` obalí **jen** na tento dohodový klíč (A4); nahrazované
  zařízení určí sám ze svého seznamu.
- `pairing_id` = náhodná hodnota (aspoň 128 bitů), stav v Redisu, platí 5 minut, jednorázové (R2).
  Podepsaný párovací token není – relay je nedůvěryhodný, jeho podpis by nic nepřidal.
- `peer_offline`: žádný počítač účtu nemá otevřené řídicí spojení.
- `replaces_device_id`: nápověda relay – v účtu už je zařízení se stejným `device_name`; přidání
  ho **nahradí** (nový seznam už starý klíč nemá; MVP nemá odebrání, R3). Schvalující počítač
  shodu ověří sám a ukáže ji při schválení.
- `device_add_pending` dostanou všechny počítače účtu online. Platí první rozhodnutí, ostatní
  dostanou `device_add_resolved`.
- `outcome` = `approved` | `rejected` | `expired`. Při `approved` nese `device_add_result` seznam
  a zamčený uživatelský klíč. Nové zařízení je uloží jen po potvrzení párovacího kódu a jen když
  je seznam podepsaný klíčem `user_public_key`, ze kterého kód počítalo (R2).

## 6. (zrušeno)

Pravidlo „nová adresa → kód z telefonu“ a zpráva `address_verify` nejsou; adresa je jen údaj
v auditu a v `devices_status` (A7).

## 7. Spojení a stav účtu (V1, info blok)

| Zpráva | Směr | Pole | Výsledek | Chyby |
|---|---|---|---|---|
| `connect` | zařízení → relay | `target_device_id`, `application` | `{session_id, session_token, leg_url}` | `not_allowed`, `peer_offline`, `throttled` |
| `incoming_session` | relay → cílové zařízení (oznámení) | `session_id`, `from_device_id`, `application`, `session_token`, `leg_url` | – | – |
| `device_list_update` | relay → zařízení účtu (oznámení) | `device_list` | – | – |
| `devices_status` | relay → zařízení účtu (oznámení) | `devices: [{device_id, online, device_info, recent_addresses}]` | – | – |

- `connect` + `incoming_session`: obě strany otevřou datovou nohu WebSocket na `leg_url`
  (`/apssh/v1/leg/<uzel>`) a **v prvním rámci** pošlou `session_token` (token nikdy v URL –
  skončil by v logu nginx). Pak už žádné řídicí zprávy – rovnou apssh obal (A4), který prokáže
  zařízení; volající ověří, že protějšek = `target_device_id`.
- `device_list_update`: po každém `hello` a po každé změně seznamu. Pravidla přijetí v L4: vyšší
  verze s navazujícím `previous_list_hash`; stejná verze jen se shodnými bajty; nižší odmítnout.
- `devices_status`: data pro info blok a seznam zařízení. Jsou to jen metadata od relay a důvěru
  nenesou (zásada E).

## 8. Chybové kódy

| `code` | Význam |
|---|---|
| `version_incompatible` | verze klienta je pod `minimum_client_version` |
| `realm_unknown` | realm na relay neexistuje |
| `realm_full` | realm nemá volný slot (jen registrace) |
| `realm_locked` | realm je zamčený pro nové registrace |
| `bad_code` | špatný kód z telefonu; po 3. pokusu `throttled` na 15 min |
| `throttled` | limit nebo blokace; pole `retry_after` |
| `expired` | registrace, párování nebo žádost vypršely |
| `peer_offline` | protistrana nemá řídicí spojení |
| `already_resolved` | o přidání už rozhodl jiný počítač |
| `not_allowed` | zpráva není v tomto stavu zařízení povolená |
| `invalid` | chybná nebo nepodepsaná data |
| `unknown_type` | neznámý `type` |
| `unavailable` | relay dočasně nemůže (Redis, přetížení); pole `retry_after` |

Podrobný důvod chyby jde jen do auditu relay, ne klientovi.
