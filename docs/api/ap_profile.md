# `ithaca::ap_profile` – profil zařízení na disku (komponenta `ap_profile`)

Cíl CMake `ithaca::ap_profile` (statická knihovna), jmenný prostor `ithaca::ap::profile`.
Staví se jen s volbou `ITHACA_LIB_WITH_AP=ON`.

## Účel

Jedna složka na disku = jedno zařízení. `Profile` v ní drží vše, co musí přežít restart: identitu
zařízení (dva klíče P-256), nastavení, účet (uživatelský klíč zamčený klíčem zařízení a poslední
podepsaný seznam zařízení) a připnutý klíč služby relay. Aplikace profil běžně nepoužívá přímo –
drží ho fasáda [`ap_device`](ap_device.md).

Profil nic nevymýšlí znovu; skládá to, co knihovna už má:

| Potřeba | Čím |
|---|---|
| složka a jména souborů | `util::appDirs("ap", …, ConfigDirScope::Local)` – společná složka `.ithaca-config`, proměnná `ITHACA_CONFIG_DIR`, místní (nesynchronizovaná) složka na Windows |
| nastavení | `io::LayeredConfig` (soubor `ap.json`, přepsání proměnnými `AP_<KLÍČ>`) |
| zápis souborů | `io::replaceFile` (atomicky) a nové `io::writePrivateFile` (atomicky + práva jen pro uživatele) |
| zámek profilu | nové `io::FileLock` |
| klíče | `crypto::SoftwareDeviceKeys` za portem `crypto::DeviceKeys` |
| pravidla přijetí seznamu | `identity::acceptDeviceList` |

## Závislosti

- Komponenty `core`, `util`, `io`, `crypto`, `ap_codec`, `ap_secure`, `ap_identity`,
  `ap_control`, `ap_transport` (jen typ `RelayAddress`).
- Připojení: `target_link_libraries(muj-cil PRIVATE ithaca::ap_profile)`,
  `#include <ithaca/ap/profile/profile.h>`.

## Vlákna a real-time

Metody `Profile` smí volat libovolné vlákno, i souběžně (vnitřní zámek; každá změna se hned
zapíše na disk). `deviceKeys()` vrací klíče, které smí používat víc vláken najednou. **Nic není
`RT-SAFE`** (soubory, alokace).

## Soubory profilu

Složka: parametr `Options::directory`, jinak proměnná `ITHACA_CONFIG_DIR`, jinak výchozí složka
uživatele (`%LOCALAPPDATA%\.ithaca-config`, `~/Library/Application Support/.ithaca-config`,
`~/.config/.ithaca-config`).

| Soubor | Obsah | Práva |
|---|---|---|
| `ap.lock` | zámek: profil smí mít otevřený jediný proces (a v něm jediný objekt) | běžná |
| `ap.json` | nastavení, která mění uživatel: `name`, `device_class`, `role`, `relay`, `realm`, `log.level` | běžná |
| `ap.device.json` | stav zařízení (JSON, tabulka níže) – nic tajného, ale jen pro uživatele | **jen uživatel** |
| `ap.device_keys` | soukromé klíče zařízení (úložiště `software`): `"APDEVKEY"`, verze `1`, 32 B podpisový + 32 B dohodový skalár, CRC-32 (77 B) | **jen uživatel** |
| `ap.user_key.wrapped` | uživatelský klíč zamčený dohodovým klíčem zařízení (113 B, `secure::wrapUserKey`) | **jen uživatel** |
| `ap.device_list.cbor` | poslední přijatý podepsaný seznam zařízení (`signed_device_list`) | **jen uživatel** |
| `ap.log` | log (píše fasáda přes `log::openAppLog`, s rotací) | běžná |

„Jen uživatel“ = POSIX režim `0600`; na Windows chráněný seznam ACL bez dědění s jediným záznamem
(plný přístup pro uživatele procesu). Kontroluje `io::isPrivateFile`. Je to pojistka proti jiným
účtům stroje – před správcem ani před programem pod stejným účtem soubor nechrání.

Pole `ap.device.json`:

| Pole | Význam |
|---|---|
| `format_version` | `1`; vyšší číslo = profil novější verze, otevření je chyba `Unsupported` |
| `device_id` | otisk podpisového klíče (64 hex); při otevření se porovná s klíči |
| `signing_key_ref`, `key_agreement_key_ref` | odkaz na úložiště klíčů: `"software:ap.device_keys"` nebo `"external"` (při injektovaných `DeviceKeys`) |
| `os_account` | účet OS, pod kterým profil vznikl |
| `relay`, `service_key`, `service_key_fingerprint` | připnutý klíč služby a relay, ke kterému patří (`host:port`) |
| `registration_state` | `unregistered` · `registered` · `lost` (relay zařízení přestal znát nebo ho odvolal) |
| `realm`, `user_id`, `user_public_key` | účet: realm, ve kterém vznikl, a veřejný uživatelský klíč |
| `highest_device_list_version` | nejvyšší viděná verze seznamu – ochrana proti podstrčení staršího |

Jméno, třída a role zařízení jsou v `ap.json` (mění je uživatel), ne ve stavu.

### Úložiště klíčů – rozhodnutí

Výchozí úložiště drží soukromé klíče zařízení **v souboru** `ap.device_keys` chráněném právy souboru
(úložiště `"software"`; pracovní buffer se při čtení nuluje přes `crypto::secureZero`, i po chybě
čtení). Čtení je fail-closed jako `io::readPrivateFile`: symbolický odkaz, soubor cizího vlastníka nebo
s právy pro skupinu / ostatní (Windows: ACL nejen pro uživatele) = `Format` „profile key file is not
private or not readable …“ (jiný text než „profile is damaged“ u poškozeného obsahu), stejně
`ap.user_key.wrapped`.

