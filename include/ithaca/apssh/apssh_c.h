// @component apssh_c
// @purpose   Ploche C API jadra apssh pro sdilenou knihovnu: automat zarizeni, automat relay, koder logu, otisky a softwarove klice.
// @depends   -
// @thread    any
//
// Jedine exportovane rozhrani sdilene knihovny `apssh` (apssh.dll / libapssh.so / libapssh.dylib).
// Nad nim stoji balicek Pythonu `apssh` (python/apssh), ktery deklarace cte primo z tohoto souboru.
//
// Pravidla rozhrani:
//   - Kazda funkce vraci kod chyby (APSSH_OK = 0). Text posledni chyby vlakna da
//     apssh_last_error(). Pres hranici nejde zadna vyjimka.
//   - Objekty jsou nepruhledne ukazatele (apssh_client, apssh_server, apssh_device_keys);
//     uvolnuje je prislusna funkce *_free (NULL je dovoleny).
//   - Pamet vracena knihovnou je vzdy apssh_buffer; uvolnuje ji apssh_buffer_free. Pri chybe
//     funkce vystupni buffer nevyplni (zustane {NULL, 0}).
//   - Bajty se predavaji jako (ukazatel, delka). Texty jsou UTF-8 ukoncene nulou.
//   - Slozene hodnoty (konfigurace, udalosti, prikazy, vysledky, oznameni, stav) jdou pres
//     hranici jako JSON v UTF-8; bajtova pole jsou v nem hex malymi pismeny. Tvary popisuje
//     docs/api/apssh_c.md. Neznamy klic ve vstupnim JSON je chyba (APSSH_INVALID_ARGUMENT).
//   - Cas se predava: `now_ms` = milisekundy od 1. 1. 1970 UTC. Knihovna nema hodiny, sokety
//     ani vlakna; bajty ze site a do site nosi volajici (receive / take_output).
//   - Jeden objekt patri jednomu vlaknu (ruzne objekty smeji bezet na ruznych vlaknech).
//   - Do logu ani do JSON udalosti nejdou tajemstvi; kody z telefonu a tokeny jsou jen v
//     prikazech a udalostech, ktere je nesou z povahy veci (verify_*_code, connect_accepted).
//
// Deklarace mezi znackami APSSH-CDEF-BEGIN a APSSH-CDEF-END musi zustat v podmnozine C, kterou
// umi cffi (zadna podminena kompilace, zadna makra s parametry).
#ifndef ITHACA_APSSH_APSSH_C_H
#define ITHACA_APSSH_APSSH_C_H

#include <stddef.h>
#include <stdint.h>

#if defined(APSSH_STATIC)
#  define APSSH_API
#elif defined(_WIN32)
#  if defined(APSSH_BUILDING_SHARED)
#    define APSSH_API __declspec(dllexport)
#  else
#    define APSSH_API __declspec(dllimport)
#  endif
#else
#  define APSSH_API __attribute__((visibility("default")))
#endif

