# `ithaca::ap_secure` – bezpečný kanál ap, vrstva L2 (komponenta `ap_secure`)

Cíl CMake `ithaca::ap_secure` (statická knihovna). Staví se jen s volbou
`ITHACA_LIB_WITH_AP=ON` (výchozí `OFF`). Je to vrstva L2 protokolu ap
([ap/design.md](../ap/design.md), kap. A4). Závazný popis bajtů na drátě:
[protocols/ap-protocol.md](../protocols/ap-protocol.md).

## Účel

Jádro bezpečného kanálu **bez I/O**: žádné sokety, vlákna ani hodiny. Bajty přijaté ze sítě se
automatu předají, bajty k odeslání se z něj vyzvednou; čas a náhoda se předávají zvenku. Stejný kód
proto běží v klientu, v testech nad pamětí i (později přes C API) v relay.

- **Obal relay** – Noise `NK_25519_ChaChaPoly_SHA256` mezi zařízením a relay
  (`RelayChannelClient`, `RelayChannelServer`). Relay se prokazuje statickým klíčem služby,
  zařízení podpisem handshaku klíčem čipu. Je to jen brána ke službě: **důvěru mezi zařízeními
  nenese** (relay je nedůvěryhodné).
- **ap obal** – Noise `NN_25519_ChaChaPoly_SHA256` mezi dvěma zařízeními uvnitř datové nohy
  (`DeviceChannel`). Obě strany podepíší handshake klíčem čipu, vymění si stav seznamu zařízení a
  ověří, že protějšek do seznamu patří. Teprve potom jdou data aplikace (SSH).
- **Stavební kameny** použitelné samostatně: Noise (`NoiseHandshake`, `NoiseCipher`), rámce
  (`encodeFrame`, `FrameAssembler`, `FrameCipher` s výměnou klíče po 65 536 rámcích), ověřovací
  rámec a jeho kontroly v závazném pořadí (`checkAuthFrame`), rámec stavu seznamu.
- **Otisky** klíčů, `device_id`, párovací kód a jejich zobrazení (64 hex, 16 skupin po 4).
- **Podpisy s kontextem**: podpis handshaku (`ap/1 relay`, `ap/1 e2e`), podpis dohodového
  klíče vázaný na účet (`ap-ka/2`; podpis bez účtu `ap-ka/1` od `AP_API_VERSION` 10800 neplatí
  nikde) a podpis účtu pro nové zařízení při párování (`ap-add-account/1`).
- **Obalení tajemství** pro jedno zařízení (jednorázový P-256 + ECDH, HKDF-SHA256, AES-256-GCM)
  a obalený uživatelský klíč s **povinnou kontrolou** `user_public_key`.

## Závislosti

- Komponenty `core`, [`crypto`](crypto.md) (veřejně: typy klíčů, port `DeviceKeys`), `log`
  (volitelný `Logger*`), [`ap_codec`](ap_codec.md) a [`ap_events`](ap_events.md)
  (linkované `PRIVATE`).
- Na vrstvu identity (L4) **nezávisí**: co od ní ap obal potřebuje, říká port
  `DeviceListPort`; implementuje ho [`ap_identity`](ap_identity.md) (`DeviceListKeeper`).
- Připojení: `target_link_libraries(muj-cil PRIVATE ithaca::ap_secure)`,
  vkládání `#include <ithaca/ap/secure/relay_channel.h>`.

## Vlákna a real-time

- Jedna instance automatu (`RelayChannelClient`, `RelayChannelServer`, `DeviceChannel`), šifry i
  skládače rámců patří **jednomu vláknu**. Různé instance mohou běžet v různých vláknech.
- **Nic není `RT-SAFE`** (alokace, zámek komponenty `crypto`). Podpis a ECDH jdou přes port
  `DeviceKeys` – skutečný čip smí blokovat desítky milisekund, proto automaty nevolat z GUI vlákna.
- Čas: `now_ms` jsou milisekundy libovolných monotónních hodin volajícího. Automat sám nic
  neměří; časovou mez zkontroluje při `receive()` a na požádání v `checkTimeout()`.

## Hlavičky

| Hlavička | K čemu je |
|---|---|
| `ithaca/ap/secure/types.h` | `Fingerprint`, `DeviceId`, `HandshakeHash`, `SessionId`, `Envelope`, `HandshakeRole`, `HandshakeFailure`, `ChannelState`, meze rámců, `kHandshakeTimeoutMs` |
| `ithaca/ap/secure/random_source.h` | port `RandomSource`, `systemRandomSource()`, `QueuedRandomSource` (jen testy a vektory) |
| `ithaca/ap/secure/fingerprint.h` | `deviceIdOf`, `userKeyFingerprint`, `serviceKeyFingerprint`, `pairingCode`, `fingerprintDisplay`, `fingerprintHex`, `fingerprintShort` |
| `ithaca/ap/secure/signatures.h` | `handshakeSignatureInput`; vázané na účet `keyAgreementSignatureInputForAccount`, `signKeyAgreementKeyForAccount`, `verifyKeyAgreementSignatureForAccount`; párování `AddAccountBinding`, `addAccountSignatureInput`, `signAddAccount`, `verifyAddAccount`; zastaralé (bez účtu, ap-ka/1) `keyAgreementSignatureInput`, `signKeyAgreementKey`, `verifyKeyAgreementSignature` |
| `ithaca/ap/secure/noise.h` | `NoisePattern`, `NoiseCipher`, `NoiseTransport`, `NoiseHandshake` |
| `ithaca/ap/secure/frame.h` | `encodeFrame`, `FrameAssembler`, `FrameCipher` |
| `ithaca/ap/secure/auth_frame.h` | `AuthFrame`, `encodeAuthFrame`, `decodeAuthFrame`, `checkAuthFrame`, `ListState`, `encodeListStateFrame`, `decodeListStateFrame` |
| `ithaca/ap/secure/device_list_port.h` | port `DeviceListPort` (seznam zařízení pro ap obal) |
| `ithaca/ap/secure/relay_channel.h` | `RelayChannelClient`, `RelayChannelServer` |
| `ithaca/ap/secure/device_channel.h` | `DeviceChannel` |
| `ithaca/ap/secure/secret_wrap.h` | `wrapSecret`, `unwrapSecret`, `wrapUserKey` (s `realm`; přetížení bez `realm` je zastaralé), `unwrapUserKey` |

Referenční pravdou jsou komentáře v hlavičkách; tato stránka signatury neopisuje.

## Klíčové typy

### Automaty obalů

Všechny tři mají stejný tvar:

| Volání | Význam |
|---|---|
| `create(config, now_ms)` | založí automat; iniciátor má hned v `takeOutput()` první zprávu handshaku |
| `receive(bytes, now_ms)` | bajty ze sítě v libovolných kouscích; automat si rámce skládá sám |
| `takeOutput()` | bajty k odeslání do sítě (vyprázdní frontu) |
| `sendMessage()` / `send()` | data k zašifrování; jen ve stavu `Open` |
| `takeMessages()` / `takeReceived()` | přijaté řídicí zprávy / data aplikace |
| `checkTimeout(now_ms)` | od vzniku do ověření protějšku smí uběhnout nejvýš 30 s (`Config::handshake_timeout_ms`, výchozí `kHandshakeTimeoutMs`); pak selhání `timeout` (kód chyby `Timeout`) |
| `transportClosed()` | transport skončil; před ověřením je to selhání `closed` |
| `state()`, `failure()` | `Handshake` → `Open` → `Closed`; důvod selhání podle katalogu logu |

