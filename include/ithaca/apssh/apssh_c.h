// @component apssh_c
// @purpose   Ploche C API apssh pro sdilenou knihovnu: automat zarizeni, automat relay, relace mezi zarizenimi, koder logu, otisky a softwarove klice, nad siti dotaz compat, ridici spojeni a relace nad datovou nohou, a fasada zarizeni s profilem na disku.
// @depends   -
// @thread    any
//
// Jedine exportovane rozhrani sdilene knihovny `apssh` (apssh.dll / libapssh.so / libapssh.dylib).
// Nad nim stoji balicek Pythonu `apssh` (python/apssh), ktery deklarace cte primo z tohoto souboru.
//
// Pravidla rozhrani:
//   - Kazda funkce vraci kod chyby (APSSH_OK = 0). Text posledni chyby vlakna da
//     apssh_last_error(). Pres hranici nejde zadna vyjimka.
//   - Objekty jsou nepruhledne ukazatele (apssh_client, apssh_server, apssh_session, apssh_device_keys,
//     apssh_connection, apssh_session_connection, apssh_device, apssh_device_session); uvolnuje je
//     prislusna funkce *_free (NULL je dovoleny).
//   - Pamet vracena knihovnou je vzdy apssh_buffer; uvolnuje ji apssh_buffer_free. Pri chybe
//     funkce vystupni buffer nevyplni (zustane {NULL, 0}).
//   - Bajty se predavaji jako (ukazatel, delka). Texty jsou UTF-8 ukoncene nulou.
//   - Slozene hodnoty (konfigurace, udalosti, prikazy, vysledky, oznameni, stav) jdou pres
//     hranici jako JSON v UTF-8; bajtova pole jsou v nem hex malymi pismeny. Tvary popisuje
//     docs/api/apssh_c.md. Neznamy klic ve vstupnim JSON je chyba (APSSH_INVALID_ARGUMENT).
//   - Cas se predava: `now_ms` = milisekundy od 1. 1. 1970 UTC. Knihovna nema hodiny, sokety
//     ani vlakna; bajty ze site a do site nosi volajici (receive / take_output). Zaznamy logu
//     (take_log) nesou v `timestamp_us` cas posledniho volani nad objektem, ktere cas predalo
//     (now_ms * 1000) - log je deterministicky i v case; systemove hodiny se nectou.
//   - Jeden objekt patri jednomu vlaknu (ruzne objekty smeji bezet na ruznych vlaknech).
//   - Vyjimka z poslednich dvou bodu jsou funkce nad siti (apssh_relay_compat, apssh_connection_*,
//     apssh_session_connection_*; od verze 1.2.0), fasada (apssh_device_*; od verze 1.3.0) a
//     vzdaleny pristup (apssh_access_*, apssh_device_exec; od verze 1.4.0): ty sit, hodiny a vlakno maji - kazde spojeni
//     obsluhuje vlastni vlakno uvnitr knihovny, cas se nepredava (ctou se systemove hodiny, i do
//     `timestamp_us` logu) a funkce jednoho objektu smi volat vice vlaken. Vysledky se ctou
//     frontou s cekanim (wait_events / wait); z vlakna spojeni se do aplikace nic nevola.
//     Certifikat relay se overuje ulozistem systemu; vypnout to nejde.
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
#define APSSH_API_VERSION 10500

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
typedef struct apssh_session apssh_session;
typedef struct apssh_connection apssh_connection;
typedef struct apssh_session_connection apssh_session_connection;
typedef struct apssh_device apssh_device;
typedef struct apssh_device_session apssh_device_session;
typedef struct apssh_access_service apssh_access_service;
typedef struct apssh_chat apssh_chat;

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
// (id a otisky jako hex, "" = nezname). Chybejici pole typu text se zakoduje jako "" (pole, ktere
// do katalogu pribylo, tak nerozbije starsiho volajiciho); ostatni typy chybet nesmeji a nezname
// pole je chyba. Vysledek: JSON {"channel","level","message"}.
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
// "timing":{"ping_interval_ms","keepalive_timeout_ms","unregistered_limit_ms","handshake_timeout_ms"},
// "record_messages":bool, "random":hex (jen testy: pevna fronta nahody)}. `keys` musi prezit automat.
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
// Transport skoncil. reason: "peer", "network" nebo "protocol" (protejsek porusil protokol
// transportu, napr. textova zprava WebSocketu; duvod konce je pak "protocol_error").
APSSH_API int32_t apssh_client_transport_closed(apssh_client* client, const char* reason);
// Posle bye (shutdown) a automat zavre.
APSSH_API int32_t apssh_client_close(apssh_client* client);
// Udalosti automatu v poradi vzniku jako JSON pole (vyprazdni frontu).
APSSH_API int32_t apssh_client_take_events(apssh_client* client, apssh_buffer* out_json);
// Zaznamy logu vznikle pri volanich nad timto objektem: JSON pole
// [{"timestamp_us","channel","level","message"}] (vyprazdni frontu). `timestamp_us` = cas predany
// volanim (now_ms * 1000), ne systemove hodiny.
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
// Totez s casem volani (jednotny tvar operaci; cas jde do zaznamu logu).
APSSH_API int32_t apssh_client_discard_device_add_at(apssh_client* client, uint64_t now_ms);
// Pridani zarizeni - schvalujici pocitac (R2). pairing_id ma 16 B.
APSSH_API int32_t apssh_client_approve_device_add(apssh_client* client, const uint8_t* pairing_id, size_t size, uint64_t now_ms);
APSSH_API int32_t apssh_client_reject_device_add(apssh_client* client, const uint8_t* pairing_id, size_t size, uint64_t now_ms);
// Spojeni (R4). target_device_id ma 32 B.
APSSH_API int32_t apssh_client_connect(apssh_client* client, const uint8_t* target_device_id, size_t size,
                                       const char* application, uint64_t now_ms);
