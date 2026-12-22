VERDIKT: **s výhradami**

Nic blokujícího jsem nenašel. Hlavní cesta (otevřít klíče, zkontrolovat `storage()`, načíst tajemství, ošetřit `ErrorCode`) je z dokumentace jasná. Podstatné výhrady jsou u Linuxu: záložní režim `linux_file`, mazání klíčů a chování trezoru při chybách. Ukázky jsem **nepřeložil ani nespustil** (nástroje jsem neměl). Agent je musí ověřit: `g++ -std=c++20 -fsyntax-only` proti hlavičkám a `python3 -I` proti balíčku `ithaca.ap`.

## VÝHRADY

- **[podstatná] Mapování chyb trezoru na `linux_file` vs `Device` není jednoznačné.** Pravidlo říká, že na soubor se přejde jen tehdy, když trezor vrátí `Unsupported`. Tabulka ale řadí na soubor i stav „není výchozí kolekce“, a „trezor operaci odmítl“ dává `Device`. Není řečeno, které chyby D-Bus nebo libsecret patří do které skupiny (ServiceUnknown, chybějící kolekce, zamčeno, odmítnutí). Navrhuji tabulku *chyba trezoru → kód `ErrorCode`*.
- **[podstatná] Odmítnutí souborové zálohy při zakládání nemá API.** Dnes jde jen o „vytvořit, zkontrolovat, smazat“. Nové klíče tak chvíli leží v souboru, dokument neuvádí, jaký kód vrátit, a `deleteKeys` může selhat. Navrhuji volbu `allow_file_fallback` (výchozí `false`) nebo `Unsupported` při zakládání.
- **[podstatná] Rozsah `deleteKeys` na Linuxu.** Dokument říká, že smaže „klíče všech druhů, tajemství i značku“, ale `PlatformDeviceKeys` žádné tajemství nemá. Pokud se mají mazat záznamy `PlatformSecretStore` téhož profilu (třeba klíč DB), jde o kritický krok, který je nedefinovaný. Není také řečeno, co udělá `deleteKeys` při zamčeném trezoru u značky `linux_keyring` (vrátí `Device`? zůstane značka?). Pro klíčenku to říká jen věta „totéž platí“. Není jasné ani, zda `deleteStoredKeys()` maže značku. V ukázce jsem použil statické `deleteKeys`.
- **[podstatná] `use_hardware` na Linuxu není definováno.** Popis mluví o čipu. Nevím, zda `false` přeskočí trezor a jde rovnou na `linux_file`, nebo na Linuxu nic nedělá.
- **[podstatná] `PlatformSecretStore` na Linuxu není úplný.** Nejsou popsány: `storeSecret` při existujícím ukazateli (zapíše do trezoru? vrátí `Device`, když je nedostupný?), `storeSecret` bez záznamu, když trezor chybí (zapíše do souboru?), a `loadOrCreateSecret` s existujícím záznamem jiné délky mimo `Format`.
- **[podstatná] Odkazy mimo předané vstupy.** Tvrzení o `io` (`writePrivateFile`, `ensurePrivateDirectory`, `<cíl>.tmp`), `crypto` (`SecretBytes::view()`, `ByteView`, `Result::value()` const), `core` (`Result`, `Status`, `ErrorCode`), `ap_c`, `ap_device` (`key_store="platform"`, `with` nad `ap.Device`), `ap_python` a `ap_events` (`fallback.used`) jsem ověřit nemohl. Ukázky je předpokládají. Podle 1c to uvádím jako výhradu.
- **[podstatná] Duplicity (2a), viz níže.** Vlastní zámek `.ithaca_pdk_<id>.lock` a vlastní zápis soukromého souboru jsou odůvodněné, ale odůvodnění stojí na chování `io` a `ap_profile`, které jsem neviděl.
- **[drobná] Příklad C++ v dokumentaci** uvádí větev `Unsupported` jako „systém bez úložiště OS“. Na Linuxu k tomu nedojde, protože existuje záložní soubor. Příklad by měl ukázat rozhodnutí o `linux_file`.
- **[drobná] Název druhu úložiště.** Glosář píše „Linux keyring“, dokument `linux_keyring`. Sjednotit.
- **[drobná] Pojmy bez vysvětlení:** `link` (bez přepisu), `secret-tool`. Pojem `File` ve `storage()` znamená dvě různé věci (`windows_cng`, `linux_file`), doporučuji v textu vždy odkazovat na `storeKind()`.
- **[drobná] Zkouška nových klíčů** je popsána pro čip, CNG a klíčenku. Na Linuxu není řečeno, zda nějaká proběhne.

