# `ithaca::apssh_profile` – profil zařízení na disku (komponenta `apssh_profile`)

Cíl CMake `ithaca::apssh_profile` (statická knihovna), jmenný prostor `ithaca::apssh::profile`.
Staví se jen s volbou `ITHACA_LIB_WITH_APSSH=ON`.

## Účel

Jedna složka na disku = jedno zařízení. `Profile` v ní drží vše, co musí přežít restart: identitu
zařízení (dva klíče P-256), nastavení, účet (uživatelský klíč zamčený klíčem zařízení a poslední
podepsaný seznam zařízení) a připnutý klíč služby relay. Aplikace profil běžně nepoužívá přímo –
drží ho fasáda [`apssh_device`](apssh_device.md).

Profil nic nevymýšlí znovu; skládá to, co knihovna už má:

| Potřeba | Čím |
|---|---|
| složka a jména souborů | `util::appDirs("apssh", …, ConfigDirScope::Local)` – společná složka `.ithaca-config`, proměnná `ITHACA_CONFIG_DIR`, místní (nesynchronizovaná) složka na Windows |
| nastavení | `io::LayeredConfig` (soubor `apssh.json`, přepsání proměnnými `APSSH_<KLÍČ>`) |
| zápis souborů | `io::replaceFile` (atomicky) a nové `io::writePrivateFile` (atomicky + práva jen pro uživatele) |
| zámek profilu | nové `io::FileLock` |
| klíče | `crypto::SoftwareDeviceKeys` za portem `crypto::DeviceKeys` |
| pravidla přijetí seznamu | `identity::acceptDeviceList` |

## Závislosti

- Komponenty `core`, `util`, `io`, `crypto`, `apssh_codec`, `apssh_secure`, `apssh_identity`,
  `apssh_control`, `apssh_transport` (jen typ `RelayAddress`).
- Připojení: `target_link_libraries(muj-cil PRIVATE ithaca::apssh_profile)`,
  `#include <ithaca/apssh/profile/profile.h>`.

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
| `apssh.lock` | zámek: profil smí mít otevřený jediný proces (a v něm jediný objekt) | běžná |
| `apssh.json` | nastavení, která mění uživatel: `name`, `device_class`, `role`, `relay`, `realm`, `log.level` | běžná |
| `apssh.device.json` | stav zařízení (JSON, tabulka níže) – nic tajného, ale jen pro uživatele | **jen uživatel** |
| `apssh.device_keys` | soukromé klíče zařízení (úložiště `software`): `"APSSHKEY"`, verze `1`, 32 B podpisový + 32 B dohodový skalár, CRC-32 (77 B) | **jen uživatel** |
| `apssh.user_key.wrapped` | uživatelský klíč zamčený dohodovým klíčem zařízení (113 B, `secure::wrapUserKey`) | **jen uživatel** |
| `apssh.device_list.cbor` | poslední přijatý podepsaný seznam zařízení (`signed_device_list`) | **jen uživatel** |
| `apssh.log` | log (píše fasáda přes `log::openAppLog`, s rotací) | běžná |

„Jen uživatel“ = POSIX režim `0600`; na Windows chráněný seznam ACL bez dědění s jediným záznamem
(plný přístup pro uživatele procesu). Kontroluje `io::isPrivateFile`. Je to pojistka proti jiným
účtům stroje – před správcem ani před programem pod stejným účtem soubor nechrání.

Pole `apssh.device.json`:

| Pole | Význam |
|---|---|
| `format_version` | `1`; vyšší číslo = profil novější verze, otevření je chyba `Unsupported` |
| `device_id` | otisk podpisového klíče (64 hex); při otevření se porovná s klíči |
| `signing_key_ref`, `key_agreement_key_ref` | odkaz na úložiště klíčů: `"software:apssh.device_keys"` |
| `os_account` | účet OS, pod kterým profil vznikl |
| `relay`, `service_key`, `service_key_fingerprint` | připnutý klíč služby a relay, ke kterému patří (`host:port`) |
| `registration_state` | `unregistered` · `registered` · `lost` (relay zařízení přestal znát nebo ho odvolal) |
| `realm`, `user_id`, `user_public_key` | účet: realm, ve kterém vznikl, a veřejný uživatelský klíč |
| `highest_device_list_version` | nejvyšší viděná verze seznamu – ochrana proti podstrčení staršího |

Jméno, třída a role zařízení jsou v `apssh.json` (mění je uživatel), ne ve stavu.

### Úložiště klíčů – rozhodnutí

Soukromé klíče zařízení jsou zatím **v souboru** `apssh.device_keys` chráněném jen právy souboru
(úložiště `software`). Čip (TPM / CNG, Secure Enclave) je další adaptér portu
`crypto::DeviceKeys`: stav už nese jen **odkaz** na úložiště (`signing_key_ref`), takže přechod
nemění formát profilu – `software:` se nahradí jiným schématem a soubor klíčů zmizí. Dokud klíče
leží v souboru, kdo přečte profil uživatele, má identitu zařízení; ukazuje to `keyStore()` a stav
fasády (`key_store`).

## Rozhraní

```cpp
profile::Profile::Options options;
options.directory = "C:/profily/a";        // prázdné = ITHACA_CONFIG_DIR / výchozí složka
auto opened = profile::Profile::open(options);          // založí, nebo načte; zamkne
profile::Profile& device = *opened.value();
device.setSetting("relay", "relay.example.org");
```

| Metoda | Co dělá |
|---|---|
| `Profile::open(options)` | načte profil, nebo ho založí (`create = true`): vygeneruje klíče, zapíše soubory. Chyby: `Busy` (profil má otevřený jiný proces), `NotFound` (`create = false` a profil není), `Format` (poškozený nebo neúplný soubor – **nikdy** nezaloží novou identitu přes starou), `Unsupported` (novější formát), `VerificationFailed` (seznam nesedí k účtu nebo je starší než `highest_device_list_version`), `Io` |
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

- Chybí jen jeden ze souborů `apssh.device.json` / `apssh.device_keys` → `Format` („missing“);
  druhý soubor se nepřepíše.
- Soubor klíčů se špatnou délkou, hlavičkou nebo kontrolním součtem → `Format`.
- `device_id` ve stavu neodpovídá klíčům → `Format`.
- Seznam na disku starší než `highest_device_list_version` → `VerificationFailed` („rollback“).
- Neplatná hodnota v `apssh.json` → `Format` se jménem klíče.

Texty chyb jsou anglicky, nesou jméno souboru a nikdy obsah klíčů.

## Testy

| Test | Co ověřuje |
|---|---|
| `test_apssh_profile_profile` | založení a nové otevření, práva souborů, zámek, `create = false`, nastavení a jeho meze, poškození každého souboru, účet a pravidla přijetí seznamu (starší, rozdvojený, podvržený, návrat zpět na disku), připnutí klíče služby a chyba při jeho změně, `ITHACA_CONFIG_DIR` |
| `test_io_private_file` | `io::writePrivateFile`, `io::isPrivateFile`, `io::FileLock` |
