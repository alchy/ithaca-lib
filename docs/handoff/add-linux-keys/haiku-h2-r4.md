VERDIKT: **s výhradami**

Nástroje jsem nepoužil. Ukázky níže jsem nepřeložil ani nespustil, takže jejich správnost ověří agent (`-std=c++20` a Python 3). Pracoval jsem jen s předaným dokumentem a slovníčkem, bez kódu a hlaviček. Protože jde o poslední kolo a zbývají blokující a podstatné výhrady, jdou podle manifestu do cíleného review jedním agentem Opus.

## VÝHRADY

- **[blokující] `allow_software_file = false` nechrání existující profil.** Options, pasáž „Platí jen pro zakládání: existující značka `linux_file` se otevře“. Aplikace, která takovou politiku nastaví, dál tiše běží se softwarovými klíči v souboru, což je přesně nález C-07, který komponenta řeší. Doporučený postup („po `open()` s `created()` = true klíče smazat“) navíc funguje jen pro čerstvý profil a plaintext klíč nejdřív zapíše. Návrh: při `allow_software_file = false` vrátit `Unsupported` i pro existující `linux_file` a nic nemazat. Smazání nechat volajícímu jako explicitní krok.
- **[podstatná] `DeviceKeyStorage::File` označuje dvě různé bezpečnostní úrovně.** `windows_cng` (klíč chráněný DPAPI) a `linux_file` (jen práva 0600) jsou ve výčtu stejná hodnota. Chyba v aplikaci, která se větví jen podle `storage()`, povede k tomu, že Linux bez trezoru projde jako chráněné úložiště. Návrh: samostatná hodnota pro softwarový soubor nebo v tabulce výslovně napsat, že rozhodovat se musí podle `storeKind()`.
- **[podstatná] `deleteKeys` u značky `linux_file` při zamčeném trezoru.** Vrátí `Device`, ale soubor klíčů a značka se smažou. U značky `linux_keyring` se naopak nesmaže nic. Volající tak nepozná, zda je hotovo. Položka `pdk/v1` v trezoru může zůstat osiřelá, a další `open()` pak vrátí `Format`. Návrh: popsat pořadí a výsledek, buď vrátit OK a položku uklidit později, nebo nemazat nic a vrátit `Device`.
- **[podstatná] Chyba `link()` není popsána.** Při `EEXIST` (cíl existuje) nebo na souborových systémech bez pevných odkazů (FAT, exFAT, některé síťové svazky) nedokumentace uvádí, jaký kód `open()` vrátí. Hádal jsem `Io`. Návrh: uvést kód a postup.
- **[podstatná] Poškozený záznam tajemství na Linuxu nemá cestu ven.** Tabulka radí „nejdřív `deleteSecret`“. Když trezor není dostupný, `deleteSecret` vrátí `Device` a záznam nechá. Nelze tedy poznat, zda jde o ukazatel, a výsledek je trvalý `Device` bez popsaného řešení. Návrh: popsat postup pro tento případ.
- **[podstatná] `Busy` bez pokynu pro opakování.** U `open()` a `deleteKeys()` není uvedena doba čekání, počet pokusů ani to, zda se stav sám uvolní. U tajemství je zmínka „krátká pauza“. Návrh: doplnit jednotně.
- **[podstatná] Výčet `ErrorCode` nesedí s tabulkami a slovníčkem.** Výčet obsahuje `Timeout` a `Cancelled`, ale tabulka chyb je nepoužívá (timeout trezoru je `Device`). Pojem „Chyba ap“ ve slovníčku vyjmenovává kategorie bez `Format`, `Device` a `Timeout`. Návrh: sjednotit výčet i slovníček.
- **[podstatná] Přístup k chybě u `Status` a `Result` není jednoznačný.** Doc píše, že `Status` je totéž co `Error` a má přímo `code` a `message`. U `Result` je to `error().code`. Není jasné, zda `Status` má metodu `error()`. Návrh: jeden řádek v Pojmech s příkladem.
- **[podstatná] `fsync` složky po `link()` se záměrně nehlásí.** Doc to uvádí, ale bez zdůvodnění a bez komentáře v kódu. Zapisovaná data jsou pak v nejistém stavu bez signálu pro volajícího. Návrh: zdůvodnit a hlásit `Io`, nebo popsat, proč je to bezpečné.
- **[podstatná] Překryv s existujícími komponentami (viz 2a).** Zámek a práva souborů se překrývají s `ap_profile`, privátní zápis, čtení a skartace s `io`. Důvody pro vlastní kód (jiný kód chyby, pevné jméno dočasného souboru, `fsync` složky) jsou jen v doc, ne v hlavičce souboru.
- **[drobná] Chybějící popis výstupu `describe()`** v Python části.
- **[drobná] Názvy parametrů se liší:** C++ `create_if_missing`, Python `create`, C API `allow_software_file`.
- **[drobná] Slovníček a doc se rozcházejí v tom, kdo loguje `fallback.used`.** Slovníček říká „runtime“, doc říká „aplikace“.
- **[drobná] `EEXIST` a `link()` jsou použity bez vysvětlení.**

