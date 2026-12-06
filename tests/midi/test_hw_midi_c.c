/* @component midi-tests
 * @purpose   Dukaz, ze hw_midi.h je cisty C11: prelozi se prekladacem C a zakladni volani funguji.
 * @depends   midi
 */
#include <ithaca/midi/hw_midi.h>

#include <stdio.h>
#include <string.h>

static void ignore_message(void* user, const uint8_t* bytes, size_t count, double delta_s) {
    (void)user;
    (void)bytes;
    (void)count;
    (void)delta_s;
}

int main(void) {
    int failures = 0;
    int count = -1;
    char names[4096];
    ithaca_midi_in* midi = NULL;

    if (strcmp(ithaca_midi_error_text(ITHACA_MIDI_OK), "ok") != 0) {
        printf("CHYBA: text pro ITHACA_MIDI_OK\n");
        ++failures;
    }
    if (ithaca_midi_in_open(-1, ignore_message, NULL, &midi) != ITHACA_MIDI_ERR_INVALID_ARGUMENT || midi != NULL) {
        printf("CHYBA: zaporny index mel vratit INVALID_ARGUMENT\n");
        ++failures;
    }
    /* Vycet smi selhat jen kodem ovladace (stroj bez MIDI), nikdy padem. */
    {
        const int code = ithaca_midi_in_list(names, sizeof(names), &count);
        if (code != ITHACA_MIDI_OK && code != ITHACA_MIDI_ERR_DRIVER && code != ITHACA_MIDI_ERR_BUFFER_TOO_SMALL) {
            printf("CHYBA: vycet portu vratil %d (%s)\n", code, ithaca_midi_error_text(code));
            ++failures;
        }
        printf("MIDI vstupu: %d (%s)\n", count, ithaca_midi_error_text(code));
    }
    ithaca_midi_in_close(NULL);

    printf(failures == 0 ? "v poradku\n" : "selhalo\n");
    return failures == 0 ? 0 : 1;
}
