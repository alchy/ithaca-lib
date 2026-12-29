# `ithaca::crypto_platform` – klíče a tajemství v úložišti operačního systému (komponenta `crypto_platform`)

Cíl CMake `ithaca::crypto_platform` (statická knihovna). Staví se jen s volbou
`ITHACA_LIB_WITH_AP=ON`. Doplněk S19 body 17 a 18 (nález auditu C-07: klíče zařízení na desktopu
ležely v souboru). Doplněk `add/linux-keys` přidal Linux: systémový trezor Secret Service, a když
není (server bez grafiky), soubor v profilu.

## Pojmy

| Pojem | Význam |
|---|---|
| S19, bod 17–20 | Položky seznamu doplňků ithaca-lib („S19“) z plánu převzetí; tato stránka popisuje body 17 (klíče zařízení) a 18 (tajemství). Audit C-07 = nález, že klíče zařízení ležely v souboru. |
| profil | Složka s daty jednoho zařízení (`metadata_dir`); u fasády [ap_device](ap_device.md) je to složka profilu. |
| úložiště OS | Místo pro klíče a tajemství, které spravuje systém: macOS klíčenka (Keychain) a čip Secure Enclave, Windows DPAPI (šifrování vázané na přihlášeného uživatele), CNG/KSP (poskytovatel klíčů Windows) a čip TPM 2.0. |
| P-256, Low-S, SEC1, RT | P-256 je eliptická křivka klíčů. Low-S je kanonický tvar podpisu (složka `s` v dolní polovině rozsahu). SEC1 je nekomprimovaný tvar veřejného klíče, 65 B začínajících bajtem `0x04`. RT jsou „real-time“ vlákna (zvuk), kde se nesmí blokovat. Podrobně [crypto](crypto.md) (Pojmy). |
| port `DeviceKeys` | Rozhraní (abstraktní třída) `crypto::DeviceKeys` pro klíče zařízení: `sign`, `agree`, veřejné klíče a `deleteStoredKeys`. Kód nad ním neví, kde klíče leží; `PlatformDeviceKeys` je jedna jeho implementace ([crypto](crypto.md)). |
| `Result`, `Status`, `ErrorCode` | Chyba jako návratová hodnota ([core](core.md)). `Status` je totéž co `Error`: `ok()`, pole `code` (`ErrorCode`) a `message`. `Result<T>` má `ok()`, `value()`, `take()` (přesune hodnotu ven) a `error()` (vrací `Error`). `ErrorCode` je výčet `Ok`, `InvalidArgument`, `NotFound`, `Io`, `Format`, `Unsupported`, `Busy`, `Cancelled`, `Timeout`, `Device`, `Internal`, `VerificationFailed`. |
| značka | Soubor `.ithaca_pdk_<id>.bin` ve složce profilu s druhem úložiště a **veřejnými** klíči; tajemství v něm není. |
| Secret Service | Systémový trezor tajemství na Linuxu, dostupný přes D-Bus relace uživatele (např. GNOME Keyring, KWallet). Knihovna k němu mluví přes libsecret. Bez grafického přihlášení (SSH na server) obvykle není. |
| D-Bus relace | Sběrnice zpráv přihlášeného uživatele (`DBUS_SESSION_BUS_ADDRESS` nebo `$XDG_RUNTIME_DIR/bus`). Když není, trezor se ani nezkouší. |
| libsecret | Systémová knihovna (`libsecret-1`) pro Secret Service. Při překladu volitelná: bez ní zbude jen souborová záloha. |
| výchozí kolekce | Sbírka položek v trezoru, kam se ukládá (alias `default`, obvykle „login“). Zamčená kolekce = trezor je, ale nepustí. |
| `link` bez přepisu | Systémové volání `link()`: vytvoří druhé jméno (pevný odkaz) už zapsaného souboru a selže s chybou `EEXIST` („jméno už existuje“), když cílové jméno existuje. Tak vznikne soubor „jen když ještě není“ bez okna mezi kontrolou a zápisem. |
| `secret-tool` | Program z balíčku libsecret pro práci s trezorem z příkazové řádky (hledání a mazání položek podle atributů). |
| záložní cesta | Když první druh úložiště při **zakládání** není k dispozici (`Unsupported`), `open()` použije další druh a důvod dá do `fallbackReason()`. U uložených klíčů se nikdy nepoužije. |
| `ap` (Python) | Balíček `ithaca.ap` – Python nad C API knihovny ([ap_python](ap_python.md)); chyby jsou výjimky `ap.ApError` s atributy `name` (jméno kódu, např. `"Unsupported"`), `code` a `message`. |

## Účel

Dvě věci, obě v úložišti, které spravuje operační systém, ne v souboru aplikace. Výjimky (soubor):

- druh `windows_cng` (`DeviceKeyStorage::File`): klíč leží v souboru, ale ten spravuje Windows
  (softwarový KSP) a chrání ho DPAPI, ne aplikace. Přípustný stav na Windows bez TPM.
- Linux bez trezoru (**souborová záloha**): klíče zařízení druhu `linux_file` (`DeviceKeyStorage::File`)
  i tajemství `PlatformSecretStore` leží v souboru profilu chráněném jen právy 0600. Je to vědomá
  výjimka z pravidla „nikdy slabší úložiště“ (rozhodnutí pro server bez grafiky, kde trezor není):
  platí jen při **zakládání**, nikdy u uložených dat, a je vidět ve stavu (`storeKind()`, `storage()`,
  `fallbackReason()`, `backendName()`). Kdo ji nechce, otevírá s `allow_software_file = false`: bez
  trezoru pak `open()` vrátí `Unsupported` a nic nezaloží, a existující profil `linux_file` také
  `Unsupported` (nic se nesmaže; přechod do trezoru = `deleteKeys` a nový `open()`).