Poznámka k manifestu: jde o kritickou část (klíče zařízení a úložiště tajemství) a je to kolo 3 ze 4. Výhrady podstatné jsou, takže je nutné je opravit a pustit čtvrté kolo, nebo zbytek poslat jednomu Opus review.

## UKÁZKA C++20

```cpp
// Ukazka H2: klice zarizeni a tajemstvi v uloziti OS (Linux).
// Preklad (agent): g++ -std=c++20 -fsyntax-only -I<ithaca-lib>/include linux_keys.cpp
#include <ithaca/crypto/platform_device_keys.h>
#include <ithaca/crypto/platform_secret_store.h>
#include <ithaca/io/private_file.h>

#include <cstdio>
#include <memory>
#include <string>

using namespace ithaca;

namespace {

constexpr const char* kService = "ithaca.example";
constexpr const char* kDbAccount = "db-key";

void reportError(const char* what, const Error& err) {
    // Text chyby nesmi obsahovat tajemstvi, vypisujeme jen kod a zpravu.
    std::fprintf(stderr, "%s: kod=%d: %s\n", what, static_cast<int>(err.code), err.message.c_str());
}

const char* hintFor(ErrorCode code) {
    switch (code) {
        case ErrorCode::Device:             return "uloziste OS odmitlo operaci (zamceny trezor?)";
        case ErrorCode::Format:             return "osireleny klic nebo poskozena znacka: deleteKeys a nove open";
        case ErrorCode::VerificationFailed: return "znacka ma cizi prava nebo nesouhlasi verejne klice";
        case ErrorCode::Busy:               return "profil prave otevira jiny proces, zkuste pozdeji";
        case ErrorCode::NotFound:           return "klice nejsou a zakladani bylo vypnuto";
        case ErrorCode::Unsupported:        return "system bez uloziste OS";
        default:                            return "neocekavana chyba";
    }
}

// Vrati 0 pri uspechu, 1 pri chybe.
// allow_file_storage = false: klice v souboru profilu (linux_file) se nepouziji.
int openProfile(const std::string& profile_dir, bool allow_file_storage) {
    // 1) Slozka profilu s pravy jen pro uzivatele.
    const Status dir = io::ensurePrivateDirectory(profile_dir);
    if (!dir.ok()) {
        reportError("slozka profilu", dir);
        return 1;
    }

    // 2) Identita profilu pro uloziste OS.
    const Result<std::string> profile_id = crypto::PlatformDeviceKeys::profileIdFromDirectory(profile_dir);
    if (!profile_id.ok()) {
        reportError("id profilu", profile_id.error());
        return 1;
    }

    crypto::PlatformDeviceKeys::Options options;
    options.service_name = kService;
    options.account_or_profile_id = profile_id.value();
    options.metadata_dir = profile_dir;
    options.create_if_missing = true;

    // 3) Otevreni nebo zalozeni klicu zarizeni.
    Result<std::unique_ptr<crypto::PlatformDeviceKeys>> opened = crypto::PlatformDeviceKeys::open(options);
    if (!opened.ok()) {
        reportError("klice zarizeni", opened.error());
        std::fprintf(stderr, "  %s\n", hintFor(opened.error().code));
        return 1;
    }
    std::unique_ptr<crypto::PlatformDeviceKeys> keys = opened.take();

    // 4) linux_file = softwarova zaloha v souboru. Pri zakladani ji odmitneme:
    //    klice smazeme a vratime chybu. Jinak aspon varovani.
    if (keys->storeKind() == "linux_file") {
        if (keys->created() && !allow_file_storage) {
            std::fprintf(stderr, "trezor neni dostupny, klice by byly v souboru: %s\n",
                         keys->fallbackReason().c_str());
            keys.reset();
            const Status removed = crypto::PlatformDeviceKeys::deleteKeys(options);
            if (!removed.ok()) reportError("uklid klicu", removed);
            return 1;
        }
        std::fprintf(stderr, "varovani: klice jsou v souboru profilu (linux_file)\n");
    }

    // 5) Klic mistni databaze jako tajemstvi OS (32 B). Bajty nevypisujeme.
    const Result<crypto::SecretBytes> db_key =
        crypto::PlatformSecretStore::loadOrCreateSecret(kService, kDbAccount, profile_dir);
    if (!db_key.ok()) {
        reportError("tajemstvi", db_key.error());
        std::fprintf(stderr, "  %s\n", hintFor(db_key.error().code));
        return 1;
    }
    std::printf("klice: %s, nove: %s, tajemstvi: %zu B\n", keys->storeKind().c_str(),
                keys->created() ? "ano" : "ne", db_key.value().view().size());
    return 0;
}

}  // namespace

int main(int argc, char** argv) {
    if (argc != 2) {
        std::fprintf(stderr, "pouziti: %s <slozka-profilu>\n", argv[0]);
        return 2;
    }
    return openProfile(argv[1], false);
}
```

