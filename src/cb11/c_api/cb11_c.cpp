// @component cb11_c
// @purpose   Implementace plocheho C11 API (libithaca_cb11) nad modularnimi fragmenty cb11_*.
// @depends   cb11_blas, cb11_graph, cb11_net_kg2, cb11_net_sv, cb11_runtime, log
// @thread    any
#include <ithaca/cb11/cb11_c.h>

#include <atomic>
#include <chrono>
#include <memory>
#include <string>
#include <vector>

#include <ithaca/cb11/blas.h>
#include <ithaca/cb11/graph.h>
#include <ithaca/cb11/net_kg2.h>
#include <ithaca/cb11/net_sv.h>
#include <ithaca/cb11/runtime.h>
#include <ithaca/log/log.h>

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

ithaca::log::Severity mapLogLevel(cb11_log_level_t level) noexcept {
    switch (level) {
        case CB11_LOG_DEBUG: return ithaca::log::Severity::Debug;
        case CB11_LOG_INFO:  return ithaca::log::Severity::Info;
        case CB11_LOG_WARN:  return ithaca::log::Severity::Warning;
        case CB11_LOG_ERROR: return ithaca::log::Severity::Error;
        case CB11_LOG_FATAL: return ithaca::log::Severity::Fatal;
        case CB11_LOG_OFF:   return ithaca::log::Severity::Off;
        default:             return ithaca::log::Severity::Info;
    }
}

std::string sanitizeLogLine(const char* raw) {
    if (raw == nullptr) return {};
    std::string out(raw);
    for (char& ch : out) {
        if (ch == '\r' || ch == '\n') ch = ' ';
    }
    return out;
}

void setLastError(const std::string& msg) {
    gLastError = msg;
    if (!msg.empty()) {
        ithaca::log::Logger::instance().logFull("cb11.native", ithaca::log::Severity::Error, sanitizeLogLine(msg.c_str()));
    }
}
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

struct FragmentCounters {
    std::atomic<uint64_t> calls{0};
    std::atomic<uint64_t> errors{0};
    std::atomic<uint64_t> totalNs{0};
    std::atomic<uint64_t> maxNs{0};
    std::atomic<uint32_t> activeNow{0};
};

struct TelemetryState {
    const std::chrono::steady_clock::time_point startTime = std::chrono::steady_clock::now();
    FragmentCounters                            fragments[CB11_FRAG_COUNT];
    std::atomic<uint32_t>                       activeThreads{0};
    std::atomic<uint32_t>                       lastFragmentId{static_cast<uint32_t>(CB11_FRAG_COUNT)};
    std::atomic<cb11_trace_fn>                  traceFn{nullptr};
    std::atomic<void*>                          traceUser{nullptr};
};

TelemetryState& telemetry() noexcept {
    static TelemetryState state;
    return state;
}

void atomicUpdateMax(std::atomic<uint64_t>& target, uint64_t value) noexcept {
    uint64_t prev = target.load(std::memory_order_relaxed);
    while (value > prev &&
           !target.compare_exchange_weak(prev, value, std::memory_order_relaxed, std::memory_order_relaxed)) {
    }
}

class ScopedFragmentMetric {
public:
    ScopedFragmentMetric(cb11_fragment_id_t id,
                         uint32_t batchSize,
                         uint32_t candidates,
                         uint32_t threads) noexcept
        : id_(id),
          batchSize_(batchSize),
          candidates_(candidates),
          threads_(threads > 0u ? threads : 1u),
          start_(std::chrono::steady_clock::now()) {
        auto& st = telemetry();
        auto& frag = st.fragments[id_];
        frag.activeNow.fetch_add(1u, std::memory_order_relaxed);
        st.activeThreads.fetch_add(threads_, std::memory_order_relaxed);
        st.lastFragmentId.store(static_cast<uint32_t>(id_), std::memory_order_relaxed);

        // Vypnuty callback = jediny relaxed atomic load (nullptr -> nulova rezie).
        traceFn_ = st.traceFn.load(std::memory_order_relaxed);
        if (traceFn_ != nullptr) {
            std::atomic_thread_fence(std::memory_order_acquire);
            traceUser_ = st.traceUser.load(std::memory_order_relaxed);
            cb11_trace_event_t ev{};
            ev.fragment_id = static_cast<uint32_t>(id_);
            ev.phase       = 0u;
            ev.status      = static_cast<int32_t>(CB11_OK);
            ev.batch_size  = batchSize_;
            ev.duration_ns = 0u;
            ev.candidates  = candidates_;
            ev.threads     = threads_;
            traceFn_(&ev, traceUser_);
        }
    }

