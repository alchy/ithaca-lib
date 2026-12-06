// @component third_party-tests
// @purpose   Smoke test RtMidi: vytvoreni vstupu a vystupu a vycet portu (bez otevirani).
// @depends   -
#include <doctest.h>

#include <RtMidi.h>

#include <string>

TEST_CASE("rtmidi: vycet vstupnich a vystupnich portu") {
    // RtMidi hlasi chyby vyjimkou RtMidiError; v testu ji prevedeme na selhani se zpravou.
    try {
        RtMidiIn midi_in;
        RtMidiOut midi_out;

        const unsigned int in_count = midi_in.getPortCount();
        const unsigned int out_count = midi_out.getPortCount();
        MESSAGE("MIDI API: ", RtMidi::getApiName(midi_in.getCurrentApi()),
                ", vstupu: ", in_count, ", vystupu: ", out_count);
        if (in_count == 0 && out_count == 0) {
            // Stroj bez MIDI zarizeni: neni to chyba knihovny, test projde.
            MESSAGE("POZNAMKA: zadny MIDI port, vycet je prazdny.");
        }

        for (unsigned int i = 0; i < in_count; ++i) {
            const std::string name = midi_in.getPortName(i);
            CHECK_FALSE(name.empty());
            MESSAGE("  vstup ", i, ": ", name);
        }
        for (unsigned int i = 0; i < out_count; ++i) {
            const std::string name = midi_out.getPortName(i);
            CHECK_FALSE(name.empty());
            MESSAGE("  vystup ", i, ": ", name);
        }

#if defined(__APPLE__)
        CHECK(midi_in.getCurrentApi() == RtMidi::MACOSX_CORE);
#elif defined(_WIN32)
        CHECK(midi_in.getCurrentApi() == RtMidi::WINDOWS_MM);
#endif
    } catch (const RtMidiError& error) {
        FAIL("RtMidiError: ", error.getMessage());
    }
}