Aplikace stav pozná ze `storage()` a má ho uživateli ukázat. **Pozor:** `DeviceKeyStorage::File`
znamená dvě různé úrovně ochrany (`windows_cng` chráněný DPAPI, `linux_file` jen práva 0600).
O bezpečnostní politice proto rozhodujte podle `storeKind()`, ne podle `storage()`.

Aplikace obvykle **nepoužívá `PlatformDeviceKeys` přímo**: C API `ap_device_open` s `"key_store": "platform"`
(Python `ap.Device(..., key_store="platform")`) klíče otevře v [ap_c](ap_c.md) a předá je fasádě
[ap_device](ap_device.md); druh úložiště je pak v `DeviceStatus::key_store`. C++ fasáda sama na
`crypto_platform` nezávisí (dostane hotový port `DeviceKeys`). Přímé použití je pro
kód, který stojí pod fasádou, a pro testy.

- **`PlatformDeviceKeys`** – identita zařízení (dva klíče P-256: podpisový a dohodový) jako
  implementace portu [`crypto::DeviceKeys`](crypto.md). Soukromé klíče z úložiště nikdy nevyjdou.
  Kód nad portem (profil, fasáda `Device`) se nemění.
- **`PlatformSecretStore`** – malé tajemství (např. klíč místní databáze, 32 B) uložené v úložišti
  OS pod jménem služby a účtu. Z Pythonu je dostupné přes `ithaca.ap.platform` i samostatný modul
  `ithaca.crypto` (`SecretStore`, `PlatformDeviceKeys`, `load_or_create_secret`, `store_secret`,
  `load_secret`, `delete_secret`, `secret_backend`).

Ve složce profilu zůstává jen **značka** (`.ithaca_pdk_<id>.bin`, 171 B): druh úložiště a dva
**veřejné** klíče s kontrolním součtem. Podle ní knihovna pozná, že klíče už existují – a když
v OS chybí, **nikdy nezaloží novou identitu potichu**.

| Systém | `storeKind()` | Kde klíče jsou | `PlatformSecretStore::backendName()` |
|---|---|---|---|
| macOS | `macos_secure_enclave` | čip Secure Enclave (jen podepsaná aplikace s entitlementem klíčenky) | `macos_keychain` |
| macOS | `macos_keychain` | klíčenka přihlášení (bez čipu, nebo `use_hardware = false`) | |
| Windows | `windows_tpm` | čip TPM 2.0 (Microsoft Platform Crypto Provider) | `windows_dpapi` |
| Windows | `windows_cng` | Microsoft Software Key Storage Provider (klíč chráněný DPAPI) | |
| Linux | `linux_keyring` | oba soukromé klíče jako jedna položka Secret Service (výchozí kolekce) | `linux_keyring` (trezor je) |
| Linux | `linux_file` | **softwarově** v souboru profilu `.ithaca_pdk_<id>.key` (práva 0600, složka 0700); jen když trezor není | `linux_file` (trezor není) |
| ostatní (BSD, …) | – | nic: `Unsupported` | `unsupported` |
| Android, iOS | – | přes callbacky `ap_device_keys_callbacks` ([ap_c](ap_c.md)), ne tato komponenta | – |

## Závislosti

- Komponenty `core`, `util`, `io` (soukromá složka, zámek, soubory jen pro uživatele) a `crypto`
  (port `DeviceKeys`, P-256, náhoda).
- Systém: macOS `Security.framework` a `CoreFoundation`; Windows `ncrypt`, `crypt32`, `advapi32`;
  Linux volitelně `libsecret-1` (CMake ji hledá přes pkg-config; volba `ITHACA_LIB_WITH_LIBSECRET`,
  výchozí `ON`). Bez ní překlad projde a Linux má jen `linux_file`. Balíček pro překlad:
  Debian/Ubuntu `libsecret-1-dev`, Fedora `libsecret-devel`.
- Připojení: `target_link_libraries(muj-cil PRIVATE ithaca::crypto_platform)`,
  `#include <ithaca/crypto/platform_device_keys.h>` a `<ithaca/crypto/platform_secret_store.h>`.

## Vlákna a real-time

- **Nic není RT-bezpečné.** Volání úložiště OS blokují (čip odpovídá desítky milisekund, první
  přístup ke klíčence může čekat na uživatele). Nevolat z audio ani z GUI vlákna.
- Metody `PlatformDeviceKeys` smí volat víc vláken – objekt je řadí vlastním zámkem. To je výjimka
  z obecného pravidla portu `DeviceKeys` v [crypto](crypto.md) (instance patří jednomu vláknu);
  pro `PlatformDeviceKeys` platí toto.
- `open()` drží zámek souborem `<metadata_dir>/.ithaca_pdk_<id>.lock` jen po dobu svého běhu (zakládání
  nebo otevírání): souběžné `open()` téhož profilu v jiném procesu dostane hned `Busy`. Otevřený objekt
  zámek nedrží – výhradní přístup k profilu za běhu hlídá zámek profilu v `ap_profile`. V Pythonu tedy
  není co uvolňovat; objekt stačí zahodit.
- `open()` a `deleteKeys()` blokují (úložiště OS, zámek souborem); volat z pracovního vlákna, ne z GUI.
- Funkce `PlatformSecretStore` lze volat z libovolného vlákna; souběžné `loadOrCreateSecret` téhož
  tajemství vrátí všem stejnou hodnotu (zápis jen „když ještě není“).

