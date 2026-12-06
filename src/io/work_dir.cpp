// @component io
// @purpose   Cesta, zalozeni a vycisteni pracovni slozky nastroje (mezipameti) se znackou.
// @depends   -
// @thread    worker
#include <ithaca/io/work_dir.h>

namespace ithaca::io {

namespace {

// Nejvetsi hloubka podslozek pri cisteni (ochrana pred zacyklenim pres odkazy).
constexpr int kMaxClearDepth = 32;

// Smaze obsah slozky rekurzivne. `keep_marker`: znacka v teto urovni zustane.
// Vraci false, kdyz neco smazat neslo.
bool clearFolder(Vfs& vfs, const std::string& dir, bool keep_marker, int depth, size_t& removed_files) {
    bool all_removed = true;
    for (const DirEntry& entry : vfs.list(dir)) {
        if (entry.kind == FileKind::Dir) {
            // NEJDRIV zkusit polozku smazat bez vstupu dovnitr: symbolicky odkaz na slozku se tim
            // smaze jako odkaz a jeho cil (cizi slozka mimo mezipamet) zustane nedotceny. Smazat
            // jde i prazdna slozka; neprazdna skutecna slozka smazat nejde a teprve do te se vstoupi.
            if (vfs.remove(entry.path)) continue;
            if (depth >= kMaxClearDepth || !clearFolder(vfs, entry.path, false, depth + 1, removed_files)) {
                all_removed = false;
                continue;
            }
            // Prazdnou podslozku smaze adapter disku; adapter v pameti slozky nevede (zmizi
            // s poslednim souborem), proto se chyba hlasi jen kdyz ve slozce neco zustalo.
            if (!vfs.remove(entry.path) && !vfs.list(entry.path).empty()) all_removed = false;
        } else if (entry.kind == FileKind::File) {
            if (keep_marker && entry.name == kWorkDirMarker) continue;
            if (vfs.remove(entry.path)) {
                ++removed_files;
            } else {
                all_removed = false;
            }
        }
    }
    return all_removed;
}

}  // namespace

bool isValidWorkName(const std::string& name) noexcept {
    if (name.empty() || name.size() > 64 || name == "." || name == "..") return false;
    // Mezera na zacatku a mezera nebo tecka na konci: Windows je ve jmenu slozky tise uriznou.
    if (name.front() == ' ' || name.back() == ' ' || name.back() == '.') return false;
    for (const char c : name) {
        const unsigned char u = static_cast<unsigned char>(c);
        if (u < 0x20 || u == 0x7f) return false;                     // ridici znaky
        switch (c) {
            case '/': case '\\':                                       // oddelovace cest
            case ':': case '*': case '?': case '"': case '<': case '>': case '|':   // zakazane na Windows
                return false;
            default:
                break;
        }
    }
    return true;
}

Result<std::string> workDirPath(Vfs& vfs, const std::string& root, const std::string& program, const std::string& item) {
    if (!isValidWorkName(program)) {
        return makeError(ErrorCode::InvalidArgument, "invalid work folder program name '" + program + "'");
    }
    if (!item.empty() && !isValidWorkName(item)) {
        return makeError(ErrorCode::InvalidArgument, "invalid work folder item name '" + item + "'");
    }
    std::string path = vfs.join(root.empty() ? vfs.cwd() : root, program + "-work");
    if (!item.empty()) path = vfs.join(path, item);
    return path;
}

Result<std::string> prepareWorkDir(Vfs& vfs, const std::string& root, const std::string& program, const std::string& item) {
    Result<std::string> path = workDirPath(vfs, root, program, item);
    if (!path.ok()) return path.error();
    if (!vfs.makeDirs(path.value())) return makeError(ErrorCode::Io, "cannot create work folder " + path.value());
    if (!isWorkDir(vfs, path.value())) {
        const std::string note = "Work folder of '" + program + "': a cache that can be deleted at any time.\n";
        const Status marked = writeText(vfs, vfs.join(path.value(), kWorkDirMarker), note);
        if (!marked.ok()) return marked;
    }
    return path;
}

bool isWorkDir(Vfs& vfs, const std::string& dir) {
    return !dir.empty() && vfs.stat(vfs.join(dir, kWorkDirMarker)).kind == FileKind::File;
}

Result<size_t> clearWorkDir(Vfs& vfs, const std::string& dir) {
    if (!isWorkDir(vfs, dir)) {
        return makeError(ErrorCode::InvalidArgument,
                         "'" + dir + "' is not a work folder (no " + kWorkDirMarker + " file), nothing was deleted");
    }
    size_t removed_files = 0;
    if (!clearFolder(vfs, dir, true, 0, removed_files)) {
        return makeError(ErrorCode::Io, "some files in work folder " + dir + " could not be deleted");
    }
    return removed_files;
}

}  // namespace ithaca::io
