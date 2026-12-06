// @component io
// @purpose   Adapter stb: dekodovani PNG / JPG a kodovani PNG. JEDINY soubor knihovny s implementaci stb.
// @depends   -
// @thread    worker
//
// Funkce stb jsou tady prelozene jako staticke (STB_IMAGE_STATIC, STB_IMAGE_WRITE_STATIC), aby
// se symboly nesrazily, kdyby aplikace mela vlastni kopii stb.
#include <ithaca/io/image.h>

#include <climits>
#include <cstring>

#if defined(__clang__) || defined(__GNUC__)
#  pragma GCC diagnostic push
#  pragma GCC diagnostic ignored "-Wunused-function"
#  pragma GCC diagnostic ignored "-Wsign-compare"
#  pragma GCC diagnostic ignored "-Wmissing-field-initializers"
#endif
#define STB_IMAGE_STATIC
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#define STBI_NO_STDIO
#include <stb_image.h>
#define STB_IMAGE_WRITE_STATIC
#define STB_IMAGE_WRITE_IMPLEMENTATION
#define STBI_WRITE_NO_STDIO
#include <stb_image_write.h>
#if defined(__clang__) || defined(__GNUC__)
#  pragma GCC diagnostic pop
#endif

namespace ithaca::io {

namespace {

constexpr uint64_t kImageFileLimit = 256ull * 1024 * 1024;

// Zpetne volani stb: pripise zakodovany kus PNG do vektoru.
void appendToVector(void* context, void* data, int size) {
    auto* out = static_cast<std::vector<uint8_t>*>(context);
    const uint8_t* bytes = static_cast<const uint8_t*>(data);
    out->insert(out->end(), bytes, bytes + size);
}

}  // namespace

Image makeImage(int width, int height, PixelFormat format) {
    Image image;
    image.width = width;
    image.height = height;
    image.format = format;
    if (width > 0 && height > 0) {
        image.stride = width * bytesPerPixel(format);
        image.pixels.assign(static_cast<size_t>(image.stride) * static_cast<size_t>(height), 0);
    }
    return image;
}

Result<Image> decodeImage(const uint8_t* data, size_t size, PixelFormat want) {
    if (data == nullptr || size == 0 || size > static_cast<size_t>(INT_MAX)) {
        return makeError(ErrorCode::Format, "image data is empty or too large");
    }
    int width = 0;
    int height = 0;
    int channels_in_file = 0;
    const int channels = bytesPerPixel(want);
    stbi_uc* decoded = stbi_load_from_memory(data, static_cast<int>(size), &width, &height, &channels_in_file, channels);
    if (decoded == nullptr) {
        const char* reason = stbi_failure_reason();
        return makeError(ErrorCode::Format, std::string("cannot decode image: ") + (reason ? reason : "unknown format"));
    }
    Image image;
    image.width = width;
    image.height = height;
    image.format = want;
    image.stride = width * channels;
    const size_t bytes = static_cast<size_t>(image.stride) * static_cast<size_t>(height);
    image.pixels.assign(decoded, decoded + bytes);
    stbi_image_free(decoded);
    return image;
}

Result<Image> loadImage(Vfs& vfs, const std::string& path, PixelFormat want) {
    const std::string ext = lowerExt(vfs.filename(path));
    if (ext == ".heic" || ext == ".heif") {
        return makeError(ErrorCode::Unsupported, "HEIC images are not supported, convert to PNG or JPG: " + path);
    }
    Result<std::vector<uint8_t>> bytes = readAll(vfs, path, kImageFileLimit);
    if (!bytes.ok()) return bytes.error();
    Result<Image> image = decodeImage(bytes.value().data(), bytes.value().size(), want);
    if (!image.ok()) return makeError(image.error().code, image.error().message + " (" + path + ")");
    return image;
}

Result<std::vector<uint8_t>> encodePng(const Image& image) {
    if (!image.valid()) return makeError(ErrorCode::InvalidArgument, "cannot encode an empty or inconsistent image");
    std::vector<uint8_t> png;
    const int ok = stbi_write_png_to_func(appendToVector, &png, image.width, image.height,
                                          bytesPerPixel(image.format), image.pixels.data(), image.stride);
    if (ok == 0 || png.empty()) return makeError(ErrorCode::Internal, "PNG encoder failed");
    return png;
}

Status savePng(Vfs& vfs, const std::string& path, const Image& image) {
    Result<std::vector<uint8_t>> png = encodePng(image);
    if (!png.ok()) return png.error();
    return writeAll(vfs, path, png.value().data(), png.value().size());
}

}  // namespace ithaca::io
