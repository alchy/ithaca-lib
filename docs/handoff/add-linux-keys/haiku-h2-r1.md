**VERDIKT: s výhradami**

Žádná výhrada není blokující. Podstatných je několik, hlavně kolem chybových kódů a tvaru `Status`. Kód níže jsem nepřeložil ani nespustil, protože nástroje jsem podle zadání nepoužíval. Přeložení (`-std=c++20`) a spuštění Pythonu musí provést agent.

**VÝHRADY:**
- [podstatná] `ErrorCode::Device` a `ErrorCode::Format` – dokument je uvádí jako kódy chyb (tabulka Chyby, pravidla) a jako hodnoty `ErrorCode` je nevysvětluje. Slovníček vyjmenovává jen kategorie `InvalidArgument`, `NotFound`, `Io`, `Busy`, `Cancelled`, `Internal`, `VerificationFailed`, `Unsupported`. Kód, který by je porovnával, nemusí přeložit. – Oddíl „Chyby“ – doplnit výčet `ErrorCode` nebo odkaz na `core.md` s uvedením, že jde o hodnoty téhož enumu.
- [podstatná] Tvar `Status` a `Result` není jednoznačný. Příklad používá `.ok()`, `.value()`, `.error().code` u `Result`, ale u `Status` jen `dir.ok()`, a text říká „u Status přímo `code` a `message`“. Nejde poznat, zda `Status` má metodu `error()`. – Oddíl „Signatury“ – napsat přesně, co má `Status` a co `Result`.
- [podstatná] Záložní zápis do logu: dokument říká, že aplikace má zapsat varování „např. událost `fallback.used`“. Jméno události není ověřeno proti katalogu `ap_events` (`protocols/ap-log-events.md`, který jsem nedostal). – Oddíl „Záložní cesta“ – uvést konkrétní jméno události z katalogu, nebo jasně napsat, že jde o příklad.
- [podstatná] Python: `load_or_create_secret` vrací `bytes`, které nejde spolehlivě vynulovat. C++ má `SecretBytes`, který se vynuluje. Dokument pro Python nedává pokyn, jak s tajemstvím nakládat. – Oddíl Python v „Signaturách“ – doplnit doporučení (např. nepsat do logu, zkrátit životnost, nebo přidat vynulovatelný typ).
- [podstatná] Linux, `linux_file`: pro případ, kdy značka říká `linux_file`, ale soubor `.ithaca_pdk_<id>.key` chybí, dokument nic výslovně neuvádí. Obecné pravidlo „klíč chybí → `Device`“ mluví o úložišti OS, ne o souboru. – Tabulka pravidel, řádek „Linux“ – doplnit výslovný stav.
- [podstatná] Pojmy `Low-S`, `SEC1` a port `DeviceKeys` jsou jen odkazem na `crypto.md`, který jsem nedostal. Uvádějí se jako vysvětlené, ale vysvětlení v předmětu není. – Oddíl „Pojmy“ – doplnit jednořádkovou definici nebo přesný odkaz.
- [drobná] Věta „io::ensurePrivateDirectory – vkládá volající, který složku profilu zakládá sám“ je nejasná. Ze všech vstupů je patrné, co má na mysli, ale formulace to neříká. – Oddíl „Závislosti“ – přepsat.
- [drobná] Vztah `ensurePrivateDirectory` a automatického založení složky v `open()` je v příkladu popsán jen poznámkou. Stačí jedna věta u `Options.metadata_dir`.

**TABULKY (2a, komponenta vs. existující v ithaca-lib):**

| Duplicita | Co už existuje | Doporučení |
|---|---|---|
| Soukromý soubor: zápis přes dočasný soubor s právy 0600, `fsync`, `link`, čtení bez následování odkazu, skartace přepisem nulami | `io`: „soukromý soubor (zápis, fail-closed čtení, skartace)“ (`docs/README.md`) | **Použít existující**, pokud `io.md` to pokrývá. Nemám `api/io.md`, takže to ověří agent. Jinak doplnit do `io`, ne vlastní kopie. |
| Zámek souboru proti druhému procesu pro profil (`.ithaca_pdk_<id>.lock`) | `ap_profile`: „zámek proti druhému procesu“ (`docs/README.md`) | **Ověřit** v `ap_profile.md`. Pokud se shoduje, použít existující, jinak písemně zdůvodnit vlastní zámek. |

