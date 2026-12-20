# `ithaca::crypto` – kryptografie a identita zařízení (komponenta `crypto`)

Cíl CMake `ithaca::crypto` (statická knihovna). Staví se jen s volbou `ITHACA_LIB_WITH_AP=ON`
(výchozí `OFF`). Je to vrstva L0 protokolu ap ([ap/design.md](../ap/design.md), kap. A2).

## Účel

Tenká obálka nad cizí knihovnou mbedTLS 3.6 (rozhraní PSA Crypto). Dává vrstvám protokolu právě ty
stavební kameny, které potřebují, a nic víc:

- SHA-256, HMAC-SHA256, HKDF-SHA256,
- ověřené šifrování (AEAD) ChaCha20-Poly1305 a AES-256-GCM,
- X25519 (jednorázové klíče handshaku),
- křivku P-256: deterministický podpis ECDSA-SHA256 se surovým výstupem `r‖s` normalizovaným na
  Low-S, přísné Low-S ověření (`p256Verify`), ECDH, validaci veřejného klíče,
- bezpečnou náhodu, porovnání v konstantním čase, tajné bajty, které se při zániku vynulují,
- **port identity zařízení `DeviceKeys`** („čip“), jeho produkční desktopovou implementaci
  **`PlatformDeviceKeys`** (macOS Secure Enclave / Keychain, Windows NCrypt TPM 2.0 / CNG,
  Linux kernel user keyring) a softwarovou implementaci `SoftwareDeviceKeys` pro testy,
- **úložiště tajemství OS `PlatformSecretStore`** (macOS Keychain, Windows DPAPI, Linux user keyring)
  pro 32B master klíče lokálních databází a TOTP KEK s garancí nulového otevřeného textu na disku,
