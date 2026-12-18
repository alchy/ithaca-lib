// @component cb11_net_kg2
// @purpose   L3 fragment: cista C++20 inference neuronove site Kg2Net bez PyTorch a bez I/O.
// @depends   core, cb11_ports
// @thread    any
//
// Site v L3 cte vahy vyhradne pres WeightStorePort a pocita pres BlasPort.
// Parita vuci PyTorch referenci: max |delta| < 1e-6 (FP32).
#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include <ithaca/cb11/ports/blas_port.h>
#include <ithaca/cb11/ports/executor_port.h>
#include <ithaca/cb11/ports/weight_store_port.h>
#include <ithaca/core/result.h>

namespace ithaca::cb11 {

// Konfigurace modelu nactena z hlavicky .cb11bin.
struct Kg2NetConfig {
    std::size_t d = 96;
    std::size_t heads = 4;
    std::size_t qLayers = 2;
    std::size_t kLayers = 2;
    std::size_t topLayers = 2;
    std::size_t nMatch = 9;
    std::size_t nSent = 6;
    std::size_t nKinds = 8;
    bool        ablateTables = false;
};

// Zero-copy vstupni davka pro Kg2Net::forward (vsechna pole C-contiguous).
struct Kg2BatchView {
    std::size_t B = 0;   // pocet otazek v davce
    std::size_t nq = 0;  // delka otazky (tokenu)
    std::size_t S = 0;   // pocet kandidatskych vet na otazku
    std::size_t L = 0;   // delka vety (tokenu)
    std::size_t nf = 0;  // pocet morfologickych rysu na token

    const int64_t* qUpos = nullptr;    // [B, nq]
    const int64_t* qDrel = nullptr;    // [B, nq]
    const int64_t* qSub = nullptr;     // [B, nq]
    const int64_t* qFeats = nullptr;   // [B, nq, nf]
    const int64_t* qDepth = nullptr;   // [B, nq]
    const float*   qKinds = nullptr;   // [B, nq, nKinds]
    const int64_t* qHole = nullptr;    // [B, nq]
    const int64_t* qWhrel = nullptr;   // [B, nq]
    const int64_t* qRel = nullptr;     // [B, nq, nq]
    const uint8_t* qMask = nullptr;    // [B, nq] (0/1)

    const int64_t* kUpos = nullptr;    // [B, S, L]
    const int64_t* kDrel = nullptr;    // [B, S, L]
    const int64_t* kSub = nullptr;     // [B, S, L]
    const int64_t* kFeats = nullptr;   // [B, S, L, nf]
    const int64_t* kDepth = nullptr;   // [B, S, L]
    const float*   kKinds = nullptr;   // [B, S, L, nKinds]
    const int64_t* kRank = nullptr;    // [B, S, L]
    const int64_t* kPos = nullptr;     // [B, S, L]
    const int64_t* kTopic = nullptr;   // [B, S, L]
    const int64_t* kRel = nullptr;     // [B, S, L, L]
    const uint8_t* kMask = nullptr;    // [B, S, L] (0/1)
    const uint8_t* kAnswer = nullptr;  // [B, S, L] (0/1)
    const float*   kSentNum = nullptr; // [B, S, L, nSent]

    const float*   match = nullptr;    // [B, nq, S*L, nMatch]
};

// Nemodifikovatelny spustitelny graf Kg2Net navazany na WeightStorePort.
// Pozor: WeightStorePort musi zit po celou dobu zivota Kg2Net.
class Kg2Net {
public:
    static ithaca::Result<Kg2Net> create(const WeightStorePort& weights, const BlasPort& blas);

    const Kg2NetConfig& config() const noexcept { return cfg_; }

    // Vypocita logity nad vsemi uzly `outNodeLogits[B * S * L]` a NONE logity `outNoneLogits[B]`.
    // Volitelny `executor` (muze byt nullptr) paralelizuje zpracovani polozek davky B.
    ithaca::Status forward(const Kg2BatchView& batch,
                           float* outNodeLogits,
                           float* outNoneLogits,
                           const ExecutorPort* executor = nullptr) const;

private:
    struct LinearW {
        const float* w = nullptr;
        const float* b = nullptr;
        std::size_t  outDim = 0;
        std::size_t  inDim = 0;
    };
    struct LayerNormW {
        const float* w = nullptr;
        const float* b = nullptr;
    };
    struct EmbW {
        const float* w = nullptr;
        std::size_t  rows = 0;
        std::size_t  dim = 0;
    };
    struct TreeLayerW {
        LayerNormW ln1, ln2;
        LinearW    qkv, out, ff0, ff2;
        EmbW       rel;
    };
    struct CrossLayerW {
        LayerNormW   lnq, lnk;
        LinearW      q, kv, bias, out, summary;
        const float* nullK = nullptr;  // [heads, 1, dk]
        const float* nullV = nullptr;  // [heads, 1, dk]
    };

    void runTreeLayer(const TreeLayerW& layer,
                      std::size_t N,
                      const int64_t* rel,
                      const uint8_t* mask,
                      float* x) const;

    void runCrossLayer(const CrossLayerW& layer,
                       std::size_t Nk,
                       std::size_t Nq,
                       const float* qx,
                       const float* match,
                       const uint8_t* qMask,
                       float* kx) const;

    void forwardSingle(const Kg2BatchView& batch,
                       std::size_t bIdx,
                       float* outNodeLogits,
                       float* outNoneLogit) const;

    const BlasPort* blas_ = nullptr;
    Kg2NetConfig    cfg_{};

    EmbW       upos_, dep_, sub_, feats_, depth_, hole_, whrel_, rank_, pos_, topic_;
    LinearW    kinds_, sentNum_;
    std::vector<TreeLayerW> qEnc_, kEnc_, kTop_;
    CrossLayerW cross_;
    LayerNormW  ln_;
    LinearW     score0_, score2_, none0_, none2_;
};

}  // namespace ithaca::cb11
