// @component cb11_ports
// @purpose   Abstraktni port pro cteni vah neuronovych siti (zero-copy mmap, RAM, vlastni uloziste).
// @depends   core
// @thread    any
//
// Site v L3 (cb11_net_kg2, cb11_net_sv) nikdy neotviraji soubory primo.
// Dostavaji WeightStorePort, ktery muze byt implementovan jako:
//   - MemoryWeightStore (in-memory buffer pro testy nebo embedded zdroje),
//   - MmapWeightStore   (zero-copy mmap souboru .cb11bin),
//   - vlastni adapter   (napr. SQLite blob, sifrovany VFS nebo sitovy cache).
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <ithaca/core/result.h>

namespace ithaca::cb11 {

// Druh modelu ulozeneho v .cb11bin (odpovida scripts/export_cb11bin.py).
enum class ModelKind : uint32_t {
    Unknown       = 0,
    Kg2Net        = 1,
    SearchViewNet = 2,
    AstNet        = 3,
};

// Nemodifikovatelny pohled na jeden FP32 tenzor v pameti (vlastnikem dat je WeightStorePort).
struct TensorView {
    std::string_view       name;
    std::vector<int64_t>   shape;
    std::span<const float> data;

    std::size_t numel() const noexcept { return data.size(); }
    std::size_t ndim() const noexcept { return shape.size(); }
};

// Rozhrani pro pristup k vaham a metadatove konfiguraci modelu.
class WeightStorePort {
public:
    virtual ~WeightStorePort() = default;

    // Druh modelu (Kg2Net, SearchViewNet, ...).
    virtual ModelKind modelKind() const noexcept = 0;

    // Puvodni JSON sekce "config" z hlavicky .cb11bin (UTF-8 retezec).
    virtual std::string_view configJson() const noexcept = 0;

    // Overi, zda tenzor daneho jmena existuje.
    virtual bool hasTensor(std::string_view name) const noexcept = 0;

    // Vrati nemodifikovatelny pohled na FP32 tenzor nebo ErrorCode::NotFound.
    virtual ithaca::Result<TensorView> tensor(std::string_view name) const = 0;

    // Seznam jmen vsech tenzoru (pro diagnostiku a testy).
    virtual std::vector<std::string> tensorNames() const = 0;
};

}  // namespace ithaca::cb11
