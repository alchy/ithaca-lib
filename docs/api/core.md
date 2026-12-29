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
| `ithaca/core/c_abi_guard.h` | hlavičkoví pomocníci pro vlastní C ABI bez `nlohmann/json`: `wipeMemory`, `wipeString`, `toHexLower`, `appendHexLower`, `hexNibble`, `parseHexFixed`, `checkJsonDepthLimit`, `guardedCAbiCall` |
| `ithaca/core/jni_raii.h` | podmíněné hlavičkové RAII obaly pro JNI (`ITHACA_HAS_JNI`): `JniThreadEnv`, `ScopedCBuffer`, `ScopedJniSecretBytes`, `ScopedJniSecretCString`, `ScopedJniUtfChars`, `wipeJavaByteArray`, `makeJavaByteArray`, `utf8ToJavaByteArray` |
| `ithaca/core/base32.h` | `base32Encode`, `base32Decode`, `base32DecodeInto`, `Base32Padding`, `crockfordEncode`, `crockfordDecode`, `crockfordDecodeInto`, `CrockfordInput` (včetně `StrictCaseInsensitive`), `crockfordBitBufferSize`, `crockfordEncodeBits`, `crockfordDecodeBitsInto`, `crockfordSymbol`, `crockfordValue`, `base32DecodedMaxSize` |
| `ithaca/core/base45.h` | `base45Encode`, `base45Decode`, `base45DecodeInto`, `base45DecodedMaxSize` (RFC 9285) |
| `ithaca/core/version.h` | makra `ITHACA_LIB_VERSION_*` a funkce `ithaca::core::versionString`, `versionMajor/Minor/Patch` |

Referenční pravdou jsou komentáře v hlavičkách; tato stránka signatury neopisuje.

## Klíčové typy

- **`ithaca::ErrorCode`** – druh chyby: `Ok`, `InvalidArgument`, `NotFound`, `Io`, `Format`, `Unsupported`,
  `Busy`, `Cancelled`, `Timeout`, `Device`, `Internal`, `VerificationFailed` (podpis nebo ověřovací
  značka nesouhlasí – komponenta [`crypto`](crypto.md)). Hodnoty se jen přidávají na konec.
- **`ithaca::Error`** – pole `code` (`ErrorCode`), `message` (anglický text pro log) a `uint32_t subcode`
  (výchozí 0). Výchozí hodnota znamená „bez chyby“ (`ok()`). `std::string errorText(const Error&)` vrátí
  text pro výpis („`Format: base45: …`“); `errorCodeName(code)` jméno kódu. `Result<T>` i `Status` se dají
  vytvořit přímo z `Error` (`return result.error();` v funkci vracející jiný `Result<U>`). Vše je ve jmenném
  prostoru `ithaca` (`ithaca/core/result.h`); `value()` je na konstantním i nekonstantním `Result` (vrací `const T&`, resp. `T&`); `take()` jen na nekonstantním.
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

## Kódování textu: Base32, Crockford Base32, Base45

