// @component cb11_c-tests
// @purpose   Testy plocheho C11 ABI sdilene knihovny libithaca_cb11 a runtime adapteru.
// @depends   cb11_c, cb11_runtime
// @thread    any
#include <doctest.h>

#include <atomic>
#include <cstring>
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
