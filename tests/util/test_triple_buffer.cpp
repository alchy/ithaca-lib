// @component util-tests
// @purpose   Testy TripleBuffer: zakladni operace, latest-wins, SPSC stress 1M, vyjimky, zarovnani, 0 alokaci.
// @depends   util
//
// Tento soubor nahrazuje globalni operator new / delete pocitajici variantou pro overeni, ze
// wait-free cesta TripleBuffer nealokuje pamet.
#include <doctest.h>

#include <ithaca/util/triple_buffer.h>

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <new>
#include <stdexcept>
#include <string>
#include <thread>
#include <type_traits>
#include <utility>
#if defined(_WIN32)
#  include <malloc.h>
#endif

namespace {

thread_local bool t_counting = false;
thread_local long t_allocations = 0;

void* countedAlloc(std::size_t size) {
    if (t_counting) ++t_allocations;
    void* memory = std::malloc(size == 0 ? 1 : size);
    if (!memory) std::abort();
    return memory;
}

void* countedAlignedAlloc(std::size_t size, std::size_t alignment) {
    if (t_counting) ++t_allocations;
    const std::size_t align = alignment < sizeof(void*) ? sizeof(void*) : alignment;
    const std::size_t raw = size == 0 ? align : size;
    const std::size_t rounded = ((raw + align - 1) / align) * align;
#if defined(_WIN32)
    void* memory = _aligned_malloc(rounded, align);
#else
    void* memory = std::aligned_alloc(align, rounded);
#endif
    if (!memory) std::abort();
    return memory;
}

void alignedFree(void* memory) noexcept {
#if defined(_WIN32)
    _aligned_free(memory);
#else
    std::free(memory);
#endif
}

struct AllocationCounter {
    AllocationCounter() {
        t_allocations = 0;
        t_counting = true;
    }
    ~AllocationCounter() { t_counting = false; }
    long count() const { return t_allocations; }
};

struct NonDefault {
    int value;
    explicit NonDefault(int v) noexcept : value(v) {}
};

struct alignas(128) OverAligned128 {
    std::uint64_t a = 0;
    std::uint64_t b = 0;
};

struct alignas(256) OverAligned256 {
    std::uint64_t tag = 0;
};

struct ThrowOnAssign {
    int value = 0;
    bool throw_on_copy = false;

    ThrowOnAssign() = default;
    explicit ThrowOnAssign(int v, bool should_throw = false)
        : value(v), throw_on_copy(should_throw) {}

    ThrowOnAssign(const ThrowOnAssign&) = default;
    ThrowOnAssign(ThrowOnAssign&&) noexcept = default;

    ThrowOnAssign& operator=(const ThrowOnAssign& other) {
        if (other.throw_on_copy) {
            value = -999;   // zamerne poskodi zadni buffer pred vyhozenim vyjimky
            throw std::runtime_error("assign failed");
        }
        value = other.value;
        throw_on_copy = other.throw_on_copy;
        return *this;
    }

    ThrowOnAssign& operator=(ThrowOnAssign&& other) {
        if (other.throw_on_copy) {
            value = -888;
            throw std::runtime_error("move assign failed");
        }
        value = other.value;
        throw_on_copy = other.throw_on_copy;
        return *this;
    }
};

struct StressFrame {
    std::uint64_t seq = 0;
    std::uint64_t a = 0;
    std::uint64_t b = 0;
    std::uint64_t checksum = 0;
};

std::uint64_t frameChecksum(std::uint64_t seq, std::uint64_t a, std::uint64_t b) noexcept {
    return seq ^ (a * 0x9E3779B97F4A7C15ull) ^ (b * 0xBF58476D1CE4E5B9ull);
}

}  // namespace

void* operator new(std::size_t size) { return countedAlloc(size); }
void* operator new[](std::size_t size) { return countedAlloc(size); }
void* operator new(std::size_t size, std::align_val_t alignment) {
    return countedAlignedAlloc(size, static_cast<std::size_t>(alignment));
}
void* operator new[](std::size_t size, std::align_val_t alignment) {
    return countedAlignedAlloc(size, static_cast<std::size_t>(alignment));
}
void operator delete(void* memory) noexcept { std::free(memory); }
void operator delete[](void* memory) noexcept { std::free(memory); }
void operator delete(void* memory, std::size_t) noexcept { std::free(memory); }
void operator delete[](void* memory, std::size_t) noexcept { std::free(memory); }
void operator delete(void* memory, std::align_val_t) noexcept { alignedFree(memory); }
void operator delete[](void* memory, std::align_val_t) noexcept { alignedFree(memory); }
void operator delete(void* memory, std::size_t, std::align_val_t) noexcept { alignedFree(memory); }
void operator delete[](void* memory, std::size_t, std::align_val_t) noexcept { alignedFree(memory); }

