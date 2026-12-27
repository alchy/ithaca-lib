// @component midi-tests
// @purpose   Test adapteru MIDI se skutecnym ovladacem: virtualni port, otevreni jmenem, zprava smyckou tam a zpet.
// @depends   midi, midi_port
//
// Test ma vlastni main(): kdyz ovladac MIDI neumi virtualni porty (Windows) nebo neni
// k dispozici, skonci kodem 77 a CTest ho oznaci jako preskoceny (Skipped), ne jako chybu.
//
// Zpravy se posilaji tridou RtMidiOut primo z testu - knihovna MIDI vystup nema (a nenavrhuje
// se), RtMidi se tu pouziva jen jako protistrana smycky.
#define DOCTEST_CONFIG_IMPLEMENT
#include <doctest.h>

#include <ithaca/midi/midi_backend.h>
#include <ithaca/midi/midi_event.h>
#include <ithaca/midi/midi_factory.h>
#include <ithaca/midi/midi_parse.h>
#include <ithaca/midi/midi_queue.h>
#include <ithaca/midi/port_names.h>

#include <RtMidi.h>

#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <string>
#include <thread>
#include <vector>

#if defined(_WIN32)
#include <process.h>
#define ITHACA_TEST_GETPID _getpid
#else
#include <unistd.h>
#define ITHACA_TEST_GETPID getpid
#endif

using namespace ithaca::midi;

namespace {

const int kSkipExitCode = 77; // shodne se SKIP_RETURN_CODE v tests/midi/CMakeLists.txt
const std::chrono::milliseconds kDeadline(5000);

// Jmeno portu jedinecne pro tento beh (testy mohou bezet soubezne a opakovane).
std::string uniquePortName(const char* role) {
    return std::string("ithaca-lib test ") + role + " " + std::to_string(static_cast<long>(ITHACA_TEST_GETPID()));
}

// Prijemce jako v aplikaci: rozbor a fronta, ze ktere cte jine vlakno (tady vlakno testu).
struct QueueSink final : IMidiSink {
    Queue queue;
    std::atomic<int> raw_messages{0};

