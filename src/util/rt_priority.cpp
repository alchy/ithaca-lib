// @component util
// @purpose   Nastaveni real-time priority audio vlakna (macOS Mach, Windows MMCSS).
// @depends   -
// @thread    audio
#include <ithaca/util/rt_priority.h>

#if defined(_WIN32)
#  include <windows.h>
#  include <avrt.h>
#elif defined(__APPLE__)
#  include <mach/mach.h>
#  include <mach/mach_time.h>
#  include <mach/thread_act.h>
#  include <mach/thread_policy.h>
#  include <pthread.h>
#  include <cstdint>
#endif

namespace ithaca::util {

#if defined(_WIN32)
// Uloha MMCSS patri vlaknu; vraci se v disableRealtimeAudio(). Kdyz to volajici zapomene,
// uvolni ji system s koncem procesu.
static thread_local HANDLE t_mmcss_handle = nullptr;
#endif

RtAudioStatus enableRealtimeAudio(const RtAudioParams& params, int* error_code) noexcept {
    if (error_code) *error_code = 0;

#if defined(_WIN32)
    (void)params;   // MMCSS si periodu ridi samo

    if (!SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_TIME_CRITICAL)) {
        if (error_code) *error_code = static_cast<int>(GetLastError());
        return RtAudioStatus::Failed;
    }
    DWORD task_index = 0;
    const HANDLE handle = AvSetMmThreadCharacteristicsW(L"Pro Audio", &task_index);
    if (handle == nullptr) {
        // Priorita vlakna prosla, MMCSS ne - castecny uspech.
        if (error_code) *error_code = static_cast<int>(GetLastError());
        return RtAudioStatus::Partial;
    }
    t_mmcss_handle = handle;
    return RtAudioStatus::Full;

#elif defined(__APPLE__)
    if (params.sample_rate <= 0 || params.block_size <= 0) {
        if (error_code) *error_code = -1;
        return RtAudioStatus::Failed;
    }
    // THREAD_TIME_CONSTRAINT_POLICY: "potrebuji X casu kazdych Y, nejpozdeji do Z".
    // Jednotkou je tik hodin Mach; prevod z nanosekund pres mach_timebase_info.
    mach_timebase_info_data_t timebase;
    if (mach_timebase_info(&timebase) != KERN_SUCCESS || timebase.numer == 0) {
        if (error_code) *error_code = -1;
        return RtAudioStatus::Failed;
    }
    const double period_ns = static_cast<double>(params.block_size) * 1.0e9 / static_cast<double>(params.sample_rate);
    const uint64_t period_ticks =
        static_cast<uint64_t>(period_ns * static_cast<double>(timebase.denom) / static_cast<double>(timebase.numer));

    thread_time_constraint_policy_data_t policy;
    policy.period      = static_cast<uint32_t>(period_ticks);
    policy.computation = static_cast<uint32_t>(period_ticks / 2);   // slibena prace: pul bloku
    policy.constraint  = static_cast<uint32_t>(period_ticks);       // nejpozdeji do konce bloku
    policy.preemptible = 0;

    // pthread_mach_thread_np nevytvari novy odkaz na port (na rozdil od mach_thread_self).
    const kern_return_t result = thread_policy_set(pthread_mach_thread_np(pthread_self()),
                                                   THREAD_TIME_CONSTRAINT_POLICY,
                                                   reinterpret_cast<thread_policy_t>(&policy),
                                                   THREAD_TIME_CONSTRAINT_POLICY_COUNT);
    if (result != KERN_SUCCESS) {
        if (error_code) *error_code = static_cast<int>(result);
        return RtAudioStatus::Failed;
    }
    return RtAudioStatus::Full;

#else
    // Neznama platforma: nic se nenastavuje, zvuk bezi s beznou prioritou.
    (void)params;
    if (error_code) *error_code = -1;
    return RtAudioStatus::Failed;
#endif
}

void disableRealtimeAudio() noexcept {
#if defined(_WIN32)
    if (t_mmcss_handle) {
        AvRevertMmThreadCharacteristics(t_mmcss_handle);
        t_mmcss_handle = nullptr;
    }
#endif
}

}  // namespace ithaca::util
