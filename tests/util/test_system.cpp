// @component util-tests
// @purpose   Test drobnych nastroju: pamet pocitace, cas ISO, parallelFor, denormaly, nastaveni audio vlakna.
// @depends   util
#include <doctest.h>

#include <ithaca/util/audio_thread.h>
#include <ithaca/util/denormals.h>
#include <ithaca/util/iso_time.h>
#include <ithaca/util/parallel.h>
#include <ithaca/util/rt_priority.h>
#include <ithaca/util/sysinfo.h>

#include <atomic>
#include <limits>
#include <string>
#include <thread>
#include <vector>

using namespace ithaca;

TEST_CASE("sysinfo: celkova pamet je znama a volna ji nepresahuje") {
#if defined(__APPLE__) || defined(_WIN32)
    const uint64_t total = util::systemTotalRamBytes();
    const uint64_t available = util::systemAvailableRamBytes();
    CHECK(total > 256ull * 1024ull * 1024ull);   // kazdy dnesni stroj ma vic nez 256 MB
    CHECK(available > 0ull);
    CHECK(available <= total);
#else
    CHECK(util::systemTotalRamBytes() == 0ull);  // neznama platforma hlasi "nezname"
#endif
}

TEST_CASE("iso_time: prevod mikrosekund na text ISO 8601") {
    CHECK(util::microsToIso(0) == "1970-01-01T00:00:00Z");
    CHECK(util::microsToIso(86399ull * 1000000ull + 999999ull) == "1970-01-01T23:59:59Z");
    CHECK(util::microsToIso(951782400ull * 1000000ull) == "2000-02-29T00:00:00Z");      // prestupny den
    CHECK(util::microsToIso(1796541302ull * 1000000ull) == "2026-12-06T07:15:02Z");
    CHECK(util::microsToIso(4102444799ull * 1000000ull) == "2099-12-31T23:59:59Z");
}

TEST_CASE("iso_time: nowMicros roste a nowIso ma spravny tvar") {
    const uint64_t first = util::nowMicros();
    const uint64_t second = util::nowMicros();
    CHECK(second >= first);
    CHECK(first > 1600000000ull * 1000000ull);   // po roce 2020
    const std::string now = util::nowIso();
    REQUIRE(now.size() == 20u);
    CHECK(now[4] == '-');
    CHECK(now[10] == 'T');
    CHECK(now[19] == 'Z');
}

TEST_CASE("parallelFor: kazdy index se zpracuje prave jednou") {
    const int n = 1000;
    std::vector<std::atomic<int>> hits(static_cast<size_t>(n));
    util::parallelFor(n, 3, [&](int i) { hits[static_cast<size_t>(i)].fetch_add(1); });
    int wrong = 0;
    for (const std::atomic<int>& hit : hits) {
        if (hit.load() != 1) ++wrong;
    }
    CHECK(wrong == 0);
}

TEST_CASE("parallelFor: krajni pripady (nic, jedno vlakno, vic vlaken nez prace)") {
    int calls = 0;
    util::parallelFor(0, 3, [&](int) { ++calls; });
    CHECK(calls == 0);
    util::parallelFor(5, 1, [&](int) { ++calls; });   // jedno vlakno = volajici vlakno, bez zavodu
    CHECK(calls == 5);
    std::atomic<int> atomic_calls{0};
    util::parallelFor(3, 16, [&](int) { atomic_calls.fetch_add(1); });
    CHECK(atomic_calls.load() == 3);
    CHECK(util::loaderWorkers() >= 2);
    CHECK(util::loaderWorkers() <= 8);
}

TEST_CASE("denormaly: po zapnuti flush-to-zero je denormalni vysledek nula") {
#if defined(ITHACA_DENORMALS_X86) || defined(ITHACA_DENORMALS_ARM64)
    // Vlastni vlakno: rezim plati pro vlakno a nesmi ovlivnit ostatni testy.
    float result = 1.0f;
    std::thread worker([&] {
        util::enableFlushDenormals();
        volatile float tiny = std::numeric_limits<float>::min();   // nejmensi normalni cislo
        volatile float half = 0.5f;
        result = tiny * half;                                       // bez FTZ by vysel denormal > 0
    });
    worker.join();
    CHECK(result == 0.0f);
#endif
}

TEST_CASE("setupAudioThreadOnce: prvni volani na vlakne nastavi, dalsi uz nic nedela") {
    util::AudioThreadSetup first;
    util::AudioThreadSetup second;
    util::AudioThreadSetup third;
    std::thread worker([&] {
        first = util::setupAudioThreadOnce(48000, 256, /*want_rt_priority=*/false);
        second = util::setupAudioThreadOnce(48000, 256, /*want_rt_priority=*/true);
        third = util::setupAudioThreadOnce(48000, 256, /*want_rt_priority=*/true);
    });
    worker.join();
    CHECK(first.first_call);
    CHECK_FALSE(first.rt_attempted);          // RT priorita nebyla vyzadana
    CHECK_FALSE(second.first_call);
    CHECK(second.rt_attempted);               // prvni vyzadani -> pokus
#if defined(__APPLE__)
    CHECK(second.rt_status == util::RtAudioStatus::Full);
    CHECK(second.rt_error == 0);
#endif
    CHECK_FALSE(third.rt_attempted);          // pokus se neopakuje
}

TEST_CASE("enableRealtimeAudio: neplatne parametry hlasi Failed, nulovy ukazatel na kod nevadi") {
    std::thread worker([] {
        util::RtAudioParams bad;
        bad.sample_rate = 0;
        bad.block_size = 0;
#if defined(__APPLE__)
        int error = 0;
        CHECK(util::enableRealtimeAudio(bad, &error) == util::RtAudioStatus::Failed);
        CHECK(error != 0);
#else
        (void)util::enableRealtimeAudio(bad, nullptr);   // mimo macOS se jen overi, ze volani nespadne
#endif
        util::RtAudioParams good;
        (void)util::enableRealtimeAudio(good, nullptr);
        util::disableRealtimeAudio();
    });
    worker.join();
}
