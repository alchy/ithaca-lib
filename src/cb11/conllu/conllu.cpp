// @component cb11_conllu
// @purpose   Implementace zero-copy parseru CoNLL-U.
// @depends   -
// @thread    any
#include <ithaca/cb11/conllu.h>

#include <charconv>

namespace ithaca::cb11 {

namespace {

bool parsePositiveInt(std::string_view sv, int32_t& out) noexcept {
    if (sv.empty()) return false;
    int32_t val = 0;
    const auto [ptr, ec] = std::from_chars(sv.data(), sv.data() + sv.size(), val);
    if (ec != std::errc{} || ptr != sv.data() + sv.size()) return false;
    out = val;
    return true;
}

bool containsSpaceAfterNo(std::string_view misc) noexcept {
    if (misc.empty() || misc == "_") return false;
    std::size_t pos = 0;
    while (pos < misc.size()) {
        const std::size_t bar = misc.find('|', pos);
        const std::string_view part = (bar == std::string_view::npos)
            ? misc.substr(pos)
            : misc.substr(pos, bar - pos);
        if (part == "SpaceAfter=No") return true;
        if (bar == std::string_view::npos) break;
        pos = bar + 1;
    }
    return false;
}

}  // namespace

ithaca::Result<std::vector<ConlluSentenceView>> parseConllu(std::string_view conlluText) {
    std::vector<ConlluSentenceView> sentences;
    ConlluSentenceView current;

    auto flushSentence = [&]() {
        if (!current.tokens.empty() || !current.text.empty()) {
            sentences.push_back(std::move(current));
            current = ConlluSentenceView{};
        }
    };

    std::size_t pos = 0;
    while (pos <= conlluText.size()) {
        const std::size_t nl = conlluText.find('\n', pos);
        std::string_view line = (nl == std::string_view::npos)
            ? conlluText.substr(pos)
            : conlluText.substr(pos, nl - pos);
        if (!line.empty() && line.back() == '\r') line.remove_suffix(1);

        if (line.empty()) {
            flushSentence();
        } else if (line.front() == '#') {
            constexpr std::string_view kTextPrefix = "# text = ";
            if (line.starts_with(kTextPrefix)) {
                current.text = line.substr(kTextPrefix.size());
            }
        } else {
            // Rozdelit na 10 tabem oddelenych sloupcu.
            std::string_view cols[10];
            std::size_t colIdx = 0;
            std::size_t start = 0;
            while (colIdx < 10 && start <= line.size()) {
                const std::size_t tab = line.find('\t', start);
                cols[colIdx++] = (tab == std::string_view::npos)
                    ? line.substr(start)
                    : line.substr(start, tab - start);
                if (tab == std::string_view::npos) break;
                start = tab + 1;
            }
            if (colIdx < 10) {
                return ithaca::makeError(ithaca::ErrorCode::Format, "conllu: expected 10 tab-separated columns");
            }

            // Preskocit viceslovne (1-2) a prazdne (1.1) tokeny.
            const std::string_view idStr = cols[0];
            if (idStr.find('-') == std::string_view::npos && idStr.find('.') == std::string_view::npos) {
                int32_t id = 0;
                int32_t head = 0;
                if (!parsePositiveInt(idStr, id) || id <= 0) {
                    return ithaca::makeError(ithaca::ErrorCode::Format, "conllu: invalid token id");
                }
                if (!parsePositiveInt(cols[6], head) || head < 0) {
                    return ithaca::makeError(ithaca::ErrorCode::Format, "conllu: invalid head index");
                }
                ConlluTokenView tok;
                tok.id = id;
                tok.form = cols[1];
                tok.lemma = cols[2];
                tok.upos = cols[3];
                tok.feats = cols[5];
                tok.head = head;
                tok.deprel = cols[7];
                tok.spaceAfter = !containsSpaceAfterNo(cols[9]);
                current.tokens.push_back(tok);
            }
        }

        if (nl == std::string_view::npos) break;
        pos = nl + 1;
    }

    flushSentence();
    return sentences;
}

}  // namespace ithaca::cb11
