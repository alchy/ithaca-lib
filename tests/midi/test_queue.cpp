// @component midi_port-tests
// @purpose   Testy fronty midi::Queue: poradi, preteceni, obeh pole, dva zapisovatele a jeden ctenar.
// @depends   midi_port
#include <doctest.h>

#include <ithaca/midi/midi_event.h>
#include <ithaca/midi/midi_queue.h>

#include <atomic>
#include <cstdint>
#include <thread>
#include <vector>

using ithaca::midi::Event;
using ithaca::midi::Queue;

TEST_CASE("Queue: push/pop zachova poradi (FIFO)") {
    Queue queue;
    CHECK(queue.push({Event::NoteOn, 60, 100}));
    CHECK(queue.push({Event::NoteOff, 60, 0}));
    Event event;
    REQUIRE(queue.pop(event));
    CHECK(event.type == Event::NoteOn);
    CHECK(event.data1 == 60);
    CHECK(event.data2 == 100);
    REQUIRE(queue.pop(event));
    CHECK(event.type == Event::NoteOff);
    CHECK(event.data1 == 60);
    CHECK_FALSE(queue.pop(event)); // prazdna
}

TEST_CASE("Queue: prazdna fronta vraci false a vystup nemeni") {
    Queue queue;
    Event event{Event::PitchBend, 1, 2, 3, 4, 5};
    CHECK_FALSE(queue.pop(event));
    CHECK(event.type == Event::PitchBend);
    CHECK(event.frame == 4u);
}

TEST_CASE("Queue: plna fronta udalost zahodi, nic se neprepise") {
    Queue queue;
    // Presne kSize udalosti se vejde, dalsi uz ne.
    for (int i = 0; i < Queue::kSize; ++i) {
        Event event{};
        event.frame = static_cast<uint32_t>(i);
        REQUIRE(queue.push(event));
    }
    Event extra{};
    extra.frame = 999999u;
    CHECK_FALSE(queue.push(extra));
    CHECK_FALSE(queue.push(extra));

    // Po uvolneni jednoho mista se vejde prave jedna dalsi.
    Event event;
    REQUIRE(queue.pop(event));
    CHECK(event.frame == 0u);
    CHECK(queue.push(extra));
    CHECK_FALSE(queue.push(extra));

    // Zbytek vyjde v puvodnim poradi, zahozene udalosti v nem nejsou.
    for (int i = 1; i < Queue::kSize; ++i) {
        REQUIRE(queue.pop(event));
        CHECK(event.frame == static_cast<uint32_t>(i));
    }
    REQUIRE(queue.pop(event));
    CHECK(event.frame == 999999u);
    CHECK_FALSE(queue.pop(event));
}

TEST_CASE("Queue: obeh pole - mnohonasobek kapacity po malych davkach") {
    Queue queue;
    uint32_t next_in = 0;
    uint32_t next_out = 0;
    for (int round = 0; round < 500; ++round) {
        for (int i = 0; i < 7; ++i) {
            Event event{};
            event.frame = next_in++;
            REQUIRE(queue.push(event));
        }
        Event event;
        for (int i = 0; i < 7; ++i) {
            REQUIRE(queue.pop(event));
            CHECK(event.frame == next_out++);
        }
        CHECK_FALSE(queue.pop(event));
    }
    CHECK(next_out == 3500u); // vic nez trojnasobek kapacity
}

TEST_CASE("Queue: dva zapisovatele a jeden ctenar - nic se neztrati ani neposkodi") {
    Queue queue;
    constexpr int kWriters = 2; // + ctenar = 3 vlakna (strop CPU projektu)
    constexpr uint32_t kPerWriter = 20000;

    std::vector<std::thread> writers;
    for (int writer = 0; writer < kWriters; ++writer) {
        writers.emplace_back([&queue, writer] {
            for (uint32_t i = 0; i < kPerWriter; ++i) {
                Event event{};
                event.type = Event::NoteOn;
                event.data1 = static_cast<uint8_t>(i & 127);
                event.data2 = static_cast<uint8_t>(writer + 1);
                event.channel = static_cast<uint8_t>(writer);
                event.frame = i; // poradove cislo v ramci zapisovatele
                while (!queue.push(event)) std::this_thread::yield();
            }
        });
    }

    // Jediny ctenar (v aplikaci zvukove vlakno).
    uint32_t expected[kWriters] = {0, 0};
    uint32_t total = 0;
    bool order_ok = true;
    bool payload_ok = true;
    while (total < kWriters * kPerWriter) {
        Event event;
        if (!queue.pop(event)) {
            std::this_thread::yield();
            continue;
        }
        const int writer = event.channel;
        if (writer >= kWriters) {
            payload_ok = false;
            break;
        }
        order_ok = order_ok && event.frame == expected[writer];
        payload_ok = payload_ok && event.type == Event::NoteOn && event.data2 == writer + 1 &&
                     event.data1 == static_cast<uint8_t>(event.frame & 127);
        ++expected[writer];
        ++total;
    }
    for (std::thread& thread : writers) thread.join();

    CHECK(payload_ok); // zadna roztrzena udalost
    CHECK(order_ok);   // poradi kazdeho zapisovatele zachovano
    for (int writer = 0; writer < kWriters; ++writer) CHECK(expected[writer] == kPerWriter);
    Event event;
    CHECK_FALSE(queue.pop(event));
}

TEST_CASE("Queue: preteceni pri soubehu - co push prijal, to pop vyda (a nic navic)") {
    Queue queue;
    constexpr int kWriters = 2; // + ctenar = 3 vlakna (strop CPU projektu)
    constexpr uint32_t kAttempts = 30000;
    std::atomic<uint32_t> accepted{0};
    std::atomic<int> writers_done{0};

    std::vector<std::thread> writers;
    for (int writer = 0; writer < kWriters; ++writer) {
        writers.emplace_back([&queue, &accepted, &writers_done, writer] {
            for (uint32_t i = 0; i < kAttempts; ++i) {
                Event event{};
                event.channel = static_cast<uint8_t>(writer);
                event.frame = i;
                // Bez opakovani: plna fronta = zahozeno, presne jako v provozu.
                if (queue.push(event)) accepted.fetch_add(1, std::memory_order_relaxed);
            }
            writers_done.fetch_add(1);
        });
    }

    uint32_t popped = 0;
    uint32_t last_frame[kWriters] = {0, 0};
    bool seen[kWriters] = {false, false};
    bool order_ok = true;
    for (;;) {
        Event event;
        if (queue.pop(event)) {
            const int writer = event.channel;
            REQUIRE(writer < kWriters);
            // Zahozene udalosti delaji mezery, ale poradi musi byt rostouci.
            if (seen[writer]) order_ok = order_ok && event.frame > last_frame[writer];
            seen[writer] = true;
            last_frame[writer] = event.frame;
            ++popped;
            continue;
        }
        if (writers_done.load() == kWriters) {
            // Zapisovatele skoncili: fronta se uz jen dobere.
            if (!queue.pop(event)) break;
            ++popped;
            continue;
        }
        std::this_thread::yield();
    }
    for (std::thread& thread : writers) thread.join();

    CHECK(order_ok);
    CHECK(popped == accepted.load());
    CHECK(popped > 0u);
    MESSAGE("prijato ", accepted.load(), " z ", kWriters * kAttempts, " pokusu (zbytek zahozen pri plne fronte)");
}
