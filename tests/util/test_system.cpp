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
#include <cfenv>
#include <cstdlib>
#include <limits>
#include <string>
#include <thread>
#include <type_traits>
#include <vector>

using namespace ithaca;

static_assert(!std::is_copy_constructible_v<util::ScopedFlushDenormals>);
static_assert(!std::is_copy_assignable_v<util::ScopedFlushDenormals>);
static_assert(!std::is_move_constructible_v<util::ScopedFlushDenormals>);
static_assert(!std::is_move_assignable_v<util::ScopedFlushDenormals>);
static_assert(std::is_nothrow_default_constructible_v<util::ScopedFlushDenormals>);
static_assert(std::is_nothrow_destructible_v<util::ScopedFlushDenormals>);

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

    const int loader = util::loaderWorkers();
    CHECK(loader == util::workerBudget(2, 8));
    CHECK(loader >= 1);
    CHECK(loader <= 8);
    const int expected_loader = util::workerBudgetFrom(
        std::getenv(util::kWorkerBudgetEnv), std::thread::hardware_concurrency(), 2, 8);
    CHECK(loader == expected_loader);
}

TEST_CASE("workerBudgetFrom: parsovani ITHACA_JOBS, orez mezi a okrajove pripady") {
    // Auto fallback: hardware_cores / 2 v [min_workers, max_workers].
    CHECK(util::workerBudgetFrom(nullptr, 14) == 7);
    CHECK(util::workerBudgetFrom("", 8) == 4);
    CHECK(util::workerBudgetFrom(nullptr, 1) == 1);
    CHECK(util::workerBudgetFrom(nullptr, 0) == 1);
    CHECK(util::workerBudgetFrom(nullptr, 0, 2, 8) == 2);
    CHECK(util::workerBudgetFrom(nullptr, 1, 2, 8) == 2);
    CHECK(util::workerBudgetFrom(nullptr, 6, 2, 8) == 3);
    CHECK(util::workerBudgetFrom(nullptr, 32, 2, 8) == 8);
    CHECK(util::workerBudgetFrom(nullptr, std::numeric_limits<unsigned>::max(), 2, 8) == 8);
    CHECK(util::workerBudgetFrom(nullptr, std::numeric_limits<unsigned>::max(), 1, 1024) == 1024);

    // Platne ITHACA_JOBS: smi jit pod min_workers (napr. ITHACA_JOBS=1 pri min_workers=2),
    // ale nikdy neprekroci max_workers ani kMaxWorkerBudget.
    CHECK(util::workerBudgetFrom("1", 16, 2, 8) == 1);
    CHECK(util::workerBudgetFrom("3", 16, 2, 8) == 3);
    CHECK(util::workerBudgetFrom("16", 16, 2, 8) == 8);
    CHECK(util::workerBudgetFrom("1024", 16, 1, 1024) == 1024);
    CHECK(util::workerBudgetFrom("1024", 16, 2, 8) == 8);

    // Neplatne a pretekajici texty -> fallback na hardware_cores / 2.
    CHECK(util::workerBudgetFrom("0", 14) == 7);
    CHECK(util::workerBudgetFrom("00", 14) == 7);
    CHECK(util::workerBudgetFrom("-1", 14) == 7);
    CHECK(util::workerBudgetFrom("-2", 14) == 7);
    CHECK(util::workerBudgetFrom("abc", 14) == 7);
    CHECK(util::workerBudgetFrom(" 4", 14) == 7);
    CHECK(util::workerBudgetFrom("4 ", 14) == 7);
    CHECK(util::workerBudgetFrom("+4", 14) == 7);
    CHECK(util::workerBudgetFrom("4x", 14) == 7);
    CHECK(util::workerBudgetFrom("1025", 14) == 7);
    CHECK(util::workerBudgetFrom("999999999999999999999999", 14) == 7);

    // Neplatne nebo obracene meze (min_workers > max_workers, <= 0, > 1024).
    CHECK(util::workerBudgetFrom(nullptr, 16, 10, 4) == 4);
    CHECK(util::workerBudgetFrom(nullptr, 2, 10, 4) == 4);
    CHECK(util::workerBudgetFrom("1", 16, 10, 4) == 1);
    CHECK(util::workerBudgetFrom("9", 16, 10, 4) == 4);
    CHECK(util::workerBudgetFrom(nullptr, 16, 0, 0) == 1);
    CHECK(util::workerBudgetFrom(nullptr, 16, -5, -1) == 1);
    CHECK(util::workerBudgetFrom("4", 16, -5, 0) == 1);
    CHECK(util::workerBudgetFrom(nullptr, 4096, 1, 5000) == util::kMaxWorkerBudget);
    CHECK(util::workerBudgetFrom("1024", 4096, 1, 5000) == util::kMaxWorkerBudget);

    const int budget = util::workerBudget();
    CHECK(budget >= 1);
    CHECK(budget <= util::kMaxWorkerBudget);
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

TEST_CASE("ScopedFlushDenormals: FTZ/DAZ/FZ float+double, vnoreni, zachovani fesetround a FE_INEXACT") {
#if defined(ITHACA_DENORMALS_X86) || defined(ITHACA_DENORMALS_ARM64)
    auto subnormalMulFloat = []() -> float {
        volatile float tiny = std::numeric_limits<float>::min();
        volatile float half = 0.5f;
        return tiny * half;
    };
    auto subnormalMulDouble = []() -> double {
        volatile double tiny = std::numeric_limits<double>::min();
        volatile double half = 0.5;
        return tiny * half;
    };
    auto subnormalInputFloat = []() -> float {
        volatile float sub = std::numeric_limits<float>::denorm_min();
        volatile float one = 1.0f;
        return sub * one;
    };
    auto subnormalInputDouble = []() -> double {
        volatile double sub = std::numeric_limits<double>::denorm_min();
        volatile double one = 1.0;
        return sub * one;
    };

    bool ok_before = false;
    bool ok_outer = false;
    bool ok_inner = false;
    bool ok_after_inner = false;
    bool ok_after_outer = false;
    bool ok_rounding_preserved = false;
    bool ok_inexact_preserved = false;
    bool ok_already_enabled = false;

    std::thread worker([&] {
        ok_before = (subnormalMulFloat() > 0.0f) && (subnormalMulDouble() > 0.0);

        const bool round_up_ok = (std::fesetround(FE_UPWARD) == 0);
        int round_in_outer = -1;
        int round_after_inner = -1;
        int round_after_outer = -1;
        bool inexact_inside = false;
        bool inexact_after_inner = false;
        bool inexact_after_outer = false;

        {
            util::ScopedFlushDenormals outer;
            round_in_outer = std::fegetround();
            ok_outer = (subnormalMulFloat() == 0.0f) &&
                       (subnormalMulDouble() == 0.0) &&
                       (subnormalInputFloat() == 0.0f) &&
                       (subnormalInputDouble() == 0.0);

            (void)std::fesetround(FE_DOWNWARD);
            std::feclearexcept(FE_ALL_EXCEPT);
            volatile double one = 1.0;
            volatile double three = 3.0;
            volatile double third = one / three;
            (void)third;
            inexact_inside = (std::fetestexcept(FE_INEXACT) != 0);

            {
                util::ScopedFlushDenormals inner;
                ok_inner = (subnormalMulFloat() == 0.0f) &&
                           (subnormalMulDouble() == 0.0) &&
                           (std::fegetround() == FE_DOWNWARD) &&
                           (std::fetestexcept(FE_INEXACT) != 0);
            }

            // Po konci vnoreneho strazce musi FTZ/DAZ/FZ zustat zapnute.
            ok_after_inner = (subnormalMulFloat() == 0.0f) && (subnormalMulDouble() == 0.0);
            round_after_inner = std::fegetround();
            inexact_after_inner = (std::fetestexcept(FE_INEXACT) != 0);
        }

        // Po konci vnejsiho strazce musi byt FTZ/DAZ/FZ zpet vypnute, ale rounding a FE_INEXACT zachovane.
        ok_after_outer = (subnormalMulFloat() > 0.0f) && (subnormalMulDouble() > 0.0);
        round_after_outer = std::fegetround();
        inexact_after_outer = (std::fetestexcept(FE_INEXACT) != 0);

        ok_rounding_preserved = round_up_ok &&
                                (round_in_outer == FE_UPWARD) &&
                                (round_after_inner == FE_DOWNWARD) &&
                                (round_after_outer == FE_DOWNWARD);
        ok_inexact_preserved = inexact_inside && inexact_after_inner && inexact_after_outer;

        // Kdyz uz je FTZ/FZ zapnute predem, ScopedFlushDenormals jej po odchodu nesmi vypnout.
        util::enableFlushDenormals();
        {
            util::ScopedFlushDenormals guard;
            (void)guard;
        }
        ok_already_enabled = (subnormalMulFloat() == 0.0f) && (subnormalMulDouble() == 0.0);
    });
    worker.join();

    CHECK(ok_before);
    CHECK(ok_outer);
    CHECK(ok_inner);
    CHECK(ok_after_inner);
    CHECK(ok_after_outer);
    CHECK(ok_rounding_preserved);
    CHECK(ok_inexact_preserved);
    CHECK(ok_already_enabled);
#else
    util::ScopedFlushDenormals guard;
    (void)guard;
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
