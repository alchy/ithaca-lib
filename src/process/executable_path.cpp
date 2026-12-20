// @component process
// @purpose   Cesta k vlastnimu programu od OS a k pomocnemu programu ve stejne slozce (bez PATH a CWD).
// @depends   util
// @thread    worker
//
// Prevzato z WIP c51cdb1 (audit LIB-1, doplnek S19 bod 23) a opraveno: zadny tichy nahradni postup
// (weakly_canonical, puvodni cesta), chyba OS = Io (ne NotFound), odkaz vedle programu se odmita
// (jinak by vedl mimo slozku aplikace) a na POSIX se overuje pravo spusteni. Cesty jsou UTF-8
// std::string jako u venvPython.
#include <ithaca/process/process.h>

#include <ithaca/util/utf8_path.h>

#include <filesystem>
#include <string>
#include <system_error>
#include <vector>

#if defined(_WIN32)
#  ifndef NOMINMAX
#    define NOMINMAX
#  endif
#  include <windows.h>
#elif defined(__APPLE__)
#  include <mach-o/dyld.h>
#  include <sys/stat.h>
#else
#  include <cerrno>
#  include <cstring>
#  include <sys/stat.h>
#  include <unistd.h>
#endif

namespace ithaca::process {

namespace {

// Surova cesta od OS (jeste ne kanonicka).
Result<std::filesystem::path> rawExecutablePath() {
#if defined(_WIN32)
    std::wstring buffer(MAX_PATH, L'\0');
    for (;;) {
        const DWORD length = GetModuleFileNameW(nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));
        if (length == 0) return makeError(ErrorCode::Io, "GetModuleFileNameW failed (Windows error " + std::to_string(GetLastError()) + ")");
        if (length < buffer.size()) {
            buffer.resize(length);
            return std::filesystem::path(buffer);
        }
        // Buffer byl maly (vysledek oriznut): zvetsit, nejvys na limit dlouhe cesty Windows.
        if (buffer.size() >= 32768) return makeError(ErrorCode::Io, "executable path is longer than 32768 characters");
        buffer.resize(buffer.size() * 2, L'\0');
    }
#elif defined(__APPLE__)
    uint32_t size = 0;
    // Prvni volani s nulovym bufferem jen zjisti delku (vraci -1 a size nastavi), vysledek je ocekavany.
    if (_NSGetExecutablePath(nullptr, &size) == 0 || size == 0) return makeError(ErrorCode::Io, "_NSGetExecutablePath did not report a size");
    std::vector<char> buffer(static_cast<size_t>(size) + 1, '\0');
    if (_NSGetExecutablePath(buffer.data(), &size) != 0) return makeError(ErrorCode::Io, "_NSGetExecutablePath failed");
    return util::u8path(std::string(buffer.data()));
#else
    std::vector<char> buffer(1024, '\0');
    for (;;) {
        const ssize_t length = ::readlink("/proc/self/exe", buffer.data(), buffer.size());
        if (length < 0) return makeError(ErrorCode::Io, std::string("readlink(/proc/self/exe) failed: ") + std::strerror(errno));
        if (static_cast<size_t>(length) < buffer.size()) return util::u8path(std::string(buffer.data(), static_cast<size_t>(length)));
        if (buffer.size() >= 65536) return makeError(ErrorCode::Io, "executable path is longer than 65536 bytes");
        buffer.resize(buffer.size() * 2, '\0');
    }
#endif
}

}  // namespace

Result<std::string> currentExecutablePath() {
    Result<std::filesystem::path> raw = rawExecutablePath();
    if (!raw.ok()) return raw.error();
    // Kanonicka cesta bez nahradniho postupu: smazany nebo nahrazeny program (Linux pripoji
    // " (deleted)") je chyba, ne odhad.
    std::error_code             ec;
    const std::filesystem::path resolved = std::filesystem::canonical(raw.value(), ec);
    if (ec) return makeError(ErrorCode::Io, "cannot resolve the executable path " + util::u8str(raw.value()) + ": " + ec.message());
    if (!resolved.is_absolute()) return makeError(ErrorCode::Io, "executable path is not absolute: " + util::u8str(resolved));
    return util::u8str(resolved);
}

Result<std::string> resolveSiblingExecutable(std::string_view exe_name) {
    if (exe_name.empty() || exe_name == "." || exe_name == "..") {
        return makeError(ErrorCode::InvalidArgument, "sibling executable name must be a plain file name");
    }
    for (const char c : exe_name) {
        if (c == '/' || c == '\\' || c == ':' || c == '\0') {
            return makeError(ErrorCode::InvalidArgument, "sibling executable name must not contain a path separator");
        }
    }
    const Result<std::string> self = currentExecutablePath();
    if (!self.ok()) return self.error();
    const std::filesystem::path directory = util::u8path(self.value()).parent_path();

    std::string file_name(exe_name);
#if defined(_WIN32)
    const auto lower = [](char c) { return (c >= 'A' && c <= 'Z') ? static_cast<char>(c - 'A' + 'a') : c; };
    const bool has_exe = file_name.size() >= 4 && file_name[file_name.size() - 4] == '.' && lower(file_name[file_name.size() - 3]) == 'e' &&
                         lower(file_name[file_name.size() - 2]) == 'x' && lower(file_name[file_name.size() - 1]) == 'e';
    if (!has_exe) file_name += ".exe";
#endif
    const std::filesystem::path candidate = directory / util::u8path(file_name);
    const std::string           shown = util::u8str(candidate);

    std::error_code                   ec;
    const std::filesystem::file_status status = std::filesystem::symlink_status(candidate, ec);
    if (status.type() == std::filesystem::file_type::not_found) {
        return makeError(ErrorCode::NotFound, "no program next to the application: " + shown);
    }
    if (ec) return makeError(ErrorCode::Io, "cannot inspect " + shown + ": " + ec.message());
    // Odkaz by mohl vest mimo slozku aplikace (podvrzeny pomocny program): odmitnout. Kontroly plati jen
    // v okamziku volani (cesta se spousti pozdeji): predpoklad je slozka aplikace zapisovatelna jen spravcem.
    if (status.type() == std::filesystem::file_type::symlink) return makeError(ErrorCode::Io, "program next to the application is a symbolic link: " + shown);
    if (status.type() != std::filesystem::file_type::regular) return makeError(ErrorCode::Io, "not a regular file: " + shown);
#if !defined(_WIN32)
    struct stat info {};
    if (::stat(candidate.c_str(), &info) != 0) return makeError(ErrorCode::Io, "cannot inspect " + shown);
    if ((info.st_mode & (S_IXUSR | S_IXGRP | S_IXOTH)) == 0) return makeError(ErrorCode::Io, "program next to the application is not executable: " + shown);
#endif
    return shown;
}

}  // namespace ithaca::process
