/* @component midi
 * @purpose   Ploche C rozhrani MIDI vstupu (vycet portu, otevreni, virtualni port) nad RtMidi.
 * @depends   -
 * @thread    any
 *
 * Nejnizsi patro MIDI: C11, nepruhledny ukazatel, funkce vraci kod chyby (0 = v poradku).
 * Zadne tridy ani vyjimky (vyjimky RtMidi se zachyti uvnitr). Aplikace obvykle pouziva C++
 * port (midi_backend.h) a tovarnu (midi_factory.h).
 *
 * Tato vrstva pracuje se SUROVYMI jmeny portu, jak je hlasi ovladac (dva porty mohou mit
 * stejne jmeno). Jedinecna jmena (" #2") pocita az C++ obal (port_names.h).
 */
#ifndef ITHACA_MIDI_HW_MIDI_H
#define ITHACA_MIDI_HW_MIDI_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Kody chyb. Text ke kodu vraci ithaca_midi_error_text(). */
enum {
    ITHACA_MIDI_OK                   = 0,
    ITHACA_MIDI_ERR_INVALID_ARGUMENT = 1,
    ITHACA_MIDI_ERR_DRIVER           = 2, /* ovladac MIDI nejde inicializovat nebo selhal */
    ITHACA_MIDI_ERR_NO_PORT          = 3, /* port s danym indexem nebo jmenem neexistuje */
    ITHACA_MIDI_ERR_OPEN_FAILED      = 4,
    ITHACA_MIDI_ERR_UNSUPPORTED      = 5, /* platforma to neumi (virtualni port na Windows) */
    ITHACA_MIDI_ERR_BUFFER_TOO_SMALL = 6, /* seznam jmen se nevesel do predaneho bufferu */
    ITHACA_MIDI_ERR_OUT_OF_MEMORY    = 7
};

/* Zavaznost hlaseni pro ithaca_midi_log_fn. */
enum {
    ITHACA_MIDI_LOG_INFO  = 0,
    ITHACA_MIDI_LOG_WARN  = 1,
    ITHACA_MIDI_LOG_ERROR = 2
};

typedef struct ithaca_midi_in ithaca_midi_in; /* nepruhledne */

/* Prijemce syrovych zprav: `bytes` (stavovy bajt + data) plati jen po dobu volani;
 * delta_s = cas od predchozi zpravy [s].
 * Vlakno: vlakno MIDI adapteru (ne zvukove, ne GUI); nesmi blokovat ani vyhodit vyjimku. */
typedef void (*ithaca_midi_in_fn)(void* user, const uint8_t* bytes, size_t count, double delta_s);

/* Prijemce hlaseni adapteru (otevreny port, duvod selhani). Vola se na vlakne, ktere vola
 * funkce teto hlavicky - nikdy z vlakna MIDI adapteru. `message` plati jen po dobu volani. */
typedef void (*ithaca_midi_log_fn)(void* user, int level, const char* message);

/* Nastavi prijemce hlaseni (NULL = hlaseni se zahazuji, vychozi stav).
 * Vlakno: libovolne, ale ne soubezne s jinymi funkcemi teto hlavicky (nastavit pri startu).
 * Chyba: zadna. */
void ithaca_midi_set_log_hook(ithaca_midi_log_fn fn, void* user);

/* Vypise VSECHNA surova jmena vstupnich portu jednim volanim (klient ovladace se stavi jen
 * jednou). Jmena jsou za sebou oddelena '\0' a seznam konci prazdnym retezcem, tedy "\0\0"
 * (prazdny seznam je jedine '\0'). Do `count` zapise pocet portu.
 * DRAHA operace: volat na zadost (RESCAN) nebo pri startu, ne kazdy snimek.
 * Vlakno: libovolne, ne zvukove. Chyba: kod chyby; pri ITHACA_MIDI_ERR_BUFFER_TOO_SMALL je
 * v `count` pocet portu a volajici to zkusi s vetsim bufferem. */
int ithaca_midi_in_list(char* names, size_t capacity, int* count);

/* Otevre vstupni port podle indexu ve vyctu a zacne volat `fn`.
 * POZOR: index se po pripojeni zarizeni meni - radeji ithaca_midi_in_open_named().
 * Vlakno: libovolne, ne zvukove; muze blokovat. Chyba: kod chyby, *out = NULL. */
int ithaca_midi_in_open(int index, ithaca_midi_in_fn fn, void* user, ithaca_midi_in** out);

/* Otevre vstupni port s PRESNYM surovym jmenem; `occurrence` vybira mezi porty stejneho
 * jmena (0 = prvni, 1 = druhy, ...). Jmeno se hleda na teze instanci ovladace, ktera port
 * otevira, takze zmena seznamu mezi vyctem a otevrenim neotevre jiny port.
 * Vlakno: libovolne, ne zvukove; muze blokovat. Chyba: kod chyby, *out = NULL. */
int ithaca_midi_in_open_named(const char* raw_name, int occurrence, ithaca_midi_in_fn fn, void* user,
                              ithaca_midi_in** out);

/* Vytvori virtualni vstupni port, do ktereho mohou posilat jine aplikace. Jen macOS
 * (a Linux s ALSA); na Windows vraci ITHACA_MIDI_ERR_UNSUPPORTED.
 * Vlakno: libovolne, ne zvukove. Chyba: kod chyby, *out = NULL. */
int ithaca_midi_in_open_virtual(const char* name, ithaca_midi_in_fn fn, void* user, ithaca_midi_in** out);

/* Zavre port a uvolni pamet; NULL je povoleno. BLOKUJE - ovladac muze zavirani zdrzet
 * o sekundy. Po navratu uz se `fn` nevola.
 * Vlakno: libovolne, ne zvukove a radeji ne GUI. Chyba: zadna. */
void ithaca_midi_in_close(ithaca_midi_in* midi);

/* Vrati staticky anglicky text ke kodu chyby (nikdy NULL).
 * Vlakno: libovolne, RT-SAFE. Chyba: pro neznamy kod vraci "unknown error". */
const char* ithaca_midi_error_text(int code);

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* ITHACA_MIDI_HW_MIDI_H */
