VERDIKT: **s výhradami** (dvě blokující výhrady: rozpor v popisu úložiště a rozpor ve fail-closed pravidlech)

Nástroje jsem nepoužil, takže kód níže **nebyl přeložen ani spuštěn**. Ověří ho agent: C++ `-std=c++20 -fsyntax-only` proti hlavičkám, Python `python3 -I` se skutečným `ithaca.ap`.

## Ukázka C++20 (podle dokumentace)

```cpp
// Ukazka H2: klice zarizeni a tajemstvi v uloziste OS (C++20)
#include <ithaca/crypto/platform_device_keys.h>
#include <ithaca/crypto/platform_secret_store.h>
#include <ithaca/io/private_file.h>

#include <cstdio>
#include <string>

using namespace ithaca;

namespace {

constexpr const char* kService = "ithaca.example";

int runProfile(const std::string& profile_dir) {
    // Hadano: signatura io::ensurePrivateDirectory neni v dokumentaci, predpokladam Status.
    if (const Status dir = io::ensurePrivateDirectory(profile_dir); !dir.ok()) {
        std::fprintf(stderr, "slozka profilu: %s\n", dir.message.c_str());
        return 1;
    }

    const Result<std::string> profile_id = crypto::PlatformDeviceKeys::profileIdFromDirectory(profile_dir);
    if (!profile_id.ok()) {
        std::fprintf(stderr, "id profilu: %s\n", profile_id.error().message.c_str());
        return 1;
    }

    crypto::PlatformDeviceKeys::Options options;
    options.service_name = kService;
    options.account_or_profile_id = profile_id.value();
    options.metadata_dir = profile_dir;
    options.create_if_missing = true;
    options.use_hardware = true;

    auto keys = crypto::PlatformDeviceKeys::open(options);
    if (!keys.ok()) {
        const ErrorCode code = keys.error().code;
        const char* hint = "jina chyba";
        switch (code) {
            case ErrorCode::Unsupported: hint = "bez uloziste OS"; break;
            case ErrorCode::Busy:        hint = "profil otevira jiny proces, zkuste pozdeji"; break;
            case ErrorCode::Device:      hint = "klic chybi nebo je trezor zamceny"; break;
            case ErrorCode::Format:      hint = "osiřely klic bez znacky"; break;
            case ErrorCode::VerificationFailed: hint = "cizi znacka nebo prava souboru"; break;
            default: break;
        }
        std::fprintf(stderr, "klice (%s): %s\n", hint, keys.error().message.c_str());
        return 1;
    }

    // Klice mimo cip nebo trezor: aplikace ma zapsat udalost (ap_events), tady jen vypis.
    const crypto::DeviceKeyStorage storage = keys.value()->storage();
    if (storage != crypto::DeviceKeyStorage::Enclave &&
        storage != crypto::DeviceKeyStorage::Tpm &&
        storage != crypto::DeviceKeyStorage::Keyring) {
        std::fprintf(stderr, "varovani: klice v '%s', duvod: %s\n",
                     crypto::deviceKeyStorageName(storage), keys.value()->fallbackReason().c_str());
    }

    auto db_key = crypto::PlatformSecretStore::loadOrCreateSecret(kService, "db-key", profile_dir);
    if (!db_key.ok()) {
        std::fprintf(stderr, "tajemstvi: %s\n", db_key.error().message.c_str());
        return 1;
    }
    if (db_key.value().size() != crypto::kDefaultPlatformSecretSize) {
        std::fprintf(stderr, "neocekavana delka tajemstvi\n");
        return 1;
    }
    // Tajemstvi nelogovat a nepsat do chyby; pouzit pres view() a zahodit.
    return 0;
}

}  // namespace

int main(int argc, char** argv) {
    if (argc != 2) {
        std::fprintf(stderr, "pouziti: %s <slozka-profilu>\n", argv[0]);
        return 2;
    }
    return runProfile(argv[1]);
}
```

## Ukázka Python 3

