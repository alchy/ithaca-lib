// @component midi_port-tests
// @purpose   Testy rozboru MIDI zprav, kanalove masky, prevodu a jmen portu (bez ovladace).
// @depends   midi_port
#include <doctest.h>

#include <ithaca/midi/midi_event.h>
#include <ithaca/midi/midi_parse.h>
#include <ithaca/midi/port_names.h>

#include <cstdint>
#include <string>
#include <vector>

using namespace ithaca::midi;

// -- Maska kanalu -----------------------------------------------------------------------------
// OMNI neni zvlastni rezim, je to maska se vsemi bity. Diky tomu jde nastavit i libovolna
// podmnozina kanalu.

TEST_CASE("channelMask: jeden kanal -> maska (-1 a mimo rozsah = OMNI)") {
    CHECK(channelMask(-1) == 0xFFFF);
    CHECK(channelMask(0) == 0x0001);
    CHECK(channelMask(4) == (1u << 4));
    CHECK(channelMask(15) == 0x8000);
    CHECK(channelMask(16) == 0xFFFF); // mimo rozsah -> OMNI, ne nahodny bit
    CHECK(channelMask(99) == 0xFFFF);
    CHECK(kChannelMaskOmni == 0xFFFF);
}

TEST_CASE("maskAccepts: OMNI prijima vsechny kanaly") {
    CHECK(maskAccepts(channelMask(-1), static_cast<uint8_t>(0x90 & 0x0F))); // kanal 1, note-on
    CHECK(maskAccepts(channelMask(-1), static_cast<uint8_t>(0x9F & 0x0F))); // kanal 16, note-on
    CHECK(maskAccepts(channelMask(-1), static_cast<uint8_t>(0xB3 & 0x0F))); // kanal 4, CC
    for (int channel = 0; channel < 16; ++channel) CHECK(maskAccepts(0xFFFF, static_cast<uint8_t>(channel)));
}

TEST_CASE("maskAccepts: konkretni kanal prijima jen svuj") {
    // Kanal je uvnitr od nuly: 0 = MIDI kanal 1.
    CHECK(maskAccepts(channelMask(0), static_cast<uint8_t>(0x90 & 0x0F)));
    CHECK_FALSE(maskAccepts(channelMask(0), static_cast<uint8_t>(0x91 & 0x0F)));
    CHECK(maskAccepts(channelMask(3), static_cast<uint8_t>(0xB3 & 0x0F)));
    CHECK_FALSE(maskAccepts(channelMask(3), static_cast<uint8_t>(0xB4 & 0x0F)));
}

TEST_CASE("maskAccepts: prazdna maska nepropusti nic") {
    for (int channel = 0; channel < 16; ++channel) CHECK_FALSE(maskAccepts(0x0000, static_cast<uint8_t>(channel)));
}

TEST_CASE("maskAccepts: podmnozina kanalu") {
    const uint16_t mask = (1u << 0) | (1u << 2); // kanaly 1 a 3
    CHECK(maskAccepts(mask, 0));
    CHECK_FALSE(maskAccepts(mask, 1));
    CHECK(maskAccepts(mask, 2));
    CHECK_FALSE(maskAccepts(mask, 15));
}

TEST_CASE("maskAccepts: kanal se orizne na 0..15") {
    CHECK(maskAccepts(0x0001, 16)); // 16 & 0x0F = 0
    CHECK_FALSE(maskAccepts(0x0001, 17));
}

// -- Rozbor zprav -----------------------------------------------------------------------------

TEST_CASE("parse: Note On s velocity 0 = Note Off, CC64, CC123, ostatni") {
    Event event;
    const uint8_t on[] = {0x93, 60, 100};
    REQUIRE(parse(on, 3, event));
    CHECK(event.type == Event::NoteOn);
    CHECK(event.data1 == 60);
    CHECK(event.data2 == 100);
    CHECK(event.channel == 3);
    CHECK(event.frame == 0u);
    CHECK(event.t_us == 0u);

    const uint8_t on_zero[] = {0x90, 60, 0};
    REQUIRE(parse(on_zero, 3, event));
    CHECK(event.type == Event::NoteOff);

    const uint8_t off[] = {0x81, 61, 64};
    REQUIRE(parse(off, 3, event));
    CHECK(event.type == Event::NoteOff);
    CHECK(event.data1 == 61);
    CHECK(event.channel == 1);

    const uint8_t sustain[] = {0xB0, 64, 90};
    REQUIRE(parse(sustain, 3, event));
    CHECK(event.type == Event::Sustain);
    CHECK(event.data1 == 90);

    const uint8_t panic[] = {0xB0, 123, 0};
    REQUIRE(parse(panic, 3, event));
    CHECK(event.type == Event::AllNotesOff);

    const uint8_t sound_off[] = {0xB5, 120, 0};
    REQUIRE(parse(sound_off, 3, event));
    CHECK(event.type == Event::AllNotesOff);
    CHECK(event.channel == 5);

    const uint8_t cc[] = {0xB2, 7, 100};
    REQUIRE(parse(cc, 3, event));
    CHECK(event.type == Event::ControlChange);
    CHECK(event.data1 == 7);
    CHECK(event.data2 == 100);

    const uint8_t bend[] = {0xE0, 0, 64};
    REQUIRE(parse(bend, 3, event));
    CHECK(event.type == Event::PitchBend);
    CHECK(pitchBendValue(event) == 8192); // stred

    const uint8_t program[] = {0xC0, 5};
    CHECK_FALSE(parse(program, 2, event)); // program change nastroje nepouzivaji
    CHECK_FALSE(parse(on, 1, event));      // kratka zprava
    CHECK_FALSE(parse(nullptr, 3, event)); // zadna data
    const uint8_t sysex[] = {0xF0, 0x7E, 0xF7};
    CHECK_FALSE(parse(sysex, 3, event));
}