// Posle hello znovu.
APSSH_API int32_t apssh_client_send_hello(apssh_client* client, uint64_t now_ms);
// Zalozi relaci mezi zarizenimi z udalosti automatu: event_json = udalost "connect_accepted"
// (volajici) nebo "incoming_session_received" (cil) tak, jak ji vydal apssh_client_take_events.
// Relace je na automatu nezavisla (vlastni kopie seznamu zarizeni, smi bezet na jinem vlakne a
// prezit automat); klice zarizeni, se kterymi automat vznikl, ji prezit musi.
APSSH_API int32_t apssh_client_open_session(apssh_client* client, const uint8_t* event_json, size_t event_size,
                                            uint64_t now_ms, apssh_session** out_session);
// Seznam zarizeni, ktery relace prijala od protejsku (udalost relace "device_list_changed"):
// pravidla prijeti; novejsi seznam se stane drzenym (udalost "device_list_changed" automatu).
APSSH_API int32_t apssh_client_accept_peer_device_list(apssh_client* client, const uint8_t* signed_device_list, size_t size,
                                                       uint64_t now_ms);

// ---- Relace mezi zarizenimi (datova noha + apssh obal) ----

// config_json: {"role":"caller"|"target","session_id","session_token","peer_device_id",
// "account":{"user_id","user_public_key","realm","signed_device_list"}, volitelne "leg_node",
// "protocol_versions":[..] (verze apssh obalu), "timing":{"handshake_timeout_ms"}, "random":hex
// (jen testy)}. `keys` musi prezit relaci. Bezne relaci zaklada apssh_client_open_session.
APSSH_API int32_t apssh_session_create(const uint8_t* config_json, size_t config_size, const apssh_device_keys* keys,
                                       uint64_t now_ms, apssh_session** out_session);
APSSH_API void apssh_session_free(apssh_session* session);
// Bajty prijate z datove nohy (hranice zprav nenesou vyznam).
APSSH_API int32_t apssh_session_receive(apssh_session* session, const uint8_t* data, size_t size, uint64_t now_ms);
// Bajty k odeslani do nohy (vyprazdni frontu). PRVNI vystup je presne 32 B: session_token - musi
// odejit jako samostatna prvni binarni zprava WebSocketu nohy. Dalsi vystupy jsou proud bajtu.
APSSH_API int32_t apssh_session_take_output(apssh_session* session, apssh_buffer* out_data);
// Casova mez overeni protejsku (30 s od zalozeni relace).
APSSH_API int32_t apssh_session_tick(apssh_session* session, uint64_t now_ms);
// Kdy nejpozdeji zavolat tick (ms od epochy); 0 = zadny casovac nebezi (otevreno nebo zavreno).
APSSH_API int32_t apssh_session_next_wake_ms(const apssh_session* session, uint64_t* out_ms);
// Noha skoncila. reason: "peer", "network", "protocol", "token_invalid" (zavreni kodem 4001),
// "pair_timeout" (kod 4002).
APSSH_API int32_t apssh_session_transport_closed(apssh_session* session, const char* reason);
// Data aplikace k odeslani (libovolna delka; jadro je deli do ramcu). Jen po udalosti "session_opened".
APSSH_API int32_t apssh_session_send(apssh_session* session, const uint8_t* data, size_t size);
// Prijata data aplikace v poradi (vyprazdni frontu).
APSSH_API int32_t apssh_session_take_received(apssh_session* session, apssh_buffer* out_data);
// Radne zavreni: zaviraci ramec do vystupu a konec relace.
APSSH_API int32_t apssh_session_close(apssh_session* session);
// Udalosti relace v poradi vzniku jako JSON pole (vyprazdni frontu): {"event":"session_opened",
// "peer_device_id"}, {"event":"session_failed","reason","transport_reason"}, {"event":
// "session_closed","reason","clean"}, {"event":"device_list_changed","signed_device_list","version"}.
APSSH_API int32_t apssh_session_take_events(apssh_session* session, apssh_buffer* out_json);
// Zaznamy logu vznikle pri volanich nad timto objektem (vyprazdni frontu).
APSSH_API int32_t apssh_session_take_log(apssh_session* session, apssh_buffer* out_json);
// Stav: JSON {"state":"handshake"|"open"|"closed","role","session_id","leg_node","device_id",
// "peer_device_id","device_list_version","signed_device_list","bytes_sent","bytes_received"}.
APSSH_API int32_t apssh_session_state(const apssh_session* session, apssh_buffer* out_json);
// Jen testy: prida bajty do pevne fronty nahody (relace zalozena s "random").
APSSH_API int32_t apssh_session_push_random(apssh_session* session, const uint8_t* data, size_t size);

// ---- Automat relay (jedno ridici spojeni) ----

// config_json: {"service_private_key","node","client_address", volitelne "protocol_versions",
// "timing", "record_messages", "random"}.
APSSH_API int32_t apssh_server_create(const uint8_t* config_json, size_t config_size, uint64_t now_ms, apssh_server** out_server);
APSSH_API void apssh_server_free(apssh_server* server);
APSSH_API int32_t apssh_server_receive(apssh_server* server, const uint8_t* data, size_t size, uint64_t now_ms);
APSSH_API int32_t apssh_server_take_output(apssh_server* server, apssh_buffer* out_data);
APSSH_API int32_t apssh_server_tick(apssh_server* server, uint64_t now_ms);
APSSH_API int32_t apssh_server_next_wake_ms(const apssh_server* server, uint64_t* out_ms);
// Transport skoncil. reason: "peer", "network" nebo "protocol" (zarizeni porusilo protokol
// transportu, napr. textova zprava WebSocketu; audit `disconnect` pak nese `protocol_error`).
APSSH_API int32_t apssh_server_transport_closed(apssh_server* server, const char* reason);
// Prikazy pro relay v poradi vzniku: JSON pole [{"id","awaits_result","command",...}] (vyprazdni frontu).
APSSH_API int32_t apssh_server_take_commands(apssh_server* server, apssh_buffer* out_json);
// Vysledek prikazu s awaits_result: JSON {"status", ...}.
APSSH_API int32_t apssh_server_complete(apssh_server* server, uint64_t command_id, const uint8_t* result_json,
                                        size_t result_size, uint64_t now_ms);
