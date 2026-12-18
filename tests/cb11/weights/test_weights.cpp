// @component cb11_weights-tests
// @purpose   Jednotkove testy SHA-256 a zero-I/O parseru 64B-zarovnaneho formatu .cb11bin.
// @depends   cb11_weights
// @thread    any
#include <doctest.h>

#include <cstring>
#include <vector>

#include <ithaca/cb11/weights.h>
#include <nlohmann/json.hpp>

namespace {

void writeU32LE(uint8_t* dst, uint32_t v) {
    dst[0] = static_cast<uint8_t>(v & 0xFFu);
    dst[1] = static_cast<uint8_t>((v >> 8) & 0xFFu);
    dst[2] = static_cast<uint8_t>((v >> 16) & 0xFFu);
    dst[3] = static_cast<uint8_t>((v >> 24) & 0xFFu);
}

void writeU64LE(uint8_t* dst, uint64_t v) {
    writeU32LE(dst, static_cast<uint32_t>(v & 0xFFFFFFFFu));
    writeU32LE(dst + 4, static_cast<uint32_t>((v >> 32) & 0xFFFFFFFFu));
}

std::vector<std::byte> makeSyntheticCb11Bin() {
    std::vector<uint8_t> dataBlob(64, 0u);
    const float vals[4] = {1.5f, -2.25f, 3.0f, 4.5f};
    std::memcpy(dataBlob.data(), vals, sizeof(vals));
    const auto digest = ithaca::cb11::sha256(dataBlob);

    nlohmann::json meta = {
        {"format_version", 1},
        {"model_kind", 1},
        {"config", {{"d", 2}, {"heads", 1}}},
        {"tensors", nlohmann::json::array({
            {{"name", "w"}, {"dtype", "f32"}, {"shape", {2, 2}}, {"offset", 0}, {"nbytes", 16}}
        })},
    };
    const std::string jsonStr = meta.dump();
    const std::size_t dataOffset = ((64u + jsonStr.size() + 63u) / 64u) * 64u;

    std::vector<uint8_t> raw(dataOffset + dataBlob.size(), 0u);
    std::memcpy(raw.data(), "CB11BIN\0", 8);
    writeU32LE(raw.data() + 8, 1u);
    writeU32LE(raw.data() + 12, 1u);
    writeU64LE(raw.data() + 16, static_cast<uint64_t>(jsonStr.size()));
    writeU64LE(raw.data() + 24, static_cast<uint64_t>(dataOffset));
    std::memcpy(raw.data() + 32, digest.data(), 32);
    std::memcpy(raw.data() + 64, jsonStr.data(), jsonStr.size());
    std::memcpy(raw.data() + dataOffset, dataBlob.data(), dataBlob.size());

    std::vector<std::byte> bytes(raw.size());
    std::memcpy(bytes.data(), raw.data(), raw.size());
    return bytes;
}

}  // namespace

TEST_CASE("cb11_weights: SHA-256 matches FIPS 180-4 test vector for 'abc'") {
    const uint8_t msg[3] = {'a', 'b', 'c'};
    const auto d = ithaca::cb11::sha256(msg);
    CHECK(d[0] == 0xba);
    CHECK(d[1] == 0x78);
    CHECK(d[2] == 0x16);
    CHECK(d[31] == 0xad);
}

TEST_CASE("cb11_weights: valid synthetic cb11bin parses and corrupted SHA-256 fails") {
    auto buf = makeSyntheticCb11Bin();
    auto parsed = ithaca::cb11::Cb11BinView::parse(buf, true);
    REQUIRE(parsed.ok());
    CHECK(parsed.value().modelKind() == ithaca::cb11::ModelKind::Kg2Net);
    CHECK(parsed.value().hasTensor("w"));
    auto tv = parsed.value().tensor("w");
    REQUIRE(tv.ok());
    CHECK(tv.value().numel() == 4);
    CHECK(tv.value().data[0] == doctest::Approx(1.5f));
    CHECK(tv.value().data[1] == doctest::Approx(-2.25f));

    // Poskodit posledni bajt datove sekce -> SHA-256 musi selhat
    buf.back() = static_cast<std::byte>(static_cast<uint8_t>(buf.back()) ^ 0xFFu);
    auto bad = ithaca::cb11::Cb11BinView::parse(buf, true);
    CHECK(!bad.ok());
    CHECK(bad.error().code == ithaca::ErrorCode::VerificationFailed);
}
