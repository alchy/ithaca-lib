// @component core-tests
// @purpose   Test Base32 (vektory RFC 4648, kap. 10) a Crockford Base32 (abeceda a aliasy podle specifikace): kodovani, striktni dekodovani a negativni pripady.
// @depends   core
#include <doctest.h>

#include <ithaca/core/base32.h>
#include <ithaca/core/result.h>

#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

using namespace ithaca;
using core::Base32Padding;
using core::CrockfordInput;

namespace {

std::vector<uint8_t> bytesOf(std::string_view text) { return std::vector<uint8_t>(text.begin(), text.end()); }

ErrorCode base32Error(std::string_view text, Base32Padding padding) {
    const auto decoded = core::base32Decode(text, padding);
    return decoded.ok() ? ErrorCode::Ok : decoded.error().code;
}

ErrorCode crockfordError(std::string_view text, CrockfordInput input = CrockfordInput::Canonical) {
    const auto decoded = core::crockfordDecode(text, input);
    return decoded.ok() ? ErrorCode::Ok : decoded.error().code;
}

}  // namespace

TEST_CASE("base32: RFC 4648 kap. 10") {
    const std::pair<const char*, const char*> vectors[] = {
        {"", ""},           {"f", "MY======"},       {"fo", "MZXQ===="}, {"foo", "MZXW6==="},
        {"foob", "MZXW6YQ="}, {"fooba", "MZXW6YTB"}, {"foobar", "MZXW6YTBOI======"},
    };
    for (const auto& [plain, encoded] : vectors) {
        CHECK(core::base32Encode(bytesOf(plain)) == encoded);
        const auto decoded = core::base32Decode(encoded);
        REQUIRE(decoded.ok());
        CHECK(decoded.value() == bytesOf(plain));
        // Bez vyplne: tytez znaky bez '='.
        std::string unpadded = encoded;
        unpadded.erase(unpadded.find_last_not_of('=') + 1);
        if (std::string_view(encoded).empty()) unpadded.clear();
        CHECK(core::base32Encode(bytesOf(plain), Base32Padding::None) == unpadded);
        const auto decoded_unpadded = core::base32Decode(unpadded, Base32Padding::None);
        REQUIRE(decoded_unpadded.ok());
        CHECK(decoded_unpadded.value() == bytesOf(plain));
    }
}

TEST_CASE("base32: striktni dekodovani odmita vse krome kanonickeho zapisu") {
    CHECK(base32Error("my======", Base32Padding::Required) == ErrorCode::Format);        // mala pismena
    CHECK(base32Error("M1======", Base32Padding::Required) == ErrorCode::Format);        // znak mimo abecedu
    CHECK(base32Error("MZXW 6===", Base32Padding::Required) == ErrorCode::Format);       // mezera
    CHECK(base32Error("MY=====", Base32Padding::Required) == ErrorCode::Format);         // delka neni nasobek 8
    CHECK(base32Error("MY", Base32Padding::Required) == ErrorCode::Format);              // chybi vypln
    CHECK(base32Error("MY======", Base32Padding::None) == ErrorCode::Format);            // vypln navic
    CHECK(base32Error("MZ======", Base32Padding::Required) == ErrorCode::Format);        // nenulove doplnkove bity
    CHECK(base32Error("MYA=====", Base32Padding::Required) == ErrorCode::Format);        // 3 znaky = nemozna delka
    CHECK(base32Error("M=======", Base32Padding::Required) == ErrorCode::Format);        // 1 znak
    CHECK(base32Error("MY=A====", Base32Padding::Required) == ErrorCode::Format);        // vypln uprostred
    CHECK(base32Error("========", Base32Padding::Required) == ErrorCode::Format);        // jen vypln
    CHECK(base32Error("MZXW6YTB========", Base32Padding::Required) == ErrorCode::Format); // cely blok vyplne navic
    CHECK(base32Error("MZXW6YQ", Base32Padding::None) == ErrorCode::Ok);                 // "foob" bez vyplne
    CHECK(base32Error("MZXW6YR", Base32Padding::None) == ErrorCode::Format);             // nenulove doplnkove bity
}

TEST_CASE("base32: varianta Into pise do pameti volajiciho a hlida jeji velikost") {
    std::array<uint8_t, 6> buffer{};
    const auto written = core::base32DecodeInto("MZXW6YTBOI======", Base32Padding::Required, buffer);
    REQUIRE(written.ok());
    CHECK(written.value() == 6);
    CHECK(std::vector<uint8_t>(buffer.begin(), buffer.end()) == bytesOf("foobar"));
    std::array<uint8_t, 5> small{};
    const auto too_small = core::base32DecodeInto("MZXW6YTBOI======", Base32Padding::Required, small);
    REQUIRE_FALSE(too_small.ok());
    CHECK(too_small.error().code == ErrorCode::InvalidArgument);
    CHECK(core::base32DecodedMaxSize(16) == 10);
    CHECK(core::base32DecodedMaxSize(10) == 6);
}

