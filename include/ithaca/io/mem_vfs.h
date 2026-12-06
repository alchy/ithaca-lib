// @component io
// @purpose   Souborovy system v pameti (adapter Vfs) pro testy: loadery a artefakty bez disku.
// @depends   -
// @thread    any
//
// Testovaci podpora portu Vfs (v ithaca-legacy sdk/testkit/mem_vfs.h). Cesty pouzivaji '/'
// ("/lib/a.tone"). Soubor zapsany pres openWrite() se objevi az pri commit() - stejne jako na
// disku. Vsechny metody jsou chranene zamkem, takze MemVfs smi pouzivat vice vlaken (testy
// zapisovatele a ctenare). Navic umi to, co disk neumi: nechat vybrany commit selhat
// (setCommitHook) a vypsat poradi zapisu (commitLog) - tim se testuje poradi atomickeho zapisu.
#pragma once

#include <ithaca/io/vfs.h>

#include <cstring>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace ithaca::io {

class MemVfs final : public Vfs {
public:
    using Bytes = std::vector<uint8_t>;
    // Rozhodne o osudu commit(): true = soubor se zapise, false = commit selze (simulace chyby disku).
    using CommitHook = std::function<bool(const std::string& path)>;

    // -- priprava a kontrola obsahu (libovolne vlakno, chybu nehlasi) ----------------------------

    // Prida slozku (vcetne nadrazenych).
    void addDir(const std::string& path) {
        std::lock_guard<std::mutex> lock(mutex_);
        addDirsLocked(path);
    }
    // Prida nebo prepise soubor; nadrazene slozky vzniknou samy.
    void addFile(const std::string& path, Bytes bytes) {
        std::lock_guard<std::mutex> lock(mutex_);
        putFileLocked(path, std::move(bytes));
    }
    // Prida nebo prepise textovy soubor.
    void addText(const std::string& path, const std::string& text) { addFile(path, Bytes(text.begin(), text.end())); }

    // Obsah souboru; nullptr = soubor neexistuje.
    std::shared_ptr<const Bytes> file(const std::string& path) const {
        std::lock_guard<std::mutex> lock(mutex_);
        const auto found = files_.find(path);
        return found == files_.end() ? nullptr : found->second.bytes;
    }
    // Obsah souboru jako text; "" = soubor neexistuje.
    std::string text(const std::string& path) const {
        const std::shared_ptr<const Bytes> bytes = file(path);
        return bytes ? std::string(bytes->begin(), bytes->end()) : std::string();
    }

    // Nastavi rozhodovani o commit() (prazdna funkce = vse projde).
    void setCommitHook(CommitHook hook) {
        std::lock_guard<std::mutex> lock(mutex_);
        commit_hook_ = std::move(hook);
    }
    // Cesty uspesne zapsanych souboru v poradi commit().
    std::vector<std::string> commitLog() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return commit_log_;
    }

    // -- port Vfs ------------------------------------------------------------------------------

    Stat stat(const std::string& path) override {
        std::lock_guard<std::mutex> lock(mutex_);
        Stat result;
        if (const auto found = files_.find(path); found != files_.end()) {
            result.kind = FileKind::File;
            result.size = found->second.bytes->size();
            result.mtime_ns = found->second.generation;
        } else if (dirs_.count(path) != 0) {
            result.kind = FileKind::Dir;
        }
        return result;
    }

    std::vector<DirEntry> list(const std::string& dir) override {
        std::lock_guard<std::mutex> lock(mutex_);
        std::vector<DirEntry> out;
        for (const auto& [path, entry] : files_) {
            if (parent(path) == dir) out.push_back({filename(path), path, FileKind::File, entry.bytes->size()});
        }
        for (const std::string& path : dirs_) {
            if (path != dir && parent(path) == dir) out.push_back({filename(path), path, FileKind::Dir, 0});
        }
        return out;
    }

    std::shared_ptr<IFileHandle> openRead(const std::string& path, std::string* err = nullptr) override {
        std::lock_guard<std::mutex> lock(mutex_);
        const auto found = files_.find(path);
        if (found == files_.end()) {
            if (err) *err = "cannot open " + path + " (no such file)";
            return nullptr;
        }
        return std::make_shared<MemFile>(found->second.bytes);
    }

    std::unique_ptr<IFileWriter> openWrite(const std::string& path, std::string* /*err*/ = nullptr) override {
        return std::make_unique<MemWriter>(*this, path);
    }

    bool makeDirs(const std::string& dir) override {
        std::lock_guard<std::mutex> lock(mutex_);
        addDirsLocked(dir);
        return true;
    }

    bool remove(const std::string& path) override {
        std::lock_guard<std::mutex> lock(mutex_);
        return files_.erase(path) > 0;
    }

    std::string parent(const std::string& path) override {
        const size_t slash = path.rfind('/');
        return (slash == std::string::npos || slash == 0) ? std::string() : path.substr(0, slash);
    }
    std::string filename(const std::string& path) override {
        const size_t slash = path.rfind('/');
        return slash == std::string::npos ? path : path.substr(slash + 1);
    }
    std::string join(const std::string& dir, const std::string& name) override {
        return (dir.empty() || dir.back() == '/') ? dir + name : dir + "/" + name;
    }
    std::string normalize(const std::string& path) override {
        return path.size() > 1 && path.back() == '/' ? path.substr(0, path.size() - 1) : path;
    }
    bool isUnder(const std::string& root, const std::string& path) override {
        return root.empty() || path == root || path.rfind(root + "/", 0) == 0;
    }
    std::string cwd() override { return "/"; }

