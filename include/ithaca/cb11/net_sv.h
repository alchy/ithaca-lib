// @component cb11_net_sv
// @purpose   L3 fragment: cista C++20 inference dual-encoderu SearchViewNet bez PyTorch a bez I/O.
// @depends   core, cb11_ports
// @thread    any
//
// Enkoduje otazky (encodeQ) a vety + ramce (encodeS) do L2-normalizovanych vektoru [B, outDim].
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

struct SearchViewConfig {
    std::size_t vecDim = 128;
    std::size_t d = 128;
    std::size_t outDim = 192;
    std::size_t layers = 2;
    std::size_t heads = 4;
    std::size_t ff = 256;
    std::size_t probes = 4;
    std::size_t nKinds = 8;
};

struct SearchViewQBatch {
    std::size_t    B = 0;
    std::size_t    L = 0;
    const float*   vec = nullptr;   // [B, L, vecDim]
    const int64_t* upos = nullptr;  // [B, L]
    const int64_t* drel = nullptr;  // [B, L]
    const int64_t* hole = nullptr;  // [B, L]
    const int64_t* seg = nullptr;   // [B, L]
    const float*   idf = nullptr;   // [B, L]
    const uint8_t* mask = nullptr;  // [B, L] (0/1)
};

struct SearchViewSBatch {
    std::size_t    B = 0;
    std::size_t    L = 0;
    const float*   vec = nullptr;   // [B, L, vecDim]
    const int64_t* upos = nullptr;  // [B, L]
    const int64_t* drel = nullptr;  // [B, L]
    const float*   kinds = nullptr; // [B, L, nKinds]
    const int64_t* frame = nullptr; // [B, L]
    const float*   idf = nullptr;   // [B, L]
    const uint8_t* mask = nullptr;  // [B, L] (0/1)
};

class SearchViewNet {
public:
    static ithaca::Result<SearchViewNet> create(const WeightStorePort& weights, const BlasPort& blas);

    const SearchViewConfig& config() const noexcept { return cfg_; }

    // Vypocita L2-normalizovane embeddingy otazek: out[B * outDim].
    ithaca::Status encodeQ(const SearchViewQBatch& batch,
                           float* out,
                           const ExecutorPort* executor = nullptr) const;

    // Vypocita L2-normalizovane embeddingy vet: out[B * outDim].
    ithaca::Status encodeS(const SearchViewSBatch& batch,
                           float* out,
                           const ExecutorPort* executor = nullptr) const;

private:
    struct LinearW {
        const float* w = nullptr;
        const float* b = nullptr;  // muze byt nullptr (napr. res)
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
    struct EncoderLayerW {
        LayerNormW norm1, norm2;
        LinearW    inProj, outProj, linear1, linear2;
    };
    struct AspectPoolW {
        const float* probes = nullptr;  // [probes, d]
        LinearW      proj0, proj3, res;
        LayerNormW   proj1;
    };

    void runEncoderLayer(const EncoderLayerW& layer,
                         std::size_t L,
                         const uint8_t* mask,
                         float* x) const;

    void runAspectPool(const AspectPoolW& pool,
                       std::size_t L,
                       const float* h,
                       const float* rawVec,
                       const float* idf,
                       const uint8_t* mask,
                       float* out) const;

    const BlasPort*  blas_ = nullptr;
    SearchViewConfig cfg_{};

    EmbW upos_, dep_, qHole_, qSeg_, sFrame_;
    LinearW qVec_, qIdf_, sVec_, sKinds_, sIdf_;
    std::vector<EncoderLayerW> qEnc_, sEnc_;
    LayerNormW qLn_, sLn_;
    AspectPoolW qPool_, sPool_;
};

}  // namespace ithaca::cb11