## UKÁZKA Python 3

```python
# Ukazka H2: klice zarizeni a tajemstvi v uloziti OS (Linux), Python 3.
# Spusteni (agent): python3 -I linux_keys.py <slozka-profilu>
import sys

from ithaca import ap
from ithaca.ap import platform

SERVICE = "ithaca.example"
DB_ACCOUNT = "db-key"

HINTS = {
    "Device": "uloziste OS odmitlo operaci (zamceny trezor?)",
    "Format": "osireleny klic nebo poskozena znacka: smazte profil a sparujte znovu",
    "VerificationFailed": "znacka ma cizi prava nebo nesouhlasi verejne klice",
    "Busy": "profil prave otevira jiny proces, zkuste pozdeji",
    "NotFound": "klice nejsou a zakladani bylo vypnuto",
    "Unsupported": "system bez uloziste OS",
}


def report(what, error):
    # Zprava nesmi obsahovat tajemstvi: vypisujeme jen jmeno kodu a text.
    hint = HINTS.get(error.name, "neocekavana chyba")
    print(f"{what}: {error.name}: {error.message} ({hint})", file=sys.stderr)


def open_profile(profile_dir, allow_file_storage):
    try:
        platform.ensure_private_directory(profile_dir)
    except ap.ApError as error:
        report("slozka profilu", error)
        return 1

    try:
        keys = platform.PlatformDeviceKeys.open(SERVICE, profile_dir)
    except ap.ApError as error:
        report("klice zarizeni", error)
        return 1

    if keys.store_kind == "linux_file":
        if keys.created and not allow_file_storage:
            print("trezor neni dostupny, klice by byly v souboru:",
                  keys.fallback_reason, file=sys.stderr)
            keys = None
            try:
                platform.PlatformDeviceKeys.delete(SERVICE, profile_dir)
            except ap.ApError as error:
                report("uklid klicu", error)
            return 1
        print("varovani: klice jsou v souboru profilu (linux_file)", file=sys.stderr)

    try:
        db_key = platform.load_or_create_secret(SERVICE, DB_ACCOUNT, profile_dir)
    except ap.ApError as error:
        report("tajemstvi", error)
        return 1

    print(f"klice: {keys.store_kind}, nove: {keys.created}, tajemstvi: {len(db_key)} B")
    # bytes nejde spolehlive vynulovat: drzet co nejkratsi dobu, nelogovat.
    del db_key
    return 0


if __name__ == "__main__":
    if len(sys.argv) != 2:
        print(f"pouziti: {sys.argv[0]} <slozka-profilu>", file=sys.stderr)
        sys.exit(2)
    sys.exit(open_profile(sys.argv[1], allow_file_storage=False))
```

## Odpovědi na otázky

**1. Napsal bys podle toho kód?** Ano, hlavní cestu (zakládání, načtení, `ErrorCode`, `storeKind`) ano. Větev „odmítnout `linux_file`“ a úklid klíčů bych napsal jen s domněnkami (viz výhrady 2 a 3). Jako nezkušený vývojář bych Linux bez trezoru pravděpodobně napsal špatně.