**CO JSEM HÁDAL:**
- Že tvar `Status` odpovídá textu „přímo `code` a `message`“ a že `dir.message` je správné pole.
- Že `ErrorCode::Unsupported` a `ErrorCode::Busy` existují. Jsou ve slovníčku a v příkladu dokumentu.
- Že `SecretBytes::view()` je `const` a vrací `ByteView` s metodou `size()`.
- Že `ap.ApError` má atribut `code`. Dokument uvádí `name`, `code`, `message`, ale příklad používá jen `name`.
- Že chování Linux (keyring nebo soubor) odpovídá tabulce v dokumentu. Nic jsem neověřil.

---

**Otázka 1: Napsal bys podle toho kód?** Ano, pro hlavní tok: založení nebo otevření klíčů, kontrola úložiště, varování při záložní cestě a klíč databáze. Chyby vracím, nic nezahazuji a klíč nikdy netisknu. Kód je níže, zatím nepřeložený.

```cpp
// Ukazka: klice zarizeni a tajemstvi v uloziste OS (ithaca::crypto_platform)
// Preklad: -std=c++20, linkovat ithaca::crypto_platform (ITHACA_LIB_WITH_AP=ON)
#include <ithaca/crypto/platform_device_keys.h>
#include <ithaca/crypto/platform_secret_store.h>
#include <ithaca/io/private_file.h>

#include <cstdio>
#include <memory>
#include <string>
#include <utility>

using namespace ithaca;

namespace {

constexpr const char* kService = "ithaca.example";
constexpr const char* kDbKeyName = "db-key";

void printError(const char* where, ErrorCode code, const std::string& message) {
    std::fprintf(stderr, "%s: kod %d: %s\n", where, static_cast<int>(code), message.c_str());
}

// Otevre nebo zalozi klice zarizeni. Zadna chyba se tise nenahradi:
// Device (zamceny trezor, chybi klic) = konec, nikdy nova identita.
int openDeviceKeys(const std::string& profile, std::unique_ptr<crypto::PlatformDeviceKeys>& out) {
    const Status dir = io::ensurePrivateDirectory(profile);
    if (!dir.ok()) {
        printError("slozka profilu", dir.code, dir.message);
        return 2;
    }
    const Result<std::string> profile_id = crypto::PlatformDeviceKeys::profileIdFromDirectory(profile);
    if (!profile_id.ok()) {
        printError("id profilu", profile_id.error().code, profile_id.error().message);
        return 3;
    }

    crypto::PlatformDeviceKeys::Options options;
    options.service_name = kService;
    options.account_or_profile_id = profile_id.value();
    options.metadata_dir = profile;
    options.create_if_missing = true;
    options.use_hardware = true;

    auto keys = crypto::PlatformDeviceKeys::open(options);
    if (!keys.ok()) {
        const auto& error = keys.error();
        if (error.code == ErrorCode::Unsupported) {
            printError("uloziste OS neni na tomto systemu k dispozici", error.code, error.message);
        } else if (error.code == ErrorCode::Busy) {
            printError("profil otevira jiny proces, zkuste to pozdeji", error.code, error.message);
        } else {
            // Device / Format / VerificationFailed: nezakladat novou identitu, jen nahlasit
            printError("otevreni klicu zarizeni", error.code, error.message);
        }
        return 4;
    }
    out = std::move(keys.value());

    // Klice mimo cip nebo v souboru: nestandardni stav, nahlasit s duvodem.
    const crypto::DeviceKeyStorage storage = out->storage();
    if (out->created() && (storage == crypto::DeviceKeyStorage::Keychain ||
                           storage == crypto::DeviceKeyStorage::File)) {
        std::fprintf(stderr, "varovani: klice mimo cip (%s): %s\n",
                     crypto::deviceKeyStorageName(storage), out->fallbackReason().c_str());
    }
    return 0;
}

// Klic lokalni databaze jako tajemstvi OS (32 B). Hodnota se nikdy netiskne.
int loadDbKey(const std::string& profile) {
    const Result<crypto::SecretBytes> db_key =
        crypto::PlatformSecretStore::loadOrCreateSecret(kService, kDbKeyName, profile);
    if (!db_key.ok()) {
        printError("klic databaze", db_key.error().code, db_key.error().message);
        return 5;
    }
    if (db_key.value().view().size() != crypto::kDefaultPlatformSecretSize) {
        std::fprintf(stderr, "klic databaze ma neocekavanou delku\n");
        return 6;
    }
    return 0;
}

}  // namespace

int main(int argc, char** argv) {
    if (argc != 2) {
        std::fprintf(stderr, "pouziti: %s <slozka-profilu>\n", argv[0]);
        return 1;
    }
    const std::string profile = argv[1];
    std::unique_ptr<crypto::PlatformDeviceKeys> keys;
    if (const int rc = openDeviceKeys(profile, keys); rc != 0) return rc;
    std::printf("uloziste: %s\n", keys->storeKind().c_str());
    return loadDbKey(profile);
}
```

