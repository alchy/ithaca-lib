// @component process
// @purpose   Cast podprocesu spolecna pro vsechny platformy: wait(), bezpecna cesta k vlastnimu a sousednimu programu, cesta k Pythonu, seznam cest, strop vlaken, log.
// @depends   tasks, util
// @thread    worker
#include <ithaca/process/process.h>

#include "process_shared.h"

#include <ithaca/tasks/thread_rules.h>
#include <ithaca/util/utf8_path.h>

#include <cassert>
#include <cerrno>
#include <cstring>
#include <filesystem>
#include <system_error>
#include <vector>

#if defined(_WIN32)
#  include <windows.h>
#elif defined(__APPLE__)
#  include <mach-o/dyld.h>
#else
#  include <unistd.h>
#endif

namespace ithaca::process {

namespace detail {

bool OutputLog::open(const std::string& path) {
    close();
    // Uzke retezce jsou i na Windows v UTF-8 (manifest programu, viz util/utf8_path.h).
    file_ = std::fopen(path.c_str(), "wb");
    return file_ != nullptr;
}

void OutputLog::line(std::string_view text, bool is_stderr) {
    if (!file_) return;
    if (is_stderr) std::fputs("[stderr] ", file_);
    std::fwrite(text.data(), 1, text.size(), file_);
    std::fputc('\n', file_);
    std::fflush(file_);
}

void OutputLog::close() {
    if (file_) std::fclose(file_);
    file_ = nullptr;
}

}  // namespace detail

Result<ProcessExit> Process::wait(ILineSink& sink, const std::atomic<bool>* cancel) {
    assert(!tasks::isGuiThread() && "Process::wait() blokuje - ne z GUI vlakna");
    // Nespusteny proces: pump() by hned vratil false a exitInfo() by lhalo.
    if (!started_once_) return makeError(ErrorCode::InvalidArgument, "process was not started");
    bool cancel_sent = false;
    while (pump(&sink, 50)) {
        if (cancel != nullptr && !cancel_sent && cancel->load(std::memory_order_acquire)) {
            cancel_sent = true;
            terminate();
        }
    }
    return exitInfo();
}

Result<std::filesystem::path> currentExecutablePath() {
    std::filesystem::path raw;
#if defined(_WIN32)
    std::wstring buffer(MAX_PATH, L'\0');
    for (;;) {
        const DWORD len = GetModuleFileNameW(nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));
        if (len == 0) {
            return makeError(ErrorCode::Io, "GetModuleFileNameW failed (" + std::to_string(GetLastError()) + ")");
        }
        if (len < buffer.size()) {
            buffer.resize(len);
            break;
        }
        if (buffer.size() >= 32768) {
            return makeError(ErrorCode::Io, "GetModuleFileNameW path exceeds 32768 characters");
        }
        buffer.resize(buffer.size() * 2, L'\0');
    }
    raw = std::filesystem::path(buffer);
#elif defined(__APPLE__)
    uint32_t size = 0;
    (void)_NSGetExecutablePath(nullptr, &size);
    if (size == 0) {
        return makeError(ErrorCode::Io, "_NSGetExecutablePath returned zero buffer size");
    }
    std::vector<char> buffer(static_cast<size_t>(size) + 1, '\0');
    if (_NSGetExecutablePath(buffer.data(), &size) != 0) {
        return makeError(ErrorCode::Io, "_NSGetExecutablePath failed");
    }
    raw = util::u8path(buffer.data());
#else
    std::vector<char> buffer(1024, '\0');
    ssize_t len = -1;
    for (;;) {
        len = ::readlink("/proc/self/exe", buffer.data(), buffer.size());
        if (len < 0) {
            return makeError(ErrorCode::Io, std::string("readlink(/proc/self/exe) failed: ") + std::strerror(errno));
        }
        if (static_cast<size_t>(len) < buffer.size()) {
            break;
        }
        if (buffer.size() >= 65536) {
            return makeError(ErrorCode::Io, "/proc/self/exe path exceeds 65536 bytes");
        }
        buffer.resize(buffer.size() * 2, '\0');
    }
    raw = util::u8path(std::string(buffer.data(), static_cast<size_t>(len)));
#endif

