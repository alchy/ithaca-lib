// @component ap_codec-tests
// @purpose   Test kodeku CBOR: deterministicke kodovani, prisne odmitani nekanonickych tvaru a shoda se vsemi zlatymi vektory ap.
// @depends   ap_codec
#include <doctest.h>

#include "../support/ap_test_util.h"

#include <ithaca/ap/codec/cbor.h>

#include <string>
#include <vector>

using namespace ithaca;
using ap::codec::CborValue;
using ap::codec::decodeCbor;
using ap::codec::encodeCbor;
using ap_test::hexBytes;
using ap_test::toHex;

namespace {

std::string encodedHex(const CborValue& value) { return toHex(encodeCbor(value)); }

bool rejects(const char* hex) {
    const Result<CborValue> decoded = decodeCbor(hexBytes(hex));
    if (decoded.ok()) return false;
    return decoded.error().code == ErrorCode::Format;
}

// Porovna dekodovanou hodnotu s citelnou podobou ve vektorech (bajty jsou tam jako hex text).
void checkMatchesJson(const CborValue& value, const io::Json& json) {
    switch (value.type()) {
        case CborValue::Type::Unsigned:
            REQUIRE(json.is_number_unsigned());
            CHECK(value.asUnsigned() == json.get<uint64_t>());
            break;
        case CborValue::Type::Boolean:
            REQUIRE(json.is_boolean());
            CHECK(value.asBoolean() == json.get<bool>());
            break;
        case CborValue::Type::Text:
            REQUIRE(json.is_string());
            CHECK(std::string(value.asText()) == json.get<std::string>());
            break;
        case CborValue::Type::Bytes:
            REQUIRE(json.is_string());
            CHECK(toHex(value.asBytes()) == json.get<std::string>());
            break;
        case CborValue::Type::Array:
            REQUIRE(json.is_array());
            REQUIRE(value.size() == json.size());
            for (size_t i = 0; i < value.size(); ++i) checkMatchesJson(value.at(i), json.at(i));
            break;
        case CborValue::Type::Map:
            REQUIRE(json.is_object());
            REQUIRE(value.size() == json.size());
            for (size_t i = 0; i < value.size(); ++i) {
                CAPTURE(value.keyAt(i));
                REQUIRE(json.contains(value.keyAt(i)));
                checkMatchesJson(value.at(i), json.at(value.keyAt(i)));
            }
            break;
    }
}

// Dekoduje a znovu zakoduje: deterministicky tvar musi dat stejne bajty.
CborValue checkRoundTrip(const std::vector<uint8_t>& bytes) {
    const Result<CborValue> decoded = decodeCbor(bytes);
    REQUIRE_MESSAGE(decoded.ok(), errorText(decoded.error()));
    CHECK(toHex(encodeCbor(decoded.value())) == toHex(bytes));
    return decoded.value();
}

}  // namespace

TEST_CASE("koder: nejkratsi zapis cisel a delek (priklady z RFC 8949)") {
    CHECK(encodedHex(CborValue::unsignedInteger(0)) == "00");
    CHECK(encodedHex(CborValue::unsignedInteger(23)) == "17");
    CHECK(encodedHex(CborValue::unsignedInteger(24)) == "1818");
    CHECK(encodedHex(CborValue::unsignedInteger(255)) == "18ff");
    CHECK(encodedHex(CborValue::unsignedInteger(256)) == "190100");
    CHECK(encodedHex(CborValue::unsignedInteger(65535)) == "19ffff");
    CHECK(encodedHex(CborValue::unsignedInteger(65536)) == "1a00010000");
    CHECK(encodedHex(CborValue::unsignedInteger(4294967295ull)) == "1affffffff");
    CHECK(encodedHex(CborValue::unsignedInteger(4294967296ull)) == "1b0000000100000000");
    CHECK(encodedHex(CborValue::unsignedInteger(18446744073709551615ull)) == "1bffffffffffffffff");
    CHECK(encodedHex(CborValue::boolean(false)) == "f4");
    CHECK(encodedHex(CborValue::boolean(true)) == "f5");
    CHECK(encodedHex(CborValue::bytes(hexBytes("01020304"))) == "4401020304");
    CHECK(encodedHex(CborValue::bytes({})) == "40");
    CHECK(encodedHex(CborValue::text("")) == "60");
    CHECK(encodedHex(CborValue::text("IETF")) == "6449455446");
    CHECK(encodedHex(CborValue::text("\xC3\xBC")) == "62c3bc");
    CHECK(encodedHex(CborValue::array()) == "80");
    CHECK(encodedHex(CborValue::map()) == "a0");

    CborValue array = CborValue::array();
    array.append(CborValue::unsignedInteger(1)).append(CborValue::unsignedInteger(2)).append(CborValue::unsignedInteger(3));
    CHECK(encodedHex(array) == "83010203");

    // Delka 24 bajtu uz potrebuje jeden bajt delky navic.
    CHECK(encodedHex(CborValue::bytes(std::vector<uint8_t>(24, 0xAA))).substr(0, 4) == "5818");
}

