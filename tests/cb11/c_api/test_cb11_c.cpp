// @component cb11_c-tests
// @purpose   Testy plocheho C11 ABI sdilene knihovny libithaca_cb11 a runtime adapteru.
// @depends   cb11_c, cb11_runtime
// @thread    any
#include <doctest.h>

#include <atomic>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include <ithaca/cb11/cb11_c.h>
#include <ithaca/cb11/runtime.h>

extern "C" uint32_t cb11_test_c_header_abi(void);

TEST_CASE("cb11_c: ABI version, BLAS name, executor lifecycle, error reporting") {
    CHECK(cb11_abi_version() == CB11_ABI_VERSION);
    CHECK(cb11_test_c_header_abi() == CB11_ABI_VERSION);
    CHECK(std::string(cb11_blas_name()).size() > 0);

    cb11_exec_t* ex = nullptr;
    CHECK(cb11_exec_create(2, &ex) == CB11_OK);
    REQUIRE(ex != nullptr);
    cb11_exec_destroy(ex);

    cb11_kg2net_t* missing = nullptr;
    CHECK(cb11_kg2net_open("/nonexistent/path/model.cb11bin", &missing) == CB11_ERR_IO);
    CHECK(missing == nullptr);
    CHECK(std::string(cb11_last_error()).find("MmapWeightStore") != std::string::npos);

    // Null-safe introspection helpers
    CHECK(cb11_svnet_out_dim(nullptr) == 0u);
    const char* kgCfg = cb11_kg2net_config_json(nullptr);
    REQUIRE(kgCfg != nullptr);
    CHECK(std::string(kgCfg).empty());
    const char* svCfg = cb11_svnet_config_json(nullptr);
    REQUIRE(svCfg != nullptr);
    CHECK(std::string(svCfg).empty());
}

TEST_CASE("cb11_c: cb11_extract_span works and reports small output buffer") {
    const int32_t upos[3] = {1, 2, 1};
    const int32_t dep[3]  = {1, 0, 2};
    const int32_t sub[3]  = {0, 0, 0};
    const int32_t head[3] = {2, 0, 2};
    const uint8_t sa[3]   = {1, 1, 0};
    const uint8_t anch[3] = {1, 0, 0};

    cb11_sent_view_t sent{};
    sent.n_tokens    = 3;
    sent.upos        = upos;
    sent.dep         = dep;
    sent.sub         = sub;
    sent.head        = head;
    sent.space_after = sa;

    int32_t outIdx[8] = {};
    uint32_t outLen = 8;
    CHECK(cb11_extract_span(&sent, 0, anch, outIdx, &outLen) == CB11_OK);
    CHECK(outLen <= 3u);

    // Null argument check
    CHECK(cb11_extract_span(nullptr, 0, anch, outIdx, &outLen) == CB11_ERR_ARG);
}

TEST_CASE("cb11_runtime: MemoryIndexStorage and ThreadPoolExecutor work cleanly") {
    ithaca::cb11::MemoryIndexStorage storage;
    CHECK(std::string(storage.backendName()) == "memory");
    const std::vector<uint8_t> payload = {1, 2, 3, 4};
    REQUIRE(storage.put("k1", payload).ok());
    CHECK(storage.count() == 1);
    auto got = storage.get("k1");
    REQUIRE(got.ok());
    CHECK(got.value() == payload);
    REQUIRE(storage.remove("k1").ok());
    CHECK(storage.count() == 0);

    ithaca::cb11::ThreadPoolExecutor pool(2);
    std::atomic<int> sum{0};
    pool.parallelFor(16, [&](std::size_t i) { sum.fetch_add(static_cast<int>(i), std::memory_order_relaxed); });
    CHECK(sum.load() == 120);
}

