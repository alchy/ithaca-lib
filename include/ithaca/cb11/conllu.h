// @component cb11_conllu
// @purpose   L1 fragment: zero-copy parser formatu CoNLL-U bez I/O a bez zavislosti na jazyce.
// @depends   core
// @thread    any
//
// Parsuje text CoNLL-U (vystup UDPipe 2) do pohledu std::string_view nad puvodnim bufferem.
// Ignoruje viceslovne tokeny (1-2) a prazdne uzly (1.1), rozpozna komentar "# text = ..."
// a priznak "SpaceAfter=No" ve sloupci MISC.
#pragma once

#include <cstdint>
#include <string_view>
#include <vector>

#include <ithaca/core/result.h>

namespace ithaca::cb11 {

struct ConlluTokenView {
    int32_t          id = 0;         // 1-based ID z CoNLL-U
    std::string_view form;
    std::string_view lemma;
    std::string_view upos;
    std::string_view feats;
    int32_t          head = 0;       // 1-based rodic (0 = root)
    std::string_view deprel;
    bool             spaceAfter = true;
};

struct ConlluSentenceView {
    std::string_view             text;
    std::vector<ConlluTokenView> tokens;
};

// Parsuje jednu nebo vice vet v CoNLL-U textu. Pohledy ukazuju primo do vstupniho `conlluText`.
ithaca::Result<std::vector<ConlluSentenceView>> parseConllu(std::string_view conlluText);

}  // namespace ithaca::cb11
