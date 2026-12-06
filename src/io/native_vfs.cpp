// @component io
// @purpose   Nativni adapter Vfs: std::filesystem pro dotazy a cesty, IFileHandle / IFileWriter pro data.
// @depends   util
// @thread    any
#include <ithaca/io/native_vfs.h>

#include <ithaca/util/utf8_path.h>

#include <chrono>
#include <filesystem>
#include <system_error>

namespace ithaca::io {

namespace fs = std::filesystem;
using util::u8path;
using util::u8str;

namespace {

// Cas zmeny souboru jako cislo (nanosekundy hodin souboroveho systemu); 0 pri chybe.
uint64_t modificationTime(const fs::path& path) {
    std::error_code ec;
    const fs::file_time_type time = fs::last_write_time(path, ec);
    if (ec) return 0;
    const auto ns = std::chrono::duration_cast<std::chrono::nanoseconds>(time.time_since_epoch()).count();
    return static_cast<uint64_t>(ns);
}

class NativeVfs final : public Vfs {
public:
    Stat stat(const std::string& path) override {
        Stat result;
        std::error_code ec;
        const fs::path p = u8path(path);
        const fs::file_status status = fs::status(p, ec);
        if (ec) return result;
        if (fs::is_directory(status)) {
            result.kind = FileKind::Dir;
        } else if (fs::is_regular_file(status)) {
            result.kind = FileKind::File;
            const uint64_t size = static_cast<uint64_t>(fs::file_size(p, ec));
            result.size = ec ? 0 : size;
            result.mtime_ns = modificationTime(p);
        }
        return result;
    }

    std::vector<DirEntry> list(const std::string& dir) override {
        std::vector<DirEntry> out;
        std::error_code ec;
        for (fs::directory_iterator it(u8path(dir), ec), end; !ec && it != end; it.increment(ec)) {
            DirEntry entry;
            entry.path = u8str(it->path());
            entry.name = u8str(it->path().filename());
            std::error_code entry_ec;
            if (it->is_directory(entry_ec)) {
                entry.kind = FileKind::Dir;
            } else if (it->is_regular_file(entry_ec)) {
                entry.kind = FileKind::File;
                const uint64_t size = static_cast<uint64_t>(it->file_size(entry_ec));
                entry.size = entry_ec ? 0 : size;
            }
            if (entry.kind != FileKind::None) out.push_back(std::move(entry));
        }
        return out;
    }

    std::shared_ptr<IFileHandle> openRead(const std::string& path, std::string* err) override {
        return openFileHandle(path, err);
    }

    std::unique_ptr<IFileWriter> openWrite(const std::string& path, std::string* err) override {
        return openFileWriter(path, err);
    }

    bool makeDirs(const std::string& dir) override {
        std::error_code ec;
        fs::create_directories(u8path(dir), ec);
        return fs::is_directory(u8path(dir), ec);
    }

    bool remove(const std::string& path) override {
        std::error_code ec;
        return fs::remove(u8path(path), ec);
    }

    std::string parent(const std::string& path) override {
        fs::path p = u8path(path);
        if (!p.has_filename()) p = p.parent_path();   // "C:/x/" -> "C:/x"
        const fs::path up = p.parent_path();
        return (up.empty() || up == p) ? std::string() : u8str(up);
    }

    std::string filename(const std::string& path) override {
        const fs::path p = u8path(path);
        return u8str(p.has_filename() ? p.filename() : p.parent_path().filename());
    }

    std::string join(const std::string& dir, const std::string& name) override {
        return u8str(u8path(dir) / u8path(name));
    }

    std::string normalize(const std::string& path) override {
        fs::path p = u8path(path).lexically_normal();
        // Bez koncoveho oddelovace; koren disku ("C:\\", "/") nema jmeno, ten zustane.
        if (p.has_relative_path() && !p.has_filename()) p = p.parent_path();
        return u8str(p);
    }

    bool isUnder(const std::string& root, const std::string& path) override {
        if (root.empty()) return true;
        std::error_code ec;
        const fs::path r = u8path(root);
        const fs::path p = u8path(path);
        if (fs::equivalent(p, r, ec)) return true;
        const std::string relative = u8str(p.lexically_normal().lexically_relative(r.lexically_normal()));
        return !relative.empty() && relative.rfind("..", 0) != 0;
    }

    std::string cwd() override {
        std::error_code ec;
        return u8str(fs::current_path(ec));
    }
};

}  // namespace

Vfs& nativeVfs() {
    static NativeVfs vfs;
    return vfs;
}

}  // namespace ithaca::io
