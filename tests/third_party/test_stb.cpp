// @component third_party-tests
// @purpose   Smoke test stb: PNG zapsane do pameti (stb_image_write) se nacte zpet (stb_image).
// @depends   -
#include <doctest.h>

#include <cstddef>
#include <vector>

// Implementace obou knihoven se preklada prave v tomto souboru.
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#include <stb_image.h>

#define STB_IMAGE_WRITE_IMPLEMENTATION
#include <stb_image_write.h>

namespace {

// stb_image_write vola tuto funkci s kusy vysledneho souboru; pridavame je do vektoru.
void appendToVector(void* context, void* data, int size) {
    auto* bytes = static_cast<std::vector<unsigned char>*>(context);
    const auto* begin = static_cast<const unsigned char*>(data);
    bytes->insert(bytes->end(), begin, begin + size);
}

}  // namespace

TEST_CASE("stb: PNG 4x3 RGBA do pameti a zpet beze ztraty") {
    const int width = 4;
    const int height = 3;
    const int channels = 4;

    // Kazdy pixel ma jinou barvu, aby se poznalo prehozeni radku nebo kanalu.
    std::vector<unsigned char> pixels(static_cast<std::size_t>(width * height * channels));
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const std::size_t offset = static_cast<std::size_t>((y * width + x) * channels);
            pixels[offset + 0] = static_cast<unsigned char>(x * 60);
            pixels[offset + 1] = static_cast<unsigned char>(y * 100);
            pixels[offset + 2] = static_cast<unsigned char>(x + y * width);
            pixels[offset + 3] = 255;
        }
    }

    std::vector<unsigned char> png;
    const int stride_bytes = width * channels;
    const int written = stbi_write_png_to_func(appendToVector, &png, width, height, channels, pixels.data(), stride_bytes);
    REQUIRE(written != 0);
    REQUIRE(png.size() > 8);
    // Soubor PNG zacina bajty 0x89 'P' 'N' 'G'.
    CHECK(png[0] == 0x89);
    CHECK(png[1] == 'P');
    CHECK(png[2] == 'N');
    CHECK(png[3] == 'G');

    int loaded_width = 0;
    int loaded_height = 0;
    int loaded_channels = 0;
    unsigned char* loaded = stbi_load_from_memory(png.data(), static_cast<int>(png.size()),
                                                  &loaded_width, &loaded_height, &loaded_channels, channels);
    REQUIRE(loaded != nullptr);
    CHECK(loaded_width == width);
    CHECK(loaded_height == height);
    CHECK(loaded_channels == channels);
    const std::vector<unsigned char> round_trip(loaded, loaded + pixels.size());
    stbi_image_free(loaded);
    CHECK(round_trip == pixels);
}

TEST_CASE("stb: poskozena data vrati nullptr") {
    const unsigned char garbage[] = {0x00, 0x01, 0x02, 0x03};
    int w = 0;
    int h = 0;
    int c = 0;
    unsigned char* loaded = stbi_load_from_memory(garbage, static_cast<int>(sizeof(garbage)), &w, &h, &c, 4);
    CHECK(loaded == nullptr);
}
