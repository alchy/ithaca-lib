# `ithaca::crypto_platform` – klíče a tajemství v úložišti operačního systému (komponenta `crypto_platform`)

Cíl CMake `ithaca::crypto_platform` (statická knihovna). Staví se jen s volbou
`ITHACA_LIB_WITH_AP=ON`. Doplněk S19 body 17 a 18 (nález auditu C-07: klíče zařízení na desktopu
ležely v souboru).

## Účel

Dvě věci, obě v úložišti, které spravuje operační systém, ne v souboru aplikace:

- **`PlatformDeviceKeys`** – identita zařízení (dva klíče P-256: podpisový a dohodový) jako
  implementace portu [`crypto::DeviceKeys`](crypto.md). Soukromé klíče z úložiště nikdy nevyjdou.
  Kód nad portem (profil, fasáda `Device`) se nemění.
- **`PlatformSecretStore`** – malé tajemství (např. klíč místní databáze, 32 B) uložené v úložišti
  OS pod jménem služby a účtu.

Ve složce profilu zůstává jen **značka** (`.ithaca_pdk_<id>.bin`, 171 B): druh úložiště a dva
**veřejné** klíče s kontrolním součtem. Podle ní knihovna pozná, že klíče už existují – a když
v OS chybí, **nikdy nezaloží novou identitu potichu**.

| Systém | `storeKind()` | Kde klíče jsou | `PlatformSecretStore::backendName()` |
|---|---|---|---|
| macOS | `macos_secure_enclave` | čip Secure Enclave (jen podepsaná aplikace s entitlementem klíčenky) | `macos_keychain` |
| macOS | `macos_keychain` | klíčenka přihlášení (bez čipu, nebo `use_hardware = false`) | |
| Windows | `windows_tpm` | čip TPM 2.0 (Microsoft Platform Crypto Provider) | `windows_dpapi` |
| Windows | `windows_cng` | Microsoft Software Key Storage Provider (klíč chráněný DPAPI) | |
| Linux a ostatní | – | **zatím nic: `Unsupported`** (žádné softwarové klíče v souboru) | `unsupported` |
| Android, iOS | – | přes callbacky `ap_device_keys_callbacks` ([ap_c](ap_c.md)), ne tato komponenta | – |

## Závislosti

- Komponenty `core`, `util`, `io` (soukromá složka, zámek, soubory jen pro uživatele) a `crypto`
  (port `DeviceKeys`, P-256, náhoda).
- Systém: macOS `Security.framework` a `CoreFoundation`; Windows `ncrypt`, `crypt32`, `advapi32`.
- Připojení: `target_link_libraries(muj-cil PRIVATE ithaca::crypto_platform)`,
  `#include <ithaca/crypto/platform_device_keys.h>` a `<ithaca/crypto/platform_secret_store.h>`.

## Vlákna a real-time

- **Nic není RT-bezpečné.** Volání úložiště OS blokují (čip odpovídá desítky milisekund, první
  přístup ke klíčence může čekat na uživatele). Nevolat z audio ani z GUI vlákna.
- Metody `PlatformDeviceKeys` smí volat víc vláken – objekt je řadí vlastním zámkem.
- `open()` drží zámek souborem `<metadata_dir>/.ithaca_pdk_<id>.lock` po celou dobu života objektu:
  druhý proces (nebo druhý objekt) se stejným profilem dostane hned `Busy`.
- Funkce `PlatformSecretStore` lze volat z libovolného vlákna; souběžné `loadOrCreateSecret` téhož
  tajemství vrátí všem stejnou hodnotu (zápis jen „když ještě není“).

## Hlavičky

| Hlavička | K čemu je |
|---|---|
| `ithaca/crypto/platform_device_keys.h` | `PlatformDeviceKeys`, `PlatformDeviceKeys::Options` |
| `ithaca/crypto/platform_secret_store.h` | `PlatformSecretStore`, `kDefaultPlatformSecretSize` (32), `kMaxPlatformSecretSize` (4096) |

