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
#  include "../../src/process/process_shared.h"
#  include <cerrno>
#  include <signal.h>
#  include <sys/stat.h>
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

TEST_CASE("process: writeSome neceka - plna roura = 0 bajtu hned; po precteni zase zapisuje; mrtvy proces = Io") {
    REQUIRE_PYTHON();
    // Proces nejdriv necte (plna roura), po signalu na stdout precte vse a vypise pocet bajtu.
    process::ProcessSpec spec = inlineSpec(
        "import sys, time\n"
        "time.sleep(1.0)\n"
        "data = sys.stdin.buffer.read()\n"
        "print(len(data), flush=True)\n");
    spec.open_stdin = true;
    process::Process process;
    REQUIRE(process.start(spec).ok());
    const std::vector<uint8_t> big(4 * 1024 * 1024, 'x');
    size_t taken = 0;
    bool   saw_full = false;
    const auto begin = std::chrono::steady_clock::now();
    while (taken < big.size() && !saw_full) {
        Result<size_t> written = process.writeSome(std::span<const uint8_t>(big).subspan(taken));
        REQUIRE(written.ok());
        if (written.value() == 0) saw_full = true;
        taken += written.value();
    }
    CHECK(saw_full);   // roura je mensi nez 4 MiB
    CHECK(std::chrono::steady_clock::now() - begin < std::chrono::milliseconds(500));   // nikdy neceka
    CollectSink sink;
    CHECK(waitUntil([&] {
        process.pump(&sink, 10);
        Result<size_t> written = process.writeSome(std::span<const uint8_t>(big).subspan(taken));
        if (written.ok()) taken += written.value();
        return taken == big.size();
    }));
    process.closeStdin();
    REQUIRE(process.wait(sink).ok());
    REQUIRE(sink.out.size() == 1);
    CHECK(sink.out[0] == std::to_string(big.size()));
    CHECK(process.writeSome(std::span<const uint8_t>(big)).error().code == ErrorCode::InvalidArgument);   // stdin zavren

    process::ProcessSpec quick = inlineSpec("import sys; sys.exit(0)");
    quick.open_stdin = true;
    REQUIRE(process.start(quick).ok());
    Result<size_t> last = size_t{0};
    CHECK(waitUntil([&] {   // bez pump: dotazeni konce by stdin zavrelo (pak InvalidArgument)
        last = process.writeSome(std::span<const uint8_t>(big).subspan(0, 16));
        return !last.ok();
    }));
    CHECK(last.error().code == ErrorCode::Io);
    REQUIRE(process.wait(sink).ok());
}

