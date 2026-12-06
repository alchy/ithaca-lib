// @component midi
// @purpose   Tovarna skutecneho adapteru MIDI vstupu (RtMidi) za portem IMidiBackend.
// @depends   midi_port
// @thread    any
//
// Aplikace vlastni adapter (unique_ptr) a dal ho predava jen jako port. Hlavicku RtMidi ani
// C vrstvu (hw_midi.h) pritom nevidi. Cil CMake: ithaca::midi.
//
// Hlaseni adapteru (otevreny port, duvod selhani) jdou prijemci nastavenemu funkci
// ithaca_midi_set_log_hook() z hw_midi.h; bez prijemce se zahazuji.
#pragma once

#include <ithaca/midi/midi_backend.h>

#include <memory>

namespace ithaca::midi {

// Vytvori adapter MIDI vstupu (zatim bez otevreneho portu).
// Vlakno: libovolne, ne zvukove. Chyba: zadna (nikdy nevraci nullptr).
std::unique_ptr<IMidiBackend> makeInput();

} // namespace ithaca::midi