    ~ScopedFragmentMetric() noexcept {
        const auto end = std::chrono::steady_clock::now();
        const auto elapsed = std::chrono::duration_cast<std::chrono::nanoseconds>(end - start_).count();
        const uint64_t dtNs = elapsed > 0 ? static_cast<uint64_t>(elapsed) : 0u;

        auto& st = telemetry();
        auto& frag = st.fragments[id_];
        frag.activeNow.fetch_sub(1u, std::memory_order_relaxed);
        st.activeThreads.fetch_sub(threads_, std::memory_order_relaxed);
        frag.calls.fetch_add(1u, std::memory_order_relaxed);
        frag.totalNs.fetch_add(dtNs, std::memory_order_relaxed);
        atomicUpdateMax(frag.maxNs, dtNs);
        if (status_ != CB11_OK) {
            frag.errors.fetch_add(1u, std::memory_order_relaxed);
        }

        if (traceFn_ != nullptr) {
            cb11_trace_event_t ev{};
            ev.fragment_id = static_cast<uint32_t>(id_);
            ev.phase       = 1u;
            ev.status      = static_cast<int32_t>(status_);
            ev.batch_size  = batchSize_;
            ev.duration_ns = dtNs;
            ev.candidates  = candidates_;
            ev.threads     = threads_;
            traceFn_(&ev, traceUser_);
        }
    }

    ScopedFragmentMetric(const ScopedFragmentMetric&) = delete;
    ScopedFragmentMetric& operator=(const ScopedFragmentMetric&) = delete;