using namespace ithaca;

static_assert(!std::is_copy_constructible_v<util::TripleBuffer<int>>);
static_assert(!std::is_copy_assignable_v<util::TripleBuffer<int>>);
static_assert(!std::is_move_constructible_v<util::TripleBuffer<int>>);
static_assert(!std::is_move_assignable_v<util::TripleBuffer<int>>);
static_assert(std::is_default_constructible_v<util::TripleBuffer<int>>);
static_assert(std::is_nothrow_default_constructible_v<util::TripleBuffer<int>>);
static_assert(!std::is_default_constructible_v<util::TripleBuffer<NonDefault>>);
static_assert(alignof(util::TripleBuffer<int>) >= util::kCacheLineSize);
static_assert(alignof(util::TripleBuffer<OverAligned128>) >= 128);
static_assert(alignof(util::TripleBuffer<OverAligned256>) >= 256);

static_assert(noexcept(std::declval<util::TripleBuffer<int>&>().consume()));
static_assert(noexcept(std::declval<util::TripleBuffer<int>&>().read()));
static_assert(noexcept(std::declval<const util::TripleBuffer<int>&>().current()));
static_assert(noexcept(std::declval<const util::TripleBuffer<int>&>().hasPending()));
static_assert(noexcept(std::declval<util::TripleBuffer<int>&>().prepareWrite()));
static_assert(noexcept(std::declval<util::TripleBuffer<int>&>().commitWrite()));
static_assert(noexcept(std::declval<util::TripleBuffer<int>&>().publish(std::declval<const int&>())));
static_assert(noexcept(std::declval<util::TripleBuffer<int>&>().publish(std::declval<int&&>())));
static_assert(!noexcept(std::declval<util::TripleBuffer<ThrowOnAssign>&>().publish(
    std::declval<const ThrowOnAssign&>())));
static_assert(!noexcept(std::declval<util::TripleBuffer<ThrowOnAssign>&>().publish(
    std::declval<ThrowOnAssign&&>())));

TEST_CASE("TripleBuffer: vychozi a pocatecni hodnota, jednotliva aktualizace, hasPending") {
    util::TripleBuffer<int> def;
    CHECK(def.current() == 0);
    CHECK_FALSE(def.hasPending());
    CHECK_FALSE(def.consume());
    CHECK(def.read() == 0);

    util::TripleBuffer<int> buf(42);
    CHECK(buf.current() == 42);
    CHECK_FALSE(buf.hasPending());
    CHECK(buf.read() == 42);

    buf.publish(99);
    CHECK(buf.hasPending());
    CHECK(buf.current() == 42);    // pred consume() zustava stary snimek
    CHECK(buf.consume());
    CHECK_FALSE(buf.hasPending());
    CHECK(buf.current() == 99);
    CHECK_FALSE(buf.consume());
    CHECK(buf.read() == 99);
}

TEST_CASE("TripleBuffer: latest-wins pri vice publikacich bez cteni") {
    util::TripleBuffer<int> buf(0);
    for (int i = 1; i <= 10; ++i) {
        buf.publish(i);
    }
    CHECK(buf.hasPending());
    CHECK(buf.read() == 10);
    CHECK_FALSE(buf.hasPending());
    CHECK_FALSE(buf.consume());
    CHECK(buf.current() == 10);
}

