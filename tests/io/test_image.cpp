// @component io-tests
// @purpose   Test obrazku: PNG tam a zpet ve trech formatech, dekodovani JPG, poskozena data, chyby.
// @depends   io
#include <doctest.h>

#include "io_test_dir.h"

#include <ithaca/io/image.h>
#include <ithaca/io/mem_vfs.h>
#include <ithaca/io/native_vfs.h>

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <vector>

// Testovaci JPG se vyrobi primo v testu kodovacem stb (knihovna sama JPG nezapisuje).
// Funkce jsou staticke, takze se nesrazi s kopii stb uvnitr ithaca::io.
#if defined(__clang__) || defined(__GNUC__)
#  pragma GCC diagnostic push
#  pragma GCC diagnostic ignored "-Wunused-function"
#  pragma GCC diagnostic ignored "-Wmissing-field-initializers"
#endif
#define STB_IMAGE_WRITE_STATIC
#define STB_IMAGE_WRITE_IMPLEMENTATION
#define STBI_WRITE_NO_STDIO
#include <stb_image_write.h>
#if defined(__clang__) || defined(__GNUC__)
#  pragma GCC diagnostic pop
#endif

using namespace ithaca;

namespace {

// Obrazek s prechodem: kazdy kanal jina funkce pozice, alfa neni vsude 255.
io::Image gradient(int width, int height, io::PixelFormat format) {
    io::Image image = io::makeImage(width, height, format);
    const int channels = io::bytesPerPixel(format);
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            uint8_t* pixel = &image.pixels[static_cast<size_t>(y) * image.stride + static_cast<size_t>(x) * channels];
            for (int c = 0; c < channels; ++c) pixel[c] = static_cast<uint8_t>((x * (c + 3) + y * (7 - c) + c * 40) & 0xFF);
        }
    }
    return image;
}

void appendToVector(void* context, void* data, int size) {
    auto* out = static_cast<std::vector<uint8_t>*>(context);
    const uint8_t* bytes = static_cast<const uint8_t*>(data);
    out->insert(out->end(), bytes, bytes + size);
}

}  // namespace

TEST_CASE("image: PNG tam a zpet je bezeztratove (RGBA, RGB, sedotonove)") {
    io::MemVfs vfs;
    for (const io::PixelFormat format : {io::PixelFormat::Rgba8, io::PixelFormat::Rgb8, io::PixelFormat::Gray8}) {
        CAPTURE(io::bytesPerPixel(format));
        const io::Image image = gradient(37, 21, format);
        REQUIRE(io::savePng(vfs, "/out/obrazek.png", image).ok());
        const Result<io::Image> back = io::loadImage(vfs, "/out/obrazek.png", format);
        REQUIRE(back.ok());
        CHECK(back.value().width == 37);
        CHECK(back.value().height == 21);
        CHECK(back.value().format == format);
        CHECK(back.value().stride == 37 * io::bytesPerPixel(format));
        CHECK(back.value().pixels == image.pixels);
    }
}

TEST_CASE("image: nacteni do RGBA doplni alfu 255 a prevede sedotonovy obrazek") {
    io::MemVfs vfs;
    const io::Image gray = gradient(8, 4, io::PixelFormat::Gray8);
    REQUIRE(io::savePng(vfs, "/g.png", gray).ok());
    const Result<io::Image> rgba = io::loadImage(vfs, "/g.png");   // vychozi format RGBA
    REQUIRE(rgba.ok());
    REQUIRE(rgba.value().valid());
    CHECK(rgba.value().format == io::PixelFormat::Rgba8);
    for (int i = 0; i < 8 * 4; ++i) {
        const uint8_t* pixel = &rgba.value().pixels[static_cast<size_t>(i) * 4];
        CHECK(pixel[0] == gray.pixels[static_cast<size_t>(i)]);
        CHECK(pixel[1] == pixel[0]);
        CHECK(pixel[2] == pixel[0]);
        CHECK(pixel[3] == 255);
    }
}

