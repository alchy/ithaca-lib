// @component util
// @purpose   Real-time priorita audio vlakna na macOS a Windows.
// @depends   -
// @thread    audio
//
//   macOS:   thread_policy_set(THREAD_TIME_CONSTRAINT_POLICY) podle delky bloku
//   Windows: SetThreadPriority(TIME_CRITICAL) + uloha MMCSS "Pro Audio"
//   jinde:   nic, vraci Failed (zvuk bezi dal s beznou prioritou)
//
// Selhani neni fatalni: funkce vrati stav a volajici ho zaloguje (viz log/audio_thread_log.h).
#pragma once

namespace ithaca::util {

enum class RtAudioStatus {
    Full    = 0,   // priorita nastavena
    Partial = 1,   // jen cast (Windows: TIME_CRITICAL ano, MMCSS ne)
    Failed  = 2,   // nenastaveno, vlakno bezi s beznou prioritou
};

struct RtAudioParams {
    int sample_rate = 48000;   // vzorkovaci frekvence v Hz
    int block_size  = 256;     // delka bloku ve vzorcich
};

// Nastavi real-time prioritu VOLAJICIMU vlaknu. Volat jednou z audio vlakna (napr. pres
// setupAudioThreadOnce). Vlakno: audio; bez alokace a zamku, jedno systemove volani.
// Chyba: vraci Partial / Failed a do *error_code (smi byt nullptr) ulozi kod systemu
// (kern_return_t / GetLastError); pri Full je tam 0.
RtAudioStatus enableRealtimeAudio(const RtAudioParams& params, int* error_code) noexcept;

// Zrusi real-time prioritu volajiciho vlakna (Windows: vrati ulohu MMCSS; macOS: nic nedela).
// Vlakno: to same, ktere volalo enableRealtimeAudio, pred jeho koncem. Chybu nehlasi.
void disableRealtimeAudio() noexcept;

}  // namespace ithaca::util