#ifdef __cplusplus
extern "C" {
#endif

/* APSSH-CDEF-BEGIN */

// Verze rozhrani: hlavni * 10000 + mensi * 100 + oprava. Hlavni cislo roste pri zmene, ktera
// rozbije stavajici volani; mensi pri pridani funkce.
#define APSSH_API_VERSION 10000

// Kody chyb (shodne s ithaca::ErrorCode).
#define APSSH_OK 0
#define APSSH_INVALID_ARGUMENT 1
#define APSSH_NOT_FOUND 2
#define APSSH_IO 3
#define APSSH_FORMAT 4
#define APSSH_UNSUPPORTED 5
#define APSSH_BUSY 6
#define APSSH_CANCELLED 7
#define APSSH_TIMEOUT 8
#define APSSH_DEVICE 9
#define APSSH_INTERNAL 10
#define APSSH_VERIFICATION_FAILED 11

// Pamet vracena knihovnou. Uvolnuje apssh_buffer_free.
typedef struct apssh_buffer {
    uint8_t* data;
    size_t   size;
} apssh_buffer;

typedef struct apssh_device_keys apssh_device_keys;
typedef struct apssh_client apssh_client;
typedef struct apssh_server apssh_server;

// ---- Obecne ----

// Verze rozhrani sdilene knihovny (APSSH_API_VERSION v dobe prekladu knihovny).
APSSH_API uint32_t apssh_api_version(void);
// Uvolni pamet bufferu a vynuluje ho. NULL i prazdny buffer jsou dovolene.
APSSH_API void apssh_buffer_free(apssh_buffer* buffer);
// Text posledni chyby tohoto vlakna (UTF-8, anglicky, bez tajemstvi); prazdny, kdyz posledni
// volani uspelo.
APSSH_API int32_t apssh_last_error(apssh_buffer* out_text);
// Jmeno kodu chyby ("InvalidArgument"); staticky retezec, neuvolnuje se.
APSSH_API const char* apssh_error_name(int32_t code);

// ---- Softwarove klice zarizeni (testy a zarizeni bez cipu) ----

// Nova nahodna identita zarizeni.
APSSH_API int32_t apssh_device_keys_generate(apssh_device_keys** out_keys);
// Identita ze serializovaneho tvaru (64 B: podpisovy a dohodovy skalar). Jen pro testy.
APSSH_API int32_t apssh_device_keys_from_serialized(const uint8_t* data, size_t size, apssh_device_keys** out_keys);
// Serializovany tvar (64 B). Jen pro testy - je to soukromy klic.
APSSH_API int32_t apssh_device_keys_serialize_for_tests(const apssh_device_keys* keys, apssh_buffer* out_data);
// JSON {"signing_key","key_agreement_key","key_agreement_signature","device_id"}.
APSSH_API int32_t apssh_device_keys_describe(const apssh_device_keys* keys, apssh_buffer* out_json);
APSSH_API void apssh_device_keys_free(apssh_device_keys* keys);

// ---- Klic sluzby relay ----

// Novy nahodny soukromy klic sluzby X25519 (32 B). Je to tajemstvi relay.
APSSH_API int32_t apssh_service_key_generate(apssh_buffer* out_private_key);
// Verejny klic sluzby (32 B) k soukromemu; relay ho vydava v odpovedi `compat`.
APSSH_API int32_t apssh_service_public_key(const uint8_t* private_key, size_t size, apssh_buffer* out_public_key);

// ---- Otisky, parovaci kod, seznam zarizeni ----

// Otisk klice (32 B). role: "device" (klic P-256, 65 B), "user" (P-256, 65 B), "service" (X25519, 32 B).
APSSH_API int32_t apssh_fingerprint(const char* role, const uint8_t* key, size_t key_size, apssh_buffer* out_fingerprint);
// Otisk nebo parovaci kod jako text. form: "hex" (64 znaku), "display" (4 radky po 4 skupinach), "short".
APSSH_API int32_t apssh_fingerprint_text(const uint8_t* fingerprint, size_t size, const char* form, apssh_buffer* out_text);
// Parovaci kod (32 B) z podpisoveho klice noveho zarizeni a uzivatelskeho klice uctu.
APSSH_API int32_t apssh_pairing_code(const uint8_t* signing_key, size_t signing_key_size, const uint8_t* user_public_key,
                                     size_t user_public_key_size, apssh_buffer* out_code);
// Rozebere signed_device_list (obal i obsah; podpis seznamu NEOVERUJE) do JSON
// {"version","list_hash","previous_list_hash","user_id","realm","issued_at","devices":[...]}.
APSSH_API int32_t apssh_device_list_describe(const uint8_t* signed_device_list, size_t size, apssh_buffer* out_json);

// ---- Log udalosti ----

// Zakoduje udalost katalogu. fields_json = objekt {jmeno pole: hodnota} se vsemi poli udalosti
// (id a otisky jako hex, "" = nezname). Vysledek: JSON {"channel","level","message"}.
APSSH_API int32_t apssh_event_encode(const char* event_name, const uint8_t* fields_json, size_t fields_size,
                                     apssh_buffer* out_json);
// Radek relay (vcetne LF) ze zaznamu logu: cas v mikrosekundach, uroven ("INFO"), kanal a zprava udalosti.
APSSH_API int32_t apssh_relay_line(uint64_t timestamp_us, const char* level, const char* channel, const char* message,
                                   apssh_buffer* out_line);
// Zkraceny e-mail do logu ("tomas@firma.cz" -> "t***@firma.cz").
APSSH_API int32_t apssh_email_hint(const char* email, apssh_buffer* out_text);
// Katalog udalosti jako JSON pole [{"event","level","channel","fields":[{"name","type"}]}].
APSSH_API int32_t apssh_event_catalog(apssh_buffer* out_json);

// ---- Automat zarizeni (obal relay + seznam zarizeni + ridici zpravy) ----

// config_json: {"service_key","realm","device_info":{...}, volitelne "account":{"user_id",
// "user_public_key","signed_device_list","wrapped_user_key"}, "protocol_versions":[..],
// "timing":{...}, "record_messages":bool, "random":hex (jen testy: pevna fronta nahody)}.
// `keys` musi prezit automat.
APSSH_API int32_t apssh_client_create(const uint8_t* config_json, size_t config_size, const apssh_device_keys* keys,
                                      uint64_t now_ms, apssh_client** out_client);
APSSH_API void apssh_client_free(apssh_client* client);
// Bajty prijate ze site.
APSSH_API int32_t apssh_client_receive(apssh_client* client, const uint8_t* data, size_t size, uint64_t now_ms);
// Bajty k odeslani do site (vyprazdni frontu; smi byt prazdne).
APSSH_API int32_t apssh_client_take_output(apssh_client* client, apssh_buffer* out_data);
// Casovace (mez handshaku, ping, ticho).
APSSH_API int32_t apssh_client_tick(apssh_client* client, uint64_t now_ms);
// Kdy nejpozdeji zavolat tick (ms od epochy); 0 = automat je zavreny.
APSSH_API int32_t apssh_client_next_wake_ms(const apssh_client* client, uint64_t* out_ms);
// Transport skoncil. reason: "peer" nebo "network".
APSSH_API int32_t apssh_client_transport_closed(apssh_client* client, const char* reason);
// Posle bye (shutdown) a automat zavre.
APSSH_API int32_t apssh_client_close(apssh_client* client);
// Udalosti automatu v poradi vzniku jako JSON pole (vyprazdni frontu).
APSSH_API int32_t apssh_client_take_events(apssh_client* client, apssh_buffer* out_json);
// Zaznamy logu vznikle pri volanich nad timto objektem: JSON pole
// [{"timestamp_us","channel","level","message"}] (vyprazdni frontu).
APSSH_API int32_t apssh_client_take_log(apssh_client* client, apssh_buffer* out_json);
// Otevrene zpravy (jen s "record_messages"): JSON pole [{"from":"device"|"relay","cbor":hex}].
APSSH_API int32_t apssh_client_take_wire_messages(apssh_client* client, apssh_buffer* out_json);
// Stav: JSON {"state","close_reason","registered","device_id","user_id","device_list_version",
// "signed_device_list"}.
APSSH_API int32_t apssh_client_state(const apssh_client* client, apssh_buffer* out_json);
// Jen testy: prida bajty do pevne fronty nahody (automat zalozeny s "random").
APSSH_API int32_t apssh_client_push_random(apssh_client* client, const uint8_t* data, size_t size);

// Registrace (R1).
APSSH_API int32_t apssh_client_start_registration(apssh_client* client, const char* email, uint64_t now_ms);
APSSH_API int32_t apssh_client_confirm_registration(apssh_client* client, const char* totp_code, uint64_t now_ms);
APSSH_API int32_t apssh_client_cancel_registration(apssh_client* client, uint64_t now_ms);
// Pridani zarizeni - nove zarizeni (R2).
APSSH_API int32_t apssh_client_start_device_add(apssh_client* client, const char* email, uint64_t now_ms);
APSSH_API int32_t apssh_client_confirm_device_add(apssh_client* client, const char* totp_code, uint64_t now_ms);
APSSH_API int32_t apssh_client_confirm_pairing_code(apssh_client* client, uint64_t now_ms);
APSSH_API int32_t apssh_client_discard_device_add(apssh_client* client);
// Pridani zarizeni - schvalujici pocitac (R2). pairing_id ma 16 B.
APSSH_API int32_t apssh_client_approve_device_add(apssh_client* client, const uint8_t* pairing_id, size_t size, uint64_t now_ms);
APSSH_API int32_t apssh_client_reject_device_add(apssh_client* client, const uint8_t* pairing_id, size_t size, uint64_t now_ms);
// Spojeni (R4). target_device_id ma 32 B.
APSSH_API int32_t apssh_client_connect(apssh_client* client, const uint8_t* target_device_id, size_t size,
                                       const char* application, uint64_t now_ms);
// Posle hello znovu.
APSSH_API int32_t apssh_client_send_hello(apssh_client* client, uint64_t now_ms);

// ---- Automat relay (jedno ridici spojeni) ----

// config_json: {"service_private_key","node","client_address", volitelne "protocol_versions",
// "timing", "record_messages", "random"}.
APSSH_API int32_t apssh_server_create(const uint8_t* config_json, size_t config_size, uint64_t now_ms, apssh_server** out_server);
APSSH_API void apssh_server_free(apssh_server* server);
APSSH_API int32_t apssh_server_receive(apssh_server* server, const uint8_t* data, size_t size, uint64_t now_ms);
APSSH_API int32_t apssh_server_take_output(apssh_server* server, apssh_buffer* out_data);
APSSH_API int32_t apssh_server_tick(apssh_server* server, uint64_t now_ms);
APSSH_API int32_t apssh_server_next_wake_ms(const apssh_server* server, uint64_t* out_ms);
// Transport skoncil. reason: "peer" nebo "network".
APSSH_API int32_t apssh_server_transport_closed(apssh_server* server, const char* reason);
// Prikazy pro relay v poradi vzniku: JSON pole [{"id","awaits_result","command",...}] (vyprazdni frontu).
APSSH_API int32_t apssh_server_take_commands(apssh_server* server, apssh_buffer* out_json);
// Vysledek prikazu s awaits_result: JSON {"status", ...}.
APSSH_API int32_t apssh_server_complete(apssh_server* server, uint64_t command_id, const uint8_t* result_json,
                                        size_t result_size, uint64_t now_ms);
// Oznameni pro toto zarizeni: JSON {"type", ...}.
APSSH_API int32_t apssh_server_notify(apssh_server* server, const uint8_t* notification_json, size_t notification_size);
// Posle bye a spojeni zavre. reason: "shutdown", "replaced", "revoked".
APSSH_API int32_t apssh_server_close(apssh_server* server, const char* reason);
// Zaznamy logu relay a auditu vznikle pri volanich nad timto objektem (vyprazdni frontu).
APSSH_API int32_t apssh_server_take_log(apssh_server* server, apssh_buffer* out_json);
APSSH_API int32_t apssh_server_take_wire_messages(apssh_server* server, apssh_buffer* out_json);
// Stav: JSON {"closed","close_reason","authenticated","hello_done","device_state","device_id",
// "device_signing_key","realm","user_id","device_info"}.
APSSH_API int32_t apssh_server_state(const apssh_server* server, apssh_buffer* out_json);

/* APSSH-CDEF-END */

#ifdef __cplusplus
}  // extern "C"
#endif

#endif  // ITHACA_APSSH_APSSH_C_H
