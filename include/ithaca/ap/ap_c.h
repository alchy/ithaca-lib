// @component ap_c
// @purpose   Ploche C API sdilene knihovny `ap`: automaty zarizeni a relay, relace mezi zarizenimi, ridici spojeni nad siti, fasada zarizeni s profilem na disku, uloziste OS, DNS TXT pin a kryptograficka/kodovaci/textova primitiva.
// @depends   -
// @thread    any
//
// Jedine exportovane rozhrani sdilene knihovny `ap` (ap.dll / libap.so / libap.dylib).
// Nad nim stoji balicek Pythonu `ithaca.ap` (python/ithaca/ap), ktery deklarace cte primo z tohoto
// souboru mezi znackami AP-CDEF-BEGIN a AP-CDEF-END.
//
// Pravidla rozhrani:
//   - Kazda funkce vraci kod chyby (AP_OK = 0). Text posledni chyby vlakna vraci ap_last_error(),
//     strukturovanou diagnostiku ap_last_error_json(). Pres C hranici nikdy neprojde vyjimka.
//   - Objekty jsou nepruhledne ukazatele (ap_device_keys, ap_client, ap_server, ap_session,
//     ap_connection, ap_session_connection, ap_device, ap_device_session, ap_sha256_stream,
//     ap_app_catalog); uvolnuje je prislusna funkce *_free (NULL je vzdy dovoleny).
//   - Pamet vracena knihovnou je vzdy ap_buffer; uvolnuje ji ap_buffer_free (pred uvolnenim
//     bezpecne vynuluje obsah pres secureZero). Pri chybe zustane vystupni buffer {NULL, 0}.
//   - Bajty se predavaji jako dvojice (ukazatel, delka); NULL je dovoleny jen pri delce 0.
//     Textove parametry bez delky jsou UTF-8 zakoncene nulou.
//   - Slozene hodnoty (konfigurace, udalosti, prikazy, vysledky, oznameni, stav) jdou pres hranici
//     jako JSON v UTF-8; bajtova pole jsou hex malymi pismeny. Neznamy klic ve vstupnim JSON je
//     chyba (AP_INVALID_ARGUMENT). Tvary JSON popisuje docs/api/ap_c.md.
//   - Bezstavove a bezsitove automaty (ap_client_*, ap_server_*, ap_session_*) nemaji hodiny,
//     sokety ani vlakna: `now_ms` (ms od epochy UTC) a bajty nosi volajici, jeden objekt patri
//     jednomu vlaknu a log nese predany cas (now_ms * 1000).
//   - Sitove objekty (ap_relay_compat, ap_connection_*, ap_session_connection_*) a fasada
//     (ap_device_*, ap_device_session_*) maji vlastni vlakno spojeni a ctou systemove hodiny;
//     metody jednoho objektu smi volat vice vlaken (u relace wait_open a receive v jednu chvili
//     jen jedno vlakno). Certifikat relay se overuje ulozistem systemu; vypnout to nejde.
//   - Vychozi verze ridicich zprav je verze 4 (parovani se zavazkem a vazbou na ucet ap-ka/2,
//     pozvanky s peer_user_id a result_box, push, offline schranka) s require_pairing_commitment = true.
//   - Do logu ani do textu chyb nikdy nejdou tajemstvi.
//
// Deklarace mezi znackami AP-CDEF-BEGIN a AP-CDEF-END zustavaji v podmnozine C pro cffi (zadna
// makra s parametry; jedine straze preprocesoru jsou ITHACA_AP_BUFFER_DEFINED pro <ithaca/core/c_buffer.h>
// a ITHACA_AP_DEVICE_KEYS_CALLBACKS_DEFINED pro <ithaca/crypto/c_device_keys.h>).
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

// Verze C ABI: hlavni * 10000 + mensi * 100 + oprava. Volajici prijme knihovnu se stejnym hlavnim
// cislem a verzi alespon tak novou jako hlavicka. Historie zmen je v CHANGELOG.md.
#define AP_API_VERSION 11500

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

// Rezim dekodovani Crockford Base32 (ap_crockford_decode, ap_crockford_decode_bits).
#define AP_CROCKFORD_CANONICAL 0
#define AP_CROCKFORD_HUMAN 1
#define AP_CROCKFORD_STRICT_CI 2

// Algoritmus AEAD pro strankove a chunkovane sifrovani (ap_aead_*).
#define AP_AEAD_AES_256_GCM 0
#define AP_AEAD_CHACHA20_POLY1305 1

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

// ---- Obecne ----------------------------------------------------------------------------------------

// Verze rozhrani sdilene knihovny (AP_API_VERSION v dobe prekladu knihovny).
AP_API uint32_t ap_api_version(void);
// Bezpecne vynuluje obsah bufferu (secureZero) a uvolni pamet. NULL i prazdny buffer jsou dovolene.
AP_API void ap_buffer_free(ap_buffer* buffer);
// Text posledni chyby tohoto vlakna (UTF-8, anglicky, bez tajemstvi); prazdny, kdyz posledni volani uspelo.
AP_API int32_t ap_last_error(ap_buffer* out_text);
// Strukturovana diagnostika posledni chyby tohoto vlakna: {"code","error_name","category","detail"}.
AP_API int32_t ap_last_error_json(ap_buffer* out_json);
// Jmeno kodu chyby ("InvalidArgument"); staticky retezec, neuvolnuje se.
AP_API const char* ap_error_name(int32_t code);

// ---- Klice zarizeni (softwarove, vnejsi/HW pres callbacky i uloziste OS) ---------------------------

// Vtable pro vnejsi/hardwarove uloziste klicu zarizeni (Android Keystore, Apple Secure Enclave,
// Windows TPM 2.0 aj.). Vsechny 4 krypto callbacky jsou povinne; key_store_name, destroy a
// delete_keys jsou nepovinne (NULL = vychozi "external", bez uvolneni, resp. AP_UNSUPPORTED).
// destroy(user_data) se vola prave jednou pri zaniku vytvoreneho objektu (nevola se pri chybe
// vytvoreni). Totozny typ je v <ithaca/crypto/c_device_keys.h>.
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
// JSON {"signing_key","key_agreement_key","device_id"}.
AP_API int32_t ap_device_keys_describe(const ap_device_keys* keys, ap_buffer* out_json);
// JSON {"signing_key","key_agreement_key","key_agreement_signature","device_id"} s podpisem ap-ka/2
// vazanym na ucet (realm: [a-z][a-z0-9-]{0,31}, user_id: "u_" + 32 malych hex znaku).
AP_API int32_t ap_device_keys_describe_for_account(const ap_device_keys* keys, const char* realm, const char* user_id,
                                                   ap_buffer* out_json);
