// @component ap_c
// @purpose   Ploche C API ap pro sdilenou knihovnu: automat zarizeni, automat relay, relace mezi zarizenimi, koder logu, otisky a softwarove klice, nad siti dotaz compat, ridici spojeni a relace nad datovou nohou, a fasada zarizeni s profilem na disku.
// @depends   -
// @thread    any
//
// Jedine exportovane rozhrani sdilene knihovny `ap` (ap.dll / libap.so / libap.dylib).
// Nad nim stoji balicek Pythonu `ap` (python/ithaca/ap), ktery deklarace cte primo z tohoto souboru.
//
// Pravidla rozhrani:
//   - Kazda funkce vraci kod chyby (AP_OK = 0). Text posledni chyby vlakna da
//     ap_last_error(). Pres hranici nejde zadna vyjimka.
//   - Objekty jsou nepruhledne ukazatele (ap_client, ap_server, ap_session, ap_device_keys,
//     ap_connection, ap_session_connection, ap_device, ap_device_session, ap_sha256_stream); uvolnuje je
//     prislusna funkce *_free (NULL je dovoleny).
//   - Pamet vracena knihovnou je vzdy ap_buffer; uvolnuje ji ap_buffer_free. Pri chybe
//     funkce vystupni buffer nevyplni (zustane {NULL, 0}).
//   - Bajty se predavaji jako (ukazatel, delka). Texty jsou UTF-8 ukoncene nulou.
//   - Slozene hodnoty (konfigurace, udalosti, prikazy, vysledky, oznameni, stav) jdou pres
//     hranici jako JSON v UTF-8; bajtova pole jsou v nem hex malymi pismeny. Tvary popisuje
//     docs/api/ap_c.md. Neznamy klic ve vstupnim JSON je chyba (AP_INVALID_ARGUMENT).
//   - Cas se predava: `now_ms` = milisekundy od 1. 1. 1970 UTC. Knihovna nema hodiny, sokety
//     ani vlakna; bajty ze site a do site nosi volajici (receive / take_output). Zaznamy logu
//     (take_log) nesou v `timestamp_us` cas posledniho volani nad objektem, ktere cas predalo
//     (now_ms * 1000) - log je deterministicky i v case; systemove hodiny se nectou.
//   - Jeden objekt patri jednomu vlaknu (ruzne objekty smeji bezet na ruznych vlaknech).
//   - Vyjimka z poslednich dvou bodu jsou funkce nad siti (ap_relay_compat, ap_connection_*,
//     ap_session_connection_*; od verze 1.2.0) a fasada (ap_device_*; od verze 1.3.0): ty sit,
//     hodiny a vlakno maji - kazde spojeni
//     obsluhuje vlastni vlakno uvnitr knihovny, cas se nepredava (ctou se systemove hodiny, i do
//     `timestamp_us` logu) a funkce jednoho objektu smi volat vice vlaken. Vysledky se ctou
//     frontou s cekanim (wait_events / wait); z vlakna spojeni se do aplikace nic nevola.
//     Certifikat relay se overuje ulozistem systemu; vypnout to nejde.
//   - Do logu ani do JSON udalosti nejdou tajemstvi; kody z telefonu a tokeny jsou jen v
//     prikazech a udalostech, ktere je nesou z povahy veci (verify_*_code, connect_accepted).
//
// Deklarace mezi znackami AP-CDEF-BEGIN a AP-CDEF-END musi zustat v podmnozine C, kterou
// umi cffi (zadna podminena kompilace, zadna makra s parametry). Jedine vyjimky jsou straze
// `#ifndef ITHACA_AP_BUFFER_DEFINED` / `#endif` kolem ap_buffer (sdilene s <ithaca/core/c_buffer.h>)
// a `#ifndef ITHACA_AP_DEVICE_KEYS_CALLBACKS_DEFINED` / `#endif` kolem ap_device_keys_callbacks
// (sdilene s <ithaca/crypto/c_device_keys.h>); obe dvojice hlavicek smi byt v jednom prekladu
// v libovolnem poradi. Nacitac balicku Pythonu radky `#ifndef` a `#endif` pred predanim cffi vypusti.
#ifndef ITHACA_AP_AP_C_H
#define ITHACA_AP_AP_C_H

#include <stddef.h>
#include <stdint.h>

#if defined(AP_STATIC)
#  define AP_API
#elif defined(_WIN32)
#  if defined(AP_BUILDING_SHARED)
#    define AP_API __declspec(dllexport)
#  else
#    define AP_API __declspec(dllimport)
#  endif
#else
#  define AP_API __attribute__((visibility("default")))
#endif