## Odpovědi na otázky

**1. Napsal bych podle toho kód?** Ano pro základní tok: `profileIdFromDirectory`, `PlatformDeviceKeys::open`, `loadOrCreateSecret` a čtení `storeKind()` a `created()`. Linuxovou větev (záložní cesta, `allow_software_file`, `Busy`, `deleteKeys`) bych napsal jen s hádáním a s výhradami výše.

**2. Co jsem musel hádat:**
- že `ErrorCode` je v `ithaca` (příklad v doc používá `using namespace ithaca`);
- že `Status` má přímo `.code` a `.message`, a že `Result` vrací `value()` jako referenci a `take()` jako přesun;
- že `SecretBytes::view()` vrací `ByteView`, jehož `size()` je použitelné (převzato z doc, typ je mimo tento vstup);
- že `open()` založí složku profilu sám (doc to říká jen v popisu `metadata_dir`);
- kam jít při `Busy` (počet pokusů a pauzu jsem zvolil sám);
- že `allow_software_file = false` vrátí `Unsupported` i při existující značce, což je opak toho, co doc píše;
- jména atributů výjimek v Pythonu (`name`, `code`, `message`);
- že logování má aplikace, ne knihovna (vypisuji na stderr jako náhradu za `ap_events`).

**2a. Překryv s ithaca-lib:** Podle `docs/README.md` a seznamu `docs/api/*.md`:
- `crypto` definuje port `DeviceKeys` a tajné bajty `SecretBytes`. `PlatformDeviceKeys` je jeho implementace, takže to není duplicita, ale rozšíření.
- `io` má soukromý soubor (zápis, čtení s fail-closed, skartaci). `linux_file` a záznam tajemství si dělají stejnou práci. Rozdíl je v kódu chyby a ve `fsync` složky, ten důvod je jen v doc.
- `ap_profile` má práva souborů v profilu, zámek proti druhému procesu a chování k poškozeným souborům. Zámek `.ithaca_pdk_<id>.lock` je druhý zámek nad profilem. Doc sám říká, že zámek profilu existuje v `ap_profile`.

Doporučení: u `io` a `ap_profile` buď použít existující, nebo do hlavičky souboru doplnit písemný důvod vlastní implementace. Konkrétní porovnání s `ap_profile.md` a `io.md` nelze z tohoto vstupu udělat, je to mimo rozsah.

**3. Co je nejasné:** Výhrady výše, hlavně: chování při `link()`, pořadí a výsledek `deleteKeys` na Linuxu, obnova z poškozeného záznamu tajemství, rozlišení `File`, `Timeout` a `Status`.

