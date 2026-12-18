// @component cb11_net_sv
// @purpose   Implementace ciste C++20 inference SearchViewNet (TransformerEncoder + AspectPool).
// @depends   cb11_blas
// @thread    any
#include <ithaca/cb11/net_sv.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>
#include <string>

#include <ithaca/cb11/blas.h>
#include <nlohmann/json.hpp>

namespace ithaca::cb11 {

namespace {

constexpr float kLayerNormEps = 1e-5f;
constexpr float kPoolNegMask = -1e4f;

inline void addEmbRow(const float* table, std::size_t rows, std::size_t dim,
                      int64_t idx, float* dst) noexcept {
    if (idx < 0 || static_cast<std::size_t>(idx) >= rows) return;
    const float* src = table + static_cast<std::size_t>(idx) * dim;
    for (std::size_t j = 0; j < dim; ++j) dst[j] += src[j];
}

}  // namespace

ithaca::Result<SearchViewNet> SearchViewNet::create(const WeightStorePort& weights, const BlasPort& blas) {
    if (weights.modelKind() != ModelKind::SearchViewNet && weights.modelKind() != ModelKind::Unknown) {
        return ithaca::makeError(ithaca::ErrorCode::InvalidArgument,
                                 "SearchViewNet: weight store is not a SearchViewNet model");
    }

    const auto cfgJson = nlohmann::json::parse(weights.configJson().begin(), weights.configJson().end(),
                                               nullptr, /*allow_exceptions=*/false);
    if (cfgJson.is_discarded() || !cfgJson.is_object()) {
        return ithaca::makeError(ithaca::ErrorCode::Format, "SearchViewNet: invalid config JSON");
    }

    SearchViewNet net;
    net.blas_ = &blas;
    net.cfg_.vecDim = cfgJson.value("vec_dim", std::size_t{128});
    net.cfg_.d      = cfgJson.value("d", std::size_t{128});
    net.cfg_.outDim = cfgJson.value("out_dim", std::size_t{192});
    net.cfg_.layers = cfgJson.value("layers", std::size_t{2});
    net.cfg_.heads  = cfgJson.value("heads", std::size_t{4});
    net.cfg_.ff     = cfgJson.value("ff", std::size_t{256});
    net.cfg_.probes = cfgJson.value("probes", std::size_t{4});

    if (net.cfg_.d == 0 || net.cfg_.heads == 0 || (net.cfg_.d % net.cfg_.heads) != 0) {
        return ithaca::makeError(ithaca::ErrorCode::Format, "SearchViewNet: d must be divisible by heads");
    }

    auto loadEmb = [&](const std::string& name, EmbW& out) -> ithaca::Status {
        auto r = weights.tensor(name);
        if (!r.ok()) return r.error();
        const auto& tv = r.value();
        if (tv.shape.size() != 2) {
            return ithaca::makeError(ithaca::ErrorCode::Format, "SearchViewNet: embedding " + name + " must be 2D");
        }
        out.w = tv.data.data();
        out.rows = static_cast<std::size_t>(tv.shape[0]);
        out.dim = static_cast<std::size_t>(tv.shape[1]);
        return ithaca::okStatus();
    };

    auto loadLinear = [&](const std::string& wName, const std::string& bName, LinearW& out) -> ithaca::Status {
        auto rw = weights.tensor(wName);
        if (!rw.ok()) return rw.error();
        const auto& tw = rw.value();
        if (tw.shape.size() != 2) {
            return ithaca::makeError(ithaca::ErrorCode::Format, "SearchViewNet: linear " + wName + " must be 2D");
        }
        out.w = tw.data.data();
        out.outDim = static_cast<std::size_t>(tw.shape[0]);
        out.inDim = static_cast<std::size_t>(tw.shape[1]);
        if (!bName.empty()) {
            auto rb = weights.tensor(bName);
            if (!rb.ok()) return rb.error();
            out.b = rb.value().data.data();
        } else {
            out.b = nullptr;
        }
        return ithaca::okStatus();
    };

    auto loadLn = [&](const std::string& prefix, LayerNormW& out) -> ithaca::Status {
        auto rw = weights.tensor(prefix + ".weight");
        if (!rw.ok()) return rw.error();
        auto rb = weights.tensor(prefix + ".bias");
        if (!rb.ok()) return rb.error();
        out.w = rw.value().data.data();
        out.b = rb.value().data.data();
        return ithaca::okStatus();
    };

    auto loadEncLayer = [&](const std::string& prefix, EncoderLayerW& out) -> ithaca::Status {
        if (auto s = loadLn(prefix + ".norm1", out.norm1); !s.ok()) return s;
        if (auto s = loadLn(prefix + ".norm2", out.norm2); !s.ok()) return s;
        if (auto s = loadLinear(prefix + ".self_attn.in_proj_weight",
                                prefix + ".self_attn.in_proj_bias", out.inProj); !s.ok()) return s;
        if (auto s = loadLinear(prefix + ".self_attn.out_proj.weight",
                                prefix + ".self_attn.out_proj.bias", out.outProj); !s.ok()) return s;
        if (auto s = loadLinear(prefix + ".linear1.weight", prefix + ".linear1.bias", out.linear1); !s.ok()) return s;
        if (auto s = loadLinear(prefix + ".linear2.weight", prefix + ".linear2.bias", out.linear2); !s.ok()) return s;
        return ithaca::okStatus();
    };

    auto loadPool = [&](const std::string& prefix, AspectPoolW& out) -> ithaca::Status {
        auto rp = weights.tensor(prefix + ".probes");
        if (!rp.ok()) return rp.error();
        out.probes = rp.value().data.data();
        if (auto s = loadLinear(prefix + ".proj.0.weight", prefix + ".proj.0.bias", out.proj0); !s.ok()) return s;
        if (auto s = loadLn(prefix + ".proj.1", out.proj1); !s.ok()) return s;
        if (auto s = loadLinear(prefix + ".proj.3.weight", prefix + ".proj.3.bias", out.proj3); !s.ok()) return s;
        if (auto s = loadLinear(prefix + ".res.weight", "", out.res); !s.ok()) return s;
        return ithaca::okStatus();
    };

    if (auto s = loadEmb("upos.weight", net.upos_); !s.ok()) return s;
    if (auto s = loadEmb("dep.weight", net.dep_); !s.ok()) return s;
    if (auto s = loadEmb("q_hole.weight", net.qHole_); !s.ok()) return s;
    if (auto s = loadEmb("q_seg.weight", net.qSeg_); !s.ok()) return s;
    if (auto s = loadEmb("s_frame.weight", net.sFrame_); !s.ok()) return s;

    if (auto s = loadLinear("q_vec.weight", "q_vec.bias", net.qVec_); !s.ok()) return s;
    if (auto s = loadLinear("q_idf.weight", "q_idf.bias", net.qIdf_); !s.ok()) return s;
    if (auto s = loadLinear("s_vec.weight", "s_vec.bias", net.sVec_); !s.ok()) return s;
    if (auto s = loadLinear("s_kinds.weight", "s_kinds.bias", net.sKinds_); !s.ok()) return s;
    if (auto s = loadLinear("s_idf.weight", "s_idf.bias", net.sIdf_); !s.ok()) return s;
    net.cfg_.nKinds = net.sKinds_.inDim;

    net.qEnc_.resize(net.cfg_.layers);
    net.sEnc_.resize(net.cfg_.layers);
    for (std::size_t i = 0; i < net.cfg_.layers; ++i) {
        if (auto s = loadEncLayer("q_enc.layers." + std::to_string(i), net.qEnc_[i]); !s.ok()) return s;
        if (auto s = loadEncLayer("s_enc.layers." + std::to_string(i), net.sEnc_[i]); !s.ok()) return s;
    }

    if (auto s = loadLn("q_ln", net.qLn_); !s.ok()) return s;
    if (auto s = loadLn("s_ln", net.sLn_); !s.ok()) return s;
    if (auto s = loadPool("q_pool", net.qPool_); !s.ok()) return s;
    if (auto s = loadPool("s_pool", net.sPool_); !s.ok()) return s;

    return net;
}

void SearchViewNet::runEncoderLayer(const EncoderLayerW& layer,
                                    std::size_t L,
                                    const uint8_t* mask,
                                    float* x) const {
    const std::size_t D = cfg_.d;
    const std::size_t H = cfg_.heads;
    const std::size_t dk = D / H;
    const float invSqrtDk = 1.0f / std::sqrt(static_cast<float>(dk));
    const float negInf = -std::numeric_limits<float>::infinity();

    std::vector<float> normBuf(L * D);
    layerNorm(x, L, D, layer.norm1.w, layer.norm1.b, kLayerNormEps, normBuf.data());

    std::vector<float> qkv(L * 3 * D);
    linear(*blas_, normBuf.data(), L, D, layer.inProj.w, 3 * D, layer.inProj.b, qkv.data());

    std::vector<float> attOut(L * D, 0.0f);
    std::vector<float> logits(L * L);

    for (std::size_t h = 0; h < H; ++h) {
        const std::size_t hOff = h * dk;
        for (std::size_t i = 0; i < L; ++i) {
            const float* qi = qkv.data() + i * 3 * D + hOff;
            for (std::size_t j = 0; j < L; ++j) {
                if (mask[j] == 0u) {
                    logits[i * L + j] = negInf;
                } else {
                    const float* kj = qkv.data() + j * 3 * D + D + hOff;
                    float dot = 0.0f;
                    for (std::size_t k = 0; k < dk; ++k) dot += qi[k] * kj[k];
                    logits[i * L + j] = dot * invSqrtDk;
                }
            }
        }
        softmaxRowsInplace(logits.data(), L, L);
        for (std::size_t i = 0; i < L; ++i) {
            float* dst = attOut.data() + i * D + hOff;
            for (std::size_t j = 0; j < L; ++j) {
                const float w = logits[i * L + j];
                const float* vj = qkv.data() + j * 3 * D + 2 * D + hOff;
                for (std::size_t k = 0; k < dk; ++k) dst[k] += w * vj[k];
            }
        }
    }

    std::vector<float> projOut(L * D);
    linear(*blas_, attOut.data(), L, D, layer.outProj.w, D, layer.outProj.b, projOut.data());
    for (std::size_t i = 0; i < L * D; ++i) x[i] += projOut[i];

    layerNorm(x, L, D, layer.norm2.w, layer.norm2.b, kLayerNormEps, normBuf.data());
    std::vector<float> ffMid(L * layer.linear1.outDim);
    linear(*blas_, normBuf.data(), L, D, layer.linear1.w, layer.linear1.outDim, layer.linear1.b, ffMid.data());
    geluInplace(ffMid.data(), ffMid.size());
    linear(*blas_, ffMid.data(), L, layer.linear1.outDim, layer.linear2.w, D, layer.linear2.b, projOut.data());
    for (std::size_t i = 0; i < L * D; ++i) x[i] += projOut[i];
}

void SearchViewNet::runAspectPool(const AspectPoolW& pool,
                                  std::size_t L,
                                  const float* h,
                                  const float* rawVec,
                                  const float* idf,
                                  const uint8_t* mask,
                                  float* out) const {
    const std::size_t D = cfg_.d;
    const std::size_t P = cfg_.probes;
    const std::size_t V = cfg_.vecDim;
    const std::size_t O = cfg_.outDim;

    // attn[p, l] = dot(probes[p], h[l])
    std::vector<float> attn(P * L);
    blas_->sgemm(/*transA=*/false, /*transB=*/true,
                 P, L, D,
                 1.0f,
                 pool.probes, D,
                 h, D,
                 0.0f,
                 attn.data(), L);
    for (std::size_t p = 0; p < P; ++p) {
        for (std::size_t l = 0; l < L; ++l) {
            if (mask[l] == 0u) attn[p * L + l] = kPoolNegMask;
        }
    }
    softmaxRowsInplace(attn.data(), P, L);

    // cat([pooled(P*D), lex_mean(V)])
    std::vector<float> catBuf(P * D + V, 0.0f);
    blas_->sgemm(/*transA=*/false, /*transB=*/false,
                 P, D, L,
                 1.0f,
                 attn.data(), L,
                 h, D,
                 0.0f,
                 catBuf.data(), D);

    float iwSum = 0.0f;
    std::vector<float> iw(L);
    for (std::size_t l = 0; l < L; ++l) {
        iw[l] = (mask[l] != 0u) ? std::max(idf[l], 0.05f) : 0.0f;
        iwSum += iw[l];
    }
    const float invIw = 1.0f / std::max(iwSum, 1e-6f);
    float* lexMean = catBuf.data() + P * D;
    for (std::size_t l = 0; l < L; ++l) {
        const float w = iw[l] * invIw;
        const float* rv = rawVec + l * V;
        for (std::size_t v = 0; v < V; ++v) lexMean[v] += w * rv[v];
    }

    std::vector<float> mid0(O);
    linear(*blas_, catBuf.data(), 1, P * D + V, pool.proj0.w, O, pool.proj0.b, mid0.data());
    std::vector<float> mid1(O);
    layerNorm(mid0.data(), 1, O, pool.proj1.w, pool.proj1.b, kLayerNormEps, mid1.data());
    geluInplace(mid1.data(), O);
    linear(*blas_, mid1.data(), 1, O, pool.proj3.w, O, pool.proj3.b, out);

    std::vector<float> resOut(O);
    linear(*blas_, lexMean, 1, V, pool.res.w, O, nullptr, resOut.data());
    for (std::size_t j = 0; j < O; ++j) out[j] += 0.5f * resOut[j];

    l2NormalizeRowsInplace(out, 1, O, 1e-12f);
}

ithaca::Status SearchViewNet::encodeQ(const SearchViewQBatch& batch,
                                      float* out,
                                      const ExecutorPort* executor) const {
    if (batch.B == 0 || batch.L == 0) {
        return ithaca::makeError(ithaca::ErrorCode::InvalidArgument, "SearchViewNet::encodeQ: empty batch");
    }
    if (out == nullptr) {
        return ithaca::makeError(ithaca::ErrorCode::InvalidArgument, "SearchViewNet::encodeQ: null output");
    }
    const std::size_t D = cfg_.d;
    const std::size_t V = cfg_.vecDim;
    const std::size_t O = cfg_.outDim;
    const std::size_t L = batch.L;

    auto runOne = [&](std::size_t b) {
        const std::size_t off = b * L;
        std::vector<float> x(L * D);
        linear(*blas_, batch.vec + off * V, L, V, qVec_.w, D, qVec_.b, x.data());
        std::vector<float> idfProj(L * D);
        linear(*blas_, batch.idf + off, L, 1, qIdf_.w, D, qIdf_.b, idfProj.data());
        for (std::size_t i = 0; i < L; ++i) {
            float* row = x.data() + i * D;
            const float* ip = idfProj.data() + i * D;
            for (std::size_t j = 0; j < D; ++j) row[j] += ip[j];
            addEmbRow(upos_.w, upos_.rows, D, batch.upos[off + i], row);
            addEmbRow(dep_.w, dep_.rows, D, batch.drel[off + i], row);
            addEmbRow(qHole_.w, qHole_.rows, D, batch.hole[off + i], row);
            addEmbRow(qSeg_.w, qSeg_.rows, D, batch.seg[off + i], row);
        }
        const uint8_t* m = batch.mask + off;
        for (const auto& layer : qEnc_) runEncoderLayer(layer, L, m, x.data());
        std::vector<float> h(L * D);
        layerNorm(x.data(), L, D, qLn_.w, qLn_.b, kLayerNormEps, h.data());
        runAspectPool(qPool_, L, h.data(), batch.vec + off * V, batch.idf + off, m, out + b * O);
    };

    if (executor != nullptr && batch.B > 1 && executor->workerCount() > 1) {
        executor->parallelFor(batch.B, runOne);
    } else {
        for (std::size_t b = 0; b < batch.B; ++b) runOne(b);
    }
    return ithaca::okStatus();
}

ithaca::Status SearchViewNet::encodeS(const SearchViewSBatch& batch,
                                      float* out,
                                      const ExecutorPort* executor) const {
    if (batch.B == 0 || batch.L == 0) {
        return ithaca::makeError(ithaca::ErrorCode::InvalidArgument, "SearchViewNet::encodeS: empty batch");
    }
    if (out == nullptr) {
        return ithaca::makeError(ithaca::ErrorCode::InvalidArgument, "SearchViewNet::encodeS: null output");
    }
    const std::size_t D = cfg_.d;
    const std::size_t V = cfg_.vecDim;
    const std::size_t O = cfg_.outDim;
    const std::size_t K = cfg_.nKinds;
    const std::size_t L = batch.L;

    auto runOne = [&](std::size_t b) {
        const std::size_t off = b * L;
        std::vector<float> x(L * D);
        linear(*blas_, batch.vec + off * V, L, V, sVec_.w, D, sVec_.b, x.data());
        std::vector<float> kindsProj(L * D);
        linear(*blas_, batch.kinds + off * K, L, K, sKinds_.w, D, sKinds_.b, kindsProj.data());
        std::vector<float> idfProj(L * D);
        linear(*blas_, batch.idf + off, L, 1, sIdf_.w, D, sIdf_.b, idfProj.data());
        for (std::size_t i = 0; i < L; ++i) {
            float* row = x.data() + i * D;
            const float* kp = kindsProj.data() + i * D;
            const float* ip = idfProj.data() + i * D;
            for (std::size_t j = 0; j < D; ++j) row[j] += kp[j] + ip[j];
            addEmbRow(upos_.w, upos_.rows, D, batch.upos[off + i], row);
            addEmbRow(dep_.w, dep_.rows, D, batch.drel[off + i], row);
            addEmbRow(sFrame_.w, sFrame_.rows, D, batch.frame[off + i], row);
        }
        const uint8_t* m = batch.mask + off;
        for (const auto& layer : sEnc_) runEncoderLayer(layer, L, m, x.data());
        std::vector<float> h(L * D);
        layerNorm(x.data(), L, D, sLn_.w, sLn_.b, kLayerNormEps, h.data());
        runAspectPool(sPool_, L, h.data(), batch.vec + off * V, batch.idf + off, m, out + b * O);
    };

    if (executor != nullptr && batch.B > 1 && executor->workerCount() > 1) {
        executor->parallelFor(batch.B, runOne);
    } else {
        for (std::size_t b = 0; b < batch.B; ++b) runOne(b);
    }
    return ithaca::okStatus();
}

}  // namespace ithaca::cb11
