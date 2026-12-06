// @component util
// @purpose   Jednorazove nastaveni audio vlakna (denormaly, RT priorita) bez logovani.
// @depends   -
// @thread    audio
#include <ithaca/util/audio_thread.h>

#include <ithaca/util/denormals.h>

namespace ithaca::util {

AudioThreadSetup setupAudioThreadOnce(int sample_rate, int block_size, bool want_rt_priority) noexcept {
    AudioThreadSetup setup;

    // Flush denormalu - jednou na vlakno. Brani spickam zateze z doznivajicich signalu.
    static thread_local bool t_denormals_set = false;
    if (!t_denormals_set) {
        enableFlushDenormals();
        t_denormals_set = true;
        setup.first_call = true;
    }

    // RT priorita - jednou na vlakno a jen kdyz si ji aplikace vyzadala.
    static thread_local bool t_rt_attempted = false;
    if (t_rt_attempted || !want_rt_priority) return setup;
    t_rt_attempted = true;

    RtAudioParams params;
    params.sample_rate = sample_rate;
    params.block_size = block_size;
    setup.rt_attempted = true;
    setup.rt_status = enableRealtimeAudio(params, &setup.rt_error);
    return setup;
}

}  // namespace ithaca::util