TEST_CASE("image: radky s vetsim stride se ulozi spravne") {
    io::Image padded;
    padded.width = 3;
    padded.height = 2;
    padded.format = io::PixelFormat::Gray8;
    padded.stride = 5;   // 2 bajty vyplne za kazdym radkem
    padded.pixels = {10, 20, 30, 99, 99, 40, 50, 60, 99, 99};
    const Result<std::vector<uint8_t>> png = io::encodePng(padded);
    REQUIRE(png.ok());
    const Result<io::Image> back = io::decodeImage(png.value().data(), png.value().size(), io::PixelFormat::Gray8);
    REQUIRE(back.ok());
    CHECK(back.value().pixels == std::vector<uint8_t>{10, 20, 30, 40, 50, 60});
}

TEST_CASE("image: JPG se dekoduje do RGBA (ztratove - barvy priblizne)") {
    const io::Image source = gradient(32, 16, io::PixelFormat::Rgb8);
    std::vector<uint8_t> jpg;
    REQUIRE(stbi_write_jpg_to_func(appendToVector, &jpg, source.width, source.height, 3, source.pixels.data(), 95) != 0);
    io::MemVfs vfs;
    vfs.addFile("/foto.JPG", jpg);
    const Result<io::Image> image = io::loadImage(vfs, "/foto.JPG");
    REQUIRE(image.ok());
    CHECK(image.value().width == 32);
    CHECK(image.value().height == 16);
    REQUIRE(image.value().valid());
    int worst = 0;
    for (int i = 0; i < 32 * 16; ++i) {
        for (int c = 0; c < 3; ++c) {
            const int a = image.value().pixels[static_cast<size_t>(i) * 4 + c];
            const int b = source.pixels[static_cast<size_t>(i) * 3 + c];
            worst = std::max(worst, std::abs(a - b));
        }
        CHECK(image.value().pixels[static_cast<size_t>(i) * 4 + 3] == 255);
    }
    CHECK(worst < 40);
}

TEST_CASE("image: PNG na skutecnem disku") {
    test_support::TempDir dir("image");
    const io::Image image = gradient(64, 64, io::PixelFormat::Rgba8);
    const std::string path = dir.file("platno.png");
    REQUIRE(io::savePng(io::nativeVfs(), path, image).ok());
    const Result<io::Image> back = io::loadImage(io::nativeVfs(), path);
    REQUIRE(back.ok());
    CHECK(back.value().pixels == image.pixels);
}

TEST_CASE("image: poskozena, zkracena a cizi data vraci chybu hodnotou") {
    io::MemVfs vfs;
    const std::vector<uint8_t> png = io::encodePng(gradient(16, 16, io::PixelFormat::Rgba8)).value();

    // Zkraceni v hlavicce PNG je vzdy chyba.
    for (const size_t length : {size_t{0}, size_t{4}, size_t{20}}) {
        CAPTURE(length);
        CHECK(io::decodeImage(png.data(), length).error().code == ErrorCode::Format);
    }
    // Zkraceni v obrazovych datech: stb ho nemusi poznat (kontrolni soucty PNG neoveruje) a
    // vrati obrazek s chybejicimi radky. Dulezite je, ze nespadne a rozmery sedi; celistvost
    // souboru hlidaji otisky priloh ve vrstve artifact.
    for (size_t length = 21; length < png.size(); ++length) {
        const Result<io::Image> cut = io::decodeImage(png.data(), length);
        if (cut.ok()) CHECK(cut.value().valid());
    }
    vfs.addText("/text.png", "toto neni obrazek");
    const Result<io::Image> not_image = io::loadImage(vfs, "/text.png");
    CHECK(not_image.error().code == ErrorCode::Format);
    CHECK(not_image.error().message.find("/text.png") != std::string::npos);

    CHECK(io::loadImage(vfs, "/neni.png").error().code == ErrorCode::NotFound);
    vfs.addText("/fotka.HEIC", "x");
    CHECK(io::loadImage(vfs, "/fotka.HEIC").error().code == ErrorCode::Unsupported);

    // Neplatny obrazek nejde ulozit a soubor nevznikne.
    io::Image empty;
    CHECK(io::savePng(vfs, "/prazdny.png", empty).code == ErrorCode::InvalidArgument);
    CHECK(vfs.file("/prazdny.png") == nullptr);
    io::Image short_data = io::makeImage(4, 4);
    short_data.pixels.resize(10);
    CHECK(io::encodePng(short_data).error().code == ErrorCode::InvalidArgument);
    CHECK_FALSE(io::makeImage(0, 5).valid());
}