**Obal relay**: každý rámec nese právě jednu řídicí zprávu (1 až 65 519 bajtů). Relay nepřijme ani
nepošle žádnou zprávu, dokud první rámec zařízení není platný ověřovací rámec.

**ap obal**: prolog Noise NN svazuje obě `device_id`, režim relace (`"ap/1 e2e"` pro `same_account = true`,
`"ap/1 e2e-contact"` pro `same_account = false`) i jméno aplikace (`DeviceChannel::Config::application`,
délkově prefixované `|| 0x00 || u16_be(len) || application`), takže rozdílná aplikace nebo neshoda
režimu `same_account` na obou stranách shodí handshake (`decrypt_failed`). Po handshaku jde v každém
směru ověřovací rámec (čítač 0). Pro relace v rámci vlastního účtu (`Config::same_account = true`, výchozí)
následuje rámec stavu seznamu (čítač 1) a od strany s vyšší verzí seznamu podepsaný seznam (čítač 2). Pro
meziúčtové relace s cizím kontaktem či členem skupiny (`Config::same_account = false`) se
`ListState` ani `PeerList` **nikdy neposílají** (zabraňuje úniku vlastního seznamu zařízení) – po
ověření `auth_frame` a kontrole 6 (`DeviceListPort::isMember`) přechází kanál rovnou do stavu
`Open`. Dokud protějšek neprojde kontrolou 6, **žádná data aplikace se nepošlou ani nepřijmou**.
`send()` dělí data do rámců po nejvýš 65 519 bajtech.

### Kontroly ověřovacího rámce

`checkAuthFrame` dělá kontroly 1–5 v závazném pořadí; první neúspěšná určuje důvod:

| # | Kontrola | Důvod (`HandshakeFailure`) |
|---|---|---|
| 1 | rámec je platné deterministické CBOR podle schématu | `auth_frame_invalid` |
| 2 | protějšek neposlal můj podpisový klíč (odraz) | `peer_is_self` |
| 3 | otisk klíče je `device_id` z prologu | `peer_mismatch` |
| 4 | podpis handshaku platí (kontext obalu, role odesílatele, hash handshaku) | `signature_invalid` |
| 5 | verze z prologu je nejvyšší společná | `version_mismatch` |
| 6 | protějšek je v seznamu zařízení (dělá `DeviceChannel` přes `DeviceListPort`) | `peer_unknown` |

Další důvody: `message_length` (délka zprávy handshaku nebo rámce mimo meze), `decrypt_failed`
(neplatná značka – pozměněný, přehraný nebo cizí rámec), `list_fork` (stejná verze seznamu, jiný
hash), `list_rejected` (seznam protějšku neprošel pravidly přijetí nebo neodpovídá ohlášenému
stavu), `list_state_invalid` (rámec stavu seznamu není platné CBOR podle schématu), `timeout`
(protějšek nebyl ověřen do 30 s od otevření spojení), `closed` (zavření transportu před ověřením).

### Zavření ap obalu

`DeviceChannel::close()` pošle **zavírací rámec** (šifrovaný rámec s prázdným otevřeným textem,
[ap-protocol.md](../protocols/ap-protocol.md), kap. 5.5) a kanál zavře; jde jen ve stavu
`Open`. Příjemce ho pozná (`closedByPeer()`), zavře bez odpovědi a další bajty zahodí. Konec
transportu bez zavíracího rámce je utnutí: `closedByPeer()` i `closedLocally()` zůstanou `false`.
`wasOpen()` říká, zda byl protějšek někdy ověřen, `deadlineMs()` dává čas meze handshaku. Stavební
kameny: `FrameCipher::sealClosing()` / `openClosing()`, `kClosingMessageSize` (16). Obal relay
zavírací rámec nemá. Vrstva s tokenem nohy a událostmi je
[`control::DeviceSession`](ap_control.md).

### Po selhání

Stav je `Closed`, **nic dalšího se neposílá** (fronta výstupu se zahodí – žádná odpověď
protějšku, ani už připravený rámec), klíče směrů se zahodí a každé další volání vrací chybu.
Protějšek se o důvodu nedozví; uvidí jen zavření transportu.

Stavební kameny samostatně (`NoiseHandshake::create(config)`, viz `noise.h`): po chybě
`writeMessage` / `readMessage`, která už změnila hash nebo klíče (`VerificationFailed` – neplatná
značka nebo klíč malého řádu, `Internal`), hlásí `failed() == true` a každé další `writeMessage` /
`readMessage` vrátí `InvalidArgument` – objekt zahodit a protějšku nic neposílat (zavřít transport).
Chyby, které stav nemění (`InvalidArgument` – není na řadě, `Format` – zpráva kratší než klíč),
`failed()` nenastaví; objekt jde použít dál, ale v ap taková zpráva znamená vadný protějšek a obaly
spojení stejně zavřou. `FrameAssembler::append`
mez nemá; `appendChecked` odmítne vstup (`Format`), po kterém by čekalo víc než
`FrameAssembler::kPendingMax` (dva celé rámce) – velký vstup se proto přidává po kusech nejvýš
`kFrameChunkMax` a po každém kusu se vyberou rámce (`next`). Automaty obalů to tak dělají samy.

### Obalení tajemství

`wrapUserKey` obaluje jen na dohodový klíč, jehož `key_agreement_signature` platí **pro účet**
(`realm`, `user_id`), do kterého uživatelský klíč patří (ap-ka/2; ověří sám). Hlavička
`ithaca/ap/secure/secret_wrap.h`, jmenný prostor `ithaca::ap::secure`:

<!-- doc-check: skip: výpis podpisů -->
```cpp
Result<std::vector<uint8_t>> wrapUserKey(ByteView user_private_key, std::string_view realm, std::string_view user_id,
                                         const crypto::P256PublicKey& recipient_signing_key,
                                         const crypto::P256PublicKey& recipient_key_agreement_key,
                                         const crypto::P256Signature& recipient_key_agreement_signature,
                                         RandomSource* random = nullptr);
Result<crypto::SecretBytes> unwrapUserKey(ByteView wrapped_user_key, std::string_view user_id,
                                          crypto::DeviceKeys& device_keys,
                                          const crypto::P256PublicKey& expected_user_public_key);
```

