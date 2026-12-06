// @component midi_port-tests
// @purpose   Testy portu IMidiBackend pres falesny adapter a cesty zpravy az do fronty pro zvukove vlakno.
// @depends   midi_port
#include <doctest.h>

#include <ithaca/midi/fake_midi.h>
#include <ithaca/midi/midi_backend.h>
#include <ithaca/midi/midi_event.h>
#include <ithaca/midi/midi_parse.h>
#include <ithaca/midi/midi_queue.h>

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <string>
#include <thread>
#include <vector>

using namespace ithaca::midi;

namespace {

// Prijemce, jaky pise aplikace: rozbor -> maska kanalu -> fronta. Bez alokace a zamku.
struct QueueSink final : IMidiSink {
    Queue queue;
    std::atomic<uint16_t> mask{kChannelMaskOmni};
    std::atomic<uint32_t> dropped{0};

    void onMidi(const uint8_t* bytes, size_t count, double) override {
        Event event;
        if (!parse(bytes, count, event)) return;
        if (!maskAccepts(mask.load(std::memory_order_relaxed), event.channel)) return;
        if (!queue.push(event)) dropped.fetch_add(1, std::memory_order_relaxed);
    }
};

} // namespace

TEST_CASE("FakeMidiBackend: vycet portu se zjednoznacnenim") {
    FakeMidiBackend backend;
    CHECK(backend.ports().empty());
    backend.setPorts({"USB MIDI", "Other", "USB MIDI"});
    const std::vector<std::string> expected = {"USB MIDI", "Other", "USB MIDI #2"};
    CHECK(backend.ports() == expected);
    CHECK(backend.portsCallCount() == 2);
}

TEST_CASE("FakeMidiBackend: otevreni jen presnym jmenem, zavreni, stav") {
    FakeMidiBackend backend;
    QueueSink sink;
    backend.setPorts({"loopMIDI Port 1", "loopMIDI Port"});

    CHECK_FALSE(backend.isOpen());
    CHECK(backend.portName().empty());
    backend.close(); // zavreni zavreneho portu je bezpecne

    CHECK_FALSE(backend.open("loopMIDI", sink)); // podretezec nestaci
    CHECK_FALSE(backend.isOpen());
    CHECK_FALSE(backend.open("neexistuje", sink));
    CHECK_FALSE(backend.sendMessage(0x90, 60, 100)); // zavreny port nic nedoruci

    REQUIRE(backend.open("loopMIDI Port", sink));
    CHECK(backend.isOpen());
    CHECK(backend.portName() == "loopMIDI Port");

    // Otevreni jineho portu puvodni zavre; neuspesne otevreni necha port zavreny.
    REQUIRE(backend.open("loopMIDI Port 1", sink));
    CHECK(backend.portName() == "loopMIDI Port 1");
    CHECK_FALSE(backend.open("neexistuje", sink));
    CHECK_FALSE(backend.isOpen());
    CHECK(backend.portName().empty());
}

TEST_CASE("FakeMidiBackend: virtualni port") {
    FakeMidiBackend backend;
    QueueSink sink;
    REQUIRE(backend.openVirtual("Ithaca", sink));
    CHECK(backend.isOpen());
    CHECK(backend.portName() == "Ithaca (virtual)");
    backend.close();

    backend.setVirtualSupported(false); // jako Windows
    CHECK_FALSE(backend.openVirtual("Ithaca", sink));
    CHECK_FALSE(backend.isOpen());
}