// Oznameni pro toto zarizeni: JSON {"type", ...}.
APSSH_API int32_t apssh_server_notify(apssh_server* server, const uint8_t* notification_json, size_t notification_size);
// Totez, ale oznameni, ktere se pro stav spojeni nehodi (spojeni je zavrene, zarizeni jeste
// neposlalo hello, oznameni nepatri registrovanemu / neregistrovanemu zarizeni), neni chyba:
// *out_sent = 1, kdyz bylo odeslano, jinak 0. Chyba jen pro vadne oznameni.
APSSH_API int32_t apssh_server_offer_notification(apssh_server* server, const uint8_t* notification_json,
                                                  size_t notification_size, int32_t* out_sent);
// Posle bye a spojeni zavre. reason: "shutdown", "replaced", "revoked".
APSSH_API int32_t apssh_server_close(apssh_server* server, const char* reason);
// Zaznamy logu relay a auditu vznikle pri volanich nad timto objektem (vyprazdni frontu).
APSSH_API int32_t apssh_server_take_log(apssh_server* server, apssh_buffer* out_json);
APSSH_API int32_t apssh_server_take_wire_messages(apssh_server* server, apssh_buffer* out_json);
// Stav: JSON {"closed","close_reason","authenticated","hello_done","device_state","device_id",
// "device_signing_key","realm","user_id","device_info"}.
APSSH_API int32_t apssh_server_state(const apssh_server* server, apssh_buffer* out_json);

// ---- Nad siti: dotaz compat, ridici spojeni, relace nad datovou nohou (od verze 1.2.0) ----
//
// `relay` = "relay.example.org" nebo "relay.example.org:8443" (bez schematu a cesty; port 443).
// Volby transportu (transport_json / klic "transport"): {"connect_timeout_ms","open_timeout_ms",
// "test_root": hex}. "test_root" (certifikat PEM nebo DER) je JEN PRO TESTY: misto uloziste systemu
// se veri tomuto korenu. Overeni certifikatu vypnout nejde.

// GET https://<relay>/apssh/v1/compat?client_version=<x.y.z>. Blokuje nejdele open_timeout_ms.
// out_json: {"compatible":bool,"relay_version","minimum_client_version","service_key":hex}.
// transport_json smi byt NULL (vychozi volby). Chyby: NOT_FOUND (jmeno relay), IO, TIMEOUT,
// VERIFICATION_FAILED (certifikat), BUSY (relay omezuje dotazy), FORMAT, INVALID_ARGUMENT.
APSSH_API int32_t apssh_relay_compat(const char* relay, const char* client_version, const uint8_t* transport_json,
                                     size_t transport_size, apssh_buffer* out_json);

// Otevre ridici spojeni: spusti vlakno, ktere se pripojuje k wss://<relay>/apssh/v1/control, vede
// handshake a hello a po vypadku se pripojuje znovu (1, 2, 4 ... 30 s). Vraci se hned.
// config_json: klice apssh_client_create bez "random" a "record_messages", navic "relay" (povinne),
// "transport":{...} a "reconnect":{"enabled":bool,"first_delay_ms","max_delay_ms"}.
// `keys` musi prezit spojeni i relace z nej otevrene.
APSSH_API int32_t apssh_connection_open(const uint8_t* config_json, size_t config_size, const apssh_device_keys* keys,
                                        apssh_connection** out_connection);
// Zavre spojeni (jako apssh_connection_close) a uvolni objekt.
APSSH_API void apssh_connection_free(apssh_connection* connection);
// Radny konec: bye, zavreni linky, konec vlakna. Udalosti a log jdou cist i potom.
APSSH_API int32_t apssh_connection_close(apssh_connection* connection);
// Udalosti v poradi vzniku jako JSON pole; ceka nejdele timeout_ms (0 = neceka, < 0 = bez meze),
// dokud aspon jedna neni. Udalosti automatu jako apssh_client_take_events, navic udalosti linky:
// {"event":"link_connecting","attempt"}, {"event":"link_opened","attempt","description"},
// {"event":"link_connect_failed","attempt","reason":dns|tcp|tls|certificate|websocket|timeout,"detail"},
// {"event":"link_closed","cause":local|peer|network|protocol,"code","reason","detail"},
// {"event":"retry_scheduled","attempt","delay_ms"}, {"event":"connection_stopped"} (posledni).
APSSH_API int32_t apssh_connection_wait_events(apssh_connection* connection, int32_t timeout_ms, apssh_buffer* out_json);
// Zaznamy logu spojeni (jako apssh_client_take_log; timestamp_us ze systemovych hodin).
APSSH_API int32_t apssh_connection_take_log(apssh_connection* connection, apssh_buffer* out_json);
// {"relay","link":connecting|open|waiting|stopped,"attempt","state","close_reason","registered",
// "device_id","user_id","device_list_version","signed_device_list"}; "state" je "closed", kdyz linka neni otevrena.
APSSH_API int32_t apssh_connection_state(const apssh_connection* connection, apssh_buffer* out_json);
// Preskoci cekani na dalsi pokus o spojeni (zmena site).
APSSH_API int32_t apssh_connection_reconnect_now(apssh_connection* connection);