// Smaze klice ulozene ve vnejsim/HW ulozisti (u softwarovych klicu nebo bez callbacku AP_UNSUPPORTED).
AP_API int32_t ap_device_keys_delete_hardware(ap_device_keys* keys);
AP_API void ap_device_keys_free(ap_device_keys* keys);

// Prisny prevod podpisu ECDSA-P256 z ASN.1 DER na kanonicky 64B surovy podpis r || s (Low-S).
AP_API int32_t ap_p256_der_to_raw64(const uint8_t* der_sig, size_t der_size, ap_buffer* out_raw64);

// ---- Klic sluzby relay -----------------------------------------------------------------------------

// Novy nahodny soukromy klic sluzby X25519 (32 B). Tajemstvi relay.
AP_API int32_t ap_service_key_generate(ap_buffer* out_private_key);
// Verejny klic sluzby (32 B) k soukromemu; relay ho vydava v odpovedi `compat`.
AP_API int32_t ap_service_public_key(const uint8_t* private_key, size_t size, ap_buffer* out_public_key);

// ---- Otisky, parovaci kod (QR / SAS), seznam zarizeni ----------------------------------------------

// Otisk klice (32 B). role: "device" (P-256, 65 B), "user" (P-256, 65 B), "service" (X25519, 32 B).
AP_API int32_t ap_fingerprint(const char* role, const uint8_t* key, size_t key_size, ap_buffer* out_fingerprint);
// Otisk nebo parovaci kod jako text. form: "hex" (64 znaku), "display" (4 radky po 4 skupinach), "short".
AP_API int32_t ap_fingerprint_text(const uint8_t* fingerprint, size_t size, const char* form, ap_buffer* out_text);
// Parovaci kod (32 B) z podpisoveho klice noveho zarizeni a uzivatelskeho klice uctu.
AP_API int32_t ap_pairing_code(const uint8_t* signing_key, size_t signing_key_size, const uint8_t* user_public_key,
                               size_t user_public_key_size, ap_buffer* out_code);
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
// Text QR noveho zarizeni "AP-PAIR:1:<32 hex pairing_id>:<64 hex tag>" (107 znaku, nic tajneho).
// params_json: {"pairing_id","signing_key","key_agreement_key","user_public_key","commit"}.
AP_API int32_t ap_pairing_qr_text(const uint8_t* params_json, size_t params_size, ap_buffer* out_text);
// Prisne rozebere text QR do JSON {"version","pairing_id","tag"}. AP_FORMAT / AP_UNSUPPORTED.
AP_API int32_t ap_pairing_qr_parse(const char* qr_text, ap_buffer* out_json);
// Overi text QR proti zadosti (params_json jako u ap_pairing_qr_text).
// AP_VERIFICATION_FAILED = klice nesedi; AP_INVALID_ARGUMENT = QR jine zadosti; AP_FORMAT / AP_UNSUPPORTED.
AP_API int32_t ap_pairing_qr_verify(const char* qr_text, const uint8_t* params_json, size_t params_size);

// Rozebere signed_device_list (obal i obsah; podpis seznamu NEOVERUJE) do JSON
// {"version","list_hash","previous_list_hash","user_id","realm","issued_at","devices":[...]}.
AP_API int32_t ap_device_list_describe(const uint8_t* signed_device_list, size_t size, ap_buffer* out_json);
// *out_same = 1, kdyz a a b jsou stejne jmeno zarizeni podle pravidla nahrazeni seznamu
// (bez velikosti pismen ASCII, Latin-1 a Latin Extended-A; jinak presne).
AP_API int32_t ap_same_device_name(const char* a, const char* b, int32_t* out_same);

// ---- Log udalosti ----------------------------------------------------------------------------------

// Zakoduje udalost katalogu protokolu do JSON {"channel","level","message"}.
// Chybejici pole typu text se zakoduje jako ""; ostatni typy chybet nesmeji, nezname pole = chyba.
AP_API int32_t ap_event_encode(const char* event_name, const uint8_t* fields_json, size_t fields_size,
                               ap_buffer* out_json);
// Radek logu relay (vcetne LF): cas v mikrosekundach, uroven ("INFO"), kanal a zprava udalosti.
AP_API int32_t ap_relay_line(uint64_t timestamp_us, const char* level, const char* channel, const char* message,
                             ap_buffer* out_line);
// Zkraceny e-mail do logu ("tomas@firma.cz" -> "t***@firma.cz").
AP_API int32_t ap_email_hint(const char* email, ap_buffer* out_text);
// Katalog udalosti protokolu jako JSON pole [{"event","level","channel","fields":[{"name","type"}]}].
AP_API int32_t ap_event_catalog(ap_buffer* out_json);
// Vlastni katalog udalosti aplikace (stejny koder a format jako katalog protokolu; kanal mimo "ap.*").
// catalog_json = {"enums":{"<jmeno>":[...]},"events":[{"event","level","channel","fields":[{"name","type"}]}]}.
AP_API int32_t ap_app_catalog_create(const uint8_t* catalog_json, size_t catalog_size, ap_app_catalog** out_catalog);
AP_API void ap_app_catalog_free(ap_app_catalog* catalog);
// Zakoduje udalost katalogu aplikace (thread-safe jen pro cteni).
AP_API int32_t ap_app_catalog_encode(const ap_app_catalog* catalog, const char* event_name, const uint8_t* fields_json,
                                     size_t fields_size, ap_buffer* out_json);

// ---- Automat zarizeni bez I/O (ControlClient) ------------------------------------------------------

// config_json: {"service_key","realm","device_info":{...}, volitelne "account":{"user_id",
// "user_public_key","signed_device_list","wrapped_user_key"}, "protocol_versions":[4] (vychozi [4]),
// "allow_phone_user_key":bool (vychozi false), "require_pairing_commitment":bool (vychozi true),
// "timing":{"ping_interval_ms","keepalive_timeout_ms","unregistered_limit_ms","handshake_timeout_ms",
// "max_unanswered_pings","list_confirm_timeout_ms"}, "record_messages":bool, "random":hex (jen testy)}.
// `keys` musi prezit automat.
AP_API int32_t ap_client_create(const uint8_t* config_json, size_t config_size, const ap_device_keys* keys,
                                uint64_t now_ms, ap_client** out_client);