TEST_CASE("crockford: abeceda podle specifikace a poradi bitu RFC 4648") {
    // Hodnoty 0-31 (specifikace Crockford: 0-9, A-Z bez I, L, O, U).
    const std::string alphabet = "0123456789ABCDEFGHJKMNPQRSTVWXYZ";
    for (uint8_t value = 0; value < 32; ++value) {
        CHECK(core::crockfordSymbol(value) == alphabet[value]);
        CHECK(core::crockfordValue(alphabet[value]) == value);
    }
    CHECK(core::crockfordSymbol(32) == '\0');
    // Stejne bity jako Base32 RFC 4648, jen jina abeceda: "foobar" -> MZXW6YTBOI (RFC) -> CSQPYRK1E8.
    CHECK(core::crockfordEncode(bytesOf("foobar")) == "CSQPYRK1E8");
    CHECK(core::crockfordEncode(std::vector<uint8_t>{0xFF}) == "ZW");
    CHECK(core::crockfordEncode({}) == "");
    const auto decoded = core::crockfordDecode("CSQPYRK1E8");
    REQUIRE(decoded.ok());
    CHECK(decoded.value() == bytesOf("foobar"));
}

TEST_CASE("crockford: rezim Human - mala pismena, I/L = 1, O = 0, pomlcky") {
    CHECK(core::crockfordValue('i', CrockfordInput::Human) == 1);
    CHECK(core::crockfordValue('L', CrockfordInput::Human) == 1);
    CHECK(core::crockfordValue('o', CrockfordInput::Human) == 0);
    CHECK(core::crockfordValue('z', CrockfordInput::Human) == 31);
    CHECK(core::crockfordValue('U', CrockfordInput::Human) == -1);
    CHECK(core::crockfordValue('-', CrockfordInput::Human) == -1);
    CHECK(core::crockfordValue('i') == -1);   // kanonicky rezim aliasy nebere
    const auto human = core::crockfordDecode("csqp-yrkI-e8", CrockfordInput::Human);
    REQUIRE(human.ok());
    CHECK(human.value() == bytesOf("foobar"));
    const auto with_o = core::crockfordDecode("o0", CrockfordInput::Human);
    REQUIRE(with_o.ok());
    CHECK(with_o.value() == std::vector<uint8_t>{0});
}

TEST_CASE("crockford: striktni dekodovani - negativni pripady") {
    CHECK(crockfordError("csqpyrk1e8") == ErrorCode::Format);                          // mala pismena v kanonickem rezimu
    CHECK(crockfordError("CSQP-YRK1E8") == ErrorCode::Format);                         // pomlcka v kanonickem rezimu
    CHECK(crockfordError("CSQPYRKIE8") == ErrorCode::Format);                          // I v kanonickem rezimu
    CHECK(crockfordError("CSQPYRK1EU", CrockfordInput::Human) == ErrorCode::Format);   // U neni nikdy platne
    CHECK(crockfordError("CSQP YRK1E8", CrockfordInput::Human) == ErrorCode::Format);  // mezera
    CHECK(crockfordError("ZZ") == ErrorCode::Format);                                  // nenulove doplnkove bity
    CHECK(crockfordError("Z") == ErrorCode::Format);                                   // nemozna delka
    CHECK(crockfordError("ZZZ") == ErrorCode::Format);                                 // nemozna delka
    CHECK(crockfordError("C-S", CrockfordInput::Human) == ErrorCode::Format);          // 2 znaky + pomlcka: nenulove bity
}

