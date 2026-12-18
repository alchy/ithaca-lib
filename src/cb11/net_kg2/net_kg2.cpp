// @component cb11_net_kg2
// @purpose   Implementace ciste C++20 inference Kg2Net nad BlasPort a WeightStorePort.
// @depends   cb11_blas
// @thread    any
#include <ithaca/cb11/net_kg2.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <string>

#include <ithaca/cb11/blas.h>
#include <nlohmann/json.hpp>

namespace ithaca::cb11 {

namespace {

constexpr float kNegMask = -1e4f;
constexpr float kLayerNormEps = 1e-5f;

inline void addEmbRow(const float* table, std::size_t rows, std::size_t dim,
                      int64_t idx, float* dst) noexcept {
    if (idx < 0 || static_cast<std::size_t>(idx) >= rows) return;
    const float* src = table + static_cast<std::size_t>(idx) * dim;
    for (std::size_t j = 0; j < dim; ++j) dst[j] += src[j];
}

}  // namespace

ithaca::Result<Kg2Net> Kg2Net::create(const WeightStorePort& weights, const BlasPort& blas) {
    if (weights.modelKind() != ModelKind::Kg2Net && weights.modelKind() != ModelKind::Unknown) {
        return ithaca::makeError(ithaca::ErrorCode::InvalidArgument, "Kg2Net: weight store is not a Kg2Net model");
    }

    const auto cfgJson = nlohmann::json::parse(weights.configJson().begin(), weights.configJson().end(),
                                               nullptr, /*allow_exceptions=*/false);
    if (cfgJson.is_discarded() || !cfgJson.is_object()) {
        return ithaca::makeError(ithaca::ErrorCode::Format, "Kg2Net: invalid config JSON");
    }

    Kg2Net net;
    net.blas_ = &blas;
    net.cfg_.d            = cfgJson.value("d", std::size_t{96});
    net.cfg_.heads        = cfgJson.value("heads", std::size_t{4});
    net.cfg_.qLayers      = cfgJson.value("q_layers", std::size_t{2});
    net.cfg_.kLayers      = cfgJson.value("k_layers", std::size_t{2});
    net.cfg_.topLayers    = cfgJson.value("top_layers", std::size_t{2});
    net.cfg_.nMatch       = cfgJson.value("n_match", std::size_t{9});
    net.cfg_.nSent        = cfgJson.value("n_sent", std::size_t{6});
    net.cfg_.ablateTables = cfgJson.value("ablate_tables", false);

    if (net.cfg_.d == 0 || net.cfg_.heads == 0 || (net.cfg_.d % net.cfg_.heads) != 0) {
        return ithaca::makeError(ithaca::ErrorCode::Format, "Kg2Net: d must be divisible by heads");
    }

    auto loadEmb = [&](const std::string& name, EmbW& out) -> ithaca::Status {
        auto r = weights.tensor(name);
        if (!r.ok()) return r.error();
        const auto& tv = r.value();
        if (tv.shape.size() != 2) {
            return ithaca::makeError(ithaca::ErrorCode::Format, "Kg2Net: embedding " + name + " must be 2D");
        }
        out.w = tv.data.data();
        out.rows = static_cast<std::size_t>(tv.shape[0]);
        out.dim = static_cast<std::size_t>(tv.shape[1]);
        return ithaca::okStatus();
    };

    auto loadLinear = [&](const std::string& prefix, LinearW& out) -> ithaca::Status {
        auto rw = weights.tensor(prefix + ".weight");
        if (!rw.ok()) return rw.error();
        auto rb = weights.tensor(prefix + ".bias");
        if (!rb.ok()) return rb.error();
        const auto& tw = rw.value();
        if (tw.shape.size() != 2) {
            return ithaca::makeError(ithaca::ErrorCode::Format, "Kg2Net: linear " + prefix + " must be 2D");
        }
        out.w = tw.data.data();
        out.b = rb.value().data.data();
        out.outDim = static_cast<std::size_t>(tw.shape[0]);
        out.inDim = static_cast<std::size_t>(tw.shape[1]);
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

    auto loadTree = [&](const std::string& prefix, TreeLayerW& out) -> ithaca::Status {
        if (auto s = loadLn(prefix + ".ln1", out.ln1); !s.ok()) return s;
        if (auto s = loadLn(prefix + ".ln2", out.ln2); !s.ok()) return s;
        if (auto s = loadLinear(prefix + ".qkv", out.qkv); !s.ok()) return s;
        if (auto s = loadLinear(prefix + ".out", out.out); !s.ok()) return s;
        if (auto s = loadLinear(prefix + ".ff.0", out.ff0); !s.ok()) return s;
        if (auto s = loadLinear(prefix + ".ff.2", out.ff2); !s.ok()) return s;
        if (auto s = loadEmb(prefix + ".rel.weight", out.rel); !s.ok()) return s;
        return ithaca::okStatus();
    };

    if (auto s = loadEmb("upos.weight", net.upos_); !s.ok()) return s;
    if (auto s = loadEmb("dep.weight", net.dep_); !s.ok()) return s;
    if (auto s = loadEmb("sub.weight", net.sub_); !s.ok()) return s;
    if (auto s = loadEmb("feats.weight", net.feats_); !s.ok()) return s;
    if (auto s = loadEmb("depth.weight", net.depth_); !s.ok()) return s;
    if (auto s = loadEmb("hole.weight", net.hole_); !s.ok()) return s;
    if (auto s = loadEmb("whrel.weight", net.whrel_); !s.ok()) return s;
    if (auto s = loadEmb("rank.weight", net.rank_); !s.ok()) return s;
    if (auto s = loadEmb("pos.weight", net.pos_); !s.ok()) return s;
    if (auto s = loadEmb("topic.weight", net.topic_); !s.ok()) return s;
    if (auto s = loadLinear("kinds", net.kinds_); !s.ok()) return s;
    if (auto s = loadLinear("sent_num", net.sentNum_); !s.ok()) return s;
    net.cfg_.nKinds = net.kinds_.inDim;

    net.qEnc_.resize(net.cfg_.qLayers);
    for (std::size_t i = 0; i < net.cfg_.qLayers; ++i) {
        if (auto s = loadTree("q_enc." + std::to_string(i), net.qEnc_[i]); !s.ok()) return s;
    }
    net.kEnc_.resize(net.cfg_.kLayers);
    for (std::size_t i = 0; i < net.cfg_.kLayers; ++i) {
        if (auto s = loadTree("k_enc." + std::to_string(i), net.kEnc_[i]); !s.ok()) return s;
    }
    net.kTop_.resize(net.cfg_.topLayers);
    for (std::size_t i = 0; i < net.cfg_.topLayers; ++i) {
        if (auto s = loadTree("k_top." + std::to_string(i), net.kTop_[i]); !s.ok()) return s;
    }

    if (auto s = loadLn("cross.lnq", net.cross_.lnq); !s.ok()) return s;
    if (auto s = loadLn("cross.lnk", net.cross_.lnk); !s.ok()) return s;
    if (auto s = loadLinear("cross.q", net.cross_.q); !s.ok()) return s;
    if (auto s = loadLinear("cross.kv", net.cross_.kv); !s.ok()) return s;
    if (auto s = loadLinear("cross.bias", net.cross_.bias); !s.ok()) return s;
    if (auto s = loadLinear("cross.out", net.cross_.out); !s.ok()) return s;
    if (auto s = loadLinear("cross.summary", net.cross_.summary); !s.ok()) return s;
    {
        auto rnk = weights.tensor("cross.null_k");
        if (!rnk.ok()) return rnk.error();
        auto rnv = weights.tensor("cross.null_v");
        if (!rnv.ok()) return rnv.error();
        net.cross_.nullK = rnk.value().data.data();
        net.cross_.nullV = rnv.value().data.data();
    }

    if (auto s = loadLn("ln", net.ln_); !s.ok()) return s;
    if (auto s = loadLinear("score.0", net.score0_); !s.ok()) return s;
    if (auto s = loadLinear("score.2", net.score2_); !s.ok()) return s;
    if (auto s = loadLinear("none.0", net.none0_); !s.ok()) return s;
    if (auto s = loadLinear("none.2", net.none2_); !s.ok()) return s;

    return net;
}

void Kg2Net::runTreeLayer(const TreeLayerW& layer,
                          std::size_t N,
                          const int64_t* rel,
                          const uint8_t* mask,
                          float* x) const {
    const std::size_t D = cfg_.d;
    const std::size_t H = cfg_.heads;
    const std::size_t dk = D / H;
    const float invSqrtDk = 1.0f / std::sqrt(static_cast<float>(dk));

    std::vector<float> normBuf(N * D);
    layerNorm(x, N, D, layer.ln1.w, layer.ln1.b, kLayerNormEps, normBuf.data());

    std::vector<float> qkvBuf(N * 3 * D);
    linear(*blas_, normBuf.data(), N, D, layer.qkv.w, 3 * D, layer.qkv.b, qkvBuf.data());

    std::vector<float> attOut(N * D, 0.0f);
    std::vector<float> logits(N * N);

    for (std::size_t h = 0; h < H; ++h) {
        const std::size_t hOff = h * dk;
        for (std::size_t i = 0; i < N; ++i) {
            const float* qi = qkvBuf.data() + i * 3 * D + hOff;
            const bool maskI = (mask[i] != 0u);
            for (std::size_t j = 0; j < N; ++j) {
                const int64_t rId = rel[i * N + j];
                const bool allowed = (rId > 0) && maskI && (mask[j] != 0u);
                if (!allowed) {
                    logits[i * N + j] = kNegMask;
                } else {
                    const float* kj = qkvBuf.data() + j * 3 * D + D + hOff;
                    float dot = 0.0f;
                    for (std::size_t k = 0; k < dk; ++k) dot += qi[k] * kj[k];
                    const float relBias = (static_cast<std::size_t>(rId) < layer.rel.rows)
                        ? layer.rel.w[static_cast<std::size_t>(rId) * H + h]
                        : 0.0f;
                    logits[i * N + j] = dot * invSqrtDk + relBias;
                }
            }
        }
        softmaxRowsInplace(logits.data(), N, N);
        for (std::size_t i = 0; i < N; ++i) {
            float* dst = attOut.data() + i * D + hOff;
            for (std::size_t j = 0; j < N; ++j) {
                const float w = logits[i * N + j];
                const float* vj = qkvBuf.data() + j * 3 * D + 2 * D + hOff;
                for (std::size_t k = 0; k < dk; ++k) dst[k] += w * vj[k];
            }
        }
    }

    std::vector<float> projOut(N * D);
    linear(*blas_, attOut.data(), N, D, layer.out.w, D, layer.out.b, projOut.data());
    for (std::size_t i = 0; i < N * D; ++i) x[i] += projOut[i];

    layerNorm(x, N, D, layer.ln2.w, layer.ln2.b, kLayerNormEps, normBuf.data());
    std::vector<float> ffMid(N * layer.ff0.outDim);
    linear(*blas_, normBuf.data(), N, D, layer.ff0.w, layer.ff0.outDim, layer.ff0.b, ffMid.data());
    geluInplace(ffMid.data(), ffMid.size());
    linear(*blas_, ffMid.data(), N, layer.ff0.outDim, layer.ff2.w, D, layer.ff2.b, projOut.data());
    for (std::size_t i = 0; i < N * D; ++i) x[i] += projOut[i];
}

void Kg2Net::runCrossLayer(const CrossLayerW& layer,
                           std::size_t Nk,
                           std::size_t Nq,
                           const float* qx,
                           const float* match,
                           const uint8_t* qMask,
                           float* kx) const {
    const std::size_t D = cfg_.d;
    const std::size_t H = cfg_.heads;
    const std::size_t dk = D / H;
    const std::size_t nMatch = cfg_.nMatch;
    const float invSqrtDk = 1.0f / std::sqrt(static_cast<float>(dk));

    std::vector<float> kNorm(Nk * D);
    std::vector<float> qNorm(Nq * D);
    layerNorm(kx, Nk, D, layer.lnk.w, layer.lnk.b, kLayerNormEps, kNorm.data());
    layerNorm(qx, Nq, D, layer.lnq.w, layer.lnq.b, kLayerNormEps, qNorm.data());

    std::vector<float> qq(Nk * D);
    std::vector<float> qkv(Nq * 2 * D);
    linear(*blas_, kNorm.data(), Nk, D, layer.q.w, D, layer.q.b, qq.data());
    linear(*blas_, qNorm.data(), Nq, D, layer.kv.w, 2 * D, layer.kv.b, qkv.data());

    // match: [Nq, Nk, nMatch] -> matchBias: [Nq, Nk, H]
    std::vector<float> matchBias(Nq * Nk * H);
    linear(*blas_, match, Nq * Nk, nMatch, layer.bias.w, H, layer.bias.b, matchBias.data());

    const std::size_t keyLen = 1 + Nq;
    std::vector<float> attOut(Nk * D, 0.0f);
    std::vector<float> logits(Nk * keyLen);

    for (std::size_t h = 0; h < H; ++h) {
        const std::size_t hOff = h * dk;
        const float* nullKh = layer.nullK + h * dk;
        const float* nullVh = layer.nullV + h * dk;

        for (std::size_t ik = 0; ik < Nk; ++ik) {
            const float* qPtr = qq.data() + ik * D + hOff;
            // Pozice 0 = null_k (vzdy povolena, bias 0)
            {
                float dot = 0.0f;
                for (std::size_t k = 0; k < dk; ++k) dot += qPtr[k] * nullKh[k];
                logits[ik * keyLen + 0] = dot * invSqrtDk;
            }
            // Pozice 1..Nq = tokeny otazky
            for (std::size_t iq = 0; iq < Nq; ++iq) {
                if (qMask[iq] == 0u) {
                    logits[ik * keyLen + 1 + iq] = kNegMask;
                } else {
                    const float* kPtr = qkv.data() + iq * 2 * D + hOff;
                    float dot = 0.0f;
                    for (std::size_t k = 0; k < dk; ++k) dot += qPtr[k] * kPtr[k];
                    const float mb = matchBias[(iq * Nk + ik) * H + h];
                    logits[ik * keyLen + 1 + iq] = dot * invSqrtDk + mb;
                }
            }
        }
        softmaxRowsInplace(logits.data(), Nk, keyLen);

        for (std::size_t ik = 0; ik < Nk; ++ik) {
            float* dst = attOut.data() + ik * D + hOff;
            const float w0 = logits[ik * keyLen + 0];
            for (std::size_t k = 0; k < dk; ++k) dst[k] += w0 * nullVh[k];
            for (std::size_t iq = 0; iq < Nq; ++iq) {
                const float w = logits[ik * keyLen + 1 + iq];
                const float* vPtr = qkv.data() + iq * 2 * D + D + hOff;
                for (std::size_t k = 0; k < dk; ++k) dst[k] += w * vPtr[k];
            }
        }
    }

    std::vector<float> outProj(Nk * D);
    linear(*blas_, attOut.data(), Nk, D, layer.out.w, D, layer.out.b, outProj.data());

    // best[ik, m] = max_{iq} match[iq, ik, m]
    std::vector<float> best(Nk * nMatch);
    for (std::size_t ik = 0; ik < Nk; ++ik) {
        for (std::size_t m = 0; m < nMatch; ++m) {
            float mx = match[(0 * Nk + ik) * nMatch + m];
            for (std::size_t iq = 1; iq < Nq; ++iq) {
                const float v = match[(iq * Nk + ik) * nMatch + m];
                if (v > mx) mx = v;
            }
            best[ik * nMatch + m] = mx;
        }
    }
    std::vector<float> sumProj(Nk * D);
    linear(*blas_, best.data(), Nk, nMatch, layer.summary.w, D, layer.summary.b, sumProj.data());

    for (std::size_t i = 0; i < Nk * D; ++i) {
        kx[i] += outProj[i] + sumProj[i];
    }
}

void Kg2Net::forwardSingle(const Kg2BatchView& batch,
                           std::size_t bIdx,
                           float* outNodeLogits,
                           float* outNoneLogit) const {
    const std::size_t D = cfg_.d;
    const std::size_t nq = batch.nq;
    const std::size_t S = batch.S;
    const std::size_t L = batch.L;
    const std::size_t Nk = S * L;
    const std::size_t nf = batch.nf;
    const std::size_t nKinds = cfg_.nKinds;
    const std::size_t nSent = cfg_.nSent;

    // 1. Vstupni embeddingy otazky: q [nq, D]
    const std::size_t qOff = bIdx * nq;
    std::vector<float> qKindsBuf(nq * nKinds);
    if (cfg_.ablateTables) {
        std::fill(qKindsBuf.begin(), qKindsBuf.end(), 0.0f);
    } else {
        std::memcpy(qKindsBuf.data(), batch.qKinds + qOff * nKinds, nq * nKinds * sizeof(float));
    }
    std::vector<float> q(nq * D);
    linear(*blas_, qKindsBuf.data(), nq, nKinds, kinds_.w, D, kinds_.b, q.data());

    for (std::size_t i = 0; i < nq; ++i) {
        float* row = q.data() + i * D;
        addEmbRow(upos_.w, upos_.rows, D, batch.qUpos[qOff + i], row);
        addEmbRow(dep_.w, dep_.rows, D, batch.qDrel[qOff + i], row);
        addEmbRow(sub_.w, sub_.rows, D, batch.qSub[qOff + i], row);
        for (std::size_t f = 0; f < nf; ++f) {
            addEmbRow(feats_.w, feats_.rows, D, batch.qFeats[(qOff + i) * nf + f], row);
        }
        addEmbRow(depth_.w, depth_.rows, D, batch.qDepth[qOff + i], row);
        addEmbRow(hole_.w, hole_.rows, D, batch.qHole[qOff + i], row);
        addEmbRow(whrel_.w, whrel_.rows, D, batch.qWhrel[qOff + i], row);
    }

    const int64_t* qRelB = batch.qRel + bIdx * nq * nq;
    const uint8_t* qMaskB = batch.qMask + qOff;
    for (const auto& layer : qEnc_) {
        runTreeLayer(layer, nq, qRelB, qMaskB, q.data());
    }

    // 2. Vstupni embeddingy znalostnich vet: k [S*L, D]
    const std::size_t kOff = bIdx * Nk;
    std::vector<float> kKindsBuf(Nk * nKinds);
    if (cfg_.ablateTables) {
        std::fill(kKindsBuf.begin(), kKindsBuf.end(), 0.0f);
    } else {
        std::memcpy(kKindsBuf.data(), batch.kKinds + kOff * nKinds, Nk * nKinds * sizeof(float));
    }
    std::vector<float> k(Nk * D);
    linear(*blas_, kKindsBuf.data(), Nk, nKinds, kinds_.w, D, kinds_.b, k.data());

    std::vector<float> kSentProj(Nk * D);
    linear(*blas_, batch.kSentNum + kOff * nSent, Nk, nSent, sentNum_.w, D, sentNum_.b, kSentProj.data());

    for (std::size_t i = 0; i < Nk; ++i) {
        float* row = k.data() + i * D;
        const float* sp = kSentProj.data() + i * D;
        for (std::size_t j = 0; j < D; ++j) row[j] += sp[j];
        addEmbRow(upos_.w, upos_.rows, D, batch.kUpos[kOff + i], row);
        addEmbRow(dep_.w, dep_.rows, D, batch.kDrel[kOff + i], row);
        addEmbRow(sub_.w, sub_.rows, D, batch.kSub[kOff + i], row);
        for (std::size_t f = 0; f < nf; ++f) {
            addEmbRow(feats_.w, feats_.rows, D, batch.kFeats[(kOff + i) * nf + f], row);
        }
        addEmbRow(depth_.w, depth_.rows, D, batch.kDepth[kOff + i], row);
        const int64_t rk = std::min<int64_t>(batch.kRank[kOff + i], 31);
        addEmbRow(rank_.w, rank_.rows, D, rk, row);
        addEmbRow(pos_.w, pos_.rows, D, batch.kPos[kOff + i], row);
        const int64_t tp = cfg_.ablateTables ? 0 : batch.kTopic[kOff + i];
        addEmbRow(topic_.w, topic_.rows, D, tp, row);
    }

    const int64_t* kRelB = batch.kRel + bIdx * S * L * L;
    const uint8_t* kMaskB = batch.kMask + kOff;
    for (std::size_t s = 0; s < S; ++s) {
        for (const auto& layer : kEnc_) {
            runTreeLayer(layer, L, kRelB + s * L * L, kMaskB + s * L, k.data() + s * L * D);
        }
    }

    // 3. Cross-attention: znalostni uzly -> uzly otazky
    const float* matchB = batch.match + bIdx * nq * Nk * cfg_.nMatch;
    runCrossLayer(cross_, Nk, nq, q.data(), matchB, qMaskB, k.data());

    // 4. Horni stromove vrstvy nad znalostnimi vetami
    for (std::size_t s = 0; s < S; ++s) {
        for (const auto& layer : kTop_) {
            runTreeLayer(layer, L, kRelB + s * L * L, kMaskB + s * L, k.data() + s * L * D);
        }
    }

    // 5. Finalni LayerNorm pro k a q
    std::vector<float> kNorm(Nk * D);
    std::vector<float> qNorm(nq * D);
    layerNorm(k.data(), Nk, D, ln_.w, ln_.b, kLayerNormEps, kNorm.data());
    layerNorm(q.data(), nq, D, ln_.w, ln_.b, kLayerNormEps, qNorm.data());

    // 6. Vypocet mean_q a hole vektoru
    std::vector<float> meanQ(D, 0.0f);
    std::vector<float> holeVec(D, 0.0f);
    float qMaskSum = 0.0f;
    float holeSum = 0.0f;
    for (std::size_t i = 0; i < nq; ++i) {
        if (qMaskB[i] != 0u) {
            qMaskSum += 1.0f;
            const float* qi = qNorm.data() + i * D;
            for (std::size_t j = 0; j < D; ++j) meanQ[j] += qi[j];
            if (batch.qHole[qOff + i] > 0) {
                holeSum += 1.0f;
                for (std::size_t j = 0; j < D; ++j) holeVec[j] += qi[j];
            }
        }
    }
    const float invQm = 1.0f / std::max(qMaskSum, 1.0f);
    for (std::size_t j = 0; j < D; ++j) meanQ[j] *= invQm;
    if (holeSum > 0.0f) {
        const float invH = 1.0f / holeSum;
        for (std::size_t j = 0; j < D; ++j) holeVec[j] *= invH;
    } else {
        holeVec = meanQ;
    }

    // 7. Score hlava: cat([k, hb, k*hb, ks_flat]) -> [Nk, 3*D + nSent] -> MLP -> [Nk]
    const std::size_t headIn = 3 * D + nSent;
    std::vector<float> scoreIn(Nk * headIn);
    const float* ksFlat = batch.kSentNum + kOff * nSent;
    const uint8_t* kAnsB = batch.kAnswer + kOff;

    for (std::size_t i = 0; i < Nk; ++i) {
        float* row = scoreIn.data() + i * headIn;
        const float* ki = kNorm.data() + i * D;
        for (std::size_t j = 0; j < D; ++j) {
            row[j] = ki[j];
            row[D + j] = holeVec[j];
            row[2 * D + j] = ki[j] * holeVec[j];
        }
        std::memcpy(row + 3 * D, ksFlat + i * nSent, nSent * sizeof(float));
    }

    std::vector<float> scoreMid(Nk * D);
    linear(*blas_, scoreIn.data(), Nk, headIn, score0_.w, D, score0_.b, scoreMid.data());
    geluInplace(scoreMid.data(), scoreMid.size());
    linear(*blas_, scoreMid.data(), Nk, D, score2_.w, 1, score2_.b, outNodeLogits);

    bool anyCand = false;
    std::vector<float> kMax(D, kNegMask);
    std::vector<float> sentFeat(nSent, 0.0f);
    const std::size_t covDim = std::min<std::size_t>(3, nSent);
    for (std::size_t c = 0; c < covDim; ++c) sentFeat[c] = 0.0f;
    for (std::size_t c = covDim; c < nSent; ++c) sentFeat[c] = -1.0f;

    bool firstKm = true;
    for (std::size_t i = 0; i < Nk; ++i) {
        const bool km = (kMaskB[i] != 0u);
        const bool cand = km && (kAnsB[i] != 0u);
        if (!cand) {
            outNodeLogits[i] = kNegMask;
        } else {
            anyCand = true;
            const float* ki = kNorm.data() + i * D;
            for (std::size_t j = 0; j < D; ++j) {
                if (ki[j] > kMax[j]) kMax[j] = ki[j];
            }
            for (std::size_t c = covDim; c < nSent; ++c) {
                const float v = ksFlat[i * nSent + c];
                if (v > sentFeat[c]) sentFeat[c] = v;
            }
        }
        for (std::size_t c = 0; c < covDim; ++c) {
            const float v = km ? ksFlat[i * nSent + c] : 0.0f;
            if (firstKm || v > sentFeat[c]) sentFeat[c] = v;
        }
        firstKm = false;
    }
    if (!anyCand) {
        std::fill(kMax.begin(), kMax.end(), 0.0f);
        for (std::size_t c = covDim; c < nSent; ++c) sentFeat[c] = 0.0f;
    }

    // 8. NONE hlava: cat([mean_q, hole, kmax, sent]) -> [1, 3*D + nSent] -> MLP -> [1]
    std::vector<float> noneIn(headIn);
    std::memcpy(noneIn.data(), meanQ.data(), D * sizeof(float));
    std::memcpy(noneIn.data() + D, holeVec.data(), D * sizeof(float));
    std::memcpy(noneIn.data() + 2 * D, kMax.data(), D * sizeof(float));
    std::memcpy(noneIn.data() + 3 * D, sentFeat.data(), nSent * sizeof(float));

    std::vector<float> noneMid(D);
    linear(*blas_, noneIn.data(), 1, headIn, none0_.w, D, none0_.b, noneMid.data());
    geluInplace(noneMid.data(), noneMid.size());
    linear(*blas_, noneMid.data(), 1, D, none2_.w, 1, none2_.b, outNoneLogit);
}

ithaca::Status Kg2Net::forward(const Kg2BatchView& batch,
                               float* outNodeLogits,
                               float* outNoneLogits,
                               const ExecutorPort* executor) const {
    if (batch.B == 0 || batch.nq == 0 || batch.S == 0 || batch.L == 0) {
        return ithaca::makeError(ithaca::ErrorCode::InvalidArgument, "Kg2Net::forward: empty batch dimension");
    }
    if (outNodeLogits == nullptr || outNoneLogits == nullptr) {
        return ithaca::makeError(ithaca::ErrorCode::InvalidArgument, "Kg2Net::forward: null output pointer");
    }
    const std::size_t stride = batch.S * batch.L;
    auto runOne = [&](std::size_t b) {
        forwardSingle(batch, b, outNodeLogits + b * stride, outNoneLogits + b);
    };
    if (executor != nullptr && batch.B > 1 && executor->workerCount() > 1) {
        executor->parallelFor(batch.B, runOne);
    } else {
        for (std::size_t b = 0; b < batch.B; ++b) runOne(b);
    }
    return ithaca::okStatus();
}

}  // namespace ithaca::cb11