AP_API void ap_client_free(ap_client* client);
AP_API int32_t ap_client_receive(ap_client* client, const uint8_t* data, size_t size, uint64_t now_ms);
AP_API int32_t ap_client_take_output(ap_client* client, ap_buffer* out_data);
AP_API int32_t ap_client_tick(ap_client* client, uint64_t now_ms);
AP_API int32_t ap_client_next_wake_ms(const ap_client* client, uint64_t* out_ms);
// Transport skoncil. reason: "peer" | "network" | "protocol". Varianta *_at predava cas do logu.
AP_API int32_t ap_client_transport_closed(ap_client* client, const char* reason);
AP_API int32_t ap_client_transport_closed_at(ap_client* client, const char* reason, uint64_t now_ms);
// Posle bye (shutdown) a automat zavre.
AP_API int32_t ap_client_close(ap_client* client);
AP_API int32_t ap_client_close_at(ap_client* client, uint64_t now_ms);
AP_API int32_t ap_client_take_events(ap_client* client, ap_buffer* out_json);
AP_API int32_t ap_client_take_log(ap_client* client, ap_buffer* out_json);
AP_API int32_t ap_client_take_wire_messages(ap_client* client, ap_buffer* out_json);
AP_API int32_t ap_client_state(const ap_client* client, ap_buffer* out_json);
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
AP_API int32_t ap_client_discard_device_add_at(ap_client* client, uint64_t now_ms);
// Pridani zarizeni - schvalujici pocitac (R2; pairing_id ma 16 B).
AP_API int32_t ap_client_claim_device_add(ap_client* client, const uint8_t* pairing_id, size_t size, uint64_t now_ms);
AP_API int32_t ap_client_verify_pairing_qr(ap_client* client, const uint8_t* pairing_id, size_t size, const char* qr_text,
                                           uint64_t now_ms);
AP_API int32_t ap_client_confirm_pairing_sas(ap_client* client, const uint8_t* pairing_id, size_t size, uint64_t now_ms);
AP_API int32_t ap_client_approve_device_add(ap_client* client, const uint8_t* pairing_id, size_t size, uint64_t now_ms);
AP_API int32_t ap_client_reject_device_add(ap_client* client, const uint8_t* pairing_id, size_t size, uint64_t now_ms);
// Spojeni a sprava seznamu zarizeni (device_id ma 32 B).
AP_API int32_t ap_client_connect(ap_client* client, const uint8_t* target_device_id, size_t size,
                                 const char* application, uint64_t now_ms);
AP_API int32_t ap_client_send_hello(ap_client* client, uint64_t now_ms);
AP_API int32_t ap_client_open_session(ap_client* client, const uint8_t* event_json, size_t event_size,
                                      uint64_t now_ms, ap_session** out_session);
AP_API int32_t ap_client_accept_peer_device_list(ap_client* client, const uint8_t* signed_device_list, size_t size,
                                                 uint64_t now_ms);
AP_API int32_t ap_client_revoke_device(ap_client* client, const uint8_t* device_id, size_t size, uint64_t now_ms);
AP_API int32_t ap_client_rename_device(ap_client* client, const uint8_t* device_id, size_t size, const char* name,
                                       uint64_t now_ms);
AP_API int32_t ap_client_set_own_device_name(ap_client* client, const char* name, uint64_t now_ms);
// Push a offline schranka. platform: "fcm" | "apns"; token je tajemstvi (nikam se neloguje).
AP_API int32_t ap_client_register_push(ap_client* client, const char* platform, const char* token, uint64_t now_ms);
AP_API int32_t ap_client_unregister_push(ap_client* client, uint64_t now_ms);
AP_API int32_t ap_client_mailbox_put(ap_client* client, const uint8_t* target_device_id, size_t target_size,
                                     const uint8_t* box, size_t box_size, uint32_t expires_in, uint64_t now_ms);
AP_API int32_t ap_client_mailbox_fetch(ap_client* client, uint32_t max_items, uint64_t now_ms);
AP_API int32_t ap_client_mailbox_ack(ap_client* client, const uint8_t* item_ids, size_t size, uint64_t now_ms);

// ---- Relace mezi zarizenimi bez I/O (DeviceSession) ------------------------------------------------

// config_json: {"role":"caller"|"target","session_id","session_token","peer_device_id",
// "account":{"user_id","user_public_key","realm","signed_device_list"}, volitelne "application",
// "leg_node", "protocol_versions":[..], "timing":{"handshake_timeout_ms"}, "random":hex (jen testy)}.
// `keys` musi prezit relaci. Prvni take_output() vraci presne 32 B session_token.
AP_API int32_t ap_session_create(const uint8_t* config_json, size_t config_size, const ap_device_keys* keys,
                                 uint64_t now_ms, ap_session** out_session);
AP_API void ap_session_free(ap_session* session);
AP_API int32_t ap_session_receive(ap_session* session, const uint8_t* data, size_t size, uint64_t now_ms);
AP_API int32_t ap_session_take_output(ap_session* session, ap_buffer* out_data);
// Jako ap_session_take_output, ale vyda nejvys max_bytes bajtu (0 = bez meze; relay bere nejvys 65536 B).
AP_API int32_t ap_session_take_output_limited(ap_session* session, size_t max_bytes, ap_buffer* out_data);
AP_API int32_t ap_session_tick(ap_session* session, uint64_t now_ms);
AP_API int32_t ap_session_next_wake_ms(const ap_session* session, uint64_t* out_ms);
// Noha skoncila. reason: "peer" | "network" | "protocol" | "token_invalid" | "pair_timeout".
AP_API int32_t ap_session_transport_closed(ap_session* session, const char* reason);
AP_API int32_t ap_session_transport_closed_at(ap_session* session, const char* reason, uint64_t now_ms);
AP_API int32_t ap_session_send(ap_session* session, const uint8_t* data, size_t size);
AP_API int32_t ap_session_take_received(ap_session* session, ap_buffer* out_data);
AP_API int32_t ap_session_close(ap_session* session);
AP_API int32_t ap_session_close_at(ap_session* session, uint64_t now_ms);
AP_API int32_t ap_session_take_events(ap_session* session, ap_buffer* out_json);
AP_API int32_t ap_session_take_log(ap_session* session, ap_buffer* out_json);
AP_API int32_t ap_session_state(const ap_session* session, ap_buffer* out_json);
AP_API int32_t ap_session_push_random(ap_session* session, const uint8_t* data, size_t size);

// ---- Automat relay bez I/O (ControlServer) ---------------------------------------------------------

