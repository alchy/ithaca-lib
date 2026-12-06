// @component process
// @purpose   Cast podprocesu spolecna pro vsechny platformy: wait(), cesta k Pythonu, seznam cest, strop vlaken, log.
// @depends   core, tasks, util
// @thread    worker
#include <ithaca/process/process.h>

#include "process_shared.h"

#include <ithaca/tasks/thread_rules.h>
#include <ithaca/util/utf8_path.h>

#include <cassert>
#include <filesystem>
#include <system_error>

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