Hlavičky `ithaca/core/base32.h` a `ithaca/core/base45.h`, jmenný prostor `ithaca::core`. Bez I/O
a bez třetích stran (je to převod textu, ne kryptografie). Z Pythonu: `ithaca.crypto` a
`ithaca.ap.primitives` ([ap_python](ap_python.md#9-přehled-primitiv-ithacacrypto-a-ithacaapprimitives)).

Typy: `data` je `std::span<const uint8_t>` (vznikne z `std::vector<uint8_t>`, `std::array`,
`SecretBytes::view()`), `text` je `std::string_view`, `output` je `std::span<uint8_t>`.

| Funkce | Co dělá |
|---|---|
| `base32Encode(data, padding = Required)` → `std::string` | Base32 RFC 4648 (A–Z, 2–7); `Base32Padding::None` vynechá `=` |
| `base32Decode(text, padding = Required)` → `Result<std::vector<uint8_t>>` | striktní dekódování |
| `base32DecodeInto(text, padding, output)` → `Result<size_t>` | totéž do paměti volajícího |
| `crockfordEncode(data)` → `std::string` | Crockford Base32 velkými písmeny, bez výplně |
| `crockfordDecode(text, input = Canonical)` / `crockfordDecodeInto(text, input, output)` | striktní dekódování; `CrockfordInput::Human` (aliasy `I/L→1`, `O→0`, pomlčky `-`) nebo `CrockfordInput::StrictCaseInsensitive` (malá písmena a `-`, ale přísně odmítá `I, L, O, U`) |
| `crockfordBitBufferSize(symbol_count)` → `size_t` | nejmenší počet bajtů pro `symbol_count` 5bitových znaků: `ceil(symbol_count * 5 / 8)` (`constexpr`, `RT-SAFE`) |
| `crockfordEncodeBits(msb_bits, symbol_count, group_size = 0)` → `Result<std::string>` | zakóduje přesně `symbol_count` 5bitových znaků (MSB-first) z bitového bufferu; s `group_size > 0` vloží `-` po každých `group_size` znacích |
| `crockfordDecodeBitsInto(text, expected_symbols, input, out_msb_bits, skip_whitespace = false)` → `Status` | dekóduje přesně `expected_symbols` znaků do MSB-first bitového bufferu (výstup předem i při chybě bezpečně vynuluje; přebytečné dolní bity posledního bajtu jsou 0) |
| `crockfordSymbol(uint8_t value)` → `char` | znak pro hodnotu 0–31; jiná hodnota → `'\0'` |
| `crockfordValue(char symbol, input = Canonical)` → `int` | hodnota 0–31; **neplatný znak → −1** (i `-` v režimu `Human`, pomlčky přeskakuje volající) |
| `base45Encode(data)` → `std::string` | Base45 RFC 9285 (alfanumerický režim QR kódu); abeceda `0–9 A–Z`, mezera a `$ % * + - . / :` (45 znaků) |
| `base45Decode(text)` → `Result<std::vector<uint8_t>>` / `base45DecodeInto(text, output)` → `Result<size_t>` | striktní dekódování |
| `base32DecodedMaxSize(n)`, `base45DecodedMaxSize(n)` | nejvíc bajtů z textu délky `n` (velikost bufferu pro `…Into`); `base32DecodedMaxSize` platí i pro Crockford (pomlčky jen zmenší výsledek) |

Výsledky (`Result`, `ok()`, `value()`, `error().code`), typ `SecretBytes` a mapování chyb do Pythonu a C
popisuje [společný oddíl primitiv](crypto.md#společné-pro-všechna-primitiva-výsledek-chyby-bajty-tajemství).
Parametr `output` funkcí `…Into` je `std::span<uint8_t>` – paměť volajícího, smí být větší než potřeba;
výsledek je počet zapsaných bajtů.

**Pořadí bitů** je u obou abeced Base32 stejné (RFC 4648, kap. 6): bajty se čtou jako jeden proud
bitů od nejvyššího bitu prvního bajtu, každý znak nese dalších 5 bitů, poslední znak se doplní
nulovými bity. Z `n` znaků vznikne `floor(5n / 8)` bajtů. Příklad: bajt `f` = `01100110` → skupiny
`01100` `110`+`00` → hodnoty 12 a 24 → `MY`; dvě přidané nuly jsou **doplňkové bity**. Text `MZ`
(hodnota 25 = `11001`) by měl doplňkové bity `01` – to žádné kódování nevyrobí, proto je to chyba. Crockfordova specifikace popisuje zápis
**čísel**; tady se používá na bajty se stejným pořadím bitů jako RFC 4648 (`"foobar"` →
RFC 4648 `MZXW6YTBOI`, Crockford `CSQPYRK1E8`). Kontrolní znak (mod 37) ze specifikace se
nepoužívá – kontrolu si dělá aplikace. Výstup je kompatibilní s jinými knihovnami „Crockford Base32
pro bajty“ (např. Go `encoding/base32` s Crockfordovou abecedou), ne s převodem celého čísla. Kód, jehož délka v bitech není násobkem 8 (např. 202 bitů dat → 41 znaků
po 5 bitech, poslední znak doplněný 3 nulovými bity),
si aplikace poskládá po znacích funkcemi `crockfordSymbol` a `crockfordValue` – bez vlastní abecedy:

<!-- doc-check
#include <ithaca/core/base32.h>
#include <ithaca/core/result.h>
using namespace ithaca;
-->
```cpp
// groups: hodnoty 0..31 (5 bitů na znak, od nejvyšších bitů kódu)
std::string encodeGroups(const std::vector<uint8_t>& groups) {
    std::string code;
    for (const uint8_t five_bits : groups) code += core::crockfordSymbol(five_bits);
    return code;
}
// zpět: pomlčky přeskočit, jinak -1 = neplatný znak
Result<std::vector<uint8_t>> decodeGroups(std::string_view typed) {
    std::vector<uint8_t> groups;
    for (const char symbol : typed) {
        if (symbol == '-') continue;
        const int value = core::crockfordValue(symbol, core::CrockfordInput::Human);
        if (value < 0) return makeError(ErrorCode::Format, "invalid character in code");
        groups.push_back(static_cast<uint8_t>(value));
    }
    return groups;
}
```

**Dekódování je striktní** – v režimu `Canonical` (a u Base32 a Base45 vždy) přijme jen jediný
kanonický zápis; režim `Human` navíc toleruje přesně vyjmenované varianty psaní (níže). Okolní
mezery ani konce řádků knihovna neořezává – text od uživatele si aplikace před dekódováním ořízne
(`strip()`), jinak dostane `Format`:

- Base32: jen velká písmena A–Z a číslice 2–7 (malá písmena jsou `Format` – převod na velká je na aplikaci);
  délka, která mohla vzniknout zakódováním – počet znaků bez výplně mod 8 určuje bajty za celými pěticemi:

  | znaků mod 8 | 0 | 2 | 4 | 5 | 7 | 1, 3, 6 |
  |---|---|---|---|---|---|---|
  | bajtů navíc | 0 | 1 | 2 | 3 | 4 | chyba `Format` |

  nulové doplňkové bity; výplň `=` přesně podle volby:
  `Required` = délka násobkem 8 a výplň jen na konci, `None` = žádné `=`. Mezery a konce řádků jsou chyba.
- Crockford `Canonical`: jen znaky `0–9 A–Z` bez `I L O U` (přesně výstup kódování). `Human`: malá
  písmena = velká, `I` a `L` = 1, `O` = 0, pomlčky `-` se přeskočí; `U`, mezera a jiné znaky jsou
  chyba. `StrictCaseInsensitive`: malá písmena = velká a pomlčky `-` se přeskočí, ale **přísně odmítá**
  `I, L, O, U` (žádné přemapování) – hodí se pro strojově generované kódy pozvánek a záloh, kde
  tichá záměna písmene za číslici není žádoucí. Pro kódy nezarovnané na celé bajty (např. 202bitové
  kódy = 41 znaků nebo 120bitové exportní fráze = 24 znaků) použijte přímo `crockfordEncodeBits`
  (včetně seskupování `group_size`) a `crockfordDecodeBitsInto` (volitelně se `skip_whitespace = true`).
  Délka a doplňkové bity u bajtového `crockfordDecode*` jsou jako u Base32 bez výplně.
- Base45: jen znaky abecedy (malá písmena ne), délka mod 3 není 1, trojice nad 65535 a poslední
  dvojice nad 255 jsou chyba (RFC 9285, kap. 6).

**Chyby:** `Format` (Python `ap.FormatError`, C `AP_FORMAT`) – neplatný znak, délka, doplňkové bity
nebo výplň; `InvalidArgument` (Python `ap.InvalidArgumentError`) – u `…Into` je výstup menší než potřeba. Text chyby **nikdy neobsahuje** dekódovaná data.

Python místo `Base32Padding` bere `padding: bool` (`True` = `Required`, `False` = `None`).

**Recept – seed TOTP:** seed z `otpauth://…&secret=…` nebo opsaný uživatelem: aplikace odstraní mezery
a převede na velká písmena, pak `base32DecodeInto(…, Base32Padding::None, …)` (Python
`base32_decode(seed.replace(" ", "").upper(), padding=False)`).

**Tajemství:** dekódovaný text bývá tajný (seed TOTP, fráze zálohy). Varianty `…Into` zapisují do
paměti volajícího, typicky `crypto::SecretBytes::mutableView()` – klíč tak nevznikne v dočasném
`std::vector`. Při chybě může být výstup částečně přepsaný; volající ho zahodí (`SecretBytes` se
vynuluje). Komponenta `core` na `crypto` nezávisí, proto `SecretBytes` nevrací sama; jeho API (`SecretBytes(size)`,
`SecretBytes(ByteView)` kopie, `view()`, `mutableView()`, `size()`) popisuje [crypto](crypto.md).

**Vlákna:** libovolné mimo RT (kódování alokuje); `crockfordSymbol`, `crockfordValue` a
`…DecodedMaxSize` jsou `RT-SAFE`.

```cpp
#include <ithaca/core/base32.h>
#include <ithaca/core/base45.h>
#include <ithaca/core/result.h>
#include <ithaca/crypto/secret_bytes.h>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>
using namespace ithaca;

// (1) Tajný text (seed TOTP, fráze zálohy) rovnou do SecretBytes – bez dočasného vektoru:
Result<crypto::SecretBytes> decodeSecret(std::string_view text) {
    crypto::SecretBytes buffer(core::base32DecodedMaxSize(text.size()));
    Result<size_t> written = core::base32DecodeInto(text, core::Base32Padding::None, buffer.mutableView());
    if (!written.ok()) return written.error();                  // Format = neplatný text
    return crypto::SecretBytes(buffer.view().first(written.value()));
}

// (2) Tajná fráze opsaná člověkem ("csqp-yrkI-e8"): totéž s Crockfordem v režimu Human
Result<crypto::SecretBytes> decodeTypedPhrase(std::string_view typed) {
    crypto::SecretBytes buffer(core::base32DecodedMaxSize(typed.size()));
    Result<size_t> written = core::crockfordDecodeInto(typed, core::CrockfordInput::Human, buffer.mutableView());
    if (!written.ok()) return written.error();
    return crypto::SecretBytes(buffer.view().first(written.value()));
}

// (3) Veřejná data: obyčejné funkce
std::string qrText(const std::vector<uint8_t>& frame) { return core::base45Encode(frame); }

Status publicExamples() {
    const std::string foobar = "foobar";
    const std::vector<uint8_t> bytes(foobar.begin(), foobar.end());
    const std::string label = core::base32Encode(bytes, core::Base32Padding::None);   // "MZXW6YTBOI"
    Result<std::vector<uint8_t>> code = core::crockfordDecode("CSQPYRK1E8");          // bajty "foobar"
    if (!code.ok()) return code.error();
    Result<std::vector<uint8_t>> qr = core::base45Decode(qrText(bytes));
    if (!qr.ok()) return qr.error();                    // Format = neplatný text
    return okStatus();
}
```

```python
from ithaca import ap
from ithaca.ap import primitives

primitives.base32_encode(b"foobar")                      # 'MZXW6YTBOI======'
primitives.base32_decode("MZXW6YTBOI", padding=False)    # b'foobar'
primitives.crockford_decode("csqp-yrkI-e8", human=True)  # b'foobar'
primitives.base45_encode(b"AB")                          # 'BB8'
try:
    primitives.base45_decode("GGW")                      # 65536 > 65535
except ap.FormatError as error:
    print(error)
```

<!-- doc-check
void print_ap_error(const char* what);
const uint8_t* frame; size_t frame_size;
-->
```c
/* print_ap_error: pomocná funkce volajícího, viz crypto.md (společné konvence C) */
#include <ithaca/ap/ap_c.h>

/* int32_t ap_base32_encode(const uint8_t* data, size_t size, int32_t padding, ap_buffer* out_text);
   int32_t ap_base32_decode(const char* text, size_t text_size, int32_t padding, ap_buffer* out_data);
           padding: 1 = s výplní '=', 0 = bez výplně
   int32_t ap_crockford_encode(const uint8_t* data, size_t size, ap_buffer* out_text);
   int32_t ap_crockford_decode(const char* text, size_t text_size, int32_t mode, ap_buffer* out_data);
           mode: AP_CROCKFORD_CANONICAL (0) | AP_CROCKFORD_HUMAN (1) | AP_CROCKFORD_STRICT_CI (2)
   int32_t ap_crockford_encode_bits(const uint8_t* msb_bits, size_t bits_size, size_t symbol_count,
                                    size_t group_size, ap_buffer* out_text);
   int32_t ap_crockford_decode_bits(const char* text, size_t text_size, size_t expected_symbols,
                                    int32_t mode, int32_t skip_whitespace, ap_buffer* out_msb_bits);
   int32_t ap_base45_encode(const uint8_t* data, size_t size, ap_buffer* out_text);
   int32_t ap_base45_decode(const char* text, size_t text_size, ap_buffer* out_data);
   Text na výstupu je bez koncové nuly; mezery na okrajích C neořezává (vyjma skip_whitespace u decode_bits). */
#include <stdio.h>
#include <string.h>

/* int32_t ap_base45_encode(const uint8_t* data, size_t size, ap_buffer* out_text);
   int32_t ap_crockford_decode(const char* text, size_t text_size, int32_t human, ap_buffer* out_data); */
ap_buffer text = {0}, bytes = {0};
if (ap_base45_encode(frame, frame_size, &text) != AP_OK) {      /* text.data bez koncové nuly, text.size */
    print_ap_error("base45");
}
const char* typed = "csqp-yrkI-e8";
if (ap_crockford_decode(typed, strlen(typed), 1 /* human */, &bytes) == AP_FORMAT) {
    print_ap_error("neplatný kód");
}
ap_buffer_free(&text);
ap_buffer_free(&bytes);
```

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

<!-- doc-check
#include <ithaca/core/c_buffer.h>
-->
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

### `c_abi_guard.h` – pomocníci pro vlastní C ABI bez `nlohmann/json`

Hlavičkový soubor `<ithaca/core/c_abi_guard.h>` (jmenný prostor `ithaca::core`, bez třetích stran
a bez závislosti na `ithaca::crypto` či `nlohmann/json`) doplňuje `c_buffer.h` o opakovaně používané
stavební kameny vlastních C ABI knihoven a izolovaných enkláv:

| Funkce | Co dělá | Vlákno / poznámka |
|---|---|---|
| `wipeMemory(void* data, size_t size)` | bezpečné nulování paměti `volatile` smyčkou bez závislosti na `crypto` | `RT-SAFE`, `noexcept`, `nullptr` dovolen |
| `wipeString(std::string& text)` | vynuluje bajty `text` a řetězec vyprázdní | `RT-SAFE`, `noexcept` |
| `toHexLower(bytes)` / `appendHexLower(out, bytes)` | převod bajtů na hex malými písmeny | mimo RT (alokuje) |
| `hexNibble(char c)` | hodnota hex znaku `0..15` (`0–9`, `a–f`, `A–F`), jinak `-1` | `RT-SAFE`, `noexcept` |
| `parseHexFixed<N>(hex, std::array<uint8_t, N>& out)` | striktní převod `2*N` hex znaků; při chybě `out` vynuluje a vrátí `false` | `RT-SAFE`, `noexcept` |
| `checkJsonDepthLimit(raw, max_depth = 32)` | ochrana proti DoS příliš hlubokým JSON před voláním parseru (ignoruje `{` a `[` uvnitř uvozovek včetně escapování `\\`); chyba `Format` | `RT-SAFE` při úspěchu |
| `guardedCAbiCall(body, [on_success,] on_error)` | bezvýjimkový trampolín pro C ABI: přeloží `Status` na kód `AP_*`, při chybě/výjimce zavolá `on_error(ErrorCode, std::string_view)` | libovolné, `noexcept` |

```cpp
#include <ithaca/core/c_abi_guard.h>

#include <array>
#include <string>
#include <string_view>

extern "C" int32_t enclave_parse_id(const char* hex_id, size_t hex_len, ap_buffer* out) {
    ithaca::resetCBuffer(out);
    std::string last_err;
    return ithaca::core::guardedCAbiCall(
        [&]() -> ithaca::Status {
            if (hex_id == nullptr || out == nullptr) {
                return ithaca::makeError(ithaca::ErrorCode::InvalidArgument, "null argument");
            }
            std::array<uint8_t, 16> id{};
            if (!ithaca::core::parseHexFixed(std::string_view(hex_id, hex_len), id)) {
                return ithaca::makeError(ithaca::ErrorCode::Format, "expected 32 hex chars");
            }
            const std::string normalized = ithaca::core::toHexLower(id);
            ithaca::core::wipeMemory(id.data(), id.size());
            return ithaca::fillCBuffer(out, normalized);
        },
        [&](ithaca::ErrorCode, std::string_view msg) { last_err = std::string(msg); });
}
```

### `jni_raii.h` – podmíněné RAII obaly pro JNI

Hlavičkový soubor `<ithaca/core/jni_raii.h>` (jmenný prostor `ithaca::core::jni`) poskytuje RAII
obaly pro bezpečnou práci s JNI na Androidu i v desktopovém JDK. Hlavička se podmíněně zapíná, jen
když je dostupné `<jni.h>` (`__ANDROID__`, `ITHACA_WITH_JNI`, `__has_include(<jni.h>)`, nebo mock
`ITHACA_TEST_MOCK_JNI`), takže na desktopových sestaveních bez JDK nezpůsobuje chybu překladu
(nedefinuje makro `ITHACA_HAS_JNI`; definováním `ITHACA_REQUIRE_JNI` lze vyžádat chybu překladu).

| Typ / funkce | Účel |
|---|---|
| `JniThreadEnv(JavaVM*)` | získá `JNIEnv*` pro aktuální vlákno; pokud nebylo připojené, zavolá `AttachCurrentThread` (sjednocuje signaturu Android NDK i desktop JDK) a v destruktoru `DetachCurrentThread` |
| `ScopedCBuffer<BufferT, FreeFn>` | RAII vlastník C ABI bufferu (`ap_buffer` + vlastní `*_buffer_free`), podporuje přesun (`move`) |
| `ScopedJniSecretBytes(env, jbyteArray)` | zkopíruje tajné bajty přes `GetByteArrayRegion` (nepinuje GC) a v destruktoru je vynuluje přes `wipeMemory` |
| `ScopedJniSecretCString(env, jstring)` | přečte tajné heslo přes `GetStringUTFRegion` (nevytváří nekontrolovanou kopii v JVM; kódování je JNI Modified UTF-8, pro non-BMP hesla předávaná do RFC 3629 UTF-8 / NFC převeďte v Javě na UTF-8 `byte[]` a použijte `ScopedJniSecretBytes` + `wipeJavaByteArray`) a v destruktoru provede `wipeString` |
| `ScopedJniUtfChars(env, jstring)` | RAII obal nad `GetStringUTFChars` / `ReleaseStringUTFChars` pro netajné texty |
| `wipeJavaByteArray(env, jbyteArray)` | přepíše obsah Java `byte[]` nulami po 256 B blocích bez heap alokace |
| `makeJavaByteArray(env, data, size)` / `utf8ToJavaByteArray(env, text)` | vytvoří nové Java `byte[]` s kontrolou výjimek a přetečení `jsize` |

Test `test_core_jni_raii` ověřuje všechny třídy a pomocné funkce na desktopu pomocí minimálního
mocku `JavaVM` / `JNIEnv` (`ITHACA_TEST_MOCK_JNI`).

<!-- doc-check: skip - vyžaduje <jni.h> (Android NDK / JDK); ověřeno testem test_core_jni_raii -->
```cpp
#include <ithaca/core/jni_raii.h>

#ifdef ITHACA_HAS_JNI
static void jniExample(JavaVM* vm, jbyteArray secret_array) {
    ithaca::core::jni::JniThreadEnv env(vm);
    if (!env) return;
    {
        ithaca::core::jni::ScopedJniSecretBytes secret(env.get(), secret_array);
        if (secret.ok()) {
            const std::span<const uint8_t> bytes = secret.view();
            (void)bytes;
        }
    }  // C++ kopie je bezpečně vynulovaná
    ithaca::core::jni::wipeJavaByteArray(env.get(), secret_array);
}
#endif
```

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
