# ap – seznam zařízení a uživatelský klíč (vrstva L4), verze 1

Závazný formát **seznamu zařízení** podepsaného uživatelským klíčem, pravidla jeho přijetí
a tvar uloženého uživatelského klíče. Návrh a důvody: [`../ap/design.md`](../ap/design.md), A6.
Společná pravidla (klíče, podpisy, CBOR): [`ap-protocol.md`](ap-protocol.md), kap. 1.
Schéma: `device_list`, `device_entry` a `signed_device_list` v [`ap-messages.cddl`](ap-messages.cddl).
Vektory: `tests/fixtures/ap/device-list.json`, `secret-wrap.json`.

Seznam je jediné, co říká, která zařízení patří k účtu. Relay ho jen přenáší a ukládá; důvěru
nese podpis uživatelským klíčem, který relay nemá.

## 1. `list_bytes` – obsah seznamu

Deterministické CBOR (RFC 8949, §4.2.1), jedna mapa. Klíče v pořadí, v jakém je kódování řadí:

| Klíč | Typ | Význam |
|---|---|---|
| `realm` | text | realm účtu |
| `devices` | pole 1–64 záznamů | zařízení účtu, **seřazená vzestupně podle `device_id`** (porovnání bajtů) |
| `user_id` | text `u_` + 32 hex | účet |
| `version` | číslo 1 … 2³²−1 | verze seznamu; první je 1, každá další o 1 vyšší |
| `issued_at` | číslo 0 … 2⁴⁰−1 | čas podpisu, sekundy od epochy (UTC) |
| `previous_list_hash` | bajty, 32 | SHA-256 nad `list_bytes` předchozí verze; u verze 1 samé nuly |

Záznam zařízení (mapa):

| Klíč | Typ | Význam |
|---|---|---|
| `name` | text 1–64 B UTF-8, bez řídicích znaků | jméno zařízení |
| `added_at` | číslo 0 … 2⁴⁰−1 | kdy bylo zařízení přidáno, sekundy od epochy |
| `device_id` | bajty, 32 | otisk `signing_key` (`ap-device/1`) |
| `signing_key` | bajty, 65 | podpisový klíč zařízení (P-256) |
| `device_class` | `computer` · `phone` | třída zařízení |
| `key_agreement_key` | bajty, 65 | dohodový klíč zařízení (P-256) |
| `key_agreement_signature` | bajty, 64 | `ECDSA("ap-ka/2" ‖ device_id ‖ key_agreement_key ‖ L(realm) ‖ L(user_id))` klíčem `signing_key`, `realm` a `user_id` tohoto seznamu ([ap-protocol.md](ap-protocol.md), kap. 3); od `AP_API_VERSION` 10800 se podpis bez účtu (ap-ka/1) nepřijme |

Žádná další pole. `list_bytes` kóduje **jen ten, kdo podepisuje** (jádro knihovny); všichni ostatní
pracují s přijatými bajty a nikdy je nekódují znovu.

```
list_hash = SHA-256(list_bytes)
```

Hashují a porovnávají se jen `list_bytes`, nikdy podpis ani obal.

## 2. Podpis a obal

```
signature          = ECDSA-P256-SHA256("ap-list/1" ‖ list_bytes)     uživatelským klíčem, RFC 6979, r ‖ s
signed_device_list = CBOR pole [list_bytes, signature]                  2 prvky: bajty, bajty (64)
```

- Podpis je deterministický: dva podpisy téže verze jsou bajtově shodné.
- `signed_device_list` je tvar, ve kterém seznam cestuje ve zprávách (`device_list`), v ap
  obalu a ve kterém je uložený v **`ap.device_list.cbor`** (soubor = přesně tyto bajty).
- Podpis se ověřuje nad přijatými `list_bytes`.

## 3. Platnost seznamu

Seznam je **platný**, když projde vše:

1. obal je deterministické CBOR pole o dvou prvcích (bajty; bajty délky 64), nic za ním;
2. podpis platí pro `"ap-list/1" ‖ list_bytes` a **uživatelský klíč, který příjemce zná**
   (kap. 6);
3. `list_bytes` je deterministické CBOR přesně podle kap. 1 – neznámý nebo chybějící klíč,
   opakovaný klíč, nekanonický tvar, špatný typ nebo délka = neplatný;
4. `version` = 1 právě tehdy, když `previous_list_hash` jsou samé nuly;
5. `devices` jsou seřazená vzestupně podle `device_id` a žádné id se neopakuje;
6. u každého zařízení: `signing_key` i `key_agreement_key` jsou platné body, `device_id` je otisk
   `signing_key` a `key_agreement_signature` platí jako ap-ka/2 pro `realm` a `user_id` seznamu.

Podpis (2) se ověřuje **před** rozborem obsahu (3–6).

## 4. Pravidla přijetí