// config_json: {"service_private_key","node","client_address", volitelne "protocol_versions":[4]
// (vychozi [4]), "timing", "record_messages", "random", "allow_phone_user_key", "max_devices",
// "cross_account_applications"}.
AP_API int32_t ap_server_create(const uint8_t* config_json, size_t config_size, uint64_t now_ms, ap_server** out_server);
AP_API void ap_server_free(ap_server* server);
AP_API int32_t ap_server_receive(ap_server* server, const uint8_t* data, size_t size, uint64_t now_ms);
AP_API int32_t ap_server_take_output(ap_server* server, ap_buffer* out_data);
AP_API int32_t ap_server_tick(ap_server* server, uint64_t now_ms);
AP_API int32_t ap_server_next_wake_ms(const ap_server* server, uint64_t* out_ms);
AP_API int32_t ap_server_transport_closed(ap_server* server, const char* reason);
AP_API int32_t ap_server_transport_closed_at(ap_server* server, const char* reason, uint64_t now_ms);
AP_API int32_t ap_server_take_commands(ap_server* server, ap_buffer* out_json);
AP_API int32_t ap_server_complete(ap_server* server, uint64_t command_id, const uint8_t* result_json,
                                  size_t result_size, uint64_t now_ms);
AP_API int32_t ap_server_notify(ap_server* server, const uint8_t* notification_json, size_t notification_size);
AP_API int32_t ap_server_notify_at(ap_server* server, const uint8_t* notification_json, size_t notification_size,
                                   uint64_t now_ms);
// *out_sent = 1, kdyz bylo oznameni odeslano, 0 pokud se pro stav spojeni nehodi (chyba jen pro vadny vstup).
AP_API int32_t ap_server_offer_notification(ap_server* server, const uint8_t* notification_json,
                                            size_t notification_size, int32_t* out_sent);
AP_API int32_t ap_server_offer_notification_at(ap_server* server, const uint8_t* notification_json,
                                               size_t notification_size, uint64_t now_ms, int32_t* out_sent);
// Posle bye a spojeni zavre. reason: "shutdown" | "replaced" | "revoked".
AP_API int32_t ap_server_close(ap_server* server, const char* reason);
AP_API int32_t ap_server_close_at(ap_server* server, const char* reason, uint64_t now_ms);
AP_API int32_t ap_server_take_log(ap_server* server, ap_buffer* out_json);
AP_API int32_t ap_server_take_wire_messages(ap_server* server, ap_buffer* out_json);
AP_API int32_t ap_server_state(const ap_server* server, ap_buffer* out_json);

// ---- Sitova vrstva bez profilu (compat, ControlConnection, SessionConnection) ----------------------
//
// `relay` = "relay.example.org" nebo "relay.example.org:8443" (vychozi port 443).
// Volby transportu: {"connect_timeout_ms","open_timeout_ms","test_root":hex (JEN PRO TESTY)}.

// GET https://<relay>/ap/v1/compat?client_version=<x.y.z>. Blokuje nejdele open_timeout_ms.
// out_json: {"compatible":bool,"relay_version","minimum_client_version","service_key":hex}.
AP_API int32_t ap_relay_compat(const char* relay, const char* client_version, const uint8_t* transport_json,
                               size_t transport_size, ap_buffer* out_json);

// Otevre ridici spojeni wss://<relay>/ap/v1/control ve vlastnim vlakne s automatickou obnovou.
// config_json: klice ap_client_create bez "random" a "record_messages", navic "relay" (povinne),
// "transport":{...} a "reconnect":{"enabled":bool,"first_delay_ms","max_delay_ms"}.
// `keys` musi prezit spojeni i relace z nej otevrene.
AP_API int32_t ap_connection_open(const uint8_t* config_json, size_t config_size, const ap_device_keys* keys,
                                  ap_connection** out_connection);
AP_API void ap_connection_free(ap_connection* connection);
AP_API int32_t ap_connection_close(ap_connection* connection);
// Ceka nejdele timeout_ms (0 = neceka, < 0 = bez meze) na udalosti automatu a linky.
AP_API int32_t ap_connection_wait_events(ap_connection* connection, int32_t timeout_ms, ap_buffer* out_json);
AP_API int32_t ap_connection_take_log(ap_connection* connection, ap_buffer* out_json);
AP_API int32_t ap_connection_state(const ap_connection* connection, ap_buffer* out_json);
AP_API int32_t ap_connection_reconnect_now(ap_connection* connection);

AP_API int32_t ap_connection_start_registration(ap_connection* connection, const char* email);
AP_API int32_t ap_connection_confirm_registration(ap_connection* connection, const char* totp_code);
AP_API int32_t ap_connection_cancel_registration(ap_connection* connection);
AP_API int32_t ap_connection_start_device_add(ap_connection* connection, const char* email);
AP_API int32_t ap_connection_confirm_device_add(ap_connection* connection, const char* totp_code);
AP_API int32_t ap_connection_confirm_pairing_code(ap_connection* connection);
AP_API int32_t ap_connection_discard_device_add(ap_connection* connection);
AP_API int32_t ap_connection_claim_device_add(ap_connection* connection, const uint8_t* pairing_id, size_t size);
AP_API int32_t ap_connection_verify_pairing_qr(ap_connection* connection, const uint8_t* pairing_id, size_t size,
                                               const char* qr_text);
AP_API int32_t ap_connection_confirm_pairing_sas(ap_connection* connection, const uint8_t* pairing_id, size_t size);
AP_API int32_t ap_connection_approve_device_add(ap_connection* connection, const uint8_t* pairing_id, size_t size);
AP_API int32_t ap_connection_reject_device_add(ap_connection* connection, const uint8_t* pairing_id, size_t size);
AP_API int32_t ap_connection_connect(ap_connection* connection, const uint8_t* target_device_id, size_t size,
                                     const char* application);
AP_API int32_t ap_connection_send_hello(ap_connection* connection);
AP_API int32_t ap_connection_accept_peer_device_list(ap_connection* connection, const uint8_t* signed_device_list,
                                                     size_t size);
AP_API int32_t ap_connection_revoke_device(ap_connection* connection, const uint8_t* device_id, size_t size);
AP_API int32_t ap_connection_rename_device(ap_connection* connection, const uint8_t* device_id, size_t size,
                                           const char* name);
AP_API int32_t ap_connection_set_own_device_name(ap_connection* connection, const char* name);
AP_API int32_t ap_connection_register_push(ap_connection* connection, const char* platform, const char* token);
AP_API int32_t ap_connection_unregister_push(ap_connection* connection);
AP_API int32_t ap_connection_mailbox_put(ap_connection* connection, const uint8_t* target_device_id, size_t target_size,
                                         const uint8_t* box, size_t box_size, uint32_t expires_in);
