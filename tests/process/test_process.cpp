// @component process-tests
// @purpose   Test podprocesu se skutecnym skriptem v Pythonu: radky, stdin, kody, pad, limit casu, zruseni stromu, soubeh.
// @depends   process, core
#include <doctest.h>

#include "process_test_util.h"

#include <ithaca/core/result.h>
#include <ithaca/process/json_lines.h>
#include <ithaca/process/process.h>

#include <atomic>
#include <chrono>
#include <cstdlib>
#include <fstream>
#include <string>
#include <thread>
#include <vector>

#if !defined(_WIN32)
#  include <cerrno>
#  include <fcntl.h>
#  include <signal.h>
#  include <sys/stat.h>
#  include <unistd.h>
#endif

using namespace ithaca;
using test_support::CollectSink;
using test_support::inlineSpec;
using test_support::scriptSpec;
using test_support::TempDir;
using test_support::waitUntil;

#define REQUIRE_PYTHON()                                                         \
    if (!test_support::havePython()) {                                           \
        MESSAGE("python3 nenalezen pri konfiguraci - test s podprocesem preskocen"); \
        return;                                                                  \
    }

namespace {

int64_t elapsedMs(std::chrono::steady_clock::time_point begin) {
    return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - begin).count();
}

}  // namespace

TEST_CASE("process: chyby spusteni hodnotou") {
    process::Process process;
    CollectSink sink;
    CHECK(process.wait(sink).error().code == ErrorCode::InvalidArgument);   // nespusteno
    CHECK_FALSE(process.running());
    CHECK(process.pid() == 0);
    CHECK_FALSE(process.pump(&sink, 0));

    process::ProcessSpec empty;
    CHECK(process.start(empty).code == ErrorCode::InvalidArgument);

    process::ProcessSpec missing;
    missing.args = {"/nonexistent/ithaca-no-such-program"};
    CHECK(process.start(missing).code == ErrorCode::NotFound);
    CHECK_FALSE(process.running());
    CHECK(process.writeLine("x").code == ErrorCode::InvalidArgument);        // stdin neni otevreny
}

TEST_CASE("process: stdout a stderr po radcich, navratovy kod, soubor logu") {
    REQUIRE_PYTHON();
    TempDir dir("process");
    process::ProcessSpec spec = scriptSpec("oneshot.py", {"ok"});
    spec.log_file = dir.file("job.log");
    process::Process process;
    REQUIRE(process.start(spec).ok());
    CHECK(process.running());
    CHECK(process.pid() > 0);
    CHECK(process.start(spec).code == ErrorCode::InvalidArgument);           // uz bezi

    CollectSink sink;
    Result<process::ProcessExit> exit = process.wait(sink);
    REQUIRE(exit.ok());
    CHECK(exit.value().code == 0);
    CHECK_FALSE(exit.value().signaled);
    CHECK_FALSE(exit.value().cancelled);
    CHECK_FALSE(exit.value().timed_out);
    CHECK_FALSE(process.running());
    CHECK(process.pid() == 0);

    // hello + 5x progress + log + 2 radky mimo protokol + result
    REQUIRE(sink.out.size() == 10);
    CHECK(process::parseEventLine(sink.out[0]).type == process::JobEventType::Hello);
    CHECK(process::parseEventLine(sink.out[5]).done == 5);
    CHECK(sink.out[7] == "this line is not JSON");
    CHECK(process::parseEventLine(sink.out[9]).type == process::JobEventType::Result);
    REQUIRE(sink.err.size() == 1);
    CHECK(sink.err[0] == "warning on stderr");

    // Log obsahuje cely vystup; radky stderr jsou oznacene.
    const std::string log = test_support::readTextFile(spec.log_file);
    CHECK(log.find("this line is not JSON") != std::string::npos);
    CHECK(log.find("[stderr] warning on stderr") != std::string::npos);
    CHECK(log.find("\"event\": \"result\"") != std::string::npos);
}

