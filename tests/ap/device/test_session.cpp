// @component ap_device-tests
// @purpose   Test samostatne hlavicky session.h, testkit::sessionPair (relace v pameti, i s klici volajiciho), Session::adopt a probuzeni Session::wake: preruseni cekani, zapamatovani, zadna ztracena data a soubeh bez zavodu.
// @depends   ap_device, ap_testkit, ap_secure, crypto
//
// Soubor schvalne includuje jen session.h (pres testkit/session_pair.h), ne device.h: overuje, ze
// hlavicka relace je samostatna. Behy jsou vhodne i pro ThreadSanitizer (-fsanitize=thread).
#include <doctest.h>

#include <ithaca/ap/device/session.h>
#include <ithaca/ap/secure/fingerprint.h>
#include <ithaca/crypto/software_device_keys.h>
#include <ithaca/testkit/session_pair.h>

#include <atomic>
#include <chrono>
#include <cstdint>
#include <thread>
#include <vector>

using namespace ithaca;
using ap::device::Session;
using Clock = std::chrono::steady_clock;

namespace {

constexpr int kLimitMs = 20000;   // vlastni mez testu (bezne jednotky milisekund)

testkit::SessionPair openPair(testkit::SessionPairOptions options = {}) {
    Result<testkit::SessionPair> pair = testkit::sessionPair(options);
    REQUIRE_MESSAGE(pair.ok(), errorText(pair.error()));
    return pair.take();
}

std::vector<uint8_t> pattern(size_t size, uint8_t seed) {
    std::vector<uint8_t> out(size);
    for (size_t index = 0; index < size; ++index) out[index] = static_cast<uint8_t>((index * 131u + seed) & 0xff);
    return out;
}

// Cte, dokud neprijde `size` bajtu nebo konec; vraci prijata data.
std::vector<uint8_t> readExactly(Session& session, size_t size) {
    std::vector<uint8_t> got;
    const Clock::time_point deadline = Clock::now() + std::chrono::milliseconds(kLimitMs);
    while (got.size() < size && Clock::now() < deadline) {
        Session::Received received = session.receive(200);
        got.insert(got.end(), received.data.begin(), received.data.end());
        if (received.closed) break;
    }
    return got;
}

long elapsedMs(Clock::time_point since) {
    return static_cast<long>(std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - since).count());
}

}  // namespace

TEST_CASE("sessionPair: obe strany otevrene, data obema smery, radne zavreni") {
    testkit::SessionPair pair = openPair();
    REQUIRE(pair.caller != nullptr);
    REQUIRE(pair.target != nullptr);
    CHECK_FALSE(pair.caller->incoming());
    CHECK(pair.target->incoming());
    CHECK(pair.caller->application() == "test");
    CHECK(pair.caller->sessionId() == pair.target->sessionId());
    CHECK(pair.caller->state().session == ap::control::DeviceSession::State::Open);
    CHECK(pair.target->state().session == ap::control::DeviceSession::State::Open);
    CHECK(pair.caller->state().role == ap::control::SessionRole::Caller);
    CHECK(pair.target->state().role == ap::control::SessionRole::Target);
    CHECK(pair.caller->peerDeviceId() == pair.target->state().device_id);
    CHECK(pair.target->peerDeviceId() == pair.caller->state().device_id);
    CHECK(pair.caller->path() == "relay");   // adopt: bez prime cesty

    // Vic nez jeden kus odesilani (256 KiB) a nez zprava nohy (64 KiB), obema smery soucasne.
    const std::vector<uint8_t> to_target = pattern((1u << 20) + 777, 1);
    const std::vector<uint8_t> to_caller = pattern(300000, 2);
    std::atomic<bool> caller_sent{false};
    std::thread       writer([&] { caller_sent = pair.caller->send(to_target).ok(); });
    REQUIRE(pair.target->send(to_caller).ok());
    CHECK(readExactly(*pair.caller, to_caller.size()) == to_caller);
    CHECK(readExactly(*pair.target, to_target.size()) == to_target);
    writer.join();
    CHECK(caller_sent.load());

    pair.caller->close();
    Session::Received last;
    const Clock::time_point deadline = Clock::now() + std::chrono::milliseconds(kLimitMs);
    while (!last.closed && Clock::now() < deadline) last = pair.target->receive(200);
    CHECK(last.closed);
    CHECK(last.clean);
    CHECK_FALSE(last.woken);
}

