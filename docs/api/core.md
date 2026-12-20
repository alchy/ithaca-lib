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
| `ithaca/core/result.h` | `ErrorCode`, `Error` (s `subcode`), `Status`, `Result<T>`, `makeError`, `withSubcode`, `okStatus`, `errorText`, `errorCodeName` |
| `ithaca/core/c_buffer.h` | pro vlastní C ABI: typ `ap_buffer` a kódy `AP_*` (čisté C, bez `ap_c.h`); v C++ `cResultCode`, `fillCBuffer`, `releaseCBuffer`, `resetCBuffer` |
| `ithaca/core/version.h` | makra `ITHACA_LIB_VERSION_*` a funkce `versionString`, `versionMajor/Minor/Patch` |

Referenční pravdou jsou komentáře v hlavičkách; tato stránka signatury neopisuje.

## Klíčové typy

- **`ithaca::ErrorCode`** – druh chyby: `Ok`, `InvalidArgument`, `NotFound`, `Io`, `Format`, `Unsupported`,
  `Busy`, `Cancelled`, `Timeout`, `Device`, `Internal`, `VerificationFailed` (podpis nebo ověřovací
  značka nesouhlasí – komponenta [`crypto`](crypto.md)). Hodnoty se jen přidávají na konec.
- **`ithaca::Error`** – kód + anglický text pro log + `uint32_t subcode` (výchozí 0). Výchozí
  hodnota znamená „bez chyby“ (`ok()`).
- **`Error::subcode`** – volné číslo upřesnění pro vrstvu nad knihovnou (např. aplikace do něj
  zabalí doménu, kód a dobu čekání své chyby). Knihovna ho sama nenastavuje ani nečte; 0 = bez
  upřesnění. Nastaví se `makeError(code, subcode, text)` nebo `withSubcode(error, subcode)`.
  `errorText()` ho nevypisuje. **Pozor:** kdo chybu přebalí novým `makeError(code, text)`,
  upřesnění ztratí – kdo ho chce zachovat, předá dál původní `Error` nebo použije `withSubcode`.
  Python ho nevidí: přes C API (`ap_last_error_json`) se nepřenáší, protože ho knihovna sama nikdy
  nenastaví.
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
- `subcode` se nepřenáší přes `Result` jinak než s celou chybou (`Result<T>(error)` ho zachová).

```cpp
constexpr uint32_t kLockedOut = (12u << 24) | (2u << 16) | 900u;     // domena, kod, sekundy (volba aplikace)
ithaca::Status status = ithaca::makeError(ithaca::ErrorCode::Busy, kLockedOut, "locked out");
if (!status.ok() && status.subcode == kLockedOut) { /* ... */ }
ithaca::Status rewrapped = ithaca::withSubcode(ithaca::makeError(status.code, "while unlocking"), status.subcode);
```

### `c_buffer.h` – buffer a kódy pro vlastní C ABI

Knihovna, která vystavuje vlastní C rozhraní (a nechce kvůli jednomu typu vkládat celé `ap_c.h`),
vloží `#include <ithaca/core/c_buffer.h>`. Čistá C část: `typedef struct ap_buffer { uint8_t* data;
size_t size; } ap_buffer;` a `AP_OK` … `AP_VERIFICATION_FAILED` (= čísla `ErrorCode`). Typ je
totožný s `ap_c.h`, obě hlavičky smí být v jednom překladu v libovolném pořadí. Hlavičku nevkládejte
do bloku `extern "C" { … }` (C++ část má šablony).

| Funkce (C++) | Co dělá | Chyby |
|---|---|---|
| `int32_t cResultCode(ErrorCode)` | kód `AP_*` (neznámý = `AP_INTERNAL`); `noexcept`, RT-SAFE | – |
| `Status fillCBuffer(ap_buffer* out, const uint8_t* data, size_t size)` | kopie dat (`malloc`; prázdná data = platný ukazatel a `size` 0); při chybě `{NULL, 0}` | `InvalidArgument` (out NULL, data NULL s nenulovou délkou), `Internal` (paměť) |
| `Status fillCBuffer(ap_buffer* out, std::string_view text)` | text bez koncové nuly | jako výše |
| `void releaseCBuffer(ap_buffer*)` | přepíše obsah nulami, `free`, `{NULL, 0}`; NULL dovolený | – |
| `void resetCBuffer(ap_buffer*)` | `{NULL, 0}` bez uvolnění (výstupní buffer před voláním) | – |

Pravidlo alokátoru: buffer uvolňuje **ta knihovna, která ho naplnila** (vlastní exportovaná
funkce `xyz_buffer_free`, která volá `releaseCBuffer`); buffer z `libap` uvolní `ap_buffer_free`.
Vlákna: libovolná, objekt bufferu patří volajícímu.

```cpp
extern "C" int32_t my_get_name(ap_buffer* out) {
    ithaca::resetCBuffer(out);
    const ithaca::Status status = ithaca::fillCBuffer(out, std::string_view("enclave"));
    return ithaca::cResultCode(status.code);
}
extern "C" void my_buffer_free(ap_buffer* buffer) { ithaca::releaseCBuffer(buffer); }
```

Z Pythonu (cffi) je typ dostupný stejně jako u `ap_c.h`: `ffi.new("ap_buffer*")`, kódy
`AP_*` jsou `lib.AP_OK` …; pomocníci C++ v Pythonu nejsou (patří do implementace C ABI).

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
