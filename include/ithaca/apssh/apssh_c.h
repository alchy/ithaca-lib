// @component apssh_c
// @purpose   Ploche C API apssh pro sdilenou knihovnu: automat zarizeni, automat relay, relace mezi zarizenimi, koder logu, otisky a softwarove klice, a nad siti dotaz compat, ridici spojeni a relace nad datovou nohou.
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
//     apssh_connection, apssh_session_connection); uvolnuje je prislusna funkce *_free (NULL je dovoleny).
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
//     apssh_session_connection_*; od verze 1.2.0): ty sit, hodiny a vlakno maji - kazde spojeni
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
#define APSSH_API_VERSION 10200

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

/* APSSH-CDEF-END */

#ifdef __cplusplus
}  // extern "C"
#endif

#endif  // ITHACA_APSSH_APSSH_C_H
