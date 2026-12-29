// @component util-tests
// @purpose   Testy RtRetireQueue: plna fronta, nullptr, collect, destruktor, MPMC stress, 0 alokaci.
// @depends   util
//
// Tento soubor nahrazuje globalni operator new / delete pocitajici variantou pro overeni, ze
// real-time cesta RtRetireQueue::push() nikdy nealokuje pamet.
#include <doctest.h>

#include <ithaca/util/rt_retire_queue.h>

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <new>
#include <thread>
#include <type_traits>
#include <vector>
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

struct TrackedItem {
    static std::atomic<int> live;
    static std::atomic<int> destroyed;
    static std::atomic<int> corrupted;

    std::uint64_t id = 0;
    std::uint64_t check = 0;

    explicit TrackedItem(std::uint64_t item_id) noexcept
        : id(item_id), check(item_id ^ 0xA5A55A5A12345678ull) {
        live.fetch_add(1, std::memory_order_relaxed);
    }

    ~TrackedItem() noexcept {
        if (check != (id ^ 0xA5A55A5A12345678ull)) {
            corrupted.fetch_add(1, std::memory_order_relaxed);
        }
        live.fetch_sub(1, std::memory_order_relaxed);
        destroyed.fetch_add(1, std::memory_order_relaxed);
    }
};

std::atomic<int> TrackedItem::live{0};
std::atomic<int> TrackedItem::destroyed{0};
std::atomic<int> TrackedItem::corrupted{0};

void resetTrackedCounters() {
    TrackedItem::live.store(0, std::memory_order_relaxed);
    TrackedItem::destroyed.store(0, std::memory_order_relaxed);
    TrackedItem::corrupted.store(0, std::memory_order_relaxed);
}

// Dopredne deklarovany typ: sablonu lze zminit pred uplnou definici, dokud se nevola collect/dtor.
struct ForwardOnly;
using ForwardQueuePtr = ithaca::util::RtRetireQueue<ForwardOnly, 8>*;
static_assert(std::is_pointer_v<ForwardQueuePtr>);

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

using TestQueue = util::RtRetireQueue<TrackedItem, 8>;
static_assert(TestQueue::capacity() == 8);
static_assert(!std::is_copy_constructible_v<TestQueue>);
static_assert(!std::is_copy_assignable_v<TestQueue>);
static_assert(!std::is_move_constructible_v<TestQueue>);
static_assert(!std::is_move_assignable_v<TestQueue>);
static_assert(std::is_nothrow_default_constructible_v<TestQueue>);
static_assert(std::is_nothrow_destructible_v<TestQueue>);
static_assert(noexcept(std::declval<TestQueue&>().push(nullptr)));
static_assert(noexcept(std::declval<TestQueue&>().collect()));

TEST_CASE("RtRetireQueue: plna fronta (N+1 vrati false a nemaze) a presny pocet z collect") {
    resetTrackedCounters();
    util::RtRetireQueue<TrackedItem, 4> queue;
    CHECK(queue.capacity() == 4u);
    CHECK(queue.collect() == 0u);

    for (std::uint64_t i = 0; i < 4; ++i) {
        CHECK(queue.push(new TrackedItem(i)));
    }
    CHECK(TrackedItem::live.load() == 4);
    CHECK(TrackedItem::destroyed.load() == 0);

    // N+1 musi vratit false a nesmi objekt smazat (vlastnictvi zustava volajicimu).
    TrackedItem* overflow = new TrackedItem(99);
    CHECK_FALSE(queue.push(overflow));
    CHECK(TrackedItem::live.load() == 5);
    CHECK(TrackedItem::destroyed.load() == 0);
    delete overflow;
    CHECK(TrackedItem::live.load() == 4);
    CHECK(TrackedItem::destroyed.load() == 1);

    // collect() uvolni prave N objektu a dalsi volani vrati 0.
    CHECK(queue.collect() == 4u);
    CHECK(TrackedItem::live.load() == 0);
    CHECK(TrackedItem::destroyed.load() == 5);
    CHECK(queue.collect() == 0u);

    // Po uvolneni lze frontu znovu pouzit.
    CHECK(queue.push(new TrackedItem(100)));
    CHECK(queue.collect() == 1u);
    CHECK(TrackedItem::live.load() == 0);
    CHECK(TrackedItem::corrupted.load() == 0);
}