TEST_CASE("TripleBuffer: prepareWrite / commitWrite a 2-generace-stary back-buffer") {
    struct Pair {
        int gen = 0;
        int extra = 0;
    };
    util::TripleBuffer<Pair> buf(Pair{0, 0});

    // Generace 1
    {
        Pair& slot = buf.prepareWrite();
        slot.gen = 1;
        slot.extra = 10;
        CHECK_FALSE(buf.hasPending());   // commitWrite jeste neprobehl
        buf.commitWrite();
    }
    CHECK(buf.hasPending());
    CHECK(buf.read().gen == 1);
    CHECK(buf.current().extra == 10);

    // Generace 2
    {
        Pair& slot = buf.prepareWrite();
        slot.gen = 2;
        slot.extra = 20;
        buf.commitWrite();
    }
    CHECK(buf.read().gen == 2);

    // Dalsi prepareWrite() vrati 2-generace-stary slot (z generace 0), nikoli generaci 2.
    {
        Pair& slot = buf.prepareWrite();
        CHECK(slot.gen != 2);
        slot.gen = 3;
        slot.extra = 30;
        buf.commitWrite();
    }
    const Pair& latest = buf.read();
    CHECK(latest.gen == 3);
    CHECK(latest.extra == 30);
}

TEST_CASE("TripleBuffer: SPSC stress (1M publikaci s kontrolnim souctem)") {
    constexpr std::uint64_t kCount = 1'000'000;
    util::TripleBuffer<StressFrame> buf(StressFrame{0, 0, 0, frameChecksum(0, 0, 0)});

    std::atomic<bool> producer_done{false};
    std::uint64_t torn_reads = 0;
    std::uint64_t regressions = 0;
    std::uint64_t updates_seen = 0;
    std::uint64_t last_seq = 0;

    std::thread consumer([&] {
        for (;;) {
            const bool updated = buf.consume();
            const StressFrame& frame = buf.current();
            if (frame.checksum != frameChecksum(frame.seq, frame.a, frame.b)) {
                ++torn_reads;
            }
            if (frame.seq < last_seq) {
                ++regressions;
            }
            if (updated) {
                ++updates_seen;
            }
            last_seq = frame.seq;
            if (frame.seq == kCount) break;
            if (!updated && producer_done.load(std::memory_order_acquire)) {
                if (buf.consume()) continue;
                break;
            }
        }
    });

    std::thread producer([&] {
        for (std::uint64_t i = 1; i <= kCount; ++i) {
            StressFrame& slot = buf.prepareWrite();
            slot.seq = i;
            slot.a = i * 3ull + 7ull;
            slot.b = i ^ 0x55AA55AA55AA55AAull;
            slot.checksum = frameChecksum(slot.seq, slot.a, slot.b);
            buf.commitWrite();
        }
        producer_done.store(true, std::memory_order_release);
    });

    producer.join();
    consumer.join();

    // Posledni stav musi byt presne kCount.
    const StressFrame& final_frame = buf.read();
    CHECK(final_frame.seq == kCount);
    CHECK(final_frame.checksum == frameChecksum(final_frame.seq, final_frame.a, final_frame.b));
    CHECK(torn_reads == 0u);
    CHECK(regressions == 0u);
    CHECK(updates_seen > 0u);
}

TEST_CASE("TripleBuffer: ne-trivialni typy (std::string a std::shared_ptr)") {
    {
        const std::string initial(128, 'a');
        util::TripleBuffer<std::string> buf(initial);
        CHECK(buf.current() == initial);

        const std::string copy_text(200, 'b');
        buf.publish(copy_text);
        CHECK(buf.read() == copy_text);

        std::string move_text(256, 'c');
        buf.publish(std::move(move_text));
        CHECK(buf.read() == std::string(256, 'c'));
    }

    std::weak_ptr<int> weak_first;
    std::weak_ptr<int> weak_second;
    {
        auto first = std::make_shared<int>(111);
        auto second = std::make_shared<int>(222);
        weak_first = first;
        weak_second = second;

        util::TripleBuffer<std::shared_ptr<int>> buf(first);
        first.reset();
        CHECK_FALSE(weak_first.expired());
        CHECK(*buf.current() == 111);

        buf.publish(second);
        second.reset();
        CHECK(*buf.read() == 222);
        CHECK_FALSE(weak_second.expired());
    }
    CHECK(weak_first.expired());
    CHECK(weak_second.expired());
}