**4. Co bych zlepšil:**
- v jedné tabulce pro Linux popsat každý stav (značka, trezor, soubor, výsledek a co volající dělá);
- zdůvodnit `fsync` a `link()` v doc a komentářem v kódu;
- přidat příklad pro `allow_software_file = false` s existujícím profilem;
- sjednotit výčet `ErrorCode` se slovníčkem;
- doplnit příklad Pythonu s obnovou při `Busy`.

## UKÁZKA C++20 (není přeložena)

```cpp
// Ukazka: klice zarizeni a tajemstvi v uloziti OS (C++20).
// Komentare bez diakritiky podle manifestu.
#include <ithaca/crypto/platform_device_keys.h>
#include <ithaca/crypto/platform_secret_store.h>
#include <ithaca/io/private_file.h>

#include <chrono>
#include <cstdio>
#include <memory>
#include <string>
#include <thread>

using namespace ithaca;

namespace {

constexpr const char* kService = "ithaca.example";
constexpr int kBusyAttempts = 5;                 // Busy: zkusit znovu, nejvyse 5 pokusu
constexpr auto kBusyPause = std::chrono::milliseconds(300);

void reportError(const char* where, ErrorCode code, const std::string& message) {
    // Zapis do logu patri aplikaci (katalog ap_events). Text chyby neobsahuje tajemstvi.
    std::fprintf(stderr, "%s: kod %d: %s\n", where, static_cast<int>(code), message.c_str());
}

// Otevre nebo zalozi klice zarizeni. Vraci nullptr pri jakekoli chybe.
std::unique_ptr<crypto::PlatformDeviceKeys> openDeviceKeys(const std::string& profile_dir,
                                                           bool allow_software_file) {
    // Slozku profilu zalozi open() sam; zde ji chceme mit s pravy jen pro uzivatele hned.
    const Status dir = io::ensurePrivateDirectory(profile_dir);
    if (!dir.ok()) {
        reportError("slozka profilu", dir.code, dir.message);
        return nullptr;
    }
    const Result<std::string> profile_id = crypto::PlatformDeviceKeys::profileIdFromDirectory(profile_dir);
    if (!profile_id.ok()) {
        reportError("id profilu", profile_id.error().code, profile_id.error().message);
        return nullptr;
    }

    crypto::PlatformDeviceKeys::Options options;
    options.service_name = kService;
    options.account_or_profile_id = profile_id.value();
    options.metadata_dir = profile_dir;
    options.allow_software_file = allow_software_file;

    for (int attempt = 1;; ++attempt) {
        auto keys = crypto::PlatformDeviceKeys::open(options);
        if (keys.ok()) {
            auto opened = keys.take();
            // File je windows_cng (DPAPI) i linux_file (jen prava 0600), proto rozlisujeme podle storeKind().
            if (opened->storeKind() == "linux_file") {
                if (!allow_software_file) {
                    // Existujici softwarovy profil: nepouzijeme ho, ale ani nemazeme (identita by zanikla).
                    reportError("klice", ErrorCode::Unsupported, "softwarove klice (linux_file) nejsou povoleny");
                    return nullptr;
                }
                std::fprintf(stderr, "varovani: klice jsou v souboru profilu (linux_file), duvod: %s\n",
                             opened->fallbackReason().c_str());
            }
            return opened;
        }
        const ErrorCode code = keys.error().code;
        if (code == ErrorCode::Busy && attempt < kBusyAttempts) {
            std::this_thread::sleep_for(kBusyPause);
            continue;
        }
        reportError("klice zarizeni", code, keys.error().message);
        return nullptr;
    }
}

int checkDbKey(const std::string& profile_dir) {
    Result<crypto::SecretBytes> key =
        crypto::PlatformSecretStore::loadOrCreateSecret(kService, "db-key", profile_dir);
    if (!key.ok()) {
        reportError("tajemstvi db-key", key.error().code, key.error().message);
        return 1;
    }
    const crypto::SecretBytes& secret = key.value();
    if (secret.view().size() != crypto::kDefaultPlatformSecretSize) {
        std::fprintf(stderr, "tajemstvi db-key ma neocekavanou delku\n");
        return 1;
    }
    // Klic pouzit tady, nikam ho nevypisovat. SecretBytes se pri zaniku vynuluje.
    return 0;
}

}  // namespace

int main(int argc, char** argv) {
    if (argc < 2) {
        std::fprintf(stderr, "pouziti: %s <slozka-profilu>\n", argv[0]);
        return 2;
    }
    const std::string profile_dir = argv[1];
    auto keys = openDeviceKeys(profile_dir, /*allow_software_file=*/true);
    if (!keys) return 1;
    std::printf("uloziste: %s, nove: %d\n", keys->storeKind().c_str(), keys->created() ? 1 : 0);
    return checkDbKey(profile_dir);
}
```