## Hlavičky

| Hlavička | K čemu je |
|---|---|
| `ithaca/crypto/platform_device_keys.h` | `PlatformDeviceKeys`, `PlatformDeviceKeys::Options` |
| `ithaca/crypto/platform_secret_store.h` | `PlatformSecretStore`, `kDefaultPlatformSecretSize` (32), `kMaxPlatformSecretSize` (4096) |
| `ithaca/io/private_file.h` | `Status io::ensurePrivateDirectory(const std::string& path)` – jen pokud volající chce složku profilu založit nebo zkontrolovat sám ještě před `open()` (komponenta [io](io.md)); `open()` ji jinak založí sám (Python `platform.ensure_private_directory(cesta)` vrací `None`, chyba = výjimka) |

## Signatury

<!-- doc-check: skip - vypis podpisu -->
```cpp
namespace ithaca::crypto {
inline constexpr size_t kDefaultPlatformSecretSize = 32;
inline constexpr size_t kMaxPlatformSecretSize = 4096;

class PlatformDeviceKeys final : public DeviceKeys {
public:
    struct Options { std::string service_name, account_or_profile_id, metadata_dir;
                     bool create_if_missing = true; bool use_hardware = true;
                     bool allow_software_file = true; };                // add/linux-keys
    static Result<std::unique_ptr<PlatformDeviceKeys>> open(const Options& options);
    static Result<std::string> profileIdFromDirectory(std::string_view profile_dir);
    static Status deleteKeys(const Options& options);
    Result<P256Signature> sign(ByteView message) override;          // r||s 64 B, Low-S
    P256PublicKey signingPublicKey() const override;                 // 65 B SEC1
    Result<SecretBytes> agree(ByteView peer_public_key) override;    // 32 B (X souradnice)
    P256PublicKey keyAgreementPublicKey() const override;
    Status deleteStoredKeys() override;
    std::string storeKind() const;
    bool created() const;
    DeviceKeyStorage storage() const;                                 // Enclave | Tpm | Keychain | File | Keyring
    std::string fallbackReason() const;                               // "" = bez zalozni cesty
};
enum class DeviceKeyStorage { Enclave, Tpm, Keychain, File, Keyring };   // platform_device_keys.h
const char* deviceKeyStorageName(DeviceKeyStorage storage) noexcept;     // "enclave" | "tpm" | "keychain" | "file" | "keyring"

class PlatformSecretStore {   // jen staticke funkce
public:
    static Result<SecretBytes> loadOrCreateSecret(std::string_view service, std::string_view account,
                                                  std::string_view metadata_dir, size_t size = kDefaultPlatformSecretSize);
    static Status storeSecret(std::string_view service, std::string_view account, std::string_view metadata_dir, ByteView secret);
    static Result<SecretBytes> loadSecret(std::string_view service, std::string_view account, std::string_view metadata_dir);
    static Status deleteSecret(std::string_view service, std::string_view account, std::string_view metadata_dir);
    static const char* backendName() noexcept;
};
}
```

`SecretBytes` a `ByteView` jsou z [crypto](crypto.md): bajty tajemství čte `secret.view()` (nebo
`data()` a `size()`); `ByteView` vznikne z `std::vector<uint8_t>` i z pole. Chyba ve `Status` i
`Result` je `error().code` (`ErrorCode`) a `error().message` (u `Status` přímo `code` a `message`).

Python: tajemství (`load_or_create_secret`, `load_secret`) se vrací jako `bytes`, které Python neumí
spolehlivě vynulovat. Držte ho co nejkratší dobu, nepište ho do logu ani do textu výjimky a předejte
ho rovnou tam, kde se použije.

Python (`from ithaca.ap import platform`): `ensure_private_directory(cesta)`, `is_private_directory(cesta) -> bool`,
`secret_backend() -> str`, `load_or_create_secret(service, account, metadata_dir, size=32) -> bytes`,
`store_secret(service, account, metadata_dir, secret: bytes)`, `load_secret(...) -> bytes`, `delete_secret(...)`,
`PlatformDeviceKeys.open(service, metadata_dir, *, account=None, create=True, use_hardware=True, allow_software_file=True)` (objekt
`DeviceKeys` s atributy `store_kind`, `storage` (`"enclave"`, `"tpm"`, `"keychain"`, `"file"`, `"keyring"`),
`fallback_reason` (text, `""` = bez záložní cesty), `created` a metodou `describe()`; `account=None` = id odvozené
z `metadata_dir` jako `profileIdFromDirectory`), `PlatformDeviceKeys.delete(service, metadata_dir, *, account=None)`.
Chyby všech funkcí `platform.*` (i `ensure_private_directory` a zakládání složky v `PlatformDeviceKeys.open`)
jsou výjimky `ap.ApError` (podtřídy `InvalidArgumentError`, `FormatError`, `VerificationFailedError`,
`InternalError`, `NotFoundError`, `UnsupportedError`; ostatní kódy jako `ap.ApError` s `name` = `"Busy"`, `"Device"`, `"Io"`).

## `PlatformDeviceKeys`

`Options`:

| Pole | Význam |
|---|---|
| `service_name` | jméno služby v úložišti OS, např. `"ithaca.ap"` (povinné) |
| `account_or_profile_id` | rozliší profily; obvykle `profileIdFromDirectory(složka_profilu)` (povinné) |
| `metadata_dir` | složka pro značku a zámek (povinná). `open()` ji sám založí s právy jen pro uživatele (`io::ensurePrivateDirectory`); volat `ensurePrivateDirectory` předem není nutné |
| `create_if_missing` | `true` (výchozí): když klíče nejsou, založí je; `false`: `NotFound` |
| `allow_software_file` | `true` (výchozí): na Linuxu bez trezoru se při zakládání použije souborová záloha `linux_file`. `false`: místo ní `open()` vrátí `Unsupported` a nic nezaloží (text chyby obsahuje `allow_software_file=false`); existující profil `linux_file` také `Unsupported`, nic se nesmaže. `deleteKeys` volbu ignoruje. Na macOS a Windows nic nemění. C API `"allow_software_file"`, Python `allow_software_file=` |
| `use_hardware` | Na Linuxu nic nemění (žádný druh není čip). Jinde: `true` (výchozí): nejdřív čip (Secure Enclave, TPM). Když čip na stroji není nebo k němu aplikace nemá oprávnění (`Unsupported` od čipu), `open()` **sám pokračuje** dalším druhem (`macos_keychain`, `windows_cng`); `Unsupported` vrátí, až když není žádný druh. Jiná chyba čipu (`Device`) se vrátí hned. `false`: čip se přeskočí. Platí jen pro zakládání: existující značka se otevře v úložišti, které uvádí (identita se nemění) |

Metody:

- `open(options)` → `Result<std::unique_ptr<PlatformDeviceKeys>>` – otevře, nebo založí. Nové klíče
  před zápisem značky projdou zkouškou: klíče v čipu / CNG a oba linuxové druhy podpis + ověření a ECDH
  proti dočasnému klíči, u `macos_keychain`, `linux_keyring` a `linux_file` navíc zpětné načtení
  uložených klíčů z úložiště.
- `profileIdFromDirectory(cesta)` → 64 hex znaků (SHA-256 normalizované absolutní cesty). Složka nemusí
  existovat (cesta se jen přepočte na absolutní); prázdná cesta → `InvalidArgument`.
- `deleteKeys(options)` → smaže klíče všech druhů platformy (u `macos_keychain` položku klíčenky se
  soukromými klíči, na Linuxu položku trezoru `pdk/v1` i soubor `.ithaca_pdk_<id>.key`) a značku, i bez
  otevření. Tajemství `PlatformSecretStore` téhož profilu **nemaže** (to je `deleteSecret`). Nic smazat = OK.
  Na Linuxu: značka `linux_keyring` a trezor nedostupný nebo zamčený → chyba (`Unsupported` / `Device`)
  a značka zůstane; u značky `linux_file` zamčený trezor vrátí chybu `Device` (položku trezoru nejde
  ověřit), ale soubor klíčů i značka se smažou – profil je pryč, `Device` jen hlásí, že v trezoru může
  zůstat osiřelá položka `pdk/v1`. Ta by při dalším `open()` vedla na `Format`; uklidí ji opakované
  `deleteKeys` po odemčení trezoru.
  Čip, ke kterému proces nemá přístup (macOS bez entitlementu, Windows bez TPM), vrátí `Unsupported`
  jen tehdy, když značka profilu říká, že klíče jsou právě v něm (jinak by smazání hlásilo úspěch a klíč
  v čipu zůstal); značka pak zůstane, takže další `deleteKeys` chybu hlásí znovu. Poškozená nebo cizí
  značka smazání neblokuje: druh klíčů je pak neznámý, `Unsupported` se nehlásí a klíč v čipu, který
  proces nevidí, může zůstat bez značky (při dalším `open()` s přístupem k čipu → `Format`, osiřelý klíč). Totéž platí pro klíčenku: když selže smazání tajemství druhu ze značky,
  značka zůstane. `deleteKeys` bere stejný zámek profilu jako `open()` (souběh = `Busy`); když složka profilu ještě neexistuje, není co zamknout a mazání běží bez zámku (souběh s prvním `open()` téhož profilu tím chráněn není – mazání a první založení profilu nespouštějte zároveň). Jen půlka páru v čipu (pád mezi založením klíčů) = `Format` při `open()`.
- `sign`, `signingPublicKey`, `agree`, `keyAgreementPublicKey` – port `DeviceKeys`. `sign` vrací
  `P256Signature` = `std::array<uint8_t, 64>` (r‖s, Low-S), bajty jsou přímo prvky pole
  ([crypto](crypto.md)). Python podpis nenabízí: klíče zařízení v Pythonu používá `ap.Device`
  (`key_store="platform"`), ne aplikace přímo.
- `deleteStoredKeys()` – smaže klíče tohoto objektu i značku (= `deleteKeys` s volbami objektu); další
  `sign` / `agree` vrátí `Device`.
- `storeKind()` – jméno úložiště z tabulky výše; `created()` – `true`, když `open()` klíče právě založil.
- `storage()` → `DeviceKeyStorage` (`Enclave`, `Tpm`, `Keychain`, `File`, `Keyring`; text přes
  `deviceKeyStorageName()` = `"enclave"`, `"tpm"`, `"keychain"`, `"file"`, `"keyring"`). `File` =
  `windows_cng` (softwarový KSP, klíč v souboru profilu Windows chráněný DPAPI) nebo `linux_file`
  (klíč v souboru profilu chráněný jen právy 0600). `Keyring` = `linux_keyring`. Hodnota `Keyring`
  přibyla na konec výčtu; `switch` nad výčtem ji má ošetřit.