TEST_CASE("cb11_c: telemetry snapshot, reset, and trace callback lifecycle") {
    cb11_metrics_reset();

    cb11_metrics_snapshot_t snap{};
    CHECK(cb11_metrics_snapshot(nullptr) == CB11_ERR_ARG);
    REQUIRE(cb11_metrics_snapshot(&snap) == CB11_OK);
    CHECK(snap.abi_version == CB11_ABI_VERSION);
    CHECK(snap.active_threads == 0u);
    CHECK(snap.fragments[CB11_FRAG_SPAN].calls == 0u);
    CHECK(snap.fragments[CB11_FRAG_SPAN].errors == 0u);
    CHECK(snap.fragments[CB11_FRAG_SPAN].active_now == 0u);

    const int32_t upos[3] = {1, 2, 1};
    const int32_t dep[3]  = {1, 0, 2};
    const int32_t sub[3]  = {0, 0, 0};
    const int32_t head[3] = {2, 0, 2};
    const uint8_t sa[3]   = {1, 1, 0};
    const uint8_t anch[3] = {1, 0, 0};

    cb11_sent_view_t sent{};
    sent.n_tokens    = 3;
    sent.upos        = upos;
    sent.dep         = dep;
    sent.sub         = sub;
    sent.head        = head;
    sent.space_after = sa;

    int32_t outIdx[8] = {};
    uint32_t outLen = 8;
    CHECK(cb11_extract_span(&sent, 0, anch, outIdx, &outLen) == CB11_OK);
    CHECK(cb11_extract_span(nullptr, 0, anch, outIdx, &outLen) == CB11_ERR_ARG);

    REQUIRE(cb11_metrics_snapshot(&snap) == CB11_OK);
    CHECK(snap.fragments[CB11_FRAG_SPAN].calls == 2u);
    CHECK(snap.fragments[CB11_FRAG_SPAN].errors == 1u);
    CHECK(snap.fragments[CB11_FRAG_SPAN].active_now == 0u);
    CHECK(snap.fragments[CB11_FRAG_SPAN].total_ns >= snap.fragments[CB11_FRAG_SPAN].max_ns);
    CHECK(snap.last_fragment_id == static_cast<uint32_t>(CB11_FRAG_SPAN));

    // Trace callback receives begin/end events and unregisters cleanly with nullptr
    struct TraceLog {
        std::vector<cb11_trace_event_t> events;
    } log;

    auto cb = [](const cb11_trace_event_t* ev, void* user) {
        if (ev == nullptr || user == nullptr) return;
        static_cast<TraceLog*>(user)->events.push_back(*ev);
    };

    REQUIRE(cb11_set_trace_callback(cb, &log) == CB11_OK);
    outLen = 8;
    CHECK(cb11_extract_span(&sent, 0, anch, outIdx, &outLen) == CB11_OK);
    REQUIRE(log.events.size() == 2u);
    CHECK(log.events[0].fragment_id == static_cast<uint32_t>(CB11_FRAG_SPAN));
    CHECK(log.events[0].phase == 0u);
    CHECK(log.events[0].batch_size == 3u);
    CHECK(log.events[1].fragment_id == static_cast<uint32_t>(CB11_FRAG_SPAN));
    CHECK(log.events[1].phase == 1u);
    CHECK(log.events[1].status == static_cast<int32_t>(CB11_OK));

    // Unregister callback: further calls must not append events
    REQUIRE(cb11_set_trace_callback(nullptr, nullptr) == CB11_OK);
    outLen = 8;
    CHECK(cb11_extract_span(&sent, 0, anch, outIdx, &outLen) == CB11_OK);
    CHECK(log.events.size() == 2u);

    // Reset clears cumulative counters
    cb11_metrics_reset();
    REQUIRE(cb11_metrics_snapshot(&snap) == CB11_OK);
    CHECK(snap.fragments[CB11_FRAG_SPAN].calls == 0u);
    CHECK(snap.fragments[CB11_FRAG_SPAN].errors == 0u);
    CHECK(snap.fragments[CB11_FRAG_SPAN].total_ns == 0u);
    CHECK(snap.fragments[CB11_FRAG_SPAN].max_ns == 0u);
}

TEST_CASE("cb11_c: unified ithaca::log bridge writes to file and logs native errors") {
    const auto tmpPath = std::filesystem::temp_directory_path() / "ithaca_cb11_c_log_test.log";
    std::filesystem::remove(tmpPath);

    CHECK(cb11_log_open_file(nullptr) == CB11_ERR_ARG);
    REQUIRE(cb11_log_open_file(tmpPath.string().c_str()) == CB11_OK);
    cb11_log_set_level(CB11_LOG_INFO);
    cb11_log_write(CB11_LOG_ERROR, "cb11.test", "line1\nline2");

    // Triggering a native C ABI error must also be logged automatically on channel cb11.native
    cb11_kg2net_t* net = nullptr;
    CHECK(cb11_kg2net_open("/nonexistent/cb11_log_probe.cb11bin", &net) == CB11_ERR_IO);
    cb11_log_close_file();

    std::ifstream in(tmpPath);
    REQUIRE(in.good());
    const std::string content((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    std::filesystem::remove(tmpPath);

    CHECK(content.find("[cb11.test]") != std::string::npos);
    CHECK(content.find("line1 line2") != std::string::npos);
    CHECK(content.find("[cb11.native]") != std::string::npos);
}