// Operace automatu (jako apssh_client_*, cas dodava knihovna). Navic APSSH_IO: linka prave neni
// otevrena - operace se neuklada na pozdeji.
APSSH_API int32_t apssh_connection_start_registration(apssh_connection* connection, const char* email);
APSSH_API int32_t apssh_connection_confirm_registration(apssh_connection* connection, const char* totp_code);
APSSH_API int32_t apssh_connection_cancel_registration(apssh_connection* connection);
APSSH_API int32_t apssh_connection_start_device_add(apssh_connection* connection, const char* email);
APSSH_API int32_t apssh_connection_confirm_device_add(apssh_connection* connection, const char* totp_code);
APSSH_API int32_t apssh_connection_confirm_pairing_code(apssh_connection* connection);
APSSH_API int32_t apssh_connection_discard_device_add(apssh_connection* connection);
APSSH_API int32_t apssh_connection_approve_device_add(apssh_connection* connection, const uint8_t* pairing_id, size_t size);
APSSH_API int32_t apssh_connection_reject_device_add(apssh_connection* connection, const uint8_t* pairing_id, size_t size);
APSSH_API int32_t apssh_connection_connect(apssh_connection* connection, const uint8_t* target_device_id, size_t size,
                                           const char* application);
APSSH_API int32_t apssh_connection_send_hello(apssh_connection* connection);
APSSH_API int32_t apssh_connection_accept_peer_device_list(apssh_connection* connection, const uint8_t* signed_device_list,
                                                           size_t size);

// Otevre relaci nad datovou nohou z udalosti "connect_accepted" / "incoming_session_received":
// vlastni vlakno se pripoji k wss://<relay>/apssh/v1/leg/<leg_node>, posle token a vede apssh obal.
// Vraci se hned; relace je pak na ridicim spojeni nezavisla a neopakuje se (spadla noha = konec).
APSSH_API int32_t apssh_connection_open_session(apssh_connection* connection, const uint8_t* event_json, size_t event_size,
                                                apssh_session_connection** out_session);
// Zavre relaci a uvolni objekt.
APSSH_API void apssh_session_connection_free(apssh_session_connection* session);
// Ceka nejdele timeout_ms na udalost nebo data. out_events_json: JSON pole udalosti relace (jako
// apssh_session_take_events) a linky ("link_connecting", "link_opened", "link_connect_failed",
// "link_closed", "connection_stopped" = konec, dalsi neprijdou); out_data: prijata data aplikace.
APSSH_API int32_t apssh_session_connection_wait(apssh_session_connection* session, int32_t timeout_ms,
                                                apssh_buffer* out_events_json, apssh_buffer* out_data);
// Data aplikace protejsku (po udalosti "session_opened"); pri zahlcene lince ceka.
// Chyby: INVALID_ARGUMENT (relace jeste neni otevrena), IO (relace skoncila).
APSSH_API int32_t apssh_session_connection_send(apssh_session_connection* session, const uint8_t* data, size_t size);
// {"state":handshake|open|closed,"role","session_id","leg_node","device_id","peer_device_id",
// "bytes_sent","bytes_received","stopped":bool}.
APSSH_API int32_t apssh_session_connection_state(const apssh_session_connection* session, apssh_buffer* out_json);
APSSH_API int32_t apssh_session_connection_take_log(apssh_session_connection* session, apssh_buffer* out_json);
// Radne zavreni (zaviraci ramec obalu, zavreni nohy, konec vlakna).
APSSH_API int32_t apssh_session_connection_close(apssh_session_connection* session);

// ---- Varianty s casem volani a zmena seznamu zarizeni (od verze 1.3.0) ----
//
// Funkce bez `now_ms` (transport_closed, close, notify, offer_notification) davaji zaznamum logu cas
// posledniho volani, ktere cas predalo. Varianty `_at` predaji cas tohoto volani - novy kod pouziva je.
APSSH_API int32_t apssh_client_transport_closed_at(apssh_client* client, const char* reason, uint64_t now_ms);
APSSH_API int32_t apssh_client_close_at(apssh_client* client, uint64_t now_ms);
APSSH_API int32_t apssh_session_transport_closed_at(apssh_session* session, const char* reason, uint64_t now_ms);
APSSH_API int32_t apssh_session_close_at(apssh_session* session, uint64_t now_ms);
APSSH_API int32_t apssh_server_transport_closed_at(apssh_server* server, const char* reason, uint64_t now_ms);
APSSH_API int32_t apssh_server_notify_at(apssh_server* server, const uint8_t* notification_json, size_t notification_size,
                                         uint64_t now_ms);
APSSH_API int32_t apssh_server_offer_notification_at(apssh_server* server, const uint8_t* notification_json,
                                                     size_t notification_size, uint64_t now_ms, int32_t* out_sent);
APSSH_API int32_t apssh_server_close_at(apssh_server* server, const char* reason, uint64_t now_ms);
// Jako apssh_session_take_output, ale vyda nejvys max_bytes bajtu (0 = bez meze); zbytek zustane ve
// fronte pro dalsi volani. Token (prvni vystup) vyda vzdy cely a samotny. Kdo vede datovou nohu sam,
// vola s max_bytes = 65536: relay prijima zpravy WebSocketu nejvys 64 KiB.
APSSH_API int32_t apssh_session_take_output_limited(apssh_session* session, size_t max_bytes, apssh_buffer* out_data);
// Zmena seznamu zarizeni (jen pocitac, ktery drzi uzivatelsky klic): podepise novou verzi seznamu bez
// zarizeni device_id (32 B) / s jeho novym jmenem, prijme ji (udalost "device_list_changed") a posle
// relay v novem hello. Odvolany pocitac dal zna uzivatelsky klic (docs/apssh/design.md, R3).
// Chyby: INVALID_ARGUMENT (stav, hello je na ceste, zarizeni nedrzi uzivatelsky klic, odvolani sebe,
// neplatne nebo obsazene jmeno), NOT_FOUND (zarizeni v seznamu neni).
APSSH_API int32_t apssh_client_revoke_device(apssh_client* client, const uint8_t* device_id, size_t size, uint64_t now_ms);
APSSH_API int32_t apssh_client_rename_device(apssh_client* client, const uint8_t* device_id, size_t size, const char* name,
                                             uint64_t now_ms);