**2. Co jsi musel hádat?**
- Které chyby D-Bus nebo libsecret znamenají `Unsupported` a které `Device`.
- Co dělá `use_hardware=false` na Linuxu.
- Zda `deleteKeys` maže i tajemství a značku, a zda `deleteStoredKeys()` maže značku.
- Jaký chybový kód vrátit při odmítnutí souboru.
- Že `Error` je totéž co `Status` a že `Result`, `ErrorCode` a `ErrorCode::Device` jsou v `ithaca`. Dokument to píše v příkladu, ověřit nemůžu.
- Že `Result::value()` a `SecretBytes::view()` jsou `const`.
- Že `ensurePrivateDirectory` je v `io/private_file.h` a `ap.ApError` má atributy `name`, `code`, `message` (dokument to tvrdí, nemám zdroj).
- Že `PlatformDeviceKeys.delete` v Pythonu existuje jako statická metoda (podle dokumentace).

**2a. Překryv s ithaca-lib.**
- **`io`** (`io.md`, soukromý soubor a složka): dokument má vlastní zápis soukromého souboru a `ensurePrivateDirectory` navíc. Důvody (pevný `<cíl>.tmp`, zápis bez přepisu, chybějící `fsync` složky, jiný kód u odkazu) jsou věcně uvedené, ale nemohu je ověřit. Pokud jsou pravdivé, výjimka je oprávněná. Doporučuji doplnit do `io`, ne držet duplicitu.
- **`ap_profile`** (zámek proti druhému procesu): existují dvě zámková schémata (`.ithaca_pdk_<id>.lock` a zámek profilu). Stojí za ověření, zda se nepřekrývají.
- **`crypto`** (port `DeviceKeys`, `SecretBytes`): nejde o duplicitu, `PlatformDeviceKeys` port implementuje.
- **`ap_device` / `ap_c`:** podle dokumentace fasáda `key_store="platform"` na `crypto_platform` stojí. Nejde o duplicitu, jen o vrstvu nad ní.
- Doc `docs/README.md` komponentu uvádí správně, `ithaca-vyuziti.md` jsem neviděl.

**3. Co je nejasné?** Výhrady výše. Navíc:
- zda se záložní tajemství (klíč DB) na Linuxu bez trezoru ukládá v čitelné podobě (dokument to uvádí, ale čtenář to snadno přehlédne u bezpečnostně citlivé části);
- zda se nová identita na Linuxu zkouší jako na čipu;
- jak se volá `with ap.Device(..., key_store="platform")` (zda `ap.Device` umí kontext).

**4. Co bych zlepšil.**
- Tabulku *chyba trezoru → kód `ErrorCode`* pro Linux.
- Volbu `allow_file_fallback` místo mazání po vytvoření.
- Přesnou definici `deleteKeys` (co maže, jak se chová u zamčeného trezoru, zda maže značku) a jméno funkce pro smazání tajemství.
- Definici `use_hardware` pro Linux.
- Tabulku chování `storeSecret` a `loadOrCreateSecret` pro všechny stavy záznamu a trezoru.
- Sjednotit pojmy: `linux_keyring` v dokumentu a „Linux keyring“ v glosáři; `File` v `storage()` odlišit od `storeKind()`.
- Vysvětlit `link` bez přepisu a `secret-tool`.
- Linuxový příklad, který ukazuje rozhodnutí o `linux_file`.
- Seznam odkazovaných dokumentů (`io.md`, `crypto.md`, `core.md`, `ap_c.md`, `ap_device.md`, `ap_python.md`, `ap_events.md`), aby kontrolor věděl, co je mimo vstup.

## CO JSEM HÁDAL

- Namespace `ithaca` pro `Result`, `Status`, `Error`, `ErrorCode`, `io` a `crypto` (podle příkladů v dokumentu).
- `Status` = `Error` (podle dokumentu).
- `Result::take()` vrací `std::unique_ptr` (podle dokumentu, nic jsem neověřil).
- `SecretBytes::view()` je `const` a vrací `ByteView`.
- `ErrorCode::Device` a ostatní hodnoty výčtu existují.
- Python `ap.ApError` má atributy `name`, `code`, `message` a `ap.ApError` je dostupné z `from ithaca import ap`.
- Na Linuxu `open()` nikdy nevrací `Unsupported` (z pravidla záložního souboru).
- `use_hardware=false` jsem v ukázce nepoužil, ponechal jsem výchozí `true`.
- Nic jsem nepřeložil ani nespustil. Obě ukázky jsou jen odhad podle dokumentace.