- **Parametry `wrapUserKey`:** `user_private_key` = skalár uživatelského klíče (32 B); `realm` a
  `user_id` = účet, do kterého příjemce patří (tvar viz [Podpisy vázané na účet](#podpisy-vázané-na-účet-signaturesh-ap-ka2-a-ap-add-account1));
  klíče a podpis příjemce = jeho záznam v seznamu zařízení tohoto účtu; `random` jen pro testy.
- **Výsledek:** obal 113 B (`kWrappedUserKeySize`), tvar souboru `ap.user_key.wrapped` i pole
  `wrapped_user_key`.
- **Chyby:** `VerificationFailed` (podpis příjemce neplatí pro tento účet – i podpis bez účtu
  ap-ka/1 nebo podpis pro jiný účet; nic se neobalí), `InvalidArgument` (klíč nemá 32 B, tvar
  `realm` nebo `user_id`, klíč příjemce není bod), `Internal`.
- **Zastaralé přetížení bez `realm`** (`wrapUserKey(user_private_key, user_id, …)`) zůstává kvůli
  překladu starého kódu, ale od `AP_API_VERSION` 10800 **nic neobalí**: s klíčem 32 B vrátí vždy
  `VerificationFailed`, se špatnou délkou klíče `InvalidArgument`. Záznam bez účtu by šel přenést
  do seznamu cizího účtu, proto se na něj uživatelský klíč neobaluje.

`unwrapUserKey` po rozbalení ověří, že veřejný klíč k rozbalenému skaláru je `user_public_key`,
který zařízení zná z párovacího kódu. Bez této kontroly by relay (zná dohodový klíč zařízení)
uměla podstrčit vlastní uživatelský klíč – obal sám neříká, kdo ho vyrobil. Uživatelský klíč se
proto rozbaluje **jen** touto funkcí, nikdy obecnou `unwrapSecret`.

### Zapečetění pro zařízení (`sealToDevice`, `openFromDevice`)

Hlavička `ithaca/ap/secure/seal.h`; formát popisuje [ap-protocol.md, kap. 8.1](../protocols/ap-protocol.md#81-zapečetění-pro-zařízení).
Slouží pro data, která čekají na offline zařízení (schránka u relay): relay box uloží, ale nepřečte,
nezmění ani nepodvrhne. Z Pythonu: `primitives.seal_to_device`, `primitives.open_from_device`.

<!-- doc-check: skip: výpis podpisů -->
```cpp
inline constexpr size_t kSealToDeviceOverheadBytes = 82;           // 1 + 65 + 16
inline constexpr size_t kSealToDeviceMaxPlaintextBytes = 16 MiB;
Result<std::vector<uint8_t>> sealToDevice(ByteView plaintext, ByteView associated_data,
                                          const DeviceId& recipient_device_id,
                                          const crypto::P256PublicKey& recipient_key_agreement_key,
                                          RandomSource* random = nullptr);
Result<crypto::SecretBytes> openFromDevice(ByteView sealed, ByteView associated_data,
                                           crypto::DeviceKeys& device_keys);
```

Typy: `DeviceId` = `std::array<uint8_t, 32>` (`ithaca/ap/secure/types.h`, otisk podpisového klíče,
`deviceIdOf(signing_key)`), `crypto::P256PublicKey` = `std::array<uint8_t, 65>`, `crypto::DeviceKeys` =
port klíčů zařízení (`ithaca/crypto/device_keys.h`; v aplikaci ho dodá profil zařízení nebo čip, v testech
`crypto::SoftwareDeviceKeys::generate()` z `ithaca/crypto/software_device_keys.h`, vrací
`Result<std::unique_ptr<SoftwareDeviceKeys>>`; `SoftwareDeviceKeys` je podtřída `DeviceKeys`).
Vlastní údaje pro seznam zařízení dá port: `deviceIdOf(keys.signingPublicKey())` (vrací `Result<DeviceId>`),
`keys.keyAgreementPublicKey()` a podpis pro účet `secure::signKeyAgreementKeyForAccount(keys, realm, user_id)`
(`ithaca/ap/secure/signatures.h`, `Result<crypto::P256Signature> signKeyAgreementKeyForAccount(crypto::DeviceKeys& device_keys,
std::string_view realm, std::string_view user_id)`; podpis vytváří příjemce při zápisu svého záznamu do seznamu
zařízení svého účtu).
Metody portu `signingPublicKey()` a `keyAgreementPublicKey()` vrací přímo `crypto::P256PublicKey`.
Vše ze `seal.h` (včetně `kSealToDeviceOverheadBytes`) je ve jmenném prostoru `ithaca::ap::secure`.
`ByteView` v podpisech výše je `crypto::ByteView` (`std::span<const uint8_t>`). V Pythonu jsou `device_id` (32 B) a `key_agreement_key` (65 B)
`bytes` – např. z `keys.describe()` nebo ze seznamu zařízení – a klíče jsou `ithaca.ap.core.DeviceKeys`
(`generate()`, `from_serialized()` nebo hardwarové klíče, viz [ap_python](ap_python.md)).
Výsledky (`Result`), `SecretBytes` a mapování chyb popisuje
[společný oddíl primitiv](crypto.md#společné-pro-všechna-primitiva-výsledek-chyby-bajty-tajemství).

**Kontrolní seznam odesílatele** (všechny body před každým `sealToDevice`):

1. **`key_agreement_signature` příjemce je ověřen pro účet příjemce** (ap-ka/2). `sealToDevice` sám
   ověří jen to, že klíč je bod křivky, podpis ne. Klíče i podpis jsou v záznamu zařízení ze seznamu
   zařízení; účet (`realm`, `user_id`) je účet tohoto seznamu, u kontaktu účet z připnutého záznamu
   kontaktu (nikdy hodnota ze zprávy relay). Ověřuje se:
   - C++ `Status secure::verifyKeyAgreementSignatureForAccount(const crypto::P256PublicKey& signing_key, const crypto::P256PublicKey& key_agreement_key, std::string_view realm, std::string_view user_id, const crypto::P256Signature& key_agreement_signature)`
     (`ithaca/ap/secure/signatures.h`);
   - Python `primitives.verify_key_agreement_signature_for_account(signing_key, key_agreement_key, realm, user_id, signature)`
     (výjimka `ap.VerificationFailedError`);
   - C `ap_verify_key_agreement_signature_for_account(signing_key, 65, key_agreement_key, 65, realm, user_id, signature, 64)`.

   Chyby: `VerificationFailed` (podpis neplatí pro účet) nebo `InvalidArgument` (klíč není bod, tvar
   `realm` nebo `user_id`, v C/Pythonu i špatná délka). Funkce bez účtu (`verifyKeyAgreementSignature`,
   `verify_key_agreement_signature`, `ap_verify_key_agreement_signature`) od `AP_API_VERSION` 10800
   vrací vždy `VerificationFailed` – nepoužívat.
2. Data ≤ 16 MiB (box tedy ≤ 16 MiB + 82 B).
3. Příjemce umí sestavit **tatáž** přidružená data.
4. `device_id` i klíč pocházejí z ověřeného seznamu zařízení a **`device_id` patří k `signing_key`**.
   Ověření podpisu váže podpis na otisk `signing_key`, ale `device_id`, který předáte do
   `sealToDevice`, neporovnává – to udělá volající:
   - C++ `Result<DeviceId> secure::deviceIdOf(const crypto::P256PublicKey& signing_key)` (`ithaca/ap/secure/fingerprint.h`),
     výsledek porovnat `==` s `device_id`;
   - Python `ithaca.ap.core.fingerprint(role: str, key: bytes) -> bytes` s `role="device"` (otisk podpisového
     klíče zařízení = `device_id`, 32 B), porovnat `==`;
   - C `int32_t ap_fingerprint(const char* role, const uint8_t* key, size_t key_size, ap_buffer* out_fingerprint)`
     s `role` `"device"`; výsledek (32 B) porovnat `memcmp`.

`crypto::P256Signature` = `std::array<uint8_t, 64>` (surový podpis r‖s).

Odkud údaje: záznam zařízení (`signing_key`, `key_agreement_key`, `key_agreement_signature`, `device_id`)
dává seznam zařízení účtu; vlastní `device_id` a klíče zařízení dává jeho `DeviceKeys`
(C++ `secure::deviceIdOf(keys.signingPublicKey())`, Python `keys.describe().device_id`,
C `ap_device_keys_describe`; vlastní podpis pro účet Python `keys.describe_for_account(realm, user_id)`,
C `ap_device_keys_describe_for_account`). V C je `keys` typu `ap_device_keys*` z `ap_device_keys_generate`,
`ap_device_keys_from_serialized` nebo `ap_device_keys_from_callbacks` (hardware), viz [ap_c](ap_c.md).
Odesílatele dovnitř dat podepíše aplikace sama – seal to nedělá: odesílatel
`Result<P256Signature> crypto::DeviceKeys::sign(ByteView message)`, příjemce
`Status crypto::p256Verify(ByteView public_key, ByteView message, ByteView signature)` (`ithaca/crypto/p256.h`)
se `signing_key` odesílatele z jeho záznamu zařízení. Ochranu proti opakování (pořadové číslo nebo
čas a doba platnosti) nese obsah dat nebo AAD; formát i uložení „co už jsem viděl“ určuje aplikace.

- **Velikost:** `sealToDevice(x).size() == x.size() + kSealToDeviceOverheadBytes` vždy (i pro 0 B);
  z toho aplikace počítá limity schránky. Tvar je zmrazený (`static_assert`).
- **Parametry `sealToDevice`:** `plaintext` 0 B až 16 MiB; `associated_data` (AAD) se nešifruje,
  ale je chráněná značkou – typicky popisek + `device_id` odesílatele a příjemce, aby relay nemohl
  box přesunout jinam; `recipient_device_id` (32 B) a `recipient_key_agreement_key` (65 B) ze
  seznamu zařízení. **Volající musí mít ověřený `key_agreement_signature` příjemce pro jeho účet**
  (`verifyKeyAgreementSignatureForAccount`). `random` jen pro testy (`QueuedRandomSource`); `nullptr` = náhoda systému.
- **Parametry `openFromDevice`:** zapečetěné bajty, **tytéž** AAD jako při zapečetění a port klíčů
  tohoto zařízení (`DeviceKeys`; ECDH proběhne v čipu).
- **Výsledek:** zapečetěné bajty / otevřená data v `SecretBytes`.
- **Chyby** (v závorce výjimka Pythonu): `sealToDevice`: `InvalidArgument` (`ap.InvalidArgumentError`;
  data nad mez, dohodový klíč není bod křivky), `Internal` (`ap.InternalError`). `openFromDevice`:
  `InvalidArgument` (vstup kratší než 82 B nebo nad mez), `Format` (`ap.FormatError`; neznámá verze –
  první bajt není 0x01), `VerificationFailed` (`ap.VerificationFailedError`; pozměněný box, jiná AAD,
  jiný příjemce, jednorázový klíč není bod – nic se nevydá), `Device` (`ap.ApError`, `name == "Device"`;
  čip), `Internal`. Příjemce box zahodí při **každé** chybě kromě `Device` a `Internal` (`InvalidArgument`, `Format`,
`VerificationFailed` znamenají vadný nebo cizí box); u `Device` (čip) a `Internal` (nedostatek paměti)
má smysl otevření později zopakovat. Mez dat je `kSealToDeviceMaxPlaintextBytes` = 16 × 1024 × 1024 B.

**Pořadí argumentů se mezi jazyky liší** (C++ bere klíče na konci, Python a C na začátku):

| | zapečetění | otevření |
|---|---|---|
| C++ | `sealToDevice(plaintext, aad, recipient_device_id, key_agreement_key[, random])` | `openFromDevice(sealed, aad, device_keys)` |
| Python | `seal_to_device(plaintext, aad, recipient_device_id, key_agreement_key)` | `open_from_device(keys, sealed, aad)` |
| C | `ap_seal_to_device(plaintext, n, aad, n, device_id, 32, key_agreement_key, 65, &out)` | `ap_open_from_device(keys, sealed, n, aad, n, &out)` |
- **Co zapečetění nezaručuje:**
  - neříká, **kdo** ho vyrobil – odesílatele musí ověřit obsah (podpis uvnitř dat);
  - nechrání proti **opakování**: prostředník smí tentýž box doručit znovu nebo poslat starší – data
    proto nesou pořadové číslo nebo čas a příjemce si pamatuje, co už viděl;
  - nechrání proti **zahození** boxu (doručení si hlídá aplikace) a neskrývá **délku** dat;
  - bez dopředné bezpečnosti u příjemce (jeho dohodový klíč je dlouhodobý) – proto jen krátkodobá data:
    box má mít dobu platnosti, kterou zvolí aplikace (typicky hodiny až dny), a prostředník i příjemce
    starší boxy mažou.
- **Proč nonce z 12 nul nevadí:** každé zapečetění má nový jednorázový pár `e, E`, takže i klíč AES je
  pokaždé jiný a dvojice (klíč, nonce) se nikdy neopakuje. Dvě zapečetění téhož textu se liší.
- **Vlákna:** libovolné mimo RT; `openFromDevice` smí blokovat na čipu.

```cpp
#include <ithaca/ap/secure/fingerprint.h>
#include <ithaca/ap/secure/seal.h>
#include <ithaca/ap/secure/signatures.h>
#include <ithaca/ap/secure/types.h>
#include <ithaca/core/result.h>
#include <ithaca/crypto/device_keys.h>
#include <ithaca/crypto/secret_bytes.h>
#include <cstdint>
#include <string_view>
#include <vector>
using namespace ithaca;
namespace secure = ithaca::ap::secure;

// Přidružená data: popisek formátu + device_id odesílatele (obě strany je sestaví stejně).
std::vector<uint8_t> mailboxAad(const secure::DeviceId& sender_id) {
    constexpr std::string_view label = "moje-schranka/1";
    std::vector<uint8_t> aad(label.begin(), label.end());
    aad.insert(aad.end(), sender_id.begin(), sender_id.end());
    return aad;
}

// Odesílatel: údaje příjemce ze seznamu zařízení; realm a user_id = účet tohoto seznamu
// (u kontaktu účet z připnutého záznamu kontaktu).
Result<std::vector<uint8_t>> sealMessage(crypto::ByteView frame, const secure::DeviceId& sender_id,
                                         std::string_view realm, std::string_view user_id,
                                         const secure::DeviceId& recipient_id,
                                         const crypto::P256PublicKey& recipient_signing_key,
                                         const crypto::P256PublicKey& recipient_key,
                                         const crypto::P256Signature& recipient_key_signature) {
    const Status trusted = secure::verifyKeyAgreementSignatureForAccount(recipient_signing_key, recipient_key, realm,
                                                                         user_id, recipient_key_signature);
    if (!trusted.ok()) return trusted;                    // cizí dohodový klíč: nezapečetit
    const Result<secure::DeviceId> owner = secure::deviceIdOf(recipient_signing_key);
    if (!owner.ok()) return owner.error();
    if (owner.value() != recipient_id) return makeError(ErrorCode::VerificationFailed, "device_id does not match signing_key");
    return secure::sealToDevice(frame, mailboxAad(sender_id), recipient_id, recipient_key);
    // výsledek má vždy frame.size() + secure::kSealToDeviceOverheadBytes bajtů
}

// Příjemce: sender_id je odesílatel, kterého uvádí schránka; device_keys = klíče tohoto zařízení.
Result<crypto::SecretBytes> openMessage(crypto::ByteView box, const secure::DeviceId& sender_id,
                                        crypto::DeviceKeys& device_keys) {
    Result<crypto::SecretBytes> opened = secure::openFromDevice(box, mailboxAad(sender_id), device_keys);
    if (!opened.ok()) return opened.error();          // VerificationFailed / Format = box zahodit
    return opened;
}
```

```python
from ithaca import ap
from ithaca.ap import primitives
import ithaca.ap.core as core

LABEL = b"moje-schranka/1"

# Odesílatel (bytes ze záznamu příjemce v seznamu zařízení: device_id 32 B, signing_key 65 B,
# key_agreement_key 65 B, key_agreement_signature 64 B; realm a user_id = účet seznamu, str)
primitives.verify_key_agreement_signature_for_account(recipient_signing_key, recipient_key, realm, user_id,
                                                      recipient_key_signature)
if core.fingerprint("device", recipient_signing_key) != recipient_device_id:
    raise ValueError("device_id does not match signing_key")     # vlastní chyba aplikace
box = primitives.seal_to_device(frame, LABEL + sender_device_id, recipient_device_id, recipient_key)
assert len(box) == len(frame) + primitives.SEAL_TO_DEVICE_OVERHEAD_BYTES

# Příjemce (keys: core.DeviceKeys tohoto zařízení)
try:
    plain = primitives.open_from_device(keys, box, LABEL + sender_device_id)
except ap.ApError as error:
    if error.name in ("Device", "Internal"):
        raise                                         # čip neodpověděl / paměť – zkusit později
    plain = None                                      # vadný nebo cizí box: zahodit

# Vyzkoušení na jednom počítači:
keys = core.DeviceKeys.generate()
realm, user_id = "ap", "u_0123456789abcdef0123456789abcdef"
info = keys.describe_for_account(realm, user_id)   # device_id, signing_key, key_agreement_key,
                                                   # key_agreement_signature (ap-ka/2 pro tento účet)
primitives.verify_key_agreement_signature_for_account(info.signing_key, info.key_agreement_key, realm, user_id,
                                                      info.key_agreement_signature)
box = primitives.seal_to_device(b"ahoj", b"aad", info.device_id, info.key_agreement_key)
assert primitives.open_from_device(keys, box, b"aad") == b"ahoj"
```

<!-- doc-check
void print_ap_error(const char* what);
const uint8_t* rec_signing_key; const uint8_t* rec_key; const uint8_t* rec_signature; const uint8_t* rec_device_id;
const char* realm; const char* user_id;
const uint8_t* frame; size_t frame_size; const uint8_t* aad; size_t aad_size; const ap_device_keys* keys;
-->
```c
/* print_ap_error: pomocná funkce volajícího, viz crypto.md (společné konvence C) */
#include <ithaca/ap/ap_c.h>

/* Vše deklaruje ap_c.h:
   typedef struct ap_device_keys ap_device_keys;   neprůhledný klíč zařízení (ap_device_keys_generate…)
   int32_t ap_verify_key_agreement_signature_for_account(const uint8_t* signing_key, size_t signing_key_size,
           const uint8_t* key_agreement_key, size_t key_agreement_key_size,
           const char* realm, const char* user_id, const uint8_t* signature, size_t signature_size);
   int32_t ap_fingerprint(const char* role, const uint8_t* key, size_t key_size, ap_buffer* out_fingerprint);
   int32_t ap_seal_to_device(const uint8_t* plaintext, size_t plaintext_size,
           const uint8_t* associated_data, size_t associated_data_size,
           const uint8_t* recipient_device_id, size_t device_id_size,
           const uint8_t* key_agreement_key, size_t key_agreement_key_size, ap_buffer* out_sealed);
   int32_t ap_open_from_device(const ap_device_keys* keys, const uint8_t* sealed, size_t sealed_size,
           const uint8_t* associated_data, size_t associated_data_size, ap_buffer* out_plaintext);
   size_t  ap_seal_to_device_overhead_bytes(void);
   Vlastní chyby (neshoda device_id) ap_last_error nenese – text vypíše volající sám. */
#include <stdio.h>
#include <string.h>

/* odesílatel: rec_* z ověřeného seznamu zařízení, realm a user_id = účet tohoto seznamu (texty
   zakončené nulou); aad sestaví obě strany stejně, např. "moje-schranka/1" || device_id odesílatele (32 B) */
ap_buffer owner = {0}, box = {0}, plain = {0};
int32_t rc = ap_verify_key_agreement_signature_for_account(rec_signing_key, 65, rec_key, 65, realm, user_id,
                                                           rec_signature, 64);
if (rc == AP_OK) rc = ap_fingerprint("device", rec_signing_key, 65, &owner);
if (rc == AP_OK && (owner.size != 32 || memcmp(owner.data, rec_device_id, 32) != 0)) rc = AP_VERIFICATION_FAILED;
if (rc == AP_OK) rc = ap_seal_to_device(frame, frame_size, aad, aad_size, rec_device_id, 32, rec_key, 65, &box);
if (rc != AP_OK) print_ap_error("seal");
/* box.size == frame_size + ap_seal_to_device_overhead_bytes() */

/* příjemce: keys je ap_device_keys* tohoto zařízení */
rc = ap_open_from_device(keys, box.data, box.size, aad, aad_size, &plain);
if (rc != AP_OK && rc != AP_DEVICE && rc != AP_INTERNAL) { /* box zahodit */ }
ap_buffer_free(&plain);                                  /* vynuluje */
ap_buffer_free(&box);
ap_buffer_free(&owner);
```

### Náhoda

Jednorázové klíče si jádro nebere samo: dostane port `RandomSource`. Výchozí (`nullptr`) je náhoda
systému. `QueuedRandomSource` vydává předem vložené bajty – jen pro testy a zlaté vektory.

### Log

S nastaveným `logger` píší automaty události katalogu ([ap_events.md](ap_events.md)):

| Automat | Události (kanál `ap.secure`) |
|---|---|
| `RelayChannelClient` | `relay_handshake_started`, `relay_handshake_completed`, `relay_handshake_failed` |
| `DeviceChannel` | `e2e_handshake_started`, `e2e_handshake_completed`, `e2e_handshake_failed`; `device_list_state_exchanged` (kanál `ap.identity`) |
| `RelayChannelServer` | žádné – relay píše `relay_handshake_rejected` (s uzlem a adresou klienta) sama podle `failure()` |

### Párování se závazkem (`pairing.h`, verze 2)

Čisté funkce bez I/O pro krátký kód (SAS) a QR nového zařízení. Celý průběh, formát QR a rozbor
hrozeb: [`../ap/pairing.md`](../ap/pairing.md). Vlákno: libovolné, souběžně; nic neblokuje.

| Funkce | Co dělá | Chyby |
|---|---|---|
| `pairingCommit(signing_key, key_agreement_key, nonce_b)` → `Result<PairingCommit>` | závazek B (32 B) | `Internal` |
| `verifyPairingCommit(commit, signing_key, key_agreement_key, nonce_b)` → `Status` | ověří odhalené `nonce_b` | `VerificationFailed` (nesedí – možný podvrh), `Internal` |
| `pairingSas(pairing_id, signing_key, key_agreement_key, user_public_key, nonce_a, nonce_b)` → `Result<std::string>` | 6 číslic `"042917"` | `Internal` |
| `pairingSasDigest(...)`, `pairingSasFromDigest(digest)` | mezikroky (pro testy a jiné jazyky) | – |
| `std::string pairingSasDisplay(std::string_view sas)` → `"042 917"` (jiný vstup než 6 číslic beze změny); `validPairingSas(text)` | zobrazení, kontrola tvaru | – |
| `pairingQrText(pairing_id, signing_key, key_agreement_key, user_public_key, commit)` → `Result<std::string>` | text QR `AP-PAIR:1:<32 hex>:<64 hex>` (107 znaků) | `Internal` |
| `pairingQrTag(...)`, `pairingQrTextFromTag(pairing_id, tag)` | mezikroky | – |
| `parsePairingQr(text)` → `Result<PairingQr{version, pairing_id, tag}>` | přísné čtení | `Format`, `Unsupported` (jiná verze) |
| `verifyPairingQr(text, pairing_id, signing_key, key_agreement_key, user_public_key, commit)` → `Status` | ověří naskenovaný QR proti žádosti | `Format`, `Unsupported`, `InvalidArgument` (QR jiné žádosti), `VerificationFailed` (podvrh) |

Typy: `PairingNonce` (32 B), `PairingId` (16 B), `PairingCommit` (= `crypto::Sha256Digest`);
konstanty `kPairingNonceSize`, `kPairingSasDigits` (6), `kPairingQrVersion` (1), `kPairingQrTextSize` (107).
Bezpečnost: SAS, nonce a text QR se nelogují; `nonce_*` musí být z kryptografického generátoru
(`RandomSource`).

<!-- doc-check
namespace doc = ithaca::ap::secure;
ithaca::crypto::P256PublicKey signing_key, key_agreement_key, user_public_key;
doc::PairingNonce nonce_a, nonce_b; doc::PairingId pairing_id; std::string scanned;
-->
```cpp
#include <ithaca/ap/secure/pairing.h>
using namespace ithaca;        // Result, Status, ErrorCode
using namespace ithaca::ap;    // secure::
Result<secure::PairingCommit> commit = secure::pairingCommit(signing_key, key_agreement_key, nonce_b);
Result<std::string> qr = secure::pairingQrText(pairing_id, signing_key, key_agreement_key, user_public_key, commit.value());
if (Status ok = secure::verifyPairingQr(scanned, pairing_id, signing_key, key_agreement_key, user_public_key, commit.value());
    ok.code == ErrorCode::VerificationFailed) { /* podvrh: žádost zamítnout */ }
Result<std::string> sas = secure::pairingSas(pairing_id, signing_key, key_agreement_key, user_public_key, nonce_a, nonce_b);
```

```python
import ithaca.ap.core as core
commit = core.pairing_commit(signing_key, key_agreement_key, nonce_b)
qr = core.pairing_qr_text(pairing_id, signing_key, key_agreement_key, user_public_key, commit)
core.verify_pairing_qr(qr, pairing_id, signing_key, key_agreement_key, user_public_key, commit)  # VerificationFailedError
sas = core.pairing_sas(pairing_id, signing_key, key_agreement_key, user_public_key, nonce_a, nonce_b)
parsed = core.parse_pairing_qr(qr)        # Record(version=1, pairing_id=b"...", tag=b"...")
```

### Podpisy vázané na účet (`signatures.h`, ap-ka/2 a ap-add-account/1)

Podpis dohodového klíče **ap-ka/2** říká „tento dohodový klíč patří zařízení `device_id` **v účtu
(`realm`, `user_id`)**“: záznam zařízení podepsaný pro jiný účet se v seznamu tohoto účtu neověří.
Od `AP_API_VERSION` 10800 je to jediný platný podpis dohodového klíče – seznam zařízení,
`wrapUserKey` i zapečetění pro zařízení přijmou jen ap-ka/2 pro účet příjemce. Starší podpis bez
účtu (ap-ka/1) říkal jen „patří zařízení `device_id`“, takže záznam zařízení by šel přenést do
seznamu cizího účtu; nepřijme se nikde (viz [Zastaralé funkce bez účtu](#zastaralé-funkce-bez-účtu-ap-ka1)).
Při párování nového zařízení B zařízení A po potvrzeném SAS podepíše
**uživatelským klíčem**, do kterého účtu B patří (**ap-add-account/1**). B podpis ověří veřejným
uživatelským klíčem (`user_public_key`), který dostalo v odpovědi relay na `device_add_confirm` a
který vstupuje do výpočtu SAS – shoda krátkého kódu na obou obrazovkách tedy potvrdila, že je
pravý. Teprve potom B podepíše ap-ka/2. `AP_API_VERSION` je číslo verze rozhraní knihovny
(`ithaca/ap/ap_c.h`: hlavní × 10000 + menší × 100 + oprava); „od 10800“ = od knihovny s touto verzí. Přesné bajty: [`ap-protocol.md`, kap. 3](../protocols/ap-protocol.md).
Vlákno: libovolné, souběžně; nic neblokuje kromě podpisu čipem (`DeviceKeys::sign`).

`realm` = `[a-z][a-z0-9-]{0,31}`, `user_id` = `"u_"` + 32 hex malými (tvar ze seznamu zařízení).

| Funkce | Co dělá | Chyby |
|---|---|---|
| `keyAgreementSignatureInputForAccount(device_id, key_agreement_key, realm, user_id)` → `Result<std::vector<uint8_t>>` | přesné bajty ap-ka/2 | `InvalidArgument` (`realm`, `user_id`) |
| `signKeyAgreementKeyForAccount(DeviceKeys&, realm, user_id)` → `Result<P256Signature>` | podpis vlastního dohodového klíče pro účet | `InvalidArgument`, `Device`, `Internal` |
| `verifyKeyAgreementSignatureForAccount(signing_key, key_agreement_key, realm, user_id, signature)` → `Status` | ověření záznamu zařízení pro účet | `VerificationFailed` (neplatí, i ap-ka/1 nebo jiný účet), `InvalidArgument` (klíč není bod, `realm`, `user_id`), `Internal` |
| `addAccountSignatureInput(binding, realm, user_id)` → `Result<std::vector<uint8_t>>` | přesné bajty ap-add-account/1 | `InvalidArgument` |
| `signAddAccount(user_private_key, binding, realm, user_id)` → `Result<P256Signature>` | podpis účtu uživatelským klíčem (32 B skalár) – zařízení A | `InvalidArgument` (klíč, `realm`, `user_id`), `Internal` |
| `verifyAddAccount(user_public_key, binding, realm, user_id, signature)` → `Status` | ověření na zařízení B | `VerificationFailed`, `InvalidArgument`, `Internal` |
| `wrapUserKey(user_private_key, realm, user_id, signing_key, key_agreement_key, signature[, random])` → `Result<std::vector<uint8_t>>` (`secret_wrap.h`) | ověří ap-ka/2 příjemce pro účet a obalí mu uživatelský klíč (113 B) | `VerificationFailed` (podpis neplatí pro účet), `InvalidArgument`, `Internal` |

`AddAccountBinding{secure::PairingId pairing_id (16 B), secure::PairingNonce nonce_a (32 B),
secure::PairingNonce nonce_b (32 B), crypto::P256PublicKey signing_key (65 B), crypto::P256PublicKey
key_agreement_key (65 B)}` – údaje párování; klíče jsou **nového** zařízení B (`DeviceKeys::signingPublicKey()`,
`keyAgreementPublicKey()`). B je vyplní z vlastního stavu (`nonce_a` z výzvy `device_add_challenged`), ze
zprávy bere jen `realm` a `user_id`. Typy: `PairingId`, `PairingNonce` z `ithaca/ap/secure/pairing.h`
(signatures.h ji vkládá), `crypto::P256PublicKey`, `crypto::P256Signature` z `ithaca/crypto/p256.h`;
`user_private_key` je `crypto::ByteView` na 32 B skalár; `crypto::DeviceKeys` (port klíčů zařízení,
v testu `crypto::SoftwareDeviceKeys`) je v `ithaca/crypto/device_keys.h`. Klíče a podpis ze záznamu
zařízení jsou pole bajtů (`std::array<uint8_t, 65>` / `<uint8_t, 64>`); z bajtů ze sítě se zkopírují
(`std::copy`) po kontrole délky. Chyba `Device` = selhal čip s klíči zařízení (smí se zopakovat).
`Result`/`Status` (`ithaca/core/result.h`; `ok()`, `value()`, `error().code`, u `Status` přímo
`code`; `Status` je typ chyby, takže `return status;` i `return result.error();` vrátí chybu jako
libovolný `Result<T>`): [společný oddíl primitiv](crypto.md#společné-pro-všechna-primitiva-výsledek-chyby-bajty-tajemství).
**Python:** podpis vlastního klíče pro účet dává `DeviceKeys.describe_for_account(realm, user_id)`
(pole `key_agreement_signature`), ověření `primitives.verify_key_agreement_signature_for_account`;
`wrapUserKey` Python ani C API nemají (uživatelský klíč obaluje automat řídicího spojení sám).
Logování: funkce nic nelogují, výsledek loguje volající.

<!-- doc-check
namespace doc = ithaca::ap::secure;
ithaca::crypto::DeviceKeys& keys = *static_cast<ithaca::crypto::DeviceKeys*>(nullptr);
ithaca::crypto::P256PublicKey peer_signing_key, peer_key_agreement_key, user_public_key;
ithaca::crypto::P256Signature peer_signature, received_signature;
ithaca::crypto::ByteView user_private_key;
doc::PairingId pairing_id; doc::PairingNonce nonce_a, nonce_b;
std::string realm, user_id;
-->
```cpp
#include <ithaca/ap/secure/secret_wrap.h>
#include <ithaca/ap/secure/signatures.h>
using namespace ithaca;        // Result, Status, ErrorCode
using namespace ithaca::ap;    // secure::

// Záznam vlastního zařízení do seznamu účtu (realm, user_id):
Result<crypto::P256Signature> mine = secure::signKeyAgreementKeyForAccount(keys, realm, user_id);

// Záznam cizího zařízení ze seznamu účtu – ověřit dřív, než se na jeho klíč cokoli zapečetí:
if (Status ok = secure::verifyKeyAgreementSignatureForAccount(peer_signing_key, peer_key_agreement_key, realm,
                                                              user_id, peer_signature);
    !ok.ok()) { /* záznam odmítnout */ }

// Obalit uživatelský klíč pro zařízení účtu (ap-ka/2 příjemce ověří sama; jinak VerificationFailed, nic neobalí):
Result<std::vector<uint8_t>> wrapped = secure::wrapUserKey(user_private_key, realm, user_id, peer_signing_key,
                                                           peer_key_agreement_key, peer_signature);

// Párování: A podepíše účet pro B, B ověří z vlastního stavu.
secure::AddAccountBinding binding{pairing_id, nonce_a, nonce_b, keys.signingPublicKey(), keys.keyAgreementPublicKey()};
Result<crypto::P256Signature> account = secure::signAddAccount(user_private_key, binding, realm, user_id);   // A
Status valid = secure::verifyAddAccount(user_public_key, binding, realm, user_id, received_signature);       // B
```

```python
from ithaca import ap
from ithaca.ap import primitives
import ithaca.ap.core as core

keys = core.DeviceKeys.generate()
info = keys.describe_for_account("ap", "u_0123456789abcdef0123456789abcdef")   # Record s bytes: device_id,
                                                  # signing_key, key_agreement_key, key_agreement_signature (ap-ka/2)
primitives.verify_key_agreement_signature_for_account(info.signing_key, info.key_agreement_key, "ap",
                                                      "u_0123456789abcdef0123456789abcdef", info.key_agreement_signature)
# Párování (bytes): A podepíše, B ověří (ap.VerificationFailedError = odmítnout, nic nepodepisovat).
# user_private_key (32 B) = klíč uživatele z profilu účtu na A; user_public_key (65 B) = klíč, který B
# dostalo od relay v device_add_confirm a ověřilo shodou SAS. Jen v testu je
# nahradí identita zařízení: test = core.DeviceKeys.generate()
#   user_private_key = test.serialize_for_tests()[:32]; user_public_key = test.describe().signing_key
# pairing_id 16 B, nonce_a a nonce_b 32 B (bytes, např. os.urandom v testu).
signature = primitives.sign_add_account(user_private_key, pairing_id, nonce_a, nonce_b, info.signing_key,
                                        info.key_agreement_key, "ap", "u_0123456789abcdef0123456789abcdef")
primitives.verify_add_account(user_public_key, pairing_id, nonce_a, nonce_b, info.signing_key,
                              info.key_agreement_key, "ap", "u_0123456789abcdef0123456789abcdef", signature)
```

C (od `AP_API_VERSION` 10700): `ap_device_keys_describe_for_account(keys, realm, user_id, &json)`,
`ap_verify_key_agreement_signature_for_account(signing_key, 65, key_agreement_key, 65, realm, user_id, signature, 64)`,
`ap_sign_add_account(user_private_key, 32, pairing_id, 16, nonce_a, 32, nonce_b, 32, signing_key, 65, key_agreement_key, 65, realm, user_id, &signature)`,
`ap_verify_add_account(user_public_key, 65, pairing_id, 16, nonce_a, 32, nonce_b, 32, signing_key, 65, key_agreement_key, 65, realm, user_id, signature, 64)`;
`realm` a `user_id` jsou texty zakončené nulou. Viz [`ap_c.md`](ap_c.md#primitiva).

<!-- doc-check
const ap_device_keys* keys; const uint8_t* user_public_key; const uint8_t* pairing_id;
const uint8_t* nonce_a; const uint8_t* nonce_b; const uint8_t* b_signing_key; const uint8_t* b_key;
const uint8_t* signature; const char* realm; const char* user_id;
-->
```c
#include <ithaca/ap/ap_c.h>
ap_buffer described = {0};
int32_t rc = ap_device_keys_describe_for_account(keys, realm, user_id, &described);   /* JSON, ap-ka/2 */
ap_buffer_free(&described);
/* B: údaje párování z vlastního stavu, ze zprávy jen realm a user_id */
rc = ap_verify_add_account(user_public_key, 65, pairing_id, 16, nonce_a, 32, nonce_b, 32, b_signing_key, 65, b_key, 65,
                           realm, user_id, signature, 64);
if (rc == AP_VERIFICATION_FAILED) { /* párování ukončit, nic nepodepisovat */ }
```

### Zastaralé funkce bez účtu (ap-ka/1)

Od `AP_API_VERSION` 10800 platí jen podpis vázaný na účet. Funkce bez účtu zůstaly, aby starý kód
šel přeložit. **Ověření a obalení bez účtu vždy selže** stejnou chybou jako neplatný podpis (starý
podpis od neplatného rozlišit nejde). Podpis a vstupní bajty bez účtu se dál vyrobí, ale takový
podpis nikde neprojde; popis klíčů bez účtu podpis už nevrací.

| Zastaralé | Chování od 10800 | Náhrada |
|---|---|---|
| `verifyKeyAgreementSignature(signing_key, key_agreement_key, signature)` | vždy `VerificationFailed` | `verifyKeyAgreementSignatureForAccount(…, realm, user_id, signature)` |
| C `ap_verify_key_agreement_signature`, Python `primitives.verify_key_agreement_signature` | vždy `AP_VERIFICATION_FAILED` / `ap.VerificationFailedError` | `ap_verify_key_agreement_signature_for_account`, `verify_key_agreement_signature_for_account` |
| `wrapUserKey(user_private_key, user_id, …)` (bez `realm`) | nic neobalí: vždy `VerificationFailed` (klíč jiné délky než 32 B `InvalidArgument`) | `wrapUserKey(user_private_key, realm, user_id, …)` |
| `signKeyAgreementKey(keys)`, `keyAgreementSignatureInput(…)` | podepíší / vrátí bajty ap-ka/1, který se nikde nepřijme | `signKeyAgreementKeyForAccount`, `keyAgreementSignatureInputForAccount` |
| C `ap_device_keys_describe`, Python `DeviceKeys.describe()` | JSON / záznam bez `key_agreement_signature` | `ap_device_keys_describe_for_account`, `describe_for_account(realm, user_id)` |

Uložený seznam zařízení z dřívější verze, jehož záznam nese ap-ka/1, se už nepřijme (pravidla
přijetí `invalid`) a na takový záznam se nic nezapečetí ani neobalí (`VerificationFailed`). Zařízení
musí aktualizovat knihovnu a projít přidáním znovu ([`pairing.md`, kap. 3a](../ap/pairing.md)).

## Chyby

| Kód | Kdy |
|---|---|
| `InvalidArgument` | chybná konfigurace (chybí `device_keys`, `device_list`, špatné `protocol_versions`, délka klíče), volání ve špatném stavu (zavřený automat, data před ověřením), prázdná nebo příliš dlouhá zpráva |
| `Format` | délka zprávy handshaku nebo rámce mimo meze; vadný tvar rámce u `decode…` |
| `VerificationFailed` | neplatná značka, podpis, kontroly ověřovacího rámce, seznam protějšku; `DeviceChannel::create` s protějškem = toto zařízení; `unwrapUserKey` při neshodě klíče; `key_agreement_signature` příjemce neplatí pro účet (`wrapUserKey`, `verifyKeyAgreementSignatureForAccount`); vždy u zastaralých funkcí bez účtu |
| `Timeout` | protějšek nebyl ověřen do 30 s |
| `Busy` | držený seznam zařízení se změnil mezi ohlášením stavu a porovnáním – spojení otevřít znovu |
| `Internal` | selhání kryptografické knihovny, vyčerpaná `QueuedRandomSource` |

## Příklad

Překládaný příklad: `tests/ap/secure/example_ap_secure.cpp` (ap obal mezi dvěma
zařízeními je v příkladu vrstvy identity).

```cpp
#include <ithaca/ap/secure/relay_channel.h>
#include <ithaca/crypto/software_device_keys.h>
#include <ithaca/crypto/x25519.h>

using namespace ithaca;
using namespace ithaca::ap::secure;

auto device_keys = crypto::SoftwareDeviceKeys::generate().take();   // v provozu čip
const crypto::X25519KeyPair service = crypto::x25519GenerateKeyPair().take();

RelayChannelClient::Config client_config;
client_config.service_key = service.public_key;   // z odpovědi `compat`
client_config.device_keys = device_keys.get();
auto client = RelayChannelClient::create(client_config, /*now_ms=*/0).take();

RelayChannelServer::Config server_config;
server_config.service_private_key = service.private_key.view();
auto server = RelayChannelServer::create(server_config, 0).take();

// Bajty mezi automaty přenáší volající (tady přímo, v provozu síť).
server->receive(client->takeOutput(), 10);   // zpráva 1
client->receive(server->takeOutput(), 20);   // zpráva 2 -> zařízení podepíše handshake
server->receive(client->takeOutput(), 30);   // ověřovací rámec
// client->state() == ChannelState::Open, server->deviceId() je ověřené id zařízení

const std::vector<uint8_t> message = {0xA0};
client->sendMessage(message);
server->receive(client->takeOutput(), 40);
const std::vector<std::vector<uint8_t>> received = server->takeMessages();
```

## Testy

Všechny testy porovnávají se zlatými vektory z `tests/fixtures/ap/` **bajt po bajtu**.

| Test | Co ověřuje |
|---|---|
| `test_ap_secure_noise` | veřejné vektory Noise NN a NK (`noise-public.json`); zprávy handshaku, hash, klíče směrů a všechny rámce z `noise-nk.json` a `noise-nn.json`; vektor výměny klíče po 65 536 rámcích; pozměněné zprávy, jiný prolog, jiný klíč služby, přehrání |
| `test_ap_secure_frame` | délkový prefix, skládání z proudu po kouscích, meze 1–65 519 a 17–65 535 bajtů |
| `test_ap_secure_auth_frame` | zlaté bajty ověřovacích rámců, všech 8 případů `auth_frame_checks`, přednost dřívější kontroly, vadné tvary, rámec stavu seznamu |
| `test_ap_secure_fingerprint` | `fingerprints.json` (otisky, zobrazení, párovací kód), `handshake-signatures.json`, `key-agreement-signature.json` včetně záporných |
| `test_ap_secure_account_signatures` | `key-agreement-signature-account.json` a `add-account-signature.json` včetně záporných; každá změna údajů párování podpis zneplatní; tvar `realm` a `user_id`; kontexty uživatelského klíče nejsou předponou jeden druhého |
| `test_ap_secure_secret_wrap` | `secret-wrap.json` (obal, soubor s uživatelským klíčem, záporné případy), kontrola `user_public_key`, kontrola podpisu dohodového klíče, meze, port náhody |
| `test_ap_secure_relay_channel` | automaty obou stran dají přesně bajty z `noise-nk.json`; úplný handshake s náhodnými klíči po bajtech; posloupnost logu proti zlatým zprávám; záporné případy obou stran (pozměněný bajt, přehrání, délky, časová mez, vadný podpis, verze) |
| `test_ap_secure_device_channel` | automaty obou stran dají přesně bajty z `noise-nn.json` včetně výměny seznamu; posloupnost logu; svázání `application` v prologu; meziúčtová relace (`same_account = false`) bez odeslání `ListState`/`PeerList`; `peer_unknown`, `list_fork`, `list_rejected`, `signature_invalid`, `peer_mismatch`, `peer_is_self`, `decrypt_failed`, `message_length`, časová mez (`timeout`) |
| `test_ap_secure_seal` | `seal-to-device.json` (zapečetění 0 B, 1 B, 100 B bajtově shodné s referencí Pythonu; pět záporných: pozměněná značka, jiná AAD, jiný příjemce, verze 2, neplatný bod), rezie 82 B pro 0 B, 1 B a 32768 − 82 B, nový jednorázový klíč, meze |
| `test_ap_secure_primitives_vectors` | konformita C++ = Python: Base32, Crockford, Base45, SHA-256 (i po částech), BLAKE2b, HMAC-SHA1/512 a Argon2id proti `primitives.json` (nezávislé implementace Pythonu: `base64`, `hashlib`, `hmac`, `cryptography`) |
| `test_ap_secure_example` | příklad z této stránky |

## Hooky

Žádné. Automaty nemají zpětná volání; stav se čte (`state()`, `failure()`), výstupy se vyzvedávají.

## Co zatím chybí

- Rozvrh obnovy spojení, keepalive a skutečná síť – vrstva L1 (`transport`).
- Klíče médií a obálky zpráv – přijdou s řezy R5 a R6.
- Polouzavření ap obalu (zavírací rámec končí oba směry).
- Skutečný čip: port `DeviceKeys` má zatím jen softwarovou implementaci.
