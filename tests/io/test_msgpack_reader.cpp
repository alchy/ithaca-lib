// @component io-tests
// @purpose   Test vlastni ctecky MessagePacku: stejny vysledek jako dekoder nlohmann/json pro vsechny tvary hodnot, kazde zkraceni a poskozeny vstup.
// @depends   io
#include <doctest.h>

#include <ithaca/io/json_file.h>
#include <ithaca/io/mem_vfs.h>
#include <ithaca/io/ndarray.h>

#include <cmath>
#include <cstdint>
#include <limits>
#include <memory>
#include <string>
#include <utility>
#include <vector>

using namespace ithaca;

namespace {

using Bytes = std::vector<uint8_t>;

// Precte bajty vlastni cteckou (pres soubor v pameti).
Result<io::Json> readDirect(const Bytes& bytes) {
    io::MemVfs vfs;
    vfs.addFile("/m/data.msgpack", bytes);
    const std::shared_ptr<io::IFileHandle> handle = vfs.openRead("/m/data.msgpack");
    REQUIRE(handle != nullptr);
    return io::readMsgpack(*handle);
}

// Vlastni ctecka a dekoder nlohmann musi dat presne totez. Porovnava se znovu zakodovany
// vysledek (NaN se sam sobe nerovna) i typ korenove hodnoty.
void checkSameAsReference(const Bytes& bytes) {
    const Result<io::Json> reference = io::decodeBinaryJson(bytes.data(), bytes.size(), io::BinaryJsonCodec::MessagePack);
    const Result<io::Json> direct = readDirect(bytes);
    REQUIRE(direct.ok() == reference.ok());
    if (!reference.ok()) {
        CHECK(direct.error().code == ErrorCode::Format);
        return;
    }
    CHECK(direct.value().type() == reference.value().type());
    const Result<Bytes> direct_bytes = io::encodeBinaryJson(direct.value());
    const Result<Bytes> reference_bytes = io::encodeBinaryJson(reference.value());
    REQUIRE(direct_bytes.ok());
    REQUIRE(reference_bytes.ok());
    CHECK(direct_bytes.value() == reference_bytes.value());
}

// Dokument se vsemi tvary hodnot, ktere MessagePack ma.
io::Json sampleDocument() {
    io::Json json = io::Json::object();
    json["null"] = nullptr;
    json["flags"] = {true, false};
    io::Json ints = io::Json::array();
    for (const uint64_t value : {0ull, 127ull, 128ull, 255ull, 256ull, 65535ull, 65536ull, 4294967295ull, 4294967296ull,
                                 18446744073709551615ull}) {
        ints.push_back(value);
    }
    for (const int64_t value : std::initializer_list<int64_t>{-1ll, -32ll, -33ll, -128ll, -129ll, -32768ll, -32769ll, -2147483648ll, -2147483649ll,
                                std::numeric_limits<int64_t>::min()}) {
        ints.push_back(value);
    }
    json["ints"] = std::move(ints);
    json["floats"] = {0.5, 0.1, -0.0, 1e40, std::numeric_limits<double>::infinity(), std::nan("")};
    json["strings"] = {"", "\xc5\xbelu\xc5\xa5", std::string(31, 'a'), std::string(32, 'b'), std::string(255, 'c'),
                       std::string(256, 'd'), std::string(70000, 'e')};
    json["bin8"] = io::Json::binary(Bytes(200, 7));
    json["bin16"] = io::Json::binary(Bytes(300, 8));
    json["bin32"] = io::Json::binary(Bytes(70000, 9));
    json["bin_empty"] = io::Json::binary(Bytes{});
    json["ext"] = io::Json::binary(Bytes{1, 2, 3, 4}, 5);    // fixext 4
    json["ext8"] = io::Json::binary(Bytes(17, 1), 200);      // ext 8
    io::Json list16 = io::Json::array();
    io::Json map16 = io::Json::object();
    for (int i = 0; i < 20; ++i) {
        list16.push_back(i);
        map16["key" + std::to_string(i)] = i;
    }
    json["list16"] = std::move(list16);
    json["map16"] = std::move(map16);
    json["nested"] = {{"a", {{"b", {{"c", {1, 2, {{"d", nullptr}}}}}}}}};
    const std::vector<float> values = {1.0f, 2.0f, 3.0f, 4.0f, 5.0f, 6.0f};
    json["array"] = io::arrayToJson(io::makeArray<float>({2, 3}, values.data(), values.size())).take();
    return json;
}

}  // namespace

TEST_CASE("msgpack ctecka: dokument se vsemi tvary hodnot vyjde stejne jako z dekoderu nlohmann") {
    const Result<Bytes> bytes = io::encodeBinaryJson(sampleDocument());
    REQUIRE(bytes.ok());
    checkSameAsReference(bytes.value());
    const Result<io::Json> direct = readDirect(bytes.value());
    REQUIRE(direct.ok());
    CHECK(direct.value()["bin32"].is_binary());
    CHECK(direct.value()["bin32"].get_binary().size() == 70000u);
    CHECK(direct.value()["ext"].get_binary().subtype() == 5u);
    CHECK(direct.value()["ints"][0].is_number_unsigned());
    CHECK(direct.value()["ints"][10].is_number_integer());
    CHECK(io::isArrayJson(direct.value()["array"]));
}

TEST_CASE("msgpack ctecka: koren jineho typu nez objekt") {
    for (const io::Json& json : {io::Json(nullptr), io::Json(true), io::Json(5), io::Json(-5), io::Json(0.5), io::Json("text"),
                                 io::Json::array({1, 2}), io::Json::binary(Bytes{1, 2})}) {
        const Result<Bytes> bytes = io::encodeBinaryJson(json);
        REQUIRE(bytes.ok());
        checkSameAsReference(bytes.value());
    }
}