TEST_CASE("process: merge_stderr posila stderr mezi radky stdout") {
    REQUIRE_PYTHON();
    process::ProcessSpec spec = scriptSpec("oneshot.py", {"ok"});
    spec.merge_stderr = true;
    process::Process process;
    REQUIRE(process.start(spec).ok());
    CollectSink sink;
    REQUIRE(process.wait(sink).ok());
    CHECK(sink.err.empty());
    CHECK(sink.out.size() == 11);
}

TEST_CASE("process: radek po castech, CRLF, dlouhy radek, posledni radek bez konce") {
    REQUIRE_PYTHON();
    process::Process process;
    REQUIRE(process.start(scriptSpec("oneshot.py", {"chunks"})).ok());
    CollectSink sink;
    REQUIRE(process.wait(sink).ok());
    REQUIRE(sink.out.size() == 5);
    process::JobEvent split = process::parseEventLine(sink.out[1]);          // prisel ve dvou kusech
    CHECK(split.type == process::JobEventType::Progress);
    CHECK(split.message == "split");
    process::JobEvent crlf = process::parseEventLine(sink.out[2]);           // '\r' se orizne
    CHECK(crlf.type == process::JobEventType::Log);
    CHECK(sink.out[2].back() == '}');
    process::JobEvent big = process::parseEventLine(sink.out[3]);            // 200 kB v jednom radku
    CHECK(big.type == process::JobEventType::State);
    CHECK(big.data["blob"].get<std::string>().size() == 200000);
    process::JobEvent last = process::parseEventLine(sink.out[4]);           // bez '\n' na konci
    CHECK(last.type == process::JobEventType::Result);
}

TEST_CASE("process: navratovy kod chyby a pad procesu") {
    REQUIRE_PYTHON();
    process::Process process;
    CollectSink sink;

    REQUIRE(process.start(scriptSpec("oneshot.py", {"exit_code"})).ok());
    Result<process::ProcessExit> code = process.wait(sink);
    REQUIRE(code.ok());
    CHECK(code.value().code == 3);
    CHECK_FALSE(code.value().signaled);

    REQUIRE(process.start(scriptSpec("oneshot.py", {"crash"})).ok());        // objekt jde pouzit znovu
    Result<process::ProcessExit> crash = process.wait(sink);
    REQUIRE(crash.ok());
    CHECK(crash.value().signaled);
#if !defined(_WIN32)
    CHECK(crash.value().code == 128 + SIGKILL);
#endif
    CHECK_FALSE(crash.value().cancelled);
}

TEST_CASE("process: casovy limit ukonci zaseknuty proces") {
    REQUIRE_PYTHON();
    process::ProcessSpec spec = scriptSpec("oneshot.py", {"hang"});
    spec.timeout_s = 1;
    process::Process process;
    const auto begin = std::chrono::steady_clock::now();
    REQUIRE(process.start(spec).ok());
    CollectSink sink;
    Result<process::ProcessExit> exit = process.wait(sink);
    REQUIRE(exit.ok());
    CHECK(exit.value().timed_out);
    CHECK_FALSE(exit.value().cancelled);
    CHECK(elapsedMs(begin) >= 1000);
    CHECK(elapsedMs(begin) < 15000);
    CHECK(sink.out.size() == 2);                                             // hello a jeden progress dorazily
}