- `fallbackReason()` – proč klíče nejsou v čipu, když `open()` při založení přešel na záložní úložiště
  (texty chyb čipu, např. `-34018` bez entitlementu nebo `errSecParam`, případně `use_hardware=false`;
  na Linuxu proč ne trezor, např. `linux_keyring: Secret Service unavailable (no D-Bus session bus)`);
  prázdné = bez záložní cesty nebo klíče jen otevřené podle značky. Důvod se neukládá: po dalším
  startu je prázdný i u `Keychain` / `File` (aplikace ho zaloguje při založení, kdy `created()` = `true`).
  Bez tajemství.

**Záložní cesta je vidět jen ve stavu, knihovna ji neloguje.** Na Linuxu je to i přechod na
`linux_file`: aplikace má po `open()` zapsat varování svým katalogem událostí (jméno události určuje
aplikace, ne tato knihovna; např. aplikace nad `ap_events` píše `fallback.used` s důvodem) a uživateli
ukázat, že klíče jsou softwarové. Protože `fallbackReason()` je neprázdný jen při založení, rozhoduje se
podle `storeKind()` / `storage()` při každém otevření. macOS mapuje `-34018`, `errSecNotAvailable`,
`errSecUnimplemented`, `errSecParam` i `errSecNoSuchAttr` na `Unsupported` čipu a `open()` pak použije
klíčenku. Aplikace po `open()` přečte `storage()` a `fallbackReason()` a nestandardní stav (klíče mimo čip)
zapíše přes `ap_events`.

```cpp
#include <ithaca/crypto/platform_device_keys.h>

#include <cstdio>

void reportStorage(const ithaca::crypto::PlatformDeviceKeys& keys) {
    const ithaca::crypto::DeviceKeyStorage storage = keys.storage();
    if (storage == ithaca::crypto::DeviceKeyStorage::Keychain || storage == ithaca::crypto::DeviceKeyStorage::File ||
        storage == ithaca::crypto::DeviceKeyStorage::Keyring) {
        // aplikace: udalost ap_events s duvodem; tady jen ukazka na stderr. Druh rozlisi storeKind():
        // "linux_file" = softwarove klice v souboru profilu (Linux bez trezoru).
        std::fprintf(stderr, "klice mimo cip (%s, %s): %s\n", ithaca::crypto::deviceKeyStorageName(storage),
                     keys.storeKind().c_str(), keys.fallbackReason().c_str());
    }
}
```

Pravidla (fail-closed):

- Značka je, ale klíč v OS chybí (smazaný, jiný uživatel, obnova systému) → `Device`. Nová identita
  se nezaloží; uživatel musí profil vědomě smazat (`deleteKeys`) a zařízení znovu spárovat.
- Klíč v OS je, ale značka chybí (osiřelý klíč) → `Format`. Řešení: `deleteKeys` a nové `open`.
  Čip, který proces nevidí (bez entitlementu), osiřelý klíč neukáže; `open()` pak založí klíče jinde.
  Profil bez značky žádnou platnou identitu neměl (značka se zapisuje až po zkoušce nových klíčů), takže
  se nic nenahrazuje; osiřelý klíč v čipu zůstane, dokud ho nesmaže `deleteKeys` z procesu s přístupem
  k čipu.
- Značka nepatří uživateli nebo k ní má přístup někdo další → `VerificationFailed`.
- Veřejné klíče v OS se liší od značky → `VerificationFailed`.

### Linux: trezor, nebo soubor

Pořadí při **zakládání**: `linux_keyring`, pak `linux_file`. Na soubor se přejde jen tehdy, když trezor
vrátí `Unsupported`:

| Stav trezoru | Zakládání (`open()` bez značky) | Otevření podle značky `linux_keyring` |
|---|---|---|
| je a výchozí kolekce je odemčená | `linux_keyring` | otevře; chybí-li položka v trezoru → `Device` |
| není: knihovna přeložená bez libsecret, chybí D-Bus relace, službu nikdo neposkytuje, není výchozí kolekce | `linux_file`, důvod ve `fallbackReason()` | `Device` (nikdy soubor ani nová identita) |
| výchozí kolekce je zamčená, nebo trezor operaci odmítl | `Device` (nic se nezaloží) | `Device` |

Co dělat při `Device` kvůli zamčenému trezoru: chybu ukázat uživateli (text chyby říká `locked`) a
zkusit znovu až po odemčení – v grafické relaci přihlášením nebo v aplikaci pro hesla, bez grafiky
např. `gnome-keyring-daemon --unlock` (heslo na standardním vstupu). Knihovna sama znovu nezkouší.
Na serveru, kde trezor nemá být, ho stačí nespouštět: pak trezor „není“ a použije se `linux_file`.

Položky v trezoru mají atributy `ithaca-kind` (`pdk/v1` = klíče zařízení, `pss/v1` = tajemství),
`ithaca-slot` (64 hex znaků SHA-256 jména) a u tajemství `ithaca-item` (náhodné id). `deleteKeys` maže
položku podle `ithaca-kind` a `ithaca-slot`; ověřit to jde např. `secret-tool search --all ithaca-kind pdk/v1`.

Které odpovědi trezoru znamenají „není“ (`Unsupported`) a které „odmítl“ (`Device`):

