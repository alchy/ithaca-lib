// @component util-tests
// @purpose   Test CRC-32: zname hodnoty, prubezny vypocet, shoda s bajtovou referencni variantou.
// @depends   util
#include <doctest.h>

#include <ithaca/util/crc32.h>

#include <cstdint>
#include <cstring>
#include <vector>

using namespace ithaca;

namespace {

// Referencni vypocet bit po bitu (pomaly, ale zjevne spravny).
uint32_t referenceCrc32(const uint8_t* data, size_t size) {
    uint32_t crc = 0xFFFFFFFFu;
    for (size_t i = 0; i < size; ++i) {
        crc ^= data[i];
        for (int bit = 0; bit < 8; ++bit) crc = (crc & 1u) ? 0xEDB88320u ^ (crc >> 1) : crc >> 1;
    }
    return ~crc;
}

}  // namespace

TEST_CASE("crc32: zname hodnoty (stejne jako zlib)") {
    CHECK(util::crc32("", 0) == 0u);
    const char* check = "123456789";
    CHECK(util::crc32(check, std::strlen(check)) == 0xCBF43926u);
    const char* fox = "The quick brown fox jumps over the lazy dog";
    CHECK(util::crc32(fox, std::strlen(fox)) == 0x414FA339u);
}

TEST_CASE("crc32: prubezny vypocet po castech dava stejny vysledek") {
    std::vector<uint8_t> data(1000);
    for (size_t i = 0; i < data.size(); ++i) data[i] = static_cast<uint8_t>(i * 31u + 7u);
    const uint32_t whole = util::crc32(data.data(), data.size());
    for (const size_t split : {size_t{0}, size_t{1}, size_t{7}, size_t{8}, size_t{9}, size_t{500}, size_t{999}, size_t{1000}}) {
        const uint32_t first = util::crc32Update(0, data.data(), split);
        const uint32_t both = util::crc32Update(first, data.data() + split, data.size() - split);
        CHECK(both == whole);
    }
}

TEST_CASE("crc32: shoda s referencni variantou pro vsechny delky 0..64 a ruzne zarovnani") {
    std::vector<uint8_t> data(80);
    for (size_t i = 0; i < data.size(); ++i) data[i] = static_cast<uint8_t>(255u - i * 3u);
    for (size_t offset = 0; offset < 8; ++offset) {
        for (size_t size = 0; size <= 64; ++size) {
            CHECK(util::crc32(data.data() + offset, size) == referenceCrc32(data.data() + offset, size));
        }
    }
}