TEST_CASE("process: zruseni priznakem ukonci cely strom procesu vcetne vnuka, ktery ignoruje SIGTERM") {
    REQUIRE_PYTHON();
    TempDir dir("process-tree");
    const std::string pid_file = dir.file("grandchild.pid");
    process::Process process;
    REQUIRE(process.start(scriptSpec("oneshot.py", {"tree", pid_file})).ok());

    // Zruseni prijde z jineho vlakna, jakmile vnuk bezi.
    std::atomic<bool> cancel{false};
    std::thread canceller([&] {
        waitUntil([&] { return std::filesystem::exists(pid_file) && std::filesystem::file_size(pid_file) > 0; });
        cancel = true;
    });
    CollectSink sink;
    const auto begin = std::chrono::steady_clock::now();
    Result<process::ProcessExit> exit = process.wait(sink, &cancel);
    canceller.join();
    REQUIRE(exit.ok());
    CHECK(exit.value().cancelled);
    CHECK(elapsedMs(begin) < 20000);
    CHECK_FALSE(process.running());

#if !defined(_WIN32)
    // Vnuk uz neexistuje: signal 0 jen overi, zda proces zije.
    const int grandchild = std::atoi(test_support::readTextFile(pid_file).c_str());
    REQUIRE(grandchild > 0);
    CHECK(waitUntil([&] { return ::kill(grandchild, 0) != 0 && errno == ESRCH; }, 5000));
#endif
}

TEST_CASE("process: terminate() z jineho vlakna a destruktor uklidi bezici proces") {
    REQUIRE_PYTHON();
    {
        process::Process process;
        REQUIRE(process.start(scriptSpec("oneshot.py", {"slow"})).ok());
        CollectSink sink;
        std::thread killer([&] {
            // Az po prvnim radku: skript uz ma nastavenou obsluhu SIGTERM.
            waitUntil([&] { return sink.out_count.load() > 0; });
            process.terminate();
            process.terminate();                                             // opakovane volani nevadi
        });
        Result<process::ProcessExit> exit = process.wait(sink);
        killer.join();
        REQUIRE(exit.ok());
        CHECK(exit.value().cancelled);
#if !defined(_WIN32)
        CHECK(exit.value().code == 130);                                     // skript na SIGTERM konci kodem 130
#endif
        CHECK_FALSE(sink.out.empty());
    }
    int64_t pid = 0;
    {
        process::Process abandoned;
        REQUIRE(abandoned.start(scriptSpec("oneshot.py", {"hang"})).ok());
        pid = abandoned.pid();
    }   // destruktor proces ukonci a pocka na nej
#if !defined(_WIN32)
    CHECK(::kill(static_cast<pid_t>(pid), 0) != 0);
#endif
}

TEST_CASE("process: potomek drzi rouru - konec se pozna podle konce procesu, ne podle EOF") {
    REQUIRE_PYTHON();
    process::Process process;
    const auto begin = std::chrono::steady_clock::now();
    REQUIRE(process.start(scriptSpec("oneshot.py", {"orphan_pipe"})).ok());
    CollectSink sink;
    Result<process::ProcessExit> exit = process.wait(sink);
    REQUIRE(exit.ok());
    CHECK(exit.value().code == 0);
    CHECK(elapsedMs(begin) < 2500);                                          // vnuk drzi rouru 3 s
    CHECK(sink.out.size() == 2);
}

TEST_CASE("process: prostredi, pracovni slozka a strop vlaken pro Python") {
    REQUIRE_PYTHON();
    TempDir dir("process-env");
    process::ProcessSpec spec = scriptSpec("oneshot.py", {"env"});
    spec.working_dir = dir.str();
    spec.thread_limit = 3;
    spec.env.push_back({"ITHACA_TEST_EXTRA", "first"});
    spec.env.push_back({"ITHACA_TEST_EXTRA", "second"});                     // pozdejsi zaznam vyhrava
    process::Process process;
    REQUIRE(process.start(spec).ok());
    CollectSink sink;
    REQUIRE(process.wait(sink).ok());
    REQUIRE(sink.out.size() == 2);
    process::JobEvent result = process::parseEventLine(sink.out[1]);
    REQUIRE(result.type == process::JobEventType::Result);
    const process::Json& env = result.data["env"];
    for (const char* name : {"ITHACA_THREADS", "OMP_NUM_THREADS", "OPENBLAS_NUM_THREADS", "MKL_NUM_THREADS",
                             "VECLIB_MAXIMUM_THREADS", "NUMEXPR_NUM_THREADS"}) {
        CHECK(env[name] == "3");
    }
    CHECK(env["ITHACA_TEST_EXTRA"] == "second");
    CHECK(result.data["cwd"].get<std::string>() ==
          std::filesystem::canonical(dir.path).string());

    // Neexistujici pracovni slozka je chyba spusteni, ne pad.
    spec.working_dir = dir.file("missing-subdir");
    CHECK_FALSE(process.start(spec).ok());

    // Bez thread_limit se promenne nenastavuji.
    process::ProcessSpec plain = scriptSpec("oneshot.py", {"env"});
    plain.env.push_back({"ITHACA_THREADS", ""});
    REQUIRE(process.start(plain).ok());
    sink.out.clear();
    REQUIRE(process.wait(sink).ok());
    CHECK(process::parseEventLine(sink.out[1]).data["env"]["ITHACA_THREADS"] == "");
}

