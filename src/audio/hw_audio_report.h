/* @component audio
 * @purpose   Vnitrni hlaseni zvukoveho adapteru: jedine misto, kudy jdou zpravy ven (budouci logger).
 * @depends   -
 * @thread    any
 *
 * Vse, co by adapter jinak logoval, jde pres ithaca_audio_report(). Zprava se preda prijemci
 * nastavenemu funkci ithaca_audio_set_log_hook() (hw_audio.h). Az bude v knihovne logger,
 * staci v tovarne nastavit prijemce, ktery vola LOG_INFO / LOG_WARN / LOG_ERROR.
 *
 * NIKDY se nevola ze zvukoveho vlakna (formatuje text).
 */
#ifndef ITHACA_AUDIO_HW_AUDIO_REPORT_H
#define ITHACA_AUDIO_HW_AUDIO_REPORT_H

#ifdef __cplusplus
extern "C" {
#endif

/* Zformatuje zpravu (jako printf, nejvys 511 znaku) a preda ji prijemci hlaseni.
 * Vlakno: libovolne, NE zvukove. Chyba: zadna (bez prijemce se zprava zahodi). */
void ithaca_audio_report(int level, const char* format, ...)
#if defined(__GNUC__) || defined(__clang__)
    __attribute__((format(printf, 2, 3)))
#endif
    ;

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* ITHACA_AUDIO_HW_AUDIO_REPORT_H */