APSSH_API int32_t apssh_connection_revoke_device(apssh_connection* connection, const uint8_t* device_id, size_t size);
APSSH_API int32_t apssh_connection_rename_device(apssh_connection* connection, const uint8_t* device_id, size_t size,
                                                 const char* name);

// ---- Fasada: zarizeni s profilem na disku (od verze 1.3.0) ----
//
// Jeden objekt = jedno zarizeni: profil ve slozce na disku (klice zarizeni, nastaveni, ucet, seznam
// zarizeni, pripnuty klic sluzby), ridici spojeni a relace. Vse, co se o uctu a seznamu zmeni, uklada
// fasada sama driv, nez o tom vyda udalost. Tvary JSON: docs/api/apssh_c.md.

// options_json (smi byt NULL): {"profile": slozka profilu (prazdna = ITHACA_CONFIG_DIR, jinak vychozi
// slozka uzivatele), "create": bool (vychozi true; false = profil musi existovat), "log": bool (vychozi
// true: log do <profil>/apssh.log), "transport":{...}, "reconnect":{...}}. K relay se nepripojuje.
// Chyby: BUSY (profil ma otevreny jiny proces), NOT_FOUND, FORMAT (poskozeny profil - text rika, ktery
// soubor), UNSUPPORTED (novejsi format), VERIFICATION_FAILED (ulozeny seznam neplati), IO.
APSSH_API int32_t apssh_device_open(const uint8_t* options_json, size_t options_size, apssh_device** out_device);
// Odpoji se a uvolni objekt i zamek profilu (otevrene relace drzi profil zamceny, dokud ziji).
APSSH_API void apssh_device_free(apssh_device* device);
// {"directory","version","device_id","key_store":"software","settings":{"name","device_class","role",
// "relay","realm","log.level","language","proxy","direct"},"proxy" (pouzita proxy "host:port", "" = napremo),"registration":unregistered|registered|lost,"user_id","safety_code",
// "safety_code_display","device_list_version","device_count","service_pin":null|{"relay","service_key",
// "fingerprint","fingerprint_display"},"started","link":connecting|open|waiting|stopped,"connected",
// "attempt","close_reason","pending":none|registration_waiting_email|registration_waiting_code|
// device_add_waiting_code|device_add_waiting_pairing|device_add_waiting_approval,"pairing_code",
// "pairing_code_display"}. Klice safety_code* a pairing_code* jen kdyz hodnota je.
APSSH_API int32_t apssh_device_status(const apssh_device* device, apssh_buffer* out_json);
// Nastaveni: "name", "device_class" (computer|phone), "role" (client|server|both), "relay", "realm",
// "log.level" (debug|info|warning|error|off), "language" (en|cs), "proxy" (auto | none | http://[uzivatel@]host:port), "direct" (auto | off). Krome log.level, language a proxy jen kdyz spojeni nebezi; jmeno zarizeni
// s uctem se meni pres apssh_device_rename.
APSSH_API int32_t apssh_device_set_setting(apssh_device* device, const char* key, const char* value);
// Dotaz compat, pripnuti klice sluzby (pri prvnim pouziti; zmena klice = VERIFICATION_FAILED a spojeni
// se neotevre) a start ridiciho spojeni, ktere se pak navazuje a obnovuje samo.
// Chyby: INVALID_ARGUMENT (chybi relay, spojeni uz bezi, ucet patri jinemu relay), UNSUPPORTED (relay
// tuto verzi klienta neprijima), VERIFICATION_FAILED, NOT_FOUND, IO, TIMEOUT, BUSY.
APSSH_API int32_t apssh_device_connect(apssh_device* device);
// Ceka na vyrizene hello. Chyby: TIMEOUT, IO (spojeni skoncilo a dal se nenavazuje).
APSSH_API int32_t apssh_device_wait_connected(apssh_device* device, int32_t timeout_ms);
// Radny konec ridiciho spojeni; relace bezi dal.
APSSH_API int32_t apssh_device_disconnect(apssh_device* device);
// Preskoci cekani na dalsi pokus o spojeni (zmena site).
APSSH_API int32_t apssh_device_reconnect_now(apssh_device* device);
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
APSSH_API int32_t apssh_device_wait_events(apssh_device* device, int32_t timeout_ms, apssh_buffer* out_json);