TEST_CASE("process: obousmerny rozhovor pres stdin; zapis mrtvemu procesu je chyba, ne pad aplikace") {
    REQUIRE_PYTHON();
    process::ProcessSpec spec = inlineSpec(
        "import sys\n"
        "for line in sys.stdin:\n"
        "    print(line.strip().upper(), flush=True)\n");
    spec.open_stdin = true;
    process::Process process;
    REQUIRE(process.start(spec).ok());
    CollectSink sink;
    REQUIRE(process.writeLine("hello").ok());
    CHECK(waitUntil([&] { process.pump(&sink, 10); return sink.out.size() == 1; }));
    REQUIRE(process.writeLine("second line").ok());
    CHECK(waitUntil([&] { process.pump(&sink, 10); return sink.out.size() == 2; }));
    CHECK(sink.out[0] == "HELLO");
    CHECK(sink.out[1] == "SECOND LINE");

    // Zavreni stdin = konec vstupu: skript dobehne s kodem 0.
    process.closeStdin();
    Result<process::ProcessExit> exit = process.wait(sink);
    REQUIRE(exit.ok());
    CHECK(exit.value().code == 0);
    CHECK(process.writeLine("late").code == ErrorCode::InvalidArgument);

    // Proces, ktery hned skonci: zapis vrati chybu Io (zadny SIGPIPE).
    process::ProcessSpec quick = inlineSpec("import sys; sys.exit(0)");
    quick.open_stdin = true;
    REQUIRE(process.start(quick).ok());
    CHECK(waitUntil([&] { return !process.pump(&sink, 10); }));
    REQUIRE(process.start(quick).ok());
    Status last = okStatus();
    CHECK(waitUntil([&] {
        last = process.writeLine("anyone there?");
        return !last.ok();
    }));
    CHECK(last.code == ErrorCode::Io);
    REQUIRE(process.wait(sink).ok());
}

TEST_CASE("process: proces, ktery necte stdin - plna roura vrati Timeout, vlakno nezamrzne") {
    REQUIRE_PYTHON();
    process::ProcessSpec spec = inlineSpec("import time; time.sleep(600)");
    spec.open_stdin = true;
    process::Process process;
    REQUIRE(process.start(spec).ok());
    const std::string big(64 * 1024, 'x');
    Status status = okStatus();
    const auto begin = std::chrono::steady_clock::now();
    for (int i = 0; i < 64 && status.ok(); ++i) status = process.writeLine(big);
    CHECK(status.code == ErrorCode::Timeout);
    CHECK(elapsedMs(begin) < 15000);
    process.terminate();
    CollectSink sink;
    REQUIRE(process.wait(sink).ok());
}

