// @component log
// @purpose   Nastaveni audio vlakna (denormaly, RT priorita) s hlasenim vysledku do RT logu.
// @depends   -
// @thread    audio
//
// util/audio_thread.h samo nelogguje (vrstva util nesmi zaviset na loggeru). Tato funkce k nemu
// pridava puvodni chovani z ithaca-legacy: vysledek nastaveni RT priority se jednou zaloguje
// pres RT cestu loggeru, pri neuspechu i s radou, co zkontrolovat.
#pragma once

#include <ithaca/log/log.h>

namespace ithaca::log {

// Zavola util::setupAudioThreadOnce a pri prvnim pokusu o RT prioritu zaloguje vysledek
// (kanal "audio"). Volat na zacatku kazdeho zpracovani bloku; po prvnim volani na vlakne jsou
// to jen dve cteni priznaku. Vlakno: audio; RT-SAFE (jen logRT). Chybu nehlasi - selhani RT
// priority je jen varovani v logu, zvuk bezi dal.
void setupAudioThreadOnceLogged(int sample_rate, int block_size, bool want_rt_priority,
                                Logger& logger = Logger::instance()) noexcept;

}  // namespace ithaca::log
