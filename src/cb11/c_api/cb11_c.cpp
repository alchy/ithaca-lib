// @component cb11_c
// @purpose   Implementace plocheho C11 API (libithaca_cb11) nad modularnimi fragmenty cb11_*.
// @depends   cb11_blas, cb11_graph, cb11_net_kg2, cb11_net_sv, cb11_runtime
// @thread    any
#include <ithaca/cb11/cb11_c.h>

#include <memory>
#include <string>
#include <vector>

#include <ithaca/cb11/blas.h>
#include <ithaca/cb11/graph.h>
#include <ithaca/cb11/net_kg2.h>
#include <ithaca/cb11/net_sv.h>
#include <ithaca/cb11/runtime.h>

struct cb11_exec {
    std::unique_ptr<ithaca::cb11::ExecutorPort> impl;
};

struct cb11_kg2net {
    std::unique_ptr<ithaca::cb11::WeightStorePort> weights;
    std::unique_ptr<ithaca::cb11::Kg2Net>          net;
    std::string                                    configJson;
};

struct cb11_svnet {
    std::unique_ptr<ithaca::cb11::WeightStorePort> weights;
    std::unique_ptr<ithaca::cb11::SearchViewNet>   net;
    std::string                                    configJson;
};

namespace {

thread_local std::string gLastError;

void setLastError(const std::string& msg) { gLastError = msg; }
void clearLastError() { gLastError.clear(); }

cb11_status_t mapError(const ithaca::Error& err) {
    setLastError(ithaca::errorText(err));
    switch (err.code) {
        case ithaca::ErrorCode::Ok:                 return CB11_OK;
        case ithaca::ErrorCode::InvalidArgument:    return CB11_ERR_ARG;
        case ithaca::ErrorCode::NotFound:
        case ithaca::ErrorCode::Io:                 return CB11_ERR_IO;
        case ithaca::ErrorCode::Format:
        case ithaca::ErrorCode::VerificationFailed: return CB11_ERR_FORMAT;
        case ithaca::ErrorCode::Unsupported:        return CB11_ERR_VERSION;
        default:                                    return CB11_ERR_STATE;
    }
}

}  // namespace

