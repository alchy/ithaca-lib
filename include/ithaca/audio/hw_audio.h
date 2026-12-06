/* @component audio
 * @purpose   Ploche C rozhrani zvukoveho hardwaru (vystup, vstup, vycet zarizeni) nad miniaudio.
 * @depends   -
 * @thread    any
 *
 * Nejnizsi patro zvuku: C11, nepruhledny ukazatel, proste struktury, funkce vraci kod chyby
 * (0 = v poradku). Zadne tridy, sablony ani vyjimky. Aplikace obvykle pouziva C++ port
 * (audio_backend.h, audio_capture.h) a tovarnu (audio_factory.h); toto rozhrani je pro
 * nizkourovnovy kod a pro obal knihovny.
 *
 * Zivotni cyklus proudu: open -> start -> (bezi, vola se callback) -> stop -> close.
 * Pevnou velikost bloku zajistuje miniaudio; tato vrstva jen preposila ukazatel na data,
 * nema vlastni mezibuffer, frontu ani zamek.
 */
#ifndef ITHACA_AUDIO_HW_AUDIO_H
#define ITHACA_AUDIO_HW_AUDIO_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Kody chyb. Text ke kodu vraci ithaca_audio_error_text(). */
enum {
    ITHACA_AUDIO_OK                   = 0,
    ITHACA_AUDIO_ERR_INVALID_ARGUMENT = 1, /* NULL ukazatel nebo nesmyslna hodnota ve spec */
    ITHACA_AUDIO_ERR_NO_BACKEND       = 2, /* zvukovy podsystem systemu nejde inicializovat */
    ITHACA_AUDIO_ERR_LIST_FAILED      = 3, /* vycet zarizeni selhal */
    ITHACA_AUDIO_ERR_NO_DEVICE        = 4, /* zarizeni s danym jmenem nebo indexem neexistuje */
    ITHACA_AUDIO_ERR_OPEN_FAILED      = 5, /* zarizeni nejde otevrit (format, vyhradni pristup, ...) */
    ITHACA_AUDIO_ERR_START_FAILED     = 6,
    ITHACA_AUDIO_ERR_STOP_FAILED      = 7,
    ITHACA_AUDIO_ERR_OUT_OF_MEMORY    = 8
};

/* Zavaznost hlaseni pro ithaca_audio_log_fn. */
enum {
    ITHACA_AUDIO_LOG_INFO  = 0,
    ITHACA_AUDIO_LOG_WARN  = 1,
    ITHACA_AUDIO_LOG_ERROR = 2
};

typedef struct ithaca_audio_stream ithaca_audio_stream; /* nepruhledne */

typedef struct ithaca_audio_spec {
    int device_index;        /* -1 = vychozi zarizeni systemu; jinak index z vyctu */
    int sample_rate;         /* napr. 48000 */
    int block_size;          /* framu na callback, napr. 256; vstup: 0 = necha se na zarizeni */
    int channels;            /* vystup: 2; vstup: 1 nebo 2 */
    int exclusive;           /* 1 = vyhradni pristup (WASAPI exclusive) */
    int variable_block;      /* 1 = predat blok, jaky da zarizeni (block_size je jen napoved) */
    int periods;             /* pocet period v bufferu zarizeni; 0 = vychozi adapteru */
    const char* device_name; /* NULL nebo "" = plati device_index; jinak PRESNE jmeno zarizeni,
                                hleda se pri otevirani (ma prednost pred indexem) */
} ithaca_audio_spec;

typedef struct ithaca_audio_device_info {
    int  index;              /* poradi ve vyctu; -1 u proudu otevreneho jako vychozi zarizeni */
    int  is_default;
    int  sample_rate;        /* vnitrni frekvence zarizeni; 0 = neznama */
    int  period_frames;      /* jen u otevreneho proudu */
    int  periods;            /* jen u otevreneho proudu */
    int  exclusive;          /* jen u otevreneho proudu */
    char name[128];
    char backend[32];        /* "Core Audio", "WASAPI", ... */
} ithaca_audio_device_info;

