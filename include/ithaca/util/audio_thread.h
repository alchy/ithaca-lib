// @component util
// @purpose   Jednorazove nastaveni audio vlakna: vypnuti denormalu a volitelne RT priorita.
// @depends   -
// @thread    audio
//
// Vola se na zacatku kazdeho zpracovani bloku; po prvnim volani na danem vlakne jsou to jen
// dve cteni vlaknove lokalnich priznaku. Funkce sama NELOGUJE (util nesmi zaviset na loggeru);
// vraci, co se stalo, a volajici to zaloguje. Hotovou variantu s puvodnimi hlaskami do logu
// nabizi log/audio_thread_log.h (setupAudioThreadOnceLogged).
#pragma once

#include <ithaca/util/rt_priority.h>

namespace ithaca::util {

struct AudioThreadSetup {
    bool          first_call   = false;   // true jen pri prvnim volani na tomto vlakne
    bool          rt_attempted = false;   // true, kdyz se PRAVE TED zkusila nastavit RT priorita
    RtAudioStatus rt_status    = RtAudioStatus::Failed;   // plati jen kdyz rt_attempted
    int           rt_error     = 0;       // kod systemu pri Partial / Failed
};

// Na volajicim vlakne jednou zapne flush denormalu a - kdyz want_rt_priority - jednou zkusi
// nastavit RT prioritu. Vlakno: audio; RT-SAFE (bez alokace a zamku). Chybu nehlasi vyjimkou:
// stav RT priority je ve vracene strukture.
AudioThreadSetup setupAudioThreadOnce(int sample_rate, int block_size, bool want_rt_priority) noexcept;

}  // namespace ithaca::util