#if !defined(_WIN32)
TEST_CASE("process: POSIX zaloha fork+chdir+execve (Android API < 34)") {
    struct ScopedForceForkChdir {
        ScopedForceForkChdir() { process::detail::setForceForkChdirForTests(true); }
        ~ScopedForceForkChdir() { process::detail::setForceForkChdirForTests(false); }
    };

    SUBCASE("resolveExecCandidates: cesta s lomitkem, PATH v env, prazdna polozka i vychozi PATH") {
        CHECK(process::detail::resolveExecCandidates("/usr/bin/env", {}) == std::vector<std::string>{"/usr/bin/env"});
        CHECK(process::detail::resolveExecCandidates("./tool", {"PATH=/bin"}) == std::vector<std::string>{"./tool"});
        CHECK(process::detail::resolveExecCandidates("prog", {"FOO=1", "PATH=/bin:/usr/bin/::/opt"}) ==
              std::vector<std::string>{"/bin/prog", "/usr/bin/prog", "./prog", "/opt/prog"});
    }

    SUBCASE("pracovni slozka, PATH, stdin, merge_stderr a presny prenos errno pres CLOEXEC rouru") {
        REQUIRE_PYTHON();
        const ScopedForceForkChdir force;
        TempDir                    dir("process-fork-chdir");

        // 1. Spusteni skriptu v cilove pracovni slozce + env override.
        process::ProcessSpec spec = scriptSpec("oneshot.py", {"env"});
        spec.working_dir = dir.str();
        spec.env.push_back({"ITHACA_TEST_EXTRA", "fork-ok"});
        process::Process proc;
        REQUIRE(proc.start(spec).ok());
        CollectSink sink;
        Result<process::ProcessExit> exit = proc.wait(sink);
        REQUIRE(exit.ok());
        CHECK(exit.value().code == 0);
        REQUIRE(sink.out.size() == 2);
        const process::JobEvent result = process::parseEventLine(sink.out[1]);
        REQUIRE(result.type == process::JobEventType::Result);
        CHECK(result.data["cwd"].get<std::string>() == std::filesystem::canonical(dir.path).string());
        CHECK(result.data["env"]["ITHACA_TEST_EXTRA"] == "fork-ok");

        // 2. Vyhledani binarky podle jmena v PATH (pwd v cilove slozce) a slouceni stderr.
        process::ProcessSpec sh_spec;
        sh_spec.args = {"sh", "-c", "pwd; echo err-line >&2"};
        sh_spec.working_dir = dir.str();
        sh_spec.merge_stderr = true;
        sink.out.clear();
        sink.err.clear();
        REQUIRE(proc.start(sh_spec).ok());
        exit = proc.wait(sink);
        REQUIRE(exit.ok());
        CHECK(exit.value().code == 0);
        REQUIRE(sink.out.size() == 2);
        CHECK(std::filesystem::canonical(sink.out[0]) == std::filesystem::canonical(dir.path));
        CHECK(sink.out[1] == "err-line");
        CHECK(sink.err.empty());

        // 3. Stdin/stdout komunikace v zalozni ceste.
        process::ProcessSpec io_spec = inlineSpec(
            "import os, sys\n"
            "line = sys.stdin.readline().strip()\n"
            "print(line + ':' + os.getcwd(), flush=True)\n");
        io_spec.working_dir = dir.str();
        io_spec.open_stdin = true;
        sink.out.clear();
        REQUIRE(proc.start(io_spec).ok());
        REQUIRE(proc.writeLine("ping").ok());
        proc.closeStdin();
        exit = proc.wait(sink);
        REQUIRE(exit.ok());
        CHECK(exit.value().code == 0);
        REQUIRE(sink.out.size() == 1);
        CHECK(sink.out[0] == "ping:" + std::filesystem::canonical(dir.path).string());

        // 4. Neexistujici pracovni slozka -> presne ErrorCode::NotFound (ENOENT ze stavove roury).
        process::ProcessSpec missing_dir = spec;
        missing_dir.working_dir = dir.file("does-not-exist");
        const Status missing_dir_status = proc.start(missing_dir);
        CHECK(missing_dir_status.code == ErrorCode::NotFound);

        // 5. Neexistujici program -> ErrorCode::NotFound.
        process::ProcessSpec missing_bin;
        missing_bin.args = {"ithaca-nonexistent-binary-xyz-9999"};
        missing_bin.working_dir = dir.str();
        CHECK(proc.start(missing_bin).code == ErrorCode::NotFound);

        // 6. Nespustitelny soubor v ceste -> ErrorCode::Io (EACCES zachovan pred ENOENT).
        const std::string non_exec = dir.file("not-exec.sh");
        {
            std::ofstream file(non_exec);
            file << "#!/bin/sh\necho nope\n";
        }
        REQUIRE(::chmod(non_exec.c_str(), 0600) == 0);
        process::ProcessSpec no_exec_spec;
        no_exec_spec.args = {non_exec};
        no_exec_spec.working_dir = dir.str();
        CHECK(proc.start(no_exec_spec).code == ErrorCode::Io);

        // 7. Skupina procesu (setpgid): terminate() ukonci bezici proces.
        process::ProcessSpec sleeper = inlineSpec("import time; print('ready', flush=True); time.sleep(30)");
        sleeper.working_dir = dir.str();
        sleeper.kill_grace_ms = 200;
        sink.out.clear();
        REQUIRE(proc.start(sleeper).ok());
        CHECK(waitUntil([&] { proc.pump(&sink, 10); return !sink.out.empty(); }));
        proc.terminate();
        exit = proc.wait(sink);
        REQUIRE(exit.ok());
        CHECK(exit.value().cancelled);
    }
}
#endif