TEST_CASE("sessionPair: volby a jedna strana prezije druhou") {
    CHECK(testkit::sessionPair({.application = ""}).error().code == ErrorCode::InvalidArgument);
    CHECK(testkit::sessionPair({.open_timeout_ms = -1}).error().code == ErrorCode::InvalidArgument);

    // open_timeout_ms = 0: relace se otevrou samy, waitOpen na to pocka.
    testkit::SessionPair pair = openPair({.application = "custom", .open_timeout_ms = 0});
    REQUIRE(pair.caller->waitOpen(kLimitMs).ok());
    REQUIRE(pair.target->waitOpen(kLimitMs).ok());
    CHECK(pair.target->application() == "custom");

    pair.caller.reset();   // zanik bez close(): druha strana dostane konec, klice drzi kazda strana sama
    Session::Received last;
    const Clock::time_point deadline = Clock::now() + std::chrono::milliseconds(kLimitMs);
    while (!last.closed && Clock::now() < deadline) last = pair.target->receive(200);
    CHECK(last.closed);
}

TEST_CASE("sessionPair: klice volajiciho urci DeviceId stran a relace je drzi i po zaniku u volajiciho") {
    std::shared_ptr<crypto::DeviceKeys> caller_keys(crypto::SoftwareDeviceKeys::generate().take());
    std::shared_ptr<crypto::DeviceKeys> target_keys(crypto::SoftwareDeviceKeys::generate().take());
    const ap::control::DeviceId caller_id = ap::secure::deviceIdOf(caller_keys->signingPublicKey()).value();
    const ap::control::DeviceId target_id = ap::secure::deviceIdOf(target_keys->signingPublicKey()).value();

    testkit::SessionPairOptions options;
    options.caller_keys = caller_keys;
    options.target_keys = target_keys;
    testkit::SessionPair pair = openPair(options);
    CHECK(pair.caller->peerDeviceId() == target_id);
    CHECK(pair.target->peerDeviceId() == caller_id);

    caller_keys.reset();   // volajici klice pustil: relace drzi sdileneho vlastnika
    target_keys.reset();
    options = {};
    const std::vector<uint8_t> hello = {'k', 'e', 'y', 's'};
    REQUIRE(pair.caller->send(hello).ok());
    std::vector<uint8_t> got;
    const Clock::time_point deadline = Clock::now() + std::chrono::milliseconds(kLimitMs);
    while (got.size() < hello.size() && Clock::now() < deadline) {
        Session::Received part = pair.target->receive(200);
        got.insert(got.end(), part.data.begin(), part.data.end());
    }
    CHECK(got == hello);

    // Jen jedna strana zadana: druha se vygeneruje.
    std::shared_ptr<crypto::DeviceKeys> only(crypto::SoftwareDeviceKeys::generate().take());
    const ap::control::DeviceId only_id = ap::secure::deviceIdOf(only->signingPublicKey()).value();
    testkit::SessionPair half = openPair({.target_keys = only});
    CHECK(half.caller->peerDeviceId() == only_id);
    CHECK(half.target->peerDeviceId() != only_id);

    // Stejne klice obou stran = InvalidArgument.
    testkit::SessionPairOptions same;
    same.caller_keys = only;
    same.target_keys = only;
    CHECK(testkit::sessionPair(same).error().code == ErrorCode::InvalidArgument);
}

TEST_CASE("Session::adopt: nullptr je chyba") {
    Result<std::unique_ptr<Session>> adopted = Session::adopt(nullptr, ap::device::SessionInfo{});
    REQUIRE(!adopted.ok());
    CHECK(adopted.error().code == ErrorCode::InvalidArgument);
}