```python
"""Ukazka: klice zarizeni a tajemstvi v uloziste OS (ithaca.ap.platform).

Spusteni: python3 -I ukazka.py <slozka-profilu>
Predpoklad: balicek ithaca.ap (cffi nad C API) je nainstalovan.
"""
import sys

from ithaca import ap
from ithaca.ap import platform

SERVICE = "ithaca.example"
DB_KEY_NAME = "db-key"
DB_KEY_SIZE = 32


def report(where, err):
    print(f"{where}: {err.name} ({err.code}): {err.message}", file=sys.stderr)


def open_device_keys(profile):
    try:
        platform.ensure_private_directory(profile)
    except ap.ApError as err:
        report("slozka profilu", err)
        return None
    try:
        keys = platform.PlatformDeviceKeys.open(SERVICE, profile)
    except ap.ApError as err:
        if err.name == "Unsupported":
            report("uloziste OS neni na tomto systemu k dispozici", err)
        elif err.name == "Busy":
            report("profil otevira jiny proces, zkuste to pozdeji", err)
        else:
            # Device / Format / VerificationFailed: nezakladat novou identitu, jen nahlasit
            report("otevreni klicu zarizeni", err)
        return None
    # Klice mimo cip nebo v souboru: nestandardni stav, nahlasit s duvodem.
    if keys.created and keys.storage in ("keychain", "file"):
        print(f"varovani: klice mimo cip ({keys.storage}): {keys.fallback_reason}",
              file=sys.stderr)
    return keys


def load_db_key(profile):
    try:
        key = platform.load_or_create_secret(SERVICE, DB_KEY_NAME, profile, DB_KEY_SIZE)
    except ap.ApError as err:
        report("klic databaze", err)
        return None
    if len(key) != DB_KEY_SIZE:
        print("klic databaze ma neocekavanou delku", file=sys.stderr)
        return None
    return key


def main(argv):
    if len(argv) != 2:
        print(f"pouziti: {argv[0]} <slozka-profilu>", file=sys.stderr)
        return 1
    keys = open_device_keys(argv[1])
    if keys is None:
        return 2
    print("uloziste:", keys.store_kind)
    key = load_db_key(argv[1])
    if key is None:
        return 3
    # Pozor: bytes v Pythonu nejde spolehlive vynulovat (dokumentace nedava SecretBytes).
    del key
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
```

**Otázka 2: Co jsem musel hádat?** Viz „CO JSEM HÁDAL“ výše. Hlavně tvar `Status` a jeho pole, a zda `ErrorCode` obsahuje `Device` a `Format`. V kódu tyto dva kódy nepoužívám. Hádal jsem také, co se má zapisovat do logu při záložní cestě.

**Otázka 2a: Překrývá se komponenta s něčím v ithaca-lib?** Ano, ve dvou místech (viz tabulka). Soukromý soubor a zámek profilu mohou duplikovat `io` a `ap_profile`. Ověřit musí agent, protože `io.md` a `ap_profile.md` jsem nedostal. Ostatní části (značka, klíče v úložišti OS, `PlatformSecretStore`) v `docs/README.md` ani v seznamu `docs/api` jinde nejsou.

**Otázka 3: Co je nejasné?** Tvar `Status` a `Result` (výhrady 1 a 2), výčet `ErrorCode`, jméno události pro záložní cestu, zacházení s tajemstvím v Pythonu a stav `linux_file` při chybějícím souboru klíčů.

**Otázka 4: Co bych zlepšil?** Přidat krátký celý příklad pro každou platformu s explicitním vypsáním chybových kódů, které která funkce vrací. Uvést výčet `ErrorCode` a přesný tvar `Status`. Doplnit definice `Low-S`, `SEC1` a `DeviceKeys` a jméno události pro záložní cestu z katalogu `ap_events`. Napsat, jak s tajemstvím zacházet v Pythonu. Doplnit výslovný stav „značka linux_file, chybí soubor klíčů“. A přidat test, který na Linuxu bez trezoru ověří, že `storage()` je `File` a `fallbackReason()` není prázdný.