| Situace (libsecret / D-Bus) | Kód |
|---|---|
| knihovna přeložená bez libsecret | `Unsupported` |
| chybí D-Bus relace (`DBUS_SESSION_BUS_ADDRESS` prázdné a není `$XDG_RUNTIME_DIR/bus`) | `Unsupported` (libsecret se vůbec nevolá) |
| služba na sběrnici není: D-Bus chyby `ServiceUnknown`, `NameHasNoOwner`, `NoServer`, `SpawnServiceNotFound`; socket sběrnice bez posluchače | `Unsupported` |
| služba je nainstalovaná, ale nefunguje: spadlý démon (ostatní `Spawn*`), timeout, odepřený přístup | `Device` (nikdy tichý přechod na soubor) |
| `probe` prošel a další volání téže operace (zápis, zpětné čtení) vrátí „služba není“ (restart démona) | `Device` |
| položka je zamčená (i v jiné než výchozí kolekci) | `Device` |
| trezor nemá výchozí kolekci (alias `default`) | `Unsupported` |
| výchozí kolekce je zamčená | `Device` |
| jakákoli jiná chyba trezoru (odmítnutí, chyba D-Bus, timeout) | `Device` |
| položka s danými atributy není | `NotFound` (u klíčů se značkou a u tajemství s ukazatelem převedeno na `Device`) |

Profil se značkou `linux_file` zůstává v souboru, i když se trezor později objeví (nic se nepřesouvá).
Značka `linux_file` a chybějící soubor klíčů → `Device` (nikdy nová identita); soubor klíčů bez značky
→ `Format` (osiřelý klíč, uklidí `deleteKeys`).
Trezor se nikdy neptá na heslo: hledá se bez odemykání a zakládá se jen do výchozí kolekce ověřené jako
odemčená – zamčený trezor nebo položka je chyba `Device`. Zbývá jen úzké okno, kdy se kolekce zamkne
mezi kontrolou a založením položky; tehdy může okno odemčení vzniknout a volání čeká na uživatele.
Výběr úložiště závisí na prostředí procesu: první založení z cronu, služby systemd, `sudo` nebo SSH bez
D-Bus relace zvolí natrvalo `linux_file`, i když uživatel v grafickém sezení trezor má. Aplikace, která
to nechce, zakládá s `allow_software_file = false`.

Soubor klíčů `linux_file` (`.ithaca_pdk_<id>.key`, 104 B: hlavička, oba soukromé klíče, kontrolní součet
SHA-256 vázaný na profil):

- vzniká atomicky: dočasný soubor `<jméno>.tmp.<16 hex>` s právy 0600 → zápis → `fsync` → `link` bez
  přepisu → `fsync` složky. Jakmile je cíl na místě, zápis uspěl (selhání úklidu dočasného jména nebo
  `fsync` složky už se nehlásí, aby volající nesmazal, na co cíl ukazuje: obsah je zapsaný a `fsync`
  souboru prošel, riziko je jen ztráta jména po výpadku napájení). `EEXIST` znamená „už existuje“
  (u klíčů bez značky `Format`, u tajemství vyhraje dřívější zápis); souborový systém bez pevných odkazů
  (FAT, exFAT, některé síťové svazky) → `Io` – profil musí ležet na běžném linuxovém souborovém systému;
- čte se jen přes popisovač otevřený bez následování odkazu ve složce otevřené také bez následování odkazu.
  Odkaz (symlink), jiný než běžný soubor, cizí vlastník nebo práva pro skupinu či ostatní (u souboru
  i u složky) → `VerificationFailed`. Poškozený obsah → `Format`;
- maže se přepisem nulami, `fsync`, smazáním a `fsync` složky; odkaz ani cizí soubor se nemaže (`Io`).
  Smažou se i dočasné soubory `<jméno>.tmp.<16 hex>`, které po pádu zápisu zůstaly. Soubor s více
  odkazy (hardlink) se jen odpojí bez přepisu. Starý obsah při přepisu (`storeSecret`) zaniká bez nul.
  Na SSD, v souborových systémech s kopírováním při zápisu (Btrfs, ZFS), v žurnálu a v zálohách může
  starý obsah fyzicky zůstat – přepis je jen pojistka navíc (stejně jako `io::shredFile`).

Proč vlastní zápis a ne `io::writePrivateFile` / `io::readPrivateFile` ([io](io.md)): zápis v `io` má
pevné jméno dočasného souboru `<cíl>.tmp` (dva souběžné zápisy by si ho smazaly), neumí zápis bez
přepisu a nedělá `fsync` složky; čtení v `io` vrací u odkazu nebo cizího vlastníka `Io`, kdežto tato
komponenta slibuje `VerificationFailed`. Kód je vnitřní (není veřejné API).

Soubor chrání jen před jinými účty stroje. Správce stroje (root) i program pod stejným účtem klíče
přečte. Proto je to záloha, ne rovnocenné úložiště: aplikace ho má hlásit (viz výše).

## `PlatformSecretStore`

Statické funkce; `service`, `account` a `metadata_dir` jsou povinné na všech systémech (Windows
v `metadata_dir` drží obálku DPAPI `.ithaca_pss_<id>.bin`, macOS složku jen založí, Linux v ní drží
záznam `.ithaca_pss_<id>.bin`).

**Linux.** Záznam `.ithaca_pss_<id>.bin` (`<id>` = prvních 32 hex znaků SHA-256 z dvojice `service`,
`account`; práva 0600, kontrolní součet vázaný na `service` a `account`)
je vždy a obsahuje buď **ukazatel** na položku v Secret Service (náhodné id položky, tajemství je jen
v trezoru), nebo, když trezor při založení nebyl, **samotné tajemství** (soubor). Bez záznamu =
`NotFound`. Ukazatel a nedostupný nebo zamčený trezor = `Device`: `loadOrCreateSecret` pak nové
tajemství nezaloží a `storeSecret` tajemství z trezoru do souboru nepřesune. `deleteSecret` smaže
všechny položky slotu v trezoru (i osiřelé) a záznam; když je tajemství v trezoru a trezor není
dostupný, vrátí `Device` a záznam nechá. Zamčený trezor při zakládání = `Device`.

