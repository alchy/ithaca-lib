// @component io
// @purpose   Nativni IFileWriter: zapis do "<cil>.tmp" a atomicka zamena pri commit.
// @depends   util
// @thread    worker
#include <ithaca/io/file_writer.h>

#include <ithaca/util/utf8_path.h>

#include <filesystem>
#include <fstream>
#include <system_error>
#include <utility>

namespace ithaca::io {

namespace {

class NativeWriter final : public IFileWriter {
public:
    NativeWriter(std::string path, std::string temp_path) : path_(std::move(path)), temp_path_(std::move(temp_path)) {}
    ~NativeWriter() override { abandon(); }

    // Vytvori (nebo zkrati) docasny soubor.
    bool open() {
        out_.open(util::u8path(temp_path_), std::ios::binary | std::ios::trunc);
        return static_cast<bool>(out_);
    }

    bool write(const void* data, size_t n) override {
        if (!out_.is_open()) return false;
        out_.write(static_cast<const char*>(data), static_cast<std::streamsize>(n));
        if (!out_) return false;
        size_ += n;
        return true;
    }

    bool writeAt(uint64_t offset, const void* data, size_t n) override {
        if (!out_.is_open() || offset > size_ || n > size_ - offset) return false;
        out_.seekp(static_cast<std::streamoff>(offset));
        out_.write(static_cast<const char*>(data), static_cast<std::streamsize>(n));
        out_.seekp(0, std::ios::end);
        return static_cast<bool>(out_);
    }

    uint64_t size() const override { return size_; }

    // Uzavre zapis (Windows: soubor otevreny pro zapis nejde cist jinym handle).
    std::shared_ptr<IFileHandle> readBack() override {
        closeOutput();
        if (failed_ || temp_path_.empty()) return nullptr;
        return openFileHandle(temp_path_);
    }

    bool commit(std::string* err) override {
        closeOutput();
        if (failed_ || temp_path_.empty()) {
            if (err) *err = "write failed: " + (temp_path_.empty() ? path_ : temp_path_);
            abandon();
            return false;
        }
        std::string why;
        if (!replaceFile(temp_path_, path_, &why)) {
            if (err) *err = "cannot replace " + path_ + " (" + why + ")";
            abandon();
            return false;
        }
        temp_path_.clear();   // docasny soubor uz neexistuje (stal se cilem)
        return true;
    }

    void abandon() override {
        if (out_.is_open()) out_.close();
        if (!temp_path_.empty()) {
            std::error_code ec;
            std::filesystem::remove(util::u8path(temp_path_), ec);
            temp_path_.clear();
        }
    }

private:
    // Zavre vystupni proud a zapamatuje si, zda zapis az do konce probehl bez chyby.
    void closeOutput() {
        if (!out_.is_open()) return;
        if (!out_) failed_ = true;
        out_.close();
        if (out_.fail()) failed_ = true;
    }

    std::string   path_;
    std::string   temp_path_;   // prazdny = uz bylo commit / abandon
    std::ofstream out_;
    uint64_t      size_ = 0;
    bool          failed_ = false;
};

}  // namespace

std::unique_ptr<IFileWriter> openFileWriter(const std::string& path, std::string* err) {
    auto writer = std::make_unique<NativeWriter>(path, path + ".tmp");
    if (!writer->open()) {
        if (err) *err = "cannot create " + path + ".tmp";
        return nullptr;
    }
    return writer;
}

}  // namespace ithaca::io