extern "C" {

uint32_t cb11_abi_version(void) {
    return CB11_ABI_VERSION;
}

const char* cb11_last_error(void) {
    return gLastError.c_str();
}

const char* cb11_blas_name(void) {
    return ithaca::cb11::defaultBlas().name();
}

cb11_status_t cb11_exec_create(uint32_t threads, cb11_exec_t** out) {
    if (out == nullptr) {
        setLastError("cb11_exec_create: out is null");
        return CB11_ERR_ARG;
    }
    clearLastError();
    auto* handle = new (std::nothrow) cb11_exec();
    if (handle == nullptr) {
        setLastError("cb11_exec_create: out of memory");
        return CB11_ERR_OOM;
    }
    if (threads == 1u) {
        handle->impl = std::make_unique<ithaca::cb11::InlineExecutor>();
    } else {
        handle->impl = std::make_unique<ithaca::cb11::ThreadPoolExecutor>(threads);
    }
    *out = handle;
    return CB11_OK;
}

void cb11_exec_destroy(cb11_exec_t* exec) {
    delete exec;
}

cb11_status_t cb11_kg2net_open(const char* cb11bin_path, cb11_kg2net_t** out) {
    if (cb11bin_path == nullptr || out == nullptr) {
        setLastError("cb11_kg2net_open: null argument");
        return CB11_ERR_ARG;
    }
    clearLastError();
    auto storeRes = ithaca::cb11::MmapWeightStore::open(cb11bin_path, /*verifySha256=*/true);
    if (!storeRes.ok()) return mapError(storeRes.error());

    auto netRes = ithaca::cb11::Kg2Net::create(*storeRes.value(), ithaca::cb11::defaultBlas());
    if (!netRes.ok()) return mapError(netRes.error());

    auto* handle = new (std::nothrow) cb11_kg2net();
    if (handle == nullptr) {
        setLastError("cb11_kg2net_open: out of memory");
        return CB11_ERR_OOM;
    }
    handle->weights = storeRes.take();
    handle->configJson = std::string(handle->weights->configJson());
    handle->net = std::make_unique<ithaca::cb11::Kg2Net>(netRes.take());
    *out = handle;
    return CB11_OK;
}

void cb11_kg2net_destroy(cb11_kg2net_t* net) {
    delete net;
}

cb11_status_t cb11_kg2net_forward(const cb11_kg2net_t* net,
                                  const cb11_exec_t* exec,
                                  const cb11_kg2_batch_t* batch,
                                  float* out_node_logits,
                                  float* out_none_logits) {
    if (net == nullptr || batch == nullptr || out_node_logits == nullptr || out_none_logits == nullptr) {
        setLastError("cb11_kg2net_forward: null argument");
        return CB11_ERR_ARG;
    }
    clearLastError();
    ithaca::cb11::Kg2BatchView view{};
    view.B        = batch->B;
    view.nq       = batch->nq;
    view.S        = batch->S;
    view.L        = batch->L;
    view.nf       = batch->nf;
    view.qUpos    = batch->q_upos;
    view.qDrel    = batch->q_drel;
    view.qSub     = batch->q_sub;
    view.qFeats   = batch->q_feats;
    view.qDepth   = batch->q_depth;
    view.qKinds   = batch->q_kinds;
    view.qHole    = batch->q_hole;
    view.qWhrel   = batch->q_whrel;
    view.qRel     = batch->q_rel;
    view.qMask    = batch->q_mask;
    view.kUpos    = batch->k_upos;
    view.kDrel    = batch->k_drel;
    view.kSub     = batch->k_sub;
    view.kFeats   = batch->k_feats;
    view.kDepth   = batch->k_depth;
    view.kKinds   = batch->k_kinds;
    view.kRank    = batch->k_rank;
    view.kPos     = batch->k_pos;
    view.kTopic   = batch->k_topic;
    view.kRel     = batch->k_rel;
    view.kMask    = batch->k_mask;
    view.kAnswer  = batch->k_answer;
    view.kSentNum = batch->k_sent_num;
    view.match    = batch->match;

    const ithaca::cb11::ExecutorPort* ex = (exec != nullptr) ? exec->impl.get() : nullptr;
    const auto st = net->net->forward(view, out_node_logits, out_none_logits, ex);
    if (!st.ok()) return mapError(st);
    return CB11_OK;
}

cb11_status_t cb11_svnet_open(const char* cb11bin_path, cb11_svnet_t** out) {
    if (cb11bin_path == nullptr || out == nullptr) {
        setLastError("cb11_svnet_open: null argument");
        return CB11_ERR_ARG;
    }
    clearLastError();
    auto storeRes = ithaca::cb11::MmapWeightStore::open(cb11bin_path, /*verifySha256=*/true);
    if (!storeRes.ok()) return mapError(storeRes.error());

    auto netRes = ithaca::cb11::SearchViewNet::create(*storeRes.value(), ithaca::cb11::defaultBlas());
    if (!netRes.ok()) return mapError(netRes.error());

    auto* handle = new (std::nothrow) cb11_svnet();
    if (handle == nullptr) {
        setLastError("cb11_svnet_open: out of memory");
        return CB11_ERR_OOM;
    }
    handle->weights = storeRes.take();
    handle->configJson = std::string(handle->weights->configJson());
    handle->net = std::make_unique<ithaca::cb11::SearchViewNet>(netRes.take());
    *out = handle;
    return CB11_OK;
}

void cb11_svnet_destroy(cb11_svnet_t* net) {
    delete net;
}

cb11_status_t cb11_svnet_encode_q(const cb11_svnet_t* net,
                                  const cb11_sv_q_batch_t* batch,
                                  float* out_embeddings) {
    if (net == nullptr || batch == nullptr || out_embeddings == nullptr) {
        setLastError("cb11_svnet_encode_q: null argument");
        return CB11_ERR_ARG;
    }
    clearLastError();
    ithaca::cb11::SearchViewQBatch view{};
    view.B    = batch->B;
    view.L    = batch->L;
    view.vec  = batch->vec;
    view.upos = batch->upos;
    view.drel = batch->drel;
    view.hole = batch->hole;
    view.seg  = batch->seg;
    view.idf  = batch->idf;
    view.mask = batch->mask;

    const auto st = net->net->encodeQ(view, out_embeddings, nullptr);
    if (!st.ok()) return mapError(st);
    return CB11_OK;
}

cb11_status_t cb11_svnet_encode_s(const cb11_svnet_t* net,
                                  const cb11_exec_t* exec,
                                  const cb11_sv_s_batch_t* batch,
                                  float* out_embeddings) {
    if (net == nullptr || batch == nullptr || out_embeddings == nullptr) {
        setLastError("cb11_svnet_encode_s: null argument");
        return CB11_ERR_ARG;
    }
    clearLastError();
    ithaca::cb11::SearchViewSBatch view{};
    view.B     = batch->B;
    view.L     = batch->L;
    view.vec   = batch->vec;
    view.upos  = batch->upos;
    view.drel  = batch->drel;
    view.kinds = batch->kinds;
    view.frame = batch->frame;
    view.idf   = batch->idf;
    view.mask  = batch->mask;

    const ithaca::cb11::ExecutorPort* ex = (exec != nullptr) ? exec->impl.get() : nullptr;
    const auto st = net->net->encodeS(view, out_embeddings, ex);
    if (!st.ok()) return mapError(st);
    return CB11_OK;
}

cb11_status_t cb11_extract_span(const cb11_sent_view_t* sent,
                                int32_t hole,
                                const uint8_t* anchor_mask,
                                int32_t* out_indices,
                                uint32_t* inout_len) {
    if (sent == nullptr || out_indices == nullptr || inout_len == nullptr) {
        setLastError("cb11_extract_span: null argument");
        return CB11_ERR_ARG;
    }
    clearLastError();
    const std::size_t n = sent->n_tokens;
    auto gRes = ithaca::cb11::SentGraph::build(
        std::span<const int32_t>(sent->upos, n),
        std::span<const int32_t>(sent->dep, n),
        std::span<const int32_t>(sent->sub, n),
        std::span<const int32_t>(sent->head, n),
        sent->space_after != nullptr ? std::span<const uint8_t>(sent->space_after, n)
                                     : std::span<const uint8_t>{});
    if (!gRes.ok()) return mapError(gRes.error());

    std::vector<int32_t> anchors;
    if (anchor_mask != nullptr) {
        for (std::size_t i = 0; i < n; ++i) {
            if (anchor_mask[i] != 0u) anchors.push_back(static_cast<int32_t>(i));
        }
    }
    ithaca::cb11::SpanRoles roles{};
    const auto spanIdx = ithaca::cb11::extractSpan(gRes.value(), hole, anchors, roles);
    if (spanIdx.size() > *inout_len) {
        *inout_len = static_cast<uint32_t>(spanIdx.size());
        setLastError("cb11_extract_span: output buffer too small");
        return CB11_ERR_ARG;
    }
    for (std::size_t i = 0; i < spanIdx.size(); ++i) out_indices[i] = spanIdx[i];
    *inout_len = static_cast<uint32_t>(spanIdx.size());
    return CB11_OK;
}

uint32_t cb11_svnet_out_dim(const cb11_svnet_t* net) {
    if (net == nullptr || net->net == nullptr) return 0u;
    return static_cast<uint32_t>(net->net->config().outDim);
}

const char* cb11_kg2net_config_json(const cb11_kg2net_t* net) {
    if (net == nullptr) return "";
    return net->configJson.c_str();
}

const char* cb11_svnet_config_json(const cb11_svnet_t* net) {
    if (net == nullptr) return "";
    return net->configJson.c_str();
}

}  // extern "C"
