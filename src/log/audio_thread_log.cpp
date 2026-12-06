// @component log
// @purpose   Hlaseni vysledku nastaveni audio vlakna do RT logu.
// @depends   util
// @thread    audio
#include <ithaca/log/audio_thread_log.h>

#include <ithaca/util/audio_thread.h>

namespace ithaca::log {

void setupAudioThreadOnceLogged(int sample_rate, int block_size, bool want_rt_priority, Logger& logger) noexcept {
    const util::AudioThreadSetup setup = util::setupAudioThreadOnce(sample_rate, block_size, want_rt_priority);
    if (!setup.rt_attempted) return;

    switch (setup.rt_status) {
        case util::RtAudioStatus::Full:
            logger.logRT("audio", Severity::Info, "real-time priority active (sr=%d block=%d)", sample_rate, block_size);
            break;
        case util::RtAudioStatus::Partial:
            // Jen Windows: priorita vlakna ano, uloha MMCSS ne.
            logger.logRT("audio", Severity::Info, "real-time priority partial (TIME_CRITICAL yes, MMCSS no; err=%d)",
                         setup.rt_error);
            logger.logRT("audio", Severity::Info,
                         "TIP: check the 'Multimedia Class Scheduler' service (services.msc -> MMCSS); without it "
                         "the audio thread gets a fair share only and jitters under load");
            break;
        case util::RtAudioStatus::Failed:
            logger.logRT("audio", Severity::Warning,
                         "real-time priority failed (err=%d) - default scheduling, risk of jitter", setup.rt_error);
#if defined(_WIN32)
            logger.logRT("audio", Severity::Info,
                         "TIP: check the 'Increase scheduling priority' privilege (secpol.msc -> Local Policies -> "
                         "User Rights Assignment) and the MMCSS service (services.msc)");
#elif defined(__APPLE__)
            logger.logRT("audio", Severity::Info,
                         "TIP: thread_policy_set failed - typically an App Sandbox without the audio entitlement; "
                         "run the application outside the sandbox");
#endif
            break;
    }
}

}  // namespace ithaca::log