    void onMidi(const uint8_t* bytes, size_t count, double) override {
        raw_messages.fetch_add(1);
        Event event;
        if (parse(bytes, count, event)) queue.push(event);
    }
};

// Ceka na udalost ve fronte nejdele kDeadline (zadne pevne uspani).
bool waitForEvent(Queue& queue, Event& out) {
    const auto deadline = std::chrono::steady_clock::now() + kDeadline;
    while (std::chrono::steady_clock::now() < deadline) {
        if (queue.pop(out)) return true;
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    return false;
}

// Najde vystupni port (cil) s presnym jmenem; ceka, nez ho system ohlasi. -1 = nenalezen.
int waitForOutputPort(RtMidiOut& out, const std::string& name) {
    const auto deadline = std::chrono::steady_clock::now() + kDeadline;
    while (std::chrono::steady_clock::now() < deadline) {
        const unsigned int count = out.getPortCount();
        for (unsigned int i = 0; i < count; ++i) {
            if (out.getPortName(i) == name) return static_cast<int>(i);
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    return -1;
}

// Ceka, nez adapter ve vyctu vstupu uvidi port s danym jmenem.
bool waitForInputPort(IMidiBackend& midi, const std::string& name) {
    const auto deadline = std::chrono::steady_clock::now() + kDeadline;
    while (std::chrono::steady_clock::now() < deadline) {
        if (findPort(midi.ports(), name) >= 0) return true;
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }
    return false;
}

} // namespace

TEST_CASE("virtualni vstupni port: zprava z jine strany dorazi do fronty") {
    const std::string name = uniquePortName("in");
    QueueSink sink;
    std::unique_ptr<IMidiBackend> midi = makeInput();
    REQUIRE(midi->openVirtual(name, sink));
    CHECK(midi->isOpen());
    CHECK(midi->portName() == name + " (virtual)");

    try {
        RtMidiOut out;
        const int index = waitForOutputPort(out, name);
        REQUIRE_MESSAGE(index >= 0, "virtualni port '", name, "' se neobjevil mezi cili");
        out.openPort(static_cast<unsigned int>(index));

        const std::vector<unsigned char> note_on = {0x92, 64, 101};
        out.sendMessage(&note_on);
        Event event;
        REQUIRE_MESSAGE(waitForEvent(sink.queue, event), "zprava nedorazila do ", kDeadline.count(), " ms");
        CHECK(event.type == Event::NoteOn);
        CHECK(event.data1 == 64);
        CHECK(event.data2 == 101);
        CHECK(event.channel == 2);

        // Poradi vice zprav se zachova.
        for (unsigned char note = 40; note < 50; ++note) {
            const std::vector<unsigned char> message = {0x80, note, 0};
            out.sendMessage(&message);
        }
        for (unsigned char note = 40; note < 50; ++note) {
            REQUIRE(waitForEvent(sink.queue, event));
            CHECK(event.type == Event::NoteOff);
            CHECK(event.data1 == note);
        }
        out.closePort();
    } catch (const RtMidiError& error) {
        FAIL("RtMidiError: ", error.getMessage());
    }

    midi->close();
    CHECK_FALSE(midi->isOpen());
    CHECK(midi->portName().empty());
}

TEST_CASE("otevreni vstupu PRESNYM jmenem: smycka pres virtualni zdroj, po close() uz nic nechodi") {
    const std::string name = uniquePortName("out");
    try {
        // Virtualni VYSTUP testu je pro system zdroj = pro adapter obycejny vstupni port.
        RtMidiOut out;
        out.openVirtualPort(name);

        QueueSink sink;
        std::unique_ptr<IMidiBackend> midi = makeInput();
        REQUIRE_MESSAGE(waitForInputPort(*midi, name), "zdroj '", name, "' se neobjevil ve vyctu vstupu");

        // Podretezec ani prodlouzene jmeno port neotevre.
        CHECK_FALSE(midi->open(name.substr(0, name.size() - 1), sink));
        CHECK_FALSE(midi->open(name + " 1", sink));
        CHECK_FALSE(midi->isOpen());

        REQUIRE(midi->open(name, sink));
        CHECK(midi->isOpen());
        CHECK(midi->portName() == name);

        const std::vector<unsigned char> sustain = {0xB0, 64, 127};
        Event event;
        // Spojeni zdroje s nasim vstupem muze chvili trvat: posilej, dokud prvni zprava nedorazi.
        bool received = false;
        const auto deadline = std::chrono::steady_clock::now() + kDeadline;
        while (!received && std::chrono::steady_clock::now() < deadline) {
            out.sendMessage(&sustain);
            for (int i = 0; i < 25 && !received; ++i) {
                received = sink.queue.pop(event);
                if (!received) std::this_thread::sleep_for(std::chrono::milliseconds(2));
            }
        }
        REQUIRE_MESSAGE(received, "zprava nedorazila do ", kDeadline.count(), " ms");
        CHECK(event.type == Event::Sustain);
        CHECK(event.data1 == 127);

        // Otevreni tehoz portu znovu (prepnuti) funguje a puvodni spojeni zavre.
        REQUIRE(midi->open(name, sink));
        CHECK(midi->portName() == name);

        // Po close() uz adapter prijemce nevola.
        midi->close();
        CHECK_FALSE(midi->isOpen());
        const int before = sink.raw_messages.load();
        for (int i = 0; i < 5; ++i) out.sendMessage(&sustain);
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
        CHECK(sink.raw_messages.load() == before);

        out.closePort();
    } catch (const RtMidiError& error) {
        FAIL("RtMidiError: ", error.getMessage());
    }
}

TEST_CASE("hot-plug: vycet a otevreni noveho portu z docasnych worker vlaken") {
    const std::string name = uniquePortName("hotplug");
    QueueSink sink;
    std::unique_ptr<IMidiBackend> midi = makeInput();

    // Vychozi sken na docasnem worker vlakne, ktere hned skonci (uz samotna sonda v main()
    // bezela na docasnem worker vlakne, takze CoreMIDI nikdy nesmi zaviset na zaniklem vlakne).
    bool present_before = true;
    std::thread([&] {
        present_before = findPort(midi->ports(), name) >= 0;
    }).join();
    CHECK_FALSE(present_before);

    try {
        RtMidiOut out;
        out.openVirtualPort(name);

        // Hlavni vlakno CFRunLoop nepousti; kazdy pokus bezi na novem docasnem worker vlakne.
        bool appeared = false;
        const auto add_deadline = std::chrono::steady_clock::now() + kDeadline;
        while (!appeared && std::chrono::steady_clock::now() < add_deadline) {
            std::thread([&] {
                appeared = findPort(midi->ports(), name) >= 0;
            }).join();
            if (!appeared) std::this_thread::sleep_for(std::chrono::milliseconds(20));
        }
        REQUIRE_MESSAGE(appeared, "novy zdroj '", name, "' se neobjevil na worker vlakne");

        // Opakovane a soubezne volani vyctu z vice worker vlaken nesmi zmrznout ani spadnout.
        std::atomic<int> seen_count{0};
        std::vector<std::thread> workers;
        for (int w = 0; w < 4; ++w) {
            workers.emplace_back([&] {
                for (int i = 0; i < 5; ++i) {
                    if (findPort(midi->ports(), name) >= 0) seen_count.fetch_add(1);
                }
            });
        }
        for (std::thread& t : workers) t.join();
        CHECK(seen_count.load() == 20);

        // Otevreni nove pripojeneho portu z worker vlakna a prijem zpravy.
        bool opened = false;
        std::thread([&] {
            opened = midi->open(name, sink);
        }).join();
        REQUIRE(opened);

        const std::vector<unsigned char> note_on = {0x90, 60, 96};
        Event event;
        bool received = false;
        const auto rx_deadline = std::chrono::steady_clock::now() + kDeadline;
        while (!received && std::chrono::steady_clock::now() < rx_deadline) {
            out.sendMessage(&note_on);
            for (int i = 0; i < 25 && !received; ++i) {
                received = sink.queue.pop(event);
                if (!received) std::this_thread::sleep_for(std::chrono::milliseconds(2));
            }
        }
        REQUIRE_MESSAGE(received, "zprava z nove pripojeneho zdroje nedorazila");
        CHECK(event.type == Event::NoteOn);
        CHECK(event.data1 == 60);

        std::thread([&] { midi->close(); }).join();
        out.closePort();

        // Po odpojeni musi port z vyctu na worker vlakne zase zmizet.
        bool disappeared = false;
        const auto remove_deadline = std::chrono::steady_clock::now() + kDeadline;
        while (!disappeared && std::chrono::steady_clock::now() < remove_deadline) {
            std::thread([&] {
                disappeared = findPort(midi->ports(), name) < 0;
            }).join();
            if (!disappeared) std::this_thread::sleep_for(std::chrono::milliseconds(20));
        }
        CHECK_MESSAGE(disappeared, "odpojeny zdroj '", name, "' zustal ve vyctu portu");
    } catch (const RtMidiError& error) {
        FAIL("RtMidiError: ", error.getMessage());
    }
}

int main(int argc, char** argv) {
#if defined(_WIN32)
    std::printf("PRESKOCENO: ovladac WinMM neumi virtualni MIDI porty, smycku nelze sestavit.\n");
    (void)argc;
    (void)argv;
    return kSkipExitCode;
#else
    // Zkouska: jde vubec vytvorit virtualni port? (Stroj bez ovladace MIDI, CI.)
    // Bezi na docasnem worker vlakne, aby uz uplne prvni volani MIDI v procesu proverilo,
    // ze zanik volajiciho vlakna nerozbije dalsi hot-plug oznameni CoreMIDI.
    {
        bool probe_ok = false;
        std::thread([&] {
            struct NullSink final : IMidiSink {
                void onMidi(const uint8_t*, size_t, double) override {}
            } sink;
            std::unique_ptr<IMidiBackend> probe = makeInput();
            if (probe->openVirtual(uniquePortName("probe"), sink)) {
                probe->close();
                probe_ok = true;
            }
        }).join();
        if (!probe_ok) {
            std::printf("PRESKOCENO: ovladac MIDI neni k dispozici nebo neumi virtualni porty.\n");
            return kSkipExitCode;
        }
    }
    doctest::Context context(argc, argv);
    return context.run();
#endif
}
