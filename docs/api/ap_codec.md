# `ithaca::ap_codec` – přísné CBOR, hex a UTF-8 (komponenta `ap_codec`)

Cíl CMake `ithaca::ap_codec` (statická knihovna). Staví se jen s volbou
`ITHACA_LIB_WITH_AP=ON` (výchozí `OFF`). Nejnižší komponenta jádra protokolu ap
([ap/design.md](../ap/design.md), kap. A1 a A11); nad ní stojí
[`ap_events`](ap_events.md), [`ap_secure`](ap_secure.md) a
[`ap_identity`](ap_identity.md).

## Účel

Protokol ap podepisuje, hashuje a porovnává **bajty** zpráv, proto musí každá hodnota mít
právě jeden zápis. Komponenta dává:

- **kodér deterministického CBOR** (RFC 8949, kap. 4.2.1): nejkratší zápis čísel a délek, klíče map
  seřazené podle bajtů zakódovaného klíče,
- **přísný dekodér**, který cokoli jiného odmítne: delší zápis čísla nebo délky, neurčité délky,
  neseřazené nebo opakované klíče, klíč jiného typu než text, záporná čísla, tagy, čísla
  s plovoucí čárkou, `null`, `undefined`, neplatné UTF-8, zbytek za koncem hodnoty, vnoření hlubší
  než `kCborMaxDepth` (8),
- převod hex ↔ bajty, kontrolu UTF-8 a délku prvních N znaků Unicode (pro krácení textu v logu).

Podmnožina typů je přesně ta, kterou používají formáty ap
([protocols/ap-messages.cddl](../protocols/ap-messages.cddl)): nezáporné celé číslo, bajty,
text, pole, mapa s textovými klíči, `true` / `false`.

Proč vlastní kodek a ne `nlohmann::json::from_cbor`: ten nekanonické tvary přijímá (delší zápis
čísla, opakovaný klíč, neurčité délky) a hodnotu po dekódování nelze od kanonické odlišit. U
podepsaných dat by to znamenalo dvě různé posloupnosti bajtů se stejným významem.

## Závislosti

- Komponenta `core` (`Result<T>`, `ErrorCode`). Žádná cizí knihovna, žádné I/O, žádná vlákna.
- Připojení: `target_link_libraries(muj-cil PRIVATE ithaca::ap_codec)`,
  vkládání `#include <ithaca/ap/codec/cbor.h>`.

## Vlákna a real-time

Čisté funkce nad daty volajícího; lze je volat z libovolného vlákna. Alokují paměť – **nejsou
`RT-SAFE`**. Objekt `CborValue` patří jednomu vláknu.

## Hlavičky

| Hlavička | K čemu je |
|---|---|
| `ithaca/ap/codec/cbor.h` | `CborValue`, `encodeCbor`, `decodeCbor`, `kCborMaxDepth` |
| `ithaca/ap/codec/text.h` | `toHexLower`, `toHexUpper`, `fromHex`, `isValidUtf8`, `utf8PrefixSize` |

Referenční pravdou jsou komentáře v hlavičkách; tato stránka signatury neopisuje.

## Klíčové typy

`CborValue` je hodnota jednoho ze šesti typů (`Unsigned`, `Bytes`, `Text`, `Array`, `Map`,
`Boolean`). Vzniká továrními metodami (`CborValue::unsignedInteger(8)`, `bytes(...)`, `text(...)`,
`boolean(...)`, `array()`, `map()`), skládá se metodami `append` (pole) a `set` (mapa; stejný klíč
hodnotu přepíše). Čtení: `isMap()`, `asUnsigned()`, `asText()`, `asBytes()`, `size()`, `at(i)`,
`keyAt(i)`, `find("klíč")`, `isBytesOfSize(n)`.

Kontrolu schématu dělá volající; pomáhá mu `hasExactKeys({...})` – mapa má právě tyto klíče a žádný
jiný. Neznámé pole ve zprávě je v ap chyba, ne rozšíření.

**Tajemství ve stromu** (např. seedy TOTP v zakódovaném trezoru): `value.wipe()` přepíše nulami
bajty, texty a klíče celé hodnoty (rekurzivně) a hodnotu vyprázdní na číslo 0. `CborWipeGuard
guard(value);` zavolá `wipe()` při zániku – i na chybových cestách. Nuluje se jen paměť, kterou
hodnota drží teď: kopie vzniklé realokací vektorů při skládání (`append`, `set`) ani kopie hodnoty
jinde se nenulují (strom s tajemstvím skládat bez kopií, výsledek `encodeCbor` nulovat zvlášť).
`Result<T>::value()` vrací referenci na uloženou hodnotu, takže strážce nad `decoded.value()` nuluje
přímo dekódovaný strom. Tajemství ven předat jako `crypto::SecretBytes` (kopie, která se sama nuluje),
ne jako `std::vector`:

```cpp
#include <ithaca/ap/codec/cbor.h>
#include <ithaca/core/result.h>
#include <ithaca/crypto/secret_bytes.h>

using namespace ithaca;
namespace codec = ithaca::ap::codec;

Result<crypto::SecretBytes> readSeed(codec::ByteView plaintext) {
    Result<codec::CborValue> decoded = codec::decodeCbor(plaintext);
    if (!decoded.ok()) return decoded.error();
    codec::CborWipeGuard wipe_tree(decoded.value());   // nuluje strom pri kazdem navratu
    const codec::CborValue* seed = decoded.value().find("seed");
    if (seed == nullptr || !seed->isBytes()) return makeError(ErrorCode::Format, "seed missing");
    return crypto::SecretBytes(crypto::ByteView(seed->asBytes()));
}
```

Pořadí vkládání do mapy nehraje roli: `encodeCbor` klíče seřadí. `decodeCbor` vrací mapu v pořadí
na drátě (které je po kontrole totožné s kanonickým).

## Chyby

| Funkce | Kód | Kdy |
|---|---|---|
| `decodeCbor` | `Format` | vstup není jedna hodnota v deterministickém tvaru z podporované podmnožiny |
| `fromHex` | `Format` | lichý počet znaků nebo znak mimo `0-9a-fA-F` |

`encodeCbor` chybu nehlásí (hodnota složená přes `CborValue` je vždy zapsatelná).

## Příklad

Překládaný příklad: `tests/ap/codec/example_ap_codec.cpp`.

```cpp
#include <ithaca/ap/codec/cbor.h>
#include <ithaca/ap/codec/text.h>

using namespace ithaca::ap::codec;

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
| `test_ap_codec_cbor` | příklady z RFC 8949, řazení klíčů, každý druh odmítnutí, mez hloubky; **všechna CBOR ze zlatých vektorů** (`messages.json`, `device-list.json`, `noise-nk.json`, `noise-nn.json`) se dekódují a znovu zakódují na stejné bajty a odpovídají čitelné podobě; nekanonické případy z vektorů se odmítnou |
| `test_ap_codec_text` | hex oběma směry, platné a neplatné UTF-8, délka prvních N znaků |
| `test_ap_codec_example` | příklad z této stránky |

## Hooky

Žádné.

## Co zatím chybí

- Kodeky jednotlivých řídicích zpráv (`hello`, `connect`, …) – patří do vrstvy L5 (`service`).
- Kontrola normalizace Unicode (NFC) – kodek ověřuje jen platnost UTF-8.