TEST_CASE("crockford: StrictCaseInsensitive - mala pismena a pomlcky ano, I/L/O/U prisne odmitne") {
    CHECK(core::crockfordValue('a', CrockfordInput::StrictCaseInsensitive) == 10);
    CHECK(core::crockfordValue('z', CrockfordInput::StrictCaseInsensitive) == 31);
    CHECK(core::crockfordValue('I', CrockfordInput::StrictCaseInsensitive) == -1);
    CHECK(core::crockfordValue('i', CrockfordInput::StrictCaseInsensitive) == -1);
    CHECK(core::crockfordValue('L', CrockfordInput::StrictCaseInsensitive) == -1);
    CHECK(core::crockfordValue('l', CrockfordInput::StrictCaseInsensitive) == -1);
    CHECK(core::crockfordValue('O', CrockfordInput::StrictCaseInsensitive) == -1);
    CHECK(core::crockfordValue('o', CrockfordInput::StrictCaseInsensitive) == -1);
    CHECK(core::crockfordValue('U', CrockfordInput::StrictCaseInsensitive) == -1);
    CHECK(core::crockfordValue('u', CrockfordInput::StrictCaseInsensitive) == -1);

    const auto ok = core::crockfordDecode("csqp-yrk1-e8", CrockfordInput::StrictCaseInsensitive);
    REQUIRE(ok.ok());
    CHECK(ok.value() == bytesOf("foobar"));

    CHECK(crockfordError("csqp-yrkI-e8", CrockfordInput::StrictCaseInsensitive) == ErrorCode::Format);
    CHECK(crockfordError("csqp-yrkL-e8", CrockfordInput::StrictCaseInsensitive) == ErrorCode::Format);
    CHECK(crockfordError("csqp-yrkO-e8", CrockfordInput::StrictCaseInsensitive) == ErrorCode::Format);
    CHECK(crockfordError("csqp-yrkU-e8", CrockfordInput::StrictCaseInsensitive) == ErrorCode::Format);
}

TEST_CASE("crockford: bitovy proud MSB-first (202 bitu / 41 znaku a 120 bitu / 24 znaku) se seskupovanim") {
    CHECK(core::crockfordBitBufferSize(0) == 0);
    CHECK(core::crockfordBitBufferSize(24) == 15);   // 120 bitu
    CHECK(core::crockfordBitBufferSize(41) == 26);   // 205 bitu (napr. 202 bitu + 3 nulove dolni bity)

    // 120 bitu = 15 bajtu -> 24 znaku po 4 se 5 pomlckami.
    std::array<uint8_t, 15> phrase_bits{};
    for (size_t i = 0; i < phrase_bits.size(); ++i) phrase_bits[i] = static_cast<uint8_t>(0xA0 + i);
    const auto encoded_24 = core::crockfordEncodeBits(phrase_bits, 24, 4);
    REQUIRE(encoded_24.ok());
    CHECK(encoded_24.value().size() == 24 + 5);
    CHECK(encoded_24.value()[4] == '-');

    std::string messy = "  " + encoded_24.value() + "\n";
    for (char& ch : messy) {
        if (ch >= 'A' && ch <= 'Z') ch = static_cast<char>(ch - 'A' + 'a');
    }
    std::array<uint8_t, 15> decoded_24{};
    decoded_24.fill(0xFF);
    CHECK(core::crockfordDecodeBitsInto(messy, 24, CrockfordInput::StrictCaseInsensitive, decoded_24, true).ok());
    CHECK(decoded_24 == phrase_bits);

    // Bez skip_whitespace mezera selze a vystup se vynuluje.
    decoded_24.fill(0x77);
    CHECK(core::crockfordDecodeBitsInto(messy, 24, CrockfordInput::StrictCaseInsensitive, decoded_24, false).code ==
          ErrorCode::Format);
    CHECK(decoded_24 == std::array<uint8_t, 15>{});

    // 41 znaku (205 bitu -> 26 bajtu; dolni 3 bity posledniho bajtu po dekodovani jsou 0).
    std::array<uint8_t, 26> invite_bits{};
    for (size_t i = 0; i < invite_bits.size(); ++i) invite_bits[i] = static_cast<uint8_t>(0x13 * (i + 1));
    invite_bits[25] &= 0xF8u;   // horni 5 bitu posledniho bajtu (celkem 205 bitu)
    const auto encoded_41 = core::crockfordEncodeBits(invite_bits, 41, 5);
    REQUIRE(encoded_41.ok());
    CHECK(encoded_41.value().size() == 41 + 8);

    std::array<uint8_t, 26> decoded_41{};
    decoded_41.fill(0xEE);
    CHECK(core::crockfordDecodeBitsInto(encoded_41.value(), 41, CrockfordInput::StrictCaseInsensitive, decoded_41).ok());
    CHECK(decoded_41 == invite_bits);

    // Spatny pocet znaku nebo maly buffer.
    CHECK(core::crockfordEncodeBits(std::span<const uint8_t>(invite_bits).first(25), 41).error().code ==
          ErrorCode::InvalidArgument);
    CHECK(core::crockfordDecodeBitsInto(encoded_41.value(), 40, CrockfordInput::StrictCaseInsensitive, decoded_41).code ==
          ErrorCode::Format);
    CHECK(decoded_41 == std::array<uint8_t, 26>{});
    CHECK(core::crockfordDecodeBitsInto(encoded_41.value(), 41, CrockfordInput::StrictCaseInsensitive,
                                        std::span<uint8_t>(decoded_41).first(25))
              .code == ErrorCode::InvalidArgument);
}
