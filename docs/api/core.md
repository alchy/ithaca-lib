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
| `ithaca/core/base32.h` | `base32Encode`, `base32Decode`, `base32DecodeInto`, `Base32Padding`, `crockfordEncode`, `crockfordDecode`, `crockfordDecodeInto`, `CrockfordInput`, `crockfordSymbol`, `crockfordValue`, `base32DecodedMaxSize` |
| `ithaca/core/base45.h` | `base45Encode`, `base45Decode`, `base45DecodeInto`, `base45DecodedMaxSize` (RFC 9285) |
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

## Kódování textu: Base32, Crockford Base32, Base45

Hlavičky `ithaca/core/base32.h` a `ithaca/core/base45.h`, jmenný prostor `ithaca::core`. Bez I/O
a bez třetích stran (je to převod textu, ne kryptografie). Z Pythonu: `ithaca.ap.primitives`
([ap_python](ap_python.md#12-primitiva-pod-protokolem-ithacaapprimitives)).

| Funkce | Co dělá |
|---|---|
| `base32Encode(data, padding = Required)` → `std::string` | Base32 RFC 4648 (A–Z, 2–7); `Base32Padding::None` vynechá `=` |
| `base32Decode(text, padding = Required)` → `Result<std::vector<uint8_t>>` | striktní dekódování |
| `base32DecodeInto(text, padding, output)` → `Result<size_t>` | totéž do paměti volajícího |
| `crockfordEncode(data)` → `std::string` | Crockford Base32 velkými písmeny, bez výplně |
| `crockfordDecode(text, input = Canonical)` / `crockfordDecodeInto(text, input, output)` | striktní dekódování; `CrockfordInput::Human` pro text psaný člověkem |
| `crockfordSymbol(value)` / `crockfordValue(symbol, input = Canonical)` | jeden znak ↔ hodnota 0–31 (pro kódy, které nejsou na celé bajty) |
| `base45Encode(data)` → `std::string` | Base45 RFC 9285 (alfanumerický režim QR kódu) |
| `base45Decode(text)` / `base45DecodeInto(text, output)` | striktní dekódování |
| `base32DecodedMaxSize(n)`, `base45DecodedMaxSize(n)` | nejvíc bajtů z textu délky `n` (velikost bufferu pro `…Into`) |

**Pořadí bitů** je u obou abeced Base32 stejné (RFC 4648, kap. 6): bajty se čtou jako jeden proud
bitů od nejvyššího bitu prvního bajtu, každý znak nese dalších 5 bitů, poslední znak se doplní
nulovými bity. Z `n` znaků vznikne `floor(5n / 8)` bajtů. Crockfordova specifikace popisuje zápis
**čísel**; tady se používá na bajty se stejným pořadím bitů jako RFC 4648 (`"foobar"` →
RFC 4648 `MZXW6YTBOI`, Crockford `CSQPYRK1E8`). Kontrolní znak (mod 37) ze specifikace se
nepoužívá – kontrolu si dělá aplikace. Kód, který nemá celé bajty (např. 202 bitů ve 41 znacích),
si aplikace poskládá po znacích funkcemi `crockfordSymbol` a `crockfordValue` – bez vlastní abecedy.

**Dekódování je striktní** – přijme jen jediný kanonický zápis:

- Base32: jen velká písmena A–Z a číslice 2–7; délka, která mohla vzniknout zakódováním (počet znaků
  bez výplně mod 8 je 0, 2, 4, 5 nebo 7); nulové doplňkové bity; výplň `=` přesně podle volby:
  `Required` = délka násobkem 8 a výplň jen na konci, `None` = žádné `=`. Mezery a konce řádků jsou chyba.
- Crockford `Canonical`: jen znaky `0–9 A–Z` bez `I L O U` (přesně výstup kódování). `Human`: malá
  písmena = velká, `I` a `L` = 1, `O` = 0, pomlčky `-` se přeskočí; `U`, mezera a jiné znaky jsou
  chyba. Délka a doplňkové bity jako u Base32 bez výplně.
- Base45: jen znaky abecedy (malá písmena ne), délka mod 3 není 1, trojice nad 65535 a poslední
  dvojice nad 255 jsou chyba (RFC 9285, kap. 6).

**Chyby:** `Format` – neplatný znak, délka, doplňkové bity nebo výplň; `InvalidArgument` – u
`…Into` je výstup menší než potřeba. Text chyby **nikdy neobsahuje** dekódovaná data.

**Tajemství:** dekódovaný text bývá tajný (seed TOTP, fráze zálohy). Varianty `…Into` zapisují do
paměti volajícího, typicky `crypto::SecretBytes::mutableView()` – klíč tak nevznikne v dočasném
`std::vector`. Při chybě může být výstup částečně přepsaný; volající ho zahodí (`SecretBytes` se
vynuluje). Komponenta `core` na `crypto` nezávisí, proto `SecretBytes` nevrací sama.

**Vlákna:** libovolné mimo RT (kódování alokuje); `crockfordSymbol`, `crockfordValue` a
`…DecodedMaxSize` jsou `RT-SAFE`.

```cpp
#include <ithaca/core/base32.h>
#include <ithaca/core/base45.h>

std::string text = core::base32Encode(bytes, core::Base32Padding::None);   // "MZXW6YTBOI"

// Seed TOTP rovnou do SecretBytes:
crypto::SecretBytes seed(core::base32DecodedMaxSize(seed_text.size()));
Result<size_t> written = core::base32DecodeInto(seed_text, core::Base32Padding::None, seed.mutableView());
if (!written.ok()) return written.error();                     // Format = neplatný seed
crypto::SecretBytes exact(seed.view().first(written.value()));

// Fráze opsaná člověkem ("abcd-efgh-…"):
Result<std::vector<uint8_t>> phrase = core::crockfordDecode(typed, core::CrockfordInput::Human);

// Rámec pro QR:
std::string qr_text = core::base45Encode(frame);
```

```python
from ithaca.ap import primitives
primitives.base32_encode(b"foobar")                     # 'MZXW6YTBOI======'
primitives.base32_decode("MZXW6YTBOI", padding=False)   # b'foobar'
primitives.crockford_decode("csqp-yrk1-e8", human=True)  # b'foobar'
primitives.base45_encode(b"AB")                          # 'BB8'
# neplatný text -> ithaca.ap.FormatError
```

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
Kódování textu zkoušejí `test_core_base32` (RFC 4648 kap. 10 s výplní i bez, Crockford: abeceda,
`Human` vstup, záporné případy – malá písmena, znaky mimo abecedu, nenulové doplňkové bity, špatná
délka a výplň, malý výstup u `…Into`) a `test_core_base45` (příklady RFC 9285 kap. 4.3 a 4.4, meze
65535 a 255, délka mod 3 = 1).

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
