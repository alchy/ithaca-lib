// @component audio
// @purpose   Tovarny skutecnych zvukovych adapteru (miniaudio) za porty IAudioBackend a IAudioCapture.
// @depends   audio_port
// @thread    any
//
// Aplikace vlastni adapter (unique_ptr) a dal ho predava jen jako port. Hlavicku miniaudio
// ani C vrstvu (hw_audio.h) pritom nevidi. Cil CMake: ithaca::audio.
//
// Hlaseni adapteru (otevrene zarizeni, duvod selhani) jdou prijemci nastavenemu funkci
// ithaca_audio_set_log_hook() z hw_audio.h; bez prijemce se zahazuji.
#pragma once

#include <ithaca/audio/audio_backend.h>
#include <ithaca/audio/audio_capture.h>

#include <memory>

namespace ithaca::audio {

// Vytvori adapter zvukoveho vystupu (zatim zavreny; zarizeni otevre az start()).
// Vlakno: libovolne, ne zvukove. Chyba: zadna (nikdy nevraci nullptr).
std::unique_ptr<IAudioBackend> makeOutput();

// Vytvori adapter zvukoveho vstupu pro nahravani (zatim zavreny).
// Vlakno: libovolne, ne zvukove. Chyba: zadna (nikdy nevraci nullptr).
std::unique_ptr<IAudioCapture> makeCapture();

} // namespace ithaca::audio