private:
    struct Entry {
        std::shared_ptr<const Bytes> bytes;
        uint64_t generation = 0;   // roste s kazdym zapisem; hlasi se jako Stat::mtime_ns
    };

    // Cteni: drzi sdileny obsah, takze prepsani nebo smazani souboru otevreny handle neovlivni
    // (stejne jako na disku).
    class MemFile final : public IFileHandle {
    public:
        explicit MemFile(std::shared_ptr<const Bytes> bytes) : bytes_(std::move(bytes)) {}
        bool readAt(uint64_t offset, void* buffer, size_t n) const override {
            if (offset > bytes_->size() || n > bytes_->size() - offset) return false;
            if (n > 0) std::memcpy(buffer, bytes_->data() + offset, n);
            return true;
        }
        uint64_t size() const override { return bytes_->size(); }

    private:
        std::shared_ptr<const Bytes> bytes_;
    };

    // Zapis do pameti: soubor se objevi az pri commit().
    class MemWriter final : public IFileWriter {
    public:
        MemWriter(MemVfs& vfs, std::string path) : vfs_(vfs), path_(std::move(path)) {}
        bool write(const void* data, size_t n) override {
            if (closed_) return false;
            const uint8_t* bytes = static_cast<const uint8_t*>(data);
            buffer_.insert(buffer_.end(), bytes, bytes + n);
            return true;
        }
        bool writeAt(uint64_t offset, const void* data, size_t n) override {
            if (closed_ || offset > buffer_.size() || n > buffer_.size() - offset) return false;
            if (n > 0) std::memcpy(buffer_.data() + offset, data, n);
            return true;
        }
        uint64_t size() const override { return buffer_.size(); }
        std::shared_ptr<IFileHandle> readBack() override {
            if (done_) return nullptr;
            closed_ = true;
            return std::make_shared<MemFile>(std::make_shared<const Bytes>(buffer_));
        }
        bool commit(std::string* err = nullptr) override {
            if (done_) return false;
            done_ = true;
            closed_ = true;
            if (!vfs_.commitFile(path_, std::move(buffer_))) {
                if (err) *err = "cannot replace " + path_ + " (commit refused by test hook)";
                return false;
            }
            return true;
        }
        void abandon() override {
            done_ = true;
            closed_ = true;
            buffer_.clear();
        }

    private:
        MemVfs&     vfs_;
        std::string path_;
        Bytes       buffer_;
        bool        closed_ = false;   // dalsi write() uz neni dovolen
        bool        done_ = false;     // probehl commit() nebo abandon()
    };

    // Dokonci zapis souboru; false = hook zapis odmitl.
    bool commitFile(const std::string& path, Bytes&& bytes) {
        std::lock_guard<std::mutex> lock(mutex_);
        if (commit_hook_ && !commit_hook_(path)) return false;
        putFileLocked(path, std::move(bytes));
        commit_log_.push_back(path);
        return true;
    }

    void putFileLocked(const std::string& path, Bytes&& bytes) {
        Entry entry;
        entry.bytes = std::make_shared<const Bytes>(std::move(bytes));
        entry.generation = ++generation_;
        files_[path] = std::move(entry);
        addDirsLocked(parent(path));
    }

    void addDirsLocked(const std::string& dir) {
        for (std::string d = dir; !d.empty() && d != "/"; d = parent(d)) dirs_.insert(d);
    }

    mutable std::mutex              mutex_;
    std::map<std::string, Entry>    files_;
    std::set<std::string>           dirs_;
    uint64_t                        generation_ = 0;
    CommitHook                      commit_hook_;
    std::vector<std::string>        commit_log_;
};

}  // namespace ithaca::io
