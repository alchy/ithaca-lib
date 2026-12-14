// @component apssh_codec-tests
// @purpose   Prekladany priklad ze stranky docs/api/apssh_codec.md: slozeni, zakodovani a prisne dekodovani hodnoty CBOR.
// @depends   apssh_codec
#include <doctest.h>

#include <ithaca/apssh/codec/cbor.h>
#include <ithaca/apssh/codec/text.h>

#include <string>
#include <vector>

using namespace ithaca;
using namespace ithaca::apssh::codec;

TEST_CASE("priklad: zprava jako deterministicke CBOR a zpet") {
    // Slozeni: poradi vkladani nehraje roli, koder klice seradi.
    CborValue message = CborValue::map();
    message.set("type", CborValue::text("ping"));
    message.set("request_id", CborValue::unsignedInteger(8));
    const std::vector<uint8_t> bytes = encodeCbor(message);
    CHECK(toHexLower(bytes) == "a264747970656470696e676a726571756573745f696408");

    // Prisne dekodovani: cokoli mimo deterministicky tvar je chyba Format.
    const Result<CborValue> decoded = decodeCbor(bytes);
    REQUIRE(decoded.ok());
    const CborValue& map = decoded.value();
    REQUIRE(map.hasExactKeys({"type", "request_id"}));
    CHECK(std::string(map.find("type")->asText()) == "ping");
    CHECK(map.find("request_id")->asUnsigned() == 8);

    const Result<std::vector<uint8_t>> longer_form = fromHex("a16161" "1808");   // 8 zapsana dvema bajty
    REQUIRE(longer_form.ok());
    CHECK(decodeCbor(longer_form.value()).error().code == ErrorCode::Format);
}
