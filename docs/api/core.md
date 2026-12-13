# `ithaca::core` – chyby a verze (komponenta `core`)

Cíl CMake `ithaca::core` (statická knihovna) obsahuje tři komponenty: `core` (tato stránka),
[`log`](log.md) (logger) a [`util`](util.md) (konfigurace, zpráva o pádu, RT priorita, drobné nástroje).
Směr závislostí uvnitř cíle je `core` ← `util` ← `log` a hlídá ho lint (`test_layers`).

## Účel

Základ bez třetích stran, který smí linkovat všechno včetně hudebních modulů a programů pro příkazovou
řádku. Komponenta `core` dává jednotný způsob hlášení chyb **hodnotou** (`Result<T>`, `Status`) a číslo
verze knihovny. Knihovna nevyhazuje výjimky.

## Závislosti

- Komponenta `core` nezávisí na ničem (jen standardní knihovna C++20).
- Cíl `ithaca::core` linkuje `Threads::Threads`; na Windows navíc systémové knihovny `avrt` a `dbghelp`
  (kvůli komponentě `util`).
- Připojení: `target_link_libraries(moje-aplikace PRIVATE ithaca::core)`, vkládání `#include <ithaca/core/result.h>`.

## Vlákna a real-time

- `Result<T>`, `Error` a `Status` nesou `std::string`, proto se **nepoužívají na real-time cestě**
  (audio vlákno). RT funkce vracejí `bool` nebo celočíselný kód.
- `errorCodeName()` a funkce verze jsou `RT-SAFE` (vracejí statické řetězce, nic nealokují).
- Typy nemají vnitřní zámky; jeden objekt `Result` patří jednomu vláknu, mezi vlákny se předává hodnotou.

## Hlavičky

| Hlavička | K čemu je |
|---|---|
| `ithaca/core/result.h` | `ErrorCode`, `Error`, `Status`, `Result<T>`, `makeError`, `okStatus`, `errorText`, `errorCodeName` |
| `ithaca/core/version.h` | makra `ITHACA_LIB_VERSION_*` a funkce `versionString`, `versionMajor/Minor/Patch` |

Referenční pravdou jsou komentáře v hlavičkách; tato stránka signatury neopisuje.

## Klíčové typy

- **`ithaca::ErrorCode`** – druh chyby: `Ok`, `InvalidArgument`, `NotFound`, `Io`, `Format`, `Unsupported`,
  `Busy`, `Cancelled`, `Timeout`, `Device`, `Internal`, `VerificationFailed` (podpis nebo ověřovací
  značka nesouhlasí – komponenta [`crypto`](crypto.md)). Hodnoty se jen přidávají na konec.
- **`ithaca::Error`** – kód + anglický text pro log. Výchozí hodnota znamená „bez chyby“ (`ok()`).
- **`ithaca::Status`** – jiné jméno pro `Error`; vracejí ho funkce bez návratové hodnoty.
- **`ithaca::Result<T>`** – buď hodnota, nebo chyba. `ok()`, `value()`, `take()` (přesun ven),
  `valueOr(náhrada)`, `error()`. Je označený `[[nodiscard]]`, takže zahozený výsledek hlásí překladač.

## Chyby

- Nové API knihovny vrací `Result<T>` nebo `Status`. Text chyby je anglicky a patří do logu; GUI si
  zobrazený text skládá a překládá samo podle `ErrorCode`.
- `value()` a `take()` se smějí volat jen po kontrole `ok()`; volání na výsledku s chybou je chyba
  programátora a v ladicím sestavení ji zachytí `assert`.
- `Result` vytvořený z `Error` s kódem `Ok` nedává smysl (není žádná hodnota), proto se převede na
  `Internal` – `ok()` tak nikdy nelže.
- Převzaté porty (`io::Vfs`, zvuk, MIDI) si ponechávají tvar `bool` + `std::string* err`
  (architecture.md, kap. 2.1).

## Příklad

Stejný kód se překládá a spouští jako test `test_core_example` (`tests/core/example_core.cpp`).

```cpp
#include <ithaca/core/result.h>
#include <ithaca/core/version.h>

#include <string>

// Funkce, ktera muze selhat, vraci Result<T>: bud hodnotu, nebo chybu.
ithaca::Result<int> parsePort(const std::string& text) {
    if (text.empty()) return ithaca::makeError(ithaca::ErrorCode::InvalidArgument, "port is empty");
    int port = 0;
    for (const char c : text) {
        if (c < '0' || c > '9') return ithaca::makeError(ithaca::ErrorCode::Format, "port is not a number: " + text);
        port = port * 10 + (c - '0');
        if (port > 65535) return ithaca::makeError(ithaca::ErrorCode::InvalidArgument, "port is out of range: " + text);
    }
    return port;
}

// Funkce bez navratove hodnoty vraci Status.
ithaca::Status checkLibraryVersion(int required_major) {
    if (ithaca::core::versionMajor() != required_major) {
        return ithaca::makeError(ithaca::ErrorCode::Unsupported,
                                 std::string("ithaca-lib ") + ithaca::core::versionString() + " is not supported");
    }
    return ithaca::okStatus();
}

// Volajici chybu bud zpracuje, nebo ji posle dal.
std::string describePort(const std::string& text) {
    const ithaca::Result<int> port = parsePort(text);
    if (!port.ok()) return "error: " + ithaca::errorText(port.error());
    return "port " + std::to_string(port.value());
}
```

## Hooky

Komponenta `core` žádné hooky nemá. Typy `Result<T>` a `Status` používají kontrakty hook vrstvy
(`ithaca::hooks`) jako návratové hodnoty.