TEST_CASE("cesta zpravy: adapter -> rozbor -> maska -> fronta -> ctenar") {
    FakeMidiBackend backend;
    QueueSink sink;
    backend.setPorts({"Keys"});
    REQUIRE(backend.open("Keys", sink));

    REQUIRE(backend.sendMessage(0x90, 60, 100)); // kanal 1 note-on
    REQUIRE(backend.sendMessage(0x91, 62, 90));  // kanal 2 note-on
    const uint8_t program_change[2] = {0xC0, 5};
    REQUIRE(backend.send(program_change, 2));    // nastroje nepouzivaji -> zahodi rozbor
    REQUIRE(backend.sendMessage(0x80, 60, 0));   // kanal 1 note-off
    CHECK(backend.sentCount() == 4);

    Event event;
    REQUIRE(sink.queue.pop(event));
    CHECK(event.type == Event::NoteOn);
    CHECK(event.data1 == 60);
    REQUIRE(sink.queue.pop(event));
    CHECK(event.channel == 1);
    REQUIRE(sink.queue.pop(event));
    CHECK(event.type == Event::NoteOff);
    CHECK_FALSE(sink.queue.pop(event));

    // Maska jen pro kanal 2: zpravy kanalu 1 se do fronty nedostanou.
    sink.mask.store(channelMask(1));
    REQUIRE(backend.sendMessage(0x90, 60, 100));
    REQUIRE(backend.sendMessage(0x91, 64, 80));
    REQUIRE(sink.queue.pop(event));
    CHECK(event.channel == 1);
    CHECK(event.data1 == 64);
    CHECK_FALSE(sink.queue.pop(event));
    CHECK(sink.dropped.load() == 0u);
}

TEST_CASE("cesta zpravy: plna fronta zpravy zahazuje a adapter neblokuje") {
    FakeMidiBackend backend;
    QueueSink sink;
    REQUIRE(backend.openVirtual("Flood", sink));
    for (int i = 0; i < Queue::kSize + 100; ++i) REQUIRE(backend.sendMessage(0x90, 60, 100));
    CHECK(sink.dropped.load() == 100u);
    int popped = 0;
    Event event;
    while (sink.queue.pop(event)) ++popped;
    CHECK(popped == Queue::kSize);
}

TEST_CASE("cesta zpravy: vlakno adapteru a vlakno GUI pisi, jedno vlakno cte (misto zvukoveho)") {
    FakeMidiBackend backend;
    QueueSink sink;
    backend.setPorts({"Keys"});
    REQUIRE(backend.open("Keys", sink));
    constexpr int kPerSource = 5000;
    // Kazdy zdroj smi mit ve fronte nejvys kBacklog neprectenych udalosti (2 * 256 < 1024),
    // takze se fronta nikdy nezaplni a test nezavisi na planovani vlaken.
    constexpr int kBacklog = 256;
    std::atomic<int> read_from_adapter{0};
    std::atomic<int> read_from_gui{0};

    // Zdroj 1: "vlakno adapteru" posila syrove zpravy pres port (kanal 1).
    std::thread adapter_thread([&backend, &read_from_adapter] {
        for (int i = 0; i < kPerSource; ++i) {
            while (i - read_from_adapter.load() >= kBacklog) std::this_thread::yield();
            backend.sendMessage(0x90, static_cast<uint8_t>(i & 127), 100);
        }
    });
    // Zdroj 2: "vlakno GUI" vklada udalosti rovnou do fronty (klavesnice pocitace, kanal 2).
    std::thread gui_thread([&sink, &read_from_gui] {
        for (int i = 0; i < kPerSource; ++i) {
            while (i - read_from_gui.load() >= kBacklog) std::this_thread::yield();
            const Event event{Event::NoteOff, static_cast<uint8_t>(i & 127), 0, 1};
            sink.queue.push(event);
        }
    });

    // Ctenar: v aplikaci zvukove vlakno na zacatku kazdeho bloku.
    int from_adapter = 0;
    int from_gui = 0;
    bool order_ok = true;
    while (from_adapter + from_gui < 2 * kPerSource) {
        Event event;
        if (!sink.queue.pop(event)) {
            std::this_thread::yield();
            continue;
        }
        if (event.channel == 0) {
            order_ok = order_ok && event.type == Event::NoteOn && event.data1 == (from_adapter & 127);
            read_from_adapter.store(++from_adapter);
        } else {
            order_ok = order_ok && event.type == Event::NoteOff && event.data1 == (from_gui & 127);
            read_from_gui.store(++from_gui);
        }
    }
    adapter_thread.join();
    gui_thread.join();
    backend.close();

    CHECK(sink.dropped.load() == 0u);
    CHECK(from_adapter == kPerSource);
    CHECK(from_gui == kPerSource);
    CHECK(order_ok);
}
