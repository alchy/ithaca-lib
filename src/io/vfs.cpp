// @component io
// @purpose   Pomocne funkce nad portem Vfs: pripony, cteni a zapis celeho souboru.
// @depends   -
// @thread    worker
#include <ithaca/io/vfs.h>

#include <cctype>

namespace ithaca::io {

std::string stem(const std::string& filename) {
    const size_t dot = filename.rfind('.');
    return (dot == std::string::npos || dot == 0) ? filename : filename.substr(0, dot);
}

std::string lowerExt(const std::string& filename) {
    const size_t dot = filename.rfind('.');
    if (dot == std::string::npos || dot == 0) return {};
    std::string ext = filename.substr(dot);
    for (char& c : ext) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return ext;
}

Result<std::vector<uint8_t>> readAll(Vfs& vfs, const std::string& path, uint64_t max_bytes) {
    std::string why;
    const std::shared_ptr<IFileHandle> handle = vfs.openRead(path, &why);
    if (!handle) return makeError(ErrorCode::NotFound, why.empty() ? "cannot open " + path : why);
    const uint64_t size = handle->size();
    if (size > max_bytes) {
        return makeError(ErrorCode::InvalidArgument, path + " has " + std::to_string(size) +
                                                         " bytes, the limit is " + std::to_string(max_bytes));
    }
    std::vector<uint8_t> bytes(static_cast<size_t>(size));
    if (size > 0 && !handle->readAt(0, bytes.data(), bytes.size())) {
        return makeError(ErrorCode::Io, "cannot read " + path);
    }
    return bytes;
}

Result<std::string> readText(Vfs& vfs, const std::string& path, uint64_t max_bytes) {
    Result<std::vector<uint8_t>> bytes = readAll(vfs, path, max_bytes);
    if (!bytes.ok()) return bytes.error();
    return std::string(bytes.value().begin(), bytes.value().end());
}

Status writeAll(Vfs& vfs, const std::string& path, const void* data, size_t n) {
    const std::string dir = vfs.parent(path);
    if (!dir.empty()) vfs.makeDirs(dir);
    std::string why;
    std::unique_ptr<IFileWriter> writer = vfs.openWrite(path, &why);
    if (!writer) return makeError(ErrorCode::Io, why.empty() ? "cannot create " + path : why);
    if (n > 0 && !writer->write(data, n)) {
        writer->abandon();
        return makeError(ErrorCode::Io, "cannot write " + path);
    }
    if (!writer->commit(&why)) return makeError(ErrorCode::Io, why.empty() ? "cannot commit " + path : why);
    return okStatus();
}

Status writeText(Vfs& vfs, const std::string& path, const std::string& text) {
    return writeAll(vfs, path, text.data(), text.size());
}

}  // namespace ithaca::io