AP_API int32_t ap_connection_mailbox_fetch(ap_connection* connection, uint32_t max_items);
AP_API int32_t ap_connection_mailbox_ack(ap_connection* connection, const uint8_t* item_ids, size_t size);

// Relace nad datovou nohou wss://<relay>/ap/v1/leg/<leg_node> z udalosti connect_accepted / incoming_session_received.
AP_API int32_t ap_connection_open_session(ap_connection* connection, const uint8_t* event_json, size_t event_size,
                                          ap_session_connection** out_session);
AP_API void ap_session_connection_free(ap_session_connection* session);
AP_API int32_t ap_session_connection_wait(ap_session_connection* session, int32_t timeout_ms,
                                          ap_buffer* out_events_json, ap_buffer* out_data);
AP_API int32_t ap_session_connection_send(ap_session_connection* session, const uint8_t* data, size_t size);
AP_API int32_t ap_session_connection_state(const ap_session_connection* session, ap_buffer* out_json);
AP_API int32_t ap_session_connection_take_log(ap_session_connection* session, ap_buffer* out_json);
AP_API int32_t ap_session_connection_close(ap_session_connection* session);
// Probudi ap_session_connection_wait z libovolneho vlakna (bezpecne i soubezne s *_free).
AP_API int32_t ap_session_connection_wake(ap_session_connection* session);

// ---- Fasada L6: zarizeni s profilem na disku (Device a Session) ------------------------------------
//
// options_json (smi byt NULL):
//   "profile": slozka profilu (prazdna = ITHACA_CONFIG_DIR nebo vychozi slozka uzivatele),
//   "create": bool (vychozi true), "log": bool (vychozi true -> <profil>/ap.log),
//   "transport": {...}, "reconnect": {...}, "default_realm": text,
//   "client_role_applications": [text], "contact_applications": [text],
//   "primary_service_key_pin": hex (32 B, Zero-TOFU pin), "require_service_key_pin": bool,
//   "secondary_relay": {"relay": text, "service_key": hex}, "verify_dns_pin": bool,
//   "invisible": bool, "allow_phone_user_key": bool,
//   "protocol_versions": [4] (vychozi [4]), "require_pairing_commitment": bool (vychozi true),
//   "key_store": "software" (vychozi) | "platform" (klice v ulozisti OS, vyzaduje "profile").
AP_API int32_t ap_device_open(const uint8_t* options_json, size_t options_size, ap_device** out_device);
AP_API int32_t ap_device_open_with_keys(const uint8_t* options_json, size_t options_size,
                                        const ap_device_keys_callbacks* callbacks, ap_device** out_device);
AP_API void ap_device_free(ap_device* device);

// Zero-TOFU pin, sekundarni relay, invisible rezim, overene kontakty a HW klice.
AP_API int32_t ap_device_set_primary_pin(ap_device* device, const uint8_t* service_key, size_t size);
AP_API int32_t ap_device_set_secondary_relay(ap_device* device, const char* relay, const uint8_t* service_key,
                                             size_t size);
AP_API int32_t ap_device_set_invisible(ap_device* device, int32_t invisible);
// JSON pole [{"device_id","signing_key","user_fp", volitelne "key_agreement_key","key_agreement_signature",
// "realm","user_id"}]. seal_to_device kontaktu vyzaduje overeny ap-ka/2 podpis pro jeho ucet.
AP_API int32_t ap_device_set_contact_peers(ap_device* device, const uint8_t* peers_json, size_t peers_size);
AP_API int32_t ap_device_delete_hardware_keys(ap_device* device);

// Stav, identita vlastniho uctu a nastaveni profilu.
AP_API int32_t ap_device_status(const ap_device* device, ap_buffer* out_json);
// Verejny klic uctu (65 B P-256 SEC1 uncompressed); bez spojeni. AP_NOT_FOUND = profil ucet nema.
AP_API int32_t ap_device_self_user_key(const ap_device* device, ap_buffer* out_key);
// *out_created = 1, kdyz profil zalozilo toto otevreni (prvni spusteni), jinak 0.
AP_API int32_t ap_device_profile_created(const ap_device* device, int32_t* out_created);
// Drzeny podepsany seznam zarizeni uctu (signed_device_list); bez spojeni. AP_NOT_FOUND = bez uctu.
AP_API int32_t ap_device_signed_device_list(const ap_device* device, ap_buffer* out_list);
// Nastaveni: "name", "device_class", "role", "relay", "realm", "log.level", "language", "proxy", "direct".
AP_API int32_t ap_device_set_setting(ap_device* device, const char* key, const char* value);

// Spojeni a fronta udalosti.
AP_API int32_t ap_device_connect(ap_device* device);
AP_API int32_t ap_device_wait_connected(ap_device* device, int32_t timeout_ms);
AP_API int32_t ap_device_disconnect(ap_device* device);
AP_API int32_t ap_device_reconnect_now(ap_device* device);
AP_API int32_t ap_device_wait_events(ap_device* device, int32_t timeout_ms, ap_buffer* out_json);

// Registrace uctu (R1) a parovani dalsiho zarizeni (R2, vychozi protokol v4 s QR/SAS a ap-ka/2).
AP_API int32_t ap_device_register_account(ap_device* device, const char* email);
AP_API int32_t ap_device_complete_registration(ap_device* device, const char* totp_code);
AP_API int32_t ap_device_cancel_registration(ap_device* device);
AP_API int32_t ap_device_request_device_add(ap_device* device, const char* email);
AP_API int32_t ap_device_confirm_device_add(ap_device* device, const char* totp_code);
AP_API int32_t ap_device_confirm_pairing_code(ap_device* device);
AP_API int32_t ap_device_discard_device_add(ap_device* device);
AP_API int32_t ap_device_pending_requests(const ap_device* device, ap_buffer* out_json);
AP_API int32_t ap_device_claim_device_add(ap_device* device, const uint8_t* pairing_id, size_t size);
AP_API int32_t ap_device_verify_pairing_qr(ap_device* device, const uint8_t* pairing_id, size_t size, const char* qr_text);
AP_API int32_t ap_device_confirm_pairing_sas(ap_device* device, const uint8_t* pairing_id, size_t size);
AP_API int32_t ap_device_approve_device_add(ap_device* device, const uint8_t* pairing_id, size_t size);
AP_API int32_t ap_device_reject_device_add(ap_device* device, const uint8_t* pairing_id, size_t size);

