/* @component audio-tests
 * @purpose   Dukaz, ze hw_audio.h je cisty C11: prelozi se prekladacem C a zakladni volani funguji.
 * @depends   audio
 */
#include <ithaca/audio/hw_audio.h>

#include <stdio.h>
#include <string.h>

static void silent_render(void* user, float* interleaved, uint32_t frames) {
    (void)user;
    memset(interleaved, 0, sizeof(float) * 2 * frames);
}

int main(void) {
    int failures = 0;
    int count = -1;
    ithaca_audio_stream* stream = NULL;
    ithaca_audio_spec spec;

    memset(&spec, 0, sizeof(spec));
    spec.device_index = -1;
    spec.sample_rate = 0; /* nesmyslna frekvence: otevreni se musi odmitnout bez sahnuti na zarizeni */
    spec.block_size = 256;
    spec.channels = 2;

    if (strcmp(ithaca_audio_error_text(ITHACA_AUDIO_OK), "ok") != 0) {
        printf("CHYBA: text pro ITHACA_AUDIO_OK\n");
        ++failures;
    }
    if (ithaca_audio_open_output(&spec, silent_render, NULL, &stream) != ITHACA_AUDIO_ERR_INVALID_ARGUMENT ||
        stream != NULL) {
        printf("CHYBA: nulova frekvence mela vratit INVALID_ARGUMENT\n");
        ++failures;
    }
    /* Vycet smi selhat jen kodem (stroj bez zvuku), nikdy padem. */
    {
        const int code = ithaca_audio_list_outputs(NULL, 0, &count);
        if (code != ITHACA_AUDIO_OK && code != ITHACA_AUDIO_ERR_NO_BACKEND && code != ITHACA_AUDIO_ERR_LIST_FAILED) {
            printf("CHYBA: vycet vystupu vratil %d (%s)\n", code, ithaca_audio_error_text(code));
            ++failures;
        }
        printf("zvukovych vystupu: %d (%s)\n", count, ithaca_audio_error_text(code));
    }
    ithaca_audio_close(NULL);

    printf(failures == 0 ? "v poradku\n" : "selhalo\n");
    return failures == 0 ? 0 : 1;
}
