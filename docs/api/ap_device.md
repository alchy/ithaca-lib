# `ithaca::ap_device` – fasáda: zařízení s profilem na disku (komponenta `ap_device`)

Cíl CMake `ithaca::ap_device` (statická knihovna), jmenný prostor `ithaca::ap::device`.
Staví se jen s volbou `ITHACA_LIB_WITH_AP=ON`. V C API `ap_device_*`, v Pythonu
`ap.Device`.

## Účel

Vrstva L6: **jediná třída, kterou potřebuje aplikace** (příkazová řádka, okno, služba na pozadí).
`Device` skládá profil na disku ([`ap_profile`](ap_profile.md)), řídicí spojení a relace
([`ap_connection`](ap_connection.md)) a sama dělá to, co by jinak psala každá aplikace znovu:

- při `connect()` se zeptá relay na `compat`, **připne klíč služby** do profilu a spustí řídicí
  spojení (to se po výpadku navazuje samo); **změna připnutého klíče je chyba**
  `VerificationFailed` a spojení se neotevře;
- účet po registraci a po přidání zařízení, každý novější seznam zařízení (přes pravidla přijetí)
  a změnu jména tohoto zařízení v seznamu **zapíše do profilu dřív, než o nich vydá událost**;
- po restartu pokračuje ze stavu na disku (účet, seznam, připnutý klíč) a rozpracovanou
  registraci nebo přidání naváže podle toho, co drží relay (kromě přidání se závazkem verze 2 –
  to po restartu nebo výpadku skončí `device_add_ended` s důvodem `commitment_lost`);
- odvolání (`bye` s důvodem `revoked`) a ztrátu účtu u relay zapíše do profilu jako stav `lost`.

Relay je nedůvěryhodný: vše, co fasáda vydá jako ověřené (zařízení účtu, protějšek relace), stojí
na podpisech uživatelského klíče a klíčů zařízení. Co je jen tvrzení relay (`online`,
`device_info`, adresy), je tak označené.

## Závislosti

- Komponenty `core`, `log`, `ap_secure`, `ap_control`, `ap_transport`,
  `ap_connection`, `ap_profile` (a pod nimi `io`, `util`, `crypto`, `net`).
- Připojení: `target_link_libraries(muj-cil PRIVATE ithaca::ap_device)`,
  `#include <ithaca/ap/device/device.h>`.
- Kód, který relaci jen používá (protokol aplikace nad relací) a `Device` nepotřebuje, includuje
  jen `#include <ithaca/ap/device/session.h>` (`Session`, `SessionInfo`); `device.h` ji includuje
  sám, takže dosavadní kód se nemění.

## Vlákna a real-time

- Metody `Device` a `Session` smí volat libovolné vlákno, i souběžně; `Session::waitOpen` a
  `receive` jen jedno vlákno zároveň. `Session::wake()` smí volat kdokoli a kdykoli (i souběžně
  s `receive`, i po `close()`) – dokud objekt `Session` existuje; souběžně s jeho rušením ne.
  `wake()` nepřeruší `send` čekající na zpětný tlak (frontu vlákno zpracuje po jeho návratu).
- Fasáda má **jedno vlákno služby** (čte události řídicího spojení, ukládá do profilu, plní frontu
  událostí). Z něj se do aplikace **nic nevolá** – události se čtou frontou (`waitEvents`).
- Blokují jen `connect()` (dotaz `compat`, nejdéle mez otevření), `waitConnected()`, `connectTo()`
  a metody relace s časovou mezí. Okno je volá z úlohy na pozadí.
- **Stav dřív než událost:** po přečtení události už `status()`, `devices()` a profil na disku
  nesou změnu, kterou událost hlásí.
- **Nic není `RT-SAFE`.**

## Příklad

<!-- doc-check
std::string code_from_keyboard;
ithaca::ap::control::DeviceId peer_device_id;
std::vector<uint8_t> data;
-->
```cpp
#include <ithaca/ap/device/device.h>
using namespace ithaca;        // Status, Result
using namespace ithaca::ap;    // device::, control::

device::Device::Options options;
options.directory = "C:/profily/a";          // prázdné = ITHACA_CONFIG_DIR / výchozí složka
options.log_to_profile = true;               // log do <profil>/ap.log
auto opened = device::Device::open(std::move(options));
device::Device& me = *opened.value();

me.setSetting("relay", "relay.example.org");
if (Status started = me.connect(); !started.ok()) { /* VerificationFailed = jiný klíč služby */ }
me.waitConnected(20000);

me.registerAccount("tomas@firma.cz");
for (;;) {
    for (const device::Event& event : me.waitEvents(1000)) {
        if (std::holds_alternative<device::RegistrationEmailConfirmed>(event)) {
            me.completeRegistration(code_from_keyboard);       // kód z telefonu, nikdy do logu
        } else if (std::holds_alternative<device::RegistrationCompleted>(event)) {
            // účet je v profilu; me.status().safety_code = otisk účtu
        }
    }
}

auto session = me.connectTo(peer_device_id, "aptest", 30000);
session.value()->waitOpen(30000);            // protějšek ověřen proti seznamu zařízení
session.value()->send(data);
device::Session::Received got = session.value()->receive(1000);
session.value()->close();
```

## `Device`

