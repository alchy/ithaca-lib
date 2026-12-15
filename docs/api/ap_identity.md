# `ithaca::ap_identity` – seznam zařízení účtu, vrstva L4 (komponenta `ap_identity`)

Cíl CMake `ithaca::ap_identity` (statická knihovna). Staví se jen s volbou
`ITHACA_LIB_WITH_AP=ON` (výchozí `OFF`). Je to vrstva L4 protokolu ap
([ap/design.md](../ap/design.md), kap. A6). Závazný formát a pravidla:
[protocols/ap-registry.md](../protocols/ap-registry.md).

## Účel

**Seznam zařízení** je jediné, co říká, která zařízení patří k účtu. Podepisuje ho uživatelský
klíč, který relay nemá; relay seznam jen přenáší a ukládá. Komponenta je bez I/O (žádné soubory,
síť ani hodiny – čas `issued_at` se předává) a dává:

- **formát**: deterministické kódování `list_bytes`, přísný rozbor s ověřením obsahu, hash,
  podpis (`ap-list/1`), obal `signed_device_list = [list_bytes, signature]`,
- **pravidla přijetí** `acceptDeviceList` v závazném pořadí s osmi verdikty,
- **operace podepisujícího počítače**: první seznam (`createFirstDeviceList`) a nová verze
  s přidaným zařízením (`addDeviceToList`),
- **členství** `isDeviceInList`,
- **`DeviceListKeeper`** – držený seznam jednoho účtu v paměti: každý seznam (z disku, od relay,
  od protějšku, vlastní nový podpis) jde přes pravidla přijetí, výsledek se zapíše do logu.
  Implementuje port `secure::DeviceListPort`, takže ho ap obal používá přímo.

`list_bytes` kóduje **jen ten, kdo podepisuje**. Všichni ostatní pracují s přijatými bajty a nikdy
je nekódují znovu; hashují a porovnávají se jen `list_bytes`, nikdy podpis.

## Závislosti

- Komponenty `core`, [`crypto`](crypto.md), `log`, [`ap_secure`](ap_secure.md) (veřejně:
  `DeviceId`, port `DeviceListPort`), [`ap_codec`](ap_codec.md) a
  [`ap_events`](ap_events.md) (linkované `PRIVATE`).
- Připojení: `target_link_libraries(muj-cil PRIVATE ithaca::ap_identity)`,
  vkládání `#include <ithaca/ap/identity/device_list.h>`.

## Vlákna a real-time

- Volné funkce jsou čisté (data dovnitř, výsledek ven): libovolné vlákno mimo real-time.
- Instance `DeviceListKeeper` patří **jednomu vláknu** – tomu, které obsluhuje spojení účtu
  (stejné vlákno jako automaty [`ap_secure`](ap_secure.md), které ji volají přes port).
- **Nic není `RT-SAFE`** kromě `listVerdictName`, `deviceClassName`, `listSourceName`. Ověření
  seznamu se 64 zařízeními znamená desítky ověření podpisu – nevolat z GUI vlákna.

## Hlavičky

| Hlavička | K čemu je |
|---|---|
| `ithaca/ap/identity/device_list.h` | `DeviceEntry`, `DeviceList`, `encodeDeviceList`, `parseDeviceList`, `deviceListHash`, `signDeviceList`, `encodeSignedDeviceList`, `decodeSignedDeviceList`, `Account`, `ListVerdict`, `ListDecision`, `acceptDeviceList`, `isDeviceInList`, `NewDevice`, `SignedListResult`, `createFirstDeviceList`, `addDeviceToList` |
| `ithaca/ap/identity/device_list_keeper.h` | `DeviceListKeeper`, `ListSource` |

Referenční pravdou jsou komentáře v hlavičkách; tato stránka signatury neopisuje.

## Pozvánka do kontaktu (`contact_invite.h`)

