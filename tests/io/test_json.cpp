// @component io-tests
// @purpose   Test JSON: text tam a zpet, tri binarni kodeky, poskozena a zkracena data, ciselna pole.
// @depends   io
#include <doctest.h>

#include <ithaca/io/json_file.h>
#include <ithaca/io/mem_vfs.h>
#include <ithaca/io/ndarray.h>

#include <cstdint>
#include <string>
#include <vector>

using namespace ithaca;

namespace {

const io::BinaryJsonCodec kAllCodecs[] = {io::BinaryJsonCodec::MessagePack, io::BinaryJsonCodec::Cbor,
                                          io::BinaryJsonCodec::BjData};

// Maly dokument se vsemi druhy hodnot vcetne binarniho bloku.
io::Json sampleDocument() {
    io::Json json;
    json["name"] = "hlava";
    json["count"] = 42;
    json["negative"] = -7;
    json["ratio"] = 0.5;
    json["flag"] = true;
    json["nothing"] = nullptr;
    json["list"] = {1, 2, 3};
    json["nested"] = {{"a", "b"}};
    json["blob"] = io::Json::binary({0, 1, 2, 250, 255});
    return json;
}

}  // namespace

TEST_CASE("json: text tam a zpet pres soubor") {
    io::MemVfs vfs;
    io::Json json = {{"theme", "dark"}, {"size", 12}, {"text", "žluť"}};
    REQUIRE(io::writeJson(vfs, "/cfg/a.json", json).ok());
    const Result<io::Json> back = io::readJson(vfs, "/cfg/a.json");
    REQUIRE(back.ok());
    CHECK(back.value() == json);
    CHECK(vfs.text("/cfg/a.json").find("\n  \"size\": 12") != std::string::npos);   // citelne odsazeni
}

TEST_CASE("json: neplatny text a chybejici soubor vraci chybu hodnotou") {
    io::MemVfs vfs;
    CHECK(io::parseJson("{\"a\": ").error().code == ErrorCode::Format);
    CHECK(io::parseJson("").error().code == ErrorCode::Format);
    CHECK(io::parseJson("[1, 2]").ok());
    vfs.addText("/vadny.json", "{ toto neni json }");
    const Result<io::Json> bad = io::readJson(vfs, "/vadny.json");
    CHECK(bad.error().code == ErrorCode::Format);
    CHECK(bad.error().message.find("/vadny.json") != std::string::npos);
    CHECK(io::readJson(vfs, "/neni.json").error().code == ErrorCode::NotFound);
}

TEST_CASE("json: dumpJson nevyhodi vyjimku ani pro neplatne UTF-8") {
    io::Json json;
    json["text"] = std::string("\xff\xfe spatne");
    const std::string text = io::dumpJson(json, -1);
    CHECK(text.find("spatne") != std::string::npos);
}

TEST_CASE("json: vsechny binarni kodeky vrati stejny dokument vcetne binarniho bloku") {
    const io::Json json = sampleDocument();
    for (const io::BinaryJsonCodec codec : kAllCodecs) {
        CAPTURE(std::string(io::binaryJsonCodecName(codec)));
        const Result<std::vector<uint8_t>> bytes = io::encodeBinaryJson(json, codec);
        REQUIRE(bytes.ok());
        const Result<io::Json> back = io::decodeBinaryJson(bytes.value().data(), bytes.value().size(), codec);
        REQUIRE(back.ok());
        CHECK(back.value()["name"] == "hlava");
        CHECK(back.value()["count"] == 42);
        CHECK(back.value()["negative"] == -7);
        CHECK(back.value()["ratio"] == 0.5);
        CHECK(back.value()["list"] == io::Json({1, 2, 3}));
        CHECK(back.value()["nested"]["a"] == "b");
        // Podstatne pro velka pole: blok se ma vratit jako binarni hodnota, ne jako pole cisel.
        // MessagePack a CBOR to plni. BJData v nlohmann/json 3.11.3 binarni blok ZAPISE jako
        // typovane pole uint8 a pri cteni z nej udela pole cisel (16 B na prvek v pameti) -
        // pro prilohy s velkymi poli je proto nevhodny. Rozhrani to hlasi: binaryJsonKeepsBinary().
        if (io::binaryJsonKeepsBinary(codec)) {
            REQUIRE(back.value()["blob"].is_binary());
            const std::vector<uint8_t>& blob = back.value()["blob"].get_binary();
            CHECK(blob == std::vector<uint8_t>{0, 1, 2, 250, 255});
        } else {
            CHECK(codec == io::BinaryJsonCodec::BjData);
            CHECK(back.value()["blob"] == io::Json({0, 1, 2, 250, 255}));
            CHECK_FALSE(io::isArrayJson({{"dtype", "uint8"}, {"shape", {5}}, {"data", back.value()["blob"]}}));
        }
    }
}

