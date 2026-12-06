// @component midi_port
// @purpose   Rozbor syrove MIDI zpravy na midi::Event a kanalova maska.
// @depends   -
// @thread    any
//
// JEDNO misto, kde se vyklada MIDI: Note On s velocity 0 = Note Off, CC64 = Sustain,
// CC120 / CC123 = AllNotesOff. Zpravy, ktere nastroje nepouzivaji (SysEx, program change,
// casovani), se odmitnou.
#pragma once

#include <ithaca/midi/midi_event.h>

#include <cstddef>
#include <cstdint>

namespace ithaca::midi {

// Kanalova maska se vsemi kanaly (OMNI).
inline constexpr uint16_t kChannelMaskOmni = 0xFFFF;

// Prevede syrovou zpravu (stavovy bajt + data) na udalost.
// Vlakno: libovolne, RT-SAFE (bez alokace, zamku a vyjimek).
// Chyba: vraci false pro neznamou nebo kratkou zpravu; `out` pak neni platne.
inline bool parse(const uint8_t* bytes, size_t count, Event& out) noexcept {
    if (bytes == nullptr || count < 2) return false;
    const uint8_t status = bytes[0];
    const uint8_t d1 = static_cast<uint8_t>(bytes[1] & 0x7F);
    const uint8_t d2 = (count > 2) ? static_cast<uint8_t>(bytes[2] & 0x7F) : static_cast<uint8_t>(0);
    out = Event{};
    out.channel = static_cast<uint8_t>(status & 0x0F);
    switch (status & 0xF0) {
        case 0x90:
            out.type = d2 > 0 ? Event::NoteOn : Event::NoteOff;
            out.data1 = d1;
            out.data2 = d2;
            return true;
        case 0x80:
            out.type = Event::NoteOff;
            out.data1 = d1;
            return true;
        case 0xB0:
            if (d1 == 64) {
                out.type = Event::Sustain;
                out.data1 = d2;
                return true;
            }
            if (d1 == 120 || d1 == 123) {
                out.type = Event::AllNotesOff;
                return true;
            }
            out.type = Event::ControlChange;
            out.data1 = d1;
            out.data2 = d2;
            return true;
        case 0xD0: // tlak kanalu: jediny datovy bajt
            out.type = Event::ChannelPressure;
            out.data1 = d1;
            return true;
        case 0xA0:
            out.type = Event::PolyPressure;
            out.data1 = d1;
            out.data2 = d2;
            return true;
        case 0xE0:
            out.type = Event::PitchBend;
            out.data1 = d1;
            out.data2 = d2;
            return true;
        default:
            return false;
    }
}

// Rekne, zda maska propusti kanal: bit n = kanal n (0xFFFF = OMNI).
// Vlakno: libovolne, RT-SAFE. Chyba: zadna (kanal se orizne na 0..15).
inline bool maskAccepts(uint16_t mask, uint8_t channel) noexcept {
    return ((mask >> (channel & 0x0F)) & 1u) != 0u;
}

// Maska pro jediny kanal 0..15; -1 nebo hodnota mimo rozsah = OMNI (vsechny kanaly).
// Vlakno: libovolne, RT-SAFE. Chyba: zadna.
inline uint16_t channelMask(int channel) noexcept {
    if (channel < 0 || channel > 15) return kChannelMaskOmni;
    return static_cast<uint16_t>(1u << channel);
}

// Slozi 14bitovou hodnotu pitch bendu 0..16383 (stred 8192) z udalosti PitchBend.
// Vlakno: libovolne, RT-SAFE. Chyba: zadna (typ udalosti se nekontroluje).
inline int pitchBendValue(const Event& event) noexcept {
    return (static_cast<int>(event.data2) << 7) | static_cast<int>(event.data1);
}

} // namespace ithaca::midi
