// @component cb11_weights
// @purpose   L1 fragment: cisty zero-I/O parser formatu .cb11bin (64B zarovnani + overeni SHA-256).
// @depends   core, cb11_ports
// @thread    any
//
// Pracuje vyhradne nad std::span<const std::byte>, takze neprovadi zadne I/O.
// Vlastni buffer muze pochazet z mmap (MmapWeightStore), z pameti (MemoryWeightStore)
// nebo z libovolneho jineho uloziste.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include <ithaca/cb11/ports/weight_store_port.h>
#include <ithaca/core/result.h>

namespace ithaca::cb11 {

inline constexpr uint32_t kCb11BinVersion = 1;
inline constexpr std::size_t kCb11BinHeaderSize = 64;
inline constexpr std::size_t kCb11BinAlignment = 64;

// Samostatny SHA-256 (FIPS 180-4) pro overeni integrity datove sekce .cb11bin bez zavislosti na mbedTLS.
std::array<uint8_t, 32> sha256(std::span<const uint8_t> data) noexcept;

// Zero-copy pohled na overeny binarni blok .cb11bin v pameti (implementuje WeightStorePort).
// Pozor: volajici musi udrzet podkladovy pametovy buffer nazivu po celou dobu zivota Cb11BinView.
class Cb11BinView final : public WeightStorePort {
public:
    // Parsuje a overi hlavicku, SHA-256 datove casti a vsechny tenzory (zarovnani 64B, meze).
    static ithaca::Result<Cb11BinView> parse(std::span<const std::byte> buffer, bool verifySha256 = true);

    ModelKind modelKind() const noexcept override { return modelKind_; }
    std::string_view configJson() const noexcept override { return configJson_; }
    bool hasTensor(std::string_view name) const noexcept override;
    ithaca::Result<TensorView> tensor(std::string_view name) const override;
    std::vector<std::string> tensorNames() const override;

    std::size_t tensorCount() const noexcept { return entries_.size(); }
    const std::array<uint8_t, 32>& dataSha256() const noexcept { return dataSha256_; }

private:
    struct Entry {
        std::string          name;
        std::vector<int64_t> shape;
        const float*         ptr = nullptr;
        std::size_t          numel = 0;
    };

    ModelKind                                    modelKind_ = ModelKind::Unknown;
    std::string                                  configJson_;
    std::array<uint8_t, 32>                      dataSha256_{};
    std::vector<Entry>                           entries_;
    std::unordered_map<std::string, std::size_t> indexByName_;
};

}  // namespace ithaca::cb11