// Registrace (prvni zarizeni uctu). Navic APSSH_IO: spojeni neni otevrene.
APSSH_API int32_t apssh_device_register_account(apssh_device* device, const char* email);
APSSH_API int32_t apssh_device_complete_registration(apssh_device* device, const char* totp_code);
APSSH_API int32_t apssh_device_cancel_registration(apssh_device* device);
// Pridani tohoto zarizeni k uctu.
APSSH_API int32_t apssh_device_request_device_add(apssh_device* device, const char* email);
APSSH_API int32_t apssh_device_confirm_device_add(apssh_device* device, const char* totp_code);
APSSH_API int32_t apssh_device_confirm_pairing_code(apssh_device* device);
APSSH_API int32_t apssh_device_discard_device_add(apssh_device* device);
// Schvaleni jineho zarizeni. Zadosti cekajici na rozhodnuti: JSON pole (tvar udalosti
// "device_add_requested" bez klice "event"). pairing_id ma 16 B.
APSSH_API int32_t apssh_device_pending_requests(const apssh_device* device, apssh_buffer* out_json);
APSSH_API int32_t apssh_device_approve_device_add(apssh_device* device, const uint8_t* pairing_id, size_t size);
APSSH_API int32_t apssh_device_reject_device_add(apssh_device* device, const uint8_t* pairing_id, size_t size);
// Zarizeni uctu: JSON pole [{"device_id","name","device_class","added_at","this_device","status_known",
// "online", a kdyz status_known: "device_info":{...},"recent_addresses":[{"address","seen_at"}]}].
// Zaznamy jsou z podepsaneho seznamu (overeno); online, device_info a adresy jsou od relay (neovereno).
APSSH_API int32_t apssh_device_devices(const apssh_device* device, apssh_buffer* out_json);
// Nove jmeno / odvolani zarizeni uctu (device_id 32 B); jako apssh_connection_rename_device / revoke_device.
APSSH_API int32_t apssh_device_rename(apssh_device* device, const uint8_t* device_id, size_t size, const char* name);
APSSH_API int32_t apssh_device_revoke(apssh_device* device, const uint8_t* device_id, size_t size);
// Smaze ucet z profilu (identita zarizeni zustava) / zapomene pripnuty klic sluzby (jen profil bez
// uctu). Oboji jen kdyz spojeni nebezi.
APSSH_API int32_t apssh_device_reset_account(apssh_device* device);
APSSH_API int32_t apssh_device_forget_service_key(apssh_device* device);

// Spoji se se zarizenim uctu (device_id 32 B): connect na relay, datova noha, apssh obal. Ceka nejdele
// timeout_ms na odpoved relay; overeni protejsku pak hlida apssh_device_session_wait_open.
// Chyby: IO (spojeni neni otevrene), INVALID_ARGUMENT, NOT_FOUND (cil je offline), BUSY, TIMEOUT.
APSSH_API int32_t apssh_device_connect_to(apssh_device* device, const uint8_t* device_id, size_t size, const char* application,
                                          int32_t timeout_ms, apssh_device_session** out_session);
// Prijme / odmitne prichozi relaci z udalosti "incoming_session" (session_id 16 B).
APSSH_API int32_t apssh_device_accept_incoming(apssh_device* device, const uint8_t* session_id, size_t size,
                                               apssh_device_session** out_session);
APSSH_API int32_t apssh_device_reject_incoming(apssh_device* device, const uint8_t* session_id, size_t size);
// Prichozi zadosti cekajici na rozhodnuti (tvar udalosti "incoming_session" bez klice "event").
APSSH_API int32_t apssh_device_pending_incoming(const apssh_device* device, apssh_buffer* out_json);
// Otevrene relace: [{"session_id","peer_device_id","peer_name","application","incoming","opened_at_ms",
// "bytes_sent","bytes_received"}].
APSSH_API int32_t apssh_device_sessions(const apssh_device* device, apssh_buffer* out_json);

// Zavre relaci a uvolni objekt.
APSSH_API void apssh_device_session_free(apssh_device_session* session);
// Ceka, az je protejsek overeny. Chyby: TIMEOUT, IO, VERIFICATION_FAILED (text nese duvod).
APSSH_API int32_t apssh_device_session_wait_open(apssh_device_session* session, int32_t timeout_ms);
// Data protejsku; pri zahlcene lince ceka.
APSSH_API int32_t apssh_device_session_send(apssh_device_session* session, const uint8_t* data, size_t size);
// Ceka nejdele timeout_ms na data nebo konec. out_data: prijata data (smi byt prazdna);
// out_info_json: {"closed":bool (relace skoncila a vse je precteno),"clean","reason","failure"}.
// wait_open a receive jedne relace smi volat v jednu chvili jen jedno vlakno.
APSSH_API int32_t apssh_device_session_receive(apssh_device_session* session, int32_t timeout_ms, apssh_buffer* out_info_json,
                                               apssh_buffer* out_data);
// {"session_id","peer_device_id","peer_name","application","incoming","state":handshake|open|closed,
// "bytes_sent","bytes_received","stopped"}.
APSSH_API int32_t apssh_device_session_state(const apssh_device_session* session, apssh_buffer* out_json);
APSSH_API int32_t apssh_device_session_close(apssh_device_session* session);

// ---- Vzdaleny pristup: SSH uvnitr relace mezi zarizenimi (od verze 1.4.0) ----
//
// Prikaz na jinem zarizeni uctu. Uvnitr relace aplikace "apssh" bezi SSH: cil se prokaze klicem
// hostitele, ktery poslal overenou relaci (zadne "duverovat pri prvnim pouziti"), volajici heslem
// uctu operacniho systemu, pod kterym na cili apssh bezi. Heslo cil chce jen poprve; pak ma volajici
// ZARIZENI povoleni (jen v pameti cile, do odvolani nebo konce sluzby). Tri spatna hesla = blokace
// dvojice zarizeni x ucet na 15 minut. Heslo jde vyhradne parametrem `password` (nikdy v JSON),
// knihovna ho neuklada ani neloguje.
// Knihovna sestavena bez SSH (ITHACA_LIB_WITH_APSSH_SSH=OFF): apssh_access_available() vraci 0 a
// ostatni funkce teto casti APSSH_UNSUPPORTED.

// 1 = knihovna umi vzdaleny pristup (je sestavena s SSH), 0 = neumi.
APSSH_API int32_t apssh_access_available(void);

// Cil: sluzba, ktera prijima relace vzdaleneho pristupu. Klic hostitele (apssh.ssh_host_key) a
// pocitadla spatnych hesel (apssh.ssh_attempts.json) drzi v profilu zarizeni; `device` musi sluzbu prezit.
// options_json (smi byt NULL): {"allow_exec": bool (vychozi FALSE - vzdalene prikazy zakazane),
// "failure_delay_ms": zdrzeni po spatnem hesle (1000), "max_failures" (3), "block_seconds" (900),
// "max_connections" (16)}. Heslo overuje operacni system (Windows LogonUser, jinde PAM).
// Chyby: IO, FORMAT (poskozeny klic hostitele), INTERNAL, UNSUPPORTED.
APSSH_API int32_t apssh_access_service_open(apssh_device* device, const uint8_t* options_json, size_t options_size,
                                            apssh_access_service** out_service);