TEST_CASE("Session::wake: bez wake se nic nemeni") {
    testkit::SessionPair pair = openPair();
    const Clock::time_point start = Clock::now();
    const Session::Received idle = pair.target->receive(100);
    CHECK(elapsedMs(start) >= 90);   // pockal celou mez
    CHECK(idle.data.empty());
    CHECK_FALSE(idle.woken);
    CHECK_FALSE(idle.closed);
    CHECK_FALSE(pair.target->receive(0).woken);
}

TEST_CASE("Session::wake: preruseni cekajiciho receive(-1) z jineho vlakna") {
    testkit::SessionPair pair = openPair();
    std::atomic<bool> returned{false};
    Session::Received received;
    Clock::time_point start;
    std::thread       reader([&] {
        start = Clock::now();
        received = pair.target->receive(-1);   // bez meze: vrati ho jen wake (nebo data / konec)
        returned = true;
    });
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    CHECK_FALSE(returned.load());
    pair.target->wake();
    reader.join();
    CHECK(returned.load());
    CHECK(received.woken);
    CHECK(received.data.empty());
    CHECK_FALSE(received.closed);
    CHECK(elapsedMs(start) < kLimitMs);

    // Probuzeni se spotrebovalo: dalsi receive(0) uz probuzene neni.
    CHECK_FALSE(pair.target->receive(0).woken);
}

TEST_CASE("Session::wake: zapamatuje se pred receive, vic volani = jedno probuzeni, receive(0) ho spotrebuje") {
    testkit::SessionPair pair = openPair();
    pair.target->wake();
    pair.target->wake();
    pair.target->wake();
    const Clock::time_point start = Clock::now();
    const Session::Received first = pair.target->receive(-1);   // nesmi uviznout
    CHECK(first.woken);
    CHECK(elapsedMs(start) < 1000);
    CHECK_FALSE(pair.target->receive(0).woken);

    pair.target->wake();
    CHECK(pair.target->receive(0).woken);   // i receive(0) vrati probuzeni
    CHECK_FALSE(pair.target->receive(0).woken);
}