TEST_CASE("process: soubezne spousteni z vice vlaken - roury se nepomichaji a kazdy proces skonci") {
    REQUIRE_PYTHON();
    std::atomic<int> finished{0};
    std::atomic<int> wrong{0};
    std::vector<std::thread> threads;
    for (int t = 0; t < 3; ++t) {
        threads.emplace_back([&, t] {
            for (int i = 0; i < 4; ++i) {
                const std::string token = "token-" + std::to_string(t) + "-" + std::to_string(i);
                process::Process process;
                if (!process.start(inlineSpec("print('" + token + "', flush=True)")).ok()) {
                    ++wrong;
                    continue;
                }
                CollectSink sink;
                Result<process::ProcessExit> exit = process.wait(sink);
                if (!exit.ok() || exit.value().code != 0 || sink.out.size() != 1 || sink.out[0] != token) ++wrong;
                ++finished;
            }
        });
    }
    for (std::thread& thread : threads) thread.join();
    CHECK(finished.load() == 12);
    CHECK(wrong.load() == 0);
}

TEST_CASE("process: cesta k Pythonu ve venv, seznam cest a promenne stropu vlaken") {
    TempDir dir("process-venv");
    Result<std::string> missing = process::venvPython(dir.str());
    CHECK(missing.error().code == ErrorCode::NotFound);
    CHECK(missing.error().message.find("python3 -m venv") != std::string::npos);

#if defined(_WIN32)
    const std::filesystem::path python = dir.path / "Scripts" / "python.exe";
    CHECK(process::joinPathList({"a", "", "b"}) == "a;b");
#else
    const std::filesystem::path python = dir.path / "bin" / "python";
    CHECK(process::joinPathList({"a", "", "b"}) == "a:b");
#endif
    std::filesystem::create_directories(python.parent_path());
    std::ofstream(python) << "fake";
    Result<std::string> found = process::venvPython(dir.str());
    REQUIRE(found.ok());
    CHECK(found.value() == python.string());
    CHECK(process::joinPathList({}).empty());

    auto env = process::threadLimitEnv(4);
    REQUIRE(env.size() == 6);
    CHECK(env[0].first == process::kThreadsEnv);
    CHECK(env[0].second == "4");
    CHECK(process::threadLimitEnv(0)[0].second == "1");
}

TEST_CASE("process: surove bajty - binarni vystup beze zmeny, stderr zvlast, surovy vstup") {
    REQUIRE_PYTHON();
    struct Bytes final : process::IByteSink {
        std::string out;
        std::string err;
        void onStdoutBytes(std::span<const uint8_t> data) override { out.append(reinterpret_cast<const char*>(data.data()), data.size()); }
        void onStderrBytes(std::span<const uint8_t> data) override { err.append(reinterpret_cast<const char*>(data.data()), data.size()); }
    };
    // Proces precte 4 bajty ze stdin a vrati je obracene; pak posle bajty vcetne CR LF a nuly.
    process::ProcessSpec spec = inlineSpec(
        "import sys\n"
        "data = sys.stdin.buffer.read(4)\n"
        "sys.stdout.buffer.write(data[::-1] + b'\\r\\n\\x00\\xff\\n\\r')\n"
        "sys.stdout.buffer.flush()\n"
        "sys.stderr.buffer.write(b'e\\r\\n')\n"
        "sys.stderr.buffer.flush()\n"
        "sys.exit(3)\n");
    spec.open_stdin = true;
    process::Process process;
    REQUIRE(process.start(spec).ok());
    const uint8_t input[] = {'a', 0x00, '\n', 'd'};
    REQUIRE(process.write(input).ok());
    process.closeStdin();
    Bytes sink;
    while (process.pumpBytes(&sink, 50)) {}
    CHECK(process.exitInfo().code == 3);
    CHECK(sink.out == std::string("d\n\0a\r\n\0\xff\n\r", 10));
    CHECK(sink.err == "e\r\n");
    // Bez otevreneho stdin je zapis chyba.
    process::Process closed;
    CHECK(closed.write(input).code == ErrorCode::InvalidArgument);
    CHECK_FALSE(closed.pumpBytes(nullptr, 0));
}

namespace {

struct ScopedEnvVar {
    std::string name;
    bool        had_old = false;
    std::string old_value;