Pomocníci pro aplikaci, která nabízí úvod do kontaktu (kap. 7.3 `ap-messages.md`): `createInviteCode` (úchyt 8 B +
tajemství 16 B), `formatInviteCode` / `parseInviteCode` (41 znaků Crockford base32 po čtveřicích; kontrolní součet = prvních
10 bitů SHA-256("invite-code/1" ‖ 0x00 ‖ úchyt ‖ tajemství); velikost písmen a mezery se ignorují, `O`→`0`, `I`/`L`→`1`),
`encodeInviteBundle` / `decodeInviteBundle` (přísné CBOR `{v:1, user_public_key, signed_device_list, name}`),
`sealInviteBoxA` / `openInviteBoxA` a `sealInviteBoxB` / `openInviteBoxB` (HKDF-SHA256, AES-256-GCM, nonce 12 B, klíč B
vázaný na SHA-256 boxu A; `label` předává aplikace a vstupuje do `info`, takže knihovna žádné jméno aplikace nezná) a
`inviteSecurityCode` (kód bezpečnosti dvojice z otisků obou uživatelských klíčů, symetrický). Zlaté vektory:
`tests/fixtures/ap/contact-invite.json` (nezávislý Python v `tools/ap/ap_contacts.py`), test `test_ap_identity_contact_invite`.

## Registr kontaktů (`contact_directory.h`)

`ContactDirectory` je thread-safe registr kontaktů na zařízení: `pin(user_public_key, signed_device_list)`
připne klíč kontaktu a první seznam (`user_id` a `realm` se berou z podepsaného seznamu; jiný klíč téhož
`user_id` = `VerificationFailed`; zařízení, které už patří jinému kontaktu = `InvalidArgument`),
`update(user_id, signed_device_list)` použije pravidla přijetí proti připnutému klíči (`ListVerdict`),
`remove`, `find`, `findByDevice`, `list`, `changeCount`. `ContactPeerPort` je port ap obalu pro relaci s
jedním kontaktem (`secure::ContactListPort`). Knihovna nezná jméno aplikace ani stavy kontaktu; disjunktnost
s vlastním účtem a blokování hlídá aplikace. Nic se z registru neukládá na disk (persistence je věc aplikace).

## Klíčové typy

### Platný obsah seznamu

`parseDeviceList` (a tím i `encodeDeviceList`, který svůj výstup stejnou cestou ověří) vyžaduje:

- deterministické CBOR s právě šesti poli (`realm`, `devices`, `user_id`, `version`, `issued_at`,
  `previous_list_hash`); neznámé pole je chyba,
- `version` 1 až 2³²−1; `previous_list_hash` ze samých nul **právě** u verze 1,
- `user_id` = `u_` + 32 hex malými písmeny; `realm` = `[a-z][a-z0-9-]{0,31}`,
- časy (`issued_at`, `added_at`) nejvýš 2⁴⁰−1 sekund (schéma `timestamp`),
- 1 až 64 zařízení seřazených vzestupně podle `device_id`, žádné `device_id` dvakrát,
- u každého zařízení: jméno 1–64 bajtů platného UTF-8 bez řídicích znaků, třída `computer` nebo
  `phone`, oba klíče jsou platné body P-256, `device_id` je otisk `signing_key`, a
  **`key_agreement_signature` platí** – dohodový klíč tedy opravdu patří zařízení.

### Pravidla přijetí

`acceptDeviceList(signed_device_list, account, held_list_bytes)` postupuje v tomto pořadí; první
pravidlo, které rozhodne, určuje verdikt:

| Krok | Podmínka | Verdikt |
|---|---|---|
| 1 | obal není pole `[bajty, 64 bajtů]` v deterministickém CBOR | `invalid` |
| 2 | podpis uživatelským klíčem nad přijatými bajty neplatí | `bad_signature` |
| 3 | obsah není platný seznam (viz výše) | `invalid` |
| 4 | `user_id` nebo `realm` není účet příjemce | `wrong_account` |
| 5 | zařízení žádný seznam nedrží | `accepted` |
| 6 | verze nižší než držená | `older` |
| 7 | stejná verze, stejné bajty | `unchanged` |
| 8 | stejná verze, jiné bajty | `fork` |
| 9 | verze = držená + 1 a `previous_list_hash` není hash drženého seznamu | `broken_chain` |
| 10 | jinak (navazuje, nebo je mezi verzemi mezera a stačí podpis) | `accepted` |

Podpis se ověřuje **před** rozborem obsahu: nepodepsaná data se nečtou. Jen `accepted` mění držený
seznam. `ListDecision` vedle verdiktu vrací přijaté bajty, hash a rozebraný seznam.

### Nová verze seznamu

Dělá jen počítač, který drží uživatelský klíč. `addDeviceToList`:

- před podpisem **ověří `key_agreement_signature` nového zařízení** – bez toho by relay uměla
  podstrčit vlastní dohodový klíč a dostat obalený uživatelský klíč,
- verze = držená + 1, `previous_list_hash` = hash drženého seznamu, nové zařízení má
  `added_at = issued_at`, ostatní záznamy se přenesou beze změny,
- záznam se **stejným jménem** jako nové zařízení (bez rozdílu velikosti písmen) nebo se stejným
  `device_id` v nové verzi chybí – nahrazení zařízení (řez R3); vypuštěná id vrací
  `replaced_device_ids`,
- seznam má nejvýš 64 zařízení.

`removeDeviceFromList(held, device_id, issued_at, user_private_key)` vydá další verzi **bez**
daného zařízení (odvolání, řez R3; vypuštěné id je v `replaced_device_ids`); poslední zařízení
odebrat nejde (`InvalidArgument`), neznámé je `NotFound`. `renameDeviceInList(held, device_id,
name, issued_at, user_private_key)` změní jen jméno jednoho záznamu; jméno musí být platné, jiné
než dosavadní a nesmí ho (bez rozdílu velikosti písmen) nést jiné zařízení. Obě funkce navazují
verzí a hashem na držený seznam jako `addDeviceToList` a jejich výsledek projde pravidly přijetí.
Odvolaný počítač dál zná uživatelský klíč – odvolání mu bere přístup, ne znalost (design R3).

Shoda jmen bez rozdílu velikosti písmen pokrývá ASCII, Latin-1 a Latin Extended-A (čeština a
většina evropských jazyků); ostatní znaky se porovnávají přesně. Jméno se nenormalizuje (NFC).

### `DeviceListKeeper`

`accept(signed_device_list, source)` použije pravidla přijetí proti drženému seznamu a zapíše
událost. Nic neukládá: po `accepted` si volající vezme `signedList()` a uloží ho;
`changeCount()` říká, že je co ukládat. Zdroj (`ListSource`): `Local` (disk, vlastní podpis),
`Relay`, `Peer` (protějšek v ap obalu), `Device` (pohled relay). `setLogger(logger)` nastaví
nebo vypne logger dodatečně (např. po tichém načtení seznamu z disku).

Události (kanál `ap.identity`, [ap_events.md](ap_events.md)): `device_list_accepted`,
`device_list_unchanged`, `device_list_rejected` (s verdiktem jako důvodem) a `device_list_signed`
(z `createFirstDeviceList` / `addDeviceToList`, je-li zadán logger). U seznamu, který nejde přečíst
nebo ověřit, je v logu verze 0 a případně prázdný hash.

## Chyby

| Funkce | Kód | Kdy |
|---|---|---|
| `parseDeviceList`, `decodeSignedDeviceList` | `Format` | bajty nejsou platný seznam / obal |
| `encodeDeviceList` | `InvalidArgument` | obsah by příjemce odmítl |
| `acceptDeviceList` | `InvalidArgument` | držený seznam není platný (chyba volajícího) |
| `createFirstDeviceList`, `addDeviceToList` | `InvalidArgument` | jméno, `user_id`, `realm`, čas nebo klíč nesplňují formát; držený seznam není platný; seznam je plný; neplatný soukromý klíč |
| `createFirstDeviceList`, `addDeviceToList` | `VerificationFailed` | `key_agreement_signature` nového zařízení neplatí – nic se nepodepíše |
| všechny | `Internal` | selhání kryptografické knihovny |