TEST_CASE("koder: klice mapy se radi podle bajtu zakodovaneho klice, ne podle poradi vlozeni") {
    CborValue map = CborValue::map();
    map.set("version", CborValue::unsignedInteger(1));
    map.set("b", CborValue::unsignedInteger(2));
    map.set("aa", CborValue::unsignedInteger(3));
    map.set("a", CborValue::unsignedInteger(4));
    // Kratsi klic je driv (delka je v prvnim bajtu), stejne dlouhe podle bajtu.
    CHECK(encodedHex(map) == "a4" "616104" "616202" "62616103" "6776657273696f6e01");

    // Stejny klic podruhe hodnotu prepise - mapa nikdy nema dva stejne klice.
    map.set("a", CborValue::unsignedInteger(5));
    CHECK(map.size() == 4);
    CHECK(encodedHex(map) == "a4" "616105" "616202" "62616103" "6776657273696f6e01");
    REQUIRE(map.find("aa") != nullptr);
    CHECK(map.find("aa")->asUnsigned() == 3);
    CHECK(map.find("missing") == nullptr);
    CHECK(map.hasExactKeys({"a", "aa", "b", "version"}));
    CHECK_FALSE(map.hasExactKeys({"a", "aa", "b"}));
    CHECK_FALSE(map.hasExactKeys({"a", "aa", "b", "other"}));
}

TEST_CASE("dekoder: platne hodnoty a pristup k obsahu") {
    const Result<CborValue> decoded = decodeCbor(hexBytes("a3616101616282f5f461634401020304"));
    REQUIRE(decoded.ok());
    const CborValue& map = decoded.value();
    REQUIRE(map.isMap());
    REQUIRE(map.size() == 3);
    CHECK(map.keyAt(0) == "a");
    CHECK(map.at(0).asUnsigned() == 1);
    REQUIRE(map.find("b") != nullptr);
    REQUIRE(map.find("b")->isArray());
    CHECK(map.find("b")->at(0).asBoolean());
    CHECK_FALSE(map.find("b")->at(1).asBoolean());
    CHECK(map.find("c")->isBytesOfSize(4));
    CHECK_FALSE(map.find("c")->isBytesOfSize(5));
    // Pristup jinym typem nic nevrati.
    CHECK(map.asUnsigned() == 0);
    CHECK(map.asText().empty());
    CHECK(map.find("a")->size() == 0);
}