TEST_CASE("msgpack ctecka: kazde zkraceni dokumentu je chyba Format (stejne jako u dekoderu nlohmann)") {
    io::Json small = sampleDocument();
    small.erase("bin32");      // at test neprochazi 140 000 zkraceni
    small["strings"].erase(6);
    const Result<Bytes> bytes = io::encodeBinaryJson(small);
    REQUIRE(bytes.ok());
    for (size_t length = 0; length < bytes.value().size(); ++length) {
        const Bytes cut(bytes.value().begin(), bytes.value().begin() + static_cast<std::ptrdiff_t>(length));
        const Result<io::Json> direct = readDirect(cut);
        REQUIRE_FALSE(direct.ok());
        REQUIRE(direct.error().code == ErrorCode::Format);
    }
}

TEST_CASE("msgpack ctecka: tvary, ktere nlohmann nezapisuje, ale cte (znamenkova cisla, float 32, opakovany klic)") {
    const std::vector<Bytes> inputs = {
        {0xd0, 0x05},                                       // int 8 s kladnou hodnotou
        {0xd1, 0x00, 0x05},                                 // int 16
        {0xd2, 0x00, 0x00, 0x00, 0x05},                     // int 32
        {0xd3, 0, 0, 0, 0, 0, 0, 0, 0x05},                  // int 64
        {0xcd, 0x00, 0x05},                                 // uint 16 s malou hodnotou
        {0xca, 0x3f, 0x00, 0x00, 0x00},                     // float 32 = 0.5
        {0xca, 0x7f, 0xc0, 0x00, 0x00},                     // float 32 NaN
        {0x82, 0xa1, 'k', 0x01, 0xa1, 'k', 0x02},           // opakovany klic: plati posledni
        {0x81, 0xd9, 0x01, 'k', 0xc0},                      // klic jako str 8
        {0xdc, 0x00, 0x02, 0x01, 0x02},                     // array 16 se dvema prvky
        {0xde, 0x00, 0x01, 0xa1, 'k', 0x01},                // map 16 s jednim klicem
        {0xc7, 0x02, 0x7f, 0xaa, 0xbb},                     // ext 8
        {0xd8, 0xff, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16},   // fixext 16 se zapornym typem
    };
    for (const Bytes& bytes : inputs) checkSameAsReference(bytes);
}

TEST_CASE("msgpack ctecka: poskozeny vstup je chyba Format, ne pad ani velka alokace") {
    const std::vector<Bytes> inputs = {
        {},                                                  // prazdny soubor
        {0xc1},                                              // nepouzity kod
        {0x01, 0x02},                                        // data za koncem hodnoty
        {0x81, 0x01, 0x02},                                  // klic neni retezec
        {0xc6, 0xff, 0xff, 0xff, 0xff, 0x00},                // bin 32 s delkou 4 GiB a jednim bajtem dat
        {0xdb, 0xff, 0xff, 0xff, 0xff, 'a'},                 // str 32 totez
        {0xdd, 0xff, 0xff, 0xff, 0xff, 0x01},                // array 32 se 4 miliardami prvku
        {0xdf, 0xff, 0xff, 0xff, 0xff, 0xa1, 'k', 0x01},     // map 32 totez
        {0xc9, 0xff, 0xff, 0xff, 0xff, 0x01, 0x00},          // ext 32 totez
    };
    for (const Bytes& bytes : inputs) {
        const Result<io::Json> direct = readDirect(bytes);
        REQUIRE_FALSE(direct.ok());
        CHECK(direct.error().code == ErrorCode::Format);
        checkSameAsReference(bytes);
    }
}

TEST_CASE("msgpack ctecka: prilis hluboke vnoreni je chyba Format, ne preteceni zasobniku") {
    Bytes deep(100000, 0x91);   // sto tisic vnorenych poli o jednom prvku
    deep.push_back(0xc0);
    const Result<io::Json> direct = readDirect(deep);
    REQUIRE_FALSE(direct.ok());
    CHECK(direct.error().code == ErrorCode::Format);

    Bytes fine(150, 0x91);      // hloubka pod limitem projde
    fine.push_back(0xc0);
    CHECK(readDirect(fine).ok());
}

TEST_CASE("msgpack ctecka: strop velikosti a readBinaryJson pres ni") {
    io::MemVfs vfs;
    const Result<Bytes> bytes = io::encodeBinaryJson(sampleDocument());
    REQUIRE(bytes.ok());
    vfs.addFile("/m/doc.msgpack", bytes.value());
    const std::shared_ptr<io::IFileHandle> handle = vfs.openRead("/m/doc.msgpack");
    REQUIRE(handle != nullptr);
    const Result<io::Json> limited = io::readMsgpack(*handle, 100);
    REQUIRE_FALSE(limited.ok());
    CHECK(limited.error().code == ErrorCode::InvalidArgument);

    const Result<io::Json> read = io::readBinaryJson(vfs, "/m/doc.msgpack");
    REQUIRE(read.ok());
    const Bytes& block = read.value()["bin32"].get_binary();
    CHECK((block == Bytes(70000, 9)));
    const Result<io::Json> missing = io::readBinaryJson(vfs, "/m/missing.msgpack");
    REQUIRE_FALSE(missing.ok());
    CHECK(missing.error().code == ErrorCode::NotFound);
    vfs.addFile("/m/bad.msgpack", Bytes{0xc1});
    const Result<io::Json> bad = io::readBinaryJson(vfs, "/m/bad.msgpack");
    REQUIRE_FALSE(bad.ok());
    CHECK(bad.error().code == ErrorCode::Format);
    CHECK(bad.error().message.find("/m/bad.msgpack") != std::string::npos);
}
