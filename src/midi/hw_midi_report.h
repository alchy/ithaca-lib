/* @component midi
 * @purpose   Vnitrni hlaseni MIDI adapteru: jedine misto, kudy jdou zpravy ven (budouci logger).
 * @depends   -
 * @thread    any
 *
 * Vse, co by adapter jinak logoval, jde pres ithaca_midi_report(). Zprava se preda prijemci
 * nastavenemu funkci ithaca_midi_set_log_hook() (hw_midi.h). Az bude v knihovne logger,
 * staci v tovarne nastavit prijemce, ktery vola LOG_INFO / LOG_WARN / LOG_ERROR.
 *
 * NIKDY se nevola z vlakna MIDI adapteru ani ze zvukoveho vlakna (formatuje text).
 */
#ifndef ITHACA_MIDI_HW_MIDI_REPORT_H
#define ITHACA_MIDI_HW_MIDI_REPORT_H

#ifdef __cplusplus
extern "C" {
#endif

/* Zformatuje zpravu (jako printf, nejvys 511 znaku) a preda ji prijemci hlaseni.
 * Vlakno: libovolne, NE vlakno adapteru ani zvukove. Chyba: zadna (bez prijemce se zahodi). */
void ithaca_midi_report(int level, const char* format, ...)
#if defined(__GNUC__) || defined(__clang__)
    __attribute__((format(printf, 2, 3)))
#endif
    ;

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* ITHACA_MIDI_HW_MIDI_REPORT_H */