// Sprava zarizeni uctu a profilu.
AP_API int32_t ap_device_devices(const ap_device* device, ap_buffer* out_json);
AP_API int32_t ap_device_set_own_device_name(ap_device* device, const char* name);
AP_API int32_t ap_device_rename(ap_device* device, const uint8_t* device_id, size_t size, const char* name);
AP_API int32_t ap_device_revoke(ap_device* device, const uint8_t* device_id, size_t size);
AP_API int32_t ap_device_reset_account(ap_device* device);
AP_API int32_t ap_device_forget_service_key(ap_device* device);

// Push a offline schranka + zapeceteni/otevreni boxu klici profilu.
AP_API int32_t ap_device_register_push(ap_device* device, const char* platform, const char* token);
AP_API int32_t ap_device_unregister_push(ap_device* device);
AP_API int32_t ap_device_mailbox_put(ap_device* device, const uint8_t* target_device_id, size_t target_size,
                                     const uint8_t* box, size_t box_size, uint32_t expires_in);
AP_API int32_t ap_device_mailbox_fetch(ap_device* device, uint32_t max_items);
AP_API int32_t ap_device_mailbox_ack(ap_device* device, const uint8_t* item_ids, size_t size);
AP_API int32_t ap_device_seal_to_device(const ap_device* device, const uint8_t* target_device_id, size_t target_size,
                                        const uint8_t* plaintext, size_t plaintext_size, const uint8_t* associated_data,
                                        size_t associated_data_size, ap_buffer* out_sealed);
AP_API int32_t ap_device_open_from_device(const ap_device* device, const uint8_t* sealed, size_t sealed_size,
                                          const uint8_t* associated_data, size_t associated_data_size,
                                          ap_buffer* out_plaintext);

// Pozvanky kontaktu a skupinove hrany (handle 8 B, box 1..16384 B, result_box 1..256 B).
AP_API int32_t ap_device_invite_create(ap_device* device, const uint8_t* handle, size_t handle_size,
                                       const uint8_t* box, size_t box_size);
AP_API int32_t ap_device_invite_cancel(ap_device* device, const uint8_t* handle, size_t handle_size);
AP_API int32_t ap_device_invite_fetch(ap_device* device, const uint8_t* handle, size_t handle_size);
AP_API int32_t ap_device_invite_accept(ap_device* device, const uint8_t* handle, size_t handle_size,
                                       const uint8_t* box, size_t box_size);
AP_API int32_t ap_device_invite_done(ap_device* device, const uint8_t* handle, size_t handle_size);
AP_API int32_t ap_device_invite_done_box(ap_device* device, const uint8_t* handle, size_t handle_size,
                                         const uint8_t* box, size_t box_size);
AP_API int32_t ap_device_invite_reject(ap_device* device, const uint8_t* handle, size_t handle_size);
AP_API int32_t ap_device_invite_status(ap_device* device, const uint8_t* handle, size_t handle_size);
AP_API int32_t ap_device_contact_remove(ap_device* device, const char* peer_user_id);
AP_API int32_t ap_device_group_edges_sync(ap_device* device, const char* group_id, const uint8_t* members_json,
                                          size_t members_size, int32_t remove);

// Relace mezi zarizenimi.
AP_API int32_t ap_device_connect_to(ap_device* device, const uint8_t* device_id, size_t size, const char* application,
                                    int32_t timeout_ms, ap_device_session** out_session);
// *out_failure: 0 none, 1 not_connected, 2 invalid, 3 in_progress, 4 peer_offline, 5 not_allowed,
// 6 throttled, 7 unavailable, 8 timeout, 9 other.
AP_API int32_t ap_device_connect_to_failure(ap_device* device, const uint8_t* device_id, size_t size,
                                            const char* application, int32_t timeout_ms,
                                            ap_device_session** out_session, int32_t* out_failure);
// Navic *out_retry_after (1..86400 s u throttled / unavailable, jinak 0).
AP_API int32_t ap_device_connect_to_retry_after(ap_device* device, const uint8_t* device_id, size_t size,
                                                const char* application, int32_t timeout_ms,
                                                ap_device_session** out_session, int32_t* out_failure,
                                                uint32_t* out_retry_after);
AP_API const char* ap_connect_failure_name(int32_t failure);
AP_API int32_t ap_device_accept_incoming(ap_device* device, const uint8_t* session_id, size_t size,
                                         ap_device_session** out_session);
AP_API int32_t ap_device_reject_incoming(ap_device* device, const uint8_t* session_id, size_t size);
AP_API int32_t ap_device_pending_incoming(const ap_device* device, ap_buffer* out_json);
AP_API int32_t ap_device_sessions(const ap_device* device, ap_buffer* out_json);

AP_API void ap_device_session_free(ap_device_session* session);
AP_API int32_t ap_device_session_wait_open(ap_device_session* session, int32_t timeout_ms);
AP_API int32_t ap_device_session_send(ap_device_session* session, const uint8_t* data, size_t size);
AP_API int32_t ap_device_session_receive(ap_device_session* session, int32_t timeout_ms, ap_buffer* out_info_json,
                                         ap_buffer* out_data);
AP_API int32_t ap_device_session_state(const ap_device_session* session, ap_buffer* out_json);
AP_API int32_t ap_device_session_close(ap_device_session* session);
// Probudi ap_device_session_receive z libovolneho vlakna (bezpecne i soubezne s *_free).
AP_API int32_t ap_device_session_wake(ap_device_session* session);

// ---- Primitiva: kodovani, hashe, KDF, AEAD, text, zapeceteni, soukrome soubory ---------------------
// Bez stavu, bez logu; vsechny funkce smi volat libovolne vlakno.
// Tajne vystupy vynuluje ap_buffer_free.

// -- Kodovani (ithaca::core) --
// Base32 RFC 4648 (A-Z 2-7); padding: 1 = s '=', 0 = bez '='.
AP_API int32_t ap_base32_encode(const uint8_t* data, size_t size, int32_t padding, ap_buffer* out_text);
AP_API int32_t ap_base32_decode(const char* text, size_t text_size, int32_t padding, ap_buffer* out_data);
// Crockford Base32 (bez vyplne). mode: AP_CROCKFORD_CANONICAL (0) | AP_CROCKFORD_HUMAN (1) | AP_CROCKFORD_STRICT_CI (2).
AP_API int32_t ap_crockford_encode(const uint8_t* data, size_t size, ap_buffer* out_text);
AP_API int32_t ap_crockford_decode(const char* text, size_t text_size, int32_t mode, ap_buffer* out_data);
// Bitovy Crockford Base32 (MSB-first): `symbol_count` 5bitovych znaku; group_size > 0 vlozi '-' po skupinach.
AP_API int32_t ap_crockford_encode_bits(const uint8_t* msb_bits, size_t bits_size, size_t symbol_count,
                                        size_t group_size, ap_buffer* out_text);