```python
# Ukazka H2: klice zarizeni a tajemstvi v uloziste OS (Python 3)
import sys
from ithaca import ap
from ithaca.ap import platform

SERVICE = "ithaca.example"


def fail(what, err):
    print(f"{what}: [{err.name}] {err.message}", file=sys.stderr)
    return 1


def run(profile):
    try:
        platform.ensure_private_directory(profile)
        keys = platform.PlatformDeviceKeys.open(SERVICE, profile)
    except ap.ApError as err:
        if err.name == "Unsupported":
            return fail("bez uloziste OS", err)
        return fail("klice", err)

    # Klice mimo cip nebo trezor: aplikace ma zapsat udalost (ap_events).
    if keys.storage not in ("enclave", "tpm", "keyring"):
        print(f"varovani: klice v '{keys.storage}', duvod: {keys.fallback_reason}", file=sys.stderr)

    try:
        db_key = platform.load_or_create_secret(SERVICE, "db-key", profile)  # bytes, 32 B
    except ap.ApError as err:
        return fail("tajemstvi", err)

    if len(db_key) != 32:
        print("neocekavana delka tajemstvi", file=sys.stderr)
        return 1
    # bytes nejdou vynulovat: drzet kratce, nelogovat
    del db_key
    return 0


if __name__ == "__main__":
    if len(sys.argv) != 2:
        print(f"pouziti: {sys.argv[0]} <slozka-profilu>", file=sys.stderr)
        sys.exit(2)
    sys.exit(run(sys.argv[1]))
```

## VÝHRADY

- **[blokující]** Účel tvrdí: „Jediná výjimka je druh `windows_cng`“, tedy klíče a tajemství jsou jinak v úložišti OS. Tabulka a Linux oddíl ale říkají, že `linux_file` ukládá oba soukromé klíče softwarově v souboru a že `PlatformSecretStore` na Linuxu zálohuje tajemství jako samotný obsah souboru. Oprava: přepsat větu na úplný seznam souborových záloh (`windows_cng`, `linux_file` u klíčů i u tajemství). Místo: úvod a sekce Účel.
- **[blokující]** Pravidla (fail-closed) jsou protichůdná. První věta říká „Klíč v OS je, ale značka chybí → `Format`“. Druhá věta u neviditelného čipu říká, že `open()` založí klíče jinde, „žádná identita se neztrácí“. Pokud je původní klíč v čipu, nová identita nahrazuje starou a ta se ztrácí. Doplnit výjimku, nebo ji zakázat. Místo: sekce Pravidla a poznámka k `deleteKeys`/neviditelnému čipu.
- **[blokující]** `docs/glossary.md`, pojem „Úložiště OS“, říká: „Na Linuxu ithaca-lib úložiště OS zatím nemá (Unsupported)“. To je v rozporu s tímto dokumentem. Glossary je zdroj pravdy, takže opravit glossary.
- **[podstatná]** Automatický přechod na `linux_file` při zakládání (když trezor chybí) je v rozporu s pojmem „Fail-closed“ v glossary („nikdy tichým přechodem na slabší variantu“). Glossary u „Entitlement (macOS)“ tenhle vzor zároveň schvaluje. Pravidlo je tedy nejednoznačné a je to i bezpečnostní otázka kolem C-07. Rozhodnout: buď povolit záložní cestu a doplnit výjimku do glossary, nebo přidat volbu, která ji vypne.
- **[podstatná]** Signatura a návratový typ `io::ensurePrivateDirectory` nejsou uvedené. Hádal jsem `Status`.
- **[podstatná]** Název souboru `.ithaca_pss_<id>.bin` používá `<id>`, ale není řečeno, jak se odvozuje u `PlatformSecretStore` (dokumentace ho definuje jen u profilu).
- **[podstatná]** Stav `Device` u zamčeného trezoru nemá návod. Dokumentace neříká, jak trezor odemknout bez GUI, ani zda má aplikace zkusit znovu. Pro server bez grafiky je to reálný provozní problém.
- **[podstatná]** `deleteKeys` na Linuxu „smaže klíče všech druhů“, ale není řečeno, podle čeho se položka v trezoru hledá (atributy). Bez značky tedy nelze ověřit, že se smazala.
- **[podstatná]** Mazání souboru „přepisem nulami“ není na žurnálovaných nebo CoW souborových systémech a na SSD zárukou výmazu. Dokumentace to nezmiňuje u `linux_file` ani u tajemství. Přidat omezení.
- **[podstatná]** `Busy` nemá doporučení, zda volající zkusit znovu. U `loadOrCreateSecret` je rozpor: „vrátí všem stejnou hodnotu“ versus souběžný zápis končící `Busy`. Není jasné, co nastane.
- **[drobná]** Test `test_crypto_platform_linux_linux_store` má zdvojené jméno.
- **[drobná]** Python: návratová hodnota `ensure_private_directory` není uvedena. Není řečeno, kde se hledá `libap` (jen odkaz na ap_python). `ImportError`, když knihovna chybí, není popsaná mezi výjimkami.
- **[drobná]** `Options.metadata_dir` říká „založí se jen pro uživatele“ a zároveň „`open()` ji založí sám“. Sjednotit.
- **[drobná]** `backendName()` je `noexcept`, ale na Linuxu volá D-Bus, tedy může blokovat. Uvést to.