TEST_CASE("RtRetireQueue: push(nullptr) nezabira slot ani na plne fronte") {
    resetTrackedCounters();
    util::RtRetireQueue<TrackedItem, 2> queue;

    CHECK(queue.push(nullptr));
    CHECK(queue.collect() == 0u);

    CHECK(queue.push(new TrackedItem(1)));
    CHECK(queue.push(new TrackedItem(2)));
    // I kdyz je fronta plna, push(nullptr) vraci true a nenici stavajici polozky.
    CHECK(queue.push(nullptr));
    CHECK(queue.collect() == 2u);
    CHECK(TrackedItem::live.load() == 0);
    CHECK(TrackedItem::corrupted.load() == 0);
}

TEST_CASE("RtRetireQueue: destruktor uvolni vsechny nevyzvednute ukazatele") {
    resetTrackedCounters();
    {
        util::RtRetireQueue<TrackedItem, 6> queue;
        CHECK(queue.push(new TrackedItem(10)));
        CHECK(queue.push(new TrackedItem(20)));
        CHECK(queue.push(new TrackedItem(30)));
        CHECK(TrackedItem::live.load() == 3);
    }
    CHECK(TrackedItem::live.load() == 0);
    CHECK(TrackedItem::destroyed.load() == 3);
    CHECK(TrackedItem::corrupted.load() == 0);
}

TEST_CASE("RtRetireQueue: MPMC stress (4 producenti + 2 konzumenti)") {
    resetTrackedCounters();
    constexpr int kProducers = 4;
    constexpr int kConsumers = 2;
    constexpr int kPerProducer = 5000;
    constexpr std::size_t kTotal = static_cast<std::size_t>(kProducers * kPerProducer);

    util::RtRetireQueue<TrackedItem, 64> queue;
    std::atomic<int> active_producers{kProducers};
    std::atomic<std::size_t> total_collected{0};

    std::vector<std::thread> consumers;
    consumers.reserve(kConsumers);
    for (int c = 0; c < kConsumers; ++c) {
        consumers.emplace_back([&] {
            while (active_producers.load(std::memory_order_acquire) > 0) {
                const std::size_t n = queue.collect();
                if (n > 0) {
                    total_collected.fetch_add(n, std::memory_order_relaxed);
                } else {
                    std::this_thread::yield();
                }
            }
            total_collected.fetch_add(queue.collect(), std::memory_order_relaxed);
        });
    }

    std::vector<std::thread> producers;
    producers.reserve(kProducers);
    for (int p = 0; p < kProducers; ++p) {
        producers.emplace_back([&, p] {
            for (int i = 0; i < kPerProducer; ++i) {
                const std::uint64_t id = static_cast<std::uint64_t>(p) * 100000ull + static_cast<std::uint64_t>(i);
                auto* item = new TrackedItem(id);
                while (!queue.push(item)) {
                    std::this_thread::yield();
                }
            }
            active_producers.fetch_sub(1, std::memory_order_release);
        });
    }

    for (std::thread& t : producers) t.join();
    for (std::thread& t : consumers) t.join();

    total_collected.fetch_add(queue.collect(), std::memory_order_relaxed);
    CHECK(total_collected.load() == kTotal);
    CHECK(TrackedItem::destroyed.load() == static_cast<int>(kTotal));
    CHECK(TrackedItem::live.load() == 0);
    CHECK(TrackedItem::corrupted.load() == 0);
}

TEST_CASE("RtRetireQueue: push() nealokuje pamet (0 alokaci)") {
    resetTrackedCounters();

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

    constexpr std::size_t kCap = 16;
    std::vector<TrackedItem*> items;
    items.reserve(kCap + 1);
    for (std::size_t i = 0; i < kCap + 1; ++i) {
        items.push_back(new TrackedItem(static_cast<std::uint64_t>(i)));
    }

    util::RtRetireQueue<TrackedItem, kCap> queue;
    bool overflow_result = true;
    long push_allocs = -1;
    {
        AllocationCounter counter;
        (void)queue.push(nullptr);
        for (std::size_t i = 0; i < kCap; ++i) {
            (void)queue.push(items[i]);
        }
        overflow_result = queue.push(items[kCap]);
        (void)queue.push(nullptr);
        push_allocs = counter.count();
    }
    CHECK(push_allocs == 0);
    CHECK_FALSE(overflow_result);
    delete items[kCap];
    CHECK(queue.collect() == kCap);
    CHECK(TrackedItem::live.load() == 0);
}