| Stav záznamu | Trezor | `loadSecret` | `loadOrCreateSecret` | `storeSecret` |
|---|---|---|---|---|
| není | je | `NotFound` | nové tajemství v trezoru + ukazatel | totéž |
| není | není | `NotFound` | nové tajemství v souboru | totéž |
| není | zamčený | `NotFound` | `Device` | `Device` |
| ukazatel | je | tajemství z trezoru | totéž (jiná délka = `Format`) | nová položka, nový ukazatel, stará položka se smaže |
| ukazatel | není / zamčený | `Device` | `Device` | `Device` (do souboru se nepřesune) |
| soubor | je | tajemství ze souboru | totéž (jiná délka = `Format`) | nové tajemství v trezoru + ukazatel |
| soubor | není | tajemství ze souboru | totéž | přepis souboru |
| soubor | zamčený | tajemství ze souboru | totéž | `Device` |
| poškozený | je | `Format` | `Format` | nové tajemství v trezoru + ukazatel |
| poškozený | není / zamčený | `Format` | `Format` | `Device` (mohl to být ukazatel). Cesta ven: odemknout nebo spustit trezor a `storeSecret` zopakovat; na serveru bez trezoru `deleteSecret` (poškozený záznam smaže, protože nejde o čitelný ukazatel) a znovu `loadOrCreateSecret` – původní tajemství je tím ztracené |

Odkaz, cizí vlastník nebo volná práva záznamu či složky = `VerificationFailed` u všech funkcí kromě
`deleteSecret` (ta odkaz ani cizí soubor nesmaže a vrátí `Io`).

| Funkce | Co dělá |
|---|---|
| `loadOrCreateSecret(service, account, dir, size = 32)` | načte, nebo založí náhodné tajemství; jiná uložená délka = `Format` (nepřepíše se) |
| `storeSecret(service, account, dir, bajty)` | uloží nebo přepíše 1–4096 B |
| `loadSecret(service, account, dir)` | načte; chybí = `NotFound` |
| `deleteSecret(service, account, dir)` | smaže; nic smazat = OK |
| `backendName()` | `"macos_keychain"`, `"windows_dpapi"`, Linux `"linux_keyring"` (trezor je, i zamčený) nebo `"linux_file"` (trezor není), jinde `"unsupported"`. Na Linuxu se ptá trezoru (D-Bus) při každém volání, takže může blokovat (nevolat z GUI vlákna), a říká, kam by šlo **nové** tajemství. |

Tajemství se vrací jako `crypto::SecretBytes` (při zániku se vynuluje) a nikdy se neobjeví v textu
chyby ani v logu. Omezení: mezikopie, které vytváří systém (macOS `CFData`, Windows výstup DPAPI
před zkopírováním), knihovna vynulovat neumí u `CFData`; výstup DPAPI vynuluje.

**Log:** komponenta sama neloguje (jako [crypto](crypto.md)); každý nestandardní stav vrací jako chybu
s anglickým textem bez tajemství a loguje ho volající (fasáda, aplikace) svým katalogem událostí.

## Chyby

| Kód | Kdy |
|---|---|
| `InvalidArgument` | prázdné jméno služby, účtu nebo složky; délka tajemství mimo 1–4096 |
| `NotFound` | `create_if_missing = false` a klíče nejsou; tajemství není |
| `Busy` | jiný proces nebo vlákno právě profil otevírá, zakládá nebo maže (zámek jen po dobu `open()` / `deleteKeys()`); u `loadOrCreateSecret` jen když tajemství během zakládání vzniklo a hned zmizelo (souběžné `deleteSecret`); na Linuxu i zápis a mazání tajemství, když zámek slotu `<metadata_dir>/.ithaca_pss_<id>.lock` drží jiný zápis nebo mazání déle než asi 5 s. Zámek se uvolní sám, jakmile druhá operace skončí (i při pádu procesu). Volající smí zkusit znovu: doporučeno 5 pokusů s pauzou 200 ms, pak chybu ukázat |
| `Device` | úložiště OS operaci odmítlo nebo klíč, který značka slibuje, chybí; Linux: zamčený trezor, nebo trezor nedostupný u klíčů a tajemství, které v něm jsou |
| `Format` | osiřelý klíč bez značky; poškozená značka; tajemství jiné délky |
| `VerificationFailed` | značka s cizími právy; veřejné klíče se neshodují; Linux: soubor klíčů nebo záznam tajemství je odkaz, patří jinému uživateli nebo má práva pro skupinu či ostatní (i jeho složka) |
| `Unsupported` | systém bez úložiště (mimo macOS, Windows, Linux); čip bez oprávnění, když není náhradní druh; Linux bez trezoru s `allow_software_file = false` |
| `Io` | složku nebo značku nejde vytvořit či přečíst |
| `Internal` | nedostatek paměti nebo neočekávaná odpověď systému (např. jiná délka výsledku ECDH); výsledek se nesmí použít |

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
        if (keys.error().code == ErrorCode::Unsupported) return 0;   // systém bez úložiště OS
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
        if error.name == "Unsupported":      # systém bez úložiště OS
            return None
        raise
    print("uloziste:", keys.store_kind, "nove:", keys.created)
    db_key = platform.load_or_create_secret("ithaca.example", "db-key", profile)   # 32 B
    return keys, db_key