#ifdef __cplusplus
extern "C" {
#endif

/* AP-CDEF-BEGIN */

// Verze rozhrani: hlavni * 10000 + mensi * 100 + oprava. Hlavni cislo roste pri zmene, ktera
// rozbije stavajici volani; mensi pri pridani funkce. Rozhrani ap_* zacina na 1.0.0 (nastupce
// predchoziho rozhrani 2.0.0 se stejnymi funkcemi pod novym jmenem; zpetna kompatibilita neni). Volajici prijme knihovnu se stejnym hlavnim cislem a aspon takovou verzi, s jakou
// byl prelozen (balicek Pythonu ap to kontroluje pri nacteni).
// 10100 (jeden balik doplnku S19, jen pridava):
// - relace: ap_device_session_wake, ap_session_connection_wake (udalost / pole "woken"), straz
//   ITHACA_AP_BUFFER_DEFINED pro <ithaca/core/c_buffer.h>; v C++ makeCallbackDeviceKeys
//   v ap_c_extension.h;
// - primitiva: ap_base32_* / ap_crockford_* / ap_base45_*, ap_hmac_sha1 / sha512, ap_blake2b,
//   ap_sha256_stream_*, ap_argon2id, ap_seal_to_device*, ap_open_from_device,
//   ap_verify_key_agreement_signature, ap_read_private_file, ap_shred_file;
// - verze 2 ridicich zprav (parovani se zavazkem a QR, offline schranka, push), ap_pairing_*,
//   ap_*_claim_device_add, ap_*_verify_pairing_qr, ap_*_register_push / unregister_push,
//   ap_*_mailbox_put / fetch / ack, ap_device_seal_to_device, ap_device_open_from_device,
//   ap_device_connect_to_failure;
// - katalog udalosti aplikace: ap_app_catalog_create / encode / free.
// 10200 (revize bezpecnosti parovani v2, jen pridava): ap_*_confirm_pairing_sas; volba
// "require_pairing_commitment" (konfigurace klienta, options ap_device_open); "key_agreement_signature"
// kontaktu (ap_device_set_contact_peers); *_wake smi bezet soubezne s *_free; funkce, ktere frontu
// vybiraji (take_* / wait_events), s NULL vystupem nic nevyberou.
// 10300 (identita vlastniho uctu a profilu, jen pridava): ap_device_self_user_key,
// ap_device_profile_created.
// 10400 (jen pridava): ap_device_signed_device_list; udalost operation_failed nese "request_ref"
// (hex id odmitnuteho pozadavku); device_add_completed a device_add_ended nesou "pairing_id";
// ap_device_status nese "pairing_id" (B) a nastaveni
// "connection.user_disconnected" (true | false, meni se i za spojeni).
// 10500 (jen pridava; ridici zpravy verze 3, options "protocol_versions":[1,2,3]):
// ap_device_invite_done_box; udalosti invite_result_received a invite_status_received nesou
// "box" (hex, jen u outcome done, kdyz ho tvurce poslal); nova udalost contact_account_reset
// (ap_device) / contact_account_reset_received (automat) s "user_id"; operation_failed u
// group_edges_sync nese "remove" (priznak odmitnuteho pozadavku); ap_client_set_own_device_name,
// ap_connection_set_own_device_name, ap_device_set_own_device_name; casova mez
// "list_confirm_timeout_ms" v "timing".
// 10600 (jen pridava): ap_same_device_name - porovnani jmen zarizeni podle pravidla nahrazeni seznamu.
// 10700 (jen pridava): podpis dohodoveho klice vazany na ucet (ap-ka/2) -
// ap_device_keys_describe_for_account, ap_verify_key_agreement_signature_for_account; podpis uctu
// pri pridani zarizeni (ap-add-account/1) - ap_sign_add_account, ap_verify_add_account.
// 10800 (zdokumentovana bezpecnostni vyjimka z add-only, CHANGELOG): podpis bez uctu (ap-ka/1) uz
// neplati nikde - ap_verify_key_agreement_signature vraci vzdy AP_VERIFICATION_FAILED,
// ap_device_keys_describe uz nevraci "key_agreement_signature", seznam zarizeni prijme jen zaznamy
// s ap-ka/2 pro svuj ucet; kontakt v ap_device_set_contact_peers potrebuje "realm" a "user_id";
// ridici zpravy verze 4 (pridani zarizeni vazane na ucet: device_add_account, device_add_signed,
// device_add_account_delivered, device_add_signature; device_add_request pod verzi 4 =
// version_incompatible).
// 10900 (jen pridava): ap_device_connect_to_retry_after - typovany duvod odmitnuti spojeni a pocet
// sekund, po ktere relay zada dalsi pokus nezkouset (retry_after u throttled a unavailable).
// 11000 (zdokumentovana bezpecnostni vyjimka z add-only, CHANGELOG): ve verzi 4 ridicich zprav nese
// vysledek invite_fetch a oznameni invite_request ucet protejsku podle relay ("peer_user_id"). Relay
// (ap_server_*) ho na spojeni verze 4 musi poslat; klient verze 4 vysledek nebo oznameni bez nej
// odmitne jako neplatne. Udalosti invite_fetched / invite_request_received nesou "peer_user_id".
// 11100 (jen pridava): udalost device_add_started nese "pairing_id"; konec spojeni ukonci rozpracovane
// pridani tohoto zarizeni hned (device_add_ended "commitment_lost", u automatu discard_reason "link_closed");
// odpoved na zahozenou starsi device_add_request se ignoruje (log device_add_reply_ignored stale_request).
// 11200 (jen pridava): udalost device_add_ended nese "detail" - duvod zahozeni z automatu ("not_confirmed"
// = zrusil uzivatel, jinak selhani overeni, napr. "account_invalid"); u ostatnich koncu "".
// 11300 (add-only): new event pairing_signature_invalid {"pairing_id"} on the approving device when the
// new device's key agreement signature does not verify for its own account (the request is rejected).
// 11400 (jen pridava): ap_pbkdf2_hmac_sha256 a ap_pbkdf2_hmac_sha512 (PBKDF2 RFC 8018 bez PSA zamku),
// overene klice zarizeni "signing_key", "key_agreement_key" a "key_agreement_signature" v JSON
// ap_device_devices, sdilena straz ITHACA_AP_DEVICE_KEYS_CALLBACKS_DEFINED s <ithaca/crypto/c_device_keys.h>.
#define AP_API_VERSION 11400

// Kody chyb (shodne s ithaca::ErrorCode).
#define AP_OK 0
#define AP_INVALID_ARGUMENT 1
#define AP_NOT_FOUND 2
#define AP_IO 3
#define AP_FORMAT 4
#define AP_UNSUPPORTED 5
#define AP_BUSY 6
#define AP_CANCELLED 7
#define AP_TIMEOUT 8
#define AP_DEVICE 9
#define AP_INTERNAL 10
#define AP_VERIFICATION_FAILED 11

// Pamet vracena knihovnou. Uvolnuje ap_buffer_free. Totozny typ je v <ithaca/core/c_buffer.h>.
#ifndef ITHACA_AP_BUFFER_DEFINED
#define ITHACA_AP_BUFFER_DEFINED 1
typedef struct ap_buffer {
    uint8_t* data;
    size_t   size;
} ap_buffer;
#endif

typedef struct ap_device_keys ap_device_keys;
typedef struct ap_client ap_client;
typedef struct ap_server ap_server;
typedef struct ap_session ap_session;
typedef struct ap_connection ap_connection;
typedef struct ap_session_connection ap_session_connection;
typedef struct ap_device ap_device;
typedef struct ap_device_session ap_device_session;
typedef struct ap_sha256_stream ap_sha256_stream;
typedef struct ap_app_catalog ap_app_catalog;

// ---- Obecne ----

// Verze rozhrani sdilene knihovny (AP_API_VERSION v dobe prekladu knihovny).
AP_API uint32_t ap_api_version(void);
// Uvolni pamet bufferu a bezpecne vynuluje jeho obsah (secureZero) i ukazatel. NULL i prazdny buffer jsou dovolene.
AP_API void ap_buffer_free(ap_buffer* buffer);
// Text posledni chyby tohoto vlakna (UTF-8, anglicky, bez tajemstvi); prazdny, kdyz posledni
// volani uspelo.
AP_API int32_t ap_last_error(ap_buffer* out_text);
// Strukturovana diagnostika posledni chyby tohoto vlakna jako JSON:
// {"code":int,"error_name":"...","category":"...","detail":"..."}.
AP_API int32_t ap_last_error_json(ap_buffer* out_json);
// Jmeno kodu chyby ("InvalidArgument"); staticky retezec, neuvolnuje se.
AP_API const char* ap_error_name(int32_t code);

// ---- Klice zarizeni (softwarove i hardwarove pres callbacky) ----

// Vtable pro vnejsi/hardwarove uloziste klicu zarizeni (Android Keystore, Apple Secure Enclave,
// Windows TPM 2.0 aj.). Vsechny 4 krypto callbacky jsou povinne; key_store_name, destroy a
// delete_keys jsou nepovinne (NULL = vychozi "external", bez uvolneni, resp. AP_UNSUPPORTED).
// destroy(user_data) se vola prave jednou pri zaniku vytvoreneho objektu (nevola se, pokud vytvoreni selze).
// Totozny typ je v <ithaca/crypto/c_device_keys.h>.
#ifndef ITHACA_AP_DEVICE_KEYS_CALLBACKS_DEFINED
#define ITHACA_AP_DEVICE_KEYS_CALLBACKS_DEFINED 1
typedef struct ap_device_keys_callbacks {
    // Verejny podpisovy klic P-256 (65 B SEC1 uncompressed). Vraci AP_OK (0) pri uspechu.
    int32_t (*signing_public_key)(void* user_data, uint8_t* out_key, size_t out_capacity);
    // Verejny dohodovy klic P-256 (65 B SEC1 uncompressed). Vraci AP_OK (0) pri uspechu.
    int32_t (*agreement_public_key)(void* user_data, uint8_t* out_key, size_t out_capacity);
    // Podpis ECDSA-P256-SHA256 (surovy r || s, 64 B). Vraci AP_OK (0) pri uspechu.
    int32_t (*sign)(void* user_data, const uint8_t* message, size_t message_size, uint8_t* out_sig, size_t out_capacity);
    // ECDH dohodovym klicem (peer_public_key 65 B SEC1 -> 32 B souradnice X). Vraci AP_OK (0) pri uspechu.
    int32_t (*agree)(void* user_data, const uint8_t* peer_public_key, size_t peer_key_size, uint8_t* out_secret,
                     size_t out_capacity);
    // Volitelne jmeno uloziste (UTF-8, napr. "secure_enclave", "tpm", "keystore"); NULL = "external".
    const char* (*key_store_name)(void* user_data);
    void* user_data;
    // Volitelny destruktor zavolany pri uvolneni adapteru; smi byt NULL.
    void (*destroy)(void* user_data);
    // Volitelne smazani klicu ve vnejsim/HW ulozisti; NULL = AP_UNSUPPORTED.
    int32_t (*delete_keys)(void* user_data);
} ap_device_keys_callbacks;
#endif

// Nova nahodna softwarova identita zarizeni.
AP_API int32_t ap_device_keys_generate(ap_device_keys** out_keys);
// Identita ze serializovaneho tvaru (64 B: podpisovy a dohodovy skalar). Jen pro testy.
AP_API int32_t ap_device_keys_from_serialized(const uint8_t* data, size_t size, ap_device_keys** out_keys);
// Identita zarizeni nad vnejsim/HW ulozistem klicu pres callback vtable.
AP_API int32_t ap_device_keys_from_callbacks(const ap_device_keys_callbacks* callbacks, ap_device_keys** out_keys);
// Serializovany tvar (64 B). Jen pro testy - je to soukromy klic (u HW klicu vraci AP_UNSUPPORTED).
AP_API int32_t ap_device_keys_serialize_for_tests(const ap_device_keys* keys, ap_buffer* out_data);
// JSON {"signing_key","key_agreement_key","device_id"} (od 10800 bez "key_agreement_signature" -
// podpis pro ucet vraci ap_device_keys_describe_for_account).
AP_API int32_t ap_device_keys_describe(const ap_device_keys* keys, ap_buffer* out_json);
// Od 10700: jako ap_device_keys_describe, ale "key_agreement_signature" je ap-ka/2 vazany na ucet
// (realm, user_id) - tento tvar patri do seznamu zarizeni a k parovani. realm: [a-z][a-z0-9-]{0,31},
// user_id: "u_" + 32 hex malymi. Chyby: INVALID_ARGUMENT (NULL, realm nebo user_id mimo format), DEVICE.
AP_API int32_t ap_device_keys_describe_for_account(const ap_device_keys* keys, const char* realm, const char* user_id,
                                                   ap_buffer* out_json);
// Smaze klice ulozene ve vnejsim/HW ulozisti (u softwarovych klicu nebo NULL callbacku vraci AP_UNSUPPORTED).
AP_API int32_t ap_device_keys_delete_hardware(ap_device_keys* keys);
AP_API void ap_device_keys_free(ap_device_keys* keys);

// Prisny prevod podpisu ECDSA-P256 z ASN.1 DER na kanonicky 64B surovy podpis r || s (Low-S).
AP_API int32_t ap_p256_der_to_raw64(const uint8_t* der_sig, size_t der_size, ap_buffer* out_raw64);

// ---- Klic sluzby relay ----

// Novy nahodny soukromy klic sluzby X25519 (32 B). Je to tajemstvi relay.
AP_API int32_t ap_service_key_generate(ap_buffer* out_private_key);
// Verejny klic sluzby (32 B) k soukromemu; relay ho vydava v odpovedi `compat`.
AP_API int32_t ap_service_public_key(const uint8_t* private_key, size_t size, ap_buffer* out_public_key);

// ---- Otisky, parovaci kod, seznam zarizeni ----

// Otisk klice (32 B). role: "device" (klic P-256, 65 B), "user" (P-256, 65 B), "service" (X25519, 32 B).
AP_API int32_t ap_fingerprint(const char* role, const uint8_t* key, size_t key_size, ap_buffer* out_fingerprint);
// Otisk nebo parovaci kod jako text. form: "hex" (64 znaku), "display" (4 radky po 4 skupinach), "short".
AP_API int32_t ap_fingerprint_text(const uint8_t* fingerprint, size_t size, const char* form, ap_buffer* out_text);
// Parovaci kod (32 B) z podpisoveho klice noveho zarizeni a uzivatelskeho klice uctu.
AP_API int32_t ap_pairing_code(const uint8_t* signing_key, size_t signing_key_size, const uint8_t* user_public_key,
                                     size_t user_public_key_size, ap_buffer* out_code);
// ---- Parovani se zavazkem (verze 2; docs/ap/pairing.md) ----
// Vstupy jsou JSON s bajty v hex: "pairing_id" (16 B), "signing_key" a "key_agreement_key" noveho
// zarizeni (65 B), "user_public_key" (65 B), "nonce_a" / "nonce_b" (32 B), "commit" (32 B).
// Zavazek noveho zarizeni (32 B) = SHA-256("ap-pair-commit/1" || signing_key || key_agreement_key || nonce_b).
AP_API int32_t ap_pairing_commit(const uint8_t* signing_key, size_t signing_key_size, const uint8_t* key_agreement_key,
                                 size_t key_agreement_key_size, const uint8_t* nonce_b, size_t nonce_b_size,
                                 ap_buffer* out_commit);
// Overi odhalene nonce_b proti zavazku. AP_VERIFICATION_FAILED = nesedi (mozny podvrh relay).
AP_API int32_t ap_pairing_verify_commit(const uint8_t* commit, size_t commit_size, const uint8_t* signing_key,
                                        size_t signing_key_size, const uint8_t* key_agreement_key,
                                        size_t key_agreement_key_size, const uint8_t* nonce_b, size_t nonce_b_size);
// Kratky overovaci kod (6 cislic, napr. "042917"). params_json: {"pairing_id","signing_key",
// "key_agreement_key","user_public_key","nonce_a","nonce_b"}. Kod je k zobrazeni, ne do logu.
AP_API int32_t ap_pairing_sas(const uint8_t* params_json, size_t params_size, ap_buffer* out_text);
// Text QR noveho zarizeni "AP-PAIR:1:<32 hex pairing_id>:<64 hex tag>" (107 znaku, alfanumericky
// rezim QR; nic tajneho). params_json: {"pairing_id","signing_key","key_agreement_key","user_public_key","commit"}.
AP_API int32_t ap_pairing_qr_text(const uint8_t* params_json, size_t params_size, ap_buffer* out_text);
// Rozebere text QR (prisne) do JSON {"version","pairing_id","tag"}. AP_FORMAT = neni to QR parovani,
// AP_UNSUPPORTED = jina verze.
AP_API int32_t ap_pairing_qr_parse(const char* qr_text, ap_buffer* out_json);
// Overi text QR proti zadosti (params_json jako u ap_pairing_qr_text). AP_OK = sedi;
// AP_VERIFICATION_FAILED = klice nesedi (podvrh); AP_INVALID_ARGUMENT = QR jine zadosti;
// AP_FORMAT / AP_UNSUPPORTED jako ap_pairing_qr_parse.
AP_API int32_t ap_pairing_qr_verify(const char* qr_text, const uint8_t* params_json, size_t params_size);

// Rozebere signed_device_list (obal i obsah; podpis seznamu NEOVERUJE) do JSON
// {"version","list_hash","previous_list_hash","user_id","realm","issued_at","devices":[...]}.
AP_API int32_t ap_device_list_describe(const uint8_t* signed_device_list, size_t size, ap_buffer* out_json);
// Od 10600: *out_same = 1, kdyz maji jmena a a b stejne jmeno zarizeni podle pravidla nahrazeni seznamu
// (identity::sameDeviceName: bez ohledu na velikost pismen ASCII, Latin-1 a Latin Extended-A; jinak
// presne). Aplikace tim pred schvalenim zjisti, ktere zarizeni nove nahradi. Chyby: INVALID_ARGUMENT
// (a, b nebo out_same je NULL; a nebo b neni platne UTF-8).
AP_API int32_t ap_same_device_name(const char* a, const char* b, int32_t* out_same);

// ---- Log udalosti ----

// Zakoduje udalost katalogu. fields_json = objekt {jmeno pole: hodnota} se vsemi poli udalosti
// (id a otisky jako hex, "" = nezname). Chybejici pole typu text se zakoduje jako "" (pole, ktere
// do katalogu pribylo, tak nerozbije starsiho volajiciho); ostatni typy chybet nesmeji a nezname
// pole je chyba. Vysledek: JSON {"channel","level","message"}.
AP_API int32_t ap_event_encode(const char* event_name, const uint8_t* fields_json, size_t fields_size,
                                     ap_buffer* out_json);
// Radek relay (vcetne LF) ze zaznamu logu: cas v mikrosekundach, uroven ("INFO"), kanal a zprava udalosti.
AP_API int32_t ap_relay_line(uint64_t timestamp_us, const char* level, const char* channel, const char* message,
                                   ap_buffer* out_line);
// Zkraceny e-mail do logu ("tomas@firma.cz" -> "t***@firma.cz").
AP_API int32_t ap_email_hint(const char* email, ap_buffer* out_text);
// Katalog udalosti jako JSON pole [{"event","level","channel","fields":[{"name","type"}]}].
AP_API int32_t ap_event_catalog(ap_buffer* out_json);
// Katalog udalosti aplikace (stejny koder a format zpravy jako katalog protokolu; od 10100).
// catalog_json = {"enums": {"<jmeno>": ["hodnota", ...]}, "events": [{"event", "level" ("info",
// "warning", ...), "channel" (ne "ap.*"), "fields": [{"name", "type"}]}]}; type = text, integer,
// seconds, boolean, id16, id32, fingerprint nebo "enum:<jmeno>". Neznamy klic, neznamy typ ci vycet,
// duplicitni jmeno udalosti / pole = AP_INVALID_ARGUMENT. Uvolnuje ap_app_catalog_free.
AP_API int32_t ap_app_catalog_create(const uint8_t* catalog_json, size_t catalog_size, ap_app_catalog** out_catalog);
AP_API void ap_app_catalog_free(ap_app_catalog* catalog);
// Zakoduje udalost katalogu aplikace; pravidla fields_json a vysledek {"channel","level","message"}
// jako ap_event_encode. Katalog smi soubezne pouzivat vic vlaken (jen cteni).
AP_API int32_t ap_app_catalog_encode(const ap_app_catalog* catalog, const char* event_name, const uint8_t* fields_json,
                                       size_t fields_size, ap_buffer* out_json);

// ---- Automat zarizeni (obal relay + seznam zarizeni + ridici zpravy) ----

// config_json: {"service_key","realm","device_info":{...}, volitelne "account":{"user_id",
// "user_public_key","signed_device_list","wrapped_user_key"}, "protocol_versions":[..],
// "allow_phone_user_key":bool, "require_pairing_commitment":bool (vychozi false, od 10200),
// "timing":{"ping_interval_ms","keepalive_timeout_ms","unregistered_limit_ms","handshake_timeout_ms","max_unanswered_pings","list_confirm_timeout_ms"},
// "record_messages":bool, "random":hex (jen testy: pevna fronta nahody)}. `keys` musi prezit automat.
AP_API int32_t ap_client_create(const uint8_t* config_json, size_t config_size, const ap_device_keys* keys,
                                      uint64_t now_ms, ap_client** out_client);
AP_API void ap_client_free(ap_client* client);
// Bajty prijate ze site.
AP_API int32_t ap_client_receive(ap_client* client, const uint8_t* data, size_t size, uint64_t now_ms);
// Bajty k odeslani do site (vyprazdni frontu; smi byt prazdne).
AP_API int32_t ap_client_take_output(ap_client* client, ap_buffer* out_data);
// Casovace (mez handshaku, ping, ticho).
AP_API int32_t ap_client_tick(ap_client* client, uint64_t now_ms);
// Kdy nejpozdeji zavolat tick (ms od epochy); 0 = automat je zavreny.
AP_API int32_t ap_client_next_wake_ms(const ap_client* client, uint64_t* out_ms);
// Transport skoncil. reason: "peer", "network" nebo "protocol" (protejsek porusil protokol
// transportu, napr. textova zprava WebSocketu; duvod konce je pak "protocol_error").
AP_API int32_t ap_client_transport_closed(ap_client* client, const char* reason);
// Posle bye (shutdown) a automat zavre.
AP_API int32_t ap_client_close(ap_client* client);
// Udalosti automatu v poradi vzniku jako JSON pole (vyprazdni frontu).
AP_API int32_t ap_client_take_events(ap_client* client, ap_buffer* out_json);
// Zaznamy logu vznikle pri volanich nad timto objektem: JSON pole
// [{"timestamp_us","channel","level","message"}] (vyprazdni frontu). `timestamp_us` = cas predany
// volanim (now_ms * 1000), ne systemove hodiny.
AP_API int32_t ap_client_take_log(ap_client* client, ap_buffer* out_json);
// Otevrene zpravy (jen s "record_messages"): JSON pole [{"from":"device"|"relay","cbor":hex}].
AP_API int32_t ap_client_take_wire_messages(ap_client* client, ap_buffer* out_json);
// Stav: JSON {"state","close_reason","registered","device_id","user_id","device_list_version",
// "signed_device_list"}.
AP_API int32_t ap_client_state(const ap_client* client, ap_buffer* out_json);
// Jen testy: prida bajty do pevne fronty nahody (automat zalozeny s "random").
AP_API int32_t ap_client_push_random(ap_client* client, const uint8_t* data, size_t size);

// Registrace (R1).
AP_API int32_t ap_client_start_registration(ap_client* client, const char* email, uint64_t now_ms);
AP_API int32_t ap_client_confirm_registration(ap_client* client, const char* totp_code, uint64_t now_ms);
AP_API int32_t ap_client_cancel_registration(ap_client* client, uint64_t now_ms);
// Pridani zarizeni - nove zarizeni (R2).
AP_API int32_t ap_client_start_device_add(ap_client* client, const char* email, uint64_t now_ms);
AP_API int32_t ap_client_confirm_device_add(ap_client* client, const char* totp_code, uint64_t now_ms);
AP_API int32_t ap_client_confirm_pairing_code(ap_client* client, uint64_t now_ms);
AP_API int32_t ap_client_discard_device_add(ap_client* client);
// Totez s casem volani (jednotny tvar operaci; cas jde do zaznamu logu).
AP_API int32_t ap_client_discard_device_add_at(ap_client* client, uint64_t now_ms);
// Pridani zarizeni - schvalujici pocitac (R2). pairing_id ma 16 B.
AP_API int32_t ap_client_approve_device_add(ap_client* client, const uint8_t* pairing_id, size_t size, uint64_t now_ms);
AP_API int32_t ap_client_reject_device_add(ap_client* client, const uint8_t* pairing_id, size_t size, uint64_t now_ms);
// Spojeni (R4). target_device_id ma 32 B.
AP_API int32_t ap_client_connect(ap_client* client, const uint8_t* target_device_id, size_t size,
                                       const char* application, uint64_t now_ms);
// Posle hello znovu.
AP_API int32_t ap_client_send_hello(ap_client* client, uint64_t now_ms);
// Zalozi relaci mezi zarizenimi z udalosti automatu: event_json = udalost "connect_accepted"
// (volajici) nebo "incoming_session_received" (cil) tak, jak ji vydal ap_client_take_events.
// Relace je na automatu nezavisla (vlastni kopie seznamu zarizeni, smi bezet na jinem vlakne a
// prezit automat); klice zarizeni, se kterymi automat vznikl, ji prezit musi.
AP_API int32_t ap_client_open_session(ap_client* client, const uint8_t* event_json, size_t event_size,
                                            uint64_t now_ms, ap_session** out_session);
// Seznam zarizeni, ktery relace prijala od protejsku (udalost relace "device_list_changed"):
// pravidla prijeti; novejsi seznam se stane drzenym (udalost "device_list_changed" automatu).
AP_API int32_t ap_client_accept_peer_device_list(ap_client* client, const uint8_t* signed_device_list, size_t size,
                                                       uint64_t now_ms);

// ---- Relace mezi zarizenimi (datova noha + ap obal) ----

// config_json: {"role":"caller"|"target","session_id","session_token","peer_device_id",
// "account":{"user_id","user_public_key","realm","signed_device_list"}, volitelne "application"
// (vychozi "", svazane do prologu ap obalu), "leg_node", "protocol_versions":[..] (verze ap obalu),
// "timing":{"handshake_timeout_ms"}, "random":hex (jen testy)}. `keys` musi prezit relaci. Bezne
// relaci zaklada ap_client_open_session. Predani (NULL, size > 0) pro libovolny bajtovy vstup
// vraci AP_INVALID_ARGUMENT.
AP_API int32_t ap_session_create(const uint8_t* config_json, size_t config_size, const ap_device_keys* keys,
                                       uint64_t now_ms, ap_session** out_session);
AP_API void ap_session_free(ap_session* session);
// Bajty prijate z datove nohy (hranice zprav nenesou vyznam).
AP_API int32_t ap_session_receive(ap_session* session, const uint8_t* data, size_t size, uint64_t now_ms);
// Bajty k odeslani do nohy (vyprazdni frontu). PRVNI vystup je presne 32 B: session_token - musi
// odejit jako samostatna prvni binarni zprava WebSocketu nohy. Dalsi vystupy jsou proud bajtu.
AP_API int32_t ap_session_take_output(ap_session* session, ap_buffer* out_data);
// Casova mez overeni protejsku (30 s od zalozeni relace).
AP_API int32_t ap_session_tick(ap_session* session, uint64_t now_ms);
// Kdy nejpozdeji zavolat tick (ms od epochy); 0 = zadny casovac nebezi (otevreno nebo zavreno).
AP_API int32_t ap_session_next_wake_ms(const ap_session* session, uint64_t* out_ms);
// Noha skoncila. reason: "peer", "network", "protocol", "token_invalid" (zavreni kodem 4001),
// "pair_timeout" (kod 4002).
AP_API int32_t ap_session_transport_closed(ap_session* session, const char* reason);
// Data aplikace k odeslani (libovolna delka; jadro je deli do ramcu). Jen po udalosti "session_opened".
AP_API int32_t ap_session_send(ap_session* session, const uint8_t* data, size_t size);
// Prijata data aplikace v poradi (vyprazdni frontu).
AP_API int32_t ap_session_take_received(ap_session* session, ap_buffer* out_data);
// Radne zavreni: zaviraci ramec do vystupu a konec relace.
AP_API int32_t ap_session_close(ap_session* session);
// Udalosti relace v poradi vzniku jako JSON pole (vyprazdni frontu): {"event":"session_opened",
// "peer_device_id"}, {"event":"session_failed","reason","transport_reason"}, {"event":
// "session_closed","reason","clean"}, {"event":"device_list_changed","signed_device_list","version"}.
AP_API int32_t ap_session_take_events(ap_session* session, ap_buffer* out_json);
// Zaznamy logu vznikle pri volanich nad timto objektem (vyprazdni frontu).
AP_API int32_t ap_session_take_log(ap_session* session, ap_buffer* out_json);
// Stav: JSON {"state":"handshake"|"open"|"closed","role","session_id","leg_node","device_id",
// "peer_device_id","device_list_version","signed_device_list","bytes_sent","bytes_received"}.
AP_API int32_t ap_session_state(const ap_session* session, ap_buffer* out_json);
// Jen testy: prida bajty do pevne fronty nahody (relace zalozena s "random").
AP_API int32_t ap_session_push_random(ap_session* session, const uint8_t* data, size_t size);

// ---- Automat relay (jedno ridici spojeni) ----

// config_json: {"service_private_key","node","client_address", volitelne "protocol_versions",
// "timing", "record_messages", "random"}.
AP_API int32_t ap_server_create(const uint8_t* config_json, size_t config_size, uint64_t now_ms, ap_server** out_server);
AP_API void ap_server_free(ap_server* server);
AP_API int32_t ap_server_receive(ap_server* server, const uint8_t* data, size_t size, uint64_t now_ms);
AP_API int32_t ap_server_take_output(ap_server* server, ap_buffer* out_data);
AP_API int32_t ap_server_tick(ap_server* server, uint64_t now_ms);
AP_API int32_t ap_server_next_wake_ms(const ap_server* server, uint64_t* out_ms);
// Transport skoncil. reason: "peer", "network" nebo "protocol" (zarizeni porusilo protokol
// transportu, napr. textova zprava WebSocketu; audit `disconnect` pak nese `protocol_error`).
AP_API int32_t ap_server_transport_closed(ap_server* server, const char* reason);
// Prikazy pro relay v poradi vzniku: JSON pole [{"id","awaits_result","command",...}] (vyprazdni frontu).
AP_API int32_t ap_server_take_commands(ap_server* server, ap_buffer* out_json);
// Vysledek prikazu s awaits_result: JSON {"status", ...}.
AP_API int32_t ap_server_complete(ap_server* server, uint64_t command_id, const uint8_t* result_json,
                                        size_t result_size, uint64_t now_ms);
// Oznameni pro toto zarizeni: JSON {"type", ...}.
AP_API int32_t ap_server_notify(ap_server* server, const uint8_t* notification_json, size_t notification_size);
// Totez, ale oznameni, ktere se pro stav spojeni nehodi (spojeni je zavrene, zarizeni jeste
// neposlalo hello, oznameni nepatri registrovanemu / neregistrovanemu zarizeni), neni chyba:
// *out_sent = 1, kdyz bylo odeslano, jinak 0. Chyba jen pro vadne oznameni.
AP_API int32_t ap_server_offer_notification(ap_server* server, const uint8_t* notification_json,
                                                  size_t notification_size, int32_t* out_sent);
// Posle bye a spojeni zavre. reason: "shutdown", "replaced", "revoked".
AP_API int32_t ap_server_close(ap_server* server, const char* reason);
// Zaznamy logu relay a auditu vznikle pri volanich nad timto objektem (vyprazdni frontu).
AP_API int32_t ap_server_take_log(ap_server* server, ap_buffer* out_json);
AP_API int32_t ap_server_take_wire_messages(ap_server* server, ap_buffer* out_json);
// Stav: JSON {"closed","close_reason","authenticated","hello_done","device_state","device_id",
// "device_signing_key","realm","user_id","device_info"}.
AP_API int32_t ap_server_state(const ap_server* server, ap_buffer* out_json);

// ---- Nad siti: dotaz compat, ridici spojeni, relace nad datovou nohou (od verze 1.2.0) ----
//
// `relay` = "relay.example.org" nebo "relay.example.org:8443" (bez schematu a cesty; port 443).
// Volby transportu (transport_json / klic "transport"): {"connect_timeout_ms","open_timeout_ms",
// "test_root": hex}. "test_root" (certifikat PEM nebo DER) je JEN PRO TESTY: misto uloziste systemu
// se veri tomuto korenu. Overeni certifikatu vypnout nejde.

// GET https://<relay>/ap/v1/compat?client_version=<x.y.z>. Blokuje nejdele open_timeout_ms.
// out_json: {"compatible":bool,"relay_version","minimum_client_version","service_key":hex}.
// transport_json smi byt NULL (vychozi volby). Chyby: NOT_FOUND (jmeno relay), IO, TIMEOUT,
// VERIFICATION_FAILED (certifikat), BUSY (relay omezuje dotazy), FORMAT, INVALID_ARGUMENT.
AP_API int32_t ap_relay_compat(const char* relay, const char* client_version, const uint8_t* transport_json,
                                     size_t transport_size, ap_buffer* out_json);

// Otevre ridici spojeni: spusti vlakno, ktere se pripojuje k wss://<relay>/ap/v1/control, vede
// handshake a hello a po vypadku se pripojuje znovu (1, 2, 4 ... 30 s). Vraci se hned.
// config_json: klice ap_client_create bez "random" a "record_messages", navic "relay" (povinne),
// "transport":{...} a "reconnect":{"enabled":bool,"first_delay_ms","max_delay_ms"}.
// `keys` musi prezit spojeni i relace z nej otevrene.
AP_API int32_t ap_connection_open(const uint8_t* config_json, size_t config_size, const ap_device_keys* keys,
                                        ap_connection** out_connection);
// Zavre spojeni (jako ap_connection_close) a uvolni objekt.
AP_API void ap_connection_free(ap_connection* connection);
// Radny konec: bye, zavreni linky, konec vlakna. Udalosti a log jdou cist i potom.
AP_API int32_t ap_connection_close(ap_connection* connection);
// Udalosti v poradi vzniku jako JSON pole; ceka nejdele timeout_ms (0 = neceka, < 0 = bez meze),
// dokud aspon jedna neni. Udalosti automatu jako ap_client_take_events, navic udalosti linky:
// {"event":"link_connecting","attempt"}, {"event":"link_opened","attempt","description"},
// {"event":"link_connect_failed","attempt","reason":dns|tcp|tls|certificate|websocket|timeout,"detail"},
// {"event":"link_closed","cause":local|peer|network|protocol,"code","reason","detail"},
// {"event":"retry_scheduled","attempt","delay_ms"}, {"event":"connection_stopped"} (posledni).
AP_API int32_t ap_connection_wait_events(ap_connection* connection, int32_t timeout_ms, ap_buffer* out_json);
// Zaznamy logu spojeni (jako ap_client_take_log; timestamp_us ze systemovych hodin).
AP_API int32_t ap_connection_take_log(ap_connection* connection, ap_buffer* out_json);
// {"relay","link":connecting|open|waiting|stopped,"attempt","state","close_reason","registered",
// "device_id","user_id","device_list_version","signed_device_list"}; "state" je "closed", kdyz linka neni otevrena.
AP_API int32_t ap_connection_state(const ap_connection* connection, ap_buffer* out_json);
// Preskoci cekani na dalsi pokus o spojeni (zmena site).
AP_API int32_t ap_connection_reconnect_now(ap_connection* connection);

// Operace automatu (jako ap_client_*, cas dodava knihovna). Navic AP_IO: linka prave neni
// otevrena - operace se neuklada na pozdeji.
AP_API int32_t ap_connection_start_registration(ap_connection* connection, const char* email);
AP_API int32_t ap_connection_confirm_registration(ap_connection* connection, const char* totp_code);
AP_API int32_t ap_connection_cancel_registration(ap_connection* connection);
AP_API int32_t ap_connection_start_device_add(ap_connection* connection, const char* email);
AP_API int32_t ap_connection_confirm_device_add(ap_connection* connection, const char* totp_code);
AP_API int32_t ap_connection_confirm_pairing_code(ap_connection* connection);
AP_API int32_t ap_connection_discard_device_add(ap_connection* connection);
AP_API int32_t ap_connection_approve_device_add(ap_connection* connection, const uint8_t* pairing_id, size_t size);
AP_API int32_t ap_connection_reject_device_add(ap_connection* connection, const uint8_t* pairing_id, size_t size);
AP_API int32_t ap_connection_connect(ap_connection* connection, const uint8_t* target_device_id, size_t size,
                                           const char* application);
AP_API int32_t ap_connection_send_hello(ap_connection* connection);
AP_API int32_t ap_connection_accept_peer_device_list(ap_connection* connection, const uint8_t* signed_device_list,
                                                           size_t size);

// Otevre relaci nad datovou nohou z udalosti "connect_accepted" / "incoming_session_received":
// vlastni vlakno se pripoji k wss://<relay>/ap/v1/leg/<leg_node>, posle token a vede ap obal.
// Vraci se hned; relace je pak na ridicim spojeni nezavisla a neopakuje se (spadla noha = konec).
AP_API int32_t ap_connection_open_session(ap_connection* connection, const uint8_t* event_json, size_t event_size,
                                                ap_session_connection** out_session);
// Zavre relaci a uvolni objekt.
AP_API void ap_session_connection_free(ap_session_connection* session);
// Ceka nejdele timeout_ms na udalost, data nebo probuzeni. out_events_json: JSON pole udalosti relace (jako
// ap_session_take_events) a linky ("link_connecting", "link_opened", "link_connect_failed",
// "link_closed", "connection_stopped" = konec, dalsi neprijdou; "woken" = cekani prerusilo
// ap_session_connection_wake, od AP_API_VERSION 10100); out_data: prijata data aplikace.
AP_API int32_t ap_session_connection_wait(ap_session_connection* session, int32_t timeout_ms,
                                                ap_buffer* out_events_json, ap_buffer* out_data);
// Data aplikace protejsku (po udalosti "session_opened"); pri zahlcene lince ceka.
// Chyby: INVALID_ARGUMENT (relace jeste neni otevrena), IO (relace skoncila).
AP_API int32_t ap_session_connection_send(ap_session_connection* session, const uint8_t* data, size_t size);
// {"state":handshake|open|closed,"role","session_id","leg_node","device_id","peer_device_id",
// "bytes_sent","bytes_received","stopped":bool}.
AP_API int32_t ap_session_connection_state(const ap_session_connection* session, ap_buffer* out_json);
AP_API int32_t ap_session_connection_take_log(ap_session_connection* session, ap_buffer* out_json);
// Radne zavreni (zaviraci ramec obalu, zavreni nohy, konec vlakna).
AP_API int32_t ap_session_connection_close(ap_session_connection* session);
// Probudi ap_session_connection_wait jineho vlakna: v udalostech prijde {"event":"woken"} (posledni
// v poli). Kdyz nikdo neceka, probuzeni se zapamatuje pro pristi wait. Smi volat libovolne vlakno. (od 10100)
// Od 10200 i soubezne s ap_session_connection_free (jako ap_device_session_wake).
AP_API int32_t ap_session_connection_wake(ap_session_connection* session);

// ---- Varianty s casem volani a zmena seznamu zarizeni (od verze 1.3.0) ----
//
// Funkce bez `now_ms` (transport_closed, close, notify, offer_notification) davaji zaznamum logu cas
// posledniho volani, ktere cas predalo. Varianty `_at` predaji cas tohoto volani - novy kod pouziva je.
AP_API int32_t ap_client_transport_closed_at(ap_client* client, const char* reason, uint64_t now_ms);
AP_API int32_t ap_client_close_at(ap_client* client, uint64_t now_ms);
AP_API int32_t ap_session_transport_closed_at(ap_session* session, const char* reason, uint64_t now_ms);
AP_API int32_t ap_session_close_at(ap_session* session, uint64_t now_ms);
AP_API int32_t ap_server_transport_closed_at(ap_server* server, const char* reason, uint64_t now_ms);
AP_API int32_t ap_server_notify_at(ap_server* server, const uint8_t* notification_json, size_t notification_size,
                                         uint64_t now_ms);
AP_API int32_t ap_server_offer_notification_at(ap_server* server, const uint8_t* notification_json,
                                                     size_t notification_size, uint64_t now_ms, int32_t* out_sent);
AP_API int32_t ap_server_close_at(ap_server* server, const char* reason, uint64_t now_ms);
// Jako ap_session_take_output, ale vyda nejvys max_bytes bajtu (0 = bez meze); zbytek zustane ve
// fronte pro dalsi volani. Token (prvni vystup) vyda vzdy cely a samotny. Kdo vede datovou nohu sam,
// vola s max_bytes = 65536: relay prijima zpravy WebSocketu nejvys 64 KiB.
AP_API int32_t ap_session_take_output_limited(ap_session* session, size_t max_bytes, ap_buffer* out_data);
// Zmena seznamu zarizeni (jen pocitac, ktery drzi uzivatelsky klic): podepise novou verzi seznamu bez
// zarizeni device_id (32 B) / s jeho novym jmenem a posle ji relay v novem hello; drzenou se stane
// (udalost "device_list_changed") az po potvrzeni relay, jinak "operation_failed" s operation "hello"
// (stale_list / unavailable / kod relay), viz docs/api/ap_control.md. Odvolany pocitac dal zna
// uzivatelsky klic (docs/ap/design.md, R3).
// Chyby: INVALID_ARGUMENT (stav, hello je na ceste, predchozi zmena ceka na verdikt relay, zarizeni nedrzi
// uzivatelsky klic, odvolani sebe, neplatne nebo obsazene jmeno), NOT_FOUND (zarizeni v seznamu neni).
AP_API int32_t ap_client_revoke_device(ap_client* client, const uint8_t* device_id, size_t size, uint64_t now_ms);
AP_API int32_t ap_client_rename_device(ap_client* client, const uint8_t* device_id, size_t size, const char* name,
                                             uint64_t now_ms);
AP_API int32_t ap_connection_revoke_device(ap_connection* connection, const uint8_t* device_id, size_t size);
AP_API int32_t ap_connection_rename_device(ap_connection* connection, const uint8_t* device_id, size_t size,
                                                 const char* name);
// Od AP_API_VERSION 10500: jmeno tohoto zarizeni pred registraci / pridanim do uctu (jen bez uctu; s uctem
// rename_device). Ponese ho pristi registrace / zadost o pridani; v otevrenem spojeni se posle nove hello.
// Chyba odpovedi na nove hello -> "operation_failed" (hello); registrace / pridani se pak odmitne, dokud
// se jmeno nezada znovu (posle nove hello). Chyby: INVALID_ARGUMENT (ucet, registrace nebo pridani uz
// bezi, hello na ceste, neplatne jmeno), IO (spojeni je zastavene).
AP_API int32_t ap_client_set_own_device_name(ap_client* client, const char* name, uint64_t now_ms);
AP_API int32_t ap_connection_set_own_device_name(ap_connection* connection, const char* name);

// ---- Fasada: zarizeni s profilem na disku (od verze 1.3.0) ----
//
// Jeden objekt = jedno zarizeni: profil ve slozce na disku (klice zarizeni, nastaveni, ucet, seznam
// zarizeni, pripnuty klic sluzby), ridici spojeni a relace. Vse, co se o uctu a seznamu zmeni, uklada
// fasada sama driv, nez o tom vyda udalost. Tvary JSON: docs/api/ap_c.md.

// options_json (smi byt NULL): {"profile": slozka profilu (prazdna = ITHACA_CONFIG_DIR, jinak vychozi
// slozka uzivatele), "create": bool (vychozi true; false = profil musi existovat), "log": bool (vychozi
// true: log do <profil>/ap.log), "transport":{...}, "reconnect":{...}, "default_realm": realm noveho profilu (vychozi realm
// knihovny; voli aplikace), "client_role_applications":
// [aplikace] (prichozi relace, ktere zarizeni s roli client prijme; vychozi zadne),
// "primary_service_key_pin": hex (32 B, volitelny Zero-TOFU pin primarniho relay),
// "allow_phone_user_key": bool (politika realmu, vychozi false), "protocol_versions": [1, 2] (vychozi [1]),
// "require_pairing_commitment": bool (vychozi false; od 10200: zadost o pridani bez zavazku odmitnout
// i na verzi 1), "verify_dns_pin": bool (vychozi false;
// pin primarniho relay z DNS TXT _ap.<domena>, bez zaznamu a bez ulozeneho pinu connect selze - zadne
// TOFU), "key_store": "software" (vychozi) | "platform" (klice v ulozisti OS jako
// ap_device_keys_open_platform se sluzbou "ithaca.ap"; vyzaduje "profile", nejde s callbacks)}.
// Neznamy klic = INVALID_ARGUMENT. K relay se nepripojuje.
// Chyby: BUSY (profil ma otevreny jiny proces), NOT_FOUND, FORMAT (poskozeny profil - text rika, ktery
// soubor), UNSUPPORTED (novejsi format), VERIFICATION_FAILED (ulozeny seznam neplati), IO.
AP_API int32_t ap_device_open(const uint8_t* options_json, size_t options_size, ap_device** out_device);
// Totez s vnejsim/HW ulozistem klicu zarizeni (callbacks == NULL = vychozi softwarove klice).
AP_API int32_t ap_device_open_with_keys(const uint8_t* options_json, size_t options_size,
                                        const ap_device_keys_callbacks* callbacks, ap_device** out_device);
// Nastavi nebo smaze Zero-TOFU pin verejneho X25519 klice primarniho relay (32 B; NULL + 0 pin zrusi).
// Pri nastavenem pinu connect() okamzite selze s AP_VERIFICATION_FAILED pri nesouladu (bez TOFU).
AP_API int32_t ap_device_set_primary_pin(ap_device* device, const uint8_t* service_key, size_t size);
// Nastavi nebo smaze sekundarni relay pro Active-Passive failover (relay == NULL sekundarni relay zrusi).
AP_API int32_t ap_device_set_secondary_relay(ap_device* device, const char* relay, const uint8_t* service_key,
                                             size_t size);
// Zapne nebo vypne invisible rezim zarizeni (potlaceni automatickeho route_share mereni; lze i pred connect).
AP_API int32_t ap_device_set_invisible(ap_device* device, int32_t invisible);
// Nastavi overena zarizeni cizich kontaktu: JSON pole [{"device_id":hex,"signing_key":hex,"key_agreement_key":hex,"user_fp":hex}],
// volitelne "key_agreement_signature":hex (64 B, ap-ka/2) a ucet kontaktu "realm" a "user_id" (od 10800,
// z pripnuteho kontaktu); bez podpisu nebo uctu ap_device_seal_to_device kontaktu = NOT_FOUND.
AP_API int32_t ap_device_set_contact_peers(ap_device* device, const uint8_t* peers_json, size_t peers_size);
// Smaze klice ulozene ve vnejsim/HW ulozisti zarizeni (vola DeviceKeys::deleteStoredKeys).
AP_API int32_t ap_device_delete_hardware_keys(ap_device* device);
// Odpoji se a uvolni objekt i zamek profilu (otevrene relace drzi profil zamceny, dokud ziji).
AP_API void ap_device_free(ap_device* device);
// {"directory","version","device_id","key_store":"software","settings":{"name","device_class","role",
// "relay","realm","log.level","language","proxy","direct"},"proxy" (pouzita proxy "host:port", "" = napremo),"registration":unregistered|registered|lost,"user_id","safety_code",
// "safety_code_display","device_list_version","device_count","service_pin":null|{"relay","service_key",
// "fingerprint","fingerprint_display"},"started","link":connecting|open|waiting|stopped,"connected",
// "attempt","close_reason","pending":none|registration_waiting_email|registration_waiting_code|
// device_add_waiting_code|device_add_waiting_pairing|device_add_waiting_approval,"pairing_code",
// "pairing_code_display", "pin_source": none|manual|dns_txt|dns_txt_dnssec|stored|tofu,
// "primary_pin_mismatch": bool, "dns_pin": null|found|not_found|skipped_local|unavailable|invalid_record}.
// Klice safety_code* a pairing_code* jen kdyz hodnota je.
AP_API int32_t ap_device_status(const ap_device* device, ap_buffer* out_json);
// Nastaveni: "name", "device_class" (computer|phone), "role" (client|server|both), "relay", "realm",
// "log.level" (debug|info|warning|error|off), "language" (en|cs), "proxy" (auto | none | http://[uzivatel@]host:port), "direct" (auto | off). Krome log.level, language a proxy jen kdyz spojeni nebezi; jmeno zarizeni
// s uctem se meni pres ap_device_rename.
AP_API int32_t ap_device_set_setting(ap_device* device, const char* key, const char* value);
// Dotaz compat, pripnuti klice sluzby (pri prvnim pouziti; zmena klice = VERIFICATION_FAILED a spojeni
// se neotevre) a start ridiciho spojeni, ktere se pak navazuje a obnovuje samo.
// Chyby: INVALID_ARGUMENT (chybi relay, spojeni uz bezi, ucet patri jinemu relay), UNSUPPORTED (relay
// tuto verzi klienta neprijima), VERIFICATION_FAILED, NOT_FOUND, IO, TIMEOUT, BUSY.
AP_API int32_t ap_device_connect(ap_device* device);
// Ceka na vyrizene hello. Chyby: TIMEOUT, IO (spojeni skoncilo a dal se nenavazuje).
AP_API int32_t ap_device_wait_connected(ap_device* device, int32_t timeout_ms);
// Radny konec ridiciho spojeni; relace bezi dal.
AP_API int32_t ap_device_disconnect(ap_device* device);
// Preskoci cekani na dalsi pokus o spojeni (zmena site).
AP_API int32_t ap_device_reconnect_now(ap_device* device);
// Udalosti v poradi vzniku jako JSON pole; ceka nejdele timeout_ms (0 = neceka, < 0 = bez meze):
// {"event":"connection_changed","link","connected","close_reason","detail"}, {"event":"connected",
// "registered"}, {"event":"account_lost"}, {"event":"registration_started","registration_code",
// "expires_at"}, {"event":"registration_email_confirmed","expires_at"}, {"event":"registration_completed",
// "user_id","safety_code","safety_code_display"}, {"event":"registration_ended","reason":expired|cancelled},
// {"event":"device_add_started","expires_at"}, {"event":"pairing_code_ready","pairing_code",
// "pairing_code_display"}, {"event":"device_add_completed","user_id","safety_code","safety_code_display"},
// {"event":"device_add_ended","reason":rejected|expired|discarded}, {"event":"device_add_requested",
// "pairing_id","device_name","device_class","new_device_id","client_address","expires_at","pairing_code",
// "pairing_code_display", volitelne "replaces_device_id"}, {"event":"device_add_resolved","pairing_id",
// "outcome":approved|rejected|expired,"by_this_device"}, {"event":"devices_changed","device_list_version"},
// {"event":"incoming_session","session_id","from_device_id","from_device_name","application"},
// {"event":"operation_failed","operation","error","retry_after"[,"target_device_id","application" jen u "connect"]}, {"event":"storage_failed","what","detail"}.
AP_API int32_t ap_device_wait_events(ap_device* device, int32_t timeout_ms, ap_buffer* out_json);

// Registrace (prvni zarizeni uctu). Navic AP_IO: spojeni neni otevrene.
AP_API int32_t ap_device_register_account(ap_device* device, const char* email);
AP_API int32_t ap_device_complete_registration(ap_device* device, const char* totp_code);
AP_API int32_t ap_device_cancel_registration(ap_device* device);
// Pridani tohoto zarizeni k uctu.
AP_API int32_t ap_device_request_device_add(ap_device* device, const char* email);
AP_API int32_t ap_device_confirm_device_add(ap_device* device, const char* totp_code);
AP_API int32_t ap_device_confirm_pairing_code(ap_device* device);
AP_API int32_t ap_device_discard_device_add(ap_device* device);
// Schvaleni jineho zarizeni. Zadosti cekajici na rozhodnuti: JSON pole (tvar udalosti
// "device_add_requested" bez klice "event"). pairing_id ma 16 B.
AP_API int32_t ap_device_pending_requests(const ap_device* device, ap_buffer* out_json);
AP_API int32_t ap_device_approve_device_add(ap_device* device, const uint8_t* pairing_id, size_t size);
AP_API int32_t ap_device_reject_device_add(ap_device* device, const uint8_t* pairing_id, size_t size);
// Zarizeni uctu: JSON pole [{"device_id","name","device_class","added_at","this_device","status_known",
// "online","signing_key","key_agreement_key","key_agreement_signature" (hex; od 11400),
// a kdyz status_known: "device_info":{...},"recent_addresses":[{"address","seen_at"}]}].
// Zaznamy a klice jsou z podepsaneho seznamu (overeno); online, device_info a adresy jsou od relay (neovereno).
AP_API int32_t ap_device_devices(const ap_device* device, ap_buffer* out_json);
// Nove jmeno / odvolani zarizeni uctu (device_id 32 B); jako ap_connection_rename_device / revoke_device.
AP_API int32_t ap_device_rename(ap_device* device, const uint8_t* device_id, size_t size, const char* name);
// Od AP_API_VERSION 10500: jmeno tohoto zarizeni pred registraci / pridanim (jen profil bez uctu): ulozi
// nastaveni "name" a pri bezicim spojeni ho preda (i za behu spojeni, na rozdil od ap_device_set_setting).
// Chyby: INVALID_ARGUMENT (ucet, registrace nebo pridani uz bezi, hello na ceste, neplatne jmeno), IO.
AP_API int32_t ap_device_set_own_device_name(ap_device* device, const char* name);
AP_API int32_t ap_device_revoke(ap_device* device, const uint8_t* device_id, size_t size);
// Smaze ucet z profilu (identita zarizeni zustava) / zapomene pripnuty klic sluzby (jen profil bez
// uctu). Oboji jen kdyz spojeni nebezi.
AP_API int32_t ap_device_reset_account(ap_device* device);
AP_API int32_t ap_device_forget_service_key(ap_device* device);

// Pozvanky kontaktu a odebrani hrany kontaktu (handle ma 8 B, box 1..16384 B).
AP_API int32_t ap_device_invite_create(ap_device* device, const uint8_t* handle, size_t handle_size,
                                       const uint8_t* box, size_t box_size);
AP_API int32_t ap_device_invite_cancel(ap_device* device, const uint8_t* handle, size_t handle_size);
AP_API int32_t ap_device_invite_fetch(ap_device* device, const uint8_t* handle, size_t handle_size);
AP_API int32_t ap_device_invite_accept(ap_device* device, const uint8_t* handle, size_t handle_size,
                                       const uint8_t* box, size_t box_size);
AP_API int32_t ap_device_invite_done(ap_device* device, const uint8_t* handle, size_t handle_size);
// Od AP_API_VERSION 10500 (verze 3 ridicich zprav): dokonceni pozvanky s neprusvitnym boxem vysledku
// pro prijemce (1..256 B; relay ho preda v invite_result / invite_status). Bez vyjednane verze 3 =
// AP_UNSUPPORTED, spatna velikost boxu = AP_INVALID_ARGUMENT.
AP_API int32_t ap_device_invite_done_box(ap_device* device, const uint8_t* handle, size_t handle_size,
                                         const uint8_t* box, size_t box_size);
AP_API int32_t ap_device_invite_reject(ap_device* device, const uint8_t* handle, size_t handle_size);
AP_API int32_t ap_device_invite_status(ap_device* device, const uint8_t* handle, size_t handle_size);
AP_API int32_t ap_device_contact_remove(ap_device* device, const char* peer_user_id);
// Synchronizuje skupinove hrany na relayi (members_json = JSON pole stringu ["u_...", ...]).
AP_API int32_t ap_device_group_edges_sync(ap_device* device, const char* group_id, const uint8_t* members_json,
                                          size_t members_size, int32_t remove);

// Spoji se se zarizenim uctu (device_id 32 B): connect na relay, datova noha, ap obal. Ceka nejdele
// timeout_ms na odpoved relay; overeni protejsku pak hlida ap_device_session_wait_open.
// Chyby: IO (spojeni neni otevrene), INVALID_ARGUMENT, NOT_FOUND (cil je offline), BUSY, TIMEOUT.
AP_API int32_t ap_device_connect_to(ap_device* device, const uint8_t* device_id, size_t size, const char* application,
                                          int32_t timeout_ms, ap_device_session** out_session);
// Prijme / odmitne prichozi relaci z udalosti "incoming_session" (session_id 16 B).
AP_API int32_t ap_device_accept_incoming(ap_device* device, const uint8_t* session_id, size_t size,
                                               ap_device_session** out_session);
AP_API int32_t ap_device_reject_incoming(ap_device* device, const uint8_t* session_id, size_t size);
// Prichozi zadosti cekajici na rozhodnuti (tvar udalosti "incoming_session" bez klice "event").
AP_API int32_t ap_device_pending_incoming(const ap_device* device, ap_buffer* out_json);
// Otevrene relace: [{"session_id","peer_device_id","peer_name","application","incoming","opened_at_ms",
// "bytes_sent","bytes_received"}].
AP_API int32_t ap_device_sessions(const ap_device* device, ap_buffer* out_json);

// Zavre relaci a uvolni objekt.
AP_API void ap_device_session_free(ap_device_session* session);
// Ceka, az je protejsek overeny. Chyby: TIMEOUT, IO, VERIFICATION_FAILED (text nese duvod).
AP_API int32_t ap_device_session_wait_open(ap_device_session* session, int32_t timeout_ms);
// Data protejsku; pri zahlcene lince ceka.
AP_API int32_t ap_device_session_send(ap_device_session* session, const uint8_t* data, size_t size);
// Ceka nejdele timeout_ms na data nebo konec. out_data: prijata data (smi byt prazdna);
// out_info_json: {"closed":bool (relace skoncila a vse je precteno),"clean","reason","failure",
// "woken":bool (receive skoncil kvuli ap_device_session_wake; od 10100)}.
// wait_open a receive jedne relace smi volat v jednu chvili jen jedno vlakno.
AP_API int32_t ap_device_session_receive(ap_device_session* session, int32_t timeout_ms, ap_buffer* out_info_json,
                                               ap_buffer* out_data);
// {"session_id","peer_device_id","peer_name","application","incoming","state":handshake|open|closed,
// "bytes_sent","bytes_received","stopped"}.
AP_API int32_t ap_device_session_state(const ap_device_session* session, ap_buffer* out_json);
AP_API int32_t ap_device_session_close(ap_device_session* session);
// Probudi ap_device_session_receive jineho vlakna: vrati se hned s "woken":true v out_info_json.
// Kdyz zrovna nikdo neceka, probuzeni se zapamatuje pro pristi receive. Smi volat libovolne vlakno
// (i soucasne s receive); po zavreni relace nic nedela. (od 10100) Od 10200 smi bezet i soubezne
// s ap_device_session_free: free pocka na rozbehnute probuzeni a pozdejsi wake vrati
// AP_INVALID_ARGUMENT (handle se nedereferencuje).
AP_API int32_t ap_device_session_wake(ap_device_session* session);

// ---- Primitiva pod protokolem (od verze 1.1.0): kodovani, hashe, KDF, zapeceteni, soukrome soubory ----
// Tenke obalky nad C++ (docs/api/ap_c.md, oddil Primitiva): ithaca::core (Base32, Crockford, Base45),
// ithaca::crypto (HMAC, BLAKE2b, SHA-256 po castech, Argon2id), ithaca::ap::secure (zapeceteni)
// a ithaca::io (soukromy soubor). Bez stavu, bez logu; funkce smi volat libovolne vlakno.
// Tajne vystupy (klic z Argon2id, otevrena data, obsah soukromeho souboru) vynuluje ap_buffer_free.

// Base32 RFC 4648 (A-Z 2-7). padding: 1 = s vyplni '=', 0 = bez vyplne. Vystup: text bez nuly na konci.
AP_API int32_t ap_base32_encode(const uint8_t* data, size_t size, int32_t padding, ap_buffer* out_text);
// Striktni dekodovani Base32 (jen velka pismena, kanonicke doplnkove bity, vypln podle `padding`).
// AP_FORMAT = neplatny text.
AP_API int32_t ap_base32_decode(const char* text, size_t text_size, int32_t padding, ap_buffer* out_data);
// Crockford Base32 bez vyplne, velkymi pismeny.
AP_API int32_t ap_crockford_encode(const uint8_t* data, size_t size, ap_buffer* out_text);
// Striktni dekodovani Crockford Base32. human: 0 = jen kanonicka abeceda; 1 = text od cloveka
// (mala pismena, I/L = 1, O = 0, pomlcky se preskoci). AP_FORMAT = neplatny text.
AP_API int32_t ap_crockford_decode(const char* text, size_t text_size, int32_t human, ap_buffer* out_data);
// Base45 RFC 9285.
AP_API int32_t ap_base45_encode(const uint8_t* data, size_t size, ap_buffer* out_text);
// Striktni dekodovani Base45. AP_FORMAT = neplatny znak, delka nebo hodnota.
AP_API int32_t ap_base45_decode(const char* text, size_t text_size, ap_buffer* out_data);

// HMAC-SHA1 (20 B) a HMAC-SHA512 (64 B); klic smi byt prazdny.
AP_API int32_t ap_hmac_sha1(const uint8_t* key, size_t key_size, const uint8_t* data, size_t size, ap_buffer* out_mac);
AP_API int32_t ap_hmac_sha512(const uint8_t* key, size_t key_size, const uint8_t* data, size_t size, ap_buffer* out_mac);
// BLAKE2b (RFC 7693); output_size 1-64 B, klic 0-64 B (0 = bez klice).
AP_API int32_t ap_blake2b(const uint8_t* key, size_t key_size, const uint8_t* data, size_t size, size_t output_size,
                          ap_buffer* out_digest);
// SHA-256 dat po castech: create, update (libovolnekrat), finish (32 B), reset (znovu od zacatku), free.
AP_API int32_t ap_sha256_stream_create(ap_sha256_stream** out_stream);
AP_API int32_t ap_sha256_stream_update(ap_sha256_stream* stream, const uint8_t* data, size_t size);
AP_API int32_t ap_sha256_stream_finish(ap_sha256_stream* stream, ap_buffer* out_digest);
AP_API int32_t ap_sha256_stream_reset(ap_sha256_stream* stream);
AP_API void ap_sha256_stream_free(ap_sha256_stream* stream);
// Argon2id (RFC 9106). secret a associated_data smi byt prazdne (NULL, 0). Vystup je tajny klic.
// CPU a pamet narocne (memory_kib KiB) - ne z vlakna GUI.
AP_API int32_t ap_argon2id(const uint8_t* password, size_t password_size, const uint8_t* salt, size_t salt_size,
                           const uint8_t* secret, size_t secret_size, const uint8_t* associated_data,
                           size_t associated_data_size, uint32_t memory_kib, uint32_t iterations, uint32_t parallelism,
                           size_t output_size, ap_buffer* out_key);
// PBKDF2-HMAC-SHA256 a PBKDF2-HMAC-SHA512 (RFC 8018; od 11400). Bez globalniho PSA zamku.
// iterations: 1..10000000, output_size: 1..1024 B. Vystup je tajny klic (vynuluje ap_buffer_free).
AP_API int32_t ap_pbkdf2_hmac_sha256(const uint8_t* password, size_t password_size,
                                     const uint8_t* salt, size_t salt_size,
                                     uint32_t iterations, size_t output_size,
                                     ap_buffer* out);
AP_API int32_t ap_pbkdf2_hmac_sha512(const uint8_t* password, size_t password_size,
                                     const uint8_t* salt, size_t salt_size,
                                     uint32_t iterations, size_t output_size,
                                     ap_buffer* out);

// Rezie zapeceteni v bajtech (82): velikost vystupu = velikost dat + tato hodnota.
AP_API size_t ap_seal_to_device_overhead_bytes(void);
// Zapeceti data pro zarizeni (recipient_device_id 32 B, key_agreement_key 65 B; volajici overil
// key_agreement_signature). associated_data smi byt prazdna.
AP_API int32_t ap_seal_to_device(const uint8_t* plaintext, size_t plaintext_size, const uint8_t* associated_data,
                                 size_t associated_data_size, const uint8_t* recipient_device_id, size_t device_id_size,
                                 const uint8_t* key_agreement_key, size_t key_agreement_key_size, ap_buffer* out_sealed);
// ZASTARALE: podpis bez uctu (ap-ka/1). Od 10800 vraci vzdy AP_VERIFICATION_FAILED (stejne jako
// neplatny podpis); pouzijte ap_verify_key_agreement_signature_for_account.
AP_API int32_t ap_verify_key_agreement_signature(const uint8_t* signing_key, size_t signing_key_size,
                                                 const uint8_t* key_agreement_key, size_t key_agreement_key_size,
                                                 const uint8_t* signature, size_t signature_size);
// Od 10700: overi key_agreement_signature ap-ka/2 pro ucet (realm, user_id). AP_VERIFICATION_FAILED =
// podpis neplati (i podpis ap-ka/1 nebo pro jiny ucet); AP_INVALID_ARGUMENT = klic neni bod, realm nebo
// user_id mimo format nebo NULL.
AP_API int32_t ap_verify_key_agreement_signature_for_account(const uint8_t* signing_key, size_t signing_key_size,
                                                             const uint8_t* key_agreement_key,
                                                             size_t key_agreement_key_size, const char* realm,
                                                             const char* user_id, const uint8_t* signature,
                                                             size_t signature_size);
// Od 10700: podpis uctu pro nove zarizeni pri parovani (ap-add-account/1) soukromym klicem uzivatele
// (32 B). pairing_id 16 B, nonce_a a nonce_b 32 B, signing_key a key_agreement_key noveho zarizeni 65 B.
// out_signature = r || s (64 B). Chyby: INVALID_ARGUMENT (delky, NULL, realm, user_id, klic).
AP_API int32_t ap_sign_add_account(const uint8_t* user_private_key, size_t user_private_key_size,
                                   const uint8_t* pairing_id, size_t pairing_id_size, const uint8_t* nonce_a,
                                   size_t nonce_a_size, const uint8_t* nonce_b, size_t nonce_b_size,
                                   const uint8_t* signing_key, size_t signing_key_size,
                                   const uint8_t* key_agreement_key, size_t key_agreement_key_size, const char* realm,
                                   const char* user_id, ap_buffer* out_signature);
// Od 10700: overi podpis ap-add-account/1 verejnym klicem uzivatele (65 B). Nove zarizeni predava
// udaje z VLASTNIHO stavu parovani; ze zpravy jen realm a user_id. AP_VERIFICATION_FAILED = podpis
// neplati; AP_INVALID_ARGUMENT = delky, NULL, klic neni bod, realm nebo user_id mimo format.
AP_API int32_t ap_verify_add_account(const uint8_t* user_public_key, size_t user_public_key_size,
                                     const uint8_t* pairing_id, size_t pairing_id_size, const uint8_t* nonce_a,
                                     size_t nonce_a_size, const uint8_t* nonce_b, size_t nonce_b_size,
                                     const uint8_t* signing_key, size_t signing_key_size,
                                     const uint8_t* key_agreement_key, size_t key_agreement_key_size, const char* realm,
                                     const char* user_id, const uint8_t* signature, size_t signature_size);
// Otevre zapeceteni klici tohoto zarizeni. AP_VERIFICATION_FAILED = cizi, pozmenene nebo jina AAD.
AP_API int32_t ap_open_from_device(const ap_device_keys* keys, const uint8_t* sealed, size_t sealed_size,
                                   const uint8_t* associated_data, size_t associated_data_size, ap_buffer* out_plaintext);

// Precte soukromy soubor (0600 / ACL jen pro uzivatele, ne odkaz) nejvys max_size bajtu.
// AP_NOT_FOUND = soubor neni; AP_IO = odkaz, cizi prava nebo chyba cteni; AP_FORMAT = vetsi nez max_size.
AP_API int32_t ap_read_private_file(const char* path, size_t max_size, ap_buffer* out_data);
// Prepise soubor nulami a smaze ho; odkaz nenasleduje ani nemaze. AP_NOT_FOUND = soubor neni.
AP_API int32_t ap_shred_file(const char* path);

// ---- Verze 2 ridicich zprav (od 1.1.0; docs/ap/pairing.md, docs/ap/mailbox.md) ----
// Vyjednani: config "protocol_versions":[1,2] (ap_client_create, ap_connection_open, ap_server_create)
// nebo options "protocol_versions":[1,2] (ap_device_open). Pridani zarizeni potrebuje od 10800 verzi 4
// ("protocol_versions":[1,2,3,4]). Bez vyjednane verze 2 vraci funkce
// AP_UNSUPPORTED. Ostatni chyby jako u operaci automatu (AP_INVALID_ARGUMENT stav / parametr, u
// ap_connection_* a ap_device_* navic AP_IO). Vysledky prichazeji jako udalosti (docs/api/ap_c.md):
// pairing_sas_ready, pairing_commit_mismatch, device_add_claimed_elsewhere, push_registered,
// push_unregistered, mailbox_stored, mailbox_fetched, mailbox_acked, mailbox_available(_received).
// platform: "fcm" | "apns". token: 1..4096 tisknutelnych ASCII znaku (tajemstvi, nikam se neloguje).
// box: 1..32768 B (pro relay nepruhledny). expires_in: 1..604800 s. max_items: 1..64.
// item_ids: zretezena 16B id (1..64 kusu, bez opakovani).
// *_confirm_pairing_sas: uzivatel na schvalujicim zarizeni potvrdil shodu kratkeho kodu
// (zalozni cesta bez QR). Zadost se zavazkem jde schvalit (*_approve_device_add) az po overenem QR
// (*_verify_pairing_qr == AP_OK) nebo po tomto potvrzeni, jinak AP_INVALID_ARGUMENT.
AP_API int32_t ap_client_confirm_pairing_sas(ap_client* client, const uint8_t* pairing_id, size_t size, uint64_t now_ms);
AP_API int32_t ap_connection_confirm_pairing_sas(ap_connection* connection, const uint8_t* pairing_id, size_t size);
AP_API int32_t ap_device_confirm_pairing_sas(ap_device* device, const uint8_t* pairing_id, size_t size);
AP_API int32_t ap_client_claim_device_add(ap_client* client, const uint8_t* pairing_id, size_t size, uint64_t now_ms);
AP_API int32_t ap_client_verify_pairing_qr(ap_client* client, const uint8_t* pairing_id, size_t size, const char* qr_text,
                                           uint64_t now_ms);
AP_API int32_t ap_client_register_push(ap_client* client, const char* platform, const char* token, uint64_t now_ms);
AP_API int32_t ap_client_unregister_push(ap_client* client, uint64_t now_ms);
AP_API int32_t ap_client_mailbox_put(ap_client* client, const uint8_t* target_device_id, size_t target_size,
                                     const uint8_t* box, size_t box_size, uint32_t expires_in, uint64_t now_ms);
AP_API int32_t ap_client_mailbox_fetch(ap_client* client, uint32_t max_items, uint64_t now_ms);
AP_API int32_t ap_client_mailbox_ack(ap_client* client, const uint8_t* item_ids, size_t size, uint64_t now_ms);

AP_API int32_t ap_connection_claim_device_add(ap_connection* connection, const uint8_t* pairing_id, size_t size);
AP_API int32_t ap_connection_verify_pairing_qr(ap_connection* connection, const uint8_t* pairing_id, size_t size,
                                               const char* qr_text);
AP_API int32_t ap_connection_register_push(ap_connection* connection, const char* platform, const char* token);
AP_API int32_t ap_connection_unregister_push(ap_connection* connection);
AP_API int32_t ap_connection_mailbox_put(ap_connection* connection, const uint8_t* target_device_id, size_t target_size,
                                         const uint8_t* box, size_t box_size, uint32_t expires_in);
AP_API int32_t ap_connection_mailbox_fetch(ap_connection* connection, uint32_t max_items);
AP_API int32_t ap_connection_mailbox_ack(ap_connection* connection, const uint8_t* item_ids, size_t size);

AP_API int32_t ap_device_claim_device_add(ap_device* device, const uint8_t* pairing_id, size_t size);
AP_API int32_t ap_device_verify_pairing_qr(ap_device* device, const uint8_t* pairing_id, size_t size, const char* qr_text);
AP_API int32_t ap_device_register_push(ap_device* device, const char* platform, const char* token);
AP_API int32_t ap_device_unregister_push(ap_device* device);
AP_API int32_t ap_device_mailbox_put(ap_device* device, const uint8_t* target_device_id, size_t target_size,
                                     const uint8_t* box, size_t box_size, uint32_t expires_in);
AP_API int32_t ap_device_mailbox_fetch(ap_device* device, uint32_t max_items);
// Zapeceti box pro cil schranky klici, ktere zarizeni drzi (Device::sealToDevice): cil ze seznamu
// zarizeni uctu (podpis dohodoveho klice se overi) nebo kontakt s key_agreement_key. Obsah
// i associated_data urcuje aplikace. AP_NOT_FOUND = cil bez znameho dohodoveho klice;
// AP_VERIFICATION_FAILED = podpis v seznamu neplati. Vystup = data + 82 B. (od 10100)
AP_API int32_t ap_device_seal_to_device(const ap_device* device, const uint8_t* target_device_id, size_t target_size,
                                        const uint8_t* plaintext, size_t plaintext_size, const uint8_t* associated_data,
                                        size_t associated_data_size, ap_buffer* out_sealed);
// Otevre box zapeceteny pro toto zarizeni klici profilu (Device::openFromDevice). AP_INVALID_ARGUMENT,
// AP_FORMAT, AP_VERIFICATION_FAILED = vadny nebo cizi box (zahodit a potvrdit); AP_DEVICE, AP_INTERNAL =
// docasne (nepotvrzovat). out_plaintext se pred uvolnenim vynuluje (ap_buffer_free). (od 10100)
AP_API int32_t ap_device_open_from_device(const ap_device* device, const uint8_t* sealed, size_t sealed_size,
                                          const uint8_t* associated_data, size_t associated_data_size,
                                          ap_buffer* out_plaintext);
AP_API int32_t ap_device_mailbox_ack(ap_device* device, const uint8_t* item_ids, size_t size);
// Jako ap_device_connect_to; *out_failure dostane typovany duvod vzdy (i pri AP_OK = 0 "none"):
// 0 none, 1 not_connected, 2 invalid, 3 in_progress, 4 peer_offline (cil nema spojeni - lze nechat
// zpravu ve schrance), 5 not_allowed, 6 throttled, 7 unavailable, 8 timeout, 9 other.
AP_API int32_t ap_device_connect_to_failure(ap_device* device, const uint8_t* device_id, size_t size,
                                            const char* application, int32_t timeout_ms,
                                            ap_device_session** out_session, int32_t* out_failure);
// Jako ap_device_connect_to_failure; *out_retry_after navic dostane pocet sekund, po ktere relay
// zada dalsi pokus o spojeni nezkouset (1 .. 86 400 jen u duvodu 6 throttled a 7 unavailable, jinak 0,
// i pri AP_OK). Limit relay na otevirani relaci plati pro cele zarizeni. (od 10900)
AP_API int32_t ap_device_connect_to_retry_after(ap_device* device, const uint8_t* device_id, size_t size,
                                                const char* application, int32_t timeout_ms,
                                                ap_device_session** out_session, int32_t* out_failure,
                                                uint32_t* out_retry_after);
// Jmeno duvodu z ap_device_connect_to_failure ("peer_offline"); staticky retezec, neuvolnuje se.
AP_API const char* ap_connect_failure_name(int32_t failure);

// ---- Doplnky S19 body 17-20: uloziste klicu OS, tajemstvi OS, soukroma slozka, pin z DNS TXT ----
// Podrobnosti a tvary JSON: docs/api/ap_c.md a docs/api/crypto_platform.md.

// Klice zarizeni v ulozisti OS (crypto::PlatformDeviceKeys): macOS Secure Enclave / Keychain, Windows
// TPM / CNG, Linux Secret Service ("linux_keyring"), bez trezoru soubor profilu ("linux_file"). options_json: {"service": jmeno sluzby (povinne), "metadata_dir": slozka profilu (povinna;
// zalozi se jen pro uzivatele), "account": id profilu (prazdne = odvozene z metadata_dir), "create":
// bool (vychozi true), "use_hardware": bool (vychozi true), "allow_software_file": bool (vychozi true;
// false = Linux bez trezoru i existujici profil "linux_file" vrati AP_UNSUPPORTED, nic se nesmaze)}. out_info_json (smi byt NULL):
// {"store_kind": jmeno uloziste, "storage": "enclave"|"tpm"|"keychain"|"file"|"keyring", "fallback_reason":
// text (proc ne cip nebo trezor, "" = bez zalozni cesty), "created": bool}. Linux bez trezoru: "linux_file"
// (softwarove klice v souboru 0600, duvod ve fallback_reason). Jine systemy: AP_UNSUPPORTED.
// Chyby: INVALID_ARGUMENT, NOT_FOUND (create = false a klice nejsou), BUSY (otevreno jinde), DEVICE
// (znacka je, klic v OS chybi - nikdy nova identita), FORMAT (osirely klic bez znacky, poskozena
// znacka), VERIFICATION_FAILED (cizi prava znacky, jine klice), UNSUPPORTED, IO.
AP_API int32_t ap_device_keys_open_platform(const uint8_t* options_json, size_t options_size, ap_device_keys** out_keys,
                                            ap_buffer* out_info_json);
// Smaze klice a znacku profilu (tytez volby; "create", "use_hardware" a "allow_software_file" se ignoruji). Nic smazat = AP_OK.
AP_API int32_t ap_device_keys_delete_platform(const uint8_t* options_json, size_t options_size);

// Tajemstvi v ulozisti OS (crypto::PlatformSecretStore): "macos_keychain", "windows_dpapi", Linux
// "linux_keyring" (trezor je ted dostupny) nebo "linux_file", jinde "unsupported" (staticky retezec). metadata_dir je povinna vsude (Windows v ni drzi obalku DPAPI).
AP_API const char* ap_platform_secret_backend(void);
// Nacte tajemstvi, nebo zalozi nahodne o `size` bajtech (0 = 32, nejvys 4096). Chyby: INVALID_ARGUMENT,
// FORMAT (ulozene ma jinou delku - neprepise se), BUSY (soubezny zapis), UNSUPPORTED, DEVICE, IO.
AP_API int32_t ap_platform_secret_load_or_create(const char* service, const char* account, const char* metadata_dir,
                                                 size_t size, ap_buffer* out_secret);
// Ulozi (prepise) tajemstvi o 1..4096 bajtech.
AP_API int32_t ap_platform_secret_store(const char* service, const char* account, const char* metadata_dir,
                                        const uint8_t* secret, size_t size);
// Nacte tajemstvi. Chyba NOT_FOUND, kdyz neni.
AP_API int32_t ap_platform_secret_load(const char* service, const char* account, const char* metadata_dir,
                                       ap_buffer* out_secret);
// Smaze tajemstvi; nic smazat = AP_OK.
AP_API int32_t ap_platform_secret_delete(const char* service, const char* account, const char* metadata_dir);

// Zalozi slozku (i rodice) a nastavi ji prava jen pro uzivatele (POSIX 0700, Windows chranena DACL).
// Chyby: INVALID_ARGUMENT (prazdna cesta), IO (soubor, odkaz, cizi vlastnik, selhani).
AP_API int32_t ap_ensure_private_directory(const char* path);
// *out_private = 1, kdyz slozka patri uzivateli a nikdo jiny k ni nema pristup; odkaz = 0.
// Chyby: NOT_FOUND, IO.
AP_API int32_t ap_is_private_directory(const char* path, int32_t* out_private);

// Rozbor textu jednoho zaznamu TXT: {"record": null} (cizi zaznam) nebo {"record": {"service_key": hex,
// "fingerprint": hex|null}}. Chyby: FORMAT (poruseny v=ap1), VERIFICATION_FAILED (fp nesedi ke key).
AP_API int32_t ap_dns_pin_parse_txt(const char* txt_data, ap_buffer* out_json);
// 1 = verejne jmeno DNS (dotaz na DoH ma smysl), 0 = lokalni, IP, rezervovane nebo NULL.
AP_API int32_t ap_dns_is_public_hostname(const char* host);
// Rozbor odpovedi DoH (JSON) na vysledek {"status": found|not_found|skipped_local|unavailable|
// invalid_record, "fqdn", "service_key": hex|null, "fingerprint": hex|null, "dnssec_authenticated",
// "source", "detail"}.
AP_API int32_t ap_dns_pin_parse_doh(const uint8_t* body, size_t body_size, const char* fqdn, const char* source,
                                    ap_buffer* out_json);
// Dotaz na TXT _ap.<host> pres DoH (sit, blokuje nejvys ~10 s). transport_json jako u ap_device_open
// ("transport"); smi byt NULL. Vysledek ve tvaru ap_dns_pin_parse_doh.
AP_API int32_t ap_dns_pin_lookup(const char* host, const uint8_t* transport_json, size_t transport_size,
                                 ap_buffer* out_json);

// ---- Identita vlastniho uctu a profilu (od 10300) ----
// Verejny klic uzivatele (uctu) z profilu (Device::selfUserKey): out_key = 65 B P-256 nekomprimovany
// (0x04 || X || Y), z nej aplikace sestavi bezpecnostni kod kontaktu; "safety_code" v ap_device_status
// je jeho otisk. Klic neni tajemstvi. Bez spojeni. AP_NOT_FOUND = profil ucet nema (out_key zustane
// {NULL, 0}); ve stavu "lost" klic vraci. AP_INVALID_ARGUMENT = device nebo out_key je NULL.
AP_API int32_t ap_device_self_user_key(const ap_device* device, ap_buffer* out_key);
// *out_created = 1, kdyz profil zalozilo toto ap_device_open / ap_device_open_with_keys (prvni
// spusteni), jinak 0 (Device::profileCreated). AP_INVALID_ARGUMENT = device nebo out_created je NULL.
AP_API int32_t ap_device_profile_created(const ap_device* device, int32_t* out_created);
// Bajty drzeneho podepsaneho seznamu zarizeni uctu (Device::signedDeviceList, od 10400). Neni
// tajemstvi. Bez spojeni. AP_NOT_FOUND = profil ucet nema (out_list zustane {NULL, 0}).
// AP_INVALID_ARGUMENT = device nebo out_list je NULL.
AP_API int32_t ap_device_signed_device_list(const ap_device* device, ap_buffer* out_list);

/* AP-CDEF-END */

#ifdef __cplusplus
}  // extern "C"
#endif

#endif  // ITHACA_AP_AP_C_H
