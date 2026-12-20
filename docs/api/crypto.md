# `ithaca::crypto` – kryptografie a identita zařízení (komponenta `crypto`)

Cíl CMake `ithaca::crypto` (statická knihovna). Staví se jen s volbou `ITHACA_LIB_WITH_AP=ON`
(výchozí `OFF`). Je to vrstva L0 protokolu ap ([ap/design.md](../ap/design.md), kap. A2).

## Účel

Tenká obálka nad cizí knihovnou mbedTLS 3.6 (rozhraní PSA Crypto). Dává vrstvám protokolu právě ty
stavební kameny, které potřebují, a nic víc:

- SHA-256 (i po částech), HMAC-SHA256/SHA1/SHA512, HKDF-SHA256, BLAKE2b, Argon2id
  ([doplňky](#doplňky-hmac-sha1512-sha-256-po-částech-blake2b-argon2id)),
- ověřené šifrování (AEAD) ChaCha20-Poly1305 a AES-256-GCM,
- X25519 (jednorázové klíče handshaku),
- křivku P-256: deterministický podpis ECDSA-SHA256 se surovým výstupem `r‖s`, ověření, ECDH,
  validaci veřejného klíče,
- bezpečnou náhodu, porovnání v konstantním čase, tajné bajty, které se při zániku vynulují,
- **port identity zařízení `DeviceKeys`** („čip“) a jeho softwarovou implementaci pro testy,
- **klienta TLS** (`TlsClient`, TLS 1.3 / 1.2) nad cizím proudem bajtů, s ověřením certifikátu
  serveru úložištěm důvěry systému – viz [TLS klient](#tls-klient).

Komponenta **žádnou kryptografii sama neimplementuje** (Argon2id a BLAKE2b dodává převzatý referenční kód
`3rd-party/argon2`, viz [third_party](third_party.md#argon2)), nesahá na síť ani na log a nezakládá
vlákna (soket pod TLS dodává vrstva nad ní portem `ByteStream`; ze souborů čte jen svazek CA
systému na Linuxu). Typy mbedTLS se ve veřejných hlavičkách neobjevují – vrstvy nad
`crypto` mbedTLS nevidí a nesmějí ho vkládat.

## Závislosti

- Komponenta `core` (`Result<T>`, `Status`, `ErrorCode`).
- Cizí knihovna mbedTLS (`ithaca::3p_mbedtls`, linkovaná `PRIVATE`); konfigurace je v
  `src/crypto/mbedtls/ithaca_mbedtls_config.h`, viz [third_party.md](third_party.md).
- Cizí referenční kód Argon2 a BLAKE2b (`ithaca::3p_argon2`, linkovaný `PRIVATE`), viz
  [third_party.md](third_party.md#argon2).
- Systém: zdroj entropie (Windows `BCryptGenRandom` – knihovna `bcrypt`; Linux `getrandom`;
  macOS `/dev/urandom`); úložiště důvěry pro TLS (Windows `crypt32`, macOS `Security.framework`
  a `CoreFoundation`, Linux soubory se svazkem CA).
- Připojení: `target_link_libraries(muj-cil PRIVATE ithaca::crypto)`,
  vkládání `#include <ithaca/crypto/p256.h>`.

## Vlákna a real-time

- Volné funkce (`sha256`, `aeadSeal`, `p256Sign` …) lze volat z libovolného vlákna. mbedTLS se
  překládá bez vlastních zámků, proto komponenta všechna volání PSA řadí **jedním vnitřním zámkem**;
  souběžná volání jsou bezpečná, ale neběží paralelně. (Sestavení s doplňkem konfigurace
  aplikace (`ITHACA_LIB_MBEDTLS_USER_CONFIG`, např. při sdílení Mbed TLS s libssh) má v mbedTLS zámky navíc
  zapnuté – [third_party](third_party.md); zámek komponenty zůstává a rozhraní ani chování se nemění.)
- **Nic z komponenty není `RT-SAFE`** kromě `secureZero` a `constantTimeEqual` (ostatní alokují
  a zamykají). Nevolat z audio vlákna.
- První volání v procesu inicializuje PSA Crypto (načte entropii systému); trvá déle než další.
- Objekt `SecretBytes` a instance `DeviceKeys` patří jednomu vláknu. Volání `DeviceKeys` smí
  blokovat (skutečný čip odpovídá desítky milisekund) – nikdy z GUI vlákna.

## Hlavičky

| Hlavička | K čemu je |
|---|---|
| `ithaca/crypto/secret_bytes.h` | `ByteView`, `SecretBytes`, `secureZero`, `constantTimeEqual` |
| `ithaca/crypto/random.h` | `randomBytes`, `randomSecret` |
| `ithaca/crypto/hash.h` | `sha256`, `Sha256Stream`, `hmacSha256`, `hmacSha1`, `hmacSha512`, `hkdfSha256`, `hkdfSha256Extract`, `hkdfSha256Expand` |
| `ithaca/crypto/blake2b.h` | `blake2b`, `blake2bKeyed` (RFC 7693) |
| `ithaca/crypto/argon2.h` | `Argon2Params`, `argon2id`, `argon2idWithSecret` (RFC 9106) |
| `ithaca/crypto/aead.h` | `AeadAlgorithm`, `aeadSeal`, `aeadOpen` |
| `ithaca/crypto/x25519.h` | `X25519KeyPair`, `x25519GenerateKeyPair`, `x25519KeyPairFromPrivateKey`, `x25519SharedSecret` |
| `ithaca/crypto/p256.h` | `P256KeyPair`, `p256GenerateKeyPair`, `p256KeyPairFromPrivateKey`, `p256ParsePublicKey`, `p256Sign`, `p256Verify`, `p256SharedSecret` |
| `ithaca/crypto/device_keys.h` | port `DeviceKeys` |
| `ithaca/crypto/software_device_keys.h` | `SoftwareDeviceKeys` – implementace portu v paměti (testy, M1a) |
| `ithaca/crypto/tls.h` | `TlsClient`, `TlsTrust`, port `ByteStream`, `TlsStatus`, `TlsFailure` |

Referenční pravdou jsou komentáře v hlavičkách; tato stránka signatury neopisuje.

## Klíčové typy

- **`crypto::ByteView`** – `std::span<const uint8_t>`; tak se předávají všechny vstupy (klíč, zpráva,
  nonce). Přijme `std::vector<uint8_t>`, `std::array`, `SecretBytes::view()`.
- **`crypto::SecretBytes`** – tajné bajty pevné délky. Při zániku i přesunu se paměť vynuluje;
  kopie jen výslovně přes `clone()`. Vracejí ho všechny funkce, jejichž výsledek je tajný (sdílené
  tajemství, výstup HKDF, otevřený text AEAD, soukromé klíče).
- **`crypto::Sha256Digest`**, **`P256PublicKey`** (65 B), **`P256Signature`** (64 B),
  **`X25519PublicKey`** (32 B) – pole pevné délky (`std::array`), takže délku hlídá překladač.
- **`crypto::AeadAlgorithm`** – `ChaCha20Poly1305` (RFC 8439) nebo `Aes256Gcm`. Oba: klíč 32 B,
  nonce 12 B, značka 16 B připojená za šifrový text.
- **`crypto::DeviceKeys`** – port identity zařízení. Zařízení má dva klíče P-256: **podpisový**
  (`sign(message)` → kanonický Low-S `r‖s`, `signingPublicKey()`) a **dohodový** (`agree(peer_public_key)` → sdílené
  tajemství, `keyAgreementPublicKey()`), plus volitelné `deleteStoredKeys()` pro trvalé smazání klíčů
  v hardwarovém úložišti (výchozí implementace vrací `Unsupported`). Soukromé klíče z portu nikdy nevycházejí.
- **`crypto::SoftwareDeviceKeys`** – implementace portu s klíči v paměti: `generate()` (náhodné),
  `fromSeed(seed)` (stejné semeno = stejné klíče), `fromSerialized` / `serialize` (64 B obou
  skalárů pro úložiště klíčů v souboru – profil zařízení; `serializeForTests` je starší jméno
  téhož).

### Tvary na drátě

| Co | Tvar |
|---|---|
| veřejný klíč P-256 | nekomprimovaný SEC1, 65 B: `0x04 ‖ X ‖ Y`; komprimovaný a hybridní tvar se odmítá |
| soukromý klíč P-256 | skalár 32 B, big-endian, v rozsahu 1 … n−1 |
| podpis ECDSA P-256 | surový `r ‖ s`, 64 B, kanonický Low-S (`s ≤ n / 2`; žádné DER na drátě – pro převod z čipu / KMS slouží přísný `p256DerToRaw64LowS` a `p256NormalizeLowS`) |
| sdílené tajemství P-256 | souřadnice X společného bodu, 32 B |
| klíče a tajemství X25519 | surových 32 B podle RFC 7748 |
| výstup AEAD | šifrový text `‖` značka (16 B) |

### Pravidla použití

- **Výstup ECDH (`p256SharedSecret`, `x25519SharedSecret`, `DeviceKeys::agree`) není klíč.** Vždy
  ho prožeňte `hkdfSha256` s popisem účelu v `info`.
- **Dvojice (klíč, nonce) se u AEAD nesmí opakovat.** O jedinečnost nonce se stará volající.
- **Podpis je deterministický** (RFC 6979): stejný klíč a zpráva dají stejné bajty. Přesto se podpisy
  **nikdy neporovnávají ani nehashují** jako identifikátor – ECDSA je tvárný (k `(r, s)` platí
  i `(r, n−s)`) a skutečný čip determinismus zaručit nemusí.
- Tajemství, značky a kódy porovnávejte jen `constantTimeEqual`, nikdy `memcmp` ani `==`.
- Veřejný klíč přijatý ze sítě převeďte na `P256PublicKey` funkcí `p256ParsePublicKey` – ta ověří,
  že bod leží na křivce. (`p256Verify` a `p256SharedSecret` ověřují klíč samy.)

### `SoftwareDeviceKeys` – jen testy a milník M1a

Soukromé klíče leží v paměti procesu a dají se vypsat (`serialize`); **není to ochrana
identity zařízení**. Profil zařízení ([ap_profile](ap_profile.md)) je tak ukládá do souboru
jen pro uživatele, dokud nepřibude čip. Skutečný čip (Windows TPM / CNG, macOS Secure Enclave) přijde později jako
další implementace téhož portu; kód nad portem se nezmění.

`fromSeed(seed)` odvozuje klíče tak, aby šly zopakovat v jiném jazyce (zlaté vektory): pro čítač
0, 1, 2 … se vezme `HKDF-SHA256(salt = prázdné, ikm = semeno, info = popisek ‖ bajt čítače, 32 B)`
a použije se první výsledek, který je platný skalár P-256 (prakticky vždy čítač 0). Popisek je
`ithaca-crypto/software-device-keys/1/signing` pro podpisový a
`ithaca-crypto/software-device-keys/1/key-agreement` pro dohodový klíč. Serializovaný tvar má 64 B:
podpisový soukromý klíč `‖` dohodový soukromý klíč.

## TLS klient

`TlsClient` je motor TLS **bez soketu**: bajty pod sebou čte a píše portem `ByteStream`, který
dodá vrstva nad ním ([`ap_transport`](ap_transport.md) nad sokety [`net`](net.md)). Všechny
operace jsou neblokující – když proud nemá data nebo nepřijímá, vrátí `WantRead` / `WantWrite`
a volající počká na soketu.

- **Protokol:** jen klient, TLS 1.3 (přednostně) a 1.2; výměna klíče jen ECDHE (X25519, P-256,
  P-384) s AEAD; SNI. Vypnuto: server, DTLS, obnova relace, renegociace, CBC, PSK.
- **Certifikát serveru se ověřuje vždy** – jméno, platnost a řetěz. **Ověření nejde vypnout**;
  žádná volba „neověřovat“ neexistuje.
- **Kdo řetěz posoudí** (zadání A3: firemní CA pro inspekci TLS jsou jen v úložišti systému):

  | Systém | Jak |
  |---|---|
  | Windows | `CertGetCertificateChain` + `CertVerifyCertificateChainPolicy` (politika SSL, jméno serveru). Odvolání jen z mezipaměti systému (žádný dotaz na síť při každém spojení); neznámý stav odvolání není chyba, známé odvolání ano |
  | macOS | `SecTrustEvaluateWithError` s politikou `SecPolicyCreateSSL` pro jméno serveru |
  | Linux a ostatní | svazek CA systému: `SSL_CERT_FILE` / `SSL_CERT_DIR`, jinak první existující z běžných cest distribucí (`/etc/ssl/certs/ca-certificates.crt`, `/etc/pki/tls/certs/ca-bundle.crt` …), jinak složka `/etc/ssl/certs`; řetěz ověří mbedTLS |

  Na Windows a macOS mbedTLS žádné kořeny nemá: jméno a platnost zkontroluje sám a řetěz, který
  server poslal, předá systému. Volání systému běží mimo zámek komponenty (smí sahat na síť –
  doplnění kořenů).
- **`TlsTrust::testRoot(certifikát)` – jen pro testy:** důvěřovat právě jednomu zadanému kořeni
  (PEM nebo DER) a ničemu jinému, ani úložišti systému. Jméno a platnost se ověřují dál.
- `protocolVersion()` a `cipherSuite()` dávají text pro log; `failure()` říká, zda selhal proud
  pod TLS, protokol, nebo certifikát.

## Doplňky: HMAC-SHA1/512, SHA-256 po částech, BLAKE2b, Argon2id

Funkce přidané pro aplikace nad protokolem (TOTP, šifrovaná záloha, zámek aplikace, otisk
přílohy). Stávající funkce se nezměnily. Z Pythonu jsou tytéž funkce v modulu
`ithaca.ap.primitives` ([ap_python](ap_python.md#12-primitiva-pod-protokolem-ithacaapprimitives)), z C v
[ap_c](ap_c.md#primitiva).

| Funkce | Hlavička | Cizí kód pod ní |
|---|---|---|
| `hmacSha1`, `hmacSha512` | `ithaca/crypto/hash.h` | Mbed TLS (PSA `PSA_ALG_HMAC`; SHA-1 zapnuté jen kvůli této funkci) |
| `Sha256Stream` | `ithaca/crypto/hash.h` | Mbed TLS (PSA `psa_hash_setup/update/finish`) |
| `blake2b`, `blake2bKeyed` | `ithaca/crypto/blake2b.h` | referenční BLAKE2b z kódu Argon2 (`3rd-party/argon2`) |
| `argon2id`, `argon2idWithSecret`, `Argon2Params` | `ithaca/crypto/argon2.h` | referenční Argon2 (`3rd-party/argon2`), přeložený bez vláken |

Vlastní kryptografický kód v komponentě nevznikl: Mbed TLS 3.6 nemá Argon2 ani BLAKE2b, proto se
převzala referenční implementace autorů Argon2 (RFC 9106, licence CC0 / Apache-2.0), jejíž součástí je
i BLAKE2b. Obálky jen kontrolují meze a volají cizí kód; zdůvodnění je v
[third_party.md](third_party.md#argon2).

### `hmacSha1`, `hmacSha512`

```cpp
Result<Sha1Digest>   hmacSha1(ByteView key, ByteView data);     // 20 B
Result<Sha512Digest> hmacSha512(ByteView key, ByteView data);   // 64 B
```

- **Účel:** HMAC podle RFC 2104. `hmacSha1` jen tam, kde ho protokol předepisuje (TOTP podle
  RFC 6238 má výchozí algoritmus SHA1); pro nový návrh `hmacSha256` nebo `hmacSha512`.
- **Parametry:** `key` smí být prázdný i delší než blok (dlouhý klíč se nejdřív zahashuje, jak
  říká RFC); `data` libovolná.
- **Chyby:** `InvalidArgument` – klíč delší než 8191 B; `Internal` – selhání Mbed TLS.
- **Vlákna:** libovolné mimo RT; volání jde pod zámkem komponenty.
- **Bezpečnost:** klíč (např. seed TOTP) držte v `SecretBytes` a předávejte `seed.view()`;
  funkce si ho nikam neukládá. Výsledek porovnávejte jen `constantTimeEqual`.

```cpp
const crypto::SecretBytes seed = …;                      // tajný klíč
const std::array<uint8_t, 8> counter = {0, 0, 0, 0, 0, 0, 0, 1};
Result<crypto::Sha1Digest> mac = crypto::hmacSha1(seed.view(), counter);
if (!mac.ok()) return mac.error();
```

```python
from ithaca.ap import primitives
mac = primitives.hmac_sha1(seed, (1).to_bytes(8, "big"))        # bytes, 20 B
mac512 = primitives.hmac_sha512(key, b"message")                # bytes, 64 B
```

### `Sha256Stream` – SHA-256 po částech

```cpp
class Sha256Stream {
    Status               update(ByteView data);   // libovolněkrát, smí být prázdné
    Result<Sha256Digest> finish();                // jednou; pak je proud ukončený
    void                 reset() noexcept;        // začít znovu od nuly
};
```

- **Účel:** otisk dat, která přicházejí po blocích (soubor, příloha), bez načtení celého obsahu.
  Výsledek je stejný jako `sha256()` nad spojenými částmi.
- **Stavy:** nový objekt → `update()` … → `finish()`. Po `finish()` (i neúspěšném) vrátí další
  `update()` i `finish()` chybu `InvalidArgument`, dokud nezavoláte `reset()`. Objekt, ze kterého
  se přesouvalo (`std::move`), se chová jako ukončený.
- **Chyby:** `InvalidArgument` (volání po `finish`), `Internal` (Mbed TLS; po chybě v `update`
  je proud ukončený, aby nevznikl otisk jen části dat).
- **Vlákna:** jeden objekt patří jednomu vláknu; různé objekty smějí běžet souběžně. Zámek
  komponenty se bere jen na dobu jednoho volání, ne po celou dobu života objektu.
- Objekt se nedá kopírovat, jen přesouvat.

```cpp
crypto::Sha256Stream stream;
for (const std::vector<uint8_t>& chunk : chunks) {
    if (Status status = stream.update(chunk); !status.ok()) return status;
}
Result<crypto::Sha256Digest> digest = stream.finish();
```

```python
with primitives.Sha256Stream() as stream:      # close() uvolní objekt knihovny
    for chunk in chunks:
        stream.update(chunk)
    digest = stream.finish()                   # bytes, 32 B
```

### `blake2b`, `blake2bKeyed`

```cpp
Result<std::vector<uint8_t>> blake2b(ByteView data, size_t output_size = 64);
Result<std::vector<uint8_t>> blake2bKeyed(ByteView key, ByteView data, size_t output_size = 64);
```

- **Účel:** BLAKE2b podle RFC 7693 – hash s volitelnou délkou výstupu, s klíčem jako MAC.
- **Parametry:** `output_size` 1–64 B; `key` 0–64 B (prázdný klíč = totéž jako `blake2b`).
  Délka výstupu je součástí parametrů: 32 B výstup **není** prvních 32 B ze 64 B výstupu.
- **Chyby:** `InvalidArgument` (délka výstupu nebo klíče mimo meze), `Internal`.
- **Vlákna:** libovolné mimo RT; neběží pod zámkem komponenty.

```cpp
Result<std::vector<uint8_t>> digest = crypto::blake2b(data, 32);
Result<std::vector<uint8_t>> mac = crypto::blake2bKeyed(key.view(), data, 32);
```

```python
digest = primitives.blake2b(data, 32)
mac = primitives.blake2b(data, 32, key=key)
```

### `argon2id`, `argon2idWithSecret`

```cpp
struct Argon2Params { uint32_t memory_kib = 65536; uint32_t iterations = 3; uint32_t parallelism = 4; };
Result<SecretBytes> argon2id(const SecretBytes& password, ByteView salt, const Argon2Params& params,
                             size_t output_size);
Result<SecretBytes> argon2idWithSecret(const SecretBytes& password, ByteView salt, const SecretBytes& secret,
                                       ByteView associated_data, const Argon2Params& params, size_t output_size);
```

- **Účel:** odvození klíče z hesla nebo PINu podle RFC 9106 (Argon2id, verze 0x13), např. klíč
  šifrované zálohy nebo ověřovač zámku aplikace.
- **Parametry:**
  - `password` – heslo v `SecretBytes` (smí být prázdné); funkce ho nemění ani nekopíruje.
  - `salt` – náhodná sůl, nejméně 8 B (doporučeno 16 B, `crypto::randomBytes(16)`); není tajná,
    ukládá se vedle výsledku.
  - `params.memory_kib` – paměť v KiB, nejméně `8 * parallelism`, nejvýš 4 GiB;
    `params.iterations` 1–1024; `params.parallelism` 1–255. Hodnoty volí aplikace (RFC 9106,
    kap. 4: např. 65536 / 3 / 4, nebo pro slabší zařízení 19456 / 2 / 1).
  - `output_size` – délka klíče 4–1024 B.
  - `secret` a `associated_data` (jen `argon2idWithSecret`) – tajný „pepř“ (např. klíč z čipu)
    a veřejná přidružená data; prázdné hodnoty dají totéž co `argon2id`.
- **Výsledek:** klíč v `SecretBytes` (vynuluje se při zániku).
- **Chyby:** `InvalidArgument` – parametry mimo meze, krátká sůl, délka výstupu (kontroluje se
  **před** alokací, takže parametry z poškozeného souboru nezaberou paměť); `Internal` – nedostatek
  paměti pro `memory_kib` nebo selhání cizího kódu.
- **Vlákna:** náročné na CPU i paměť (64 MiB = desítky až stovky ms) – **nikdy z GUI ani
  audio vlákna**. Neběží pod zámkem komponenty, ostatní funkce `crypto` mezitím neblokuje.
  Dráhy (`parallelism`) se počítají po sobě na vlákně volajícího – výsledek je stejný jako
  s vlákny, komponenta vlákna nezakládá.
- **Bezpečnost:** pracovní paměť i mezivýsledky cizí kód po výpočtu vynuluje. Výsledek porovnávejte
  jen `constantTimeEqual`.

```cpp
const crypto::SecretBytes pin(crypto::ByteView(pin_bytes));   // pak crypto::secureZero na pin_bytes
std::array<uint8_t, 16> salt{};
if (Status status = crypto::randomBytes(salt); !status.ok()) return status;
const crypto::Argon2Params params{19456, 2, 1};               // memory_kib, iterations, parallelism
Result<crypto::SecretBytes> key = crypto::argon2id(pin, salt, params, 32);
if (!key.ok()) return key.error();
```

```python
key = primitives.argon2id(pin, salt, memory_kib=19456, iterations=2, parallelism=1, output_size=32)
```

## Chyby

Všechny funkce hlásí chybu hodnotou (`Result<T>`, `Status`), žádné výjimky.

| Kód | Kdy |
|---|---|
| `VerificationFailed` | podpis nesouhlasí (`p256Verify`); u `aeadOpen` pozměněný šifrový text, značka, přidružená data, nonce nebo jiný klíč. Žádná data se nevydají. |
| `InvalidArgument` | špatná délka klíče, nonce, podpisu nebo výstupu; soukromý klíč mimo rozsah; veřejný klíč P-256 neleží na křivce nebo nemá nekomprimovaný tvar; veřejný klíč X25519 je bod malého řádu (výsledek by byl samé nuly) |
| `Internal` | selhání mbedTLS (inicializace, entropie systému) – za běžného provozu nenastává; výstup se nesmí použít |
| `Device` | jen port `DeviceKeys`: čip neodpovídá nebo operaci odmítl (softwarová implementace ho nevrací) |

Texty chyb jsou anglicky, jsou určené pro log a **neobsahují tajemství ani klíče**. Komponenta sama
nic neloguje; logují vrstvy nad ní (události z katalogu protokolu).

## Příklad

Stejný kód se překládá a spouští jako test `test_crypto_example` (`tests/crypto/example_crypto.cpp`):
odesílatel zamkne tajemství pro zařízení jednorázovým klíčem P-256, příjemce ho odemkne přes port.

```cpp
#include <ithaca/crypto/aead.h>
#include <ithaca/crypto/device_keys.h>
#include <ithaca/crypto/hash.h>
#include <ithaca/crypto/p256.h>
#include <ithaca/crypto/random.h>

using namespace ithaca;

struct Wrapped {
    crypto::P256PublicKey ephemeral_key{};
    std::array<uint8_t, crypto::kAeadNonceSize> nonce{};
    std::vector<uint8_t> ciphertext_and_tag;
};

Result<Wrapped> wrapFor(const crypto::P256PublicKey& recipient_key, crypto::ByteView secret) {
    auto ephemeral = crypto::p256GenerateKeyPair();
    if (!ephemeral.ok()) return ephemeral.error();
    auto shared = crypto::p256SharedSecret(ephemeral.value().private_key.view(), recipient_key);
    if (!shared.ok()) return shared.error();
    // Vystup ECDH neni klic: vzdy pres HKDF s popisem ucelu.
    auto key = crypto::hkdfSha256({}, shared.value().view(), bytesOf("example-wrap/1"), crypto::kAeadKeySize);
    if (!key.ok()) return key.error();

    Wrapped wrapped;
    wrapped.ephemeral_key = ephemeral.value().public_key;
    Status random = crypto::randomBytes(wrapped.nonce);
    if (!random.ok()) return random;
    auto sealed = crypto::aeadSeal(crypto::AeadAlgorithm::Aes256Gcm, key.value().view(), wrapped.nonce,
                                   wrapped.ephemeral_key, secret);
    if (!sealed.ok()) return sealed.error();
    wrapped.ciphertext_and_tag = sealed.take();
    return wrapped;
}

// Prijemce odemkne pres port DeviceKeys - soukromy klic z "cipu" nevyjde.
Result<crypto::SecretBytes> unwrap(crypto::DeviceKeys& device, const Wrapped& wrapped) {
    auto shared = device.agree(wrapped.ephemeral_key);
    if (!shared.ok()) return shared.error();
    auto key = crypto::hkdfSha256({}, shared.value().view(), bytesOf("example-wrap/1"), crypto::kAeadKeySize);
    if (!key.ok()) return key.error();
    return crypto::aeadOpen(crypto::AeadAlgorithm::Aes256Gcm, key.value().view(), wrapped.nonce,
                            wrapped.ephemeral_key, wrapped.ciphertext_and_tag);
}
```

(Příklad jen ukazuje použití API; přesnou konstrukci obalení tajemství protokolu ap – `info`,
přidružená data – určuje vrstva L2 a `docs/protocols/`.)

## Testy

`tests/crypto/` (`ctest -R crypto`), bez sítě a bez disku:

| Test | Co ověřuje |
|---|---|
| `test_crypto_hash` | SHA-256 (FIPS 180-4), HMAC (RFC 4231, případy 1–4, 6, 7), HKDF (RFC 5869, případy 1–3), neplatné délky |
| `test_crypto_aead` | ChaCha20-Poly1305 (RFC 8439, kap. 2.8.2), AES-256-GCM (vektory specifikace GCM 13, 14, 16); pozměněný každý bajt výstupu, AAD, nonce, klíč; krátké vstupy |
| `test_crypto_x25519` | RFC 7748 (kap. 5.2 a 6.1), body malého řádu, krátké klíče |
| `test_crypto_p256` | deterministický ECDSA (RFC 6979, A.2.5), dva podpisy téže zprávy bajtově shodné, pozměněný podpis a zpráva, ECDH (RFC 5903, kap. 8.1), neplatné body a skaláry |
| `test_crypto_device_keys` | port nad `SoftwareDeviceKeys`: podpis, dohoda, klíče ze semena (zlatý vektor), serializace |
| `test_crypto_secret_bytes` | `SecretBytes` (vznik, kopie, přesun), `secureZero`, `constantTimeEqual`, náhoda. Že destruktor paměť vynuluje, se testem ověřit nedá (čtení uvolněné paměti je nedefinované chování) – drží to kód: jediná cesta zániku vede přes `secureZero`. |
| `test_crypto_hmac` | HMAC-SHA1 (RFC 2202, všech 7 případů), HMAC-SHA512 (RFC 4231, všech 7 případů, případ 5 zkrácený), prázdný klíč, příliš dlouhý klíč |
| `test_crypto_sha256_stream` | vektory FIPS 180-4 po různě velkých částech, 1 MiB proti `sha256`, `finish` dvakrát, `reset`, přesun |
| `test_crypto_blake2b` | RFC 7693 příloha A („abc“), autotest přílohy E (délky výstupu 20/32/48/64 B, vstupy 0–1024 B, bez klíče i s klíčem, souhrnný hash), meze |
| `test_crypto_argon2` | RFC 9106 kap. 5.3 (Argon2id se secret a AAD), `argon2id` = `argon2idWithSecret` s prázdnými vstupy, meze parametrů |
| `test_crypto_example` | příklad z této stránky |

Klient TLS se zkouší se skutečným serverem na `127.0.0.1` v testech transportu
(`test_ap_network_websocket_link`, [ap_transport](ap_transport.md#testy)): TLS 1.3 i 1.2,
jiné jméno, prošlý certifikát, cizí autorita, kořen v PEM i DER, vadný kořen a to, že úložiště
systému testovací autoritu nezná. **Kladné ověření úložištěm systému** (skutečný veřejný
certifikát) v testech být nemůže – nesmějí na internet; ověřuje ho zkouška živého relay
`ap-probe` ([ap_connection](ap_connection.md#zkouška-živého-relay-ap-probe)).
Větve pro macOS a Linux jsou zatím ověřené jen čtením kódu.

## Hooky

Komponenta nemá vazbu na hook vrstvu ani na GUI.

## Co zatím chybí

Řádek `crypto` v zadání (A2) jmenuje i AES-KW/SIV, scrypt a skutečný čip (TPM / CNG, Secure
Enclave). Ty přijdou s vrstvami, které je potřebují; rozhraní výše se kvůli nim nemění.