TEST_CASE("TripleBuffer: vyjimka v operator= zachova invarianty a puvodni snimek ctenare") {
    util::TripleBuffer<ThrowOnAssign> buf(ThrowOnAssign(10));
    CHECK(buf.current().value == 10);

    bool threw_copy = false;
    try {
        const ThrowOnAssign bad(0, /*should_throw=*/true);
        buf.publish(bad);
    } catch (const std::runtime_error&) {
        threw_copy = true;
    }
    CHECK(threw_copy);
    CHECK_FALSE(buf.hasPending());
    CHECK_FALSE(buf.consume());
    CHECK(buf.current().value == 10);

    bool threw_move = false;
    try {
        buf.publish(ThrowOnAssign(0, /*should_throw=*/true));
    } catch (const std::runtime_error&) {
        threw_move = true;
    }
    CHECK(threw_move);
    CHECK_FALSE(buf.hasPending());
    CHECK(buf.current().value == 10);

    // Dalsi platne publikace musi projit a rotovat vsechny tri sloty ciste.
    buf.publish(ThrowOnAssign(20));
    CHECK(buf.hasPending());
    CHECK(buf.read().value == 20);
    buf.publish(ThrowOnAssign(30));
    CHECK(buf.read().value == 30);
    buf.publish(ThrowOnAssign(40));
    CHECK(buf.read().value == 40);
}

TEST_CASE("TripleBuffer: over-aligned typ (alignas(128) a alignas(256))") {
    util::TripleBuffer<OverAligned128> buf128;
    for (int i = 0; i < 6; ++i) {
        OverAligned128& w = buf128.prepareWrite();
        CHECK((reinterpret_cast<std::uintptr_t>(&w) % 128u) == 0u);
        w.a = static_cast<std::uint64_t>(i);
        w.b = static_cast<std::uint64_t>(i * 2);
        buf128.commitWrite();
        const OverAligned128& r = buf128.read();
        CHECK((reinterpret_cast<std::uintptr_t>(&r) % 128u) == 0u);
        CHECK(r.a == static_cast<std::uint64_t>(i));
    }

    auto heap256 = std::make_unique<util::TripleBuffer<OverAligned256>>();
    for (int i = 0; i < 4; ++i) {
        OverAligned256& w = heap256->prepareWrite();
        CHECK((reinterpret_cast<std::uintptr_t>(&w) % 256u) == 0u);
        w.tag = static_cast<std::uint64_t>(i + 1);
        heap256->commitWrite();
        const OverAligned256& r = heap256->read();
        CHECK((reinterpret_cast<std::uintptr_t>(&r) % 256u) == 0u);
        CHECK(r.tag == static_cast<std::uint64_t>(i + 1));
    }
}

TEST_CASE("TripleBuffer: typ bez vychoziho konstruktoru (NonDefault)") {
    util::TripleBuffer<NonDefault> buf(NonDefault{7});
    CHECK(buf.current().value == 7);
    buf.publish(NonDefault{42});
    CHECK(buf.read().value == 42);
    buf.prepareWrite().value = 99;
    buf.commitWrite();
    CHECK(buf.read().value == 99);
}

TEST_CASE("TripleBuffer: wait-free operace nealokuji pamet (0 alokaci)") {
    // Kontrola samotneho pocitadla.
    long probe_allocs = 0;
    {
        AllocationCounter counter;
        // Direct call of the replaceable operator: an optimiser may drop a new/delete pair
        // (new-expression elision), which would leave the probe at 0 in Release builds.
        void* probe = ::operator new(sizeof(int));
        ::operator delete(probe);
        probe_allocs = counter.count();
    }
    CHECK(probe_allocs >= 1);

    struct PodState {
        std::uint64_t seq = 0;
        float gain = 1.0f;
    };

    long allocs = -1;
    {
        AllocationCounter counter;
        util::TripleBuffer<PodState> buf(PodState{0, 0.5f});
        for (std::uint64_t i = 1; i <= 500; ++i) {
            const PodState copy_val{i, 0.75f};
            buf.publish(copy_val);
            (void)buf.hasPending();
            (void)buf.consume();
            (void)buf.current();

            buf.publish(PodState{i + 1000, 0.25f});
            (void)buf.read();

            PodState& w = buf.prepareWrite();
            w.seq = i + 2000;
            w.gain = 1.0f;
            buf.commitWrite();
            (void)buf.read();
        }
        allocs = counter.count();
    }
    CHECK(allocs == 0);
}
