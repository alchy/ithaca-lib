/* @component cb11_c
 * @purpose   L6 ploche C11 ABI sdilene knihovny libithaca_cb11 (Python ctypes/cffi, C/C++ aplikace).
 * @depends   -
 * @thread    any
 *
 * Hlavicka je cista podmnozina C11: lze ji primo prelozit v C i predhodit cffi/ctypes.
 * Deklarace mezi znackami CB11-CDEF-BEGIN a CB11-CDEF-END jsou zamerne bez maker.
 */
#ifndef ITHACA_CB11_C_H
#define ITHACA_CB11_C_H

#include <stddef.h>
#include <stdint.h>

#if defined(_WIN32)
#  if defined(CB11_BUILDING_SHARED)
#    define CB11_API __declspec(dllexport)
#  elif defined(CB11_USE_SHARED)
#    define CB11_API __declspec(dllimport)
#  else
#    define CB11_API
#  endif
#elif defined(__GNUC__) || defined(__clang__)
#  define CB11_API __attribute__((visibility("default")))
#else
#  define CB11_API
#endif

#ifdef __cplusplus
extern "C" {
#endif

#define CB11_ABI_VERSION 1u

/* CB11-CDEF-BEGIN */

typedef enum cb11_status_t {
    CB11_OK          = 0,
    CB11_ERR_ARG     = 1,
    CB11_ERR_IO      = 2,
    CB11_ERR_FORMAT  = 3,
    CB11_ERR_OOM     = 4,
    CB11_ERR_VERSION = 5,
    CB11_ERR_STATE   = 6
} cb11_status_t;

typedef struct cb11_exec   cb11_exec_t;
typedef struct cb11_kg2net cb11_kg2net_t;
typedef struct cb11_svnet  cb11_svnet_t;

typedef struct cb11_kg2_batch_t {
    uint32_t B;
    uint32_t nq;
    uint32_t S;
    uint32_t L;
    uint32_t nf;

    const int64_t* q_upos;
    const int64_t* q_drel;
    const int64_t* q_sub;
    const int64_t* q_feats;
    const int64_t* q_depth;
    const float*   q_kinds;
    const int64_t* q_hole;
    const int64_t* q_whrel;
    const int64_t* q_rel;
    const uint8_t* q_mask;

    const int64_t* k_upos;
    const int64_t* k_drel;
    const int64_t* k_sub;
    const int64_t* k_feats;
    const int64_t* k_depth;
    const float*   k_kinds;
    const int64_t* k_rank;
    const int64_t* k_pos;
    const int64_t* k_topic;
    const int64_t* k_rel;
    const uint8_t* k_mask;
    const uint8_t* k_answer;
    const float*   k_sent_num;

    const float*   match;
} cb11_kg2_batch_t;

typedef struct cb11_sv_q_batch_t {
    uint32_t       B;
    uint32_t       L;
    const float*   vec;
    const int64_t* upos;
    const int64_t* drel;
    const int64_t* hole;
    const int64_t* seg;
    const float*   idf;
    const uint8_t* mask;
} cb11_sv_q_batch_t;

typedef struct cb11_sv_s_batch_t {
    uint32_t       B;
    uint32_t       L;
    const float*   vec;
    const int64_t* upos;
    const int64_t* drel;
    const float*   kinds;
    const int64_t* frame;
    const float*   idf;
    const uint8_t* mask;
} cb11_sv_s_batch_t;

typedef struct cb11_sent_view_t {
    uint32_t       n_tokens;
    const int32_t* upos;
    const int32_t* dep;
    const int32_t* sub;
    const int32_t* head;
    const uint8_t* space_after;
} cb11_sent_view_t;

/* Diagnostika a verze ABI */
CB11_API uint32_t    cb11_abi_version(void);
CB11_API const char* cb11_last_error(void);
CB11_API const char* cb11_blas_name(void);

/* Executor (vlakenny pool nebo inline pro threads == 1) */
CB11_API cb11_status_t cb11_exec_create(uint32_t threads, cb11_exec_t** out);
CB11_API void          cb11_exec_destroy(cb11_exec_t* exec);

/* Kg2Net inference nad .cb11bin */
CB11_API cb11_status_t cb11_kg2net_open(const char* cb11bin_path, cb11_kg2net_t** out);
CB11_API void          cb11_kg2net_destroy(cb11_kg2net_t* net);
CB11_API cb11_status_t cb11_kg2net_forward(const cb11_kg2net_t* net,
                                           const cb11_exec_t* exec,
                                           const cb11_kg2_batch_t* batch,
                                           float* out_node_logits,
                                           float* out_none_logits);

/* SearchViewNet dual-encoder nad .cb11bin */
CB11_API cb11_status_t cb11_svnet_open(const char* cb11bin_path, cb11_svnet_t** out);
CB11_API void          cb11_svnet_destroy(cb11_svnet_t* net);
CB11_API cb11_status_t cb11_svnet_encode_q(const cb11_svnet_t* net,
                                           const cb11_sv_q_batch_t* batch,
                                           float* out_embeddings);
CB11_API cb11_status_t cb11_svnet_encode_s(const cb11_svnet_t* net,
                                           const cb11_exec_t* exec,
                                           const cb11_sv_s_batch_t* batch,
                                           float* out_embeddings);

/* Grafova matice rel() a zakladni extrakce spanu */
CB11_API cb11_status_t cb11_extract_span(const cb11_sent_view_t* sent,
                                         int32_t hole,
                                         const uint8_t* anchor_mask,
                                         int32_t* out_indices,
                                         uint32_t* inout_len);

/* Introspekce modelu (vystupni dimenze a metadata konfigurace z .cb11bin) */
CB11_API uint32_t    cb11_svnet_out_dim(const cb11_svnet_t* net);
CB11_API const char* cb11_kg2net_config_json(const cb11_kg2net_t* net);
CB11_API const char* cb11_svnet_config_json(const cb11_svnet_t* net);

/* Telemetrie a zero-overhead tracing (lock-free atomicke citace, RT-safe) */
typedef enum cb11_fragment_id_t {
    CB11_FRAG_KG2NET  = 0,
    CB11_FRAG_SVNET_Q = 1,
    CB11_FRAG_SVNET_S = 2,
    CB11_FRAG_SPAN    = 3,
    CB11_FRAG_COUNT   = 4
} cb11_fragment_id_t;

typedef struct cb11_fragment_metrics_t {
    uint64_t calls;
    uint64_t errors;
    uint64_t total_ns;
    uint64_t max_ns;
    uint32_t active_now;
    uint32_t reserved;
} cb11_fragment_metrics_t;

typedef struct cb11_metrics_snapshot_t {
    uint32_t                abi_version;
    uint32_t                active_threads;
    uint64_t                uptime_ns;
    cb11_fragment_metrics_t fragments[4];
    uint32_t                last_fragment_id;
    uint32_t                reserved;
} cb11_metrics_snapshot_t;

typedef struct cb11_trace_event_t {
    uint32_t fragment_id;
    uint32_t phase;
    int32_t  status;
    uint32_t batch_size;
    uint64_t duration_ns;
    uint32_t candidates;
    uint32_t threads;
} cb11_trace_event_t;

typedef void (*cb11_trace_fn)(const cb11_trace_event_t* ev, void* user_data);

CB11_API cb11_status_t cb11_metrics_snapshot(cb11_metrics_snapshot_t* out);
CB11_API void          cb11_metrics_reset(void);
CB11_API cb11_status_t cb11_set_trace_callback(cb11_trace_fn fn, void* user_data);

/* Jednotne logovani pres ithaca::log (stejny format, kanaly, soubor i cerna skrinka) */
typedef enum cb11_log_level_t {
    CB11_LOG_DEBUG = 0,
    CB11_LOG_INFO  = 1,
    CB11_LOG_WARN  = 2,
    CB11_LOG_ERROR = 3,
    CB11_LOG_FATAL = 4,
    CB11_LOG_OFF   = 5
} cb11_log_level_t;

CB11_API void          cb11_log_write(cb11_log_level_t level, const char* component, const char* message);
CB11_API void          cb11_log_set_level(cb11_log_level_t level);
CB11_API cb11_status_t cb11_log_open_file(const char* path);
CB11_API void          cb11_log_close_file(void);

/* CB11-CDEF-END */

#ifdef __cplusplus
}
#endif

#endif /* ITHACA_CB11_C_H */