// Dekoduje presne `expected_symbols` znaku do MSB-first bufferu ceil(expected_symbols * 5 / 8) B.
AP_API int32_t ap_crockford_decode_bits(const char* text, size_t text_size, size_t expected_symbols, int32_t mode,
                                        int32_t skip_whitespace, ap_buffer* out_msb_bits);
// Base45 RFC 9285 (alfanumericky rezim QR).
AP_API int32_t ap_base45_encode(const uint8_t* data, size_t size, ap_buffer* out_text);
AP_API int32_t ap_base45_decode(const char* text, size_t text_size, ap_buffer* out_data);

// -- Hashe a KDF (ithaca::crypto) --
// SHA-256 (32 B) jednorazove i po castech.
AP_API int32_t ap_sha256(const uint8_t* data, size_t size, ap_buffer* out_digest);
AP_API int32_t ap_sha256_stream_create(ap_sha256_stream** out_stream);
AP_API int32_t ap_sha256_stream_update(ap_sha256_stream* stream, const uint8_t* data, size_t size);
AP_API int32_t ap_sha256_stream_finish(ap_sha256_stream* stream, ap_buffer* out_digest);
AP_API int32_t ap_sha256_stream_reset(ap_sha256_stream* stream);
AP_API void ap_sha256_stream_free(ap_sha256_stream* stream);
// HMAC-SHA1 (20 B, jen pro TOTP RFC 6238), HMAC-SHA256 (32 B) a HMAC-SHA512 (64 B).
AP_API int32_t ap_hmac_sha1(const uint8_t* key, size_t key_size, const uint8_t* data, size_t size, ap_buffer* out_mac);
AP_API int32_t ap_hmac_sha256(const uint8_t* key, size_t key_size, const uint8_t* data, size_t size, ap_buffer* out_mac);
AP_API int32_t ap_hmac_sha512(const uint8_t* key, size_t key_size, const uint8_t* data, size_t size, ap_buffer* out_mac);
// BLAKE2b (RFC 7693); output_size 1..64 B, klic 0..64 B.
AP_API int32_t ap_blake2b(const uint8_t* key, size_t key_size, const uint8_t* data, size_t size, size_t output_size,
                          ap_buffer* out_digest);
// Argon2id (RFC 9106). secret a associated_data smi byt (NULL, 0). CPU a pamet narocne - ne z GUI vlakna.
AP_API int32_t ap_argon2id(const uint8_t* password, size_t password_size, const uint8_t* salt, size_t salt_size,
                           const uint8_t* secret, size_t secret_size, const uint8_t* associated_data,
                           size_t associated_data_size, uint32_t memory_kib, uint32_t iterations, uint32_t parallelism,
                           size_t output_size, ap_buffer* out_key);
// PBKDF2-HMAC-SHA256 a PBKDF2-HMAC-SHA512 (RFC 8018). Bez globalniho PSA zamku.
// iterations: 1..10000000, output_size: 1..1024 B.
AP_API int32_t ap_pbkdf2_hmac_sha256(const uint8_t* password, size_t password_size,
                                     const uint8_t* salt, size_t salt_size,
                                     uint32_t iterations, size_t output_size,
                                     ap_buffer* out);
AP_API int32_t ap_pbkdf2_hmac_sha512(const uint8_t* password, size_t password_size,
                                     const uint8_t* salt, size_t salt_size,
                                     uint32_t iterations, size_t output_size,
                                     ap_buffer* out);

// -- Strankove a chunkovane AEAD (ithaca::crypto/aead_pages.h) --
// Odvozeni 32B domenoveho podklice pres HKDF-SHA256 (nulova sul, info = domain).
AP_API int32_t ap_aead_derive_subkey(const uint8_t* master_key, size_t master_key_size,
                                     const char* domain, size_t domain_size,
                                     ap_buffer* out_subkey);
// Strankove AEAD: AAD = domain || 0x00 || role || be64(page_index); vystup [12 B nonce][ct][16 B tag].
AP_API int32_t ap_aead_seal_page(const uint8_t* key, size_t key_size,
                                 const char* domain, size_t domain_size,
                                 uint8_t role, uint64_t page_index,
                                 const uint8_t* plaintext, size_t plaintext_size,
                                 int32_t algorithm, ap_buffer* out_record);
AP_API int32_t ap_aead_open_page(const uint8_t* key, size_t key_size,
                                 const char* domain, size_t domain_size,
                                 uint8_t role, uint64_t page_index,
                                 const uint8_t* record, size_t record_size,
                                 int32_t algorithm, ap_buffer* out_plaintext);
// Deterministicky 12 B nonce pro chunk: base_nonce XOR (4x 0x00 || be64(chunk_index)).
AP_API int32_t ap_aead_derive_chunk_nonce(const uint8_t* base_nonce, size_t base_nonce_size,
                                          uint64_t chunk_index, ap_buffer* out_nonce);
// Chunkovane AEAD: AAD = domain || context_id || be64(chunk_index) || uint8_t(is_final != 0).
// nonce == NULL && nonce_size == 0 -> vlozeny nahodny 12 B nonce ([12 B nonce][ct][16 B tag]).
// nonce != NULL (12 B) -> externi nonce (vystup jen [ct][16 B tag]).
AP_API int32_t ap_aead_seal_chunk(const uint8_t* key, size_t key_size,
                                  const uint8_t* nonce, size_t nonce_size,
                                  const char* domain, size_t domain_size,
                                  const uint8_t* context_id, size_t context_id_size,
                                  uint64_t chunk_index, int32_t is_final,
                                  const uint8_t* plaintext, size_t plaintext_size,
                                  int32_t algorithm, ap_buffer* out_ciphertext);
AP_API int32_t ap_aead_open_chunk(const uint8_t* key, size_t key_size,
                                  const uint8_t* nonce, size_t nonce_size,
                                  const char* domain, size_t domain_size,
                                  const uint8_t* context_id, size_t context_id_size,
                                  uint64_t chunk_index, int32_t is_final,
                                  const uint8_t* ciphertext, size_t ciphertext_size,
                                  int32_t algorithm, ap_buffer* out_plaintext);

