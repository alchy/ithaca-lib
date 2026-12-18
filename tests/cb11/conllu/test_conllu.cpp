// @component cb11_conllu-tests
// @purpose   Jednotkove testy zero-copy parseru CoNLL-U.
// @depends   cb11_conllu
// @thread    any
#include <doctest.h>

#include <ithaca/cb11/conllu.h>

TEST_CASE("cb11_conllu: parses sentence, skips multiword tokens, honors SpaceAfter=No") {
    constexpr const char* kSample =
        "# text = Karel zemřel.\n"
        "1\tKarel\tKarel\tPROPN\t_\tCase=Nom\t2\tnsubj\t_\t_\n"
        "1-2\taby\t_\t_\t_\t_\t_\t_\t_\t_\n"
        "2\tzemřel\tzemřít\tVERB\t_\tVerbForm=Part\t0\troot\t_\tSpaceAfter=No\n"
        "3\t.\t.\tPUNCT\t_\t_\t2\tpunct\t_\t_\n";

    auto res = ithaca::cb11::parseConllu(kSample);
    REQUIRE(res.ok());
    REQUIRE(res.value().size() == 1);
    const auto& s = res.value()[0];
    CHECK(s.text == "Karel zemřel.");
    REQUIRE(s.tokens.size() == 3);
    CHECK(s.tokens[0].lemma == "Karel");
    CHECK(s.tokens[0].spaceAfter == true);
    CHECK(s.tokens[1].head == 0);
    CHECK(s.tokens[1].spaceAfter == false);
    CHECK(s.tokens[2].upos == "PUNCT");
}
