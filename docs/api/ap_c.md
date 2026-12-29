# `ap_c` – ploché C API a sdílená knihovna `ap` (komponenta `ap_c`)

Cíl CMake `ithaca::ap_shared` (sdílená knihovna `ap.dll` / `libap.so` /
`libap.dylib`). Staví se jen s volbou `ITHACA_LIB_WITH_AP=ON`. Jediná hlavička:
`include/ithaca/ap/ap_c.h`.

## Účel

Jádro protokolu ap pro jiné jazyky (zákon 8: knihovna jde snadno použít z Pythonu). Sdílená
knihovna obsahuje vrstvy L2, L4 a L5 ([`ap_secure`](ap_secure.md),
[`ap_identity`](ap_identity.md), [`ap_control`](ap_control.md)), kodér logu
([`ap_events`](ap_events.md)), transport L1 a spojení nad sítí
([`ap_transport`](ap_transport.md), [`ap_connection`](ap_connection.md), `net`)
a mbedTLS; navenek vystavuje **jen funkce z `ap_c.h`**.
Nad ní stojí balíček Pythonu [`ithaca.ap`](ap_python.md).

Rozhraní pokrývá: automat zařízení (`ap_client_*`), automat relay (`ap_server_*`), relaci
mezi zařízeními nad datovou nohou (`ap_session_*`), kodér
událostí logu, otisky a párovací kód, softwarové klíče zařízení, klíč služby a čtení front
(události, příkazy, log, otevřené zprávy) – to vše **bez sítě a hodin** – a totéž
**nad skutečnou sítí**: dotaz `compat` (`ap_relay_compat`), řídicí spojení
(`ap_connection_*`) a relaci nad datovou nohou (`ap_session_connection_*`). **Fasáda**
([`ap_device`](ap_device.md)): zařízení s profilem na disku (`ap_device_*`) a jeho relace
(`ap_device_session_*`) – to je rozhraní pro aplikace; vše ostatní zůstává pro relay, testy a nástroje.
Volba `default_realm` v `ap_device_open` určuje realm nového profilu (volí aplikace; bez ní vychozí realm knihovny `ap`). Volba `client_role_applications` v `ap_device_open` určuje aplikace, jejichž příchozí relace
zařízení s rolí `client` přijme (výchozí žádné; knihovna sama žádné jméno aplikace nezná).