Vstup: přijatý `signed_device_list`, známý uživatelský klíč, `user_id` a `realm` účtu a seznam,
který příjemce drží (nebo žádný). Kroky v tomto pořadí; první, který rozhodne, dává výsledek:

| # | Podmínka | Výsledek |
|---|---|---|
| 1 | obal není platný (kap. 3, bod 1) | `invalid` |
| 2 | podpis neplatí | `bad_signature` |
| 3 | obsah není platný (kap. 3, body 3–6) | `invalid` |
| 4 | `user_id` nebo `realm` není účet příjemce | `wrong_account` |
| 5 | příjemce žádný seznam nedrží | `accepted` |
| 6 | `version` < držená | `older` |
| 7 | `version` = držená a `list_bytes` shodné | `unchanged` |
| 8 | `version` = držená a `list_bytes` jiné | `fork` |
| 9 | `version` = držená + 1 a `previous_list_hash` ≠ `list_hash` drženého | `broken_chain` |
| 10 | jinak (`version` = držená + 1 s navazujícím hashem, nebo vyšší) | `accepted` |

- **`accepted`** → seznam se uloží (`ap.device_list.cbor`) a `highest_device_list_version`
  v `ap.device.json` se zvýší. Vše ostatní nic nemění.
- **`fork`** a **`broken_chain`** = rozdvojení: varování v UI, nic se nemění.
- **Mezera ve verzích** (krok 10, `version` > držená + 1): zařízení, které bylo při víc změnách
  offline, dostane od relay jen poslední verzi; řetěz ověřit nemůže a rozhoduje podpis. Řetěz
  chrání sousední verze a odhalí rozdvojení, jakmile se setkají.
- Stejná pravidla používá **relay** (uživatelský klíč zná z `account_init`): převezme jen
  `accepted`, zařízením posílá to, co drží. Jeho rozhodnutí důvěru nenese – každé zařízení
  pravidla použije samo.
- Zařízení si `(version, list_hash)` vymění i přímo v ap obalu
  ([protocol](ap-protocol.md), kap. 5.4).

Vektory pro každý výsledek včetně negativních: `device-list.json`, pole `cases`.

## 5. Nová verze seznamu

Podepisuje počítač účtu, který drží uživatelský klíč:

- **Registrace** (`account_init`): verze 1, `previous_list_hash` = 32 nul, jediné zařízení = toto;
  `added_at` = `issued_at`.
- **Přidání zařízení** (`device_add_approve`): `version` = držená + 1, `previous_list_hash` =
  `list_hash` drženého seznamu, k zařízením přibude nové (`added_at` = `issued_at`); ostatní
  záznamy se přenesou beze změny.
- **Nahrazení (R3):** má-li některý záznam stejné jméno jako nové zařízení (porovnání po
  normalizaci NFC a bez rozdílu velikosti písmen), v nové verzi chybí. Shodu určuje podepisující
  počítač sám; `replaces_device_id` od relay je jen nápověda.
- Před podpisem počítač ověří `key_agreement_signature` nového zařízení jako ap-ka/2 pro svůj
  `realm` a `user_id` a že `device_id` je otisk jeho `signing_key`.
- Když relay `device_add_approve` odmítne chybou `stale_list` (mezitím přijal jinou verzi), počítač
  vezme seznam z `device_list_update` a podepíše novou verzi nad ním.

## 6. Uživatelský klíč

- **Klíč:** ECDSA P-256; soukromý klíč je skalár 32 B, veřejný `user_public_key` 65 B. Jeho otisk
  (`ap-user/1`) je kód bezpečnosti.
- **Známý uživatelský klíč** zařízení = `user_public_key`, který zařízení samo vytvořilo
  (registrace) nebo ze kterého spočítalo párovací kód potvrzený uživatelem (přidání zařízení).
  Je uložený v `ap.device.json` jako `user_public_key` (130 hex znaků). Od relay se nikdy
  nepřebírá bez párovacího kódu.
- **`ap.user_key.wrapped`** = soukromý uživatelský klíč obalený pro dohodový klíč čipu tohoto
  zařízení: výstup obalení tajemství ([protocol](ap-protocol.md), kap. 8) s účelem `user-key`,
  `user_id` účtu a `device_id` tohoto zařízení; soubor = přesně těchto 113 B.
- **Doručení novému počítači** (`wrapped_user_key` v `device_add_approve` / `device_add_result`):
  stejný tvar, obalený pro dohodový klíč nového zařízení. Nové zařízení:
  1. přijme seznam podle kap. 4 se známým klíčem = `user_public_key`, ze kterého počítalo
     potvrzený párovací kód, a ověří, že v něm samo je;
  2. rozbalí `wrapped_user_key` (`user_id` ze seznamu) a ověří, že veřejný klíč k rozbalenému
     skaláru = tentýž `user_public_key`;
  3. teprve pak uloží seznam i klíč. Jinak vše zahodí.
- Soukromý klíč je v paměti jen po dobu podpisu, pak se smaže.