TEST_CASE("json: zapis do souboru dava stejne bajty jako kodovani do pameti") {
    const io::Json json = sampleDocument();
    for (const io::BinaryJsonCodec codec : kAllCodecs) {
        CAPTURE(std::string(io::binaryJsonCodecName(codec)));
        io::MemVfs vfs;
        const std::string path = std::string("/data/a") + io::binaryJsonExtension(codec);
        REQUIRE(io::writeBinaryJson(vfs, path, json, codec).ok());
        const Result<std::vector<uint8_t>> bytes = io::encodeBinaryJson(json, codec);
        REQUIRE(bytes.ok());
        REQUIRE(vfs.file(path) != nullptr);
        CHECK(*vfs.file(path) == bytes.value());
        const Result<io::Json> back = io::readBinaryJson(vfs, path, codec);
        REQUIRE(back.ok());
        CHECK(back.value()["blob"].is_binary() == io::binaryJsonKeepsBinary(codec));
        io::BinaryJsonCodec detected = io::BinaryJsonCodec::Cbor;
        REQUIRE(io::binaryJsonCodecFromPath(path, detected));
        CHECK(detected == codec);
    }
    io::BinaryJsonCodec unchanged = io::BinaryJsonCodec::Cbor;
    CHECK_FALSE(io::binaryJsonCodecFromPath("/data/a.json", unchanged));
    CHECK(unchanged == io::BinaryJsonCodec::Cbor);
}

TEST_CASE("json: zkracena a poskozena binarni data vraci Format, nikdy nespadnou") {
    const io::Json json = sampleDocument();
    for (const io::BinaryJsonCodec codec : kAllCodecs) {
        CAPTURE(std::string(io::binaryJsonCodecName(codec)));
        const std::vector<uint8_t> bytes = io::encodeBinaryJson(json, codec).value();
        // Kazde zkraceni je chyba.
        for (size_t length = 0; length < bytes.size(); ++length) {
            const Result<io::Json> cut = io::decodeBinaryJson(bytes.data(), length, codec);
            if (cut.ok()) FAIL("zkraceni na " << length << " bajtu proslo");
        }
        // Bajty navic za hodnotou jsou chyba (strict).
        std::vector<uint8_t> longer = bytes;
        longer.push_back(0);
        CHECK_FALSE(io::decodeBinaryJson(longer.data(), longer.size(), codec).ok());
        // Zmeneny bajt: bud chyba, nebo jiny platny dokument - hlavne zadny pad.
        for (size_t i = 0; i < bytes.size(); ++i) {
            std::vector<uint8_t> damaged = bytes;
            damaged[i] = static_cast<uint8_t>(damaged[i] ^ 0xFF);
            (void)io::decodeBinaryJson(damaged.data(), damaged.size(), codec);
        }
    }
    io::MemVfs vfs;
    vfs.addText("/vadny.msgpack", "\xc1");   // 0xc1 je v MessagePacku nepouzity kod
    const Result<io::Json> bad = io::readBinaryJson(vfs, "/vadny.msgpack");
    CHECK(bad.error().code == ErrorCode::Format);
    CHECK(bad.error().message.find("/vadny.msgpack") != std::string::npos);
}

TEST_CASE("json: vychozi kodek zachovava binarni bloky") {
    CHECK(io::binaryJsonKeepsBinary(io::kDefaultBinaryJsonCodec));
    CHECK(io::binaryJsonKeepsBinary(io::BinaryJsonCodec::MessagePack));
    CHECK(io::binaryJsonKeepsBinary(io::BinaryJsonCodec::Cbor));
    CHECK_FALSE(io::binaryJsonKeepsBinary(io::BinaryJsonCodec::BjData));
}

