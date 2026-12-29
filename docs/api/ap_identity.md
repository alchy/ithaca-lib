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
  **`key_agreement_signature` platí pro účet seznamu** – je to podpis ap-ka/2 nad `realm` a `user_id`
  tohoto seznamu ([`ap_secure`](ap_secure.md#podpisy-vázané-na-účet-signaturesh-ap-ka2-a-ap-add-account1)).
  Dohodový klíč tedy patří zařízení a zařízení patří do tohoto účtu. Od `AP_API_VERSION` 10800 se
  záznam s podpisem bez účtu (ap-ka/1) nebo s podpisem pro jiný účet nepřijme: takový záznam by šel
  přenést do seznamu cizího účtu. Seznam s takovým záznamem je neplatný (`Format`, v pravidlech
  přijetí `invalid`). Držený seznam uložený před 10800 se záznamem ap-ka/1 proto také neplatí:
  `acceptDeviceList` s ním vrátí `InvalidArgument` a profil s ním neotevře (`VerificationFailed`,
  [ap_device](ap_device.md#verze-4-přidání-zařízení-vázané-na-účet)); zařízení se do účtu přidá
  znovu. Všechna zařízení účtu proto potřebují knihovnu od 10800 současně.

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

- před podpisem **ověří `key_agreement_signature` nového zařízení pro účet drženého seznamu**
  (ap-ka/2 nad jeho `realm` a `user_id`) – bez toho by relay uměla podstrčit vlastní dohodový klíč
  a dostat obalený uživatelský klíč, nebo vložit záznam zařízení podepsaný pro jiný účet;
  `createFirstDeviceList` ověřuje totéž pro `realm` a `user_id`, které dostane,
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

### Shoda jmen zařízení (`sameDeviceName`, od `AP_API_VERSION` 10600)

`bool sameDeviceName(std::string_view a, std::string_view b)` – mají dvě jména zařízení stejné jméno
podle pravidla, kterým seznam nahrazuje zařízení (`addDeviceToList`: nové zařízení nahradí zařízení
stejného jména) a odmítá přejmenování (`renameDeviceInList`: jméno jiného zařízení)? Velikost písmen
ASCII, Latin-1 a Latin Extended-A se nerozlišuje (`"Office-PC"` = `"office-pc"`, `"Čtečka"` =
`"čTEČKA"`, `"Ÿ"` = `"ÿ"`); ostatní znaky se porovnávají přesně, bez normalizace Unicode (`"Straße"`
≠ `"STRASSE"`, `"Ω"` ≠ `"ω"`). Vstup má být platné UTF-8 (`validDeviceName`); chybu nehlásí. Vlákno:
libovolné. Aplikace tím před schválením nového zařízení zjistí, které zařízení schválení nahradí
(např. CLI odmítne schválit zařízení se jménem tohoto počítače).

```cpp
#include <ithaca/ap/identity/device_list.h>

#include <string>

// Nahradilo by schválení zařízení se jménem request_name toto zařízení (own_name)?
bool replacesThisDevice(const std::string& own_name, const std::string& request_name) {
    return ithaca::ap::identity::sameDeviceName(own_name, request_name);   // "Office-PC" / "office-pc" = true
}
```

Python (`ithaca.ap.core.same_device_name(a: str, b: str) -> bool`; argument, který není `str`,
vyvolá `TypeError`; text z Pythonu je vždy platné UTF-8, jiná chyba nenastane):

```python
from ithaca.ap import core

def replaces_this_device(own_name: str, request_name: str) -> bool:
    return core.same_device_name(own_name, request_name)   # C API ap_same_device_name
```

Pořadí argumentů nehraje roli (`sameDeviceName(a, b) == sameDeviceName(b, a)`). Neplatné UTF-8
v C++ chybu nehlásí: porovná se jen platný začátek jména (C API neplatné UTF-8 odmítne).

## Chyby

| Funkce | Kód | Kdy |
|---|---|---|
| `parseDeviceList`, `decodeSignedDeviceList` | `Format` | bajty nejsou platný seznam / obal |
| `encodeDeviceList` | `InvalidArgument` | obsah by příjemce odmítl |
| `acceptDeviceList` | `InvalidArgument` | držený seznam není platný (chyba volajícího) |
| `createFirstDeviceList`, `addDeviceToList` | `InvalidArgument` | jméno, `user_id`, `realm`, čas nebo klíč nesplňují formát (klíč nového zařízení není bod); držený seznam není platný; seznam je plný; neplatný soukromý klíč |
| `createFirstDeviceList`, `addDeviceToList` | `VerificationFailed` | `key_agreement_signature` nového zařízení neplatí pro účet seznamu (podpis bez účtu ap-ka/1, podpis pro jiný `realm` nebo `user_id`, podpis jiným klíčem než `signing_key` zařízení) – nic se nepodepíše |
| všechny | `Internal` | selhání kryptografické knihovny |

Výsledek pravidel přijetí **není chyba**: je v `ListDecision::verdict` (resp. návratové hodnotě
`DeviceListKeeper::accept`).

## Příklad

Překládaný příklad: `tests/ap/identity/example_ap_identity.cpp` (včetně ap obalu mezi
dvěma zařízeními, kde si strany seznam vymění).

<!-- doc-check
#include <ithaca/crypto/p256.h>
ithaca::crypto::P256KeyPair user_key;
ithaca::crypto::DeviceKeys& computer_keys = *static_cast<ithaca::crypto::DeviceKeys*>(nullptr);
ithaca::ap::identity::NewDevice laptop;
uint64_t now_seconds;
-->
```cpp
#include <ithaca/ap/identity/device_list.h>
#include <ithaca/ap/identity/device_list_keeper.h>
#include <ithaca/ap/secure/signatures.h>

using namespace ithaca;
using namespace ithaca::ap;

identity::Account account;
account.user_public_key = user_key.public_key;
account.user_id = "u_0123456789abcdef0123456789abcdef";
account.realm = "ap";

// Záznam zařízení: klíče z portu DeviceKeys a podpis dohodového klíče PRO TENTO ÚČET (ap-ka/2).
identity::NewDevice computer;
computer.name = "Pracovní počítač";
computer.device_class = identity::DeviceClass::Computer;
computer.signing_key = computer_keys.signingPublicKey();
computer.key_agreement_key = computer_keys.keyAgreementPublicKey();
computer.key_agreement_signature =
    secure::signKeyAgreementKeyForAccount(computer_keys, account.realm, account.user_id).take();

// Registrace: počítač podepíše první seznam; přidání: nová verze s notebookem.
// `laptop` je identity::NewDevice nového zařízení; jeho key_agreement_signature (ap-ka/2 pro tento
// účet) poslalo nové zařízení při párování (verze 4, docs/ap/pairing.md kap. 3a).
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