    ScopedEnvVar(const char* key, const char* val) : name(key) {
        if (const char* existing = std::getenv(key)) {
            had_old = true;
            old_value = existing;
        }
#if defined(_WIN32)
        _putenv_s(key, val);
#else
        ::setenv(key, val, 1);
#endif
    }
    ~ScopedEnvVar() {
#if defined(_WIN32)
        _putenv_s(name.c_str(), had_old ? old_value.c_str() : "");
#else
        if (had_old) ::setenv(name.c_str(), old_value.c_str(), 1);
        else ::unsetenv(name.c_str());
#endif
    }
};

}  // namespace

TEST_CASE("process: currentExecutablePath a resolveSiblingExecutable - zadny hijack pres PATH ani CWD (M-15)") {
    const Result<std::filesystem::path> self = process::currentExecutablePath();
    REQUIRE_MESSAGE(self.ok(), errorText(self.error()));
    CHECK(self.value().is_absolute());
    CHECK(std::filesystem::exists(self.value()));
    CHECK(std::filesystem::is_regular_file(self.value()));

    // Sousedni binarka (vlastni jmeno programu v teze slozce) se najde kanonicky.
    const std::string own_filename = self.value().filename().string();
    const Result<std::filesystem::path> resolved_self = process::resolveSiblingExecutable(own_filename);
    REQUIRE_MESSAGE(resolved_self.ok(), errorText(resolved_self.error()));
    CHECK(resolved_self.value() == self.value());

#if defined(_WIN32)
    // Na Windows se pripona .exe doplni automaticky, pokud chybi.
    const std::string own_stem = self.value().stem().string();
    const Result<std::filesystem::path> resolved_stem = process::resolveSiblingExecutable(own_stem);
    REQUIRE_MESSAGE(resolved_stem.ok(), errorText(resolved_stem.error()));
    CHECK(resolved_stem.value() == self.value());
#endif

    // Odmitnuti prazdneho jmena, tecek a oddelovacu cest.
    CHECK(process::resolveSiblingExecutable("").error().code == ErrorCode::InvalidArgument);
    CHECK(process::resolveSiblingExecutable(".").error().code == ErrorCode::InvalidArgument);
    CHECK(process::resolveSiblingExecutable("..").error().code == ErrorCode::InvalidArgument);
    CHECK(process::resolveSiblingExecutable("../evil").error().code == ErrorCode::InvalidArgument);
    CHECK(process::resolveSiblingExecutable("sub/evil").error().code == ErrorCode::InvalidArgument);
    CHECK(process::resolveSiblingExecutable("sub\\evil").error().code == ErrorCode::InvalidArgument);
    CHECK(process::resolveSiblingExecutable("C:evil").error().code == ErrorCode::InvalidArgument);

    // Podvrzeny program v PATH i v CWD se pres resolveSiblingExecutable NIKDY nenajde.
    TempDir hijack_dir("process-hijack");
    const std::string fake_name = "ithaca-fake-hijack-helper-m15";
#if defined(_WIN32)
    const std::filesystem::path fake_bin = hijack_dir.path / (fake_name + ".exe");
#else
    const std::filesystem::path fake_bin = hijack_dir.path / fake_name;
#endif
    {
        std::ofstream out(fake_bin, std::ios::binary);
        out << "#!/bin/sh\nexit 0\n";
    }
#if !defined(_WIN32)
    REQUIRE(::chmod(fake_bin.c_str(), 0755) == 0);
#endif
    const char* cur_path = std::getenv("PATH");
    const std::string poisoned_path = process::joinPathList({hijack_dir.str(), cur_path ? cur_path : ""});
    ScopedEnvVar guard_path("PATH", poisoned_path.c_str());

    const std::filesystem::path prev_cwd = std::filesystem::current_path();
    std::filesystem::current_path(hijack_dir.path);
    const Result<std::filesystem::path> hijacked = process::resolveSiblingExecutable(fake_name);
    std::filesystem::current_path(prev_cwd);
    REQUIRE_FALSE(hijacked.ok());
    CHECK(hijacked.error().code == ErrorCode::NotFound);

    // Stejne tak Process::start se search_path = false odmitne hole i relativni jmeno, i kdyz lezi v PATH a CWD.
    process::Process proc;
    process::ProcessSpec bare_spec;
    bare_spec.search_path = false;
    bare_spec.working_dir = hijack_dir.str();
    bare_spec.args = {fake_name};
    CHECK(proc.start(bare_spec).code == ErrorCode::InvalidArgument);

    process::ProcessSpec rel_spec = bare_spec;
    rel_spec.args = {"./" + fake_name};
    CHECK(proc.start(rel_spec).code == ErrorCode::InvalidArgument);
}