# Fasáda s klíči v úložišti OS (služba "ithaca.ap", značka ve složce profilu):
#   with ap.Device("/cesta/k/profilu", key_store="platform") as device: ...
```

## Testy

**Úložiště OS jen na vyžádání.** Testy, které zapisují do skutečného úložiště OS (macOS klíčenka
uživatele, Windows DPAPI / CNG), běžný běh nespouští. Jsou oddělené od ostatních:
- programy `test_crypto_platform_os_device_keys` a `test_crypto_platform_os_secret_store`
  (`tests/crypto_platform/os_keystore/`) a `test_crypto_platform_example`;
- v `test_ap_python` testy `test_platform.py` nad `macos_keychain` / `windows_dpapi`.

Pravidla:
- Spustí je až proměnná prostředí `ITHACA_TEST_OS_KEYSTORE=1`:
  - ctest (macOS, Linux): `ITHACA_TEST_OS_KEYSTORE=1 ctest --test-dir build -L os_keystore`;
  - ctest (PowerShell): `$env:ITHACA_TEST_OS_KEYSTORE='1'; ctest --test-dir build -C Release -L os_keystore`;
  - Python: `ITHACA_TEST_OS_KEYSTORE=1 ctest --test-dir build -R test_ap_python`, nebo přímo
    `python -m unittest test_platform` ve složce `python/tests/ap_api` (s `AP_LIBRARY` jako v ctest).
- Bez ní hlásí ctest ty tři programy jako **Skipped**: mají štítek `os_keystore` a vypíší
  `ITHACA_OS_KEYSTORE_SKIPPED`. Testy Pythonu se přeskočí s důvodem; ten je vidět jen ve výpisu
  unittest, ctest hlásí `test_ap_python` jako Passed (štítek nemá, ostatní testy Pythonu běží vždy).
- `test_crypto_platform_device_keys` a `test_crypto_platform_secret_store` (neplatné argumenty, jména,
  `Unsupported`) do úložiště nezapisují a běží vždy.
- `ithaca-lib-run.sh` a `ithaca-lib-run.ps1` bez proměnné štítek `os_keystore` vynechají (`ctest -LE os_keystore`).
- Proměnnou neexportuj natrvalo. Testy zakládají položky (`ithaca.test.*`, `ithaca.example.test.*`,
  služba `ithaca.ap`) a po sobě je mažou, ale při pádu může položka zůstat.
- macOS: položka, kterou založil jiný build testovacího programu, může vyvolat dialog přístupu ke klíčence.
- Linux: programy `os_keystore/` skutečný trezor nepoužívají ani s proměnnou: vypíší značku a ctest je
  hlásí jako Skipped (linuxové úložiště zkouší `test_crypto_platform_linux_*` s falešným trezorem, viz níže). Příklad
  `test_crypto_platform_example` s proměnnou ale zapisuje do skutečného úložiště: Secret Service, nebo
  soubor `linux_file`.

- `test_crypto_platform_os_device_keys` – založení, podpis a dohoda, znovuotevření, značka bez
  tajemství (171 B), chybějící klíč v OS → `Device`, osiřelý klíč → `Format`, poškozená značka,
  volná práva značky, `Busy`, `deleteStoredKeys`, `use_hardware = false` (macOS, Windows).
- `test_crypto_platform_device_keys` – neplatné volby a id profilu, `Unsupported` bez úložiště, jména úložišť.
- `test_crypto_platform_secret_store` – jméno backendu, neplatné argumenty a bajt 0 na všech systémech, `Unsupported`.
- `test_crypto_platform_os_secret_store` – založení / načtení /
  přepis / smazání, jiná délka se nepřepíše, ve složce není tajemství v otevřeném tvaru, 8 vláken
  `loadOrCreateSecret` dostane stejnou hodnotu.
- Testy na macOS zkouší `macos_keychain` (Secure Enclave nepodepsaný testovací program nedostane).
- `test_crypto_platform_linux_secret_file` – soubor tajemství: práva 0600/0700, odkaz, volná práva,
  cizí vlastník (jen pod rootem), zápis bez přepisu a souběh 8 vláken, smazání.
- `test_crypto_platform_linux_store` – `PlatformDeviceKeys` a `PlatformSecretStore` s linuxovým
  adaptérem a falešným trezorem: trezor → `linux_keyring`, bez trezoru → `linux_file` s důvodem, zamčený
  trezor = `Device`, značka `linux_keyring` bez trezoru = `Device`, čísla druhů ve značce (5, 6).
  Na macOS běží proti testovací knihovně `ithaca_crypto_platform_linux_sim` (stejné zdroje). Skutečný
  trezor testy nepoužívají; na Linuxu se OS úložiště v ostatních testech přeskakuje.

## Co zatím chybí

- **Linux:** TPM2 se nepoužívá (klíče v `linux_keyring` i `linux_file` jsou softwarové). Jaderný
  keyring uživatele (`@u`) se nepoužívá – zmizí při odhlášení nebo restartu a s ním by zmizela identita
  zařízení. Převod profilu `linux_file` do trezoru (když se trezor objeví později) není.
- **Windows:** kód je přeložený jen proti hlavičkám mingw-w64 (kontrola syntaxe); testy na Windows
  zatím neběžely.
- **Secure Enclave:** v CTest se nezkouší (vyžaduje podepsanou aplikaci s entitlementem).
- Převod existujícího softwarového profilu (`ap.device_keys`) do úložiště OS – profil se zakládá znovu
  a zařízení se znovu spáruje.