// JEN PRO TESTY: jako apssh_access_service_open, ale heslo NEOVERUJE operacni system - prijme se
// presne `test_password` (aspon 8 bajtu). Sluzba o sobe hlasi "verifier_test_only": true. Program
// apssh ani zadna aplikace tuto funkci nevola; existuje, aby testy nikdy nepotrebovaly skutecne heslo.
APSSH_API int32_t apssh_access_service_open_for_tests(apssh_device* device, const uint8_t* options_json, size_t options_size,
                                                      const uint8_t* test_password, size_t test_password_size,
                                                      apssh_access_service** out_service);
// Zavre bezici relace vzdaleneho pristupu, pocka na jejich vlakna a uvolni objekt. Volat pred apssh_device_free.
APSSH_API void apssh_access_service_free(apssh_access_service* service);
// {"account","host_key_fingerprint","allow_exec","verifier":windows_logon|pam|none|test,
// "verifier_available","verifier_test_only","connections"}.
APSSH_API int32_t apssh_access_service_info(const apssh_access_service* service, apssh_buffer* out_json);
// Povoli (1) / zakaze (0) vzdalene prikazy pro dalsi relace.
APSSH_API int32_t apssh_access_service_set_allow_exec(apssh_access_service* service, int32_t allow);
// Prijme prichozi relaci z udalosti "incoming_session" s "application":"apssh" (session_id 16 B) a
// obslouzi ji ve vlastnim vlakne sluzby. Chyby: NOT_FOUND (relace uz neceka), INVALID_ARGUMENT
// (jina aplikace), BUSY (prilis mnoho relaci), IO.
APSSH_API int32_t apssh_access_service_accept(apssh_access_service* service, const uint8_t* session_id, size_t size);
// Zarizeni s povolenim: [{"device_id","granted_at_ms"}].
APSSH_API int32_t apssh_access_service_grants(const apssh_access_service* service, apssh_buffer* out_json);
// Odvola povoleni zarizeni (device_id 32 B) a zavre jeho bezici relace. Chyba: NOT_FOUND (povoleni nema).
APSSH_API int32_t apssh_access_service_revoke(apssh_access_service* service, const uint8_t* device_id, size_t size);
// Odvola vsechna povoleni; out_count (smi byt NULL) = kolik jich bylo.
APSSH_API int32_t apssh_access_service_revoke_all(apssh_access_service* service, int32_t* out_count);

// Volajici: jeden prikaz na zarizeni uctu (device_id 32 B). Blokuje do konce prikazu.
// request_json: {"command": text pro shell cile (povinne), "timeout_ms": mez na prikaz (0 = bez meze),
// "connect_timeout_ms": otevreni relace a kroky SSH (30000), "max_output_bytes": mez vystupu
// (stdout a stderr dohromady; vychozi 16777216, 0 = bez meze) - co se nevejde, se zahodi}.
// input (smi byt NULL): bajty na vstup prikazu. password (smi byt NULL = heslo neni k dispozici):
// heslo uctu na cili v UTF-8; pouzije se jen kdyz ho cil chce, a jen jednou.
// out_result_json: {"exit_status": cislo nebo null (cil kod neposlal),"exit_signal","used_password",
// "host_key_fingerprint","output_truncated": vystup presahl mez a byl zkracen};
// out_stdout / out_stderr: vystup prikazu (bajty).
// Chyby (text apssh_last_error konci uvedenym slovem): UNSUPPORTED "policy_denied" (cil vzdalene
// prikazy nepovoluje) / "verifier_unavailable" (cil heslo neumi overit), VERIFICATION_FAILED
// "password_required" (cil chce heslo a zadne nebylo predano) / "bad_password" / "host_key_mismatch",
// BUSY "blocked:<sekund>" (prilis mnoho spatnych hesel), NOT_FOUND (cil je offline), TIMEOUT, IO.
APSSH_API int32_t apssh_device_exec(apssh_device* device, const uint8_t* device_id, size_t size, const uint8_t* request_json,
                                    size_t request_size, const uint8_t* input, size_t input_size, const uint8_t* password,
                                    size_t password_size, apssh_buffer* out_result_json, apssh_buffer* out_stdout,
                                    apssh_buffer* out_stderr);
// Zrusi na cili povoleni tohoto zarizeni (pristi prikaz bude znovu chtit heslo). Kdyz povoleni neni, vraci OK.
APSSH_API int32_t apssh_device_end_access(apssh_device* device, const uint8_t* device_id, size_t size, int32_t timeout_ms);

// ---- Chat mezi zarizenimi uctu (od verze 1.5.0) ----
// Sluzba nad apssh_device; vlastni vlakna; vysledky frontou (apssh_chat_wait_events). apssh_device_free chat nad
// zarizenim nejdriv zavre (dalsi volani vraci APSSH_IO); objekt chatu je pak stale potreba uvolnit apssh_chat_free.
// apssh_chat_free pocka na volani z jinych vlaken (napr. apssh_chat_wait_events, ktere hned skonci).
// Bajty v JSON jsou hex malymi: conversation_id, origin_device_id, stream, device_id, members[], delivered_to[].
// Zprava v JSON: {"conversation_id","origin_device_id","stream","seq","sent_at_ms","received_at_ms","arrival","text","own"};
// v historii navic "delivered_to":[hex] a "recipients":n (u cizich [] a 0). Text zprav knihovna neloguje.

