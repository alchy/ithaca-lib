// @component midi_port
// @purpose   Udalost MIDI pro hraci enginy: jedina mena mezi zdroji MIDI a prijemci.
// @depends   -
// @thread    any
//
// Zdroje udalosti: MIDI port (adapter), klavesy GUI, soubor, test. Rozbor syrovych bajtu
// na udalost dela midi_parse.h. Struktura je prosta data (zadna alokace), takze ji lze
// kopirovat i na zvukovem vlakne.
//
// POZOR: vnoreny vycet Type i poradi poli {type, data1, data2, channel, frame, t_us} se
// NEMENI - aplikace na nich maji agregatni inicializaci (napr. Event{Event::NoteOn, 60, 100}).
#pragma once

#include <cstdint>

namespace ithaca::midi {

struct Event {
    enum Type : uint8_t {
        NoteOn,          // data1 = nota, data2 = velocity 1..127
        NoteOff,         // data1 = nota
        Sustain,         // data1 = CC64 0..127 (spojite, half-pedal)
        AllNotesOff,
        ControlChange,   // data1 = cislo CC, data2 = hodnota (krome CC64 / 120 / 123)
        PitchBend,       // data1 = LSB, data2 = MSB (14 bitu, stred 8192)
        ChannelPressure, // data1 = tlak 0..127 (aftertouch kanalu)
        PolyPressure,    // data1 = nota, data2 = tlak 0..127 (aftertouch klavesy)
    };
    Type     type    = NoteOn;
    uint8_t  data1   = 0;
    uint8_t  data2   = 0;
    uint8_t  channel = 0;    // 0..15
    uint32_t frame   = 0;    // posun v bloku [framy]; 0 = zacatek bloku
    uint64_t t_us    = 0;    // cas prichodu (monotonni mikrosekundy; plni vrstva behu aplikace)
};

} // namespace ithaca::midi
