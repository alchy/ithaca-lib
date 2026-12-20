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
| `ithaca/core/version.h` | makra `ITHACA_LIB_VERSION_*` a funkce `ithaca::core::versionString`, `versionMajor/Minor/Patch` |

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
- `subcode` jde s celou chybou: `Result<T>` vytvořený z `Error` ho zachová a čte se
  `result.error().subcode`. `withSubcode(error, n)` vrací **kopii** (argument bere hodnotou).

```cpp
#include <ithaca/core/result.h>

constexpr uint32_t kLockedOut = (12u << 24) | (2u << 16) | 900u;     // domena, kod, sekundy (volba aplikace)
ithaca::Status status = ithaca::makeError(ithaca::ErrorCode::Busy, kLockedOut, "locked out");
if (!status.ok() && status.subcode == kLockedOut) { /* ... */ }
ithaca::Status rewrapped = ithaca::withSubcode(ithaca::makeError(status.code, "while unlocking"), status.subcode);

ithaca::Result<int> attempt = ithaca::Result<int>(status);       // Result nese celou chybu
if (!attempt.ok() && attempt.error().subcode == kLockedOut) { /* ... */ }
```

### `c_buffer.h` – buffer a kódy pro vlastní C ABI

Knihovna, která vystavuje vlastní C rozhraní (a nechce kvůli jednomu typu vkládat celé `ap_c.h`),
vloží `#include <ithaca/core/c_buffer.h>`. Čistá C část: `typedef struct ap_buffer { uint8_t* data;
size_t size; } ap_buffer;` a kódy (= čísla `ErrorCode`): `AP_OK` 0, `AP_INVALID_ARGUMENT` 1,
`AP_NOT_FOUND` 2, `AP_IO` 3, `AP_FORMAT` 4, `AP_UNSUPPORTED` 5, `AP_BUSY` 6, `AP_CANCELLED` 7,
`AP_TIMEOUT` 8, `AP_DEVICE` 9, `AP_INTERNAL` 10, `AP_VERIFICATION_FAILED` 11. Typ je
totožný s `ap_c.h`, obě hlavičky smí být v jednom překladu v libovolném pořadí. Hlavičku nevkládejte
do bloku `extern "C" { … }` (C++ část má šablony).

`c_buffer.h` v C++ sama vkládá `ithaca/core/result.h` (`Status`, `ErrorCode`). Text chyby ani
`subcode` přes vlastní C ABI nejdou, jen kód `AP_*`; kdo je potřebuje, přidá vlastní funkci
(vzorem je `ap_last_error_json` v [ap_c](ap_c.md)). Signatury: `Error makeError(ErrorCode, std::string)`,
`Error makeError(ErrorCode, uint32_t subcode, std::string)`, `Error withSubcode(Error, uint32_t)`;
`Result<T>::error()` vrací `const Error&`, pole `Error::code`, `Error::subcode`, `Error::message`.

Všechny pomocníky jsou ve jmenném prostoru `ithaca` (`ithaca::fillCBuffer` …). Shodu `AP_*`
s `ErrorCode` hlídá test `test_core_c_buffer` (`static_assert` pro každou hodnotu); nová hodnota
`ErrorCode` musí dostat i makro v `c_buffer.h` a `ap_c.h`.

| Funkce (C++) | Co dělá | Chyby |
|---|---|---|
| `int32_t cResultCode(ErrorCode)` | kód `AP_*` (neznámý = `AP_INTERNAL`); `noexcept`, RT-SAFE | – |
| `Status fillCBuffer(ap_buffer* out, const uint8_t* data, size_t size)` | kopie dat (`malloc`; prázdná data = platný ukazatel a `size` 0); při chybě `{NULL, 0}` | `InvalidArgument` (out NULL, data NULL s nenulovou délkou), `Internal` (paměť) |
| `Status fillCBuffer(ap_buffer* out, std::string_view text)` | text bez koncové nuly | jako výše |
| `void releaseCBuffer(ap_buffer*)` | přepíše obsah nulami, `free`, `{NULL, 0}`; NULL i prázdný buffer dovolené (nic neudělá) | – |
| `void resetCBuffer(ap_buffer*)` | `{NULL, 0}` bez uvolnění (výstupní buffer před voláním); NULL dovolený (nic neudělá) | – |

Po chybě je výstupní buffer vždy `{NULL, 0}` a uvolňovací funkci na něj volat smíte (nic
neudělá) – Python tedy může volat `*_free` ve `finally`. Chybová cesta C funkce:

```cpp
extern "C" int32_t my_lookup(const char* key, ap_buffer* out) {
    ithaca::resetCBuffer(out);                                       // vystup {NULL, 0} i pri chybe
    if (key == nullptr) return ithaca::cResultCode(ithaca::ErrorCode::InvalidArgument);   // AP_INVALID_ARGUMENT
    return ithaca::cResultCode(ithaca::fillCBuffer(out, std::string_view(key)).code);
}
```

Pravidlo alokátoru: buffer uvolňuje **ta knihovna, která ho naplnila** (vlastní exportovaná
funkce `xyz_buffer_free`, která volá `releaseCBuffer`); buffer z `libap` uvolní `ap_buffer_free`.
Vlákna: libovolná, objekt bufferu patří volajícímu.

```cpp
#include <ithaca/core/c_buffer.h>
#include <string_view>

extern "C" int32_t my_get_name(ap_buffer* out) {   // out == NULL -> AP_INVALID_ARGUMENT (z fillCBuffer)
    ithaca::resetCBuffer(out);
    const ithaca::Status status = ithaca::fillCBuffer(out, std::string_view("enclave"));
    return ithaca::cResultCode(status.code);
}
extern "C" void my_buffer_free(ap_buffer* buffer) { ithaca::releaseCBuffer(buffer); }
```

**Python.** Pomocníci C++ a `subcode` v Pythonu nejsou (patří do implementace C ABI; `subcode`
knihovna sama nikdy nenastaví). Knihovnu s vlastním C ABI volá Python přes cffi; typ a kódy si
deklaruje v `cdef` (cffi bere `#define` s číslem):

```python
from cffi import FFI
ffi = FFI()
ffi.cdef('''
#define AP_OK 0
#define AP_INVALID_ARGUMENT 1
typedef struct ap_buffer { uint8_t* data; size_t size; } ap_buffer;
int32_t my_get_name(ap_buffer* out);
void my_buffer_free(ap_buffer* buffer);
''')
lib = ffi.dlopen("/cesta/k/libmy.dylib")
out = ffi.new("ap_buffer*")
try:
    if lib.my_get_name(out) != lib.AP_OK:
        raise RuntimeError("my_get_name failed")    # text chyby vlastni ABI nenese
    name = bytes(ffi.buffer(out.data, out.size)).decode("utf-8")
finally:
    lib.my_buffer_free(out)                          # po chybe {NULL, 0}, nic neudela
```

Balíček `ithaca.ap` má `ap_buffer` a `AP_*` z `ap_c.h` už v sobě (`ithaca.ap._native.ffi`, `lib.AP_OK`);
knihovna nad ním může udělat `ffi.include(ithaca.ap._native.ffi)` a typ nedeklarovat znovu.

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