- **klienta TLS** (`TlsClient`, TLS 1.3 / 1.2) nad cizím proudem bajtů, s ověřením certifikátu
  serveru úložištěm důvěry systému – viz [TLS klient](#tls-klient).

Komponenta **žádnou kryptografii sama neimplementuje**, nesahá na síť ani na log a nezakládá
vlákna (soket pod TLS dodává vrstva nad ní portem `ByteStream`; na disk sahají pouze svazek CA
na Linuxu a šifrované obálky / veřejné značky `PlatformDeviceKeys` a `PlatformSecretStore`). Typy mbedTLS se ve veřejných hlavičkách neobjevují – vrstvy nad
`crypto` mbedTLS nevidí a nesmějí ho vkládat.

## Závislosti

- Komponenta `core` (`Result<T>`, `Status`, `ErrorCode`).
- Cizí knihovna mbedTLS (`ithaca::3p_mbedtls`, linkovaná `PRIVATE`); konfigurace je v
  `src/crypto/mbedtls/ithaca_mbedtls_config.h`, viz [third_party.md](third_party.md).
- Systém: zdroj entropie (Windows `BCryptGenRandom` – knihovna `bcrypt`; Linux `getrandom`;
  macOS `/dev/urandom`); úložiště důvěry a klíčů platformy (Windows `crypt32`, `ncrypt`, `advapi32`,
  `bcrypt`; macOS `Security.framework` a `CoreFoundation.framework`; Linux svazek CA a přímé
  syscally `SYS_add_key` / `SYS_keyctl` pro jaderný user keyring `@u` bez externích knihoven).
- Připojení: `target_link_libraries(muj-cil PRIVATE ithaca::crypto)`,
  vkládání `#include <ithaca/crypto/p256.h>`.

## Vlákna a real-time

- Volné funkce (`sha256`, `aeadSeal`, `p256Sign` …) lze volat z libovolného vlákna. AEAD
  (`aeadSeal`, `aeadOpen` i různé instance `AeadCipher`) běží **plně paralelně bez globálního
  zámku PSA** a všechny rozvržené klíčové buffery při zániku nuluje (`secureZero`). Operace nad
  tabulkou klíčů a generátorem PSA Crypto komponenta řadí **jedním vnitřním zámkem**;
  souběžná volání jsou bezpečná. (Sestavení s doplňkem konfigurace
  aplikace (`ITHACA_LIB_MBEDTLS_USER_CONFIG`, např. při sdílení Mbed TLS s libssh) má v mbedTLS zámky navíc
  zapnuté – [third_party](third_party.md); rozhraní ani chování se nemění.)
- **Nic z komponenty není `RT-SAFE`** kromě `secureZero` a `constantTimeEqual` (ostatní alokují
  nebo zamykají). Nevolat z audio vlákna.
- První volání v procesu inicializuje PSA Crypto (načte entropii systému); trvá déle než další.
- Objekt `SecretBytes` a `AeadCipher` patří jednomu vláknu. `PlatformDeviceKeys` i `PlatformSecretStore`
  mají vlastní synchronizaci, ale jejich volání smí blokovat na IPC / čipu (desítky milisekund) –
  nikdy nevolat z RT ani přímo z vykreslovací smyčky GUI vlákna.

## Hlavičky

| Hlavička | K čemu je |
|---|---|
| `ithaca/crypto/secret_bytes.h` | `ByteView`, `SecretBytes`, `secureZero`, `constantTimeEqual` |
| `ithaca/crypto/random.h` | `randomBytes`, `randomSecret` |
| `ithaca/crypto/hash.h` | `sha256`, `hmacSha256`, `hkdfSha256`, `hkdfSha256Extract`, `hkdfSha256Expand` |
| `ithaca/crypto/aead.h` | `AeadAlgorithm`, `AeadCipher`, `aeadSeal`, `aeadOpen` |
| `ithaca/crypto/x25519.h` | `X25519KeyPair`, `x25519GenerateKeyPair`, `x25519KeyPairFromPrivateKey`, `x25519SharedSecret` |
| `ithaca/crypto/p256.h` | `P256KeyPair`, `p256GenerateKeyPair`, `p256KeyPairFromPrivateKey`, `p256ParsePublicKey`, `p256Sign`, `p256NormalizeLowS`, `p256DerToRaw64LowS`, `p256Verify`, `p256SharedSecret` |
| `ithaca/crypto/device_keys.h` | port `DeviceKeys` |
| `ithaca/crypto/platform_device_keys.h` | `PlatformDeviceKeys` – produkční hardwarové / OS úložiště klíčů zařízení |
| `ithaca/crypto/platform_secret_store.h` | `PlatformSecretStore` – úložiště 32B tajemství v OS (Keychain, DPAPI, Linux keyring) |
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
| podpis ECDSA P-256 | surový `r ‖ s`, 64 B, kanonický Low-S (`1 ≤ r < n`, `1 ≤ s ≤ n / 2`; `p256Sign` vždy vrací Low-S a `p256Verify` High-S podpisy `s > n / 2` přísně odmítá s `VerificationFailed`; žádné DER na drátě – pro převod z čipu / KMS slouží přísný `p256DerToRaw64LowS` a `p256NormalizeLowS`) |
| sdílené tajemství P-256 | souřadnice X společného bodu, 32 B |
| klíče a tajemství X25519 | surových 32 B podle RFC 7748 |
| výstup AEAD | šifrový text `‖` značka (16 B) |

### Pravidla použití

- **Výstup ECDH (`p256SharedSecret`, `x25519SharedSecret`, `DeviceKeys::agree`) není klíč.** Vždy
  ho prožeňte `hkdfSha256` s popisem účelu v `info`.
- **Dvojice (klíč, nonce) se u AEAD nesmí opakovat.** O jedinečnost nonce se stará volající.
- **Podpis je kanonický Low-S:** `p256Sign` podepisuje deterministicky (RFC 6979) a výstup vždy
  normalizuje na `1 ≤ s ≤ n / 2`; `p256Verify` nekanonické High-S podpisy (`s > n / 2`) odmítá
  s `VerificationFailed`. Přesto se podpisy **nikdy neporovnávají ani nehashují** jako
  identifikátor – skutečný čip (Secure Enclave, TPM 2.0) determinismus RFC 6979 nepoužívá.
- Tajemství, značky a kódy porovnávejte jen `constantTimeEqual`, nikdy `memcmp` ani `==`.
- Veřejný klíč přijatý ze sítě převeďte na `P256PublicKey` funkcí `p256ParsePublicKey` – ta ověří,
  že bod leží na křivce. (`p256Verify` a `p256SharedSecret` ověřují klíč samy.)

## Úložiště klíčů a tajemství platformy (`PlatformDeviceKeys` a `PlatformSecretStore`)

### `PlatformDeviceKeys`

Produkční desktopová implementace portu `DeviceKeys` (`ithaca/crypto/platform_device_keys.h`):

- **macOS:** Při `Options::use_secure_enclave == true` nejprve zkusí vytvořit neexportovatelné klíče
  v **Secure Enclave** (`kSecAttrTokenIDSecureEnclave`, `storeKind() == "macos_secure_enclave"`).
  Pokud binárka nemá provisioning entitlement (`errSecMissingEntitlement = -34018`, např. CLI nebo
  CTest) nebo hardware Secure Enclave nemá, použije při **prvním založení** 256bitový náhodný KEK
  uložený v **macOS Keychain** (`kSecClassGenericPassword`, `storeKind() == "macos_keychain"`),
  kterým zašifruje skaláry P-256 obálkou AES-256-GCM (`0600`, atomický zápis) s AAD vázaným na
  `service_name`, `account_or_profile_id` a oba veřejné klíče.
- **Windows:** Nejprve zkusí **TPM 2.0** (`MS_PLATFORM_CRYPTO_PROVIDER`, `storeKind() == "windows_tpm"`).
  Pouze pokud je TPM nedostupný při prvním založení, přejde na neexportovatelný **Windows CNG KSP**
  (`MS_KEY_STORAGE_PROVIDER` bez `NCRYPT_ALLOW_EXPORT_FLAG`, `storeKind() == "windows_cng"`).
  Výstup podpisu normalizuje na Low-S a surový sekret ECDH převádí na big-endian podle RFC 5903.
- **Linux:** Ukládá 256bitový náhodný KEK do jaderného user keyringu (`@u`, `KEY_SPEC_USER_KEYRING`)
  přímými syscally `SYS_add_key` / `SYS_keyctl` (`storeKind() == "linux_keyring"`) a skaláry balí
  obálkou AES-256-GCM (`0600`).
- **Fail-closed pravidla:** Výchozí `allow_software_fallback` je **`false`**. Jakmile v `metadata_dir`
  existuje značka nebo obálka klíčů (nebo v OS úložišti visí osiřelý klíč bez metadat), jakékoli
  selhání čipu / Keychainu / TPM / AEAD značky selže **fail-closed** – klíče se nikdy tiše
  nepřegenerují ani nedegradují na slabší backend. `deleteKeys()` (i `DeviceKeys::deleteStoredKeys()`)
  trvale smaže klíče z OS úložiště i obálku na disku. `profileIdFromDirectory(dir)` počítá
  64znakový hex SHA-256 kanonické cesty profilu, aby více profilů na jednom stroji nekolidovalo.

### `PlatformSecretStore`

Cross-platformní úložiště krátkých tajemství (`ithaca/crypto/platform_secret_store.h`) pro 32B
`master_key` lokální šifrované databáze (`AeadVfs`) a hardwarový/OS KEK TOTP trezoru:

- `backendName()` vrací `"macos_keychain"`, `"windows_dpapi"` nebo `"linux_keyring"`.
- Na macOS ukládá přímo do Keychain (`kSecClassGenericPassword`), na Windows chrání tajemství přes
  DPAPI (`CryptProtectData` s `CRYPTPROTECT_UI_FORBIDDEN` a entropií `service + account`), na Linuxu
  balí přes 256bitový KEK v `KEY_SPEC_USER_KEYRING` + AES-256-GCM (`0600`).
- Na žádné platformě se nikdy nezapíše jediný bajt otevřeného tajemství na disk.
- `loadOrCreateSecret` vytvoří nové tajemství **výhradně** při `ErrorCode::NotFound`; zamčený
  Keychain, poškozená obálka nebo nesoulad délky selže fail-closed.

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
| `test_crypto_aead` | ChaCha20-Poly1305 (RFC 8439, kap. 2.8.2), AES-256-GCM (vektory specifikace GCM 13, 14, 16), `AeadCipher` včetně paralelního běhu z více vláken; pozměněný každý bajt výstupu, AAD, nonce, klíč; krátké vstupy |
| `test_crypto_x25519` | RFC 7748 (kap. 5.2 a 6.1), body malého řádu, krátké klíče |
| `test_crypto_p256` | deterministický ECDSA (RFC 6979, A.2.5), přísné odmítnutí High-S (`n − s` i `n/2 + 1`) v `p256Verify`, dva podpisy téže zprávy bajtově shodné, pozměněný podpis a zpráva, ECDH (RFC 5903, kap. 8.1), neplatné body a skaláry |
| `test_crypto_device_keys` | port nad `SoftwareDeviceKeys`: podpis, dohoda, klíče ze semena (zlatý vektor), serializace |
| `test_crypto_platform_device_keys` | `PlatformDeviceKeys` nad skutečným OS úložištěm: perzistence, podpis Low-S, ECDH, izolace profilů, oprávnění `0600`, fail-closed při poškození obálky i osiřelém/chybějícím OS klíči, čisté smazání (`deleteKeys`) |
| `test_crypto_platform_secret_store` | `PlatformSecretStore` nad OS úložištěm: uložení, aktualizace, `loadOrCreateSecret`, nulový otevřený text na disku, fail-closed při nesouladu délky, čisté smazání (`deleteSecret`) |
| `test_crypto_secret_bytes` | `SecretBytes` (vznik, kopie, přesun), `secureZero`, `constantTimeEqual`, náhoda. Že destruktor paměť vynuluje, se testem ověřit nedá (čtení uvolněné paměti je nedefinované chování) – drží to kód: jediná cesta zániku vede přes `secureZero`. |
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

Řádek `crypto` v zadání (A2) jmenuje i AES-KW/SIV a scrypt. Ty přijdou s vrstvami, které je
potřebují; rozhraní výše se kvůli nim nemění.
