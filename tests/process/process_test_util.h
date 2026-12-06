// @component process-tests
// @purpose   Pomucky testu process: docasna slozka, cesta k Pythonu a testovacim skriptum, sberac radku a udalosti.
// @depends   process
//
// Testy pisi JEN do docasne slozky (TempDir). Python je systemovy python3 nalezeny pri konfiguraci
// (ITHACA_TEST_PYTHON); skripty v tests/process/scripts pouzivaji jen standardni knihovnu.
#pragma once

#include <ithaca/process/json_lines.h>
#include <ithaca/process/process.h>
#include <ithaca/process/worker_process.h>

#include <atomic>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <functional>
#include <sstream>
#include <string>
#include <system_error>
#include <thread>
#include <vector>

#if defined(_WIN32)
#  include <process.h>
#else
#  include <unistd.h>
#endif

#ifndef ITHACA_TEST_PYTHON
#  define ITHACA_TEST_PYTHON ""
#endif
#ifndef ITHACA_TEST_SCRIPTS_DIR
#  define ITHACA_TEST_SCRIPTS_DIR ""
#endif

namespace test_support {

inline int processId() {
#if defined(_WIN32)
    return _getpid();
#else
    return static_cast<int>(getpid());
#endif
}

// Slozka <temp>/ithaca-lib-test-<tag>-<pid>-<n>; existuje po dobu zivota objektu.
struct TempDir {
    std::filesystem::path path;

    explicit TempDir(const std::string& tag) {
        static std::atomic<int> counter{0};
        const int number = counter.fetch_add(1);
        path = std::filesystem::temp_directory_path() /
               ("ithaca-lib-test-" + tag + "-" + std::to_string(processId()) + "-" + std::to_string(number));
        std::error_code ec;
        std::filesystem::remove_all(path, ec);
        std::filesystem::create_directories(path, ec);
    }
    ~TempDir() {
        std::error_code ec;
        std::filesystem::remove_all(path, ec);
    }
    TempDir(const TempDir&) = delete;
    TempDir& operator=(const TempDir&) = delete;

    std::string str() const { return path.string(); }
    std::string file(const std::string& name) const { return (path / name).string(); }
};

// Je k dispozici Python? Bez nej se testy s podprocesem preskoci (vypisi duvod).
inline bool havePython() { return std::string(ITHACA_TEST_PYTHON).size() > 0; }

// Prikaz "python3 <skript> <argumenty...>".
inline ithaca::process::ProcessSpec scriptSpec(const std::string& script, std::vector<std::string> arguments = {}) {
    ithaca::process::ProcessSpec spec;
    spec.args.push_back(ITHACA_TEST_PYTHON);
    spec.args.push_back(std::string(ITHACA_TEST_SCRIPTS_DIR) + "/" + script);
    for (std::string& argument : arguments) spec.args.push_back(std::move(argument));
    spec.env.push_back({"PYTHONUNBUFFERED", "1"});
    spec.kill_grace_ms = 300;            // testy necekaji 3 s na SIGKILL
    return spec;
}

// Prikaz "python3 -c <kod>".
inline ithaca::process::ProcessSpec inlineSpec(const std::string& code) {
    ithaca::process::ProcessSpec spec;
    spec.args = {ITHACA_TEST_PYTHON, "-c", code};
    spec.kill_grace_ms = 300;
    return spec;
}

// Sbira radky stdout a stderr.
struct CollectSink final : ithaca::process::ILineSink {
    std::vector<std::string> out;
    std::vector<std::string> err;
    std::atomic<int> out_count{0};       // pocet radku stdout; smi cist i jine vlakno
    void onStdoutLine(std::string_view line) override {
        out.emplace_back(line);
        ++out_count;
    }
    void onStderrLine(std::string_view line) override { err.emplace_back(line); }
};

// Opakuje `condition` po 1 ms, dokud nevrati true; nejdele `timeout_ms`.
inline bool waitUntil(const std::function<bool()>& condition, int timeout_ms = 20000) {
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeout_ms);
    while (!condition()) {
        if (std::chrono::steady_clock::now() >= deadline) return false;
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    return true;
}

// Cte udalosti workeru, dokud `accept` nevrati true; nejdele `timeout_ms`. Vsechny prectene
// udalosti prida do `seen` (kdyz neni nullptr). false = vyprsel limit nebo proces skoncil drive.
inline bool pollUntil(ithaca::process::WorkerProcess& worker,
                      const std::function<bool(const ithaca::process::JobEvent&)>& accept,
                      std::vector<ithaca::process::JobEvent>* seen = nullptr, int timeout_ms = 20000) {
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeout_ms);
    while (std::chrono::steady_clock::now() < deadline) {
        ithaca::process::JobEvent event;
        if (!worker.poll(event, 20)) {
            if (!worker.alive()) {
                // Po konci procesu jeste mohou cekat udalosti; kdyz ne, uz zadna neprijde.
                if (!worker.poll(event, 0)) return false;
            } else {
                continue;
            }
        }
        if (seen) seen->push_back(event);
        if (accept(event)) return true;
    }
    return false;
}

inline std::string readTextFile(const std::string& path) {
    std::ifstream file(path, std::ios::binary);
    std::ostringstream text;
    text << file.rdbuf();
    return text.str();
}

}  // namespace test_support