TEST_CASE("dekoder odmita vse mimo deterministicky tvar") {
    SUBCASE("cislo nebo delka v delsim tvaru") {
        CHECK(rejects("1801"));                  // 1 jako 0x18 0x01
        CHECK(rejects("1817"));                  // 23
        CHECK(rejects("1900ff"));                // 255 ve dvou bajtech
        CHECK(rejects("1a0000ffff"));            // 65535 ve ctyrech
        CHECK(rejects("1b00000000ffffffff"));    // 2^32-1 v osmi
        CHECK(rejects("580141"));                // delka bajtu 1 jako 0x58 0x01
        CHECK(rejects("780161"));                // delka textu
        CHECK(rejects("980101"));                // delka pole
        CHECK(rejects("b801616101"));            // delka mapy
    }
    SUBCASE("neurcite delky a rezervovane hodnoty") {
        CHECK(rejects("5f4101ff"));              // bajty neurcite delky
        CHECK(rejects("7f6161ff"));              // text neurcite delky
        CHECK(rejects("9f01ff"));                // pole neurcite delky
        CHECK(rejects("bf616101ff"));            // mapa neurcite delky
        CHECK(rejects("1c"));
        CHECK(rejects("1f"));
        CHECK(rejects("ff"));
    }
    SUBCASE("klice mapy: neserazene, opakovane, jiny typ nez text") {
        CHECK(rejects("a2616201616101"));        // "b" pred "a"
        CHECK(rejects("a2616101616102"));        // "a" dvakrat
        CHECK(rejects("a262616101616102"));      // "aa" pred "a" (delsi klic driv)
        CHECK(rejects("a10101"));                // ciselny klic
        CHECK(rejects("a1410101"));              // klic jako bajty
    }
    SUBCASE("typy, ktere protokol nepouziva") {
        CHECK(rejects("20"));                    // zaporne cislo -1
        CHECK(rejects("c001"));                  // tag
        CHECK(rejects("d82a01"));                // tag 42
        CHECK(rejects("f6"));                    // null
        CHECK(rejects("f7"));                    // undefined
        CHECK(rejects("f93c00"));                // float16 1.0
        CHECK(rejects("fa3f800000"));            // float32
        CHECK(rejects("fb3ff0000000000000"));    // float64
        CHECK(rejects("e0"));                    // jednoducha hodnota 0
        CHECK(rejects("f8ff"));                  // jednoducha hodnota 255
    }
    SUBCASE("zbytek za koncem, zkraceny a prazdny vstup") {
        CHECK(rejects(""));
        CHECK(rejects("0000"));                  // dve polozky
        CHECK(rejects("f500"));
        CHECK(rejects("18"));                    // chybi bajt cisla
        CHECK(rejects("4401"));                  // bajty kratsi nez delka
        CHECK(rejects("6261"));                  // text kratsi nez delka
        CHECK(rejects("8201"));                  // pole se dvema prvky, jen jeden
        CHECK(rejects("a16161"));                // mapa bez hodnoty
        CHECK(rejects("5b7fffffffffffffff"));    // obrovska delka bez dat
        CHECK(rejects("9b7fffffffffffffff"));    // obrovske pole bez dat
        CHECK(rejects("bb7fffffffffffffff"));    // obrovska mapa bez dat
    }
    SUBCASE("neplatne UTF-8 v textu") {
        CHECK(rejects("61ff"));
        CHECK(rejects("62c0af"));                // delsi tvar znaku '/'
        CHECK(rejects("63eda080"));              // nahradni par U+D800
        CHECK(rejects("64f4908080"));            // nad U+10FFFF
        CHECK(rejects("61c3"));                  // nedokonceny znak
        CHECK(rejects("a162c3286101"));          // neplatny text jako klic
    }
}

TEST_CASE("dekoder: hloubka vnoreni je omezena") {
    // 8 poli v sobe (hloubky 0-7) a cislo na dne (hloubka 8) je jeste v mezi; o jedno pole vic uz ne.
    std::string allowed;
    for (int i = 0; i < ap::codec::kCborMaxDepth; ++i) allowed += "81";
    CHECK(decodeCbor(hexBytes(allowed + "00")).ok());
    CHECK(decodeCbor(hexBytes(allowed + "8100")).ok() == false);
}

TEST_CASE("zlate vektory: kazde CBOR z fixtures se dekoduje a znovu zakoduje na stejne bajty") {
    SUBCASE("messages.json - ridici zpravy a ramce L2 proti citelne podobe") {
        const io::Json fixture = ap_test::loadFixture("messages.json");
        size_t count = 0;
        for (const char* group : {"messages", "frames"}) {
            for (const io::Json& item : fixture.at(group)) {
                CAPTURE(item.at("name").get<std::string>());
                const CborValue value = checkRoundTrip(hexBytes(item.at("cbor")));
                checkMatchesJson(value, item.at("value"));
                ++count;
            }
        }
        CHECK(count >= 39);
    }
    SUBCASE("device-list.json - list_bytes a obaly") {
        const io::Json fixture = ap_test::loadFixture("device-list.json");
        for (const io::Json& version : fixture.at("chain")) {
            const CborValue list = checkRoundTrip(hexBytes(version.at("list_bytes")));
            checkMatchesJson(list, version.at("list"));
            const CborValue envelope = checkRoundTrip(hexBytes(version.at("signed_device_list")));
            REQUIRE(envelope.isArray());
            REQUIRE(envelope.size() == 2);
            CHECK(toHex(envelope.at(0).asBytes()) == version.at("list_bytes").get<std::string>());
            CHECK(toHex(envelope.at(1).asBytes()) == version.at("signature").get<std::string>());
        }
    }
    SUBCASE("noise-nk.json a noise-nn.json - otevrene texty ramcu s CBOR") {
        const io::Json nk = ap_test::loadFixture("noise-nk.json");
        for (const io::Json& frame : nk.at("frames")) checkRoundTrip(hexBytes(frame.at("plaintext")));
        const io::Json nn = ap_test::loadFixture("noise-nn.json");
        for (const io::Json& frame : nn.at("frames")) {
            if (frame.at("content").get<std::string>().rfind("data", 0) == 0) continue;   // proud SSH neni CBOR
            checkRoundTrip(hexBytes(frame.at("plaintext")));
        }
    }
}