## UKÁZKA PYTHON 3 (nespuštěna)

```python
# Ukazka: klice zarizeni a tajemstvi v uloziti OS (Python 3).
# Komentare bez diakritiky podle manifestu.
import sys
import time

from ithaca import ap
from ithaca.ap import platform

SERVICE = "ithaca.example"
BUSY_ATTEMPTS = 5
BUSY_PAUSE_S = 0.3


def report(where, error):
    # Text chyby neobsahuje tajemstvi. Zapis do logu patri aplikaci (ap_events).
    print(f"{where}: {error.name} ({error.code}): {error.message}", file=sys.stderr)


def open_device_keys(profile_dir, allow_software_file):
    for attempt in range(1, BUSY_ATTEMPTS + 1):
        try:
            keys = platform.PlatformDeviceKeys.open(
                SERVICE, profile_dir, allow_software_file=allow_software_file)
            break
        except ap.ApError as error:
            if error.name == "Busy" and attempt < BUSY_ATTEMPTS:
                time.sleep(BUSY_PAUSE_S)
                continue
            report("klice zarizeni", error)
            return None
    # "linux_file" = softwarove klice v souboru profilu.
    if keys.store_kind == "linux_file":
        if not allow_software_file:
            print("klice: softwarove klice (linux_file) nejsou povoleny", file=sys.stderr)
            return None
        print(f"varovani: klice v souboru profilu, duvod: {keys.fallback_reason}", file=sys.stderr)
    return keys


def check_db_key(profile_dir):
    try:
        key = platform.load_or_create_secret(SERVICE, "db-key", profile_dir)
    except ap.ApError as error:
        report("tajemstvi db-key", error)
        return 1
    try:
        if len(key) != 32:
            print("tajemstvi db-key ma neocekavanou delku", file=sys.stderr)
            return 1
        # Klic pouzit tady. bytes nejdou vynulovat, proto ho drzime jen nezbytnou dobu.
        return 0
    finally:
        del key


def main(argv):
    if len(argv) < 2:
        print(f"pouziti: {argv[0]} <slozka-profilu>", file=sys.stderr)
        return 2
    keys = open_device_keys(argv[1], allow_software_file=True)
    if keys is None:
        return 1
    print(f"uloziste: {keys.store_kind}, nove: {keys.created}")
    return check_db_key(argv[1])


if __name__ == "__main__":
    sys.exit(main(sys.argv))
```

## CO JSEM HÁDAL

- Namespace `ErrorCode` (`ithaca`) a přístup `Status.code` a `Result::error().code`.
- Význam `value()` (reference) a `take()` (přesun), `SecretBytes::view()`.
- Že `open()` zakládá složku profilu sám.
- Reakci na `Busy` (5 pokusů, 300 ms) jsem zvolil sám, doc ji nestanoví.
- Že `allow_software_file = false` při existující značce `linux_file` musí vrátit `Unsupported` (doc říká opak, rozhodnutí je moje a je v výhradě 1).
- Atributy výjimek Pythonu `name`, `code`, `message`.
- Logování přes stderr jako náhradu za `ap_events`.
