# `ithaca::crypto` – kryptografie a identita zařízení (komponenta `crypto`)

Cíl CMake `ithaca::crypto` (statická knihovna). Staví se jen s volbou `ITHACA_LIB_WITH_AP=ON`
(výchozí `OFF`). Je to vrstva L0 protokolu ap ([ap/design.md](../ap/design.md), kap. A2).

## Účel

Tenká obálka nad cizí knihovnou mbedTLS 3.6 (rozhraní PSA Crypto). Dává vrstvám protokolu právě ty
stavební kameny, které potřebují, a nic víc:

- SHA-256 (i po částech), HMAC-SHA256/SHA1/SHA512, HKDF-SHA256, BLAKE2b, Argon2id,
  PBKDF2-HMAC-SHA256/SHA-512 ([doplňky](#doplňky-hmac-sha1512-sha-256-po-částech-blake2b-argon2id-pbkdf2)),
- ověřené šifrování (AEAD) ChaCha20-Poly1305 a AES-256-GCM včetně sans-I/O stránkového a chunkovaného
  kodeku (`aead_pages.h`),
- X25519 (jednorázové klíče handshaku),
- křivku P-256: deterministický podpis ECDSA-SHA256 se surovým výstupem `r‖s`, ověření, ECDH,
  validaci veřejného klíče,
- bezpečnou náhodu, porovnání v konstantním čase, tajné bajty, které se při zániku vynulují,
- **port identity zařízení `DeviceKeys`** („čip“), jeho softwarovou implementaci pro testy a C11
  callback adaptér `makeCallbackDeviceKeys` (`c_device_keys.h`),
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
| `ithaca/crypto/argon2.h` | `Argon2Params`, `argon2id`, `argon2idWithSecret` (RFC 9106), `validateArgon2Params` |
| `ithaca/crypto/pbkdf2.h` | `pbkdf2HmacSha256`, `pbkdf2HmacSha512` (RFC 8018 / RFC 6070, bez globálního PSA zámku) |
| `ithaca/crypto/aead.h` | `AeadAlgorithm`, `aeadSeal`, `aeadOpen` |
| `ithaca/crypto/aead_pages.h` | sans-I/O stránkové a chunkované AEAD: `deriveAeadSubkey`, `sealAeadPage`, `openAeadPageInto`, `deriveChunkNonce`, `sealAeadChunk`, `openAeadChunk`, `sealAeadChunkWithNonce`, `openAeadChunkWithNonce` |
| `ithaca/crypto/x25519.h` | `X25519KeyPair`, `x25519GenerateKeyPair`, `x25519KeyPairFromPrivateKey`, `x25519SharedSecret` |
| `ithaca/crypto/p256.h` | `P256KeyPair`, `p256GenerateKeyPair`, `p256KeyPairFromPrivateKey`, `p256ParsePublicKey`, `p256Sign`, `p256Verify`, `p256SharedSecret` |
| `ithaca/crypto/device_keys.h` | port `DeviceKeys` |
| `ithaca/crypto/c_device_keys.h` | C11 struktura `ap_device_keys_callbacks` (sdílená s `ap_c.h`) a C++ `makeCallbackDeviceKeys` přímo ve statickém `ithaca::crypto` |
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

Ta implementace je dnes [`crypto_platform`](crypto_platform.md) (`PlatformDeviceKeys`: macOS
Secure Enclave / klíčenka, Windows TPM / CNG, Linux Secret Service `"linux_keyring"` i souborová záloha `"linux_file"`).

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
  | Android | CA systému ze složky: `SSL_CERT_FILE` / `SSL_CERT_DIR` (když je nastavená aspoň jedna, složky systému se nečtou), jinak `/apex/com.android.conscrypt/cacerts` (existuje na Androidu 14+), a když z ní nejde načíst žádný certifikát (Android 13 a starší), `/system/etc/security/cacerts`; řetěz ověří mbedTLS. Když certifikát nedá žádná složka, `TlsClient::create` vrátí `NotFound`. Podrobnosti pod tabulkou |

  **Android:** složky se neslučují. Jakmile z první složky přijde aspoň jeden certifikát, druhá se
  nečte. Na Androidu 14+ tedy platí jen složka modulu Conscrypt (Conscrypt je knihovna TLS
  systému; její složka CA se aktualizuje mimo systém), stejně jako ve třídě
  `TrustedCertificateStore` v Conscrypt. Kdyby se přidala i stará složka systému, vrátily by se do
  důvěry CA, které aktualizace odebrala. Na rozdíl od Conscrypt knihovna nekontroluje úroveň API:
  složka APEX platí, kdykoli z ní jde číst. Soubor ve složce (`<hash>.0`) je PEM (certifikát
  v Base64 mezi řádky `-----BEGIN CERTIFICATE-----` a `-----END CERTIFICATE-----`) s textovým
  výpisem certifikátu; mbedTLS text mimo blok PEM přeskočí. Certifikát, který mbedTLS neumí
  přečíst (např. klíč P-521), se tiše přeskočí. Načtené CA se pamatují do konce procesu
  (aktualizace modulu Conscrypt procesy restartuje).

  CA, kterou uživatel v Nastavení **vypnul**, se vynechá stejně jako v Conscrypt: certifikát ze
  složky systému se nepřidá, když ve složce `/data/misc/user/<uživatel>/cacerts-removed`
  (uživatel Androidu = uid / 100000) leží soubor `<hash>.<i>` se stejným certifikátem (porovnávají
  se bajty, samotná shoda jména nestačí). Aplikace tu složku smí číst (ověřeno na Androidu 15:
  skupina `everybody`, SELinux `untrusted_app`). Nečitelná nebo chybějící složka znamená, že
  vypnuté nic není. Protože se CA pamatují do konce procesu, vypnutí CA za běhu aplikace platí až
  po jejím restartu (Java seznam kontroluje při každém hledání CA).

  Známé odchylky od Javy (`javax.net.ssl` na Androidu):
  - Vypnutí CA v Nastavení se projeví až po restartu aplikace (viz výše).
  - CA, které uživatel nebo správa zařízení **přidali**, knihovna nepřijímá. To odpovídá výchozímu
    chování aplikací od Androidu 7; aplikace, která je v Javě povolí, je tu povolit nemůže.
  - Pravidla `network_security_config` aplikace (vlastní piny, výjimky pro ladění) ani kontrola
    Certificate Transparency se na tuto knihovnu nevztahují.

  Na Windows a macOS mbedTLS žádné kořeny nemá: jméno a platnost zkontroluje sám a řetěz, který
  server poslal, předá systému. Volání systému běží mimo zámek komponenty (smí sahat na síť –
  doplnění kořenů).
- **`TlsTrust::testRoot(certifikát)` – jen pro testy:** důvěřovat právě jednomu zadanému kořeni
  (PEM nebo DER) a ničemu jinému, ani úložišti systému. Jméno a platnost se ověřují dál.
- `protocolVersion()` a `cipherSuite()` dávají text pro log; `failure()` říká, zda selhal proud
  pod TLS, protokol, nebo certifikát.

## Doplňky: HMAC-SHA1/512, SHA-256 po částech, BLAKE2b, Argon2id, PBKDF2

Funkce přidané pro aplikace nad protokolem (TOTP, šifrovaná záloha, zámek aplikace, otisk
přílohy). Stávající funkce se nezměnily. Z Pythonu jsou tytéž funkce v modulu
`ithaca.crypto` a `ithaca.ap.primitives` ([ap_python](ap_python.md#9-přehled-primitiv-ithacacrypto-a-ithacaapprimitives)), z C v
[ap_c](ap_c.md#primitiva).

**Sestavení:** C++ linkuje cíl CMake `ithaca::crypto` (`target_link_libraries(app PRIVATE ithaca::crypto)`,
hlavičky `#include <ithaca/crypto/...>`); C a Python používají sdílenou knihovnu `ap` (cíl `ithaca::ap_shared`,
volba `ITHACA_LIB_WITH_AP=ON`) – Python ji najde podle [ap_python, kap. 1](ap_python.md#1-instalace-a-nalezení-sdílené-knihovny).

| Funkce | Hlavička | Cizí kód pod ní |
|---|---|---|
| `hmacSha1`, `hmacSha512` | `ithaca/crypto/hash.h` | Mbed TLS (PSA `PSA_ALG_HMAC`; SHA-1 zapnuté jen kvůli této funkci) |
| `Sha256Stream` | `ithaca/crypto/hash.h` | Mbed TLS (PSA `psa_hash_setup/update/finish`) |
| `blake2b`, `blake2bKeyed` | `ithaca/crypto/blake2b.h` | referenční BLAKE2b z kódu Argon2 (`3rd-party/argon2`) |
| `argon2id`, `argon2idWithSecret`, `Argon2Params` | `ithaca/crypto/argon2.h` | referenční Argon2 (`3rd-party/argon2`), přeložený bez vláken |
| `pbkdf2HmacSha256`, `pbkdf2HmacSha512` | `ithaca/crypto/pbkdf2.h` | Mbed TLS (`MBEDTLS_PKCS5_C`, `mbedtls_pkcs5_pbkdf2_hmac_ext` – **bez globálního PSA zámku**) |

Vlastní kryptografický kód v komponentě nevznikl: Mbed TLS 3.6 nemá Argon2 ani BLAKE2b, proto se
převzala referenční implementace autorů Argon2 (RFC 9106, licence CC0 / Apache-2.0), jejíž součástí je
i BLAKE2b. Obálky jen kontrolují meze a volají cizí kód; zdůvodnění je v
[third_party.md](third_party.md#argon2).

### Společné pro všechna primitiva: výsledek, chyby, bajty, tajemství

Platí pro funkce v tomto oddílu i pro [kódování textu](core.md#kódování-textu-base32-crockford-base32-base45),
[soukromý soubor](io.md#soukromý-soubor-čtení-a-skartace) a [zapečetění](ap_secure.md#zapečetění-pro-zařízení-sealtodevice-openfromdevice).

**Výsledek (C++, `ithaca/core/result.h`, jmenný prostor `ithaca`).** Funkce nevyhazují výjimky; chybu
vracejí hodnotou. `Status` (= `Error`) má `ok()`, `code` (`ErrorCode`) a `message`; úspěch je `okStatus()`.
`Result<T>` má `ok()`, `value()` (jen když `ok()`; vrací referenci na hodnotu uvnitř `Result`), `error()` (vrací `Error`) a `take()` (přesune hodnotu
ven). `Error` se dá vrátit přímo z funkce, která vrací jiný `Result<U>` nebo `Status`; úspěšnou hodnotu
vrátíte také přímo (`return value;` – `Result<T>` se z `T` vytvoří sám, i z typu, který jde jen
přesouvat, jako `SecretBytes`). Vlastní chybu vytvoří `makeError(ErrorCode::Io, "text")` (vrací `Error`). Text pro log dá
`errorText(error)` (`std::string`). Log píše makro `LOG_WARN(kanál, formát_printf, …)` z
`ithaca/log/log.h` (dále `LOG_DEBUG`, `LOG_INFO`, `LOG_ERROR`); makra píší do `log::Logger::instance()`
a fungují bez inicializace, výstup (soubor, konzole) nastavuje aplikace podle [log](log.md).

<!-- doc-check
std::vector<uint8_t> data;
-->
```cpp
#include <ithaca/core/result.h>
#include <ithaca/crypto/hash.h>
#include <ithaca/log/log.h>
using namespace ithaca;

Result<crypto::Sha256Digest> digest = crypto::sha256(data);
if (!digest.ok()) {
    if (digest.error().code == ErrorCode::InvalidArgument) { /* … */ }
    LOG_WARN("app", "sha256: %s", errorText(digest.error()).c_str());
    return digest.error();                 // předá chybu dál (do Result<U> i Status)
}
const crypto::Sha256Digest& bytes = digest.value();
```

**Bajty a tajemství (`ithaca/crypto/secret_bytes.h`, jmenný prostor `ithaca::crypto`).**

- `crypto::ByteView` = `std::span<const uint8_t>` (jen v `ithaca::crypto`, ne `ithaca::ByteView`); vznikne implicitně z `std::vector<uint8_t>`, `std::array<uint8_t, N>`
  i `SecretBytes::view()`. Z textu: `ByteView(reinterpret_cast<const uint8_t*>(s.data()), s.size())`.
- `SecretBytes()` – prázdný; `SecretBytes(size_t size)` – nulami vyplněný buffer; `SecretBytes(ByteView data)`
  – kopie dat (původní paměť si volající vynuluje sám); `view()` → `ByteView`, `mutableView()` →
  `std::span<uint8_t>`, `size()`. Nedá se kopírovat, jen přesouvat (konstruktor i přiřazení);
  **při zániku i přesunu se paměť vynuluje**.
- `void secureZero(void* data, size_t size)` – vynuluje paměť tak, aby to překladač nevypustil.
- `constantTimeEqual(ByteView left, ByteView right)` → `bool` – porovnání MAC a klíčů (ne `==`, ne `memcmp`).
  V Pythonu `hmac.compare_digest(a, b)`.
- `Status randomBytes(std::span<uint8_t> output)` (`ithaca/crypto/random.h`) – vyplní buffer náhodou systému.

**Vlákna.** „RT“ = real-time (audio) vlákno, kde se nesmí alokovat ani blokovat; funkce, které nejsou
označené `RT-SAFE`, z něj nevolejte (žádná z primitiv kromě `crockfordSymbol`, `crockfordValue`,
`…DecodedMaxSize`, `secureZero` a `constantTimeEqual` RT-SAFE není). Jinak smí každou funkci volat
libovolné vlákno; **výjimky jsou uvedené u funkce** – Argon2id, čtení a skartace souboru blokují,
proto ne z vlákna GUI; jeden objekt `Sha256Stream` nesmí používat víc vláken najednou.

**Chyby ve třech jazycích.** Stejný kód má stejné číslo v C++, C i Pythonu:

| C++ `ErrorCode` | C (`ap_c.h`) | Python (`from ithaca import ap`) |
|---|---|---|
| `InvalidArgument` | `AP_INVALID_ARGUMENT` (1) | `ap.InvalidArgumentError` |
| `NotFound` | `AP_NOT_FOUND` (2) | `ap.NotFoundError`, `error.name == "NotFound"`, `error.code == 2` |
| `Io` | `AP_IO` (3) | `ap.ApError`, `error.name == "Io"`, `error.code == 3` |
| `Format` | `AP_FORMAT` (4) | `ap.FormatError` |
| `Unsupported` | `AP_UNSUPPORTED` (5) | `ap.UnsupportedError`, `error.name == "Unsupported"` |
| `Busy` | `AP_BUSY` (6) | `ap.ApError`, `error.name == "Busy"` (jen zámek `io::FileLock`) |
| `Device` | `AP_DEVICE` (9) | `ap.ApError`, `error.name == "Device"` |
| `Internal` | `AP_INTERNAL` (10) | `ap.InternalError` |
| `VerificationFailed` | `AP_VERIFICATION_FAILED` (11) | `ap.VerificationFailedError` |

Všechny výjimky Pythonu jsou podtřídy `ap.ApError` (mají `.code`, `.name`, `.message`), takže
`except ap.ApError` chytí všechny. Text chyby nikdy neobsahuje tajemství ani dekódovaná data a jeho
znění není stabilní rozhraní – program rozhoduje podle kódu, text je pro člověka a log. Vlastní chybu
aplikace v Pythonu hlaste vlastní výjimkou (např. `ValueError`), ne konstrukcí `ap.*Error`.

**C.** Hlavička `#include <ithaca/ap/ap_c.h>`. Funkce vracejí `int32_t` (`AP_OK` = 0 nebo kód z tabulky);
výjimky: `ap_seal_to_device_overhead_bytes()` vrací `size_t`, `ap_*_free` nevrací nic. Bajty jdou jako
`const uint8_t*` + `size_t`, text k dekódování jako `const char*` + `size_t`, cesta jako `const char*`
ukončený nulou (UTF-8). Vstupní ukazatel smí být `NULL`, když je délka 0. Výstupy jdou do `ap_buffer*`
(`{data, size}`), který vyplní knihovna a uvolní `ap_buffer_free` (paměť před uvolněním vynuluje); při
chybě zůstane `{NULL, 0}`, takže `ap_buffer_free` je bezpečné volat vždy (typ:
`typedef struct ap_buffer { uint8_t* data; size_t size; } ap_buffer;`, `ap_c.h` vkládá `<stdint.h>`
i `<stddef.h>`). `int32_t ap_last_error(ap_buffer* out_text)` vyplní text poslední chyby **tohoto
vlákna** (UTF-8, **bez** koncové nuly – tiskněte `%.*s`; po úspěšném volání kterékoli funkce knihovny je prázdný), kterou nastavila knihovna (vlastní chyby volajícího, např.
`fopen`, do něj nejdou). Tajné vstupy ve vlastní paměti (heslo, seed) si volající v C po použití
vynuluje sám: macOS `memset_s` (`#define __STDC_WANT_LIB_EXT1__ 1` před `<string.h>`), Linux/glibc
a BSD `explicit_bzero` (`<string.h>`), Windows `SecureZeroMemory` (`<windows.h>`); obyčejný `memset`
překladač smí vypustit. Knihovna vstupy jen čte (`const`) a nikdy je nenuluje. Příklady v C v této
dokumentaci tisknou chybu touto pomocnou funkcí volajícího:

<!-- doc-check
#include <ithaca/ap/ap_c.h>
-->
```c
/* pomocná funkce volajícího (není v knihovně); ap_last_error vrací AP_OK, i když chyba nebyla */
static void print_ap_error(const char* what) {
    ap_buffer text = {0};
    ap_last_error(&text);
    fprintf(stderr, "%s: %.*s\n", what, (int)text.size, (const char*)text.data);
    ap_buffer_free(&text);
}
```

**Python.** Data (klíč, zpráva, heslo…) se předávají jako `bytes`/`bytearray`/`memoryview`, text k
dekódování a cesty jako `str` (cesty i `pathlib.Path`); text hesla převeďte na bajty sami
(`heslo.encode("utf-8")`). Diagnostika knihovny (např. kanál `io.private_file`) jde do loggeru procesu
knihovny – výchozí výstup je konzole (stderr pro varování).

### `hmacSha1`, `hmacSha512`

<!-- doc-check: skip: výpis podpisů -->
```cpp
Result<Sha1Digest>   hmacSha1(ByteView key, ByteView data);     // 20 B
Result<Sha512Digest> hmacSha512(ByteView key, ByteView data);   // 64 B
```

- **Účel:** HMAC podle RFC 2104. `hmacSha1` jen tam, kde ho protokol předepisuje (TOTP podle
  RFC 6238 má výchozí algoritmus SHA1); pro nový návrh použijte `hmacSha256` nebo `hmacSha512`
  (v C `ap_hmac_sha1` / `ap_hmac_sha256` / `ap_hmac_sha512`, v Pythonu `hmac_sha1` / `hmac_sha256` /
  `hmac_sha512`).
- **Parametry:** `key` smí být prázdný i delší než blok (dlouhý klíč se nejdřív zahashuje, jak
  říká RFC); `data` libovolná.
- **Chyby:** `InvalidArgument` – klíč delší než 8191 B (strop PSA Crypto pro import klíče:
  `PSA_MAX_KEY_BITS` = 65 528 bitů = 8191 B; v praxi mají klíče HMAC 16–64 B); `Internal` – selhání Mbed TLS.
- **Kontrolní vektor (RFC 4226, příloha D):** seed = ASCII `12345678901234567890`, čítač 0 → kód
  `755224`, čítač 1 → `287082`. Kód se zobrazuje doplněný nulami na 6 číslic (`f"{code:06d}"`, `%06u`).
  Týž seed v Base32: `GEZDGNBVGY3TQOJQGEZDGNBVGY3TQOJQ`.
- **Typy:** `Sha1Digest` = `std::array<uint8_t, 20>`, `Sha512Digest` = `std::array<uint8_t, 64>`.
  Příklad níže používá z [core.md](core.md#kódování-textu-base32-crockford-base32-base45)
  `constexpr size_t core::base32DecodedMaxSize(size_t text_size)` a
  `Result<size_t> core::base32DecodeInto(std::string_view text, core::Base32Padding padding, std::span<uint8_t> output)`
  z `ithaca/core/base32.h` – vrací počet zapsaných bajtů, neplatný seed = `Format`
  (`Base32Padding::Required` / `None`; seed z `otpauth://` URI bývá bez výplně → `None`).
- **Surové vektory:** `hmacSha1(0x0b × 20, "Hi There")` = `b617318655057264e28bc0b6fb378c8ef146be00`
  (RFC 2202, případ 1); `hmacSha512("Jefe", "what do ya want for nothing?")` začíná
  `164b7a7bfcf819e2e395fbe73b56e0a3` (RFC 4231, případ 2). Limit 8191 B platí pro **vstupní** klíč
  (PSA ho importuje celý dřív, než ho HMAC zkrátí hashem).
- **Python:** klíč nad 8191 B → `ap.InvalidArgumentError`; čítač převádějte `counter.to_bytes(8, "big")`
  (0 ≤ counter < 2⁶⁴, jinak `OverflowError` Pythonu).
- **Vlákna:** libovolné mimo RT. Souběžná volání z více vláken jsou bezpečná (komponenta je
  krátce serializuje svým zámkem).
- **Bezpečnost:** klíč (např. seed TOTP) držte v `SecretBytes` a předávejte `seed.view()`;
  funkce si ho nikam neukládá. Výsledek porovnávejte jen `constantTimeEqual`.

Úplný příklad – jeden kód HOTP (RFC 4226) ze seedu TOTP v Base32:

```cpp
#include <ithaca/core/base32.h>
#include <ithaca/core/result.h>
#include <ithaca/crypto/hash.h>
#include <ithaca/crypto/secret_bytes.h>

#include <array>
#include <cstdint>
#include <string_view>

using namespace ithaca;

Result<uint32_t> hotp(std::string_view seed_base32, uint64_t counter) {
    crypto::SecretBytes buffer(core::base32DecodedMaxSize(seed_base32.size()));
    Result<size_t> written = core::base32DecodeInto(seed_base32, core::Base32Padding::None, buffer.mutableView());
    if (!written.ok()) return written.error();                       // Format = neplatný seed
    const crypto::SecretBytes seed(buffer.view().first(written.value()));

    std::array<uint8_t, 8> message{};
    for (int i = 7; i >= 0; --i, counter >>= 8) message[i] = static_cast<uint8_t>(counter);
    Result<crypto::Sha1Digest> mac = crypto::hmacSha1(seed.view(), message);
    if (!mac.ok()) return mac.error();

    const crypto::Sha1Digest& h = mac.value();                       // std::array<uint8_t, 20>
    const size_t offset = h[19] & 0x0f;
    const uint32_t code = (uint32_t(h[offset] & 0x7f) << 24) | (uint32_t(h[offset + 1]) << 16) |
                          (uint32_t(h[offset + 2]) << 8) | uint32_t(h[offset + 3]);
    return code % 1000000;                                           // 6 číslic
}
```

```python
from ithaca import ap
from ithaca.ap import primitives

def hotp(seed_base32: str, counter: int) -> int:
    try:
        seed = primitives.base32_decode(seed_base32, padding=False)
        mac = primitives.hmac_sha1(seed, counter.to_bytes(8, "big"))     # bytes, 20 B
    except ap.FormatError:
        raise ValueError("neplatný seed")
    offset = mac[19] & 0x0F
    return (int.from_bytes(mac[offset:offset + 4], "big") & 0x7FFFFFFF) % 1_000_000

mac512 = primitives.hmac_sha512(b"klic", b"zprava")                     # bytes, 64 B
```

<!-- doc-check
void print_ap_error(const char* what);
-->
```c
#include <ithaca/ap/ap_c.h>
#include <stdio.h>

/* int32_t ap_hmac_sha1(const uint8_t* key, size_t key_size, const uint8_t* data, size_t size, ap_buffer* out_mac); */
const uint8_t seed[20] = "12345678901234567890";
const uint8_t message[8] = {0, 0, 0, 0, 0, 0, 0, 1};
const size_t seed_size = sizeof seed;
ap_buffer mac = {0};
if (ap_hmac_sha1(seed, seed_size, message, 8, &mac) != AP_OK) {
    print_ap_error("hmac");
} else {
    /* mac.data, mac.size == 20 */
    ap_buffer_free(&mac);
}
```

### `Sha256Stream` – SHA-256 po částech

<!-- doc-check: skip: výpis podpisů -->
```cpp
class Sha256Stream {
    Status               update(ByteView data);   // libovolněkrát, smí být prázdné
    Result<Sha256Digest> finish();                // jednou; pak je proud ukončený
    void                 reset() noexcept;        // začít znovu od nuly
};
```

- **Účel:** otisk dat, která přicházejí po blocích (soubor, příloha), bez načtení celého obsahu.
  Výsledek je stejný jako `sha256()` nad spojenými částmi.
- **Stavy:** nový objekt → `update()` … → `finish()`. `finish()` bez jediného `update()` je platné
  a dá SHA-256 prázdných dat. Objekt smí střídavě používat různá vlákna, pokud se střídání
  synchronizuje (nikdy dvě volání současně). Po `finish()` (i neúspěšném) vrátí další
  `update()` i `finish()` chybu `InvalidArgument`, dokud nezavoláte `reset()`. Objekt, ze kterého
  se přesouvalo (`std::move`), se chová jako ukončený.
- **Chyby:** `InvalidArgument` (volání po `finish`), `Internal` (Mbed TLS). Po chybě v `update` je
  proud ukončený (další `update` i `finish` vrátí `InvalidArgument`), aby nevznikl otisk jen části dat;
  `reset()` ho vrátí na začátek – i objekt, ze kterého se přesouvalo. **Platí stejně v C**
  (`ap_sha256_stream_reset`) **i v Pythonu** (`reset()`; chyby jako výjimky). Chyby čtení dat (soubor)
  hlásí volající sám – proud o nich neví; po nich proud zahoďte nebo `reset()`.
- **Vlákna:** jeden objekt smí v jednu chvíli používat jen jedno vlákno; různé objekty smějí
  běžet souběžně.
- **Python:** volání po `finish()` vyhodí `ap.InvalidArgumentError`, selhání knihovny `ap.InternalError`;
  `update()` vrací `None`; data jiného typu než bajty (např. `str`) vyhodí `TypeError`; objekt nejde
  kopírovat (`copy.copy` nedává smysl – vytvořte nový); po `close()` (konec bloku `with`) je objekt uvolněný a každé další volání
  kromě `close()` (smí se volat opakovaně) vyhodí `ValueError`.
- Objekt se nedá kopírovat, jen přesouvat.

<!-- doc-check
std::vector<uint8_t> first_part, second_part;
-->
```cpp
#include <ithaca/core/result.h>
#include <ithaca/crypto/hash.h>
#include <cstdint>
#include <vector>
using namespace ithaca;

// Sha256Digest = std::array<uint8_t, 32>
Result<crypto::Sha256Digest> digestOf(const std::vector<std::vector<uint8_t>>& chunks) {
    crypto::Sha256Stream stream;
    for (const std::vector<uint8_t>& chunk : chunks) {
        if (Status status = stream.update(chunk); !status.ok()) return status;
    }
    return stream.finish();
}

// Znovupoužití téhož objektu:
crypto::Sha256Stream stream;
(void)stream.update(first_part);
Result<crypto::Sha256Digest> first = stream.finish();
stream.reset();                                // bez reset() by další update() vrátil InvalidArgument
(void)stream.update(second_part);
Result<crypto::Sha256Digest> second = stream.finish();
```

```python
from ithaca import ap
from ithaca.ap import primitives

def sha256_of_file(path) -> bytes:
    with primitives.Sha256Stream() as stream, open(path, "rb") as handle:
        for chunk in iter(lambda: handle.read(65536), b""):
            stream.update(chunk)
        digest = stream.finish()               # bytes, 32 B
        stream.reset()                         # uvnitř with jde objekt použít znovu
        return digest
```

<!-- doc-check
void print_ap_error(const char* what);
const uint8_t* part1; size_t part1_size; const uint8_t* part2; size_t part2_size;
-->
```c
#include <ithaca/ap/ap_c.h>
#include <stdio.h>

/* int32_t ap_sha256_stream_create(ap_sha256_stream** out_stream);
   int32_t ap_sha256_stream_update(ap_sha256_stream* stream, const uint8_t* data, size_t size);
   int32_t ap_sha256_stream_finish(ap_sha256_stream* stream, ap_buffer* out_digest);
   int32_t ap_sha256_stream_reset(ap_sha256_stream* stream);
   void    ap_sha256_stream_free(ap_sha256_stream* stream);
   Kódy: AP_INVALID_ARGUMENT (stream nebo výstup NULL, volání po finish), AP_INTERNAL (paměť, Mbed TLS). */
ap_sha256_stream* stream = NULL;
ap_buffer digest = {0};
if (ap_sha256_stream_create(&stream) == AP_OK &&
    ap_sha256_stream_update(stream, part1, part1_size) == AP_OK &&
    ap_sha256_stream_update(stream, part2, part2_size) == AP_OK &&
    ap_sha256_stream_finish(stream, &digest) == AP_OK) {
    /* digest.data, digest.size == 32 */
} else {
    print_ap_error("sha256");
}
ap_buffer_free(&digest);
ap_sha256_stream_free(stream);                 /* NULL je dovolený */
```

### `blake2b`, `blake2bKeyed`

Hlavička `ithaca/crypto/blake2b.h`, jmenný prostor `ithaca::crypto`:

<!-- doc-check: skip: výpis podpisů -->
```cpp
Result<std::vector<uint8_t>> blake2b(ByteView data, size_t output_size = 64);
Result<std::vector<uint8_t>> blake2bKeyed(ByteView key, ByteView data, size_t output_size = 64);
```

- **Účel:** BLAKE2b podle RFC 7693 – hash s volitelnou délkou výstupu, s klíčem jako MAC.
- **Parametry:** `output_size` 1–64 B; `key` 0–64 B (prázdný klíč = totéž jako `blake2b`).
  Délka výstupu je součástí parametrů: 32 B výstup **není** prvních 32 B ze 64 B výstupu.
- **Chyby:** `InvalidArgument` (délka výstupu nebo klíče mimo meze; v C i `NULL` s nenulovou délkou),
  `Internal` (chyba převzatého kódu nebo nedostatek paměti – nemá nastat; zalogovat a nepokračovat).
  Python: data jiného typu než bajty → `TypeError`.
- **Vlákna:** libovolné mimo RT; neběží pod zámkem komponenty.

- **Kontrolní vektor s klíčem:** `blake2bKeyed(klíč, "abc", 32)`, kde klíč = 32 bajtů hodnoty 0x6B (znak `k`; Python `b"k" * 32`) =
  `0a9b1f4f633832a535f3e4539d906998c3814fbcd4cc136e57e8ea742ac36b61` (shodné s `hashlib.blake2b`).
- **Kontrolní vektor:** `blake2b("abc")` (64 B) začíná `ba80a53f981c4d0d6a2797b69f12f6e9`
  (RFC 7693, příloha A); stejné hodnoty dá Python `hashlib.blake2b`.

```cpp
#include <ithaca/core/result.h>
#include <ithaca/crypto/blake2b.h>
#include <ithaca/crypto/secret_bytes.h>
#include <cstdint>
#include <vector>
using namespace ithaca;

Status example(const std::vector<uint8_t>& data, const crypto::SecretBytes& key) {
    Result<std::vector<uint8_t>> digest = crypto::blake2b(data, 32);          // 32 B hash
    if (!digest.ok()) return digest.error();
    Result<std::vector<uint8_t>> mac = crypto::blake2bKeyed(key.view(), data, 32);   // MAC s klíčem
    if (!mac.ok()) return mac.error();                                       // InvalidArgument = délka mimo meze
    return okStatus();
}
```

```python
from ithaca import ap
from ithaca.ap import primitives

digest = primitives.blake2b(b"abc")                       # 64 B, == hashlib.blake2b(b"abc").digest()
short = primitives.blake2b(b"data", 32)
mac = primitives.blake2b(b"data", 32, key=b"k" * 32)
try:
    primitives.blake2b(b"data", 65)
except ap.InvalidArgumentError as error:
    print(error)
```

```c
#include <ithaca/ap/ap_c.h>
#include <stdio.h>
#include <string.h>

const uint8_t* data = (const uint8_t*)"abc";
size_t size = strlen("abc");
/* int32_t ap_blake2b(const uint8_t* key, size_t key_size, const uint8_t* data, size_t size,
                      size_t output_size, ap_buffer* out_digest);
   chyby: AP_INVALID_ARGUMENT (délky mimo meze), AP_INTERNAL */
ap_buffer digest = {0};
if (ap_blake2b(NULL, 0, data, size, 32, &digest) != AP_OK) {   /* key NULL, key_size 0 = bez klíče */
    ap_buffer text = {0};                                       /* text chyby tohoto vlakna */
    if (ap_last_error(&text) == AP_OK) fprintf(stderr, "blake2b: %.*s\n", (int)text.size, (const char*)text.data);
    ap_buffer_free(&text);
}
/* digest.data, digest.size == 32 */
ap_buffer_free(&digest);
```

### `argon2id`, `argon2idWithSecret`

<!-- doc-check: skip: výpis podpisů -->
```cpp
struct Argon2Params { uint32_t memory_kib = 65536; uint32_t iterations = 3; uint32_t parallelism = 4; };
Result<SecretBytes> argon2id(const SecretBytes& password, ByteView salt, const Argon2Params& params,
                             size_t output_size);
Result<SecretBytes> argon2idWithSecret(const SecretBytes& password, ByteView salt, const SecretBytes& secret,
                                       ByteView associated_data, const Argon2Params& params, size_t output_size);
Status validateArgon2Params(const Argon2Params& params, const Argon2Params& minimum, const Argon2Params& maximum);
```

- **Účel:** odvození klíče z hesla nebo PINu podle RFC 9106 (Argon2id, verze 0x13), např. klíč
  šifrované zálohy nebo ověřovač zámku aplikace.
- **Parametry:**
  - `password` – heslo v `SecretBytes` (smí být prázdné); funkce C++ ho nemění ani nekopíruje (C API a
    Python si vstup krátce zkopírují do paměti, kterou po výpočtu vynulují; svou kopii nuluje volající).
  - `salt` – náhodná sůl, nejméně 8 B (doporučeno 16 B z `crypto::randomBytes`, v Pythonu `os.urandom(16)`),
    horní mez prakticky není; není tajná, ukládá se vedle výsledku.
  - `params.memory_kib` – paměť v KiB, nejméně `8 * parallelism`, nejvýš 4 194 304 (= 4 GiB,
    `kArgon2MaxMemoryKib`);
    `params.iterations` 1–1024; `params.parallelism` 1–255. Hodnoty volí aplikace: RFC 9106,
    kap. 4 doporučuje 2 GiB / 1 / 4, nebo při omezené paměti 65536 / 3 / 4; pro slabá zařízení
    (telefon) se používá minimum podle OWASP Password Storage Cheat Sheet 19456 / 2 / 1.
  - `output_size` – délka klíče 4–1024 B.
  - `secret` a `associated_data` (jen `argon2idWithSecret`) – tajný „pepř“ (např. klíč z čipu)
    a veřejná přidružená data; prázdné hodnoty dají totéž co `argon2id`. V Pythonu jsou to parametry
    `secret=` a `associated_data=` funkce `primitives.argon2id`, v C parametry `secret` a `associated_data`
    funkce `ap_argon2id` (`NULL, 0` = bez nich). Tajemství z čipu dodává aplikace (adaptér Keystore /
    Secure Enclave mimo tuto knihovnu); délka nejvýš 2^32 − 1 B, jinak `InvalidArgument`.
- **Ověření hesla / PINu:** ověřovací údaj je přímo výstup pomalé KDF:
  `verifier = argon2id(pin, salt, params, 32)` s náhodnou solí (16 B z `crypto::randomBytes`,
  v Pythonu `os.urandom(16)`). Ukládá se jen `verifier`, sůl a všechny parametry (viz Co uložit), nikdy PIN.
  Při ověření se `argon2id` spočítá znovu z uložené soli a parametrů a výsledek se s uloženým údajem
  porovná v konstantním čase (C++ `crypto::constantTimeEqual`, Python `hmac.compare_digest`).
  Pokud stejný PIN zároveň odemyká data, je jednodušší neukládat ověřovací údaj vůbec a klíčem rovnou
  dešifrovat (AEAD při špatném PINu selže). Rychlý (klíčovaný) hash jako BLAKE2b nebo HMAC **samotný**
  na PIN nestačí: PIN má málo možností a z uloženého údaje by šel vyzkoušet celý; klíčovaný hash má smysl
  jen tehdy, když jeho klíč je tajný a leží mimo dosah útočníka (Keystore / Secure Enclave), jinak
  použijte `argon2idWithSecret` (viz Krátký PIN). Počet neúspěšných pokusů vždy hlídá aplikace.
  **Parametry načtené ze záznamu se před výpočtem ověří** proti mezím aplikace:
  `Status crypto::validateArgon2Params(params, minimum, maximum)` (každé pole v `<minimum, maximum>`
  a zároveň meze knihovny; jinak `InvalidArgument` – záznam je poškozený nebo podvržený, PIN
  neověřovat). Meze knihovny (až 4 GiB) chrání jen před nesmyslnou hodnotou, ne před DoS na telefonu.
  V C a Pythonu stejnou kontrolu napíše aplikace (porovnat `m`, `t`, `p` se svými konstantami).
  Ověření v C++:

  <!-- doc-check
  #include <ithaca/crypto/argon2.h>
  #include <ithaca/crypto/secret_bytes.h>
  using namespace ithaca;
  crypto::SecretBytes pin; std::vector<uint8_t> stored_salt, stored_verifier; crypto::Argon2Params params;
  -->
  ```cpp
  // stored_salt, stored_verifier a params jsou z uloženého záznamu; pin je SecretBytes z UI.
  // Parametry ze záznamu nejdřív ověřit proti mezím aplikace (podvržený záznam: 4 GiB = DoS,
  // snížené minimum = levnější hrubá síla na offline kopii).
  const crypto::Argon2Params minimum{19456, 2, 1}, maximum{262144, 8, 4};
  if (Status limits = crypto::validateArgon2Params(params, minimum, maximum); !limits.ok()) return limits;
  Result<crypto::SecretBytes> verifier = crypto::argon2id(pin, stored_salt, params, 32);
  if (!verifier.ok()) return verifier.error();             // poškozený záznam / paměť
  const bool pin_ok = crypto::constantTimeEqual(verifier.value().view(), stored_verifier);
  if (!pin_ok) { /* aplikace zvýší počítadlo neúspěšných pokusů */ }
  ```
- **Výsledek:** klíč v `SecretBytes` (vynuluje se při zániku).
- **Co uložit:** stejný klíč vyjde jen ze stejného hesla, soli, `memory_kib`, `iterations`,
  `parallelism`, `output_size` (a u `argon2idWithSecret` stejného `secret` a `associated_data`). Vedle
  zašifrovaných dat proto ukládejte sůl, **všechny parametry** a `associated_data`
  (např. `{"kdf": "argon2id", "v": 19, "m": 65536, "t": 3, "p": 4, "len": 32, "salt": …}`; `v` = verze
  Argon2 0x13 = 19, kterou knihovna používá).
  **Neukládá se** heslo, výsledný klíč ani `secret` – ten zůstává tam, odkud přišel (čip), jinak by
  ztratil smysl.
- **Krátký PIN:** Argon2 hádání jen zpomalí; 6místný PIN se dá vyzkoušet celý. Pravidlo:
  když zařízení má čip s tajemstvím (Keystore/Secure Enclave), použijte `argon2idWithSecret`
  s tímto tajemstvím; bez čipu `argon2id` – a vždy omezení počtu pokusů v aplikaci (např. po 5
  chybách prodleva nebo smazání). Příklady níže ukazují variantu bez čipu.
- **Chyby:** `InvalidArgument` (Python `ap.InvalidArgumentError`) – parametry mimo meze, krátká sůl,
  délka výstupu (kontroluje se **před** alokací, takže parametry z poškozeného souboru nezaberou paměť);
  `Internal` (Python `ap.InternalError`) – nedostatek paměti pro `memory_kib` nebo selhání cizího kódu.
- **Vlákna:** náročné na CPU i paměť (64 MiB = desítky až stovky ms) – smí ho volat libovolné
  vlákno **kromě GUI a audio**; v C++ ho spusťte na pracovním vlákně (`std::async`, fronta úloh aplikace),
  v Pythonu `asyncio.to_thread` nebo vlákno. Neběží pod zámkem komponenty, ostatní funkce `crypto` mezitím neblokuje.
  Dráhy (`parallelism`) se počítají po sobě na vlákně volajícího – výsledek je stejný jako
  s vlákny, komponenta vlákna nezakládá.
- **Bezpečnost:** pracovní paměť i mezivýsledky cizí kód po výpočtu vynuluje. Výsledek porovnávejte
  jen `constantTimeEqual`.

```cpp
#include <ithaca/core/result.h>
#include <ithaca/crypto/argon2.h>
#include <ithaca/crypto/random.h>
#include <ithaca/crypto/secret_bytes.h>
#include <array>
#include <cstdint>
#include <vector>
using namespace ithaca;

struct DerivedKey { crypto::SecretBytes key; std::array<uint8_t, 16> salt; crypto::Argon2Params params; };

// Volat z pracovního vlákna. pin_bytes po zkopírování vynuluje.
// Varianta bez čipu (jen spolu s omezením počtu pokusů); s tajemstvím z čipu volejte stejně
// argon2idWithSecret(pin, salt, chip_secret, associated_data, params, 32).
Result<DerivedKey> deriveKey(std::vector<uint8_t>& pin_bytes) {
    const crypto::SecretBytes pin{crypto::ByteView(pin_bytes)};
    crypto::secureZero(pin_bytes.data(), pin_bytes.size());
    DerivedKey out;
    if (Status status = crypto::randomBytes(out.salt); !status.ok()) return status;
    out.params = crypto::Argon2Params{19456, 2, 1};             // memory_kib, iterations, parallelism
    Result<crypto::SecretBytes> key = crypto::argon2id(pin, out.salt, out.params, 32);
    if (!key.ok()) return key.error();
    out.key = key.take();
    return out;                                                 // salt a params uložit vedle dat
}
```

```python
import os
from ithaca import ap
from ithaca.ap import primitives

salt = os.urandom(16)
params = {"memory_kib": 65536, "iterations": 3, "parallelism": 4}
try:
    key = primitives.argon2id("heslo".encode("utf-8"), salt, output_size=32, **params)   # bytes, 32 B
except ap.InvalidArgumentError:
    raise                                  # parametry mimo meze (např. ze vadného souboru)
except ap.InternalError:
    raise MemoryError("málo paměti pro Argon2id")
# uložit salt a params, ne klíč
```

<!-- doc-check
void print_ap_error(const char* what);
-->
```c
#define __STDC_WANT_LIB_EXT1__ 1           /* memset_s na macOS */
#include <ithaca/ap/ap_c.h>
#include <stdio.h>
#include <string.h>
/* int32_t ap_argon2id(const uint8_t* password, size_t password_size, const uint8_t* salt, size_t salt_size,
           const uint8_t* secret, size_t secret_size, const uint8_t* associated_data, size_t associated_data_size,
           uint32_t memory_kib, uint32_t iterations, uint32_t parallelism, size_t output_size, ap_buffer* out_key); */
int32_t derive(uint8_t* pin, size_t pin_size, const uint8_t salt[16]) {
    ap_buffer key = {0};
    int32_t rc = ap_argon2id(pin, pin_size, salt, 16, NULL, 0, NULL, 0, 19456, 2, 1, 32, &key);
    memset_s(pin, pin_size, 0, pin_size);  /* PIN volajícího vynulovat hned (i po chybě) */
    if (rc != AP_OK) {
        print_ap_error("argon2id");        /* pomocná funkce výše */
        return rc;
    }
    /* key.data, key.size == 32 */
    ap_buffer_free(&key);                  /* vynuluje a uvolní */
    return AP_OK;
}
```

### `pbkdf2HmacSha256`, `pbkdf2HmacSha512` (`pbkdf2.h`)

Hlavička `ithaca/crypto/pbkdf2.h`, jmenný prostor `ithaca::crypto`:

<!-- doc-check: skip - výpis podpisů -->
```cpp
inline constexpr uint32_t kPbkdf2MinIterations = 1;
inline constexpr uint32_t kPbkdf2MaxIterations = 10'000'000;
inline constexpr size_t   kPbkdf2MinOutputSize = 1;
inline constexpr size_t   kPbkdf2MaxOutputSize = 1024;

Result<SecretBytes> pbkdf2HmacSha256(ByteView password, ByteView salt,
                                     uint32_t iterations, size_t output_size);
Result<SecretBytes> pbkdf2HmacSha512(ByteView password, ByteView salt,
                                     uint32_t iterations, size_t output_size);
```

- **Účel:** PBKDF2-HMAC-SHA256 a PBKDF2-HMAC-SHA512 podle RFC 8018 / RFC 6070 pro zpětně
  kompatibilní formáty šifrovaných záloh a exportů (pro nové návrhy preferujte `argon2id`).
- **Bez globálního PSA zámku:** deleguje přímo na `mbedtls_pkcs5_pbkdf2_hmac_ext` (`MBEDTLS_PKCS5_C`),
  takže dlouhý výpočet (např. 600 000 iterací) neblokuje TLS ani AEAD běžící na jiných vláknech.
- **Chyby:** `InvalidArgument` (`iterations` mimo `[1, 10 000 000]` nebo `output_size` mimo `[1, 1024]`),
  `Internal`. Výstup je v `SecretBytes` (vynuluje se při zániku i při chybě).
- **C API a Python:** `ap_pbkdf2_hmac_sha256`, `ap_pbkdf2_hmac_sha512` v `ap_c.h` a
  `ithaca.crypto.pbkdf2_hmac_sha256` / `pbkdf2_hmac_sha512` (též `ithaca.ap.primitives` a `ithaca.ap`).

```cpp
#include <ithaca/crypto/pbkdf2.h>

#include <cstdint>
#include <vector>

ithaca::Result<ithaca::crypto::SecretBytes> deriveBackupKey(ithaca::crypto::ByteView password,
                                                            ithaca::crypto::ByteView salt) {
    return ithaca::crypto::pbkdf2HmacSha256(password, salt, 600'000, 32);
}
```

```python
from ithaca.ap import primitives

key256 = primitives.pbkdf2_hmac_sha256(b"heslo", b"sul-16-bajtu----", 600_000, 32)
key512 = primitives.pbkdf2_hmac_sha512(b"heslo", b"sul-16-bajtu----", 600_000, 64)
```

### Stránkové a chunkované AEAD bez I/O (`aead_pages.h`)

Hlavička `ithaca/crypto/aead_pages.h` (jmenný prostor `ithaca::crypto`) poskytuje čistě
kryptografický sans-I/O kodek (0 souborového I/O, 0 SQLite, bez porušení vrstev `io` ← `crypto`)
pro šifrované databázové stránky, bloková úložiště, bloby a proudy záloh. Režie záznamu s vloženým
nonce je `kAeadRecordOverhead = kAeadNonceSize + kAeadTagSize` (28 B).

| Funkce | Formát AAD a výstupu | Použití |
|---|---|---|
| `deriveAeadSubkey(master_key, domain)` | HKDF-SHA256 s nulovou solí a `info = domain` → 32 B `SecretBytes` | doménové oddělení klíčů (stránky vs. bloby vs. zálohy) |
| `sealAeadPage(key, domain, role, page_index, plaintext, alg = Aes256Gcm)` | AAD `domain \|\| 0x00 \|\| role \|\| be64(page_index)`; výstup `[12 B náhodný nonce][ct][16 B tag]` | šifrované stránky s náhodným přístupem (např. tenký adaptér VFS) |
| `openAeadPageInto(key, domain, role, page_index, record, out_plaintext, alg = Aes256Gcm)` | ověří AAD a dešifruje přímo do `out_plaintext`; při **jakékoli chybě `out_plaintext` vynuluje** | čtení stránky bez zbytečné kopie |
| `deriveChunkNonce(base_nonce, chunk_index)` | `base_nonce XOR (4x 0x00 \|\| be64(chunk_index))` (`RT-SAFE`, `noexcept`) | deterministické nonce pro streaming proudy chunků |
| `sealAeadChunk` / `openAeadChunk` | AAD `domain \|\| context_id \|\| be64(chunk_index) \|\| uint8_t(is_final ? 1 : 0)`; `[12 B náhodný nonce][ct][16 B tag]` | šifrované chunky příloh a blobů |
| `sealAeadChunkWithNonce` / `openAeadChunkWithNonce` | totéž AAD s externím 12 B nonce; výstup jen `[ct][16 B tag]` | deterministické proudy šifrovaných záloh |

- **C API (`AP_API_VERSION` 11500) a Python:** `ap_aead_derive_subkey`, `ap_aead_seal_page`,
  `ap_aead_open_page`, `ap_aead_derive_chunk_nonce`, `ap_aead_seal_chunk`, `ap_aead_open_chunk`
  (`AP_AEAD_AES_256_GCM`, `AP_AEAD_CHACHA20_POLY1305`) v `ap_c.h`; v Pythonu `ithaca.crypto` a
  `ithaca.ap.primitives` (`aead_derive_subkey`, `aead_seal_page`, `aead_open_page`,
  `aead_derive_chunk_nonce`, `aead_seal_chunk`, `aead_open_chunk`). Jednorázový SHA-256 a
  HMAC-SHA256 jsou v C ABI jako `ap_sha256` / `ap_hmac_sha256` a v Pythonu jako `crypto.sha256` /
  `crypto.hmac_sha256`.

```cpp
#include <ithaca/crypto/aead_pages.h>

#include <cstdint>
#include <vector>

ithaca::Status pageRoundtrip(ithaca::crypto::ByteView master_key, ithaca::crypto::ByteView page) {
    const auto subkey = ithaca::crypto::deriveAeadSubkey(master_key, "storage-page/2");
    if (!subkey.ok()) return subkey.error();
    const auto record = ithaca::crypto::sealAeadPage(subkey.value().view(), "storage-page/2", 1, 42, page);
    if (!record.ok()) return record.error();
    std::vector<uint8_t> opened(page.size());
    return ithaca::crypto::openAeadPageInto(subkey.value().view(), "storage-page/2", 1, 42, record.value(), opened);
}
```

### Callback `DeviceKeys` ve statické knihovně (`c_device_keys.h`)

Hlavička `ithaca/crypto/c_device_keys.h` definuje C11 tabulku `ap_device_keys_callbacks` za
sdílenou stráží `ITHACA_AP_DEVICE_KEYS_CALLBACKS_DEFINED` (totožnou s `ithaca/ap/ap_c.h` – obě
hlavičky lze v C11 i C++ vkládat v libovolném pořadí) a v C++ továrnu
`ithaca::crypto::makeCallbackDeviceKeys(callbacks, out_key_store_name, out_arm)` přímo ve statickém
cíli `ithaca::crypto`.

Aplikace s vlastní sdílenou knihovnou tak může obalit externí / hardwarové klíče (Android Keystore,
Secure Enclave, TPM) bez linkování objektové knihovny `ithaca::ap_c` (čímž na Windows neexportuje
nechtěné symboly `ap_*`). Adaptér vzniká neozbrojený: `callbacks->destroy(user_data)` se při zániku
zavolá právě jednou, a to výhradně po vyvolání `out_arm()`. `ithaca::ap::c_extension::makeCallbackDeviceKeys`
deleguje přímo sem.

```cpp
#include <ithaca/crypto/c_device_keys.h>

#include <functional>
#include <memory>
#include <string>

static ithaca::Result<std::shared_ptr<ithaca::crypto::DeviceKeys>>
wrapExternalKeys(const ap_device_keys_callbacks* callbacks, std::string& store_name) {
    std::function<void()> arm;
    auto created = ithaca::crypto::makeCallbackDeviceKeys(callbacks, store_name, arm);
    if (!created.ok()) return created.error();
    if (arm) arm();
    return created.take();
}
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
#include <string_view>

using namespace ithaca;

// Text jako bajty (pro info HKDF).
crypto::ByteView bytesOf(std::string_view text) {
    return {reinterpret_cast<const uint8_t*>(text.data()), text.size()};
}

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
| `test_crypto_argon2` | RFC 9106 kap. 5.3 (Argon2id se secret a AAD), `argon2id` = `argon2idWithSecret` s prázdnými vstupy, meze parametrů, `validateArgon2Params` (podvržený záznam) |
| `test_crypto_example` | příklad z této stránky |
| `test_crypto_ca_directory` | vnitřní funkce `addCaDirectory` (jen mimo Windows): složka ve tvaru Androidu (PEM s textem, nečitelný soubor se přeskočí), CA vypnutá uživatelem se vynechá při shodě obsahu pod stejným jménem i pod dalším indexem (`<hash>.1`), stejné jméno s jiným certifikátem se nevynechá, chybějící složky |
| `test_crypto_system_trust` | úložiště důvěry systému ze souborů: soubor CA ve tvaru Androidu (PEM s textovým výpisem před i za blokem) se načte, samotný text ne; na Linuxu a Androidu složka z `SSL_CERT_DIR` (s certifikátem se načte, prázdná složka dá `NotFound`); jen na Androidu: bez `SSL_CERT_*` se klient TLS s `TlsTrust::system()` vytvoří (najde se složka CA systému); jen na Linuxu: totéž s výchozími cestami distribucí, když je svazek CA nainstalovaný (jinak se případ přeskočí) |

Klient TLS se zkouší se skutečným serverem na `127.0.0.1` v testech transportu
(`test_ap_network_websocket_link`, [ap_transport](ap_transport.md#testy)): TLS 1.3 i 1.2,
jiné jméno, prošlý certifikát, cizí autorita, kořen v PEM i DER, vadný kořen a to, že úložiště
systému testovací autoritu nezná. **Kladné ověření úložištěm systému** (skutečný veřejný
certifikát) v testech být nemůže – nesmějí na internet; ověřuje ho zkouška živého relay
`ap-probe` ([ap_connection](ap_connection.md#zkouška-živého-relay-ap-probe)).
Větev pro macOS je zatím ověřená jen čtením kódu. Na Androidu se
`test_crypto_system_trust` pouští ručně na emulátoru nebo telefonu (Android 14+ pro složku APEX,
Android 13 pro starou složku); kladné ověření skutečného řetězu i tam zůstává na zkoušce živého
relay:

```
cmake -S . -B build-android -G Ninja \
      -DCMAKE_TOOLCHAIN_FILE=$ANDROID_NDK/build/cmake/android.toolchain.cmake \
      -DANDROID_ABI=arm64-v8a -DANDROID_PLATFORM=android-33 -DITHACA_LIB_WITH_AP=ON \
      -DITHACA_LIB_WITH_GUI=OFF -DITHACA_LIB_WITH_AUDIO=OFF -DITHACA_LIB_WITH_MIDI=OFF -DITHACA_LIB_WITH_VIEW3D=OFF
cmake --build build-android --target test_crypto_system_trust
adb push build-android/tests/crypto/test_crypto_system_trust /data/local/tmp/
adb shell 'cd /data/local/tmp && TMPDIR=/data/local/tmp ./test_crypto_system_trust'
```

## Hooky

Komponenta nemá vazbu na hook vrstvu ani na GUI.

## Co zatím chybí

Řádek `crypto` v zadání (A2) jmenuje i AES-KW/SIV, scrypt a skutečný čip (TPM / CNG, Secure
Enclave). Ty přijdou s vrstvami, které je potřebují; rozhraní výše se kvůli nim nemění.