TEST_CASE("process: search_path = false, clear_environment = true a izolace otevrenych FD (M-15, L-31)") {
    REQUIRE_PYTHON();
    const std::filesystem::path py_abs = std::filesystem::absolute(std::filesystem::path(ITHACA_TEST_PYTHON));
    REQUIRE(py_abs.is_absolute());

    ScopedEnvVar guard_shot("ITHACA_SCREENSHOT", "/tmp/should-not-leak.png");
    ScopedEnvVar guard_custom("ITHACA_SECRET_PARENT_TOKEN", "top-secret-value");
    ScopedEnvVar guard_ld("LD_LIBRARY_PATH", "/tmp/untrusted-ld");
    ScopedEnvVar guard_dyld("DYLD_LIBRARY_PATH", "/tmp/untrusted-dyld");

#if !defined(_WIN32)
    TempDir fd_dir("process-fd");
    const std::string secret_file = fd_dir.file("parent_only.txt");
    const int leaked_fd = ::open(secret_file.c_str(), O_RDWR | O_CREAT, 0600);   // ZAMERNE bez O_CLOEXEC!
    REQUIRE(leaked_fd > 2);
#else
    const int leaked_fd = 99;
#endif

    process::ProcessSpec spec;
    spec.search_path = false;
    spec.clear_environment = true;
    spec.kill_grace_ms = 300;
    spec.env.push_back({"EXPLICIT_CHILD_KEY", "allowed-42"});
    spec.args = {
        py_abs.string(),
        "-c",
        "import json, os\n"
        "fd_open = False\n"
        "try:\n"
        "    os.fstat(" + std::to_string(leaked_fd) + ")\n"
        "    fd_open = True\n"
        "except OSError:\n"
        "    fd_open = False\n"
        "print(json.dumps({"
        "'shot': os.environ.get('ITHACA_SCREENSHOT'),"
        "'secret': os.environ.get('ITHACA_SECRET_PARENT_TOKEN'),"
        "'ld': os.environ.get('LD_LIBRARY_PATH'),"
        "'dyld': os.environ.get('DYLD_LIBRARY_PATH'),"
        "'explicit': os.environ.get('EXPLICIT_CHILD_KEY'),"
        "'has_path': bool(os.environ.get('PATH')),"
        "'fd_open': fd_open"
        "}), flush=True)\n",
    };

    process::Process proc;
    const Status started = proc.start(spec);
#if !defined(_WIN32)
    ::close(leaked_fd);
#endif
    REQUIRE_MESSAGE(started.ok(), errorText(started));
    CollectSink sink;
    const Result<process::ProcessExit> exit = proc.wait(sink);
    REQUIRE(exit.ok());
    CHECK(exit.value().code == 0);
    REQUIRE(sink.out.size() == 1);

    const process::Json out = process::Json::parse(sink.out[0], nullptr, false);
    REQUIRE_FALSE(out.is_discarded());
    CHECK(out["shot"].is_null());
    CHECK(out["secret"].is_null());
    CHECK(out["ld"].is_null());
    CHECK(out["dyld"].is_null());
    CHECK(out["explicit"] == "allowed-42");
    CHECK(out["has_path"] == true);
    CHECK(out["fd_open"] == false);
}