## `PlatformDeviceKeys`

`Options`:

| Pole | Význam |
|---|---|
| `service_name` | jméno služby v úložišti OS, např. `"ithaca.ap"` (povinné) |
| `account_or_profile_id` | rozliší profily; obvykle `profileIdFromDirectory(složka_profilu)` (povinné) |
| `metadata_dir` | složka pro značku a zámek; založí se jen pro uživatele (`io::ensurePrivateDirectory`) (povinná) |
| `create_if_missing` | `true` (výchozí): když klíče nejsou, založí je; `false`: `NotFound` |
| `use_hardware` | `true` (výchozí): nejdřív čip (Secure Enclave, TPM); `false`: rovnou `macos_keychain` / `windows_cng` |

Metody:

- `open(options)` → `Result<std::unique_ptr<PlatformDeviceKeys>>` – otevře, nebo založí. Nové klíče
  před zápisem značky projdou zkouškou (podpis + ověření, ECDH proti dočasnému klíči).
- `profileIdFromDirectory(cesta)` → 64 hex znaků (SHA-256 normalizované absolutní cesty).
- `deleteKeys(options)` → smaže klíče všech druhů, tajemství i značku (i bez otevření). Nic smazat = OK.
- `sign`, `signingPublicKey`, `agree`, `keyAgreementPublicKey` – port `DeviceKeys`.
- `deleteStoredKeys()` – smaže klíče tohoto objektu; další `sign` / `agree` vrátí `Device`.
- `storeKind()` – jméno úložiště z tabulky výše; `created()` – `true`, když `open()` klíče právě založil.

Pravidla (fail-closed):

- Značka je, ale klíč v OS chybí (smazaný, jiný uživatel, obnova systému) → `Device`. Nová identita
  se nezaloží; uživatel musí profil vědomě smazat (`deleteKeys`) a zařízení znovu spárovat.
- Klíč v OS je, ale značka chybí (osiřelý klíč) → `Format`. Řešení: `deleteKeys` a nové `open`.
- Značka nepatří uživateli nebo k ní má přístup někdo další → `VerificationFailed`.
- Veřejné klíče v OS se liší od značky → `VerificationFailed`.

## `PlatformSecretStore`

Statické funkce; `service`, `account` a `metadata_dir` jsou povinné na všech systémech (Windows
v `metadata_dir` drží obálku DPAPI `.ithaca_pss_<id>.bin`, macOS složku jen založí).

| Funkce | Co dělá |
|---|---|
| `loadOrCreateSecret(service, account, dir, size = 32)` | načte, nebo založí náhodné tajemství; jiná uložená délka = `Format` (nepřepíše se) |
| `storeSecret(service, account, dir, bajty)` | uloží nebo přepíše 1–4096 B |
| `loadSecret(service, account, dir)` | načte; chybí = `NotFound` |
| `deleteSecret(service, account, dir)` | smaže; nic smazat = OK |
| `backendName()` | `"macos_keychain"`, `"windows_dpapi"`, `"unsupported"` |

Tajemství se vrací jako `crypto::SecretBytes` (při zániku se vynuluje) a nikdy se neobjeví v textu
chyby ani v logu.

## Chyby

| Kód | Kdy |
|---|---|
| `InvalidArgument` | prázdné jméno služby, účtu nebo složky; délka tajemství mimo 1–4096 |
| `NotFound` | `create_if_missing = false` a klíče nejsou; tajemství není |
| `Busy` | profil má otevřený jiný objekt nebo proces; souběžný zápis tajemství se nepodařilo dokončit |
| `Device` | úložiště OS operaci odmítlo nebo klíč, který značka slibuje, chybí |
| `Format` | osiřelý klíč bez značky; poškozená značka; tajemství jiné délky |
| `VerificationFailed` | značka s cizími právy; veřejné klíče se neshodují |
| `Unsupported` | systém bez úložiště (Linux); čip bez oprávnění, když není náhradní druh |
| `Io` | složku nebo značku nejde vytvořit či přečíst |