    cb11_status_t finish(cb11_status_t status) noexcept {
        status_ = status;
        return status;
    }

private:
    cb11_fragment_id_t                    id_;
    uint32_t                              batchSize_;
    uint32_t                              candidates_;
    uint32_t                              threads_;
    std::chrono::steady_clock::time_point start_;
    cb11_trace_fn                         traceFn_   = nullptr;
    void*                                 traceUser_ = nullptr;
    cb11_status_t                         status_    = CB11_OK;
};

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
    const uint32_t threads = (exec != nullptr && exec->impl != nullptr)
                                 ? static_cast<uint32_t>(exec->impl->workerCount())
                                 : 1u;
    ScopedFragmentMetric metric(CB11_FRAG_KG2NET,
                                batch != nullptr ? batch->B : 0u,
                                batch != nullptr ? batch->S : 0u,
                                threads);
    if (net == nullptr || batch == nullptr || out_node_logits == nullptr || out_none_logits == nullptr) {
        setLastError("cb11_kg2net_forward: null argument");
        return metric.finish(CB11_ERR_ARG);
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
    if (!st.ok()) return metric.finish(mapError(st));
    return metric.finish(CB11_OK);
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
    ScopedFragmentMetric metric(CB11_FRAG_SVNET_Q,
                                batch != nullptr ? batch->B : 0u,
                                0u,
                                1u);
    if (net == nullptr || batch == nullptr || out_embeddings == nullptr) {
        setLastError("cb11_svnet_encode_q: null argument");
        return metric.finish(CB11_ERR_ARG);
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
    if (!st.ok()) return metric.finish(mapError(st));
    return metric.finish(CB11_OK);
}

cb11_status_t cb11_svnet_encode_s(const cb11_svnet_t* net,
                                  const cb11_exec_t* exec,
                                  const cb11_sv_s_batch_t* batch,
                                  float* out_embeddings) {
    const uint32_t threads = (exec != nullptr && exec->impl != nullptr)
                                 ? static_cast<uint32_t>(exec->impl->workerCount())
                                 : 1u;
    ScopedFragmentMetric metric(CB11_FRAG_SVNET_S,
                                batch != nullptr ? batch->B : 0u,
                                0u,
                                threads);
    if (net == nullptr || batch == nullptr || out_embeddings == nullptr) {
        setLastError("cb11_svnet_encode_s: null argument");
        return metric.finish(CB11_ERR_ARG);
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
    if (!st.ok()) return metric.finish(mapError(st));
    return metric.finish(CB11_OK);
}

cb11_status_t cb11_extract_span(const cb11_sent_view_t* sent,
                                int32_t hole,
                                const uint8_t* anchor_mask,
                                int32_t* out_indices,
                                uint32_t* inout_len) {
    ScopedFragmentMetric metric(CB11_FRAG_SPAN,
                                sent != nullptr ? sent->n_tokens : 0u,
                                0u,
                                1u);
    if (sent == nullptr || out_indices == nullptr || inout_len == nullptr) {
        setLastError("cb11_extract_span: null argument");
        return metric.finish(CB11_ERR_ARG);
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
    if (!gRes.ok()) return metric.finish(mapError(gRes.error()));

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
        return metric.finish(CB11_ERR_ARG);
    }
    for (std::size_t i = 0; i < spanIdx.size(); ++i) out_indices[i] = spanIdx[i];
    *inout_len = static_cast<uint32_t>(spanIdx.size());
    return metric.finish(CB11_OK);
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

cb11_status_t cb11_metrics_snapshot(cb11_metrics_snapshot_t* out) {
    if (out == nullptr) {
        setLastError("cb11_metrics_snapshot: out is null");
        return CB11_ERR_ARG;
    }
    auto& st = telemetry();
    const auto now = std::chrono::steady_clock::now();
    const auto uptime = std::chrono::duration_cast<std::chrono::nanoseconds>(now - st.startTime).count();

    out->abi_version    = CB11_ABI_VERSION;
    out->active_threads = st.activeThreads.load(std::memory_order_relaxed);
    out->uptime_ns      = uptime > 0 ? static_cast<uint64_t>(uptime) : 0u;
    for (uint32_t i = 0; i < static_cast<uint32_t>(CB11_FRAG_COUNT); ++i) {
        const auto& src = st.fragments[i];
        auto& dst = out->fragments[i];
        dst.calls      = src.calls.load(std::memory_order_relaxed);
        dst.errors     = src.errors.load(std::memory_order_relaxed);
        dst.total_ns   = src.totalNs.load(std::memory_order_relaxed);
        dst.max_ns     = src.maxNs.load(std::memory_order_relaxed);
        dst.active_now = src.activeNow.load(std::memory_order_relaxed);
        dst.reserved   = 0u;
    }
    out->last_fragment_id = st.lastFragmentId.load(std::memory_order_relaxed);
    out->reserved         = 0u;
    return CB11_OK;
}

void cb11_metrics_reset(void) {
    auto& st = telemetry();
    for (uint32_t i = 0; i < static_cast<uint32_t>(CB11_FRAG_COUNT); ++i) {
        auto& frag = st.fragments[i];
        frag.calls.store(0u, std::memory_order_relaxed);
        frag.errors.store(0u, std::memory_order_relaxed);
        frag.totalNs.store(0u, std::memory_order_relaxed);
        frag.maxNs.store(0u, std::memory_order_relaxed);
    }
    st.lastFragmentId.store(static_cast<uint32_t>(CB11_FRAG_COUNT), std::memory_order_relaxed);
}

cb11_status_t cb11_set_trace_callback(cb11_trace_fn fn, void* user_data) {
    auto& st = telemetry();
    if (fn == nullptr) {
        st.traceFn.store(nullptr, std::memory_order_release);
        st.traceUser.store(nullptr, std::memory_order_release);
    } else {
        st.traceUser.store(user_data, std::memory_order_release);
        st.traceFn.store(fn, std::memory_order_release);
    }
    return CB11_OK;
}

void cb11_log_write(cb11_log_level_t level, const char* component, const char* message) {
    if (level == CB11_LOG_OFF || message == nullptr) return;
    const char* comp = (component != nullptr && component[0] != '\0') ? component : "cb11";
    const std::string line = sanitizeLogLine(message);
    if (!line.empty()) {
        ithaca::log::Logger::instance().logFull(comp, mapLogLevel(level), line);
    }
}

void cb11_log_set_level(cb11_log_level_t level) {
    ithaca::log::Logger::instance().setMinSeverity(mapLogLevel(level));
}

cb11_status_t cb11_log_open_file(const char* path) {
    if (path == nullptr || path[0] == '\0') {
        setLastError("cb11_log_open_file: path is empty");
        return CB11_ERR_ARG;
    }
    clearLastError();
    const ithaca::Status st = ithaca::log::Logger::instance().openFile(path);
    if (!st.ok()) return mapError(st);
    return CB11_OK;
}

void cb11_log_close_file(void) {
    ithaca::log::Logger::instance().closeFile();
}

}  // extern "C"
