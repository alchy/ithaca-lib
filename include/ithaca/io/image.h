// @component io
// @purpose   Obrazek v pameti (Image) a jeho nacteni z PNG / JPG a ulozeni do PNG (8 bitu na kanal).
// @depends   core
// @thread    worker
//
// Image je hranice mezi vrstvami: video port, textury rendereru, export platna. Dekodovani a
// kodovani dela stb (3rd-party), jehoz implementaci vklada prave jeden soubor: src/io/image_stb.cpp.
// 16bitove PNG knihovna nezapisuje (stb to neumi; export v 16 bitech jde pres Python).
#pragma once

#include <ithaca/core/result.h>
#include <ithaca/io/vfs.h>

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace ithaca::io {

enum class PixelFormat : uint8_t { Gray8, Rgb8, Rgba8 };

// Pocet bajtu na pixel (1, 3, 4). Vlakno: libovolne, RT-SAFE. Chybu nehlasi.
constexpr int bytesPerPixel(PixelFormat format) noexcept {
    switch (format) {
        case PixelFormat::Gray8: return 1;
        case PixelFormat::Rgb8:  return 3;
        case PixelFormat::Rgba8: return 4;
    }
    return 0;
}

// Obrazek v pameti: radky shora dolu, bez zarovnani mezi pixely.
struct Image {
    int width = 0;
    int height = 0;
    int stride = 0;                              // bajtu na radek (>= width * bytesPerPixel)
    PixelFormat format = PixelFormat::Rgba8;
    std::vector<uint8_t> pixels;                 // stride * height bajtu

    // Ma obrazek kladne rozmery a dost dat? Vlakno: libovolne. Chybu nehlasi.
    bool valid() const noexcept {
        return width > 0 && height > 0 && stride >= width * bytesPerPixel(format) &&
               pixels.size() >= static_cast<size_t>(stride) * static_cast<size_t>(height);
    }
};

// Vytvori cerny (vynulovany) obrazek danych rozmeru. Vlakno: libovolne mimo RT (alokuje).
// Chybu nehlasi (nekladne rozmery daji obrazek, pro ktery valid() == false).
Image makeImage(int width, int height, PixelFormat format = PixelFormat::Rgba8);

// Dekoduje PNG nebo JPG z pameti do pozadovaneho formatu (vychozi RGBA, 8 bitu na kanal).
// Vlakno: libovolne mimo audio a GUI (velky obrazek trva desitky ms).
// Chyba: Format (neni to PNG / JPG nebo jsou data poskozena).
Result<Image> decodeImage(const uint8_t* data, size_t size, PixelFormat want = PixelFormat::Rgba8);

// Nacte obrazek PNG nebo JPG ze souboru. Vlakno: libovolne mimo audio a GUI.
// Chyby: NotFound, InvalidArgument (soubor vetsi nez 256 MiB), Io, Format,
// Unsupported (HEIC a dalsi formaty, ktere knihovna necte).
Result<Image> loadImage(Vfs& vfs, const std::string& path, PixelFormat want = PixelFormat::Rgba8);

// Zakoduje obrazek do PNG v pameti (bezeztratove, 8 bitu na kanal).
// Vlakno: libovolne mimo audio a GUI. Chyby: InvalidArgument (neplatny obrazek), Internal.
Result<std::vector<uint8_t>> encodePng(const Image& image);

// Ulozi obrazek jako PNG s atomickou zamenou souboru. Vlakno: libovolne mimo audio a GUI.
// Chyby: InvalidArgument (neplatny obrazek), Io.
Status savePng(Vfs& vfs, const std::string& path, const Image& image);

}  // namespace ithaca::io
