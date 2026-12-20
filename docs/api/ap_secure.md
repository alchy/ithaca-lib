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
- **Podpisy s kontextem**: podpis handshaku (`ap/1 relay`, `ap/1 e2e`) a podpis dohodového
  klíče (`ap-ka/1`).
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
| `ithaca/ap/secure/signatures.h` | `handshakeSignatureInput`, `keyAgreementSignatureInput`, `signKeyAgreementKey`, `verifyKeyAgreementSignature` |
| `ithaca/ap/secure/noise.h` | `NoisePattern`, `NoiseCipher`, `NoiseTransport`, `NoiseHandshake` |
| `ithaca/ap/secure/frame.h` | `encodeFrame`, `FrameAssembler`, `FrameCipher` |
| `ithaca/ap/secure/auth_frame.h` | `AuthFrame`, `encodeAuthFrame`, `decodeAuthFrame`, `checkAuthFrame`, `ListState`, `encodeListStateFrame`, `decodeListStateFrame` |
| `ithaca/ap/secure/device_list_port.h` | port `DeviceListPort` (seznam zařízení pro ap obal) |
| `ithaca/ap/secure/relay_channel.h` | `RelayChannelClient`, `RelayChannelServer` |
| `ithaca/ap/secure/device_channel.h` | `DeviceChannel` |
| `ithaca/ap/secure/secret_wrap.h` | `wrapSecret`, `unwrapSecret`, `wrapUserKey`, `unwrapUserKey` |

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

### Obalení tajemství

`wrapUserKey` obaluje jen na dohodový klíč, jehož `key_agreement_signature` platí (ověří sám).
`unwrapUserKey` po rozbalení ověří, že veřejný klíč k rozbalenému skaláru je `user_public_key`,
který zařízení zná z párovacího kódu. Bez této kontroly by relay (zná dohodový klíč zařízení)
uměla podstrčit vlastní uživatelský klíč – obal sám neříká, kdo ho vyrobil. Uživatelský klíč se
proto rozbaluje **jen** touto funkcí, nikdy obecnou `unwrapSecret`.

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
| `pairingSasDisplay(sas)` → `"042 917"`; `validPairingSas(text)` | zobrazení, kontrola tvaru | – |
| `pairingQrText(pairing_id, signing_key, key_agreement_key, user_public_key, commit)` → `Result<std::string>` | text QR `AP-PAIR:1:<32 hex>:<64 hex>` (107 znaků) | `Internal` |
| `pairingQrTag(...)`, `pairingQrTextFromTag(pairing_id, tag)` | mezikroky | – |
| `parsePairingQr(text)` → `Result<PairingQr{version, pairing_id, tag}>` | přísné čtení | `Format`, `Unsupported` (jiná verze) |
| `verifyPairingQr(text, pairing_id, signing_key, key_agreement_key, user_public_key, commit)` → `Status` | ověří naskenovaný QR proti žádosti | `Format`, `Unsupported`, `InvalidArgument` (QR jiné žádosti), `VerificationFailed` (podvrh) |

Typy: `PairingNonce` (32 B), `PairingId` (16 B), `PairingCommit` (= `crypto::Sha256Digest`);
konstanty `kPairingNonceSize`, `kPairingSasDigits` (6), `kPairingQrVersion` (1), `kPairingQrTextSize` (107).
Bezpečnost: SAS, nonce a text QR se nelogují; `nonce_*` musí být z kryptografického generátoru
(`RandomSource`).

```cpp
#include <ithaca/ap/secure/pairing.h>
using namespace ithaca::ap;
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

## Chyby

| Kód | Kdy |
|---|---|
| `InvalidArgument` | chybná konfigurace (chybí `device_keys`, `device_list`, špatné `protocol_versions`, délka klíče), volání ve špatném stavu (zavřený automat, data před ověřením), prázdná nebo příliš dlouhá zpráva |
| `Format` | délka zprávy handshaku nebo rámce mimo meze; vadný tvar rámce u `decode…` |
| `VerificationFailed` | neplatná značka, podpis, kontroly ověřovacího rámce, seznam protějšku; `DeviceChannel::create` s protějškem = toto zařízení; `unwrapUserKey` při neshodě klíče |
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
| `test_ap_secure_secret_wrap` | `secret-wrap.json` (obal, soubor s uživatelským klíčem, záporné případy), kontrola `user_public_key`, kontrola podpisu dohodového klíče, meze, port náhody |
| `test_ap_secure_relay_channel` | automaty obou stran dají přesně bajty z `noise-nk.json`; úplný handshake s náhodnými klíči po bajtech; posloupnost logu proti zlatým zprávám; záporné případy obou stran (pozměněný bajt, přehrání, délky, časová mez, vadný podpis, verze) |
| `test_ap_secure_device_channel` | automaty obou stran dají přesně bajty z `noise-nn.json` včetně výměny seznamu; posloupnost logu; svázání `application` v prologu; meziúčtová relace (`same_account = false`) bez odeslání `ListState`/`PeerList`; `peer_unknown`, `list_fork`, `list_rejected`, `signature_invalid`, `peer_mismatch`, `peer_is_self`, `decrypt_failed`, `message_length`, časová mez (`timeout`) |
| `test_ap_secure_example` | příklad z této stránky |

## Hooky

Žádné. Automaty nemají zpětná volání; stav se čte (`state()`, `failure()`), výstupy se vyzvedávají.

## Co zatím chybí

- Rozvrh obnovy spojení, keepalive a skutečná síť – vrstva L1 (`transport`).
- Klíče médií a obálky zpráv – přijdou s řezy R5 a R6.
- Polouzavření ap obalu (zavírací rámec končí oba směry).
- Skutečný čip: port `DeviceKeys` má zatím jen softwarovou implementaci.