**Verze.** Rozhraní `ap_*` začíná řadou **1.0.0**; dnes `AP_API_VERSION` = **`11500`** (10100: relace s probuzením, primitiva, verze 2 řídicích zpráv a typovaný
důvod spojení – [Obsah verze 10100](#obsah-verze-10100); 10200: potvrzení krátkého kódu a
`require_pairing_commitment` – [Obsah verze 10200](#obsah-verze-10200); 10300 a 10400: klíč vlastního účtu, seznam zařízení – [Obsah verze 10300](#obsah-verze-10300); 10500: řídicí zprávy verze 3 – [Obsah verze 10500](#obsah-verze-10500); 10600: shoda jmen zařízení – [Obsah verze 10600](#obsah-verze-10600); 10700: podpisy vázané na účet – [Obsah verze 10700](#obsah-verze-10700); 10800: záznam zařízení platí jen pro svůj účet, přidání zařízení ve verzi 4 – [Obsah verze 10800](#obsah-verze-10800); 10900: `retry_after` z odmítnutého spojení – [Obsah verze 10900](#obsah-verze-10900); 11000–11300: `peer_user_id` v pozvánkách, ukončení přidání při konci spojení, `detail` v `device_add_ended`, `pairing_signature_invalid`; 11400: PBKDF2-HMAC-SHA256/512, klíče v `ap_device_devices` a sdílená stráž `ap_device_keys_callbacks` – [Obsah verze 11400](#obsah-verze-11400); 11500: výchozí protokol v4 a `require_pairing_commitment = true`, nová C ABI primitiva Crockford bit-stream, `ap_sha256`, `ap_hmac_sha256`, stránkové/chunkované AEAD `ap_aead_*`, UTF-8/NFC, `ap_sanitize_filename` a odstranění mrtvé `ap_verify_key_agreement_signature` – [Obsah verze 11500](#obsah-verze-11500)). Funkci označenou „od N“
volejte jen po kontrole `ap_api_version() >= N`.
Funkce konkrétních koncových aplikací (vzdálená správa, chat aj.) v této hlavičce nejsou;
aplikace je může přidat do vlastní sdílené knihovny jako rozšíření níže. Volající přijme knihovnu
se stejným hlavním číslem a aspoň svou verzí (Python `ithaca.ap` to kontroluje).

**Rozšíření v jiné sdílené knihovně** (`include/ithaca/ap/ap_c_extension.h`): aplikace přeloží
zdroje C API (cíl `ithaca::ap_c`, objektová knihovna) spolu se svými funkcemi do vlastní sdílené
knihovny (objekty `ithaca_ap_c`; nic z SSH). Ta exportuje všechna `ap_*` i funkce aplikace; rozšíření dostane `Device` za
`ap_device*` (`deviceOf`), chyby a buffery stejné jako `ap_*` (`guardedCall`, `giveJson`, …) a
vazbu `linkOf`: zavislý objekt se v ní zaregistruje a `ap_device_free` ho zavře dřív, než zařízení
zanikne.

Rozšíření, které otevírá `Device` samo a přijímá klíče zařízení z HW úložiště, použije
`c_extension::makeCallbackDeviceKeys` – stejný adaptér, jaký má `ap_device_open_with_keys`:

```cpp
#include <ithaca/ap/ap_c_extension.h>   // vklada ap_c.h, device.h, core/result.h

struct app_handle { std::unique_ptr<ithaca::ap::device::Device> device; };   // typ aplikace

extern "C" int32_t app_open(const char* profile, const ap_device_keys_callbacks* keys, app_handle** out) {
    // guardedCall: telo vraci ithaca::Status; vysledek prevede na AP_* a text pro ap_last_error,
    // zadna vyjimka neprojde (zachycena = AP_INTERNAL).
    return ithaca::ap::c_extension::guardedCall([&]() -> ithaca::Status {
        if (out == nullptr) return ithaca::makeError(ithaca::ErrorCode::InvalidArgument, "out is NULL");
        *out = nullptr;
        ithaca::ap::device::Device::Options options;
        options.directory = profile != nullptr ? profile : "";
        std::function<void()> arm;   // ozbroji destroy(user_data) az po uspesnem otevreni
        if (keys != nullptr) {
            std::string store_name;
            auto adapter = ithaca::ap::c_extension::makeCallbackDeviceKeys(keys, store_name, arm);
            if (!adapter.ok()) return adapter.error();   // InvalidArgument / Device; destroy se nevola
            options.device_keys = adapter.take();
            options.external_key_store_name = store_name;
        }
        auto device = ithaca::ap::device::Device::open(std::move(options));
        if (!device.ok()) return device.error();          // destroy se nevola, user_data uklidi volajici
        auto handle = std::make_unique<app_handle>();
        handle->device = device.take();
        if (arm) arm();                                   // od ted vola destroy knihovna (pri zaniku klicu, jednou)
        // vyjimka pred arm() (napr. make_unique) = destroy se nezavola, user_data uklidi volajici
        *out = handle.release();                          // uvolni app_free - vlastni funkce aplikace
        return ithaca::okStatus();
    });
}
```

| Parametr | Význam |
|---|---|
| `callbacks` | tabulka `ap_device_keys_callbacks` (povinné `signing_public_key`, `agreement_public_key`, `sign`, `agree`); kopíruje se |
| `out_key_store_name` | jméno z `key_store_name`, jinak `"external"` |
| `out_arm` | funkce, která adaptér „ozbrojí“: `destroy(user_data)` se zavolá při zániku adaptéru jen po `out_arm()`, právě jednou |

Pomocné typy příkladu: `template <class Body> int32_t guardedCall(Body&& body) noexcept` – `body()`
vrací `ithaca::Status` (= `ithaca::Error`), výsledek převede na `AP_*` a text uloží pro
`ap_last_error`. `Result<T>`: `ok()`, `error()`, `value()`, `take()` (přesune hodnotu ven);
`ithaca::okStatus()`, `ithaca::makeError(code, text)` – vše v [core](core.md).
`Device::open(Options)` vrací `Result<std::unique_ptr<Device>>`. Python balíček a knihovna jdou
vždy spolu (stejný build); `wake()` je v obou od `AP_API_VERSION` 10100. `Device::Options::device_keys`
je `std::shared_ptr<crypto::DeviceKeys>` (přesně to, co adaptér vrací). `destroy(user_data)` se
zavolá synchronně ve vlákně, které uvolní poslední odkaz na klíče – nejpozději v
`ap_device_free` / `ap_device_session_free` posledního z nich.

Tabulka zpětných volání (z `ap_c.h`; každé vrací `AP_OK` = 0 při úspěchu):

```c
typedef struct ap_device_keys_callbacks {
    int32_t (*signing_public_key)(void* user_data, uint8_t* out_key, size_t out_capacity);   /* 65 B SEC1 */
    int32_t (*agreement_public_key)(void* user_data, uint8_t* out_key, size_t out_capacity); /* 65 B SEC1 */
    int32_t (*sign)(void* user_data, const uint8_t* message, size_t message_size,
                    uint8_t* out_sig, size_t out_capacity);                    /* ECDSA P-256, r||s 64 B */
    int32_t (*agree)(void* user_data, const uint8_t* peer_public_key, size_t peer_key_size,
                     uint8_t* out_secret, size_t out_capacity);                /* ECDH, X 32 B */
    const char* (*key_store_name)(void* user_data);   /* volitelne; NULL = "external" */
    void* user_data;
    void (*destroy)(void* user_data);                 /* volitelne */
    int32_t (*delete_keys)(void* user_data);          /* volitelne; NULL = AP_UNSUPPORTED */
} ap_device_keys_callbacks;
```

Signatura: `Result<std::shared_ptr<crypto::DeviceKeys>> makeCallbackDeviceKeys(const ap_device_keys_callbacks* callbacks, std::string& out_key_store_name, std::function<void()>& out_arm);`
Chyby: `InvalidArgument` (NULL, chybí povinné volání, neplatný veřejný klíč P-256), `Device`
(zpětné volání vrátilo chybu). Vlákna: funkce i adaptér smí volat libovolné vlákno; zpětná volání
`sign` / `agree` pak volá to vlákno, které klíče zrovna používá (vlákno služby nebo spojení), takže
`user_data` musí snést volání z více vláken. `user_data` musí žít, dokud knihovna nezavolá
`destroy` (po `out_arm`), jinak do konce používání klíčů. Python tuto funkci nepotřebuje – má stejný
adaptér přes `ap_device_keys_from_callbacks` / `ap.HardwareKeys` ([ap_python](ap_python.md)).

**Typ `ap_buffer` a `ap_device_keys_callbacks` bez `ap_c.h`:** knihovna s vlastním C ABI (např. enkláva) vloží jen
`ithaca/core/c_buffer.h` ([core](core.md)) a pro externí klíče `ithaca/crypto/c_device_keys.h`
([crypto](crypto.md#callback-devicekeys-ve-statické-knihovně-c_device_keysh)). Typy jsou totožné;
všechny hlavičky smí být v jednom překladu v libovolném pořadí (sdílené stráže
`ITHACA_AP_BUFFER_DEFINED` a `ITHACA_AP_DEVICE_KEYS_CALLBACKS_DEFINED`).

**Sdílený Python CFFI loader (`ithaca._cffi_loader`):** vyhledání hlavičky a sdílené knihovny,
extrakce `cdef` mezi značkami i uvolňování bufferů sdílí `ithaca.ap._native` i `ithaca.gui._native`
ze společného modulu `python/ithaca/_cffi_loader.py` (komponenta `python-core`), který mohou přímo
využívat i nadstavbové Python balíčky.
## Pravidla rozhraní

- **Každá funkce vrací kód chyby** (`AP_OK` = 0; hodnoty shodné s `ithaca::ErrorCode`). Text
  poslední chyby vlákna dá `ap_last_error`. Přes hranici nejde žádná výjimka.
- **Objekty jsou neprůhledné ukazatele** (`ap_client`, `ap_server`, `ap_session`,
  `ap_device_keys`, `ap_connection`, `ap_session_connection`);
  uvolňuje je `*_free` (NULL je dovolený).
- **Paměť vrácená knihovnou** je vždy `ap_buffer {data, size}`; uvolňuje ji
  `ap_buffer_free`, která obsah před uvolněním bezpečně vynuluje (`crypto::secureZero`). Při chybě
  zůstane buffer `{NULL, 0}`.
- Bajty se předávají jako (ukazatel, délka), texty jako UTF-8 ukončené nulou. Předání
  `(NULL, size > 0)` je vždy chyba `AP_INVALID_ARGUMENT` (prázdný vstup je `(NULL, 0)` nebo
  `(ptr, 0)`).
- **Složené hodnoty jdou jako JSON** v UTF-8; bajty jsou v něm **hex malými písmeny**. Neznámý
  klíč ve vstupním JSON je chyba (`AP_INVALID_ARGUMENT`).
- **Čas se předává** (`now_ms` = milisekundy od epochy UTC). Automaty (`ap_client_*`,
  `ap_server_*`, `ap_session_*`) nemají hodiny, sokety ani vlákna; bajty nosí volající
  (`receive` / `take_output`).
- Jeden objekt patří jednomu vláknu; různé objekty smějí běžet na různých vláknech.
- **Výjimka: funkce nad sítí** (`ap_relay_compat`, `ap_connection_*`,
  `ap_session_connection_*`). Ty síť, systémové hodiny i vlákno mají: každé spojení vede
  vlastní vlákno knihovny, funkce smí volat víc vláken zároveň (kromě `*_free`) a události se
  čtou s čekáním (`timeout_ms`: 0 = nečeká, < 0 = bez meze). Z vlákna knihovny se do volajícího
  nic nevolá.
- **Verze:** `AP_API_VERSION` = hlavní × 10000 + menší × 100 + oprava (dnes `11500`; viz přehledy verzí `10100` až `11500` níže);
  `ap_api_version()` vrací verzi přeložené knihovny. Hlavní číslo roste při změně, která
  rozbije stávající volání; verze 1.1.0 jen přidává (relace, `…_at`, `offer_notification`),
  verze 1.2.0 jen přidává funkce nad sítí. **Pozor:** štítky „1.1.0“ – „1.3.0“ u skupin funkcí
v tabulce níže jsou starší označení skupin a hodnotě `AP_API_VERSION` neodpovídají (ta byla do
těchto doplňků `10000`). Nové funkce jsou proto označené přímo číslem `AP_API_VERSION`, od
kterého existují (např. „od 10100“); volající to kontroluje `ap_api_version() >= 10100`.

### Obsah verze 10100

Všechny doplňky níže přišly jedním balíkem (kanon S19) a mají společnou verzi `10100`; nic
stávajícího se nemění, jen přidává. Kontrola u volajícího: `ap_api_version() >= 10100`.

| Oblast | Co přibylo |
|---|---|
| relace | `ap_device_session_wake`, `ap_session_connection_wake`; pole `"woken"` v `ap_device_session_receive` a událost `{"event":"woken"}` v `ap_session_connection_wait`; typ `ap_buffer` sdílený s `ithaca/core/c_buffer.h`; v C++ `makeCallbackDeviceKeys` v `ap_c_extension.h` |
| primitiva | `ap_base32_*`, `ap_crockford_*`, `ap_base45_*`, `ap_hmac_sha1`, `ap_hmac_sha512`, `ap_blake2b`, `ap_sha256_stream_*`, `ap_argon2id`, `ap_seal_to_device*`, `ap_verify_key_agreement_signature`, `ap_open_from_device`, `ap_read_private_file`, `ap_shred_file` ([Primitiva](#primitiva)) |
| verze 2 řídicích zpráv | párování se závazkem a QR (`ap_pairing_*`, `…_claim_device_add`, `…_verify_pairing_qr`), offline schránka (`…_mailbox_put` / `fetch` / `ack`, zapečetění boxu `ap_device_seal_to_device` / `ap_device_open_from_device`), push (`…_register_push`, `…_unregister_push`) |
| typovaný důvod spojení | `ap_device_connect_to_failure`, `ap_connect_failure_name` (`peer_offline` aj.) |
| katalog událostí aplikace | `ap_app_catalog_create`, `ap_app_catalog_encode`, `ap_app_catalog_free` (stejný kodér a formát zprávy jako katalog protokolu) |

### Obsah verze 10200

Kontrola u volajícího: `ap_api_version() >= 10200`.

| Oblast | Co přibylo |
|---|---|
| párování se závazkem | `ap_client_confirm_pairing_sas`, `ap_connection_confirm_pairing_sas`, `ap_device_confirm_pairing_sas`; klíč `"require_pairing_commitment"` v konfiguraci klienta a v options `ap_device_open`; klíč `"key_agreement_signature"` v `ap_device_set_contact_peers` (od 10800 platí jen s `"realm"` a `"user_id"` kontaktu, viz [Obsah verze 10800](#obsah-verze-10800)) |
| relace | `ap_device_session_wake` a `ap_session_connection_wake` smí běžet souběžně s `*_free` (uvolněná relace = `AP_INVALID_ARGUMENT`) |
| chování | schválení žádosti se závazkem bez ověřeného QR a bez `*_confirm_pairing_sas` = `AP_INVALID_ARGUMENT`; vyprazdňující funkce s NULL výstupem vrátí `AP_INVALID_ARGUMENT` a frontu nechají beze změny |

### Obsah verze 10300

Kontrola u volajícího: `ap_api_version() >= 10300`. Jen přidává.

| Oblast | Co přibylo |
|---|---|
| seznam zařízení účtu (od 10400) | `int32_t ap_device_signed_device_list(const ap_device* device, ap_buffer* out_list);` – bajty drženého podepsaného seznamu zařízení (rozbor `ap_device_list_*` / Python `ithaca.ap.core`). `AP_NOT_FOUND` = profil účet nemá (`out_list` zůstane `{NULL, 0}`), `AP_INVALID_ARGUMENT` = NULL. Dále od 10400: událost `operation_failed` nese `"request_ref"` (hex id odmítnutého požadavku, `""` = bez id), `ap_device_status` nese `"pairing_id"` (hex nebo `null`) a nastavení `"connection.user_disconnected"` (bool; `ap_device_set_setting` přijme `"true"` / `"false"` i za spojení). Podrobně viz `ap_device.md`. |
| identita vlastního účtu | `int32_t ap_device_self_user_key(const ap_device* device, ap_buffer* out_key);` – veřejný klíč uživatele (účtu) z profilu, 65 B P-256 nekomprimovaný (`0x04 ‖ X ‖ Y`); `"safety_code"` z `ap_device_status` je jeho otisk. Klíč není tajemství, spojení nepotřebuje. `AP_NOT_FOUND` = profil účet nemá (registrace ani přidání zařízení ještě neskončilo, nebo `ap_device_reset_account`); `out_key` pak zůstane `{NULL, 0}`. Ve stavu `"lost"` klíč vrací. `AP_INVALID_ARGUMENT` = `device` nebo `out_key` je NULL. Buffer uvolní `ap_buffer_free`. |
| první spuštění | `int32_t ap_device_profile_created(const ap_device* device, int32_t* out_created);` – `*out_created` = 1, když profil založilo toto `ap_device_open` / `ap_device_open_with_keys`, jinak 0. `AP_INVALID_ARGUMENT` = `device` nebo `out_created` je NULL. |

### Obsah verze 10500

Kontrola u volajícího: `ap_api_version() >= 10500`. Jen přidává (kromě přísnější kontroly `"box"` ve výsledku `invite_status` u relay, viz níže). Řídicí zprávy verze 3 se zapnou volbou `"protocol_versions": [1, 2, 3]` (`ap_device_open`, `ap_client_create`, `ap_connection_open`, `ap_server_create`).

| Oblast | Co přibylo |
|---|---|
| verze 3 řídicích zpráv | `int32_t ap_device_invite_done_box(ap_device* device, const uint8_t* handle, size_t handle_size, const uint8_t* box, size_t box_size);` (starší, beze změny: `int32_t ap_device_invite_done(ap_device* device, const uint8_t* handle, size_t handle_size);` a záložní dotaz `int32_t ap_device_invite_status(ap_device* device, const uint8_t* handle, size_t handle_size);`, který verzi 3 nepotřebuje) – dokončení pozvánky s neprůhledným boxem výsledku pro příjemce (1–256 B). Bez vyjednané verze 3 (volba `"protocol_versions": [1, 2, 3]`) `AP_UNSUPPORTED`; prázdný nebo delší box `AP_INVALID_ARGUMENT`. Události `invite_result_received` a `invite_status_received` (stejná jména pro `ap_device` i automat) nesou `"box"` (hex; jen u `outcome` `done`, když ho tvůrce poslal). Nová událost `contact_account_reset` (`ap_device`) / `contact_account_reset_received` (automat) s `"user_id"` – neověřené tvrzení relay, může přijít opakovaně. Relay (`ap_server_*`): příkaz `invite_done` nese `"box"` (hex), oznámení `contact_account_reset` (`user_id`) a `invite_result` s `"box"` přes `ap_server_notify`. Událost `operation_failed` u `group_edges_sync` nese `"remove"` (bool, příznak odmítnutého požadavku). Změna chování relay C API: pole `"box"` ve výsledku příkazu `invite_status` se dřív ignorovalo; od 10500 se kontroluje (jen `outcome` `done`, 1–256 B, jinak chyba) a spojení verze 3 se předá. Podrobně viz [`../ap/invite-notices.md`](../ap/invite-notices.md). |

### Obsah verze 11500

Kontrola u volajícího: `ap_api_version() >= 11500`.

| Oblast | Co se změnilo / přibylo |
|---|---|
| výchozí protokol v4 | Výchozí `"protocol_versions"` je `[4]` (`kControlProtocolVersionAccountBinding`) a `"require_pairing_commitment"` je `true` v `ap_client_create`, `ap_connection_open`, `ap_server_create`, `ap_device_open` i `ap_device_open_with_keys`. Nižší verze lze pro testy vyjednat explicitně. |
| kódování a text | `ap_crockford_decode` přijímá režim `AP_CROCKFORD_CANONICAL (0)` \| `AP_CROCKFORD_HUMAN (1)` \| `AP_CROCKFORD_STRICT_CI (2)`; nové `ap_crockford_encode_bits`, `ap_crockford_decode_bits`, `ap_utf8_is_valid`, `ap_utf8_normalize_nfc`, `ap_sanitize_filename`. |
| hashe a AEAD | Nové jednorázové `ap_sha256`, `ap_hmac_sha256` a stránkové / chunkované AEAD (`AP_AEAD_AES_256_GCM = 0`, `AP_AEAD_CHACHA20_POLY1305 = 1`): `ap_aead_derive_subkey`, `ap_aead_seal_page`, `ap_aead_open_page`, `ap_aead_derive_chunk_nonce`, `ap_aead_seal_chunk`, `ap_aead_open_chunk`. |
| odstranění `ap-ka/1` | Odstraněna mrtvá funkce `ap_verify_key_agreement_signature` (od 10800 vždy vracela `AP_VERIFICATION_FAILED`); používá se `ap_verify_key_agreement_signature_for_account`. |

### Obsah verze 11400

Kontrola u volajícího: `ap_api_version() >= 11400`. Jen přidává.

| Oblast | Co přibylo |
|---|---|
| primitiva KDF | `ap_pbkdf2_hmac_sha256` a `ap_pbkdf2_hmac_sha512` (PBKDF2 podle RFC 8018 bez globálního PSA zámku; `iterations` `1..10 000 000`, `output_size` `1..1024` B; výstupní buffer před uvolněním nuluje `ap_buffer_free`) |
| seznam zařízení (`ap_device_devices`) | každý objekt v JSON poli nově nese ověřené klíče z podepsaného seznamu: `"signing_key"` (65 B hex), `"key_agreement_key"` (65 B hex) a `"key_agreement_signature"` (64 B hex); Python `Device.devices()` je automaticky dekóduje na `bytes` |
| C11 sdílení vtable | `ap_device_keys_callbacks` obaleno stráží `ITHACA_AP_DEVICE_KEYS_CALLBACKS_DEFINED` sdílenou s `<ithaca/crypto/c_device_keys.h>` (obě hlavičky lze vkládat v libovolném pořadí v C11 i C++; `AP-CDEF-BEGIN..END` zůstává 100 % CFFI-čisté) |

### Obsah verze 11300

Kontrola u volajícího: `ap_api_version() >= 11300`. Jen přidává.

| Oblast | Co přibylo |
|---|---|
| přidání zařízení – schvalující zařízení A | Nová událost `pairing_signature_invalid` (`ap_device_wait_events`, automat stejné jméno; C++ `PairingSignatureInvalid`) s `"pairing_id"`: podpis dohodového klíče nového zařízení v `device_add_signature` neplatí pro účet tohoto zařízení, ačkoli ho relay měl ověřit. Žádost se zamítne sama jako dřív (log `device_add_rejected` s `key_agreement_signature_invalid` a `device_add_signature_forged`); událost jen dovolí aplikaci ukázat bezpečnostní upozornění. Přijde nejvýš jednou na žádost. |

### Obsah verze 11200

Kontrola u volajícího: `ap_api_version() >= 11200`. Jen přidává.

| Oblast | Co přibylo |
|---|---|
| přidání zařízení – nové zařízení B | Událost `device_add_ended` (`ap_device_wait_events`) nese navíc `"detail"` (C++ `device::DeviceAddEnded::detail`): důvod zahození z automatu (`discard_reason`). U `"reason":"discarded"` je `"not_confirmed"` zrušení uživatelem (`ap_device_discard_device_add`). Ostatní hodnoty (`account_invalid`, `account_mismatch`, `list_rejected`, `unwrap_failed`, `user_key_mismatch`, `sas_failed`, `reveal_failed`, `signed_failed`, `result_unexpected`) jsou selhání ověření nebo odeslání a aplikace je má ukázat jako chybu, ne jako zrušení. U `commitment_lost` je to `link_closed` nebo `commitment_lost`, u `rejected` a `expired` `""`. Dřív aplikace selhání od zrušení nerozlišila. |
| změna chování: dva důvody | Schválený výsledek, který přijde dřív, než nové zařízení potvrdilo kód, končí `discard_reason` `result_unexpected` (dřív `not_confirmed`, důvod zrušení uživatelem). Schvalující zařízení: když schválení nejde lokálně podepsat nebo odeslat, hlásí `operation_failed` u `device_add_approve` kód `unavailable` (dřív `invalid`). Žádost zůstává a `ap_device_approve_device_add` jde zavolat znovu; `invalid` od relay ji ukončí. |

### Obsah verze 11100

Kontrola u volajícího: `ap_api_version() >= 11100`. Jen přidává; jedna změna chování (níže).

| Oblast | Co přibylo |
|---|---|
| přidání zařízení – nové zařízení B | Událost `device_add_started` (`ap_device_wait_events`) nese navíc `"pairing_id"` (hex) – id žádosti, kterou relay přijal (C++ `device::DeviceAddStarted::pairing_id`, Python `bytes`). |
| změna chování: konec spojení | Rozpracované přidání tohoto zařízení skončí hned při konci řídicího spojení (výpadek sítě, `ap_device_disconnect`, chyba protokolu nebo handshaku), ne až po novém připojení: `device_add_ended` s `"reason":"commitment_lost"` přijde před `connection_changed` se `connected` false. Platí i pro žádost, na kterou relay ještě neodpověděl (`"pairing_id"` jsou pak nuly). Automat (`ap_client_*`) hlásí totéž jako `device_add_ended` s `"discard_reason":"link_closed"`. Platí od protokolu verze 2 (ve verzi 1 žádost po výpadku pokračuje z `hello`). Fasáda `ap_device` po novém připojení žádný další konec téhož přidání nehlásí (ani `commitment_lost`, ani `rejected`; totéž přidání = stejné `"pairing_id"`, nebo nuly u žádosti, kterou relay nepřijal). Konec jiné žádosti se hlásí. Automat je pro každé spojení nový, takže pokud relay v odpovědi na `hello` žádost ještě hlásí, nový automat vydá ještě `device_add_ended` s `"discard_reason":"commitment_lost"` (jako po restartu). Dřív knihovna po výpadku, kdy relay žádost mezitím ukončil, nevydala nic a `status().pending` se tiše vrátilo na `none`. Rozpracovaná registrace, kterou relay v odpovědi na `hello` už nehlásí, skončí `registration_ended` s `"reason":"expired"`. |
| odpověď na zahozenou žádost | `discardDeviceAdd` + nová `device_add_request` dřív, než relay odpověděl na první: odpověď (i chyba) na první žádost se ignoruje (log `device_add_reply_ignored`, `reason` `stale_request`), takže kód z telefonu jde vždy k poslední žádosti. |

### Obsah verze 11000

Kontrola u volajícího: `ap_api_version() >= 11000`. **Zdokumentovaná bezpečnostní výjimka z pravidla
„jen přidává“** (CHANGELOG): žádná funkce se nemění, ale klient verze 4 řídicích zpráv nově vyžaduje
od relay účet protějšku pozvánky. Relay i klienti se proto nasazují společně.

| Oblast | Co se mění |
|---|---|
| události `invite_fetched`, `invite_request_received` | navíc `"peer_user_id"` (text `"u_"` + 32 hex): účet tvůrce, resp. příjemce pozvánky tak, jak ho zná relay. Ve verzi nižší než 4 pole chybí. Aplikace ho porovná s `user_id` podepsaného seznamu v boxu pozvánky a při neshodě pozvánku odmítne. |
| relay (`ap_server_*`) | výsledek příkazu `invite_fetch` nese pole `"peer_user_id"` (účet tvůrce ze záznamu pozvánky), oznámení `invite_request` pole `"peer_user_id"` (účet příjemce z jeho ověřeného spojení). Na spojení verze 4 jsou povinná: bez nich nebo s jiným tvarem vrátí `ap_server_complete` a `ap_server_notify` chybu volajícího (`AP_INVALID_ARGUMENT`). `ap_server_offer_notification` vrátí `AP_INVALID_ARGUMENT` jen tehdy, když oznámení do spojení patří (spojení je otevřené po `hello` a stav zařízení oznámení dovoluje); jinak vrátí `false` a zkontroluje jen kódování (pole jiného tvaru = chyba kódování, chybějící pole se nekontroluje). Nižší verze pole nedostane. |
| klient verze 4 | výsledek `invite_fetch` nebo oznámení `invite_request` bez `peer_user_id` je neplatná zpráva: spojení skončí (`invalid`). |

Průběh a pravidla: [`../protocols/ap-messages.md`](../protocols/ap-messages.md) kap. 11.1.

### Obsah verze 10900

Kontrola u volajícího: `ap_api_version() >= 10900`. Jen přidává.

| Oblast | Co přibylo |
|---|---|
| odmítnuté spojení | `int32_t ap_device_connect_to_retry_after(ap_device* device, const uint8_t* device_id, size_t size, const char* application, int32_t timeout_ms, ap_device_session** out_session, int32_t* out_failure, uint32_t* out_retry_after);` – jako `ap_device_connect_to_failure`; `*out_retry_after` navíc dostane počet sekund, po které relay žádá další pokus o spojení nezkoušet (1–86 400 jen u důvodu 6 `throttled` a 7 `unavailable`, jinak 0, i při `AP_OK`). Limit relay na otevírání relací platí pro **celé zařízení**, ne jen pro jeden cíl: aplikace má po odmítnutí počkat se všemi spojeními. Hodnota je táž jako `"retry_after"` v události `operation_failed` (`"operation":"connect"`), ale přijde spolu s výsledkem volání, takže nezávisí na pořadí událostí. `*out_failure`: 0 none, 1 not_connected, 2 invalid, 3 in_progress, 4 peer_offline, 5 not_allowed, 6 throttled, 7 unavailable, 8 timeout, 9 other (jméno: `const char* ap_connect_failure_name(int32_t)`). Při chybě zůstane `*out_session` `NULL`; text chyby `ap_last_error`. Kontrola verze: funkce `uint32_t ap_api_version(void) >= 10900` (makro `AP_API_VERSION` = verze hlavičky). `AP_INVALID_ARGUMENT` = NULL `device`, `device_id` (jiná délka než 32 B), `application`, `out_session`, `out_failure` nebo `out_retry_after`; ostatní chyby jako u `ap_device_connect_to`. |

Příklad (C):

<!-- doc-check
ap_device* device = NULL;
const uint8_t peer_id[32] = {0};
-->
```c
#include <ithaca/ap/ap_c.h>

ap_device_session* session = NULL;
int32_t  failure = 0;
uint32_t retry_after = 0;
int32_t  code = ap_device_connect_to_retry_after(device, peer_id, 32, "notes", 30000, &session, &failure, &retry_after);
if (code == AP_BUSY && retry_after > 0) {
    /* relay je pretizeny nebo omezuje: dalsi spojeni (k jakemukoli cili) nejdriv za retry_after s */
}
```

### Obsah verze 10800

Kontrola u volajícího: `ap_api_version() >= 10800`. **Zdokumentovaná bezpečnostní výjimka z pravidla
„jen přidává“** (CHANGELOG): podpisy funkcí se nemění, ale chování některých ano. Záznam zařízení
platí jen pro účet, pro který byl podepsán (ap-ka/2); podpis bez účtu (ap-ka/1) se nepřijme nikde.
Jinak by záznam zařízení šel přenést do seznamu zařízení cizího účtu.

| Oblast | Co se mění |
|---|---|
| `ap_device_keys_describe` | JSON `{"signing_key", "key_agreement_key", "device_id"}` – **bez** `"key_agreement_signature"`. Podpis pro účet vrací `ap_device_keys_describe_for_account(keys, realm, user_id, ap_buffer* out_json)` (od 10700). |
| `ap_verify_key_agreement_signature` | **zastaralé**: vrací vždy `AP_VERIFICATION_FAILED` (stejně jako neplatný podpis). Náhrada `ap_verify_key_agreement_signature_for_account(signing_key, 65, key_agreement_key, 65, realm, user_id, signature, 64)`. |
| seznam zařízení (`ap_device_list_describe`, konfigurace `account`, přijetí seznamu v automatu i fasádě) | přijme jen záznamy s ap-ka/2 pro `realm` a `user_id` seznamu; jinak je seznam neplatný (`ap_client_create` / `ap_connection_open` s takovým `account` vrátí `AP_INVALID_ARGUMENT`, automat seznam od relay odmítne). Uložený profil se záznamem ap-ka/1 neotevře: `ap_device_open` vrátí `AP_VERIFICATION_FAILED`; zařízení se pak do účtu přidá znovu (nový profil, přidání verze 4). |
| `ap_device_set_contact_peers` | prvek pole navíc `"realm"` a `"user_id"` (texty) = účet kontaktu z připnutého záznamu kontaktu, nikdy z pole zprávy: `[{"device_id", "signing_key", "key_agreement_key", "user_fp", "key_agreement_signature", "realm", "user_id"}]` (hex kromě `realm` a `user_id`). `ap_device_seal_to_device` kontaktu ověří `"key_agreement_signature"` jako ap-ka/2 pro tento účet: bez podpisu, `"realm"` nebo `"user_id"` `AP_NOT_FOUND`, s podpisem pro jiný účet nebo bez účtu `AP_VERIFICATION_FAILED`. |
| řídicí zprávy verze 4 (přidání zařízení) | volba `"protocol_versions"` musí obsahovat 4 (např. `[1, 2, 3, 4]`) v konfiguraci klienta (`ap_client_create`, `ap_connection_open`), v options `ap_device_open` i v konfiguraci relay (`ap_server_create`). Bez verze 4 vrátí `ap_client_start_device_add` / `ap_connection_start_device_add` / `ap_device_request_device_add` `AP_UNSUPPORTED` a relay odpoví na zprávu `device_add_request` (posílá ji `start_device_add`) chybou `version_incompatible` (to vidí jen starší klient; klient od 10800 žádost bez verze 4 vůbec nepošle). Verzi vybírá relay jako nejvyšší společnou; když klient nabízí `[1, 2, 3, 4]` a relay jen `[1, 2, 3]`, přidání zařízení nejde a vrací se `AP_UNSUPPORTED` hned na klientovi. Žádná nová funkce: schválení dál `…_approve_device_add` (ve verzi 4 první volání pošle novému zařízení účet – příkaz `device_add_account`; nové zařízení pak samo pošle `device_add_signed`; schválení dokončí knihovna po příchodu podpisu, aplikace dostane `device_add_decided` / `device_add_resolved` jako dřív; druhé volání před příchodem podpisu `AP_INVALID_ARGUMENT`; průběh viz [ap_control](ap_control.md#verze-4-přidání-zařízení-vázané-na-účet)). |
| relay (`ap_server_*`) | nové příkazy `device_add_account` a `device_add_signed`, nová oznámení `device_add_account_delivered` a `device_add_signature`; `start_device_add` a oznámení `device_add_pending` ve verzi 4 **nenesou** `key_agreement_signature`. Tvary: [Tvary JSON](#tvary-json). Relay musí oba příkazy obsloužit, jinak se přidání zařízení nedokončí. |
| události | `device_add_ended` (automat) nese `discard_reason` i s hodnotami `account_invalid`, `account_mismatch`, `signed_failed`; `operation_failed` může mít `operation` `device_add_account` nebo `device_add_signed`. Fasáda hlásí zahození jako `reason` `discarded`. |

Python: `DeviceKeys.describe()` bez podpisu, `primitives.verify_key_agreement_signature` vyvolá vždy
`ap.VerificationFailedError`, `Device.set_contact_peers` s `"realm"` a `"user_id"`
([ap_python](ap_python.md)). Průběh a pravidla: [`../ap/pairing.md`](../ap/pairing.md) kap. 3a,
automat [ap_control](ap_control.md#verze-4-přidání-zařízení-vázané-na-účet).

### Obsah verze 10700

Kontrola u volajícího: `ap_api_version() >= 10700`. Jen přidává; stávající funkce se nemění (od 10800 viz výjimku výše).

| Oblast | Co přibylo |
|---|---|
| podpis dohodového klíče vázaný na účet (ap-ka/2) | `int32_t ap_device_keys_describe_for_account(const ap_device_keys* keys, const char* realm, const char* user_id, ap_buffer* out_json);` – JSON jako `ap_device_keys_describe`, `"key_agreement_signature"` je ap-ka/2 pro účet. `int32_t ap_verify_key_agreement_signature_for_account(signing_key, 65, key_agreement_key, 65, const char* realm, const char* user_id, signature, 64);` – `AP_VERIFICATION_FAILED` = neplatí (i ap-ka/1 nebo jiný účet). `realm` = `[a-z][a-z0-9-]{0,31}`, `user_id` = `"u_"` + 32 hex malými, texty zakončené nulou; jiný tvar nebo NULL = `AP_INVALID_ARGUMENT`. |
| podpis účtu při párování (ap-add-account/1) | `int32_t ap_sign_add_account(user_private_key, 32, pairing_id, 16, nonce_a, 32, nonce_b, 32, signing_key, 65, key_agreement_key, 65, const char* realm, const char* user_id, ap_buffer* out_signature);` – zařízení A, soukromý klíč uživatele, výstup 64 B. `int32_t ap_verify_add_account(user_public_key, 65, pairing_id, 16, nonce_a, 32, nonce_b, 32, signing_key, 65, key_agreement_key, 65, realm, user_id, signature, 64);` – nové zařízení B s údaji z vlastního stavu párování. Klíče `signing_key` a `key_agreement_key` jsou nového zařízení. Chybná délka = `AP_INVALID_ARGUMENT`. |

Funkce jsou čisté (bez spojení), vlákno libovolné. Python: `core.DeviceKeys.describe_for_account`,
`primitives.verify_key_agreement_signature_for_account`, `primitives.sign_add_account`,
`primitives.verify_add_account`. Přesné bajty a pravidla: [ap_secure](ap_secure.md#podpisy-vázané-na-účet-signaturesh-ap-ka2-a-ap-add-account1),
[ap-protocol.md kap. 3](../protocols/ap-protocol.md).

### Obsah verze 10600

Kontrola u volajícího: `ap_api_version() >= 10600`. Jen přidává.

| Oblast | Co přibylo |
|---|---|
| seznam zařízení | `int32_t ap_same_device_name(const char* a, const char* b, int32_t* out_same);` – `*out_same` = 1, když mají `a` a `b` stejné jméno zařízení podle pravidla nahrazení seznamu (`identity::sameDeviceName`: velikost písmen ASCII, Latin-1 a Latin Extended-A se nerozlišuje, ostatní znaky přesně), jinak 0. Návrat `AP_OK` (0) = výsledek v `*out_same`; `AP_INVALID_ARGUMENT` = `a`, `b` nebo `out_same` je NULL, nebo `a` / `b` není platné UTF-8 – při jakékoli chybě je `*out_same` 0 (je-li `out_same` zadán) a text chyby dává `ap_last_error` jako u ostatních funkcí. Řetězce končí nulou (vložená nula jméno ukončí). Funkce je čistá (bez spojení a objektu), vlákno libovolné. Python: `core.same_device_name(a, b) -> bool`. Viz [ap_identity](ap_identity.md#shoda-jmen-zařízení-samedevicename-od-ap_api_version-10600). |

Souvisí: otisk klíče (kód bezpečnosti účtu) spočítá
`int32_t ap_fingerprint(const char* role, const uint8_t* key, size_t key_size, ap_buffer* out_fingerprint);`
s `role = "user"` (výstup 32 B), text k zobrazení
`int32_t ap_fingerprint_text(const uint8_t* fingerprint, size_t size, const char* form, ap_buffer* out_text);`
(`form` = `"display"` | `"hex"` | `"short"`, text UTF-8, délku čtěte ze `size`). Týž otisk nese
`ap_device_status` (`int32_t ap_device_status(const ap_device*, ap_buffer* out_json);`) v klíči
`"safety_code"` jako 64 hex znaků malými písmeny (a `"safety_code_display"` ve tvaru k zobrazení);
klíč chybí, když účet není. Tamtéž `"registration"` (`"unregistered"` · `"registered"` · `"lost"`).
JSON z `ap_device_status` je UTF-8 **bez koncové nuly** (délka je `size`) a kompaktní (bez mezer,
např. `"registration":"registered"`); C API parser JSON nedodává – v produkci použijte parser
aplikace (např. cJSON) a na pořadí klíčů se nespoléhejte; hledání podřetězce stačí jen v ukázce. Text `ap_fingerprint_text(…, "hex", …)`
je přesně hodnota `"safety_code"` (64 malých hex znaků), takže jde porovnat přímo.
Typ `ap_buffer` je `{uint8_t* data; size_t size;}`. Volby `ap_device_open` jsou JSON: cestu
v `"profile"` zapište jako řetězec JSON (uvozovku a zpětné lomítko escapujte, `\"` a `\\`).

Příklad (C11, celý tok):

```c
#include <ithaca/ap/ap_c.h>
#include <stdio.h>
#include <string.h>

/* Vypise text posledni chyby vlakna. */
static void report(const char* what, int32_t code) {
    ap_buffer text = {NULL, 0};
    if (ap_last_error(&text) == AP_OK) {
        fprintf(stderr, "%s: %s %.*s\n", what, ap_error_name(code), (int)text.size, (const char*)text.data);
        ap_buffer_free(&text);
    }
}

/* 0 = ok (i kdyz ucet jeste neni), 1 = chyba. */
int show_own_key(const char* options_json) {
    ap_device* device = NULL;
    int32_t code = ap_device_open((const uint8_t*)options_json, strlen(options_json), &device);
    if (code != AP_OK) { report("ap_device_open", code); return 1; }

    int result = 1;
    int32_t created = 0;
    ap_buffer key = {NULL, 0}, fingerprint = {NULL, 0}, text = {NULL, 0};
    if ((code = ap_device_profile_created(device, &created)) != AP_OK) { report("profile_created", code); goto done; }
    if (created) printf("prvni spusteni\n");

    code = ap_device_self_user_key(device, &key);
    if (code == AP_NOT_FOUND) { printf("ucet jeste neni\n"); result = 0; goto done; }
    if (code != AP_OK) { report("self_user_key", code); goto done; }
    /* key.size == 65, key.data[0] == 0x04 */
    if ((code = ap_fingerprint("user", key.data, key.size, &fingerprint)) != AP_OK) { report("fingerprint", code); goto done; }
    if ((code = ap_fingerprint_text(fingerprint.data, fingerprint.size, "display", &text)) != AP_OK) { report("text", code); goto done; }
    printf("kod bezpecnosti:\n%.*s\n", (int)text.size, (const char*)text.data);
    result = 0;
done:
    ap_buffer_free(&text);          /* {NULL, 0} je dovolene */
    ap_buffer_free(&fingerprint);
    ap_buffer_free(&key);
    ap_device_free(device);         /* zavre zarizeni a uvolni zamek profilu */
    return result;
}
```

## Funkce (249)

| Skupina | Funkce |
|---|---|
| obecné | `ap_api_version`, `ap_buffer_free`, `ap_last_error`, `ap_last_error_json`, `ap_error_name` |
| klíče zařízení (SW i HW callbacky) a P-256 | `ap_device_keys_generate`, `ap_device_keys_from_serialized`, `ap_device_keys_from_callbacks` (vtable `ap_device_keys_callbacks` včetně volitelného `delete_keys`; při selhání vytvoření se `destroy` nevolá), `ap_device_keys_serialize_for_tests`, `ap_device_keys_describe`, `ap_device_keys_describe_for_account` (od 10700), `ap_device_keys_delete_hardware`, `ap_device_keys_free`, `ap_p256_der_to_raw64` |
| klíč služby | `ap_service_key_generate`, `ap_service_public_key` |
| otisky a seznam | `ap_fingerprint`, `ap_fingerprint_text`, `ap_pairing_code`, `ap_device_list_describe` |
| log | `ap_event_encode`, `ap_relay_line`, `ap_email_hint`, `ap_event_catalog`; katalog aplikace (od 10100) `ap_app_catalog_create`, `ap_app_catalog_encode`, `ap_app_catalog_free` – [ap_events](ap_events.md#vlastní-katalog-aplikace) |
| automat zařízení – život a fronty | `ap_client_create`, `ap_client_free`, `ap_client_receive`, `ap_client_take_output`, `ap_client_tick`, `ap_client_next_wake_ms`, `ap_client_transport_closed`, `ap_client_close`, `ap_client_take_events`, `ap_client_take_log`, `ap_client_take_wire_messages`, `ap_client_state`, `ap_client_push_random` |
| automat zařízení – operace | `ap_client_start_registration`, `ap_client_confirm_registration`, `ap_client_cancel_registration`, `ap_client_start_device_add`, `ap_client_confirm_device_add`, `ap_client_confirm_pairing_code`, `ap_client_discard_device_add`, `ap_client_discard_device_add_at` (s časem volání), `ap_client_approve_device_add`, `ap_client_reject_device_add`, `ap_client_connect`, `ap_client_send_hello`, `ap_client_open_session` (relace z události `connect_accepted` / `incoming_session_received`), `ap_client_accept_peer_device_list` |
| relace mezi zařízeními | `ap_session_create`, `ap_session_free`, `ap_session_receive`, `ap_session_take_output`, `ap_session_tick`, `ap_session_next_wake_ms`, `ap_session_transport_closed`, `ap_session_send`, `ap_session_take_received`, `ap_session_close`, `ap_session_take_events`, `ap_session_take_log`, `ap_session_state`, `ap_session_push_random` |
| automat relay | `ap_server_create`, `ap_server_free`, `ap_server_receive`, `ap_server_take_output`, `ap_server_tick`, `ap_server_next_wake_ms`, `ap_server_transport_closed`, `ap_server_take_commands`, `ap_server_complete`, `ap_server_notify`, `ap_server_offer_notification` (místo chyby vrátí `out_sent` = 0, když spojení oznámení nepřijímá), `ap_server_close`, `ap_server_take_log`, `ap_server_take_wire_messages`, `ap_server_state` |
| s časem volání (1.3.0) | `ap_client_transport_closed_at`, `ap_client_close_at`, `ap_session_transport_closed_at`, `ap_session_close_at`, `ap_server_transport_closed_at`, `ap_server_notify_at`, `ap_server_offer_notification_at`, `ap_server_close_at` – jako funkce bez `_at`, ale s `now_ms`: záznamy logu nesou čas **tohoto** volání (bez něj čas posledního volání, které čas předalo) |
| výstup relace po kusech (1.3.0) | `ap_session_take_output_limited(session, max_bytes, out)` – nejvýš `max_bytes` bajtů (zprávy nohy do 64 KiB) |
| odvolání a přejmenování (1.3.0) | `ap_client_revoke_device`, `ap_client_rename_device`, `ap_connection_revoke_device`, `ap_connection_rename_device`; jméno před registrací (od 10500): `ap_client_set_own_device_name`, `ap_connection_set_own_device_name`, `ap_device_set_own_device_name` |
| primitiva (`10100`) | `ap_base32_*`, `ap_crockford_*`, `ap_base45_*`, `ap_hmac_sha1`, `ap_hmac_sha512`, `ap_blake2b`, `ap_sha256_stream_*`, `ap_argon2id`, `ap_seal_to_device*`, `ap_verify_key_agreement_signature` (od 10800 zastaralé, vždy selže), `ap_open_from_device`, `ap_read_private_file`, `ap_shred_file` – viz [Primitiva](#primitiva) |
| párování se závazkem (verze 2) | `ap_pairing_commit`, `ap_pairing_verify_commit`, `ap_pairing_sas`, `ap_pairing_qr_text`, `ap_pairing_qr_parse`, `ap_pairing_qr_verify` – vstupy JSON s bajty v hex (`pairing_id`, `signing_key`, `key_agreement_key`, `user_public_key`, `nonce_a`, `nonce_b`, `commit`); chyby `AP_FORMAT`, `AP_UNSUPPORTED`, `AP_INVALID_ARGUMENT` (QR jiné žádosti), `AP_VERIFICATION_FAILED` (podvrh) |
| verze 2 – automat, spojení, fasáda | `ap_{client,connection,device}_claim_device_add`, `…_verify_pairing_qr`, `…_confirm_pairing_sas` (od 10200; schválení žádosti se závazkem bez ověřeného QR jen po něm), volba `"require_pairing_commitment"` (konfigurace klienta / options `ap_device_open`), klíč `"key_agreement_signature"` v `ap_device_set_contact_peers` (bez něj, a od 10800 i bez `"realm"` a `"user_id"`, `ap_device_seal_to_device` kontaktu = `AP_NOT_FOUND`), `…_register_push`, `…_unregister_push`, `…_mailbox_put`, `…_mailbox_fetch`, `…_mailbox_ack` (`item_ids` = zřetězená 16B id); bez vyjednané verze 2 `AP_UNSUPPORTED` |
| zapečetění boxu fasádou | `ap_device_seal_to_device` (klíč cíle ze seznamu účtu / kontaktu), `ap_device_open_from_device` (klíče profilu) – [mailbox.md kap. 3a](../ap/mailbox.md#3a-zapečetění-a-otevření-boxu-fasádou) |
| typovaný důvod spojení | `ap_device_connect_to_failure` (`*out_failure`: 0 none, 1 not_connected, 2 invalid, 3 in_progress, 4 peer_offline, 5 not_allowed, 6 throttled, 7 unavailable, 8 timeout, 9 other), `ap_device_connect_to_retry_after` (navíc `*out_retry_after`, od 10900), `ap_connect_failure_name` |
| nad sítí – compat | `ap_relay_compat` |
| nad sítí – řídicí spojení | `ap_connection_open`, `ap_connection_free`, `ap_connection_close`, `ap_connection_wait_events`, `ap_connection_take_log`, `ap_connection_state`, `ap_connection_reconnect_now`, `ap_connection_start_registration`, `ap_connection_confirm_registration`, `ap_connection_cancel_registration`, `ap_connection_start_device_add`, `ap_connection_confirm_device_add`, `ap_connection_confirm_pairing_code`, `ap_connection_discard_device_add`, `ap_connection_approve_device_add`, `ap_connection_reject_device_add`, `ap_connection_connect`, `ap_connection_send_hello`, `ap_connection_accept_peer_device_list`, `ap_connection_open_session` |
| nad sítí – relace nad nohou | `ap_session_connection_free`, `ap_session_connection_wait` (po probuzení je poslední událost `{"event":"woken"}`), `ap_session_connection_send`, `ap_session_connection_state`, `ap_session_connection_take_log`, `ap_session_connection_close`, `ap_session_connection_wake` (od 10100) |

| **fasáda – zařízení (1.3.0+)** | `ap_device_open`, `ap_device_open_with_keys` (s HW `ap_device_keys_callbacks`), `ap_device_set_primary_pin`, `ap_device_set_secondary_relay`, `ap_device_set_invisible`, `ap_device_set_contact_peers`, `ap_device_delete_hardware_keys`, `ap_device_free`, `ap_device_status`, `ap_device_set_setting`, `ap_device_self_user_key` (od 10300), `ap_device_profile_created` (od 10300), `ap_device_signed_device_list` (od 10400), `ap_device_connect`, `ap_device_wait_connected`, `ap_device_disconnect`, `ap_device_reconnect_now`, `ap_device_wait_events`, `ap_device_register_account`, `ap_device_complete_registration`, `ap_device_cancel_registration`, `ap_device_request_device_add`, `ap_device_confirm_device_add`, `ap_device_confirm_pairing_code`, `ap_device_discard_device_add`, `ap_device_pending_requests`, `ap_device_approve_device_add`, `ap_device_reject_device_add`, `ap_device_devices`, `ap_device_rename`, `ap_device_revoke`, `ap_device_reset_account`, `ap_device_forget_service_key`, `ap_device_invite_create`, `ap_device_invite_cancel`, `ap_device_invite_fetch`, `ap_device_invite_accept`, `ap_device_invite_done`, `ap_device_invite_done_box` (od 10500), `ap_device_invite_reject`, `ap_device_invite_status`, `ap_device_contact_remove`, `ap_device_group_edges_sync`, `ap_device_connect_to`, `ap_device_accept_incoming`, `ap_device_reject_incoming`, `ap_device_pending_incoming`, `ap_device_sessions` |
| **úložiště OS a soukromá složka (S19 body 17–19)** | `ap_device_keys_open_platform` (klíče zařízení v čipu / klíčence; `out_info_json` = `{"store_kind","storage","fallback_reason","created"}`), `ap_device_keys_delete_platform`, `ap_platform_secret_backend`, `ap_platform_secret_load_or_create`, `ap_platform_secret_store`, `ap_platform_secret_load`, `ap_platform_secret_delete`, `ap_ensure_private_directory`, `ap_is_private_directory` – [crypto_platform](crypto_platform.md) |
| **pin relay z DNS TXT (S19 bod 20)** | `ap_dns_pin_parse_txt`, `ap_dns_is_public_hostname`, `ap_dns_pin_parse_doh`, `ap_dns_pin_lookup` – [ap_connection](ap_connection.md#pin-klíče-relay-z-dns-txt-dns_pinh) |
| **fasáda – relace (1.3.0)** | `ap_device_session_free`, `ap_device_session_wait_open`, `ap_device_session_send`, `ap_device_session_receive`, `ap_device_session_state`, `ap_device_session_close`, `ap_device_session_wake` (od 10100) |

Signatury a komentáře jsou v hlavičce; stránka je neopisuje.

### Fasáda

`ap_device_open(options_json)` (a `ap_device_open_with_keys(options_json, callbacks)`) bere
`{"profile", "create" (výchozí `true`; `false` = profil musí existovat), "log" (výchozí `true`), "transport", "reconnect", "default_realm", "client_role_applications", "contact_applications", "primary_service_key_pin", "secondary_relay": {"relay", "service_key"}, "require_service_key_pin", "invisible", "allow_phone_user_key", "protocol_versions" (výchozí `[4]`), "require_pairing_commitment" (výchozí `true`), "verify_dns_pin", "key_store": "software" | "platform"}`
(vše volitelné; `"require_pairing_commitment"`: bool, výchozí `true` – `true` = žádost o přidání
zařízení bez závazku se odmítne i na spojení verze 1; neznámý klíč nebo hodnota špatného typu =
`AP_INVALID_ARGUMENT` a žádný objekt, takže knihovna starší než 10200 tento klíč odmítne; `profile` = složka, jinak `ITHACA_CONFIG_DIR` / výchozí; `log` = log do
`<profil>/ap.log`). `ap_device_status` vrací kromě údajů o profilu, účtu a lince také `"gateway_state"` (`"unconfigured"` · `"connecting"` · `"connected_primary"` · `"connected_secondary"` · `"offline_retrying"` · `"pin_mismatch_mitm"`) a `"invisible"`, verze 2 navíc `"pairing_qr"`, `"pairing_sas"` a `"protocol_version"`; dále `"pin_source"`, `"primary_pin_mismatch"` a `"dns_pin"` (null nebo výsledek dotazu DNS). `"key_store": "platform"` vyžaduje `"profile"` a nejde s callbacky. Stav, zařízení, žádosti a události jsou JSON podle
[`ap_device`](ap_device.md): události `{"event": "<jméno>", …pole}`; id a kódy jako hex,
kódy k zobrazení mají navíc text ve skupinách pod klíčem `<jméno>_display` (`pairing_code_display`,
`safety_code_display`, `fingerprint_display`). Kódy z telefonu jdou parametrem `const char*` a
knihovna je nikam nezapisuje. `ap_device_session_receive` vrací zvlášť JSON
`{"closed","clean","reason","failure","woken"}` a zvlášť data. `ap_device_session_wake(session)`
probudí `receive` jiného vlákna (`"woken":true`; když nikdo nečeká, zapamatuje se pro příští
receive; po zavření nic nedělá; chyba jen `AP_INVALID_ARGUMENT` pro NULL a pro už uvolněnou relaci) – význam viz
[`Session::wake`](ap_device.md#probuzení-relace-wake):

Signatura: `int32_t ap_device_session_wake(ap_device_session* session);` → `AP_OK`, nebo
`AP_INVALID_ARGUMENT` pro NULL a pro už uvolněnou relaci. Smí ji volat libovolné vlákno, i souběžně
s receive (receive jedné relace smí v jednu chvíli volat jen jedno vlákno, wake a send kterékoli)
a od 10200 i souběžně s `ap_device_session_free`: knihovna drží registr živých relací, free relaci
nejdřív odregistruje (počká na rozběhnuté probuzení) a pozdější wake handle nedereferencuje.
`ap_device_session_receive(session, timeout_ms, &info, &data)` vrací `AP_OK` i při konci relace
(`"closed":true`) a při probuzení (`"woken":true`; data, která přišla zároveň, jsou v témže
volání a `woken` je přitom `true`; probuzení bez dat má `size` 0); po vypršení meze `AP_OK`, prázdná data a
všechny příznaky `false`; `ap_device_session_wake` vrací `AP_OK` i po zavření; `timeout_ms`
v ms, 0 = nečeká, -1 = bez meze. `ap_buffer_free` na `{NULL, 0}` je dovolené. Relaci dá
`ap_device_connect_to` / `ap_device_accept_incoming`, uvolní `ap_device_session_free` (až po
skončení vláken, která na ni volají receive; wake smí běžet souběžně, od 10200). Pořadí výstupů: C `(…, &info, &data)`, Python
`(data, info)` – Python vrací nejdřív data, protože to je běžný případ. Probuzení
je jednorázové, ale zapamatované: projeví se právě v jednom receive (`"woken":true`), i když
přišlo dřív, než receive začal čekat; víc volání před jedním receive = jedno probuzení.

<!-- doc-check
ap_device_session* session;
void consume(const uint8_t* data, size_t size);
void send_outgoing_queue(ap_device_session* session);
-->
```c
#include <ithaca/ap/ap_c.h>
#include <stdlib.h>
#include <string.h>

/* Signatury (ap_c.h):
   int32_t ap_device_connect_to(ap_device* device, const uint8_t* device_id, size_t size,
                                const char* application, int32_t timeout_ms, ap_device_session** out_session);
   int32_t ap_device_accept_incoming(ap_device* device, const uint8_t* session_id, size_t size,
                                     ap_device_session** out_session);
   int32_t ap_device_session_wait_open(ap_device_session* session, int32_t timeout_ms);
   int32_t ap_device_session_receive(ap_device_session* session, int32_t timeout_ms,
                                     ap_buffer* out_info_json, ap_buffer* out_data);
   int32_t ap_device_session_send(ap_device_session* session, const uint8_t* data, size_t size);
   int32_t ap_device_session_close(ap_device_session* session);
   int32_t ap_device_session_wake(ap_device_session* session);   -- AP_OK; NULL nebo uvolnena relace = AP_INVALID_ARGUMENT
   void    ap_device_session_free(ap_device_session* session);
   Vlakna a mutex v C dodava aplikace (pthread, C11 threads, Win32); knihovna je nema.
   ap_device_session_close z jineho vlakna ukonci cekajici receive (vrati AP_OK a "closed":true)
   i wait_open. Volani na relaci po ap_device_session_free je chyba (C ji nemuze odhalit);
   vyjimkou je wake (od 10200 vrati AP_INVALID_ARGUMENT).
   session: ap_device_connect_to(device, device_id, 32, "app", 10000, &session) nebo
   ap_device_accept_incoming(device, session_id, 16, &session); pak
   ap_device_session_wait_open(session, 30000) == AP_OK (send pred otevrenim = AP_INVALID_ARGUMENT) */

/* vlakno relace */
for (;;) {
    ap_buffer info = {0, 0}, data = {0, 0};
    if (ap_device_session_receive(session, -1, &info, &data) != AP_OK) break;   /* -1 = bez meze */
    /* info je JSON v UTF-8 BEZ koncove nuly (delka info.size), kompaktni (bez mezer), napr.
       {"closed":false,"clean":false,"reason":"...","failure":"","woken":true} */
    char* text = (char*)malloc(info.size + 1);              /* cely text, nic neorezat */
    if (text == NULL) { ap_buffer_free(&info); ap_buffer_free(&data); break; }
    if (info.size > 0) memcpy(text, info.data, info.size);
    text[info.size] = '\0';
    int woken  = strstr(text, "\"woken\":true") != NULL;      /* v produkci JSON parser */
    int closed = strstr(text, "\"closed\":true") != NULL;
    free(text);
    consume(data.data, data.size);            /* data smi byt prazdna (size 0) */
    ap_buffer_free(&info);
    ap_buffer_free(&data);
    if (closed) break;
    send_outgoing_queue(session);             /* po kazdem navratu, nejen kdyz woken */
    if (woken) { /* volitelne: jen statistika; frontu posilame po kazdem navratu */ }
}
/* konec: ap_device_session_close(session); join vlakna relace i vlaken s wake; pak ap_device_session_free(session); */
/* jine vlakno: zaradit do fronty, pak */
ap_device_session_wake(session);
```

Dva mechanismy, stejné pravidlo: fasáda relace hlásí probuzení klíčem `"woken":true` v info
z `ap_device_session_receive`, nízkoúrovňové spojení událostí `{"event":"woken"}` z
`ap_session_connection_wait`. Vlákno, které volá `wake`, musí skončit dřív, než se relace uvolní
(`ap_device_session_free`; v Pythonu `free()` / konec `with` – pak `wake()` vyhodí `ValueError`).

Python (`ap.Session` z `dev.connect_to(...)` / `dev.accept_incoming(...)`, [ap_python](ap_python.md)):

```python
import threading
from ithaca import ap

def loop(session: ap.Session):
    while True:
        data, info = session.receive(-1)      # vrati se po datech, konci nebo wake()
        if info.woken:
            pass                              # poslat frontu: session.send(...)
        if info.closed:
            break

worker = threading.Thread(target=loop, args=(session,))
worker.start()
session.wake()                                # z jineho vlakna; vyjimka jen ValueError po session.free()
# konec: session.close(); worker.join(); pak session.free()
```

Nízkoúrovňová `ap_session_connection_wake(ap_session_connection*)`
funguje stejně (`int32_t ap_session_connection_wake(ap_session_connection* session)` → `AP_OK` /
`AP_INVALID_ARGUMENT` pro NULL a uvolněnou relaci; od 10200 i souběžně s `ap_session_connection_free`); probuzení přijde v `out_events_json` z
`int32_t ap_session_connection_wait(ap_session_connection* session, int32_t timeout_ms, ap_buffer* out_events_json, ap_buffer* out_data)` jako poslední
prvek `{"event":"woken"}` (Python `ap.core.SessionConnection.wake()`). Objekty fasády smí volat víc vláken;
`*_free` ne během jiného volání nad stejným objektem.

### Párování verze 2 v C (schvalující zařízení)

Posloupnost je stejná jako ve fasádě C++ ([`ap_device`](ap_device.md#párování-verze-2--posloupnost-na-schvalujícím-zařízení),
[pairing.md](../ap/pairing.md)): `device_add_requested` (s `"commitment":true`) →
uživatel naskenuje QR nového zařízení (`ap_device_verify_pairing_qr` == `AP_OK`) nebo zvolí cestu bez
kamery → `ap_device_claim_device_add` → `pairing_sas_ready` (`"approver":true`) → bez QR uživatel
potvrdí shodu 6 číslic (`ap_device_confirm_pairing_sas`) → `ap_device_approve_device_add`. Po
`AP_VERIFICATION_FAILED` z verify zavolá aplikace sama `ap_device_reject_device_add` (knihovna
žádost po neshodě QR nezamítá, jen ji zablokuje pro schválení). Najednou mějte otevřenou (`claim`) nejvýš jednu žádost:
`operation_failed` nenese `pairing_id`. Od 10800 jde zařízení přidat jen s vyjednanou verzí 4
(`"protocol_versions":[1,2,3,4]`); `ap_device_approve_device_add` pak nejdřív pošle novému zařízení
účet a schválení dokončí knihovna sama po příchodu jeho podpisu – druhé volání před tím vrátí
`AP_INVALID_ARGUMENT` ([Obsah verze 10800](#obsah-verze-10800)).

Kódy chyb (makra v `<ithaca/ap/ap_c.h>`): `AP_OK` 0, `AP_INVALID_ARGUMENT` 1, `AP_NOT_FOUND` 2,
`AP_IO` 3, `AP_FORMAT` 4, `AP_UNSUPPORTED` 5, `AP_BUSY` 6, `AP_CANCELLED` 7, `AP_TIMEOUT` 8,
`AP_DEVICE` 9, `AP_INTERNAL` 10, `AP_VERIFICATION_FAILED` 11. QR text před
`ap_device_verify_pairing_qr` ořízne aplikace (jen okrajové bílé znaky; C API trim nemá).

Signatury (vše z `<ithaca/ap/ap_c.h>`; `int32_t` funkce vracejí `AP_OK` nebo kód chyby, text chyby
dá `ap_last_error`, jméno kódu `ap_error_name`). C API nemá dekodér hex ani parser JSON: `pairing_id`
přijde v JSON jako 32 hex znaků (malá písmena, 2 znaky = 1 bajt) a aplikace ho převede na 16 B sama
(JSON parser dle volby aplikace, např. cJSON). Verze „od“ = minimální `ap_api_version()`.

| Funkce | Výstup | Chyby |
|---|---|---|
| `uint32_t ap_api_version(void)` | verze sdílené knihovny (např. `10200`) | – |
| `const char* ap_error_name(int32_t code)` | statický text (`"InvalidArgument"` …), neuvolňovat | – |
| `int32_t ap_last_error(ap_buffer* out_text)` | text poslední chyby vlákna; uvolnit `ap_buffer_free` | – |
| `void ap_buffer_free(ap_buffer* buffer)` | uvolní a vynuluje; `{NULL, 0}` je dovolené | – |
| `int32_t ap_device_open(const uint8_t* options_json, size_t options_size, ap_device** out_device)` | `*out_device`; uvolnit `ap_device_free(device)` | `AP_INVALID_ARGUMENT` (špatný JSON, neznámý klíč, špatný typ hodnoty), `AP_BUSY`, `AP_NOT_FOUND`, `AP_FORMAT`, `AP_UNSUPPORTED`, `AP_VERIFICATION_FAILED`, `AP_IO` |
| `void ap_device_free(ap_device* device)` | odpojí se, uvolní objekt i zámek profilu | – |
| `int32_t ap_device_set_setting(ap_device* device, const char* key, const char* value)` | – (např. `"relay"`, `"relay.example.org"`) | `AP_INVALID_ARGUMENT` (neznámý klíč, hodnota, `relay` za běhu spojení) |
| `int32_t ap_device_connect(ap_device* device)` | – (spojení se pak navazuje a obnovuje samo) | `AP_INVALID_ARGUMENT` (chybí relay, už běží), `AP_UNSUPPORTED`, `AP_VERIFICATION_FAILED`, `AP_NOT_FOUND`, `AP_IO`, `AP_TIMEOUT`, `AP_BUSY` |
| `int32_t ap_device_wait_connected(ap_device* device, int32_t timeout_ms)` | – (čeká na vyřízené `hello`) | `AP_TIMEOUT`, `AP_IO` |
| `int32_t ap_device_wait_events(ap_device* device, int32_t timeout_ms, ap_buffer* out_json)` | JSON pole událostí v pořadí vzniku (UTF-8 bez koncové nuly, délka `size`); uvolnit `ap_buffer_free(&out)` | `AP_INVALID_ARGUMENT` (NULL) |
| `int32_t ap_device_pending_requests(const ap_device* device, ap_buffer* out_json)` | JSON pole čekajících žádostí (tvar `device_add_requested` bez `"event"`, navíc `"pairing_sas"` po `pairing_sas_ready`); uvolnit `ap_buffer_free` | `AP_INVALID_ARGUMENT` |
| `int32_t ap_device_claim_device_add(ap_device* device, const uint8_t* pairing_id, size_t size)` (od 10100) | – (`size` = 16) | `AP_INVALID_ARGUMENT` (neznámé `pairing_id`, bez závazku, už otevřená, zamítnutá), `AP_UNSUPPORTED` (bez verze 2), `AP_IO` (bez spojení) |
| `int32_t ap_device_verify_pairing_qr(ap_device* device, const uint8_t* pairing_id, size_t size, const char* qr_text)` (od 10100) | – (`AP_OK` = QR patří této žádosti a klíče sedí); `qr_text` bez okrajových bílých znaků ([pairing.md kap. 4](../ap/pairing.md)) | `AP_INVALID_ARGUMENT` (QR jiné žádosti, nebo žádost už neexistuje – rozliší `ap_device_pending_requests`), `AP_FORMAT`, `AP_UNSUPPORTED`, `AP_VERIFICATION_FAILED` (podvrh: zamítnout) |
| `int32_t ap_device_confirm_pairing_sas(ap_device* device, const uint8_t* pairing_id, size_t size)` (od 10200) | – | `AP_INVALID_ARGUMENT` (neznámé `pairing_id`, bez závazku, před `pairing_sas_ready`, po neshodě QR, už rozhodnutá) |
| `int32_t ap_device_approve_device_add(ap_device* device, const uint8_t* pairing_id, size_t size)` | – | `AP_INVALID_ARGUMENT` (u žádosti se závazkem: před `pairing_sas_ready`, bez ověřeného QR i bez `confirm_pairing_sas`), `AP_IO` |
| `int32_t ap_device_reject_device_add(ap_device* device, const uint8_t* pairing_id, size_t size)` | – | `AP_INVALID_ARGUMENT` (otevřená jiným zařízením, už rozhodnutá), `AP_IO` |

Události párování v JSON z `ap_device_wait_events` (id a bajty jsou hex text):

| Událost | Pole |
|---|---|
| `device_add_requested` | `pairing_id`, `device_name`, `device_class`, `new_device_id`, `client_address`, `expires_at`, `pairing_code`, `pairing_code_display`, `commitment` (bool), volitelně `replaces_device_id` |
| `pairing_sas_ready` | `pairing_id`, `pairing_sas` (6 číslic, text; pole `_display` není – zobrazení „042 917“ složí aplikace, např. `printf("%.3s %.3s", sas, sas + 3)`), `approver` (bool; `true` = toto zařízení schvaluje) |
| `pairing_commit_mismatch` | `pairing_id`, `new_device_id` (knihovna už žádost zamítla) |
| `device_add_claimed_elsewhere` | `pairing_id`, `claimed_by_device_id` |
| `device_add_resolved` | `pairing_id`, `outcome` (`approved` \| `rejected` \| `expired`), `by_this_device` |
| `operation_failed` | `operation` (např. `device_add_challenge`, `device_add_approve`, `device_add_pending`), `error` (jméno chyby, např. `already_resolved`, `peer_offline`, `version_incompatible`), `retry_after` |

```c
#include <ithaca/ap/ap_c.h>
#include <stdio.h>
#include <string.h>

/* Dodava aplikace (knihovna JSON parser nema; napr. cJSON):
   next_event - projde pole udalosti z ap_device_wait_events: vrati 1 a vyplni jmeno udalosti,
     pairing_id (16 B - hodnotu "pairing_id" prevede hex_to_bytes nize), pairing_sas (6 cislic + nula)
     a priznaky "approver" a "commitment"; 0 = konec pole.
   show_request - UI: "Naskenujte QR" a tlacitko "Porovnat kodem" (zapamatuje si pairing_id).
   mark_qr_verified / qr_was_verified - stav aplikace: QR teto zadosti proslo (chranit mutexem,
     sken bezi ve vlakne UI).
   user_confirms_sas - ukaze "042 917" a vrati 1, kdyz uzivatel potvrdi shodu s novym zarizenim. */
int next_event(const ap_buffer* events, size_t* position, char* name, size_t name_size,
               uint8_t pairing_id[16], char* sas, size_t sas_size, int* approver, int* commitment);
void show_request(const uint8_t pairing_id[16]);
void mark_qr_verified(const uint8_t pairing_id[16]);
int qr_was_verified(const uint8_t pairing_id[16]);
int user_confirms_sas(const char* sas);

/* Hex z JSON (male pismena, 2 znaky = 1 bajt) na bajty; 1 = ok. */
int hex_to_bytes(const char* hex, uint8_t* out, size_t size) {
    if (strlen(hex) != 2 * size) return 0;
    for (size_t i = 0; i < size; ++i) {
        unsigned value = 0;
        for (int half = 0; half < 2; ++half) {
            const char c = hex[2 * i + (size_t)half];
            const int digit = (c >= '0' && c <= '9') ? c - '0' : (c >= 'a' && c <= 'f') ? c - 'a' + 10 : -1;
            if (digit < 0) return 0;
            value = value * 16 + (unsigned)digit;
        }
        out[i] = (uint8_t)value;
    }
    return 1;
}

static void report(const char* what, int32_t code) {
    ap_buffer text = {0, 0};
    ap_last_error(&text);
    fprintf(stderr, "%s: %s %.*s\n", what, ap_error_name(code), (int)text.size, (const char*)text.data);
    ap_buffer_free(&text);
}

/* Vlakno UI: sken QR (QR prijde az po device_add_requested). */
void on_scan(ap_device* device, const uint8_t pairing_id[16], const char* qr_text) {
    int32_t code = ap_device_verify_pairing_qr(device, pairing_id, 16, qr_text);
    if (code == AP_INVALID_ARGUMENT) return;                       /* QR jine zadosti: zkusit dalsi */
    if (code == AP_VERIFICATION_FAILED) {                          /* podvrh: zamita aplikace */
        if ((code = ap_device_reject_device_add(device, pairing_id, 16)) != AP_OK) report("reject", code);
        return;
    }
    if (code != AP_OK) { report("verify_pairing_qr", code); return; }   /* FORMAT, IO: skenovat znovu */
    mark_qr_verified(pairing_id);
    if ((code = ap_device_claim_device_add(device, pairing_id, 16)) != AP_OK) report("claim", code);
}

/* Vlakno UI: zalozni cesta bez kamery (tlacitko "Porovnat kodem"). */
void on_compare_button(ap_device* device, const uint8_t pairing_id[16]) {
    const int32_t code = ap_device_claim_device_add(device, pairing_id, 16);   /* -> pairing_sas_ready */
    if (code != AP_OK) report("claim", code);
}

/* Vlakno udalosti: jedno kolo smycky. device: ap_device_open s {"protocol_versions":[1,2,3,4],
   "require_pairing_commitment":true}, pak ap_device_set_setting(device, "relay", ...),
   ap_device_connect a ap_device_wait_connected (viz tabulka signatur). */
void approver_events(ap_device* device) {
    ap_buffer events = {0, 0};
    int32_t code = ap_device_wait_events(device, 1000, &events);
    if (code != AP_OK) { report("wait_events", code); return; }
    size_t position = 0;
    char name[64], sas[8];
    uint8_t pairing_id[16];
    int approver = 0, commitment = 0;
    while (next_event(&events, &position, name, sizeof name, pairing_id, sas, sizeof sas, &approver, &commitment)) {
        if (strcmp(name, "device_add_requested") == 0 && commitment) {
            show_request(pairing_id);                                  /* nic neotevirat: ceka na sken / tlacitko */
        } else if (strcmp(name, "pairing_sas_ready") == 0 && approver) {
            if (qr_was_verified(pairing_id)) {                         /* QR proslo: schvalit rovnou */
                code = ap_device_approve_device_add(device, pairing_id, 16);
            } else if (user_confirms_sas(sas)) {                       /* bez QR: uzivatel porovnal 6 cislic */
                code = ap_device_confirm_pairing_sas(device, pairing_id, 16);
                if (code == AP_OK) code = ap_device_approve_device_add(device, pairing_id, 16);
            } else {
                code = ap_device_reject_device_add(device, pairing_id, 16);
            }
            if (code != AP_OK) report("decision", code);
        }
    }
    ap_buffer_free(&events);
}
```

## Tvary JSON

Jména polí jsou stejná jako v katalogu zpráv a v typech [`ap_control`](ap_control.md).

| Hodnota | Tvar |
|---|---|
| konfigurace zařízení | `{service_key, realm, device_info, account?, protocol_versions?, allow_phone_user_key?, require_pairing_commitment?, timing?, record_messages?, random?}` – `protocol_versions` výchozí `[4]`, `require_pairing_commitment` bool výchozí `true`; neznámý klíč = `AP_INVALID_ARGUMENT` |
| `device_info` | `{device_name, device_class, role, os_account, os_version, ap_version}` |
| `account` (zařízení) | `{user_id, user_public_key, signed_device_list, wrapped_user_key?}` |
| konfigurace relay | `{service_private_key, node, client_address, allow_phone_user_key?, max_devices?, cross_account_applications?, protocol_versions?, timing?, record_messages?, random?}` |
| `timing` | `{ping_interval_ms?, keepalive_timeout_ms?, unregistered_limit_ms?, handshake_timeout_ms?, max_unanswered_pings?, list_confirm_timeout_ms?}` (výchozí 25 000 / 60 000 / 2 100 000 / 30 000 / 4 / 30 000; `max_unanswered_pings` jen relay, 0 = bez meze; `list_confirm_timeout_ms` jen klient – mez verdiktu relay o nové verzi seznamu) |
| konfigurace relace | `{role: "caller" \| "target", session_id, session_token, peer_device_id, leg_node?, account: {user_id, user_public_key, realm, signed_device_list}, protocol_versions?, timing?: {handshake_timeout_ms?}, random?}` – obvykle ji skládá `ap_client_open_session` |
| událost relace | `{"event": jméno, …pole}`: `session_opened` (`peer_device_id`), `session_failed` (`reason` = výčet `handshake_failure`, `transport_reason`), `session_closed` (`reason` = výčet `close_reason`, `clean`), `device_list_changed` (`signed_device_list`, `version`) |
| stav relace | `{state, role, session_id, leg_node, device_id, peer_device_id, device_list_version, signed_device_list, bytes_sent, bytes_received}`; `state`: `handshake`, `open`, `closed` |
| důvod konce transportu | řídicí spojení: `peer`, `network`, `protocol` (transport porušil protokol, např. textová zpráva WebSocketu; ve stavu a v logu `protocol_error`); relace navíc `token_invalid` (kód 4001) a `pair_timeout` (kód 4002) |
| událost zařízení | `{"event": jméno, …pole}`; `hello_completed` nese `pending` (objekt, `id` hex) a navíc `pending_id` (id rozpracované operace samostatně, `""` = žádná); jména: `hello_completed`, `operation_failed`, `registration_created`, `registration_email_confirmed`, `registration_expired`, `registration_cancelled`, `registration_completed`, `device_add_created`, `device_add_code_ready`, `device_add_completed`, `device_add_ended`, `device_add_requested`, `device_add_decided`, `device_add_resolved_elsewhere`, `device_list_changed`, `devices_status_received`, `connect_accepted`, `incoming_session_received`, `connection_closed`; verze 2 (jména **automatu** `ap_client_*` / `ap_connection_*`; fasáda `ap_device_wait_events` používá jména z [`ap_device`](ap_device.md), tj. `mailbox_available` místo `mailbox_available_received`): `pairing_sas_ready` (`pairing_id`, `pairing_sas`, `approver`), `pairing_commit_mismatch` (`pairing_id`, `new_device_id`), `device_add_claimed_elsewhere` (`pairing_id`, `claimed_by_device_id`), `push_registered` (`platform`), `push_unregistered`, `mailbox_stored` (`item_id`, `target_device_id`, `expires_at`), `mailbox_fetched` (`items`, `more`), `mailbox_acked` (`item_ids`), `mailbox_available_received` (`pending_items`); verze 3 (od 10500): `contact_account_reset_received` (`user_id`; fasáda `contact_account_reset`), `invite_result_received` a `invite_status_received` navíc `box` (hex, jen u `done`); `device_add_code_ready` nese `pairing_qr`, `device_add_requested` `commitment` a `pairing_sas` |
| příkaz relay | `{"id", "awaits_result", "command": jméno, …pole}`; jména: `lookup_device`, `store_device_list`, `session_ready`, `start_registration`, `verify_registration_code`, `create_account`, `cancel_registration`, `start_device_add`, `verify_device_add_code`, `approve_device_add`, `reject_device_add`, `open_session`, `refresh_presence`, `close_transport`, `invite_create`, `invite_cancel`, `invite_fetch`, `invite_accept`, `invite_done`, `invite_reject`, `invite_status`, `contact_remove`, `group_edges_sync`; verze 2: `device_add_challenge` (`realm`, `user_id`, `pairing_id`, `nonce_a`), `device_add_reveal` (`realm`, `pairing_id`, `nonce_b`), `push_register` (`realm`, `user_id`, `device_id`, `platform`, `token` – tajemství), `push_unregister`, `mailbox_put` (`realm`, `user_id`, `from_device_id`, `target_device_id`, `own_device`, `box`, `expires_in`), `mailbox_fetch` (`…`, `device_id`, `max_items`), `mailbox_ack` (`…`, `device_id`, `item_ids`); `start_device_add` nese `commit`; verze 4 (od 10800): `device_add_account` (`realm`, `user_id`, `pairing_id`, `sealed` – hex, pro relay neprůhledné; předat novému zařízení jako oznámení `device_add_account_delivered`), `device_add_signed` (`realm`, `user_id`, `pairing_id`, `key_agreement_signature` – už ověřený automatem; uložit k žádosti a předat schvalujícímu zařízení jako `device_add_signature`), oba s výsledkem `ok` · `expired` · `not_allowed` · `peer_offline` · `unavailable`; `start_device_add` ve verzi 4 **nenese** `key_agreement_signature` (nesou ho jen žádosti verzí 1–3, které od 10800 automat nepřijme) |
| výsledek příkazu | `{"status", retry_after?, limit?, user_id?, email?, id?, registration_code?, expires_at?, account?, realm_policy?, pending?, user_public_key?, account_reset?, session_token?, leg_node?, handle?, box?, expires_in?, outcome?}`; `status`: `ok`, `invalid`, `not_allowed`, `expired`, `bad_code`, `throttled`, `realm_unknown`, `realm_full`, `realm_locked`, `peer_offline`, `already_resolved`, `stale_list`, `email_failed`, `unavailable`, `invite_invalid`, `invite_expired`, `contact_limit`, `mailbox_full`, `group_limit`, `group_member_limit`; verze 2 pole `item_id` (put), `items` + `more` (fetch) |
| `account` (výsledek `lookup_device`) | `{user_id, user_public_key, signed_device_list, device_list_hash?}` |
| `realm_policy` (výsledek `lookup_device`) | `{allow_phone_user_key?, max_devices?, cross_account_applications?}` |
| `pending` | `{kind, id, state, expires_at, user_id?, user_public_key?, device_list?, wrapped_user_key?}` |
| oznámení | `{"type": jméno zprávy, …pole podle CDDL}`; `type`: `register_email_confirmed`, `register_expired`, `device_add_pending`, `device_add_result`, `device_add_resolved`, `incoming_session`, `device_list_update`, `devices_status`; verze 2: `device_add_challenged`, `device_add_revealed`, `device_add_claimed`, `mailbox_available` (`device_add_pending` smí nést `commit`); verze 3: `contact_account_reset` (`user_id`), `invite_result` smí nést `box` (hex, jen `outcome` `done`; spojení nižší verze ho relay vypustí); verze 4 (od 10800): `device_add_account_delivered` (`pairing_id`, `sealed`; novému zařízení), `device_add_signature` (`pairing_id`, `key_agreement_signature`; schvalujícímu zařízení, které účet poslalo), `device_add_pending` ve verzi 4 nemá pole `key_agreement_signature` (takové oznámení relay spojení verze 1–3 nepošle). Pole `device_list` = hex bajtů `signed_device_list`. `bye` posílá `ap_server_close`. |
| záznam logu | `{timestamp_us, channel, level, message}` – `message` je zakódovaná událost katalogu |
| otevřená zpráva | `{"from": "device" \| "relay", "cbor": hex}` (jen s `record_messages`; obsahuje kódy a tokeny – jen testy) |
| stav zařízení | `{state, close_reason, registered, device_id, user_id, device_list_version, signed_device_list}`; `state`: `handshake`, `hello`, `ready`, `closed` |
| stav relay | `{closed, close_reason, authenticated, hello_done, device_state, device_id, device_signing_key, realm, user_id, device_info}` |

`close_reason` má hodnoty výčtu `close_reason` z katalogu logu a navíc `none` (spojení běží)
a `handshake_failed` (obal relay se nesestavil; důvod je v logu).

Která pole nese který příkaz a který výsledek k němu patří, říká tabulka na stránce
[`ap_control`](ap_control.md) a komentáře v `control_server.h`.

### Log

Jádro píše události do loggeru uvnitř sdílené knihovny (bez konzole a souboru). Záznam se uloží
do fronty toho objektu, nad kterým právě běží volání, a vyzvedne se `ap_client_take_log` /
`ap_server_take_log` / `ap_session_take_log`. Pořadí záznamů = pořadí kroků protokolu.
Volající je zapíše, kam potřebuje (relay: `ap_relay_line` udělá z každého řádek svého logu).

**Čas záznamu** (`timestamp_us`) je čas **předaný voláním**: `now_ms × 1000` toho volání, při
kterém záznam vznikl; u volání bez času (`close`, `transport_closed`, `notify`, …) poslední čas,
který objekt dostal. Systémové hodiny knihovna nečte, takže log je v testech opakovatelný a sedí
s časem volajícího. Jednotka a epocha pole se nezměnily (mikrosekundy od epochy UTC).

**`ap_event_encode`:** pole katalogu typu **text** smí v JSON chybět – zakóduje se jako `""`
(v logu „neznámé“). Díky tomu přidání textového pole do katalogu nerozbije volajícího, který ho
ještě neposílá (např. `write.target_realm`). Pole ostatních typů jsou povinná, neznámé pole je
chyba.

### Spojení nad sítí

<!-- doc-check
#include <ithaca/ap/ap_c.h>
const uint8_t* config_json; size_t config_size; const ap_device_keys* keys;
-->
```c
ap_buffer compat = {0, 0};
ap_relay_compat("relay.example.org", "0.1.0", NULL, 0, &compat);   /* JSON: compatible, relay_version, minimum_client_version, service_key */

/* config = konfigurace ap_client_create + "relay" (+ volitelne "transport", "reconnect") */
ap_connection* connection = NULL;
ap_connection_open(config_json, config_size, keys, &connection);  /* hned se vrati; spojuje vlakno knihovny */
ap_buffer events = {0, 0};
ap_connection_wait_events(connection, 1000, &events);             /* JSON pole; ceka nejdele 1 s */
ap_connection_start_registration(connection, "tomas@firma.cz");   /* operace jako ap_client_*, bez casu */
ap_connection_close(connection);                                  /* bye, zavreni linky, konec vlakna */
ap_connection_free(connection);
```

| Hodnota | Tvar |
|---|---|
| konfigurace spojení | pole konfigurace zařízení (viz výše) a navíc `relay` (`"relay.example.org"` nebo `"relay.example.org:8443"`), volitelně `transport` a `reconnect`. Pole `random` a `record_messages` se **odmítnou** – patří jen automatu bez sítě (testy) |
| `transport` | `{connect_timeout_ms, open_timeout_ms, test_root}`; `test_root` = certifikát (PEM nebo DER, hex), kterému se má věřit **místo** úložiště systému – **jen pro testy**. Volba, která by ověření certifikátu vypnula, neexistuje (neznámý klíč je chyba) |
| `reconnect` | `{enabled, first_delay_ms, max_delay_ms}`; výchozí zapnuto, 1 s až 30 s |
| události spojení | události automatu (jako `ap_client_take_events`) a události linky: `link_connecting {attempt}`, `link_opened {attempt, description}`, `link_connect_failed {attempt, reason, detail}` (`reason`: `dns`, `tcp`, `tls`, `certificate`, `websocket`, `timeout`), `link_closed {cause, code, reason, detail}`, `retry_scheduled {attempt, delay_ms}`, `connection_stopped` (poslední) |
| stav spojení | `{relay, link, attempt, state, close_reason, registered, device_id, user_id, device_list_version, signed_device_list}`; `link`: `connecting`, `open`, `waiting`, `stopped` |
| stav relace nad nohou | `{state, role, session_id, leg_node, device_id, peer_device_id, bytes_sent, bytes_received, stopped}` |

- Operace `ap_connection_*` selžou hned kódem `AP_IO`, když linka právě není otevřená
  (neukládají se na později).
- `ap_connection_open_session` bere událost `connect_accepted` nebo
  `incoming_session_received` tak, jak ji vrátil `wait_events`, a vrátí relaci s vlastním vláknem;
  `ap_session_connection_wait` dá naráz události (JSON) i přijatá data (bajty),
  `ap_session_connection_send` čeká při zahlcené lince (zpětný tlak).
- Klíče zařízení (`ap_device_keys`) musí spojení i jeho relace **přežít**.
- **Log** spojení (`ap_connection_take_log`, `ap_session_connection_take_log`) má
  `timestamp_us` ze **systémových hodin** – spojení běží ve skutečném čase.
- Chování (opakování po výpadku, zpětný tlak, kódy zavření nohy) popisuje
  [`ap_connection`](ap_connection.md).

### Relace mezi zařízeními

<!-- doc-check
#include <ithaca/ap/ap_c.h>
ap_client* client; const uint8_t* event_json; size_t event_size; uint64_t now_ms;
-->
```c
/* udalost connect_accepted (volajici) nebo incoming_session_received (cil) tak, jak ji vratil take_events */
ap_session* session = NULL;
ap_client_open_session(client, event_json, event_size, now_ms, &session);
ap_buffer out = {0, 0};
ap_session_take_output(session, &out);     /* prvni vystup = presne 32 B tokenu: prvni zprava WebSocketu nohy */
/* … dalsi vystupy jsou proud; bajty z nohy: ap_session_receive(session, data, size, now_ms) … */
/* po udalosti session_opened: ap_session_send / ap_session_take_received */
ap_session_close(session);                 /* zaviraci ramec; vyzvednout take_output a zavrit WebSocket */
ap_session_free(session);
```

Relace na automatu řídicího spojení nezávisí (má vlastní kopii seznamu), smí běžet na jiném
vlákně a přežije `ap_client_free`. Novější seznam od protějšku (`device_list_changed`) patří
uložit a předat `ap_client_accept_peer_device_list`.

## Primitiva

Od `AP_API_VERSION` 10100 C API zpřístupňuje i primitiva pod protokolem pro
aplikace a jiné jazyky. Chování, meze a chyby jsou stejné jako u funkcí C++, které volají
([core](core.md#kódování-textu-base32-crockford-base32-base45), [crypto](crypto.md#doplňky-hmac-sha1512-sha-256-po-částech-blake2b-argon2id-pbkdf2),
[io](io.md#soukromý-soubor-čtení-a-skartace), [ap_secure](ap_secure.md#zapečetění-pro-zařízení-sealtodevice-openfromdevice));
z Pythonu je volá `ithaca.ap.primitives` a `ithaca.crypto` ([ap_python](ap_python.md#9-přehled-primitiv-ithacacrypto-a-ithacaapprimitives)).

| Funkce | C++ pod ní |
|---|---|
| `ap_base32_encode(data, size, padding, out_text)`, `ap_base32_decode(text, text_size, padding, out_data)` | `core::base32Encode/Decode`; `padding` 1 = `Required`, 0 = `None` |
| `ap_crockford_encode(data, size, out_text)`, `ap_crockford_decode(text, text_size, mode, out_data)` | `core::crockfordEncode/Decode`; `mode`: `AP_CROCKFORD_CANONICAL (0)` \| `AP_CROCKFORD_HUMAN (1)` \| `AP_CROCKFORD_STRICT_CI (2)` |
| `ap_crockford_encode_bits(msb_bits, bits_size, symbol_count, group_size, out_text)`, `ap_crockford_decode_bits(text, text_size, expected_symbols, mode, skip_whitespace, out_msb_bits)` | `core::crockfordEncodeBits`, `core::crockfordDecodeBitsInto` (bitový proud MSB-first, seskupování) |
| `ap_base45_encode(data, size, out_text)`, `ap_base45_decode(text, text_size, out_data)` | `core::base45Encode/Decode` |
| `ap_sha256(data, size, out_digest)` | `crypto::sha256` (jednorázový SHA-256, 32 B) |
| `ap_hmac_sha1(key, key_size, data, size, out_mac)`, `ap_hmac_sha256(…)`, `ap_hmac_sha512(…)` | `crypto::hmacSha1`, `crypto::hmacSha256`, `crypto::hmacSha512` |
| `ap_blake2b(key, key_size, data, size, output_size, out_digest)` | `crypto::blake2bKeyed` (`key_size` 0 = bez klíče) |
| `ap_sha256_stream_create(&stream)`, `ap_sha256_stream_update(stream, data, size)`, `ap_sha256_stream_finish(stream, out_digest)`, `ap_sha256_stream_reset(stream)`, `ap_sha256_stream_free(stream)` | `crypto::Sha256Stream`; jeden objekt v jednu chvíli jen jedno vlákno (střídání se synchronizací smí) |
| `ap_argon2id(password, password_size, salt, salt_size, secret, secret_size, associated_data, associated_data_size, memory_kib, iterations, parallelism, output_size, out_key)` | `crypto::argon2idWithSecret` (prázdné `secret` a AAD = `argon2id`) |
| `ap_pbkdf2_hmac_sha256(password, password_size, salt, salt_size, iterations, output_size, out)`, `ap_pbkdf2_hmac_sha512(…)` | `crypto::pbkdf2HmacSha256` / `pbkdf2HmacSha512` (RFC 8018, bez globálního PSA zámku) |
| `ap_aead_derive_subkey(master_key, size, domain, domain_size, out_subkey)` | `crypto::deriveAeadSubkey` (32 B podklíč přes HKDF-SHA256) |
| `ap_aead_seal_page(key, key_size, domain, domain_size, role, page_index, plaintext, size, algorithm, out_record)`, `ap_aead_open_page(…)` | `crypto::sealAeadPage`, `crypto::openAeadPageInto` (`AP_AEAD_AES_256_GCM` / `AP_AEAD_CHACHA20_POLY1305`) |
| `ap_aead_derive_chunk_nonce(base_nonce, 12, chunk_index, out_nonce)`, `ap_aead_seal_chunk(…)`, `ap_aead_open_chunk(…)` | `crypto::deriveChunkNonce`, `crypto::sealAeadChunk*` / `openAeadChunk*` (`nonce == NULL && nonce_size == 0` = vložený náhodný nonce, `12 B` = externí nonce) |
| `ap_utf8_is_valid(data, size, out_valid)`, `ap_utf8_normalize_nfc(text, size, out_utf8)` | `util::isValidUtf8`, `util::normalizeUtf8Nfc` (RFC 3629, deterministické NFC bez ICU) |
| `ap_sanitize_filename(raw, raw_size, max_bytes, fallback, fallback_size, out_name)` | `util::sanitizeFilename` (traversal, BiDi RLO, Windows rezervy, ořez na hranici UTF-8) |
| `ap_seal_to_device_overhead_bytes()` | `secure::kSealToDeviceOverheadBytes` (82) |
| `ap_seal_to_device(plaintext, size, associated_data, size, recipient_device_id, 32, key_agreement_key, 65, out_sealed)` | `secure::sealToDevice` |
| `ap_verify_key_agreement_signature_for_account(signing_key, 65, key_agreement_key, 65, realm, user_id, signature, 64)` | `secure::verifyKeyAgreementSignatureForAccount` (před zapečetěním: účet příjemce `ap-ka/2`) |
| `ap_sign_add_account(user_private_key, 32, pairing_id, 16, nonce_a, 32, nonce_b, 32, signing_key, 65, key_agreement_key, 65, realm, user_id, out_signature)` | `secure::signAddAccount` |
| `ap_verify_add_account(user_public_key, 65, pairing_id, 16, nonce_a, 32, nonce_b, 32, signing_key, 65, key_agreement_key, 65, realm, user_id, signature, 64)` | `secure::verifyAddAccount` |
| `ap_open_from_device(keys, sealed, size, associated_data, size, out_plaintext)` | `secure::openFromDevice` |
| `ap_read_private_file(path, max_size, out_data)`, `ap_shred_file(path)` | `io::readPrivateFile`, `io::shredFile` (cesta UTF-8) |

- Výstupy jdou do `ap_buffer` (text bez koncové nuly, `size` = délka); uvolní je `ap_buffer_free`,
  která paměť **před uvolněním vynuluje** – platí i pro klíč z `ap_argon2id`, otevřená data z
  `ap_open_from_device` a obsah z `ap_read_private_file`. Tajné vstupy knihovna kopíruje jen do
  paměti, kterou po použití vynuluje.
- Návratové kódy jako u ostatních funkcí (`AP_OK`, `AP_INVALID_ARGUMENT`, `AP_NOT_FOUND`, `AP_IO`,
  `AP_FORMAT`, `AP_DEVICE`, `AP_INTERNAL`, `AP_VERIFICATION_FAILED`); které funkce vrací který, je u funkce
  C++ (odkazy výše). Vstupní ukazatel smí být `NULL`, když je jeho délka 0. Text chyby (`ap_last_error(&text)`,
  bez koncové nuly; pomocná `print_ap_error` z příkladů viz [crypto](crypto.md)) neobsahuje tajemství ani dekódovaná data.

Příklady v C jsou i u jednotlivých funkcí na stránkách C++.

<!-- doc-check
void print_ap_error(const char* what);
const uint8_t* pin; size_t pin_size; const uint8_t* salt;
-->
```c
#include <ithaca/ap/ap_c.h>
#include <stdio.h>

ap_buffer key = {0};
if (ap_argon2id(pin, pin_size, salt, 16, NULL, 0, NULL, 0, 19456, 2, 1, 32, &key) != AP_OK) {
    print_ap_error("argon2id");
    return 1;
}
/* … použít key.data, key.size … */
ap_buffer_free(&key);   /* vynuluje a uvolní */
```

## Závislosti

- Uvnitř: `core`, `log`, [`crypto`](crypto.md), [`net`](net.md), `ap_codec`, `ap_events`,
  `ap_secure`, `ap_identity`, `ap_control`, `ap_transport`, `ap_connection`,
  nlohmann/json, mbedTLS – vše přilinkované staticky a **neexportované**.
- Systémové knihovny: Windows `bcrypt`, `crypt32`, `ws2_32`; macOS `Security.framework`,
  `CoreFoundation`; Linux jen libc a vlákna.
- Připojení z CMake: `target_link_libraries(muj-cil PRIVATE ithaca::ap_shared)`,
  `#include <ithaca/ap/ap_c.h>`. Kdo linkuje jádro staticky do vlastního programu
  a hlavičku používá bez sdílené knihovny, definuje `AP_STATIC`.

## Sestavení a instalace

- Soubor vzniká v **`<build>/ap/`** (`build-win/ap/ap.dll`, `build-linux/ap/libap.so`,
  `build-mac/ap/libap.dylib`) – stejné místo pro všechny generátory.
- **Export:** Windows `__declspec(dllexport)` z makra `AP_API` (žádný soubor `.def`); Linux
  skrytá viditelnost, `--exclude-libs,ALL` a seznam exportů linkeru (jen `ap_*`); macOS skrytá viditelnost a seznam exportů
  `_ap_*`. Statické cíle knihovny se překládají jako kód nezávislý na umístění
  (`ITHACA_LIB_POSITION_INDEPENDENT_CODE`, výchozí `ON`).
- **Instalace** knihovny a hlavičky (mimo výchozí instalaci):
  `cmake --install <build> --component ap --prefix <kam>` → `bin/` nebo `lib/` a
  `include/ithaca/ap/ap_c.h` a `include/ithaca/core/c_buffer.h`.

## Vlákna a real-time

Nic není `RT-SAFE`. Text poslední chyby je uložený pro každé vlákno zvlášť. Logger uvnitř
knihovny má vlastní vlákno pro zápis; do protokolu nezasahuje. Každé `ap_connection`
a `ap_session_connection` má jedno vlastní vlákno; `*_free` na ně počká.

## Příklad

<!-- doc-check
#include <string.h>
uint64_t now_ms; const uint8_t* data; size_t size;
-->
```c
#include <ithaca/ap/ap_c.h>

ap_server* connection = NULL;
const char* config = "{\"service_private_key\":\"…64 hex…\",\"node\":\"1\",\"client_address\":\"198.51.100.24\"}";
if (ap_server_create((const uint8_t*)config, strlen(config), now_ms, &connection) != AP_OK) {
    ap_buffer text = {0, 0};
    ap_last_error(&text);          /* text chyby tohoto vlákna */
    ap_buffer_free(&text);
}
ap_server_receive(connection, data, size, now_ms);     /* bajty ze sítě */
ap_buffer commands = {0, 0};
ap_server_take_commands(connection, &commands);        /* JSON pole příkazů */
/* … relay odpoví: ap_server_complete(connection, id, result_json, result_size, now_ms) … */
ap_buffer_free(&commands);
ap_server_free(connection);
```

## Testy

| Test | Co ověřuje |
|---|---|
| `test_ap_c_api` | proti sdílené knihovně: hlavička jde přeložit čistým C (`header_check.c`), s `core/c_buffer.h` v obou pořadích (`header_order_check.c`), `ap_device_session_wake(NULL)`, verze, jména chyb, NULL argumenty, chyba nechá text a žádný objekt, chat (id konverzací a rámce proti vektorům, nadbytečný klíč, služba nad profilem: zapnutí, nastavení, předání událostí), handshake a `hello` mezi oběma automaty, fronty logu a čas záznamu z volání, `offer_notification`, `pending_id`, důvod `protocol`, chyby založení relace; funkce nad sítí: NULL a špatné argumenty, volba vypínající ověření certifikátu se odmítne, spojení na zavřený port (události, log, stav, operace s `AP_IO`), zavření a uvolnění |
| `test_ap_c_extension` | `c_extension::makeCallbackDeviceKeys` proti objektové knihovně `ithaca::ap_c`: NULL a chybějící volání, selhání volání = `Device` bez `destroy`, podpis a ECDH skutečnými klíči P-256, jméno úložiště, `destroy` jen po `out_arm` a právě jednou |
| `test_ap_python` | celé rozhraní přes Python: seznam funkcí hlavičky = funkce v knihovně = funkce použité balíčkem; na Linuxu a macOS i to, že knihovna neexportuje nic dalšího (`nm`); toky proti vektorům – viz [`ap_python`](ap_python.md) |

## Hooky

Žádné.

## Co zatím chybí

- Cesta přes HTTP proxy a přímá cesta
  ([`ap_transport`](ap_transport.md#co-zatím-chybí)).
- Skutečný čip (TPM, Secure Enclave): klíče zařízení jsou zatím softwarové (v profilu v souboru
  jen pro uživatele). Místní IPC ke službě na pozadí.
- Balíček wheel; dnes se knihovna hledá ve složce sestavení ([`ap_python`](ap_python.md)).
