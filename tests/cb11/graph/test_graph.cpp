// @component cb11_graph-tests
// @purpose   Zlate testy parity cb11_graph (depth, CSR deti a matice rel()) vuci span_golden.json.
// @depends   cb11_graph
// @thread    any
#include <doctest.h>

#include <fstream>
#include <string>
#include <vector>

#include <ithaca/cb11/graph.h>
#include <nlohmann/json.hpp>

TEST_CASE("cb11_graph: bit-exact depth and rel() parity against span_golden.json") {
    const std::string path = std::string(CB11_TEST_FIXTURE_DIR) + "/span_golden.json";
    std::ifstream ifs(path);
    REQUIRE(ifs.good());
    const auto doc = nlohmann::json::parse(ifs);
    REQUIRE(doc.contains("cases"));
    REQUIRE(!doc["cases"].empty());

    for (const auto& c : doc["cases"]) {
        const auto upos  = c["upos"].get<std::vector<int32_t>>();
        const auto dep   = c["dep"].get<std::vector<int32_t>>();
        const auto sub   = c["sub"].get<std::vector<int32_t>>();
        const auto head  = c["head"].get<std::vector<int32_t>>();
        const auto expDepth = c["depth"].get<std::vector<int32_t>>();
        const auto expRel   = c["rel"].get<std::vector<std::vector<int32_t>>>();

        auto gRes = ithaca::cb11::SentGraph::build(upos, dep, sub, head);
        REQUIRE(gRes.ok());
        const auto& g = gRes.value();
        CHECK(g.depth == expDepth);

        const auto rel = g.computeRel();
        const std::size_t n = g.size();
        REQUIRE(rel.size() == n * n);
        for (std::size_t i = 0; i < n; ++i) {
            for (std::size_t j = 0; j < n; ++j) {
                CHECK(rel[i * n + j] == expRel[i][j]);
            }
        }
    }
}