TEST_CASE("Session::wake: data, ktera prisla s probuzenim, se vrati a neztrati") {
    testkit::SessionPair pair = openPair();
    const std::vector<uint8_t> payload = pattern(1000, 9);
    REQUIRE(pair.caller->send(payload).ok());
    // Pockat, az data dorazi do fronty prijemce, a teprve pak budit.
    std::vector<uint8_t> got;
    const Clock::time_point deadline = Clock::now() + std::chrono::milliseconds(kLimitMs);
    while (pair.target->state().bytes_received < payload.size() && Clock::now() < deadline) {
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    pair.target->wake();
    while (got.size() < payload.size() && Clock::now() < deadline) {
        const Session::Received received = pair.target->receive(200);
        got.insert(got.end(), received.data.begin(), received.data.end());
    }
    CHECK(got == payload);
}

TEST_CASE("Session::wake: waitOpen probuzeni nespotrebuje - dostane ho pristi receive") {
    testkit::SessionPair pair = openPair({.open_timeout_ms = 0});
    pair.target->wake();
    REQUIRE(pair.target->waitOpen(kLimitMs).ok());
    CHECK(pair.target->receive(0).woken);
    CHECK_FALSE(pair.target->receive(0).woken);
}

TEST_CASE("Session::wake: po zavreni nic nedela") {
    testkit::SessionPair pair = openPair();
    pair.target->close();
    pair.target->wake();
    pair.target->wake();
    Session::Received last;
    const Clock::time_point deadline = Clock::now() + std::chrono::milliseconds(kLimitMs);
    while (!last.closed && Clock::now() < deadline) last = pair.target->receive(200);
    CHECK(last.closed);
}

TEST_CASE("Session::close z jineho vlakna ukonci cekajici receive(-1); dalsi receive hned closed") {
    testkit::SessionPair pair = openPair();
    std::atomic<bool> returned{false};
    Session::Received received;
    std::thread       reader([&] {
        received = pair.target->receive(-1);   // bez meze: vrati ho jen close (nebo data / wake)
        returned = true;
    });
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    CHECK_FALSE(returned.load());
    const Clock::time_point start = Clock::now();
    pair.target->close();                      // poradi ukonceni z dokumentace: close -> join -> zruseni
    reader.join();
    CHECK(received.closed);
    CHECK(elapsedMs(start) < kLimitMs);
    const Clock::time_point again = Clock::now();
    CHECK(pair.target->receive(-1).closed);    // po konci nikdy neblokuje
    CHECK(elapsedMs(again) < 1000);
    pair.target->wake();                       // po zavreni neskodne
    CHECK(pair.target->receive(0).closed);
}

TEST_CASE("Session::close z jineho vlakna neuvazni cekajici waitOpen") {
    testkit::SessionPairOptions options;
    options.open_timeout_ms = 0;               // sessionPair na otevreni neceka
    testkit::SessionPair pair = openPair(options);
    Status opened;
    std::thread waiter([&] { opened = pair.caller->waitOpen(-1); });   // bez meze
    pair.caller->close();
    waiter.join();                             // hlavni vlastnost: nesmi viset
    // Uz otevreno = ok; jinak chyba. Zavreni behem overovani dnes hlasi VerificationFailed s textem
    // "closed" (stavajici chovani waitOpen, zde se nemeni), jinak Io.
    CHECK_MESSAGE((opened.ok() || opened.code == ErrorCode::Io || opened.code == ErrorCode::VerificationFailed),
                  errorText(opened));
}

TEST_CASE("Session::wake: soubeh - prud dat a smrst probuzeni, vsechna data v poradi") {
    testkit::SessionPair pair = openPair();
    constexpr size_t kChunks = 400;
    constexpr size_t kChunkSize = 4093;   // liche cislo, at hranice kusu nesedi na nic jineho
    std::vector<uint8_t> expected;
    for (size_t index = 0; index < kChunks; ++index) {
        const std::vector<uint8_t> chunk = pattern(kChunkSize, static_cast<uint8_t>(index));
        expected.insert(expected.end(), chunk.begin(), chunk.end());
    }

    std::atomic<bool> stop_waking{false};
    std::atomic<long> wakes{0};
    std::atomic<bool> send_failed{false};
    std::thread       sender([&] {
        for (size_t index = 0; index < kChunks; ++index) {
            const std::vector<uint8_t> chunk = pattern(kChunkSize, static_cast<uint8_t>(index));
            if (!pair.caller->send(chunk).ok()) {
                send_failed = true;
                return;
            }
            if (index % 16 == 0) std::this_thread::yield();
        }
    });
    std::vector<std::thread> wakers;
    for (int waker = 0; waker < 3; ++waker) {
        wakers.emplace_back([&] {
            while (!stop_waking.load()) {
                pair.target->wake();
                ++wakes;
                std::this_thread::yield();
            }
        });
    }

    std::vector<uint8_t> got;
    long                 woken_returns = 0;
    const Clock::time_point deadline = Clock::now() + std::chrono::milliseconds(kLimitMs);
    while (got.size() < expected.size() && Clock::now() < deadline) {
        const Session::Received received = pair.target->receive(-1);   // vraci ho data nebo wake
        if (received.woken) ++woken_returns;
        got.insert(got.end(), received.data.begin(), received.data.end());
        if (received.closed || send_failed.load()) break;
    }
    stop_waking = true;
    for (std::thread& waker : wakers) waker.join();
    sender.join();

    CHECK_FALSE(send_failed.load());
    CHECK(got.size() == expected.size());
    CHECK(got == expected);
    CHECK(wakes.load() > 0);
    CHECK(woken_returns > 0);
    MESSAGE("wakes: " << wakes.load() << ", woken returns: " << woken_returns);
}
