# `ithaca::apssh_codec` – přísné CBOR, hex a UTF-8 (komponenta `apssh_codec`)

Cíl CMake `ithaca::apssh_codec` (statická knihovna). Staví se jen s volbou
`ITHACA_LIB_WITH_APSSH=ON` (výchozí `OFF`). Nejnižší komponenta jádra protokolu apssh
([apssh/design.md](../apssh/design.md), kap. A1 a A11); nad ní stojí
[`apssh_events`](apssh_events.md), [`apssh_secure`](apssh_secure.md) a
[`apssh_identity`](apssh_identity.md).

## Účel

Protokol apssh podepisuje, hashuje a porovnává **bajty** zpráv, proto musí každá hodnota mít
právě jeden zápis. Komponenta dává:

- **kodér deterministického CBOR** (RFC 8949, kap. 4.2.1): nejkratší zápis čísel a délek, klíče map
  seřazené podle bajtů zakódovaného klíče,
- **přísný dekodér**, který cokoli jiného odmítne: delší zápis čísla nebo délky, neurčité délky,
  neseřazené nebo opakované klíče, klíč jiného typu než text, záporná čísla, tagy, čísla
  s plovoucí čárkou, `null`, `undefined`, neplatné UTF-8, zbytek za koncem hodnoty, vnoření hlubší
  než `kCborMaxDepth` (8),
- převod hex ↔ bajty, kontrolu UTF-8 a délku prvních N znaků Unicode (pro krácení textu v logu).

Podmnožina typů je přesně ta, kterou používají formáty apssh
([protocols/apssh-messages.cddl](../protocols/apssh-messages.cddl)): nezáporné celé číslo, bajty,
text, pole, mapa s textovými klíči, `true` / `false`.

Proč vlastní kodek a ne `nlohmann::json::from_cbor`: ten nekanonické tvary přijímá (delší zápis
čísla, opakovaný klíč, neurčité délky) a hodnotu po dekódování nelze od kanonické odlišit. U
podepsaných dat by to znamenalo dvě různé posloupnosti bajtů se stejným významem.

## Závislosti

- Komponenta `core` (`Result<T>`, `ErrorCode`). Žádná cizí knihovna, žádné I/O, žádná vlákna.
- Připojení: `target_link_libraries(muj-cil PRIVATE ithaca::apssh_codec)`,
  vkládání `#include <ithaca/apssh/codec/cbor.h>`.

## Vlákna a real-time

Čisté funkce nad daty volajícího; lze je volat z libovolného vlákna. Alokují paměť – **nejsou
`RT-SAFE`**. Objekt `CborValue` patří jednomu vláknu.

## Hlavičky

| Hlavička | K čemu je |
|---|---|
| `ithaca/apssh/codec/cbor.h` | `CborValue`, `encodeCbor`, `decodeCbor`, `kCborMaxDepth` |
| `ithaca/apssh/codec/text.h` | `toHexLower`, `toHexUpper`, `fromHex`, `isValidUtf8`, `utf8PrefixSize` |

Referenční pravdou jsou komentáře v hlavičkách; tato stránka signatury neopisuje.

## Klíčové typy

`CborValue` je hodnota jednoho ze šesti typů (`Unsigned`, `Bytes`, `Text`, `Array`, `Map`,
`Boolean`). Vzniká továrními metodami (`CborValue::unsignedInteger(8)`, `bytes(...)`, `text(...)`,
`boolean(...)`, `array()`, `map()`), skládá se metodami `append` (pole) a `set` (mapa; stejný klíč
hodnotu přepíše). Čtení: `isMap()`, `asUnsigned()`, `asText()`, `asBytes()`, `size()`, `at(i)`,
`keyAt(i)`, `find("klíč")`, `isBytesOfSize(n)`.

Kontrolu schématu dělá volající; pomáhá mu `hasExactKeys({...})` – mapa má právě tyto klíče a žádný
jiný. Neznámé pole ve zprávě je v apssh chyba, ne rozšíření.

Pořadí vkládání do mapy nehraje roli: `encodeCbor` klíče seřadí. `decodeCbor` vrací mapu v pořadí
na drátě (které je po kontrole totožné s kanonickým).

## Chyby

| Funkce | Kód | Kdy |
|---|---|---|
| `decodeCbor` | `Format` | vstup není jedna hodnota v deterministickém tvaru z podporované podmnožiny |
| `fromHex` | `Format` | lichý počet znaků nebo znak mimo `0-9a-fA-F` |

`encodeCbor` chybu nehlásí (hodnota složená přes `CborValue` je vždy zapsatelná).

## Příklad

Překládaný příklad: `tests/apssh/codec/example_apssh_codec.cpp`.

```cpp
#include <ithaca/apssh/codec/cbor.h>
#include <ithaca/apssh/codec/text.h>

using namespace ithaca::apssh::codec;

CborValue message = CborValue::map();
message.set("type", CborValue::text("ping"));
message.set("request_id", CborValue::unsignedInteger(8));
const std::vector<uint8_t> bytes = encodeCbor(message);
// toHexLower(bytes) == "a264747970656470696e676a726571756573745f696408"

const ithaca::Result<CborValue> decoded = decodeCbor(bytes);
if (decoded.ok() && decoded.value().hasExactKeys({"type", "request_id"})) {
    const uint64_t request_id = decoded.value().find("request_id")->asUnsigned();
}
```

## Testy

| Test | Co ověřuje |
|---|---|
| `test_apssh_codec_cbor` | příklady z RFC 8949, řazení klíčů, každý druh odmítnutí, mez hloubky; **všechna CBOR ze zlatých vektorů** (`messages.json`, `device-list.json`, `noise-nk.json`, `noise-nn.json`) se dekódují a znovu zakódují na stejné bajty a odpovídají čitelné podobě; nekanonické případy z vektorů se odmítnou |
| `test_apssh_codec_text` | hex oběma směry, platné a neplatné UTF-8, délka prvních N znaků |
| `test_apssh_codec_example` | příklad z této stránky |

## Hooky

Žádné.

## Co zatím chybí

- Kodeky jednotlivých řídicích zpráv (`hello`, `connect`, …) – patří do vrstvy L5 (`service`).
- Kontrola normalizace Unicode (NFC) – kodek ověřuje jen platnost UTF-8.
