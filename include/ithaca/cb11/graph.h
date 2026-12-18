// @component cb11_graph
// @purpose   L2 fragment: reprezentace stromu vety (SentView), CSR deti, matice rel() a extrakce spanu.
// @depends   core
// @thread    any
//
// Cista grafova vrstva bez I/O a bez znalosti konkretniho jazyka.
// Vsechny ID kategorií (UPOS, deprel, sub) predava volajici z ud/roles.json.
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include <ithaca/core/result.h>

namespace ithaca::cb11 {

inline constexpr int32_t kTreeClip = 3;
inline constexpr int32_t kTreeFar  = 1 + (kTreeClip + 1) * (kTreeClip + 1);  // 17
inline constexpr int32_t kTreeNRel = kTreeFar + 1;                            // 18

// Nemodifikovatelny, cash-friendly pohled na syntakticky strom jedne vety.
struct SentGraph {
    std::vector<int32_t> upos;
    std::vector<int32_t> dep;
    std::vector<int32_t> sub;
    std::vector<int32_t> head;        // 0-based rodic, -1 pro koren
    std::vector<int32_t> depth;
    std::vector<uint8_t> spaceAfter;  // 1 = mezera za tokenem, 0 = bez mezery
    std::vector<std::string> forms;

    // CSR (Compressed Sparse Row) reprezentace deti kazdeho uzlu.
    std::vector<uint32_t> childOffsets;  // velikost N + 1
    std::vector<int32_t>  childIndices;

    std::size_t size() const noexcept { return head.size(); }

    // Sestavi SentGraph z poli ID a rodicu (spocita CSR deti a hloubky).
    static ithaca::Result<SentGraph> build(std::span<const int32_t> upos,
                                           std::span<const int32_t> dep,
                                           std::span<const int32_t> sub,
                                           std::span<const int32_t> head,
                                           std::span<const uint8_t> spaceAfter = {},
                                           std::vector<std::string> forms = {});

    // Vrati deti uzlu i v poradi indexu.
    std::span<const int32_t> children(int32_t i) const noexcept;

    // Vrati predky uzlu i od bezprostredniho rodice ke koreni (s ochranou proti cyklum).
    std::vector<int32_t> ancestors(int32_t i) const;

    // Vrati serazeny seznam vsech uzlu v podstromu uzlu i (vcetne i).
    std::vector<int32_t> subtree(int32_t i) const;

    // Spocita matici stromovych relaci (N x N, row-major) shodnou bit-po-bitu s Python Sent.rel().
    // Hodnota: 1 + min(up, 3) * 4 + min(dn, 3), nebo kTreeFar (17) bez spolecneho predka.
    std::vector<int32_t> computeRel() const;
};

// Konfigurace ID roli pro extrakci odpovedniho spanu (odpovida cb11/dna/ud/roles.json).
struct SpanRoles {
    std::vector<int32_t> answerDrop;
    std::vector<int32_t> punctDep;
    std::vector<int32_t> numDep;
    std::vector<int32_t> numUpos;
    std::vector<int32_t> symUpos;
    std::vector<int32_t> nominalUpos;
    std::vector<int32_t> nmodDep;
    std::vector<int32_t> tightNpDep;
    std::vector<int32_t> predUpos;
    std::vector<int32_t> copDep;
    int32_t              maxSpan = 12;
};

// Extrahuje serazene indexy odpovedniho spanu kolem uzlu `hole` bez vetvi obsahujicich `anchors`.
std::vector<int32_t> extractSpan(const SentGraph& sent,
                                 int32_t hole,
                                 std::span<const int32_t> anchors,
                                 const SpanRoles& roles);

// Sestavi cisty text z vybranych indexu tokenu podle priznaku `spaceAfter`.
std::string renderSpan(const SentGraph& sent, std::span<const int32_t> indices);

}  // namespace ithaca::cb11