## Odpovědi na otázky

**1. Napsal bys podle toho kód?** Ano, pro běžný tok (`open`, `storage`, `fallbackReason`, `loadOrCreateSecret`, Python `platform.*`). Chyby ošetřuji podle kódů. Nepsal bych ale kód pro Linux bez trezoru a pro zamčený trezor, protože dokumentace nedává pokyn, jak se s těmito stavy má naložit.

**2. Co jsem musel hádat?**
- signatura a návratový typ `io::ensurePrivateDirectory`;
- jméno `Error` a jeho namespace, zda `Status` má přímo pole `message`, a zda `Result::value()` jde volat na neconst objektu;
- namespace `ErrorCode` (předpokládám `ithaca::`);
- co je `<id>` v souboru tajemství na Linuxu;
- zda `open()` na Linuxu může vrátit `Unsupported` (dle dokumentace ne, protože existuje souborová záloha; jen BSD);
- jak se v trezoru identifikuje položka klíčů (kvůli `deleteKeys`);
- zda Python `ensure_private_directory` vrací hodnotu a jak se najde `libap`.

**2a. Překryv s ithaca-lib (`docs/README.md` a seznam `docs/api/*.md`):**
- `io` (soukromý soubor, skartace) se překrývá s linuxovým souborovým zálohováním. Dokumentace vysvětluje, proč je vlastní zápis potřeba (pevné jméno `.tmp`, žádný zápis bez přepisu, chybí `fsync` složky). To je přijatelné, ale kód by měl mít písemný důvod u místa (pravidlo H3). Doporučení: **ponechat vlastní** s důvodem v kódu, nebo doplnit do `io`.
- `ap_profile` má podle README „identitu“ a zámek proti druhému procesu, což se překrývá se značkou klíčů a zámkem `.ithaca_pdk_<id>.lock`. Dokumentaci `ap_profile` jsem nedostal, takže nemohu říct, zda jde o duplicitu. Dokumentace `crypto_platform` tuto vazbu neřeší.
- Vrstva `ap_device` s `key_store: "platform"` je zamýšlený překryv (aplikace má používat C API). Není to duplicita.
- README (řádek `crypto_platform`) stále říká „Linux zatím `Unsupported`“, což je zastaralé.

**3. Co je nejasné?** Viz výhrady výše. Zvlášť: neviditelný čip bez značky (blokující bod 2), co dělat při `Device`, jak se mažou položky trezoru, a rozdíl mezi úložištěm OS a souborovou zálohou v pojmech.

**4. Co bych zlepšil?**
- Tabulku „stav → chyba → co udělá aplikace“ pro Linux (trezor chybí, zamčen, bez značky, s značkou).
- Oddělit pojmy „úložiště OS“ a „souborová záloha“.
- Upravit úvodní větu tak, aby pravidla záloh byla na jednom místě.
- Doplnit odkaz na způsob načtení `libap` pro Python a krátký příklad pro Linux se zamčeným trezorem.
- Opravit glossary a README.

## CO JSEM HÁDAL
- signatura `io::ensurePrivateDirectory` a návratový typ;
- jmenný prostor `Error`, `ErrorCode`, zda `Status.message` je pole;
- const-ness `Result::value()`;
- význam `<id>` u tajemství na Linuxu;
- způsob identifikace položky v trezoru;
- zda Python `ensure_private_directory` vrací hodnotu a jak se načte `libap`;
- že `ImportError` z chybějící knihovny se propaguje netknutá (nepsáno v dokumentaci).
