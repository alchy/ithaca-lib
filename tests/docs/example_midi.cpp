// @component midi_port-tests
// @purpose   Priklad ze stranky docs/api/midi.md (cast mezi znackami), prelozeny a spusteny jako test.
// @depends   midi_port
#include <doctest.h>

// [example-begin]
#include <ithaca/midi/fake_midi.h>     // v aplikaci: <ithaca/midi/midi_factory.h> a midi::makeInput()
#include <ithaca/midi/midi_backend.h>
#include <ithaca/midi/midi_parse.h>
#include <ithaca/midi/midi_queue.h>

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <string>

namespace example {

using namespace ithaca;

// Prijemce zprav z MIDI portu. Bezi na vlakne adapteru: rozebere zpravu, pouzije masku
// kanalu a vlozi udalost do fronty. Zadna alokace, zamek ani vyjimka.
class MidiInput final : public midi::IMidiSink {
public:
    void setChannelMask(uint16_t mask) { mask_.store(mask); }

    void onMidi(const uint8_t* bytes, size_t count, double /*delta_s*/) override {
        midi::Event event;
        if (!midi::parse(bytes, count, event)) return;         // SysEx apod. se zahodi
        if (!midi::maskAccepts(mask_.load(), event.channel)) return;
        queue_.push(event);                                    // plna fronta = udalost se zahodi
    }

    // Vola ZVUKOVE vlakno na zacatku bloku: vybere cekajici udalosti.
    int drain(midi::Event* out, int capacity) noexcept {
        int count = 0;
        while (count < capacity && queue_.pop(out[count])) ++count;
        return count;
    }

private:
    midi::Queue queue_;
    std::atomic<uint16_t> mask_{midi::kChannelMaskOmni};
};

// Otevre port PRESNYM jmenem (jmeno si aplikace uklada do nastaveni, ne index).
inline bool connect(midi::IMidiBackend& backend, const std::string& saved_name, MidiInput& input) {
    // ports() je draha operace: volat pri startu nebo na tlacitko RESCAN, ne kazdy snimek.
    for (const std::string& name : backend.ports()) {
        if (name == saved_name) return backend.open(name, input);
    }
    return false;
}

} // namespace example
// [example-end]

TEST_CASE("priklad docs/api/midi.md: port -> rozbor -> maska -> fronta -> zvukove vlakno") {
    ithaca::midi::FakeMidiBackend backend;
    backend.setPorts({"Keys", "Pads"});
    example::MidiInput input;

    CHECK_FALSE(example::connect(backend, "Key", input)); // zadny podretezec
    REQUIRE(example::connect(backend, "Keys", input));
    CHECK(backend.portName() == "Keys");

    input.setChannelMask(ithaca::midi::channelMask(0)); // jen kanal 1
    backend.sendMessage(0x90, 60, 100);                 // kanal 1: projde
    backend.sendMessage(0x91, 61, 100);                 // kanal 2: maska zahodi
    backend.sendMessage(0x80, 60, 0);                   // kanal 1: projde

    ithaca::midi::Event events[8];
    REQUIRE(input.drain(events, 8) == 2);
    CHECK(events[0].type == ithaca::midi::Event::NoteOn);
    CHECK(events[0].data1 == 60);
    CHECK(events[1].type == ithaca::midi::Event::NoteOff);
    CHECK(input.drain(events, 8) == 0);
}
