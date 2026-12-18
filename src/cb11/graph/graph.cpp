// @component cb11_graph
// @purpose   Implementace SentGraph (CSR deti, O(N^2) matice rel()), extractSpan() a renderSpan().
// @depends   -
// @thread    any
#include <ithaca/cb11/graph.h>

#include <algorithm>

namespace ithaca::cb11 {

namespace {

bool containsId(const std::vector<int32_t>& ids, int32_t val) noexcept {
    return std::find(ids.begin(), ids.end(), val) != ids.end();
}

}  // namespace

ithaca::Result<SentGraph> SentGraph::build(std::span<const int32_t> upos,
                                           std::span<const int32_t> dep,
                                           std::span<const int32_t> sub,
                                           std::span<const int32_t> head,
                                           std::span<const uint8_t> spaceAfter,
                                           std::vector<std::string> forms) {
    const std::size_t n = head.size();
    if (upos.size() != n || dep.size() != n || sub.size() != n) {
        return ithaca::makeError(ithaca::ErrorCode::InvalidArgument, "SentGraph: mismatched array lengths");
    }

    SentGraph g;
    g.upos.assign(upos.begin(), upos.end());
    g.dep.assign(dep.begin(), dep.end());
    g.sub.assign(sub.begin(), sub.end());
    g.head.assign(head.begin(), head.end());
    if (!spaceAfter.empty()) {
        if (spaceAfter.size() != n) {
            return ithaca::makeError(ithaca::ErrorCode::InvalidArgument, "SentGraph: mismatched spaceAfter length");
        }
        g.spaceAfter.assign(spaceAfter.begin(), spaceAfter.end());
    } else {
        g.spaceAfter.assign(n, 1u);
    }
    g.forms = std::move(forms);

    // Sestavit CSR deti v poradi indexu.
    std::vector<uint32_t> counts(n, 0u);
    for (std::size_t j = 0; j < n; ++j) {
        const int32_t h = g.head[j];
        if (h >= 0 && static_cast<std::size_t>(h) < n) {
            counts[static_cast<std::size_t>(h)]++;
        }
    }
    g.childOffsets.resize(n + 1, 0u);
    for (std::size_t i = 0; i < n; ++i) {
        g.childOffsets[i + 1] = g.childOffsets[i] + counts[i];
    }
    g.childIndices.resize(g.childOffsets[n], 0);
    std::vector<uint32_t> cursor = g.childOffsets;
    for (std::size_t j = 0; j < n; ++j) {
        const int32_t h = g.head[j];
        if (h >= 0 && static_cast<std::size_t>(h) < n) {
            g.childIndices[cursor[static_cast<std::size_t>(h)]++] = static_cast<int32_t>(j);
        }
    }

    // Hloubky s ochranou proti cyklum.
    g.depth.resize(n, 0);
    for (std::size_t i = 0; i < n; ++i) {
        g.depth[i] = static_cast<int32_t>(g.ancestors(static_cast<int32_t>(i)).size());
    }

    return g;
}

std::span<const int32_t> SentGraph::children(int32_t i) const noexcept {
    if (i < 0 || static_cast<std::size_t>(i) >= size()) return {};
    const uint32_t beg = childOffsets[static_cast<std::size_t>(i)];
    const uint32_t end = childOffsets[static_cast<std::size_t>(i) + 1];
    return std::span<const int32_t>(childIndices.data() + beg, end - beg);
}

std::vector<int32_t> SentGraph::ancestors(int32_t i) const {
    const std::size_t n = size();
    if (i < 0 || static_cast<std::size_t>(i) >= n) return {};
    std::vector<int32_t> out;
    std::vector<uint8_t> seen(n, 0u);
    seen[static_cast<std::size_t>(i)] = 1u;
    int32_t h = head[static_cast<std::size_t>(i)];
    while (h >= 0 && static_cast<std::size_t>(h) < n && !seen[static_cast<std::size_t>(h)]) {
        out.push_back(h);
        seen[static_cast<std::size_t>(h)] = 1u;
        h = head[static_cast<std::size_t>(h)];
    }
    return out;
}

std::vector<int32_t> SentGraph::subtree(int32_t i) const {
    const std::size_t n = size();
    if (i < 0 || static_cast<std::size_t>(i) >= n) return {};
    std::vector<uint8_t> seen(n, 0u);
    std::vector<int32_t> todo;
    std::vector<int32_t> out;
    seen[static_cast<std::size_t>(i)] = 1u;
    todo.push_back(i);
    out.push_back(i);
    while (!todo.empty()) {
        const int32_t x = todo.back();
        todo.pop_back();
        for (int32_t c : children(x)) {
            if (!seen[static_cast<std::size_t>(c)]) {
                seen[static_cast<std::size_t>(c)] = 1u;
                todo.push_back(c);
                out.push_back(c);
            }
        }
    }
    std::sort(out.begin(), out.end());
    return out;
}

std::vector<int32_t> SentGraph::computeRel() const {
    const std::size_t n = size();
    std::vector<int32_t> rel(n * n, kTreeFar);

    std::vector<std::vector<int32_t>> ancs(n);
    std::vector<std::vector<int32_t>> ancPos(n, std::vector<int32_t>(n, -1));
    for (std::size_t i = 0; i < n; ++i) {
        auto a = ancestors(static_cast<int32_t>(i));
        ancs[i].reserve(a.size() + 1);
        ancs[i].push_back(static_cast<int32_t>(i));
        ancs[i].insert(ancs[i].end(), a.begin(), a.end());
        for (std::size_t d = 0; d < ancs[i].size(); ++d) {
            ancPos[i][static_cast<std::size_t>(ancs[i][d])] = static_cast<int32_t>(d);
        }
    }

    for (std::size_t i = 0; i < n; ++i) {
        const auto& ai = ancs[i];
        for (std::size_t j = 0; j < n; ++j) {
            const auto& posJ = ancPos[j];
            for (std::size_t up = 0; up < ai.size(); ++up) {
                const int32_t dn = posJ[static_cast<std::size_t>(ai[up])];
                if (dn >= 0) {
                    const int32_t u = std::min<int32_t>(static_cast<int32_t>(up), kTreeClip);
                    const int32_t d = std::min<int32_t>(dn, kTreeClip);
                    rel[i * n + j] = 1 + u * (kTreeClip + 1) + d;
                    break;
                }
            }
        }
    }
    return rel;
}

std::vector<int32_t> extractSpan(const SentGraph& sent,
                                 int32_t hole,
                                 std::span<const int32_t> anchors,
                                 const SpanRoles& roles) {
    const std::size_t n = sent.size();
    if (hole < 0 || static_cast<std::size_t>(hole) >= n) return {};

    std::vector<uint8_t> isAnchor(n, 0u);
    for (int32_t a : anchors) {
        if (a >= 0 && static_cast<std::size_t>(a) < n && a != hole) {
            isAnchor[static_cast<std::size_t>(a)] = 1u;
        }
    }

    auto isNominalOrNumOrSym = [&](int32_t idx) {
        const int32_t u = sent.upos[static_cast<std::size_t>(idx)];
        return containsId(roles.nominalUpos, u)
            || containsId(roles.numUpos, u)
            || containsId(roles.symUpos, u);
    };

    int32_t rootJ = hole;
    while (containsId(roles.numDep, sent.dep[static_cast<std::size_t>(rootJ)])) {
        const int32_t h = sent.head[static_cast<std::size_t>(rootJ)];
        if (h < 0 || static_cast<std::size_t>(h) >= n || !isNominalOrNumOrSym(h)) break;
        rootJ = h;
        isAnchor[static_cast<std::size_t>(rootJ)] = 0u;
    }

    auto attachedNumDot = [&](int32_t idx) -> bool {
        if (idx <= 0 || static_cast<std::size_t>(idx) >= n) return false;
        if (!containsId(roles.punctDep, sent.dep[static_cast<std::size_t>(idx)])) return false;
        if (static_cast<std::size_t>(idx) < sent.forms.size() && sent.forms[static_cast<std::size_t>(idx)] != ".") {
            return false;
        }
        if (sent.spaceAfter[static_cast<std::size_t>(idx - 1)] != 0u) return false;
        return (static_cast<std::size_t>(idx) + 1 < n)
            && containsId(roles.numUpos, sent.upos[static_cast<std::size_t>(idx - 1)]);
    };

    std::vector<uint8_t> seen(n, 0u);
    std::vector<int32_t> keep;
    std::vector<int32_t> todo;
    auto push = [&](int32_t node) {
        if (!seen[static_cast<std::size_t>(node)]) {
            seen[static_cast<std::size_t>(node)] = 1u;
            keep.push_back(node);
            todo.push_back(node);
        }
    };
    push(rootJ);
    if (hole != rootJ) push(hole);

    while (!todo.empty()) {
        const int32_t x = todo.back();
        todo.pop_back();
        for (int32_t c : sent.children(x)) {
            if (attachedNumDot(c)) {
                push(c);
                continue;
            }
            const auto sub = sent.subtree(c);
            bool subHasAnchor = false;
            bool subHasPred = false;
            for (int32_t k : sub) {
                if (isAnchor[static_cast<std::size_t>(k)]) subHasAnchor = true;
                if (containsId(roles.predUpos, sent.upos[static_cast<std::size_t>(k)])) subHasPred = true;
            }
            const bool isUnitOfNum = containsId(roles.numUpos, sent.upos[static_cast<std::size_t>(x)])
                                  && containsId(roles.nmodDep, sent.dep[static_cast<std::size_t>(c)])
                                  && containsId(roles.nominalUpos, sent.upos[static_cast<std::size_t>(c)]);
            const bool isTightNp = isNominalOrNumOrSym(x)
                                && containsId(roles.tightNpDep, sent.dep[static_cast<std::size_t>(c)])
                                && !subHasPred;
            if (!(isUnitOfNum || isTightNp)) {
                if (subHasAnchor) continue;
                if (x == rootJ && containsId(roles.answerDrop, sent.dep[static_cast<std::size_t>(c)])) continue;
            }
            push(c);
        }
        if (static_cast<std::size_t>(x) + 1 < n && attachedNumDot(x + 1)) {
            if (!seen[static_cast<std::size_t>(x + 1)]) {
                seen[static_cast<std::size_t>(x + 1)] = 1u;
                keep.push_back(x + 1);
            }
        }
    }

    const int32_t h = sent.head[static_cast<std::size_t>(hole)];
    if (containsId(roles.numDep, sent.dep[static_cast<std::size_t>(hole)]) &&
        h >= 0 && !seen[static_cast<std::size_t>(h)] && !isAnchor[static_cast<std::size_t>(h)]) {
        keep.push_back(h);
    }

    std::sort(keep.begin(), keep.end());
    keep.erase(std::unique(keep.begin(), keep.end()), keep.end());

    while (static_cast<int32_t>(keep.size()) > roles.maxSpan) {
        int32_t bestKid = -1;
        std::size_t bestCount = 0;
        for (int32_t c : sent.children(rootJ)) {
            if (c == hole || !std::binary_search(keep.begin(), keep.end(), c)) continue;
            const auto sub = sent.subtree(c);
            std::size_t cnt = 0;
            for (int32_t k : sub) {
                if (std::binary_search(keep.begin(), keep.end(), k)) ++cnt;
            }
            if (bestKid < 0 || cnt > bestCount || (cnt == bestCount && c < bestKid)) {
                bestKid = c;
                bestCount = cnt;
            }
        }
        if (bestKid < 0) break;
        const auto rm = sent.subtree(bestKid);
        keep.erase(std::remove_if(keep.begin(), keep.end(),
                                  [&](int32_t idx) { return std::binary_search(rm.begin(), rm.end(), idx); }),
                   keep.end());
    }

    while (keep.size() > 1 && containsId(roles.punctDep, sent.dep[static_cast<std::size_t>(keep.front())])) {
        keep.erase(keep.begin());
    }
    while (keep.size() > 1 && containsId(roles.punctDep, sent.dep[static_cast<std::size_t>(keep.back())])) {
        if (attachedNumDot(keep.back()) && std::binary_search(keep.begin(), keep.end(), keep.back() - 1)) {
            break;
        }
        keep.pop_back();
    }
    return keep;
}

std::string renderSpan(const SentGraph& sent, std::span<const int32_t> indices) {
    if (indices.empty() || sent.forms.empty()) return {};
    std::string out;
    for (std::size_t idx = 0; idx < indices.size(); ++idx) {
        const int32_t tok = indices[idx];
        if (tok < 0 || static_cast<std::size_t>(tok) >= sent.forms.size()) continue;
        out += sent.forms[static_cast<std::size_t>(tok)];
        if (idx + 1 < indices.size()) {
            const bool space = (static_cast<std::size_t>(tok) < sent.spaceAfter.size())
                ? (sent.spaceAfter[static_cast<std::size_t>(tok)] != 0u)
                : true;
            if (space) out.push_back(' ');
        }
    }
    return out;
}

}  // namespace ithaca::cb11