| Skupina | Metody |
|---|---|
| otevření | `Device::open(Options)` – profil se založí nebo načte a **zamkne**; k relay se nepřipojuje. `Options`: `directory`, `create`, `default_realm`, `device_keys` (volitelné injektované HW `crypto::DeviceKeys`, výchozí `nullptr` = softwarový `ap.device_keys`), `external_key_store_name` (volitelné jméno HW úložiště pro `DeviceStatus::key_store`), `logger` / `log_to_profile`, `transport`, `reconnect`, `thread_hook`, `client_role_applications`, `contact_applications` (výchozí prázdné → cizí účty se vždy odmítají), `primary_service_key_pin` (Zero-TOFU 32 B X25519 pin primárního relay), `require_service_key_pin` (`true` = `connect()` odmítne TOFU bez předem nastaveného pinu), `invisible` (potlačí automatické odesílání `route_share` měření už před `connect()`), `allow_phone_user_key` (politika realmu pro `DeviceClass::Phone`, výchozí `false`), `protocol_versions` (`std::vector<uint16_t>`, výchozí `{1}`; `{1, 2}` zapne párování se závazkem, schránku a push; `{1, 2, 3}` navíc box výsledku pozvánky a `contact_account_reset`, viz [`../ap/invite-notices.md`](../ap/invite-notices.md); `{1, 2, 3, 4}` navíc přidání zařízení vázané na účet – **od `AP_API_VERSION` 10800 jde zařízení přidat jen s verzí 4**, viz [Verze 4](#verze-4-přidání-zařízení-vázané-na-účet)), `require_pairing_commitment` (výchozí `false`; `true` = žádost o přidání bez závazku se odmítne i na spojení verze 1 – nové aplikace bez zařízení verze 1), `secondary_relay` + `failover` (volitelný Active-Passive sekundární relay s vlastním nenulovým `service_key` odlišným od primárního klíče i kanonické adresy `host:port`; podporuje i cold-start failover při síťovém výpadku primárního `compat`) |
| stav a politika | `status()` → `DeviceStatus` (včetně `active_relay`, 6stavového `gateway_state` a `invisible`); `selfUserKey()` → `Result<crypto::P256PublicKey>` a `profileCreated()` → `bool` (viz [Klíč vlastního účtu a první spuštění](#klíč-vlastního-účtu-a-první-spuštění)); `logger()` – logger událostí protokolu; `setSetting(key, value)` → `Status` (`name`, `device_class`, `role`, `relay`, `realm`, `log.level`, `language`, `proxy`, `direct`, `connection.user_disconnected`); `signedDeviceList()` (od 10400); `setInvisible(bool)` / `invisible()`; `setRevocationCallback(cb)` (vyvoláno po okamžitém uzavření relací odvolaných zařízení); `setContactPeers(peers)` / `contactPeers()` (thread-safe registr ověřených zařízení cizích kontaktů `ContactPeer`); `setPrimaryServiceKeyPin(pin)` / `primaryServiceKeyPin()`; `setSecondaryRelay(endpoint)` → `Status` / `secondaryRelay()`; `deleteHardwareKeys()` |
| spojení | `connect()`, `waitConnected(timeout_ms)`, `disconnect()`, `reconnectNow()`, `waitEvents(timeout_ms)` |
| registrace | `setOwnDeviceName(name)` (od 10500: jméno tohoto zařízení před registrací / přidáním, jen profil bez účtu; uloží nastavení `name` a běžícímu spojení ho předá – na rozdíl od `setSetting("name")` i za běžícího spojení; jméno 1–64 B UTF-8 bez řídicích znaků; aktuální hodnota `status().settings.name`; stejné jméno = nic (kromě případu po chybě `hello`, viz níže); odmítnutí hned (`InvalidArgument`) jméno nemění; když ho spojení odmítne, nastavení se vrátí; když spojení právě skončilo, jméno zůstává a ponese ho příští spojení (bez chyby); úspěšná změna za spojení pošle nové `hello`, takže přijde znovu `Connected`; skončí-li to `hello` chybou (`OperationFailed` s `operation = "hello"`), jméno zůstává, ale `registerAccount` / `requestDeviceAdd` skončí `InvalidArgument`, dokud se `setOwnDeviceName` nezavolá znovu – i se stejným jménem pošle nové `hello`; chyby `InvalidArgument` (účet, neplatné jméno, registrace / přidání běží – i přes výpadek spojení –, `hello` je na cestě), `Io` (zápis profilu); známé omezení: po `disconnect()` Device rozběhnutou registraci / přidání nezná (pozná ji až z dalšího `hello`), jméno tedy přijme a relay ji dál drží pod jménem z žádosti – stejně jako dřív `setSetting("name")` bez spojení), `registerAccount(email)`, `completeRegistration(totp_code)`, `cancelRegistration()` |
| přidání tohoto zařízení | `requestDeviceAdd(email)`, `confirmDeviceAdd(totp_code)`, `confirmPairingCode()`, `discardDeviceAdd()` |
| schválení jiného zařízení | `pendingRequests()`, `approveDeviceAdd(pairing_id)`, `rejectDeviceAdd(pairing_id)` |
| zařízení účtu | `devices()`, `rename(device_id, name)`, `revoke(device_id)`, `resetAccount()`, `forgetServiceKey()` |
| pozvánky, kontakty a skupiny | `createInvite(handle, box)`, `cancelInvite(handle)`, `fetchInvite(handle)`, `acceptInvite(handle, box)`, `completeInvite(handle)`, verze 3: `completeInvite(handle, result_box)` (box výsledku 1–256 B, [invite-notices](../ap/invite-notices.md)), `rejectInvite(handle)`, `queryInviteStatus(handle)`, `removeContact(peer_user_id)`, `syncGroupEdges(group_id, member_user_ids, remove)`; box pozvánky (`createInvite`, `acceptInvite`) max. 16 KiB; vše vrací `Status` |
| relace | `connectTo(device_id, application, timeout_ms)` a `connectTo(device_id, application, timeout_ms, ConnectFailure& failure)` (verze 2: typovaný důvod, viz níže), `connectTo(…, ConnectFailure& failure, uint32_t& retry_after)` (od 10900: navíc sekundy, po které relay žádá další spojení nezkoušet; viz [mailbox.md](../ap/mailbox.md#typovaný-peer_offline-z-connectto)), `acceptIncoming(session_id)`, `rejectIncoming(session_id)`, `pendingIncoming()`, `sessions()`, `traffic()` (bajty po zařízeních od otevření, i ze skončených relací), `directPath(device_id)` / `directPaths()` (poslední známý stav přímé cesty P2P vs. relay k zařízením) |

Návratové typy: operace bez hodnoty vracejí `Status` (= `ithaca::Error` z `<ithaca/core/result.h>`:
`ok()`, `code` typu `ErrorCode`, `message` – anglický text pro log); `Device::open` vrací
`Result<std::unique_ptr<Device>>` (`ok()`, `value()` / `take()`, při chybě `error()` → `const Error&`).
Párovací metody `approveDeviceAdd`, `rejectDeviceAdd`, `claimDeviceAdd`, `verifyPairingQr`,
`confirmPairingSas` i `connect`, `waitConnected` a `setSetting` vracejí `Status`; `waitEvents(timeout_ms)`
vrací `std::vector<Event>` a `pendingRequests()` `std::vector<PendingRequest>`.

Chyby operací: `Io` = řídicí spojení není otevřené, `InvalidArgument` = stav nebo parametr,
`NotFound` = neznámé zařízení / cíl je offline (žádosti o přidání: neznámé `pairing_id` = `InvalidArgument`; metody verze 2 – `claimDeviceAdd`, `verifyPairingQr`, `confirmPairingSas` a `approveDeviceAdd` žádosti se závazkem – hlásí neznámé `pairing_id` jako `InvalidArgument`), `Busy`, `Timeout`. Výsledek, který
přijde až od relay, je událost (`OperationFailed` nese jméno operace a chybový kód protokolu,
např. `bad_code` – uživatel smí kód zadat znovu).

`DeviceStatus` (snímek pro kartu Stav): `directory`, `version`, `device_id`, `key_store`,
`settings`, `registration` (`unregistered` · `registered` · `lost`), `user_id`, `safety_code`
(otisk účtu), `device_list_version`, `device_count`, `service_pin` (relay, klíč, otisk), `started`,
`link`, `connected`, `gateway_state` (`unconfigured` · `connecting` · `connected_primary` · `connected_secondary` · `offline_retrying` · `pin_mismatch_mitm`), `invisible`, `attempt`, `close_reason`, `pending` (rozpracovaná operace) a `pairing_code`.

**Zero-TOFU přes DNS (doplněk S19 bod 20).** `Options::verify_dns_pin = true` (výchozí `false` =
chování beze změny): bez `primary_service_key_pin` zjistí `connect()` klíč relay ze záznamu TXT
`_ap.<doména relay>` ([ap_connection](ap_connection.md#pin-klíče-relay-z-dns-txt-dns_pinh)).
`Options::dns_pin_resolver` (typ `connection::DnsPinResolver` = `std::function<DnsPinLookup(std::string_view host)>`)
dotaz nahradí (testy, vlastní resolver); volá se z vlákna, které volá `connect()`. Pin = připnutý
klíč služby relay; primární relay = relay z nastavení `relay` (ne záložní `secondary_relay`).
Výsledek posledního dotazu je v C++ `DeviceStatus::dns_pin_status` (`std::optional<DnsPinStatus>`,
`nullopt` = nedotazováno), v Pythonu `dev.status().dns_pin` (text `"found"`, `"not_found"`, … nebo `None`).
`connect()` s `ok()` znamená zahájené spojení; dokončení hlásí `waitConnected(ms)` a `status()`.

| Výsledek DNS | Pin v profilu | `connect()` |
|---|---|---|
| `Found` | není | klíč z DNS je pin; neshoda s `compat` = `VerificationFailed`, nic se neuloží; shoda = klíč se uloží |
| `Found` | je, jiný než v DNS | `VerificationFailed` (uložený pin se nepřepíše; změnu klíče potvrdí uživatel `forgetServiceKey()`) |
| `NotFound`, `SkippedLocal` | není | `NotFound` (žádné TOFU) |
| `Unavailable` | není | `Io` (zde znamená: dotaz DNS se nepodařil) |
| `NotFound`, `SkippedLocal`, `Unavailable` | je | použije uložený pin |
| `InvalidRecord` | je i není | `VerificationFailed` (záznam může být podvržený) |

`DeviceStatus` navíc: `pin_source` (`none` · `manual` · `dns_txt` · `dns_txt_dnssec` · `stored` ·
`tofu` – odkud byl klíč při posledním `connect()`), `primary_pin_mismatch` (klíč **primárního** relay
nesouhlasil s pinem; trvá jako `pin_mismatch_mitm`) a `dns_pin_status` (výsledek posledního dotazu,
`nullopt` = nedotazováno). Změna klíče relay: provozovatel změní záznam TXT, uživatel zavolá
`forgetServiceKey()`.

```cpp
#include <ithaca/ap/device/device.h>

using namespace ithaca::ap;

ithaca::Status connectWithDnsPin(const std::string& profile_dir) {
    device::Device::Options options;
    options.directory = profile_dir;
    options.verify_dns_pin = true;
    auto opened = device::Device::open(std::move(options));
    if (!opened.ok()) return opened.error();
    return opened.value()->connect();   // NotFound / Io / VerificationFailed viz tabulka
}
```

Chybu `connect()` v C++ čtěte z vráceného `Status`: `status.code` (`ErrorCode::NotFound`, `Io`,
`VerificationFailed`) a `status.message`.

```python
from ithaca import ap

with ap.Device(profile_dir, verify_dns_pin=True) as dev:
    dev.set_setting("relay", "relay.example.org")
    try:
        dev.connect()
    except ap.VerificationFailedError:  # klíč relay nesouhlasí se záznamem DNS
        print("podvržený relay?", dev.status().primary_pin_mismatch)
    except ap.ApError as error:         # error.name == "NotFound" (záznam není) nebo "Io" (DNS nedostupné)
        print("pin nelze ověřit:", error.name, dev.status().dns_pin)
    else:
        print(dev.status().pin_source)  # "dns_txt" nebo "dns_txt_dnssec"
```

Klíče zařízení v úložišti OS místo souboru `ap.device_keys`: `Options::device_keys` =
`crypto::PlatformDeviceKeys::open(...)` a `external_key_store_name` = `storeKind()`
([crypto_platform](crypto_platform.md)); v C API a Pythonu volba `"key_store": "platform"`.

Při neshodě připnutého `service_key` (v odpovědi `compat` nebo při Noise NK handshaku) přejde zařízení do trvalého bezpečnostního stavu `GatewayState::PinMismatchMitm`, zastaví automatické pokusy o opětovné připojení k podezřelému koncovému bodu a drží tento stav až do explicitního zásahu volajícího (`setPrimaryServiceKeyPin`, `setSecondaryRelay`, `forgetServiceKey` nebo `disconnect`). Při lokálním `revoke()`, příchozím `DevicesChanged` i `AccountLost` fasáda okamžitě uzavře všechny aktivní `Session` (včetně přímých P2P UDP/KCP spojení) patřící odebraným zařízením a vyvolá `revocation_callback`.

`DeviceRecord` (`devices()`): `device_id`, `name`, `device_class`, `added_at`, `this_device`,
`signing_key` (65 B P-256), `key_agreement_key` (65 B P-256) a `key_agreement_signature` (64 B
podpis `ap-ka/2`) – z podepsaného seznamu, **ověřeno**; `status_known`, `online`, `info`,
`recent_addresses` – od relay, **neověřeno**. V C API (`ap_device_devices`, od `AP_API_VERSION`
11400) jsou tato tři klíčová pole vrácena jako hex malými písmeny a balíček Pythonu `ithaca.ap` je
automaticky dekóduje na `bytes`.

`application` je jméno aplikace nad relací podle schématu zpráv: `[a-z][a-z0-9]{0,31}`.

### Klíč vlastního účtu a první spuštění

Dvě metody bez spojení (blokují jen krátce na zámku objektu, smí je volat libovolné vlákno):

| C++ (`Device`) | C (od `AP_API_VERSION` 10300) | Python (`ap.Device`) | Vrací | Chyba |
|---|---|---|---|---|
| `Result<crypto::P256PublicKey> selfUserKey() const` | `int32_t ap_device_self_user_key(const ap_device*, ap_buffer* out_key)` | `self_user_key() -> bytes` | veřejný klíč uživatele (účtu): 65 B, P-256 nekomprimovaný bod `0x04 ‖ X ‖ Y` | `NotFound` / `AP_NOT_FOUND` / `ap.NotFoundError`: profil účet nemá |
| `bool profileCreated() const noexcept` | `int32_t ap_device_profile_created(const ap_device*, int32_t* out_created)` | `profile_created() -> bool` | `true` = profil založilo toto otevření (`Device::open`), `false` = profil už existoval (s `Options::create = false` vždy `false`: chybějící profil pak `open` odmítne chybou `NotFound`) | žádná (v C jen `AP_INVALID_ARGUMENT` pro NULL) |

- **`selfUserKey()`** dává klíč, ze kterého aplikace sestaví bezpečnostní kód kontaktu (například
  při ověření kontaktu tváří v tvář). Jak kód kontaktu poskládá, určuje aplikace; knihovna dává jen
  vstup. Otisk tohoto klíče je `DeviceStatus::safety_code` (kód bezpečnosti účtu, 32 B – otisk
  vlastního klíče účtu, ne bezpečnostní kód kontaktu, který porovnávají dvě strany):
  `secure::userKeyFingerprint(key)` z `<ithaca/ap/secure/fingerprint.h>`, v Pythonu
  `ithaca.ap.core.fingerprint("user", key)`. Klíč je veřejný, není to tajemství – smí se zobrazit
  i předat kontaktu. Typ `crypto::P256PublicKey` je `std::array<uint8_t, 65>`
  (`<ithaca/crypto/p256.h>`, vkládá ho už `device.h`); na bajty jde přes `data()` / `size()` nebo
  `std::vector<uint8_t>(key.begin(), key.end())`; hex text dá `ithaca::ap::codec::toHexLower(key)`
  z `<ithaca/ap/codec/text.h>` ([ap_codec](ap_codec.md)), v Pythonu `key.hex()`. Jak a komu klíč aplikace pošle (zpráva kontaktu,
  QR, …), je věc aplikace – knihovna žádnou funkci „odeslat kontaktu“ nemá.
- **Pole stavu, která s klíčem souvisejí** (`status()` vrací snímek, volá se kdykoli):

  | Pole | C++ (`DeviceStatus`) | Python (`dev.status()`) | C (JSON z `ap_device_status`) |
  |---|---|---|---|
  | stav účtu | `registration` typu `profile::RegistrationState` (výčet `Unregistered` · `Registered` · `Lost`, `<ithaca/ap/profile/profile.h>`); text dá `const char* ithaca::ap::profile::registrationStateName(RegistrationState) noexcept` (statický text, neuvolňuje se) | `str`: `"unregistered"` · `"registered"` · `"lost"` | `"registration"`: tytéž texty |
  | otisk účtu | `safety_code` typu `std::optional<secure::Fingerprint>`; `std::nullopt` = účet není | `bytes` (32 B), klíč chybí, když účet není (`"safety_code" in st`) | `"safety_code"`: 64 hex znaků malými písmeny; chybí, když účet není |

  Shoda v C++: `st.safety_code.has_value() && *st.safety_code == fingerprint` (`Fingerprint` je
  `std::array`, porovnává se `==`); v Pythonu `st.get("safety_code") == core.fingerprint("user", key)`.
  Python `dev.status()` vrací slovník (`dict`), jehož pole jdou číst i jako atributy:
  `st.registration` i `st["registration"]` platí; chybějící pole (`safety_code` bez účtu) vyhodí
  u atributu `AttributeError`, proto je pro ně bezpečné `st.get("safety_code")`.
  Python `core.fingerprint("user", key: bytes) -> bytes` (32 B) a
  `core.fingerprint_text(value: bytes, form: str = "display") -> str` (`form` = `"display"` · `"hex"` · `"short"`).
- **Složka profilu:** prázdná (C++ `Options::directory`, C `"profile": ""` nebo bez klíče, Python
  `ap.Device()` bez argumentu nebo `ap.Device("")`; první poziční argument je složka profilu) = `ITHACA_CONFIG_DIR`, jinak výchozí složka aplikace.
  Stav `lost` rozliší C++ `st.registration == profile::RegistrationState::Lost`, Python
  `st.registration == "lost"`.
- **Pomocné funkce otisku** (`<ithaca/ap/secure/fingerprint.h>`, jmenný prostor `ithaca::ap::secure`):
  `Result<Fingerprint> userKeyFingerprint(const crypto::P256PublicKey&)` – chyba jen pro klíč, který
  není bodem křivky (u klíče z `selfUserKey()` nenastane, přesto ji kontrolujte);
  `std::string fingerprintDisplay(const Fingerprint&)` – 64 hex znaků ve 4 řádcích po 4 skupinách.
  `Fingerprint` je 32 B pole (`std::array<uint8_t, 32>`). `Result<T>`: `ok()`, `value()` (i na
  `const Result`), `error()` → `Error` s `code` (`ErrorCode`) a `message`.
- **Kdy klíč je:** po `RegistrationCompleted` (registrace) i po `DeviceAddCompleted` (přidání
  zařízení do existujícího účtu); v obou případech je pak `registration == registered`.
- **Kdy klíč není:** dokud registrace (`RegistrationCompleted`) nebo přidání zařízení
  (`DeviceAddCompleted`) neskončilo, a po `resetAccount()`. Pak metoda vrací chybu `NotFound`,
  nikdy prázdný ani nulový klíč. Ve stavu `lost` (`status().registration`) klíč dál vrací: účet
  je v profilu, jen ho relay už nezná (zařízení bylo odvoláno nebo účet založen znovu). Knihovna
  předání klíče v `lost` nebrání; aplikace má stav číst z `status()` (tabulka níže), uživatele
  upozornit a klíč kontaktům nepředávat, dokud zařízení znovu nezaregistruje nebo nepřidá.
- **`profileCreated()`** rozliší první spuštění (uvítací obrazovka) od dalšího. Hodnota se během
  života objektu nemění; nové otevření téhož profilu vrátí `false`. Je to **jiná otázka než účet**:
  profil bez účtu (`status().registration == unregistered`, `selfUserKey()` = `NotFound`) může být
  i starý, např. po přerušené registraci. Nabídku registrace řiďte stavem účtu, ne tímto příznakem.
  Příznak se nikam neukládá: když aplikace skončí dřív, než uvítání ukáže, další start už vrátí
  `false`. Knihovna příznak „uvítáno“ neřeší a do profilu nic takového nepíše; potřebuje-li ho
  aplikace, uloží si ho do vlastního nastavení (soubor z `util::configFile`, [util.md](util.md)).
  Pořadí volí aplikace: zápis **před** ukázáním = uvítání nejvýš jednou (po pádu se může
  nezobrazit), zápis **po** ukázání = aspoň jednou (po pádu se může zopakovat). Na
  `profileCreated()` se pak spoléhat netřeba; slouží tam, kde stačí „profil je nový“.
- **Python:** `ap.NotFoundError` je podtřída `ap.ApError` (všechny chyby knihovny jsou `ApError`
  s atributy `name` a `message`). Konstruktor `ap.Device(...)` při chybě profilu vyhodí `ApError`
  (`name` = `"Busy"`, `"Io"`, `"Format"`, …); `self_user_key()` vyhodí `NotFoundError`, když účet není.
- **C:** stav `lost` se pozná z `"registration"` v JSON z `ap_device_status`; otisk spočítá
  `ap_fingerprint("user", key, 65, &out)` – viz [ap_c.md – Obsah verze 10300](ap_c.md#obsah-verze-10300).

```cpp
#include <ithaca/ap/device/device.h>
#include <ithaca/ap/secure/fingerprint.h>

#include <cstdio>
#include <memory>
#include <string>

using namespace ithaca;
using namespace ithaca::ap;

// Vypise, zda jde o prvni spusteni, a klic uctu s jeho otiskem.
Status showOwnAccount(const std::string& profile_dir) {
    device::Device::Options options;
    options.directory = profile_dir;
    Result<std::unique_ptr<device::Device>> opened = device::Device::open(std::move(options));
    if (!opened.ok()) return opened.error();                 // Busy, Io, Format ...
    device::Device& me = *opened.value();

    if (me.profileCreated()) std::printf("prvni spusteni\n");

    const Result<crypto::P256PublicKey> key = me.selfUserKey();
    if (!key.ok()) {
        if (key.error().code == ErrorCode::NotFound) return okStatus();   // ucet jeste neni
        return key.error();
    }
    const Result<secure::Fingerprint> code = secure::userKeyFingerprint(key.value());
    if (!code.ok()) return code.error();
    std::printf("klic %zu B, kod bezpecnosti:\n%s\n", key.value().size(),
                secure::fingerprintDisplay(code.value()).c_str());
    return okStatus();
}
```

```python
from ithaca import ap
from ithaca.ap import core

with ap.Device("/tmp/profil") as dev:
    if dev.profile_created():
        print("první spuštění")
    try:
        key = dev.self_user_key()               # bytes, 65 B, key[0] == 0x04
    except ap.NotFoundError:
        key = None                              # účet ještě není (registrace / přidání)
    if key is not None:
        safety = core.fingerprint("user", key)  # == dev.status().safety_code
        print(core.fingerprint_text(safety))
```

C: viz [ap_c.md – Obsah verze 10300](ap_c.md#obsah-verze-10300) (buffer uvolní `ap_buffer_free`).

### Seznam zařízení účtu, id vlastní žádosti, id odmítnutého požadavku, volba „zůstat odpojen“ (od 10400)

Doplňky (jen přidávají, `AP_API_VERSION` 10400). Žádný nepotřebuje spojení a žádný nenese tajemství. Navíc události `device_add_completed` a `device_add_ended` nesou `pairing_id` žádosti, která skončila (C++ pole `control::Id16 pairing_id`; Python `bytes`). Vyplněné vždy, kromě konce žádosti, kterou relay ještě nepřijal (od 11100: výpadek spojení před `device_add_started`, nuly).
Typy: `control::Id16` = `std::array<uint8_t, 16>`, `control::DeviceId` = `std::array<uint8_t, 32>`
(`<ithaca/ap/control/messages.h>`, vkládá ho `device.h`). Události se čtou frontou `waitEvents(timeout_ms)`
jako `device::Event` (`std::variant`, viz [Události](#události-waitevents)); v Pythonu `dev.wait_events()`
dává objekty s atributy podle sloupce Pole. Vlastní `device_id` je `status().device_id`. Zda knihovna
doplňky má, zjistí aplikace v C z `ap_api_version() >= 10400`, v Pythonu z `ithaca.ap.core.API_VERSION >= 10400` (tatáž hodnota); v C++ je dává hlavička, se
kterou se překládá. Chyby a `Result` / `Status`: viz [core](core.md) (`ok()`, `value()`, `error()`,
`ithaca::makeError(code, text)`, `okStatus()`). Python: `ap.NotFoundError`, `ap.InvalidArgumentError`
(potomci `ap.ApError`).

| C++ | C | Python | Co dává |
|---|---|---|---|
| `Result<std::vector<uint8_t>> Device::signedDeviceList() const` | `int32_t ap_device_signed_device_list(const ap_device*, ap_buffer* out_list)` | `signed_device_list() -> bytes` | bajty drženého podepsaného seznamu zařízení účtu, přesně jak je uložil profil. Chyba `NotFound` / `AP_NOT_FOUND` / `ap.NotFoundError` = profil účet nemá. |
| `DeviceStatus::pairing_id` (`std::optional<control::Id16>`) | `"pairing_id"` v `ap_device_status` (hex, nebo `null`) | `status().pairing_id` (`bytes` nebo `None`) | nové zařízení (B): id vlastní rozpracované žádosti o přidání, od `device_add_started` do konce žádosti (`status().pending` je některé z `device_add_waiting_code` – čeká se na kód TOTP, `device_add_waiting_pairing` – čeká se na porovnání kódu, `device_add_waiting_approval` – čeká se na schválení na A; výčet `device::PendingOperation`). Po restartu je prázdné do připojení; relay pak v odpovědi na úvodní zprávu spojení (`hello`) pošle rozpracovanou žádost a pole se doplní. Jinak prázdné. |
| `OperationFailed::id` (`std::vector<uint8_t>`; ostatní pole: `std::string operation`, `std::string error`, `uint32_t retry_after`; od 10500 `bool remove` – jen u `group_edges_sync`; odmítnutý požadavek relay neprovedl a aplikace ho může zopakovat) | `"request_ref"` v události `operation_failed` (hex, `""` = bez id) | `event.request_ref` (`bytes`) | id odmítnutého požadavku, podle kterého aplikace spáruje odmítnutí se svým požadavkem (viz níže). |
| nastavení `connection.user_disconnected` (`setSetting(key, value)` → `Status`; čtení `status().settings.user_disconnected`, `bool`) | `ap_device_set_setting(dev, "connection.user_disconnected", "true")`; čtení: klíč v objektu `"settings"` JSON z `ap_device_status` | `set_setting(key, value)`; čtení `status().settings["connection.user_disconnected"]` (`bool`) | volba aplikace „uživatel se ručně odpojil“: `"true"` nebo `"false"` (výchozí), jiná hodnota `InvalidArgument`. Uloží se do profilu, takže přežije restart. Mění se i za běžícího spojení. |

**Jak přečíst seznam:** `identity::decodeSignedDeviceList(bytes)` dá `list_bytes` a podpis.
`identity::parseDeviceList(list_bytes)` pak dá `DeviceList` se zařízeními (`<ithaca/ap/identity/device_list.h>`,
[ap_identity](ap_identity.md)). `identity::DeviceEntry`: `std::string name`, `uint64_t added_at`,
`control::DeviceId device_id`, `crypto::P256PublicKey signing_key` (`std::array<uint8_t, 65>`),
`identity::DeviceClass device_class`, `crypto::P256PublicKey key_agreement_key`,
`crypto::P256Signature key_agreement_signature`. Python `core.describe_device_list(bytes)` vrací
záznam s klíči `version`, `list_hash`, `previous_list_hash`, `user_id`, `realm`, `issued_at` a
`devices` (seznam záznamů `device_id`, `name`, `device_class`, `added_at`, `signing_key`,
`key_agreement_key`; bajtová pole jako `bytes`). `decodeSignedDeviceList`, `parseDeviceList` ani
`describe_device_list` podpis seznamu neověřují; u `signedDeviceList()` to není potřeba, profil
přijímá jen seznam ověřený klíčem účtu. Toto zařízení v seznamu najdete porovnáním
`entry.device_id == status().device_id`. **Pro seznam zařízení včetně jejich ověřených klíčů**
(`signing_key`, `key_agreement_key`, `key_agreement_signature`) stačí přímo `devices()` (`DeviceRecord`);
`signedDeviceList()` slouží pro předání surového podepsaného seznamu dál (např. kontaktu v pozvánce).
Podpis seznamu klíčem účtu (`selfUserKey()`) knihovna ověřila už při přijetí. Po každé nové verzi
(událost `devices_changed`) vrací metoda nový obsah. Typické použití: aplikace pošle seznam kontaktu
(v pozvánce) a z něj bere klíče vlastních zařízení.

**Co je v `id` odmítnutého požadavku** (stejné jako `control::OperationFailed::id`):

| Operace (`operation`) | `id` |
|---|---|
| `register_confirm`, `register_cancel` | `registration_id` (16 B) |
| `device_add_*` kromě `device_add_request` | `pairing_id` (16 B) |
| `connect`, `mailbox_put` | `target_device_id` (32 B) |
| `mailbox_ack` | zřetězená 16B id položek |
| `invite_*` | handle pozvánky (8 B); verze 3 (od 10500): `completeInvite(handle, box)` přiloží box výsledku (1–256 B), který příjemce dostane v `invite_result` / `invite_status` (pole `box`, jen u `done`) – [invite-notices](../ap/invite-notices.md) |
| `group_edges_sync` | bajty textu `group_id` |
| `contact_remove` | bajty textu `peer_user_id` |
| `register`, `device_add_request`, `hello`, `mailbox_fetch`, `push_*` | prázdné |

**Volba `connection.user_disconnected`:** knihovna ji jen ukládá – nastavení spojení **neodpojí** ani
nepřipojí a `connect()` ji nekontroluje. Odpojení a připojení dělají `disconnect()` / `connect()`
(C++ `void disconnect()`, `Status connect()`; Python `dev.disconnect()`, `dev.connect()`).
Rozhoduje aplikace: typicky při ručním odpojení nastaví `"true"` a zavolá `disconnect()`, při ručním
připojení nastaví `"false"` a zavolá `connect()`. Když `connect()` / `waitConnected()` selže, volbu
nechte `"false"` (uživatel se připojit chtěl; `connect()` dál zkouší spojení sám, `waitConnected`
jen přestane čekat). Při buzení z pozadí (push) se pak podle volby nepřipojí, ani po restartu
procesu. Jiná hodnota než `"true"` / `"false"` = `InvalidArgument`
(Python `ap.InvalidArgumentError`).

**Párování podle id:** aplikace si při odeslání požadavku zapamatuje jeho id (handle pozvánky,
`target_device_id`, `pairing_id` …) a `request_ref` z `operation_failed` porovná s ním. Požadavky
s prázdným id (`register`, `device_add_request`, `hello`, `mailbox_fetch`, `push_*`) jsou vždy nejvýš
jeden rozpracovaný stejného druhu, takže se párují jménem `operation`. Nové zařízení B si `pairing_id`
ukládat nemusí: za běhu ho má ve `status().pairing_id` a konec žádosti nese `pairing_id` přímo
v události (`device_add_ended` i `commitment_lost` hned po restartu, kdy `status().pairing_id` už je
prázdné). Výpadek spojení za běhu i `disconnect()` (od 11100): rozpracované přidání skončí hned při konci spojení
(`device_add_ended` s `commitment_lost` ve frontě před `connection_changed` s `connected` false), i když
relay na žádost ještě neodpověděl (pak `pairing_id` nuly); po novém připojení se žádný další konec téhož
přidání nehlásí (ani `rejected` z odpovědi na `hello`; totéž = stejné `pairing_id`, nebo nuly); konec jiné
žádosti se hlásí. Jen protokol verze 2 a vyšší; ve verzi 1 žádost po
výpadku pokračuje.
Po restartu B rozhodne první `connected` (`device::Connected`). Pořadí je pevné: `status().pairing_id`
je doplněné už ve chvíli, kdy je `connected` ve frontě; je-li vyplněné, žádost pokračuje. Skončila-li
žádost za výpadku (`commitment_lost`, `rejected`), knihovna zařadí `device_add_ended` do fronty
**hned za** `connected` při zpracování téže odpovědi relay – bez čekání a bez časového limitu. Když
tedy fronta za `connected` nic takového nenese, žádost neběží. Události jsou typy ve jmenném
prostoru `ithaca::ap::device` (`device::OperationFailed`, `device::DeviceAddEnded` s polem
`std::string reason`, `device::DeviceAddCompleted`, `device::Connected`, `device::DeviceStatus`). Události `device_add_completed` / `device_add_ended` dostává jen nové
zařízení B (A dostane `device_add_resolved`). Porovnání `OperationFailed::id` s `control::Id16`:
`std::equal(id.begin(), id.end(), pairing_id.begin(), pairing_id.end())`. Co znamená který `reason`, popisuje tabulka událostí níže a [pairing.md](../ap/pairing.md).
Strana A zná `pairing_id` z `device_add_requested` / `pendingRequests()` a sama ho předává do
`claimDeviceAdd(pairing_id)`, `approveDeviceAdd(pairing_id)` atd.

```cpp
#include <ithaca/ap/device/device.h>
#include <ithaca/ap/identity/device_list.h>

#include <cstdio>

using namespace ithaca;
using namespace ithaca::ap;

// Vypise vlastni zarizeni uctu ze drzeneho seznamu a zapamatuje rucni odpojeni.
Status listOwnDevices(device::Device& me) {
    const Result<std::vector<uint8_t>> held = me.signedDeviceList();
    if (!held.ok()) return held.error();                     // NotFound = ucet jeste neni
    const Result<identity::SignedDeviceList> signed_list = identity::decodeSignedDeviceList(held.value());
    if (!signed_list.ok()) return signed_list.error();
    const Result<identity::DeviceList> list = identity::parseDeviceList(signed_list.value().list_bytes);
    if (!list.ok()) return list.error();
    for (const identity::DeviceEntry& entry : list.value().devices) {
        std::printf("%s: klic pro sifrovani %zu B\n", entry.name.c_str(), entry.key_agreement_key.size());
    }
    // Uzivatel kliknul "Odpojit": volba prezije restart, aplikace se pak z pozadi nepripoji.
    const Status stored = me.setSetting("connection.user_disconnected", "true");
    if (!stored.ok()) return stored;
    me.disconnect();
    return okStatus();
}
```

```python
import sys
from ithaca import ap
from ithaca.ap import core

with ap.Device(sys.argv[1] if len(sys.argv) > 1 else "/tmp/profil") as dev:
    try:
        held = dev.signed_device_list()         # bytes
        listing = core.describe_device_list(held)   # dict: "version", "user_id", "devices": [...] (podpis neověřuje)
    except ap.NotFoundError:
        held = None                             # účet ještě není
    dev.set_setting("connection.user_disconnected", "true")   # ruční odpojení, přežije restart
    dev.disconnect()
    stay_offline = dev.status().settings["connection.user_disconnected"]   # True
    pairing_id = dev.status().pairing_id        # None mimo rozpracované přidání tohoto zařízení
```

### Verze 2: QR a krátký kód, schránka, push, typovaný `peer_offline`

`Options::protocol_versions = {1, 2}` (výchozí `{1}`); vyjednaná verze je v
`DeviceStatus::protocol_version`. Bez ní vrací nové metody `Unsupported`.
Průvodci s příklady v C++ a Pythonu: [`../ap/pairing.md`](../ap/pairing.md) (kap. 5.1),
[`../ap/mailbox.md`](../ap/mailbox.md) (kap. 3).

| Skupina | Metody | Události |
|---|---|---|
| párování – schvalující počítač | `claimDeviceAdd(pairing_id)`, `verifyPairingQr(pairing_id, qr_text)`, `confirmPairingSas(pairing_id)`; `approveDeviceAdd` až po `pairing_sas_ready` a po ověřeném QR nebo `confirmPairingSas` | `pairing_sas_ready`, `pairing_commit_mismatch`, `device_add_claimed_elsewhere` |
| párování – nové zařízení | beze změny; `confirmPairingCode()` až po `pairing_sas_ready` | `pairing_code_ready` (+ `pairing_qr`), `pairing_sas_ready`, `device_add_ended` (+ důvod `commitment_lost`) |
| push | `registerPush(platform, token)`, `unregisterPush()` | `push_registered`, `push_unregistered` |
| schránka | `putMailbox(target, box, expires_in = 604800)`, `fetchMailbox(max_items = 64)`, `ackMailbox(item_ids)` | `mailbox_stored`, `mailbox_fetched`, `mailbox_acked`, `mailbox_available` |
| zapečetění boxu | `sealToDevice(target, plaintext, aad)` (klíč cíle ze seznamu účtu / kontaktu; `key_agreement_signature` cíle musí platit pro jeho účet – ap-ka/2, viz [Verze 4](#verze-4-přidání-zařízení-vázané-na-účet)), `openFromDevice(sealed, aad)` (klíče profilu); bez spojení, `const` | – |
| relace | `connectTo(device_id, application, timeout_ms, ConnectFailure& failure)` | – |

#### Párování verze 2 – posloupnost na schvalujícím zařízení

1. `device_add_requested` s `commitment == true` – zapamatovat `pairing_id`, nic neotevírat.
2. Uživatel naskenuje QR nového zařízení → `verifyPairingQr(pairing_id, text)` (shoda = `ok()`),
   nebo zvolí cestu bez kamery. V obou případech pak `claimDeviceAdd(pairing_id)`. Když
   `verifyPairingQr` vrátí `VerificationFailed` (podvrh), aplikace sama zavolá `rejectDeviceAdd` –
   knihovna žádost jen zablokuje pro schválení. Každý vrácený `Status` kontrolujte (`if (!s.ok())`).
3. `pairing_sas_ready` s `approver == true` – zobrazit 6 číslic (`secure::pairingSasDisplay`).
4. Po ověřeném QR rovnou `approveDeviceAdd(pairing_id)`; bez QR až když uživatel potvrdí shodu kódů:
   `confirmPairingSas(pairing_id)` a pak `approveDeviceAdd(pairing_id)`. Neshoda = `rejectDeviceAdd`.
   **Opakování:** `confirmPairingSas` je idempotentní. Odmítne-li relay schválení dočasně
   (`operation_failed`, `operation == "device_add_approve"`, `unavailable` / `throttled`),
   `approveDeviceAdd` jde na stejném spojení zavolat znovu. `Io` znamená, že spojení neběží; stav
   otevření (otevření, ověřené QR, potvrzený kód) je jen v paměti spojení a **záměrně** s ním zaniká –
   po novém připojení vrátí `confirmPairingSas` i `approveDeviceAdd` `InvalidArgument` a žádost jde
   jen zamítnout nebo nechat vypršet ([`../ap/pairing.md`](../ap/pairing.md), kap. 3).
5. Konec: `device_add_resolved` (nebo `pairing_commit_mismatch` / `device_add_claimed_elsewhere`,
   kdy knihovna žádost ukončila sama).

**Nejvýš jedna otevřená žádost:** `operation_failed` (např. `operation == "device_add_challenge"`)
nenese `pairing_id`, takže aplikace otevírá (`claimDeviceAdd`) vždy jen jednu žádost a chybu
přiřadí jí. Po chybě challenge jde `claimDeviceAdd` pro tutéž žádost zavolat znovu (knihovna pošle
stejné `nonce_a`) – kromě `already_resolved` a `expired`, kdy žádost skončila. Úplný příklad:
[`../ap/pairing.md`](../ap/pairing.md), kap. 5.1.

`DeviceStatus` navíc: `pairing_qr`, `pairing_sas`, `protocol_version`. `PendingRequest` navíc:
`commitment`, `pairing_sas`. Chyby metod jako u ostatních operací (`Io`, `InvalidArgument`,
`Unsupported`); odmítnutí relay = `operation_failed`. Log: viz `pairing.md` kap. 6 a
`mailbox.md` kap. 6 (SAS, nonce, QR, token a obsah boxu se nelogují).

### Verze 4: přidání zařízení vázané na účet

Od `AP_API_VERSION` 10800 jde zařízení přidat **jen s vyjednanou verzí 4**:
`Options::protocol_versions` musí obsahovat 4 (např. `{1, 2, 3, 4}`) a relay ji musí vybrat
(`DeviceStatus::protocol_version == 4`). Verze 4 obsahuje vše z verzí 2 a 3. Nové zařízení podepíše
dohodový klíč až pro účet, do kterého se přidává (ap-ka/2), takže záznam zařízení nejde přenést do
seznamu cizího účtu. Podrobně: [`../ap/pairing.md`](../ap/pairing.md), kap. 3a; automat:
[ap_control](ap_control.md#verze-4-přidání-zařízení-vázané-na-účet).

`AP_API_VERSION` je číslo verze rozhraní knihovny (makro v `ithaca/ap/ap_c.h`, za běhu `ap_api_version()`; „od 10800“ = 10800 a vyšší); nesouvisí s číslem verze řídicích zpráv (1–4) v `protocol_versions`.

- **Bez vyjednané verze 4** (relay vybral 1–3, i když klient 4 nabízí) vrátí `requestDeviceAdd(email)` nového zařízení `Unsupported` (nic se nepošle); relay postavený na knihovně odpoví na starou žádost `version_incompatible`.
- **Schvalující zařízení A** volá stejné metody jako ve verzi 2 (`claimDeviceAdd`, `verifyPairingQr`
  nebo `confirmPairingSas`, `approveDeviceAdd`). `approveDeviceAdd(pairing_id)` ve verzi 4 nejdřív
  pošle novému zařízení účet (podepsaný uživatelským klíčem a zapečetěný pro jeho dohodový klíč);
  **schválení odešle knihovna sama**, až dorazí podpis nového zařízení a platí pro účet A. Výsledek
  je jako dřív `device_add_resolved` (přijde až po zápisu seznamu, ne po prvním volání). Pravidla
  opakování:

  | Situace | Co dělá aplikace |
  |---|---|
  | `approveDeviceAdd` vrátil OK | nic, čeká na `device_add_resolved` |
  | druhé `approveDeviceAdd` před příchodem podpisu | vrátí `InvalidArgument` – nevolat, čekat |
  | `operation_failed`, `operation == "device_add_account"` (relay účet nepřevzal) | smí zavolat `approveDeviceAdd` znovu |
  | `operation_failed`, `operation == "device_add_approve"` (schválení po podpisu nešlo podepsat nebo odeslat) | smí zavolat `approveDeviceAdd` znovu |
  | podpis nového zařízení neplatí pro účet A | knihovna žádost sama zamítne (`device_add_resolved`, `outcome == "rejected"`), do seznamu nic nezapíše |
  | spojení A spadne mezi odesláním účtu a podpisem | stav čekání je jen v paměti; podpis se A nedoručí, žádost na relay vyprší a přidání se začíná znovu |
- **Nové zařízení B** nic nového nevolá (`confirmPairingCode()` jako ve verzi 2). Podepíše dohodový
  klíč jen pro účet, jehož podpis ověří uživatelský klíč účtu A – ten B dostane v odpovědi
  `device_add_confirm` a jeho shodu s A potvrdí krátký kód (SAS) nebo QR; podepisuje podpisovým
  klíčem svého čipu (`DeviceKeys`). Výsledek přijme jen pro tento účet. Jinak přidání skončí `device_add_ended` s `reason == "discarded"` (podrobný důvod
  `account_invalid` · `account_mismatch` · `signed_failed` je v logu `device_add_discarded`). Zahozené přidání nejde dokončit; začíná se novou žádostí.
- **Kontakty:** `setContactPeers(peers)` bere `ContactPeer` (= `control::ContactPeer`) s poli
  `device_id`, `signing_public_key`, `user_fp`, `key_agreement_public_key`, `key_agreement_signature`
  a od 10800 **`realm` a `user_id`** – účet kontaktu z připnutého záznamu kontaktu (nikdy z pole
  zprávy). `sealToDevice` kontaktu ověří `key_agreement_signature` jako ap-ka/2 pro tento účet;
  bez podpisu, `realm` nebo `user_id` vrátí `NotFound` (údaj chybí – kontakt nejde zapečetit,
  aplikace ho musí doplnit), s podpisem pro jiný účet (nebo bez účtu, ap-ka/1) `VerificationFailed`
  (údaj je, ale neplatí – nepoužívat). Kontakty předané před 10800 bez `realm` a `user_id` se
  automaticky nedoplní: aplikace je předá znovu s účtem a podpisem ap-ka/2 z aktuální vizitky
  kontaktu. U zařízení vlastního účtu se podpis ověří pro účet drženého
  seznamu.
- **Starý profil:** uložený seznam zařízení se záznamem bez účtu (ap-ka/1) knihovna nepřijme –
  otevření profilu selže s `VerificationFailed` („profile is damaged … not a valid device list of
  this account“). Zařízení se pak do účtu přidá znovu (nový profil a přidání verze 4).

### Přejmenování a odvolání

`rename` a `revoke` smí jen počítač, který drží uživatelský klíč: podepíše novou verzi seznamu a
pošle ji relay v novém `hello` (`ControlClient::renameDevice` / `revokeDevice`). Relay seznam
uloží, rozešle ostatním a odvolanému zařízení zavře spojení důvodem `revoked`. **Zdrojem pravdy
je relay:** nový seznam se uloží do profilu a ohlásí (`DevicesChanged`) až po potvrzení relay.
Když ho relay nepřevezme (mezitím změna z jiného počítače), přijde `operation_failed` s
`operation = "hello"` a `error = "stale_list"` (`retry_after` = 0); bez odpovědi (konec spojení, 30 s)
`error = "unavailable"` – výsledek není jistý, rozhodne příští `devices_changed`. Potvrzení = `devices_changed`,
po kterém `devices()` odvolané zařízení už neobsahuje (u `rename` nese nové jméno).
Odvolání tedy platí až po potvrzení. Po `operation_failed` s `stale_list` (nebo jiným kódem relay) ho
aplikace nabídne zopakovat hned (`revoke` znovu nad aktuálním seznamem); po `unavailable`: když spojení dál
běží (`status().connected`, vypršela mez 30 s), hned; když skončilo (`operation_failed` pak přijde před
`connection_changed` s `connected = false`), po dalším `connected` (relay hned za ním pošle svůj seznam). Opakování po `unavailable` je bezpečné vždy; před ním se
podívej do `devices()`: zařízení tam už není, resp. nese nové jméno = změna prošla, nic neopakovat;
přijde-li seznam relay až po opakování, skončí opakování `stale_list` a platí `devices()`. Dokud změna čeká na
verdikt, další `rename` / `revoke` skončí `InvalidArgument` (Python `InvalidArgumentError`). `revoke` sám hned zavře relace s odvolávaným zařízením; když relay
odvolání odmítne, zařízení v seznamu zůstává a relace s ním se smí otevřít znovu (nová žádost kterékoli
strany, nic se neobnovuje samo). Pořadí: `operation_failed` přijde před `devices_changed` se seznamem
od relay (ten přijde, jen když se držený seznam změnil). Časové meze a `tick` obsluhuje vlákno `Device`. Odvolané zařízení
dostane událost `AccountLost`, profil přejde do stavu `lost` a relace s ním už neprojdou ověřením
protějšku. **Odvolaný počítač dál zná uživatelský klíč** (design R3) – po odvolání kompromitovaného
počítače je na místě nový účet.

### Události (`waitEvents`)

Typ C++ je člen `device::Event` (`std::variant`) z `<ithaca/ap/device/device.h>`; rozlišení
`std::get_if<device::PairingSasReady>(&event)`, jméno `eventName(event)`. Pole `pairing_id` je
všude `control::Id16` (`std::array<uint8_t, 16>`, porovnatelné a použitelné jako klíč `std::set` /
`std::map`), v Pythonu `bytes` (16 B), v C JSON hex (32 znaků). Ostatní id zařízení jsou
`control::DeviceId` (32 B).

`operation_failed` u `device_add_approve` s chybou `stale_list` (relay mezitím přijal jinou verzi
seznamu zařízení) aplikace obvykle nevidí: knihovna schválení sama znovu podepíše nad novým
seznamem a pošle znovu. Když přesto přijde, žádost skončila – stačí to ukázat a nechat uživatele
začít znovu.

| Událost (`eventName`) | Typ C++ | Kdy | Pole |
|---|---|---|---|
| `connection_changed` | `ConnectionChanged` | stav spojení s relay se změnil | `link`, `connected`, `close_reason`, `detail` |
| `connected` | `Connected` | `hello` vyřízeno | `registered` |
| `account_lost` | `AccountLost` | relay zařízení odvolal nebo účet nezná; profil je `lost` | – |
| `registration_started` | `RegistrationStarted` | relay poslal e-mail | `registration_code` (k porovnání se stránkou), `expires_at` |
| `registration_email_confirmed` | `RegistrationEmailConfirmed` | uživatel potvrdil odkaz – zeptat se na kód z telefonu | `expires_at` |
| `registration_completed` | `RegistrationCompleted` | účet je v profilu | `user_id`, `safety_code` |
| `registration_ended` | `RegistrationEnded` | bez účtu | `reason` (`expired`, `cancelled`) |
| `device_add_started` | `DeviceAddStarted` | žádost je u relay – zeptat se na kód z telefonu | `expires_at`, `pairing_id` (od 11100) |
| `pairing_code_ready` | `PairingCodeReady` | verze 1 (`pairing_qr` prázdné): ukázat párovací kód, po porovnání `confirmPairingCode()`; verze 2: ukázat QR a čekat na `pairing_sas_ready` | `pairing_code`, `pairing_qr`, `pairing_sas` (zde prázdné) |
| `device_add_completed` | `DeviceAddCompleted` | zařízení je v účtu, účet je v profilu | `user_id`, `safety_code`, `pairing_id` (od 10400) |
| `device_add_ended` | `DeviceAddEnded` | bez výsledku | `reason` = `rejected` · `expired` · `discarded` · `commitment_lost` (verze 2); `pairing_id` (od 10400) – i u `commitment_lost` hned po restartu, kdy `status().pairing_id` už je prázdné; nuly, když spojení skončilo dřív, než relay žádost přijal (od 11100); `detail` (od 11200) – důvod zahození z automatu: u `discarded` `not_confirmed` = zrušil uživatel, jiná hodnota = selhání ověření (ukázat jako chybu) |
| `device_add_requested` | `DeviceAddRequested` | jiné zařízení žádá o přidání (jen počítač účtu) | `pairing_id`, `device_name`, `device_class`, `new_device_id`, `client_address`, `expires_at`, `pairing_code`, `replaces_device_id`, verze 2: `commitment`, `pairing_sas` |
| `device_add_resolved` | `DeviceAddResolved` | žádost je vyřízená | `pairing_id`, `outcome`, `by_this_device` |
| `devices_changed` | `DevicesChanged` | seznam nebo stav zařízení se změnil – přečíst `devices()` | `device_list_version` |
| `incoming_session` | `IncomingSession` | jiné zařízení účtu se chce spojit; do 30 s `acceptIncoming` / `rejectIncoming` | `session_id`, `from_device_id`, `from_device_name`, `application` |
| `pairing_sas_ready` | `PairingSasReady` | verze 2: krátký kód je známý (obě strany) | `pairing_id`, `pairing_sas`, `approver` |
| `pairing_commit_mismatch` | `PairingCommitMismatch` | verze 2: závazek nesedí, žádost zamítnuta (A) | `pairing_id`, `new_device_id` |
| `device_add_claimed_elsewhere` | `DeviceAddClaimedElsewhere` | verze 2: žádost otevřelo jiné zařízení | `pairing_id`, `claimed_by_device_id` |
| `pairing_signature_invalid` | `PairingSignatureInvalid` | od 11300, verze 4: podpis dohodového klíče nového zařízení neplatí pro účet tohoto zařízení, žádost zamítnuta (A); aplikace ukáže bezpečnostní upozornění | `pairing_id` |
| `push_registered` / `push_unregistered` | `PushRegistered` / `PushUnregistered` | verze 2: relay přijal / zapomněl token | `platform` / – |
| `mailbox_stored` | `MailboxStored` | verze 2: box je ve schránce cíle | `item_id`, `target_device_id`, `expires_at` |
| `mailbox_fetched` | `MailboxFetched` | verze 2: položky schránky | `items` [`item_id`, `from_device_id`, `box`, `stored_at`, `expires_at`], `more` |
| `mailbox_acked` | `MailboxAcked` | verze 2: položky smazány | `item_ids` |
| `mailbox_available` | `MailboxAvailable` | verze 2: ve schránce čekají položky – `fetchMailbox()` | `pending_items` |
| `invite_fetched` | `InviteFetched` | příjemce pozvánky: box tvůrce (odpověď na `fetchInvite`) | `handle`, `box`, `expires_in`, `peer_user_id` (verze 4, od 11100: účet tvůrce podle relay; aplikace ho porovná s `user_id` seznamu v boxu; ve verzi nižší než 4 prázdné) |
| `invite_request_received` | `InviteRequestReceived` | tvůrce pozvánky: příjemce ji přijal | `handle`, `box`, `expires_in`, `peer_user_id` (verze 4, od 11100: účet příjemce podle relay; jako výše) |
| `invite_result_received` | `InviteResultReceived` | příjemce pozvánky: tvůrce ji dokončil nebo odmítl, nebo vypršela | `handle` (8 B), `outcome` (`done` · `rejected` · `expired`), `box` (verze 3: `std::optional<std::vector<uint8_t>>`, 1–256 B, jen u `done` a jen když ho tvůrce poslal) |
| `invite_status_received` | `InviteStatusReceived` | odpověď na `queryInviteStatus` (záloha, když `invite_result_received` nedošla) | `handle`, `outcome` (`pending` · `done` · `rejected` · `expired`), `expires_in` (s, jen u `pending`), `box` (verze 3, jako výše) |
| `contact_account_reset` | `ContactAccountResetReceived` | verze 3 (od 10500): účet kontaktu si obnovil identitu – neověřené tvrzení relay, kontakt jen označit; může přijít opakovaně ([invite-notices](../ap/invite-notices.md)) | `user_id` |
| `operation_failed` | `OperationFailed` | relay operaci odmítl | `operation`, `error`, `retry_after`, `request_ref` (C++ `id`, od 10400: id odmítnutého požadavku, viz výše); u `group_edges_sync` od 10500 i `remove` (příznak odmítnutého požadavku – odliší zrušení nebo odchod od náhrady členů se stejným `group_id`); u `connect` i `target_device_id` (komu bylo spojení určeno) a `application` (kdo vytáčel) |
| `storage_failed` | `StorageFailed` | zápis do profilu selhal (disk) – stav v paměti platí dál | `what`, `detail` |

## `Session` (`session.h`)

Šifrovaný proud bajtů mezi dvěma zařízeními účtu (ap obal od konce ke konci; relay vidí jen
šifru). Vzniká z `connectTo` / `acceptIncoming`, v testech z `testkit::sessionPair`
([testkit](testkit.md)), nebo nad vlastním spojením `Session::adopt`. Třída a `SessionInfo` jsou
v samostatné hlavičce `ap/device/session.h`.

| Metoda | Co dělá |
|---|---|
| `waitOpen(timeout_ms)` | čeká na ověření protějšku. `VerificationFailed` = protějšek neprošel (text nese důvod, např. `peer_unknown`), `Io` = noha se neotevřela, `Timeout` |
| `send(data)` | data protějšku; při zahlcené lince čeká (zpětný tlak). Dělení na zprávy WebSocketu do 64 KiB dělá knihovna |
| `receive(int timeout_ms)` | vrací `Session::Received` (vnořená struktura, žádná chyba): `std::vector<uint8_t> data` (smí být prázdná), `bool closed`, `bool clean`, `control::CloseReason reason`, `std::string failure`, `bool woken`; `timeout_ms` v milisekundách, 0 = nečeká, < 0 = bez meze; po vypršení meze prázdná data a všechny příznaky `false`; `closed` až po přečtení všech dat, `clean` = řádné zavření protějškem; `woken` = vrátil se dřív kvůli `wake()` |
| `wake()` | probudí `receive` jiného vlákna (viz níže); `noexcept`, chybu nevrací, neblokuje (jen krátký zámek fronty) |
| `adopt(connection, info, keep_alive = nullptr)` (statická) | `Result<std::unique_ptr<Session>>`: relace nad hotovým `connection::SessionConnection` bez `Device`; `keep_alive` drží, co musí žít se spojením (klíče zařízení). Taková relace není v `Device::sessions()`, `path()` vrací `"relay"` a změny seznamu zařízení od protějšku nikam nepředává. Chyba: `InvalidArgument` (nullptr) |
| `path()`, `pathReason()` | cesta relace (`"relay"` / `"direct …"`); relace z `adopt` vrací `"relay"` |
| `state()`, `sendBacklogBytes()`, `peerAccountFp()`, `close()` | stav a počitadla bajtů; `sendBacklogBytes()` vrací počet bajtů čekajících na odeslání v podkladové lince (pro anti-HoL watermark); `peerAccountFp()` vrací `std::nullopt` pro vlastní účet nebo ověřený `user_fp` cizího kontaktu z `ContactPeers`; řádné zavření |

### Probuzení relace (`wake`)

Vlákno, které relaci obsluhuje, typicky čeká v `receive` na data protějšku a zároveň má odesílat
to, co mu do fronty dají jiná vlákna (stisk klávesy, zpráva z okna). Bez probuzení by muselo
`receive` volat s krátkou mezí a frontu kontrolovat dotazováním. `wake()` to řeší přímo.

| Situace | Co vrátí `receive` |
|---|---|
| `wake()` během čekajícího `receive` | hned: `woken = true`, `data` = co už přišlo (smí být prázdná) |
| `wake()` dřív, než `receive` začne (i víc volání) | příští `receive` (i `receive(0)`) hned: `woken = true` + data, která už čekají; probuzení se tím spotřebuje |
| data přišla, `wake()` nebylo | `woken = false`, data |
| data přišla, `wake()` přijde až po návratu | ten návrat `woken = false`; probuzení dostane až další `receive` |
| `close()` (vlastní z jiného vlákna nebo protějšek) | `closed = true` (přednost před `woken`); každý další `receive` totéž hned |
| `wake()` během `waitOpen` | `waitOpen` čeká dál; probuzení dostane první `receive` |
| `waitOpen` selže | `Timeout`: relace se ještě může otevřít (smíte čekat znovu); `Io` / `VerificationFailed`: relace skončila – zrušte ji (`close()` je neškodné) |

C++:

<!-- doc-check
#include <ithaca/ap/device/session.h>
extern ithaca::ap::device::Session& session;
void consume(const std::vector<uint8_t>& data);
std::vector<uint8_t> bytes;
-->
```cpp
#include <ithaca/ap/device/session.h>
#include <ithaca/log/log.h>
#include <deque>
#include <mutex>
#include <vector>

std::mutex                        outgoing_mutex;
std::deque<std::vector<uint8_t>>  outgoing;      // fronta aplikace

// vlakno relace (session z connectTo / acceptIncoming: Session& session = *result.value();)
if (ithaca::Status open = session.waitOpen(30000); !open.ok()) {
    LOG_ERROR("session", "open failed: %s", ithaca::errorText(open).c_str());
    return;
}
for (;;) {
    ithaca::ap::device::Session::Received got = session.receive(-1);   // data, konec, nebo wake()
    consume(got.data);                  // data se neztrati ani pri got.woken
    if (got.closed) break;
    std::deque<std::vector<uint8_t>> batch;
    { std::lock_guard<std::mutex> lock(outgoing_mutex); batch.swap(outgoing); }
    for (const std::vector<uint8_t>& item : batch) {
        if (ithaca::Status sent = session.send(item); !sent.ok()) {
            LOG_ERROR("session", "send failed: %s", ithaca::errorText(sent).c_str());   // <ithaca/log/log.h>
            return;                                        // relace skoncila (Io), zbytek fronty zahodit
        }
    }
}
// jine vlakno
{ std::lock_guard<std::mutex> lock(outgoing_mutex); outgoing.push_back(bytes); }
session.wake();
```

Python:

```python
import queue
import threading

from ithaca import ap                     # ap.Device, ap.Session, ap.ApError

outgoing = queue.Queue()                  # fronta aplikace

def session_loop(session):                # session = dev.connect_to(...) / dev.accept_incoming(...)
    session.wait_open(30000)              # chyba = ap.ApError
    while True:
        data, info = session.receive(-1)  # data, konec, nebo wake()
        consume(data)                     # vase zpracovani; data smi byt b""
        if info.closed:
            break
        while True:                       # po kazdem navratu vyprazdnit frontu
            try:
                item = outgoing.get_nowait()
            except queue.Empty:
                break
            session.send(item)            # ApError (name "Io"), kdyz relace mezitim skoncila

worker = threading.Thread(target=session_loop, args=(session,))
worker.start()
# jine vlakno
outgoing.put(payload)
session.wake()
# konec: session.close(); worker.join(); teprve pak session.free() / konec bloku with
```

- Signatury: `void wake() noexcept;` a pole `bool Session::Received::woken`. `send` vrací
  `Status` (`InvalidArgument` = relace ještě není otevřená, `Io` = skončila), `waitOpen` vrací `Status`.
- Čekající `receive` se hned vrátí s `woken = true`; data, která přišla zároveň, vrátí také
  v tomtéž návratu (žádná se neztratí). `woken = true` může přijít s daty i s prázdnými daty. Každé probuzení se projeví právě v jednom `receive` (s `woken = true`) –
  `receive`, který se vrátil jen kvůli datům (bez `woken`), probuzení nespotřebuje – zůstane
  zapamatované pro další `receive`. Frontu je přesto dobré vyprázdnit
  po **každém** návratu `receive`, ne jen po `woken` (je to levné a odolné).
- **Zapamatování:** když zrovna nikdo nečeká, probuzení se uloží a vrátí ho příští `receive`
  (i `receive(0)`); několik `wake()` před jedním `receive` dá jedno probuzení. Proto nevznikne
  okno, kdy by vlákno usnulo nad neprázdnou frontou.
- `waitOpen` se probuzením nepřerušuje, ale nespotřebuje ho – dostane ho příští `receive`.
- Po `close()` nic nedělá. `close()` z jiného vlákna čekající `receive` ukončí sám (vrátí se
  s `closed = true`). Kdo `wake()` nevolá, nic nepozná (`woken` je vždy `false`).
- Proč fronta a jedno vlákno: `send` smí volat libovolné vlákno, ale při zpětném tlaku (víc než
  4 MiB neodeslaných dat v lince, `send_limit`) **čeká**, dokud se místo neuvolní (vlákno spojení
  odesílá a přijímá samo, nezávisle na `receive`; čekání ukončí i `close()`). S frontou čeká jen
  vlákno relace; vlákna UI apod. jen přidají do fronty a probudí ho, takže nikdy neblokují.
- Po `closed = true` vrací každý další `receive` hned znovu `closed = true` (i s `-1`, nikdy
  nezablokuje). `wake()` po zavření je neškodné a nic nemění.
- `close()` z jiného vlákna ukončí i čekající `waitOpen` (vrátí chybu: `Io`, nebo – zavřelo-li se
  během ověřování protějšku – `VerificationFailed` s textem „closed“; obojí = relace skončila);
  `wake()` `waitOpen` nepřeruší, jen se zapamatuje. Probuzení bez dat vrací prázdná `data`.
- Pořadí ukončení: `close()` → počkat na konec vlákna relace (`join`) → teprve pak zrušit relaci
  (C++ `unique_ptr`, Python `free()` / konec `with`). Vlákna, která volají `wake()`/`send()`, musí
  skončit také dřív.
- Po `close()` (vlastním i protějšku) zbývající položky aplikační fronty knihovna neodešle – je
  to fronta aplikace a rozhodne o nich ona (typicky zahodit). Po vlastním `close()` spoléhejte jen
  na `closed = true`; `clean` a `failure` popisují konec protějškem (`failure` je neprázdné jen
  při chybě spojení, pak `clean = false`).
- Životnost: `Session` musí žít, dokud může jiné vlákno zavolat `wake()` / `send()` (v C++ to
  hlídá aplikace – vlákna ukončit, pak zrušit `unique_ptr`; souběžné zrušení a `wake()` je chyba).
  Konec relace se v C++ i Pythonu hlásí příznakem `closed`, ne chybou: `receive` po konci nic
  nevyhazuje. Python: všechna volání knihovny (`receive`, `send` i při zpětném tlaku, `wait_open`)
  uvolňují GIL (cffi), takže `wake()` / `close()` z jiného vlákna vždy projdou. V Pythonu je
  `info.reason` text (`"none"`, `"local"`, `"peer"`, …) a `info.failure` text (prázdný = bez chyby).
  Přijde-li `closed` a `woken` v jednom návratu, rozhoduje `closed` (konec smyčky).
- Pořadí: u relace z `connectTo` / `acceptIncoming` nejdřív `waitOpen(ms)`, pak smyčka; `send`
  před otevřením vrací `InvalidArgument`. Relace ze `sessionPair` (s výchozím `open_timeout_ms`) je
  už otevřená; relace z `adopt` se otevře, až spojení dokončí ověření – zavolejte `waitOpen`.
- `adopt` (jen C++, v Pythonu není; pro vlastní transport a testy, běžná aplikace ho nepotřebuje –
  `connection` vznikne `connection::SessionConnection::open(Config)` z
  `<ithaca/ap/connection/session_connection.h>`, viz [ap_connection](ap_connection.md); hotový vzor
  je `src/ap/testkit/session_pair.cpp`):
  `static Result<std::unique_ptr<Session>> adopt(std::unique_ptr<connection::SessionConnection> connection, SessionInfo info, std::shared_ptr<const void> keep_alive = nullptr);`
  – `connection` předáte přesunem (`std::move`), relace ho vlastní; `info` jsou pole
  `SessionInfo` z `session.h` (`session_id`, `peer_device_id`, `peer_name`, `application`,
  `incoming`, …; stačí vyplnit, co chcete číst zpět); `SessionConnection::open` vrací
  `Result<std::unique_ptr<SessionConnection>>`, `Config` (relay, `control::DeviceSession::Config`,
  `opener` pro vlastní linku, limity) popisuje [ap_connection](ap_connection.md). Kostra:

  <!-- doc-check
  std::shared_ptr<const void> keys;
  -->
  ```cpp
  #include <ithaca/ap/connection/session_connection.h>
  #include <ithaca/ap/device/session.h>
  namespace device = ithaca::ap::device;
  namespace connection = ithaca::ap::connection;

  connection::SessionConnection::Config config;           // vyplnit dle ap_connection / session_pair.cpp
  auto opened = connection::SessionConnection::open(std::move(config));
  if (!opened.ok()) return opened.error();
  device::SessionInfo info;
  info.application = "notes";
  auto session = device::Session::adopt(opened.take(), std::move(info), keys);   // keys: shared_ptr, drzi klice
  if (!session.ok()) return session.error();
  if (ithaca::Status ready = session.value()->waitOpen(10000); !ready.ok()) return ready;
  ```

  `adopt` selže jen pro `connection == nullptr` (`InvalidArgument`), jinak spojení vždy převezme.
  Relace z `adopt` je otevřená, až spojení dokončí ověření protějšku: po `adopt` zavolejte
  `waitOpen(ms)` (tak to dělá i `sessionPair`; když už otevřená je, vrátí hned `ok`). Žádné pole `SessionInfo` není povinné ani se
  nekontroluje – slouží jen ke čtení zpět (`sessionId()`, `peerDeviceId()`, `peerName()`, `application()`,
  `incoming()`).
  V Pythonu je `ap.ApError` totéž co `ithaca.ap.errors.ApError` (balíček ho re-exportuje).
  `keep_alive` je libovolný `shared_ptr`
  (např. na klíče), který relace drží do svého zániku. `reason` je `control::CloseReason`
  (`None`, `Local`, `Peer`, `Network`, `KeepaliveTimeout`, `Bye…`; `control/common.h`).
  `Status`/`Result` dodává `ithaca/core/result.h`, kterou `session.h` vkládá.
- Python (`ap.Session`): `wait_open(timeout_ms=30000) -> None`, `send(payload: bytes) -> None`,
  `receive(timeout_ms=0) -> (bytes, Record)` (po vypršení meze `b""` a příznaky `False`),
  `close() -> None`, `wake() -> None` (výjimku nevyhodí nikdy, kromě `ValueError("object is
  closed")` po `free()` – ten vyhodí po `free()` každá metoda); chyby ostatních metod jsou výjimky `ithaca.ap.errors.ApError` (atribut
  `name` = jméno kódu, např. `"Io"` po konci relace; pro některé kódy podtřídy jako
  `InvalidArgumentError`).
- Relaci v C++ dostanete jako `ithaca::Result<std::unique_ptr<Session>>` (z `connectTo`,
  `acceptIncoming`, `adopt`). Buď si ji převezměte `std::unique_ptr<Session> owned = result.take();`,
  nebo nechte v `result` a pracujte s `Session& session = *result.value();` (pak `result` musí žít). V Pythonu je to třída
  `ap.Session` (z `dev.connect_to` / `dev.accept_incoming`); `receive` vrací dvojici
  `(bytes, Record)` s atributy `closed`, `clean`, `reason`, `failure`, `woken`.
- Jméno a tvar odpovídají zbytku knihovny: `transport::Link::wake()`, `LinkRunner::wake()`,
  `net::Waker::wake()` a příznak `WaitResult::woken`. Pod ním je `SessionConnection::wake()`
  ([ap_connection](ap_connection.md)). V C API `ap_device_session_wake` a klíč `"woken"`
  v `out_info_json` receive ([ap_c](ap_c.md)), v Pythonu `Session.wake()` a `info.woken`
  ([ap_python](ap_python.md)).

## Cesty k relay i napřímo (`route_share.h`)

`RouteShare` měří cestu k relay (`ithaca::net::traceRoute`), vyměňuje ji s ostatními počítači účtu
aplikací `route` ([zpráva](../protocols/ap-messages.md), kap. 7.1) a spojuje ji se stavem přímé
cesty (P2P) z `Device::directPaths()`. Relace od cizích kontaktů (`Session::peerAccountFp().has_value()`)
`RouteShare`, `DirectPaths` i `answerPunch` vždy odmítají (`route` i pomocná `direct` patří jen vlastnímu účtu). `start()` spustí vlákno (po 5 minutách), `serve(session_id)`
obslouží příchozí relaci aplikace `route`, `routes()` vrátí pro každé známé zařízení `Known`: cestu
k relay (`report`: `measured_at`, `reached`, `hops`) i sjednocenou informaci o přímé cestě
(`direct`: `path` = `"direct"` / `"relay"` / `"none"`, `endpoint`, `reason`, `detail`, `active`,
`updated_at`, a při známé přímé adrese také `traceRoute` skoky `measured_at`, `reached`, `hops`).
`name(address)` vrací jméno z DNS. Při `Device::invisible() == true` je automatické měření a rozesílání `RouteShare` potlačeno.

## Zkouška přímé cesty (`punch.h`)

`punchDevice(device, peer)` vymění s protějškem adresy a zkusí UDP cestu (`ithaca::net::UdpProbe`,
`net/punch.h`); volaná strana relaci obslouží funkcí `answerPunch`.
Vnější adresu zjišťuje u STUN svého relay (UDP 3478).

## Log

S `Options::log_to_profile` píše fasáda události protokolu do `<profil>/ap.log`
(`log::openAppLog`, rotace, úroveň z nastavení `log.level`). Bez něj použije `Options::logger`,
nebo neloguje. **Do logu nejdou** kódy z telefonu, tokeny, klíče ani celý e-mail.

## Služba na pozadí

Profil smí mít otevřený jediný proces. Až přibude služba (démon), bude `Device` držet ona a okno
i příkazová řádka se jí budou ptát přes místní IPC; rozhraní `Device` je už tvar takového IPC –
dotazy na snímek stavu (`status`, `devices`, `pendingRequests`, `pendingIncoming`, `sessions`),
příkazy a fronta událostí. IPC samo zatím není: dva procesy nad stejným profilem
najednou běžet nemohou (druhý dostane chybu `Busy`).

## Testy

| Test | Co ověřuje |
|---|---|
| `test_ap_device_device` | fasáda bez sítě: otevření, snímek stavu, nastavení, zámek profilu, operace bez spojení, log do souboru |
| `test_ap_device_session` | samostatná hlavička `session.h`, `testkit::sessionPair` (data oběma směry přes 1 MiB, řádné zavření, zánik jedné strany, klíče volajícího `caller_keys` / `target_keys`), `Session::adopt`, `wake`: přerušení `receive(-1)` z jiného vlákna, zapamatování před `receive`, sloučení více volání, `receive(0)`, data s probuzením, `waitOpen` probuzení nespotřebuje, `wake` po zavření, souběh proudu dat se smrští probuzení ze tří vláken (data úplná a v pořadí). Ověřeno i pod ThreadSanitizerem (viz níže) |
| `test_ap_python` → `test_device.py` | **celý průběh nad skutečným TLS a WebSocketem na `127.0.0.1`** proti malému relay (`device_relay.py`: automat `ControlServer` knihovny + úložiště v paměti): dva profily ve dvou složkách, registrace (i špatný kód), přidání se schválením a shodou párovacího kódu, **nový start objektů ze stavu na disku**, relace s 1 MiB oběma směry, přejmenování, odvolání a odmítnutí odvolaného, odmítnutá žádost, zámek profilu, změna klíče služby = chyba, tajemství nejsou v logu |

Souběh `wake` pod ThreadSanitizerem (knihovna nemá volbu CMake pro sanitizéry, stačí příznaky):

```
cmake -S . -B build-tsan -DITHACA_LIB_WITH_AP=ON -DITHACA_LIB_WITH_GUI=OFF -DITHACA_LIB_WITH_AUDIO=OFF \
      -DITHACA_LIB_WITH_MIDI=OFF -DITHACA_LIB_WITH_VIEW3D=OFF -DCMAKE_BUILD_TYPE=RelWithDebInfo \
      -DCMAKE_CXX_FLAGS=-fsanitize=thread -DCMAKE_C_FLAGS=-fsanitize=thread -DCMAKE_EXE_LINKER_FLAGS=-fsanitize=thread
cmake --build build-tsan --target test_ap_device_session && ./build-tsan/tests/ap/test_ap_device_session
```

Celý řetěz je v Pythonu záměrně: zkouší fasádu přes C API (stejná cesta jako relay a okno) a
relay testu je tentýž automat, který běží v `ap-relay`. Bez `cffi` se test viditelně přeskočí
(kód 77), nikdy tiše. Koncové aplikace nad fasádou mají vlastní aplikační testy ve svých repozitářích.
