// @component cb11_runtime
// @purpose   L4/L5 fragment: konkretni adaptery pro WeightStorePort, IndexStoragePort a ExecutorPort.
// @depends   core, cb11_ports, cb11_weights
// @thread    any
//
// Tato vrstva je jedine misto, ktere sahne na OS (mmap/soubor, vlakna).
// Ciste jadro L1-L3 zustava zcela nezavisle na OS a I/O.
// Junior vyvojar muze pridat vlastni adapter (napr. SQLiteIndexStorage nebo VfsWeightStore)
// pouhou implementaci portu v include/ithaca/cb11/ports/.
#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <mutex>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include <ithaca/cb11/ports/executor_port.h>
#include <ithaca/cb11/ports/index_storage_port.h>
#include <ithaca/cb11/ports/weight_store_port.h>
#include <ithaca/cb11/weights.h>
#include <ithaca/core/result.h>

namespace ithaca::cb11 {

// --- Adaptery WeightStorePort ----------------------------------------------------------------

// Vlastni kopii bajtu .cb11bin v RAM (zadny pristup na disk; idealni pro testy a embedded data).
class MemoryWeightStore final : public WeightStorePort {
public:
    static ithaca::Result<std::unique_ptr<MemoryWeightStore>> fromBytes(std::vector<std::byte> bytes,
                                                                        bool verifySha256 = true);

    ModelKind modelKind() const noexcept override { return view_.modelKind(); }
    std::string_view configJson() const noexcept override { return view_.configJson(); }
    bool hasTensor(std::string_view name) const noexcept override { return view_.hasTensor(name); }
    ithaca::Result<TensorView> tensor(std::string_view name) const override { return view_.tensor(name); }
    std::vector<std::string> tensorNames() const override { return view_.tensorNames(); }

private:
    std::vector<std::byte> storage_;
    Cb11BinView            view_;
};

// Zero-copy mmap adapter nad souborem .cb11bin (POSIX mmap, na Windows cteni do RAM).
class MmapWeightStore final : public WeightStorePort {
public:
    ~MmapWeightStore() override;
    MmapWeightStore(const MmapWeightStore&) = delete;
    MmapWeightStore& operator=(const MmapWeightStore&) = delete;

    static ithaca::Result<std::unique_ptr<MmapWeightStore>> open(const std::filesystem::path& path,
                                                                 bool verifySha256 = true);

    ModelKind modelKind() const noexcept override { return view_.modelKind(); }
    std::string_view configJson() const noexcept override { return view_.configJson(); }
    bool hasTensor(std::string_view name) const noexcept override { return view_.hasTensor(name); }
    ithaca::Result<TensorView> tensor(std::string_view name) const override { return view_.tensor(name); }
    std::vector<std::string> tensorNames() const override { return view_.tensorNames(); }

private:
    MmapWeightStore() = default;
    void*                  mappedPtr_ = nullptr;
    std::size_t            mappedSize_ = 0;
    std::vector<std::byte> fallbackStorage_;
    Cb11BinView            view_;
};

// --- Adaptery IndexStoragePort ---------------------------------------------------------------

// Referencni pametovy adapter IndexStoragePort (thread-safe, zero-I/O, pro testy a prototypovani).
class MemoryIndexStorage final : public IndexStoragePort {
public:
    const char* backendName() const noexcept override { return "memory"; }

    ithaca::Result<std::vector<uint8_t>> get(std::string_view key) const override;
    ithaca::Status put(std::string_view key, std::span<const uint8_t> value) override;
    ithaca::Status remove(std::string_view key) override;
    std::size_t count() const noexcept override;
    ithaca::Status sync() override { return ithaca::okStatus(); }

private:
    mutable std::mutex                                mutex_;
    std::unordered_map<std::string, std::vector<uint8_t>> store_;
};

// --- Adaptery ExecutorPort -------------------------------------------------------------------

// Deterministicky jednovlaknovy exekutor (nulova rezie, vychozi v testech).
class InlineExecutor final : public ExecutorPort {
public:
    const char* name() const noexcept override { return "inline"; }
    std::size_t workerCount() const noexcept override { return 1; }
    void parallelFor(std::size_t count, const std::function<void(std::size_t)>& fn) const override;
};

// Paralelni exekutor nad std::thread pro nezavisle polozky davky (threads == 0 => hardware_concurrency).
class ThreadPoolExecutor final : public ExecutorPort {
public:
    explicit ThreadPoolExecutor(std::size_t threads = 0);

    const char* name() const noexcept override { return "thread_pool"; }
    std::size_t workerCount() const noexcept override { return workers_; }
    void parallelFor(std::size_t count, const std::function<void(std::size_t)>& fn) const override;

private:
    std::size_t workers_ = 1;
};

}  // namespace ithaca::cb11