## Příklad

Překládá se jako test `test_crypto_platform_example` (`tests/crypto_platform/example_crypto_platform.cpp`).

```cpp
#include <ithaca/crypto/platform_device_keys.h>
#include <ithaca/crypto/platform_secret_store.h>
#include <ithaca/io/private_file.h>

#include <cstdio>
#include <string>

using namespace ithaca;

int openProfileKeys(const std::string& profile) {
    if (const Status dir = io::ensurePrivateDirectory(profile); !dir.ok()) return 1;
    const Result<std::string> profile_id = crypto::PlatformDeviceKeys::profileIdFromDirectory(profile);
    if (!profile_id.ok()) return 1;

    crypto::PlatformDeviceKeys::Options options;
    options.service_name = "ithaca.example";
    options.account_or_profile_id = profile_id.value();
    options.metadata_dir = profile;
    auto keys = crypto::PlatformDeviceKeys::open(options);
    if (!keys.ok()) {
        if (keys.error().code == ErrorCode::Unsupported) return 0;   // Linux: úložiště OS zatím není
        std::fprintf(stderr, "klice: %s\n", keys.error().message.c_str());
        return 1;
    }
    std::printf("uloziste: %s, nove: %d\n", keys.value()->storeKind().c_str(), keys.value()->created() ? 1 : 0);

    // Klíč místní databáze jako tajemství OS (32 B).
    const Result<crypto::SecretBytes> db_key =
        crypto::PlatformSecretStore::loadOrCreateSecret("ithaca.example", "db-key", profile);
    return db_key.ok() ? 0 : 1;
}
```

### Příklad v Pythonu

Balíček `ithaca.ap.platform` (nad C API, [ap_python](ap_python.md)); spouští ho
`test_ap_python` (`python/tests/ap_api/test_platform.py`).

```python
from ithaca import ap
from ithaca.ap import platform

def open_profile_keys(profile: str):
    platform.ensure_private_directory(profile)
    try:
        keys = platform.PlatformDeviceKeys.open("ithaca.example", profile)
    except ap.ApError as error:
        if error.name == "Unsupported":      # Linux: úložiště OS zatím není
            return None
        raise
    print("uloziste:", keys.store_kind, "nove:", keys.created)
    db_key = platform.load_or_create_secret("ithaca.example", "db-key", profile)   # 32 B
    return keys, db_key

# Fasáda s klíči v úložišti OS (služba "ithaca.ap", značka ve složce profilu):
#   with ap.Device("/cesta/k/profilu", key_store="platform") as device: ...
```

## Testy

- `test_crypto_platform_device_keys` – založení, podpis a dohoda, znovuotevření, značka bez
  tajemství (171 B), chybějící klíč v OS → `Device`, osiřelý klíč → `Format`, poškozená značka,
  volná práva značky, `Busy`, `deleteStoredKeys`, `use_hardware = false`; na Linuxu `Unsupported`.
- `test_crypto_platform_secret_store` – neplatné argumenty na všech systémech, založení / načtení /
  přepis / smazání, jiná délka se nepřepíše, ve složce není tajemství v otevřeném tvaru, 8 vláken
  `loadOrCreateSecret` dostane stejnou hodnotu.
- Testy na macOS zkouší `macos_keychain` (Secure Enclave nepodepsaný testovací program nedostane).

## Co zatím chybí

- **Linux:** trvalé úložiště (Secret Service přes D-Bus nebo TPM2). Jaderný keyring uživatele (`@u`)
  se nepoužívá – zmizí při odhlášení nebo restartu a s ním by zmizela identita zařízení.
- **Windows:** kód je přeložený jen proti hlavičkám mingw-w64 (kontrola syntaxe); testy na Windows
  zatím neběžely.
- **Secure Enclave:** v CTest se nezkouší (vyžaduje podepsanou aplikaci s entitlementem).
- Převod existujícího softwarového profilu (`ap.device_keys`) do úložiště OS – profil se zakládá znovu
  a zařízení se znovu spáruje.