/* Zdroj zvuku: naplni `frames` framu prokladanych vzorku float32 (pocet kanalu ze spec).
 * Vlakno: ZVUKOVE vlakno; RT-SAFE na strane volaneho - nesmi blokovat, alokovat ani delat I/O. */
typedef void (*ithaca_audio_render_fn)(void* user, float* interleaved, uint32_t frames);

/* Prijemce nahravky: `frames` framu prokladanych vzorku float32 o `channels` kanalech.
 * Vlakno: ZVUKOVE vlakno; RT-SAFE na strane volaneho. */
typedef void (*ithaca_audio_capture_fn)(void* user, const float* interleaved, uint32_t frames, int channels);

/* Prijemce hlaseni adapteru (otevreni zarizeni, duvod selhani). Vola se na vlakne, ktere
 * vola funkce teto hlavicky - NIKDY ze zvukoveho vlakna. `message` plati jen po dobu volani. */
typedef void (*ithaca_audio_log_fn)(void* user, int level, const char* message);

/* Nastavi prijemce hlaseni (NULL = hlaseni se zahazuji, vychozi stav).
 * Vlakno: libovolne, ale ne soubezne s jinymi funkcemi teto hlavicky (nastavit pri startu).
 * Chyba: zadna. */
void ithaca_audio_set_log_hook(ithaca_audio_log_fn fn, void* user);

/* Vycte vystupni zarizeni. Do `out` zapise nejvys `capacity` polozek, do `count` CELKOVY
 * pocet zarizeni (muze byt vetsi nez capacity; out smi byt NULL pri capacity 0).
 * DRAHA operace, muze kratce zdrzet bezici proud: volat na zadost, ne kazdy snimek.
 * Vlakno: libovolne, ne zvukove. Chyba: kod chyby, count = 0. */
int ithaca_audio_list_outputs(ithaca_audio_device_info* out, int capacity, int* count);

/* Vycte vstupni zarizeni; jinak stejne jako ithaca_audio_list_outputs().
 * Vlakno: libovolne, ne zvukove. Chyba: kod chyby, count = 0. */
int ithaca_audio_list_inputs(ithaca_audio_device_info* out, int capacity, int* count);

/* Otevre vystupni zarizeni (zatim nehraje). `fn` se zacne volat po ithaca_audio_start().
 * Vlakno: libovolne, ne zvukove; blokuje. Chyba: kod chyby, *out = NULL. */
int ithaca_audio_open_output(const ithaca_audio_spec* spec, ithaca_audio_render_fn fn, void* user,
                             ithaca_audio_stream** out);

/* Otevre vstupni zarizeni pro nahravani (zatim nenahrava).
 * Vlakno: libovolne, ne zvukove; blokuje. Chyba: kod chyby, *out = NULL. */
int ithaca_audio_open_input(const ithaca_audio_spec* spec, ithaca_audio_capture_fn fn, void* user,
                            ithaca_audio_stream** out);

/* Spusti proud: callback se zacne volat na zvukovem vlakne.
 * Vlakno: libovolne, ne zvukove. Chyba: kod chyby. */
int ithaca_audio_start(ithaca_audio_stream* stream);

/* Zastavi proud. Vraci AZ PO dobehu posledniho callbacku; na zastavenem proudu nedela nic.
 * Vlakno: libovolne, ne zvukove; blokuje. Chyba: kod chyby. */
int ithaca_audio_stop(ithaca_audio_stream* stream);

/* Zastavi (pokud bezi) a zavre proud a uvolni jeho pamet; NULL je povoleno.
 * Vlakno: libovolne, ne zvukove; blokuje. Chyba: zadna. */
void ithaca_audio_close(ithaca_audio_stream* stream);

/* Zapise skutecne nastaveni otevreneho proudu (jmeno, backend, frekvence, perioda).
 * Vlakno: libovolne, ne zvukove. Chyba: kod chyby. */
int ithaca_audio_info(const ithaca_audio_stream* stream, ithaca_audio_device_info* out);

/* Vrati staticky anglicky text ke kodu chyby (nikdy NULL).
 * Vlakno: libovolne, RT-SAFE. Chyba: pro neznamy kod vraci "unknown error". */
const char* ithaca_audio_error_text(int code);

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* ITHACA_AUDIO_HW_AUDIO_H */