TEST_CASE("zlate vektory: nekanonicke tvary z fixtures dekoder odmitne") {
    // Overovaci ramec s klici mapy v nekanonickem poradi (noise-nn.json).
    const io::Json nn = ap_test::loadFixture("noise-nn.json");
    bool found = false;
    for (const io::Json& check : nn.at("auth_frame_checks")) {
        if (check.at("description").get<std::string>() != "klice mapy v nekanonickem poradi") continue;
        found = true;
        CHECK_FALSE(decodeCbor(hexBytes(check.at("plaintext"))).ok());
    }
    CHECK(found);

    // Seznamy s nekanonickym obsahem (device-list.json): obal je platny, list_bytes uvnitr ne.
    const io::Json lists = ap_test::loadFixture("device-list.json");
    int rejected = 0;
    for (const io::Json& item : lists.at("cases")) {
        const std::string description = item.at("description").get<std::string>();
        const bool non_canonical = description.rfind("nekanonicke CBOR", 0) == 0 || description.rfind("opakovany klic", 0) == 0;
        const std::vector<uint8_t> envelope_bytes = hexBytes(item.at("signed_device_list"));
        if (description == "za obalem je bajt navic") {
            CHECK_FALSE(decodeCbor(envelope_bytes).ok());
            ++rejected;
        }
        if (!non_canonical) continue;
        CAPTURE(description);
        const Result<CborValue> envelope = decodeCbor(envelope_bytes);
        REQUIRE(envelope.ok());
        REQUIRE(envelope.value().isArray());
        CHECK_FALSE(decodeCbor(envelope.value().at(0).asBytes()).ok());
        ++rejected;
    }
    CHECK(rejected == 4);
}

TEST_CASE("cbor: wipe vynuluje bajty, text a klice cele hodnoty; CborWipeGuard i na chybove ceste") {
    using ithaca::ap::codec::CborValue;
    using ithaca::ap::codec::CborWipeGuard;
    const std::vector<uint8_t> seed(40, 0xA5);

    // Bajty na vrchu: buffer (kapacita se pri clear nemeni) obsahuje po wipe nuly.
    CborValue top = CborValue::bytes(seed);
    const uint8_t* data = top.asBytes().data();
    top.wipe();
    CHECK(top.isUnsigned());
    CHECK(top.asUnsigned() == 0);
    for (size_t index = 0; index < seed.size(); ++index) CHECK(data[index] == 0);

    // Strom: mapa s polem map, text a bajty se vyprazdni rekurzivne.
    CborValue entry = CborValue::map();
    entry.set("seed", CborValue::bytes(seed)).set("label", CborValue::text("tajny ucet"));
    CborValue list = CborValue::array();
    list.append(entry).append(entry);
    CborValue root = CborValue::map();
    root.set("entries", list).set("version", CborValue::unsignedInteger(3));
    const std::vector<uint8_t> encoded = ithaca::ap::codec::encodeCbor(root);
    Result<CborValue> decoded = ithaca::ap::codec::decodeCbor(encoded);
    REQUIRE(decoded.ok());
    const auto use = [&]() -> bool {
        CborWipeGuard guard(decoded.value());
        const CborValue* entries = decoded.value().find("entries");
        if (entries == nullptr || entries->size() != 2) return false;
        return false;   // "chybova cesta": predcasny navrat, strazce presto nuluje
    };
    CHECK_FALSE(use());
    CHECK(decoded.value().isUnsigned());
    CHECK(decoded.value().size() == 0);
    root.wipe();
    CHECK(root.size() == 0);
    CHECK(root.find("entries") == nullptr);
    CHECK(ithaca::ap::codec::encodeCbor(root) == std::vector<uint8_t>{0x00});   // cislo 0
}