Výsledek pravidel přijetí **není chyba**: je v `ListDecision::verdict` (resp. návratové hodnotě
`DeviceListKeeper::accept`).

## Příklad

Překládaný příklad: `tests/ap/identity/example_ap_identity.cpp` (včetně ap obalu mezi
dvěma zařízeními, kde si strany seznam vymění).

```cpp
#include <ithaca/ap/identity/device_list.h>
#include <ithaca/ap/identity/device_list_keeper.h>

using namespace ithaca;
using namespace ithaca::ap;

identity::Account account;
account.user_public_key = user_key.public_key;
account.user_id = "u_0123456789abcdef0123456789abcdef";
account.realm = "ap";

// Registrace: počítač podepíše první seznam; přidání: nová verze s notebookem.
// `computer` a `laptop` jsou identity::NewDevice (jméno, klíče, key_agreement_signature).
const identity::SignedListResult first = identity::createFirstDeviceList(
    account.user_id, account.realm, computer, now_seconds, user_key.private_key.view()).take();
const identity::SignedListResult second = identity::addDeviceToList(
    first.list_bytes, laptop, now_seconds + 600, user_key.private_key.view()).take();

// Každé zařízení přijímá seznamy jen přes pravidla přijetí.
identity::DeviceListKeeper keeper(account);
const identity::ListVerdict verdict =
    keeper.accept(second.signed_device_list, identity::ListSource::Relay).value();
if (verdict == identity::ListVerdict::Accepted) {
    // uložit keeper.signedList(); keeper.list().version == 2
}
```

## Testy

| Test | Co ověřuje |
|---|---|
| `test_ap_identity_device_list` | zlatý řetěz verzí 1–3 z `device-list.json` bajt po bajtu (rozbor, kodér, hash, podpis, obal); **všech 24 případů pravidel přijetí**; pořadí pravidel; meze obsahu; `createFirstDeviceList` a `addDeviceToList` reprodukují zlatý řetěz v1 → v2 → v3 a píší zlatou událost `device_list_signed`; ověření podpisu dohodového klíče, nahrazení podle jména, mez 64 zařízení |
| `test_ap_identity_device_list_keeper` | stav po přijetí, beze změny a odmítnutí; zlaté události `device_list_accepted`, `_unchanged`, `_rejected`; port pro ap obal a členství |
| `test_ap_secure_device_channel` | `DeviceListKeeper` v ap obalu: výměna seznamu oběma směry podle `noise-nn.json` |
| `test_ap_identity_example` | příklad z této stránky |

## Hooky

Žádné.

## Co zatím chybí

- **Ukládání**: soubory zařízení (`ap.device_list`, `ap.user_key.wrapped`, …) a jejich
  atomický zápis patří vrstvě L6. S tím souvisí ochrana proti vrácení starší verze při načtení
  z disku (`highest_device_list_version`) – `DeviceListKeeper` začíná prázdný a nejvyšší viděnou
  verzi přes restart nedrží.
- Odebrání zařízení bez náhrady, ztráta a obnova účtu (řez R3) – zatím jen nahrazení podle jména.
- Kontakty, aliasy, sdílená tajemství a místní identity (řezy R6–R8).
- Tvorba a úschova uživatelského klíče; obalení pro nové zařízení je ve vrstvě
  [`ap_secure`](ap_secure.md) (`wrapUserKey`, `unwrapUserKey`).
- Normalizace jmen zařízení (NFC) a úplné porovnání bez rozdílu velikosti písmen podle Unicode.