// -- Text a soukrome soubory (ithaca::util, ithaca::io) --
// *out_valid = 1, kdyz data jsou platne UTF-8 (RFC 3629), jinak 0.
AP_API int32_t ap_utf8_is_valid(const uint8_t* data, size_t size, int32_t* out_valid);
// Deterministicka normalizace UTF-8 do tvaru NFC (bez ICU; vhodna i pro hesla). AP_FORMAT = neplatne UTF-8.
AP_API int32_t ap_utf8_normalize_nfc(const uint8_t* text, size_t text_size, ap_buffer* out_utf8);
// Bezpecna sanitizace nazvu souboru pro macOS, Linux i Windows (path traversal, Windows rezervy, BiDi RLO).
// max_bytes == 0 -> vychozi 128; fallback == NULL && fallback_size == 0 -> vychozi "file".
AP_API int32_t ap_sanitize_filename(const uint8_t* raw, size_t raw_size, size_t max_bytes,
                                    const char* fallback, size_t fallback_size, ap_buffer* out_name);
// Precte soukromy soubor (0600 / ACL jen pro uzivatele, ne odkaz) nejvys max_size bajtu.
AP_API int32_t ap_read_private_file(const char* path, size_t max_size, ap_buffer* out_data);
// Prepise soubor nulami a smaze ho; symbolicky odkaz nenasleduje ani nemaze.
AP_API int32_t ap_shred_file(const char* path);

// -- Kryptografie zarizeni (ithaca::ap::secure) --
// Rezie zapeceteni v bajtech (82): velikost vystupu = velikost dat + tato hodnota.
AP_API size_t ap_seal_to_device_overhead_bytes(void);
// Zapeceti data pro zarizeni (recipient_device_id 32 B, key_agreement_key 65 B s overenym ap-ka/2 podpisem).
AP_API int32_t ap_seal_to_device(const uint8_t* plaintext, size_t plaintext_size, const uint8_t* associated_data,
                                 size_t associated_data_size, const uint8_t* recipient_device_id, size_t device_id_size,
                                 const uint8_t* key_agreement_key, size_t key_agreement_key_size, ap_buffer* out_sealed);
// Otevre zapeceteni klici tohoto zarizeni. AP_VERIFICATION_FAILED = cizi, pozmenene nebo jina AAD.
AP_API int32_t ap_open_from_device(const ap_device_keys* keys, const uint8_t* sealed, size_t sealed_size,
                                   const uint8_t* associated_data, size_t associated_data_size, ap_buffer* out_plaintext);
// Overi key_agreement_signature ap-ka/2 vazany na ucet (realm, user_id).
AP_API int32_t ap_verify_key_agreement_signature_for_account(const uint8_t* signing_key, size_t signing_key_size,
                                                             const uint8_t* key_agreement_key,
                                                             size_t key_agreement_key_size, const char* realm,
                                                             const char* user_id, const uint8_t* signature,
                                                             size_t signature_size);
// Podpis uctu pro nove zarizeni pri parovani (ap-add-account/1) soukromym klicem uzivatele (32 B).
AP_API int32_t ap_sign_add_account(const uint8_t* user_private_key, size_t user_private_key_size,
                                   const uint8_t* pairing_id, size_t pairing_id_size, const uint8_t* nonce_a,
                                   size_t nonce_a_size, const uint8_t* nonce_b, size_t nonce_b_size,
                                   const uint8_t* signing_key, size_t signing_key_size,
                                   const uint8_t* key_agreement_key, size_t key_agreement_key_size, const char* realm,
                                   const char* user_id, ap_buffer* out_signature);
// Overi podpis ap-add-account/1 verejnym klicem uzivatele (65 B).
AP_API int32_t ap_verify_add_account(const uint8_t* user_public_key, size_t user_public_key_size,
                                     const uint8_t* pairing_id, size_t pairing_id_size, const uint8_t* nonce_a,
                                     size_t nonce_a_size, const uint8_t* nonce_b, size_t nonce_b_size,
                                     const uint8_t* signing_key, size_t signing_key_size,
                                     const uint8_t* key_agreement_key, size_t key_agreement_key_size, const char* realm,
                                     const char* user_id, const uint8_t* signature, size_t signature_size);

// ---- Uloziste OS, soukroma slozka a DNS TXT pin (crypto_platform, io, ap_connection) ---------------

// Klice zarizeni v ulozisti OS (Secure Enclave / Keychain, TPM / CNG, Linux Secret Service / linux_file).
// options_json: {"service","metadata_dir", volitelne "account","create","use_hardware","allow_software_file"}.
// out_info_json (smi byt NULL): {"store_kind","storage","fallback_reason","created"}.
AP_API int32_t ap_device_keys_open_platform(const uint8_t* options_json, size_t options_size, ap_device_keys** out_keys,
                                            ap_buffer* out_info_json);
AP_API int32_t ap_device_keys_delete_platform(const uint8_t* options_json, size_t options_size);

// Tajemstvi v ulozisti OS ("macos_keychain" | "windows_dpapi" | "linux_keyring" | "linux_file" | "unsupported").
AP_API const char* ap_platform_secret_backend(void);
AP_API int32_t ap_platform_secret_load_or_create(const char* service, const char* account, const char* metadata_dir,
                                                 size_t size, ap_buffer* out_secret);
AP_API int32_t ap_platform_secret_store(const char* service, const char* account, const char* metadata_dir,
                                        const uint8_t* secret, size_t size);
AP_API int32_t ap_platform_secret_load(const char* service, const char* account, const char* metadata_dir,
                                       ap_buffer* out_secret);
AP_API int32_t ap_platform_secret_delete(const char* service, const char* account, const char* metadata_dir);

// Soukroma slozka jen pro uzivatele (POSIX 0700, Windows chranena DACL).
AP_API int32_t ap_ensure_private_directory(const char* path);
AP_API int32_t ap_is_private_directory(const char* path, int32_t* out_private);

// Zero-TOFU pin klice relay z DNS TXT `_ap.<domena>` pres DoH.
AP_API int32_t ap_dns_pin_parse_txt(const char* txt_data, ap_buffer* out_json);
AP_API int32_t ap_dns_is_public_hostname(const char* host);
AP_API int32_t ap_dns_pin_parse_doh(const uint8_t* body, size_t body_size, const char* fqdn, const char* source,
                                    ap_buffer* out_json);
AP_API int32_t ap_dns_pin_lookup(const char* host, const uint8_t* transport_json, size_t transport_size,
                                 ap_buffer* out_json);

/* AP-CDEF-END */

#ifdef __cplusplus
}  // extern "C"
#endif

#endif  // ITHACA_AP_AP_C_H