// options_json (smi byt NULL): {"idle_close_ms","poll_ms","connect_timeout_ms","retry_first_ms","retry_max_ms",
// "max_sessions","max_queued_events","store_directory","memory_store"}. Slozku nezaklada. Chyby: IO, UNSUPPORTED, INVALID_ARGUMENT,
// BUSY (slozku chatu uz ma otevrenou jina sluzba).
APSSH_API int32_t apssh_chat_open(apssh_device* device, const uint8_t* options_json, size_t options_size, apssh_chat** out_chat);
// Zavre a uvolni; NULL nic nedela.
APSSH_API void    apssh_chat_free(apssh_chat* chat);
APSSH_API int32_t apssh_chat_start(apssh_chat* chat);
APSSH_API int32_t apssh_chat_close(apssh_chat* chat);
// {"enabled","store_open","visibility":"hidden"|"devices","state":"available"|"away"|"busy","note","changed_at"}
APSSH_API int32_t apssh_chat_settings(const apssh_chat* chat, apssh_buffer* out_json);
// enabled 1: zalozi slozku chatu v profilu (chyba IO); 0: relacim posle bye disabled.
APSSH_API int32_t apssh_chat_set_enabled(apssh_chat* chat, int32_t enabled);
// "hidden" | "devices". Chyba INVALID_ARGUMENT: chat nebyl nikdy zapnut.
APSSH_API int32_t apssh_chat_set_visibility(apssh_chat* chat, const char* visibility);
// state "available" | "away" | "busy"; note NULL = "" (UTF-8 bez ridicich znaku, nejvys 128 B).
APSSH_API int32_t apssh_chat_set_presence(apssh_chat* chat, const char* state, const char* note);
// Prichozi relace z udalosti zarizeni "incoming_session" s "application":"chat". Chyby: IO (nespustena; odmitnuto),
// BUSY (moc relaci; odmitnuto), NOT_FOUND (vyprsela).
APSSH_API int32_t apssh_chat_accept(apssh_chat* chat, const uint8_t* session_id, size_t size);
APSSH_API int32_t apssh_chat_wake(apssh_chat* chat);
// Rozhodne o udalosti zarizeni (JSON jednoho prvku z apssh_device_wait_events). *out_handled = 1, kdyz ji spotrebovala.
APSSH_API int32_t apssh_chat_handle_device_event(apssh_chat* chat, const uint8_t* event_json, size_t size, int32_t* out_handled);
// [{"conversation_id","kind","members":[hex],"title","archived","message_count","unread", a kdyz je: "last":zprava}]
APSSH_API int32_t apssh_chat_conversations(const apssh_chat* chat, apssh_buffer* out_json);
// query_json (smi byt NULL): {"limit": 1..500 (vychozi 50), "before": {"sent_at_ms","origin_device_id","stream","seq"}} (before nepovinne)
APSSH_API int32_t apssh_chat_history(const apssh_chat* chat, const uint8_t* conversation_id, size_t size,
                                     const uint8_t* query_json, size_t query_size, apssh_buffer* out_json);
// out_json = ulozena zprava ("own": true). Chyby: INVALID_ARGUMENT, NOT_FOUND, BUSY ("quota"), IO (neulozena).
APSSH_API int32_t apssh_chat_send(apssh_chat* chat, const uint8_t* conversation_id, size_t size, const char* text,
                                  apssh_buffer* out_json);
APSSH_API int32_t apssh_chat_mark_read(apssh_chat* chat, const uint8_t* conversation_id, size_t size);
// Smaze mistni kopii konverzace (uvolni misto); relace zacnou znovu a zpravy autoru z aktualniho seznamu se
// znovu stahnou. Chyby: NOT_FOUND, IO, INVALID_ARGUMENT.
APSSH_API int32_t apssh_chat_delete_conversation(apssh_chat* chat, const uint8_t* conversation_id, size_t size);
APSSH_API int32_t apssh_chat_set_typing(apssh_chat* chat, const uint8_t* conversation_id, size_t size, int32_t active);
// [{"device_id","name","status_known","online","live","path","state":"unknown"|"available"|"away"|"busy","note","changed_at","pending"}]
APSSH_API int32_t apssh_chat_peers(const apssh_chat* chat, apssh_buffer* out_json);
// Pole udalosti: {"event":"message_added", ...zprava} / {"event":"message_delivered","conversation_id","device_id","stream","through_seq"}
// / {"event":"presence_changed","device_id"} / {"event":"typing_changed","conversation_id","device_id","active"}
// / {"event":"peer_link_changed","device_id","live","path"} / {"event":"conversation_changed","conversation_id"}
// / {"event":"storage_failed","what","detail"} / {"event":"events_dropped","count"}.
// Po close a prazdne fronte: APSSH_IO.
APSSH_API int32_t apssh_chat_wait_events(apssh_chat* chat, int32_t timeout_ms, apssh_buffer* out_json);

// Bez site a vlaken. kind "self": user_id, zarizeni NULL/0; kind "device": user_id NULL, dve zarizeni po 32 B. Chyba: INVALID_ARGUMENT.
APSSH_API int32_t apssh_chat_conversation_id(const char* kind, const char* user_id, const uint8_t* device_a, size_t device_a_size,
                                             const uint8_t* device_b, size_t device_b_size, apssh_buffer* out_id);
// Ramec v JSON (stejne klice jako CBOR, bajty hex) <-> telo (CBOR bez delky). Chyby: INVALID_ARGUMENT (encode), FORMAT (decode; text = duvod).
APSSH_API int32_t apssh_chat_frame_encode(const uint8_t* frame_json, size_t frame_size, apssh_buffer* out_body);
APSSH_API int32_t apssh_chat_frame_decode(const uint8_t* body, size_t size, apssh_buffer* out_json);

/* APSSH-CDEF-END */

#ifdef __cplusplus
}  // extern "C"
#endif

#endif  // ITHACA_APSSH_APSSH_C_H
