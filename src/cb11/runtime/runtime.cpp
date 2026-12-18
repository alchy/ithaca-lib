// @component cb11_runtime
// @purpose   Implementace MmapWeightStore, MemoryWeightStore, MemoryIndexStorage a ExecutorPort adapteru.
// @depends   -
// @thread    any
#include <ithaca/cb11/runtime.h>

#include <algorithm>
#include <atomic>
#include <fstream>
#include <thread>

#if !defined(_WIN32)
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace ithaca::cb11 {

// --- MemoryWeightStore -----------------------------------------------------------------------

ithaca::Result<std::unique_ptr<MemoryWeightStore>> MemoryWeightStore::fromBytes(
    std::vector<std::byte> bytes, bool verifySha256) {
    auto store = std::unique_ptr<MemoryWeightStore>(new MemoryWeightStore());
    store->storage_ = std::move(bytes);
    auto parsed = Cb11BinView::parse(std::span<const std::byte>(store->storage_), verifySha256);
    if (!parsed.ok()) return parsed.error();
    store->view_ = parsed.take();
    return store;
}

// --- MmapWeightStore -------------------------------------------------------------------------

MmapWeightStore::~MmapWeightStore() {
#if !defined(_WIN32)
    if (mappedPtr_ != nullptr && mappedPtr_ != MAP_FAILED) {
        ::munmap(mappedPtr_, mappedSize_);
        mappedPtr_ = nullptr;
        mappedSize_ = 0;
    }
#endif
}

ithaca::Result<std::unique_ptr<MmapWeightStore>> MmapWeightStore::open(
    const std::filesystem::path& path, bool verifySha256) {
    auto store = std::unique_ptr<MmapWeightStore>(new MmapWeightStore());
#if !defined(_WIN32)
    const int fd = ::open(path.c_str(), O_RDONLY);
    if (fd < 0) {
        return ithaca::makeError(ithaca::ErrorCode::NotFound, "MmapWeightStore: cannot open " + path.string());
    }
    struct stat st{};
    if (::fstat(fd, &st) != 0 || st.st_size <= 0) {
        ::close(fd);
        return ithaca::makeError(ithaca::ErrorCode::Io, "MmapWeightStore: empty or unreadable file " + path.string());
    }
    const std::size_t sz = static_cast<std::size_t>(st.st_size);
    void* ptr = ::mmap(nullptr, sz, PROT_READ, MAP_PRIVATE, fd, 0);
    ::close(fd);
    if (ptr == MAP_FAILED) {
        return ithaca::makeError(ithaca::ErrorCode::Io, "MmapWeightStore: mmap failed for " + path.string());
    }
    store->mappedPtr_ = ptr;
    store->mappedSize_ = sz;
    auto parsed = Cb11BinView::parse(
        std::span<const std::byte>(static_cast<const std::byte*>(ptr), sz), verifySha256);
    if (!parsed.ok()) return parsed.error();
    store->view_ = parsed.take();
    return store;
#else
    std::ifstream ifs(path, std::ios::binary | std::ios::ate);
    if (!ifs) {
        return ithaca::makeError(ithaca::ErrorCode::NotFound, "MmapWeightStore: cannot open " + path.string());
    }
    const auto sz = static_cast<std::size_t>(ifs.tellg());
    ifs.seekg(0, std::ios::beg);
    store->fallbackStorage_.resize(sz);
    if (!ifs.read(reinterpret_cast<char*>(store->fallbackStorage_.data()), static_cast<std::streamsize>(sz))) {
        return ithaca::makeError(ithaca::ErrorCode::Io, "MmapWeightStore: read failed for " + path.string());
    }
    auto parsed = Cb11BinView::parse(std::span<const std::byte>(store->fallbackStorage_), verifySha256);
    if (!parsed.ok()) return parsed.error();
    store->view_ = parsed.take();
    return store;
#endif
}

// --- MemoryIndexStorage ----------------------------------------------------------------------

ithaca::Result<std::vector<uint8_t>> MemoryIndexStorage::get(std::string_view key) const {
    std::lock_guard<std::mutex> lock(mutex_);
    const auto it = store_.find(std::string(key));
    if (it == store_.end()) {
        return ithaca::makeError(ithaca::ErrorCode::NotFound, "MemoryIndexStorage: key not found");
    }
    return it->second;
}

ithaca::Status MemoryIndexStorage::put(std::string_view key, std::span<const uint8_t> value) {
    std::lock_guard<std::mutex> lock(mutex_);
    store_[std::string(key)] = std::vector<uint8_t>(value.begin(), value.end());
    return ithaca::okStatus();
}

ithaca::Status MemoryIndexStorage::remove(std::string_view key) {
    std::lock_guard<std::mutex> lock(mutex_);
    store_.erase(std::string(key));
    return ithaca::okStatus();
}

std::size_t MemoryIndexStorage::count() const noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    return store_.size();
}

// --- Executors -------------------------------------------------------------------------------

void InlineExecutor::parallelFor(std::size_t count, const std::function<void(std::size_t)>& fn) const {
    for (std::size_t i = 0; i < count; ++i) fn(i);
}

ThreadPoolExecutor::ThreadPoolExecutor(std::size_t threads) {
    if (threads == 0) {
        const unsigned hw = std::thread::hardware_concurrency();
        workers_ = hw > 0 ? static_cast<std::size_t>(hw) : 1u;
    } else {
        workers_ = threads;
    }
}

void ThreadPoolExecutor::parallelFor(std::size_t count, const std::function<void(std::size_t)>& fn) const {
    if (count == 0) return;
    if (workers_ <= 1 || count == 1) {
        for (std::size_t i = 0; i < count; ++i) fn(i);
        return;
    }
    const std::size_t nThreads = std::min(workers_, count);
    std::atomic<std::size_t> next{0};
    std::vector<std::thread> threads;
    threads.reserve(nThreads - 1);
    auto worker = [&]() {
        while (true) {
            const std::size_t idx = next.fetch_add(1, std::memory_order_relaxed);
            if (idx >= count) break;
            fn(idx);
        }
    };
    for (std::size_t t = 1; t < nThreads; ++t) threads.emplace_back(worker);
    worker();
    for (auto& th : threads) th.join();
}

}  // namespace ithaca::cb11