TEST_CASE("ndarray: pole float32 tam a zpet pres binarni JSON bez ztraty") {
    std::vector<float> values(3 * 68 * 2);
    for (size_t i = 0; i < values.size(); ++i) values[i] = static_cast<float>(i) * 0.25f - 10.0f;
    io::NdArray array = io::makeArray<float>({3, 68, 2}, values.data(), values.size());
    CHECK(array.consistent());
    CHECK(array.elementCount() == values.size());

    Result<io::Json> json = io::arrayToJson(std::move(array));
    REQUIRE(json.ok());
    CHECK(array.data.empty());   // data se presunula
    CHECK(io::isArrayJson(json.value()));
    CHECK(json.value()["dtype"] == "float32");
    CHECK(json.value()["shape"] == io::Json({3, 68, 2}));

    io::Json document;
    document["points"] = json.take();
    const std::vector<uint8_t> bytes = io::encodeBinaryJson(document).value();
    io::Json decoded = io::decodeBinaryJson(bytes.data(), bytes.size()).take();
    Result<io::NdArray> back = io::arrayFromJson(std::move(decoded["points"]));
    REQUIRE(back.ok());
    CHECK(back.value().dtype == io::DType::Float32);
    CHECK(back.value().shape == std::vector<uint64_t>{3, 68, 2});
    const Result<std::vector<float>> back_values = io::arrayValues<float>(back.value());
    REQUIRE(back_values.ok());
    CHECK(back_values.value() == values);
    CHECK(io::arrayValues<double>(back.value()).error().code == ErrorCode::InvalidArgument);
}

TEST_CASE("ndarray: data jsou v souboru little-endian") {
    const uint32_t value = 0x11223344u;
    const io::NdArray array = io::makeArray<uint32_t>({1}, &value, 1);
    CHECK(array.data == std::vector<uint8_t>{0x44, 0x33, 0x22, 0x11});
}

TEST_CASE("ndarray: nesoulad rozmeru a dat, neznamy dtype a chybejici pole jsou chyby") {
    io::NdArray wrong;
    wrong.dtype = io::DType::Float32;
    wrong.shape = {2, 2};
    wrong.data.resize(15);   // ma byt 16
    CHECK_FALSE(wrong.consistent());
    CHECK(io::arrayToJson(wrong).error().code == ErrorCode::InvalidArgument);

    io::Json json = {{"dtype", "float32"}, {"shape", {2, 2}}, {"data", io::Json::binary(std::vector<uint8_t>(15))}};
    CHECK(io::arrayFromJson(json).error().code == ErrorCode::Format);
    json["data"] = io::Json::binary(std::vector<uint8_t>(16));
    CHECK(io::arrayFromJson(json).ok());
    json["dtype"] = "complex128";
    CHECK(io::arrayFromJson(json).error().code == ErrorCode::Format);
    json["dtype"] = "float32";
    json["shape"] = {2, -2};
    CHECK(io::arrayFromJson(json).error().code == ErrorCode::Format);
    json["shape"] = {2, 2};
    json["data"] = {1, 2, 3};   // pole cisel misto binarniho bloku
    CHECK_FALSE(io::isArrayJson(json));
    CHECK(io::arrayFromJson(json).error().code == ErrorCode::Format);
    CHECK(io::arrayFromJson(io::Json(5)).error().code == ErrorCode::Format);

    // Rozmery, jejichz soucin pretece 64 bitu, nesmi projit.
    io::NdArray overflow;
    overflow.dtype = io::DType::UInt8;
    overflow.shape = {1ull << 40, 1ull << 40};
    CHECK_FALSE(overflow.consistent());
}

TEST_CASE("ndarray: jmena a velikosti typu") {
    CHECK(io::dtypeSize(io::DType::UInt8) == 1u);
    CHECK(io::dtypeSize(io::DType::Int16) == 2u);
    CHECK(io::dtypeSize(io::DType::Float64) == 8u);
    io::DType dtype = io::DType::UInt8;
    CHECK(io::dtypeFromName("int64", dtype));
    CHECK(dtype == io::DType::Int64);
    CHECK_FALSE(io::dtypeFromName("float16", dtype));
    CHECK(std::string(io::dtypeName(io::DType::UInt16)) == "uint16");
    CHECK(io::dtypeOf<double>() == io::DType::Float64);
}