    std::error_code ec;
    std::filesystem::path resolved = std::filesystem::canonical(raw, ec);
    if (ec || resolved.empty()) {
        ec.clear();
        resolved = std::filesystem::weakly_canonical(raw, ec);
    }
    if (ec || resolved.empty() || !resolved.is_absolute()) {
        return makeError(ErrorCode::NotFound, "cannot canonicalize current executable path");
    }
    return resolved;
}

Result<std::filesystem::path> resolveSiblingExecutable(std::string_view exe_name) {
    if (exe_name.empty() || exe_name == "." || exe_name == "..") {
        return makeError(ErrorCode::InvalidArgument, "sibling executable name must not be empty or dot-relative");
    }
    for (const char c : exe_name) {
        if (c == '/' || c == '\\' || c == ':' || c == '\0') {
            return makeError(ErrorCode::InvalidArgument,
                             "sibling executable name must be a plain filename without path separators");
        }
    }

    const Result<std::filesystem::path> self = currentExecutablePath();
    if (!self.ok()) return self.error();
    const std::filesystem::path dir = self.value().parent_path();
    if (dir.empty() || !dir.is_absolute()) {
        return makeError(ErrorCode::Io, "current executable parent directory is not absolute");
    }

    std::string filename(exe_name);
#if defined(_WIN32)
    auto has_exe_suffix = [](std::string_view s) {
        if (s.size() < 4) return false;
        const std::string_view tail = s.substr(s.size() - 4);
        return tail[0] == '.' &&
               (tail[1] == 'e' || tail[1] == 'E') &&
               (tail[2] == 'x' || tail[2] == 'X') &&
               (tail[3] == 'e' || tail[3] == 'E');
    };
    if (!has_exe_suffix(filename)) filename += ".exe";
#endif

    const std::filesystem::path candidate = dir / util::u8path(filename);
    std::error_code ec;
    if (!std::filesystem::exists(candidate, ec) || !std::filesystem::is_regular_file(candidate, ec)) {
        return makeError(ErrorCode::NotFound,
                         "sibling executable not found next to current binary: '" + util::u8str(candidate) + "'");
    }
    std::filesystem::path canonical_candidate = std::filesystem::weakly_canonical(candidate, ec);
    if (ec || canonical_candidate.empty()) canonical_candidate = candidate;
    return canonical_candidate;
}

Result<std::string> venvPython(const std::string& venv_dir) {
#if defined(_WIN32)
    const std::filesystem::path python = util::u8path(venv_dir) / "Scripts" / "python.exe";
#else
    const std::filesystem::path python = util::u8path(venv_dir) / "bin" / "python";
#endif
    std::error_code ec;
    if (!std::filesystem::exists(python, ec)) {
        return makeError(ErrorCode::NotFound, "Python interpreter not found at '" + util::u8str(python) +
                                                  "'; create the environment with: python3 -m venv " + venv_dir);
    }
    return util::u8str(python);
}

std::string joinPathList(const std::vector<std::string>& paths) {
#if defined(_WIN32)
    const char separator = ';';
#else
    const char separator = ':';
#endif
    std::string joined;
    for (const std::string& path : paths) {
        if (path.empty()) continue;
        if (!joined.empty()) joined.push_back(separator);
        joined += path;
    }
    return joined;
}

std::vector<std::pair<std::string, std::string>> threadLimitEnv(int threads) {
    const std::string value = std::to_string(threads < 1 ? 1 : threads);
    return {
        {kThreadsEnv, value},
        {"OMP_NUM_THREADS", value},
        {"OPENBLAS_NUM_THREADS", value},
        {"MKL_NUM_THREADS", value},
        {"VECLIB_MAXIMUM_THREADS", value},
        {"NUMEXPR_NUM_THREADS", value},
    };
}

}  // namespace ithaca::process