Soubor stavu `ap.device.json` nebo seznamu zařízení `ap.device_list.cbor`, který
existuje, ale nejde přečíst (práva, chyba I/O, soubor zamčený jiným programem), hlásí `Io` „cannot read
profile file …“ bez předpony „profile is damaged“: opakování může projít a profil se nemá zakládat znovu.
Předponu „profile is damaged“ má jen soubor, který chyběl před čtením i po něm, cesta, která není
obyčejný soubor (např. složka), soubor nad limit čtení a neplatný obsah. Chyba zjištění stavu souboru
(např. složka profilu bez práva hledání) „chybí“ neznamená a hlásí se jako `Io`; stejně `ENOTDIR` a jiné
chyby stat na nadřazené složce cesty – „chybí“ je jen `ENOENT` (soubor nebo některá složka cesty
neexistuje).

Obnova ze zálohy musí práva zachovat (0600); jinak profil nemazat, ale
opravit vlastníka a práva (POSIX `chmod 600`, Windows ACL jen pro uživatele) a otevřít znovu. Aplikace
může přes `Profile::Options::device_keys` (i `Device::Options::device_keys`) injektovat vlastní
`std::shared_ptr<crypto::DeviceKeys>` (např. Secure Enclave / Keystore / TPM): profil pak soubor
`ap.device_keys` nevytváří ani nečte, hlásí `keyStore() == "external"` (nebo `Options::external_key_store_name`, je-li zadáno) a při znovuotevření ověřuje,
že `device_id` v `ap.device.json` odpovídá injektovanému podpisovému klíči.

## Rozhraní

<!-- doc-check
#include <ithaca/ap/profile/profile.h>
namespace profile = ithaca::ap::profile;
-->
```cpp
profile::Profile::Options options;
options.directory = "C:/profily/a";        // prázdné = ITHACA_CONFIG_DIR / výchozí složka
auto opened = profile::Profile::open(options);          // založí, nebo načte; zamkne
profile::Profile& device = *opened.value();
device.setSetting("relay", "relay.example.org");
```

| Metoda | Co dělá |
|---|---|
| `Profile::open(options)` | načte profil, nebo ho založí (`create = true`): vygeneruje klíče (nebo použije volitelné `options.device_keys` bez zápisu `ap.device_keys`), zapíše soubory. Chyby: `Busy` (profil má otevřený jiný proces), `NotFound` (`create = false` a profil není), `Format` (poškozený nebo neúplný soubor, případně nesedící `device_id` – **nikdy** nezaloží novou identitu přes starou), `Unsupported` (novější formát), `VerificationFailed` (seznam nesedí k účtu nebo je starší než `highest_device_list_version`), `Io` |
| `directory()`, `created()`, `deviceId()`, `keyStore()`, `osAccount()` | základní údaje |
| `deviceKeys()` | klíče zařízení (port `crypto::DeviceKeys`) |
| `deviceInfo()` | `control::DeviceInfo` pro `hello`: jméno a role z nastavení, účet a verze OS, verze knihovny |
| `settings()` / `setSetting(key, value)` | nastavení; hodnota se ověří (`InvalidArgument`) a hned uloží. S účtem nejdou měnit `relay`, `realm` a `device_class` |
| `registrationState()`, `account()`, `accountRealm()`, `highestDeviceListVersion()` | účet, jak je na disku |
| `storeAccount(account, realm)` | uloží účet po registraci / přidání zařízení; seznam musí projít pravidly přijetí proti uživatelskému klíči |
| `storeDeviceList(signed_list)` | novější seznam: přes `identity::acceptDeviceList` a `highest_device_list_version`; starší, rozdvojený nebo cizí = `VerificationFailed`, nic se nemění |
| `setAccountLost(bool)` | stav `lost` (soubory účtu zůstávají kvůli obnově) |
| `clearAccount()` | smaže účet z profilu (identita zařízení a připnutý klíč zůstávají) |
| `servicePin()` / `pinServiceKey(relay, key)` / `forgetServicePin()` | připnutí klíče služby: první klíč se uloží; **jiný klíč téhož relay = `VerificationFailed`** s oběma otisky v textu; jiný relay jde jen bez účtu |

Pomocné funkce: `hostName()`, `osAccountName()`, `osVersion()`, `libraryVersion()`,
`registrationStateName()`.

## Chování k poškození

- Chybí jen jeden ze souborů `ap.device.json` / `ap.device_keys` → `Format` („missing“);
  druhý soubor se nepřepíše.
- Soubor klíčů se špatnou délkou, hlavičkou nebo kontrolním součtem → `Format`.
- `device_id` ve stavu neodpovídá klíčům → `Format`.
- Seznam na disku starší než `highest_device_list_version` → `VerificationFailed` („rollback“).
- Neplatná hodnota v `ap.json` → `Format` se jménem klíče.

Texty chyb jsou anglicky, nesou jméno souboru a nikdy obsah klíčů.

## Testy

| Test | Co ověřuje |
|---|---|
| `test_ap_profile_profile` | založení a nové otevření, práva souborů, zámek, `create = false`, nastavení a jeho meze, poškození každého souboru, účet a pravidla přijetí seznamu (starší, rozdvojený, podvržený, návrat zpět na disku), připnutí klíče služby a chyba při jeho změně, `ITHACA_CONFIG_DIR` |
| `test_io_private_file` | `io::writePrivateFile`, `io::isPrivateFile`, `io::FileLock` |
| `test_io_private_file_read_shred` | `io::readPrivateFile` (0600 / 0400 projde, 0640 / 0604, odkaz a složka ne, `NotFound`, mez), `io::shredFile` (přepis nulami, smazání i bez práva zápisu, odkaz se nenásleduje) |