TEST_CASE("parse: tlak kanalu a tlak klavesy jsou udalosti") {
    Event event;
    const uint8_t channel_pressure[2] = {0xD3, 77};
    REQUIRE(parse(channel_pressure, 2, event));
    CHECK(event.type == Event::ChannelPressure);
    CHECK(event.data1 == 77);
    CHECK(event.channel == 3);

    const uint8_t poly_pressure[3] = {0xA0, 60, 99};
    REQUIRE(parse(poly_pressure, 3, event));
    CHECK(event.type == Event::PolyPressure);
    CHECK(event.data1 == 60);
    CHECK(event.data2 == 99);
}

TEST_CASE("parse: datove bajty se orezou na 7 bitu") {
    Event event;
    const uint8_t broken[] = {0x90, 0xFF, 0xFF};
    REQUIRE(parse(broken, 3, event));
    CHECK(event.data1 == 127);
    CHECK(event.data2 == 127);
}

TEST_CASE("pitchBendValue: krajni hodnoty") {
    Event event{Event::PitchBend, 0, 0};
    CHECK(pitchBendValue(event) == 0);
    event.data1 = 127;
    event.data2 = 127;
    CHECK(pitchBendValue(event) == 16383);
}

TEST_CASE("Event: agregatni inicializace v poradi poli (na tom stoji aplikace)") {
    const Event event{Event::ControlChange, 7, 100, 2, 32, 123456u};
    CHECK(event.type == Event::ControlChange);
    CHECK(event.data1 == 7);
    CHECK(event.data2 == 100);
    CHECK(event.channel == 2);
    CHECK(event.frame == 32u);
    CHECK(event.t_us == 123456u);
    // Poradi vyctu je soucasti kontraktu.
    CHECK(static_cast<int>(Event::NoteOn) == 0);
    CHECK(static_cast<int>(Event::PolyPressure) == 7);
}

// -- Jmena portu ------------------------------------------------------------------------------
// Skutecny stav z Windows: loopMIDI ma porty "loopMIDI Port" a "loopMIDI Port 1".

TEST_CASE("uniqueNames: systemova jmena zustanou beze zmeny") {
    const std::vector<std::string> raw = {"Vienna Instruments MIDI", "loopMIDI Port", "loopMIDI Port 1"};
    CHECK(uniqueNames(raw) == raw);
    CHECK(uniqueNames({}).empty());
}

TEST_CASE("uniqueNames: duplicity dostanou #2, #3") {
    const std::vector<std::string> raw = {"USB MIDI", "Other", "USB MIDI", "USB MIDI"};
    const std::vector<std::string> expected = {"USB MIDI", "Other", "USB MIDI #2", "USB MIDI #3"};
    CHECK(uniqueNames(raw) == expected);
}

TEST_CASE("uniqueNames: pripona nekoliduje s existujicim jmenem") {
    const std::vector<std::string> raw = {"X", "X #2", "X"};
    const std::vector<std::string> expected = {"X", "X #2", "X #3"};
    CHECK(uniqueNames(raw) == expected);
}

TEST_CASE("findPort: jen presna shoda") {
    const std::vector<std::string> ports = {"loopMIDI Port 1", "loopMIDI Port"};
    CHECK(findPort(ports, "loopMIDI Port") == 1); // nechyti "... Port 1"
    CHECK(findPort(ports, "loopMIDI Port 1") == 0);
    CHECK(findPort(ports, "loopMIDI") == -1); // zadny podretezec
    CHECK(findPort(ports, "loopMIDI Port 1 2") == -1);
    CHECK(findPort({}, "x") == -1);
}
