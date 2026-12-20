// @component process
// @purpose   Podproces na Windows: CreateProcessW s explicitnim seznamem dedicnych handlu (PROC_THREAD_ATTRIBUTE_HANDLE_LIST), lpApplicationName bez PATH, ciste prostredi, anonymni roury, Job Object.
// @depends   log, util
// @thread    worker
//
// Overeno testy tests/process na Windows 11 (MSVC). Chovani odpovida process_posix.cpp.
//
// Rozdily proti POSIX:
//   - strom procesu drzi Job Object s JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE; ukonceni = TerminateJobObject
//     (Windows nema obdobu SIGTERM pro konzolove procesy bez okna, proto se konci hned natvrdo;
//     kill_grace_ms se nepouziva),
//   - anonymni roury neumeji cekat s limitem: pump() se pta PeekNamedPipe a mezi dotazy spi 5 ms,
//   - zapisovy konec stdin je neblokujici (PIPE_NOWAIT): kdyz proces necte a roura je plna,
//     WriteFile nic nezapise a writeLine po 2 s vrati Timeout - stejne jako na POSIX,
//   - potomek zdedi VYHRADNE konkretni handly stdin/stdout/stderr pres PROC_THREAD_ATTRIBUTE_HANDLE_LIST
//     (nikdy otevrene sokety ani cizi soubory rodice).
#include <ithaca/process/process.h>

#include "process_shared.h"
#include "process_win_shared.h"

#include <ithaca/log/log.h>
#include <ithaca/util/utf8_path.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <filesystem>
#include <mutex>
#include <system_error>
#include <vector>

#include <windows.h>

namespace ithaca::process {

namespace {

using win::appendQuoted;
using win::buildEnvironmentBlock;
using win::closeHandle;
using win::lastErrorText;
using win::nowMs;
using win::widen;

constexpr int kDrainAfterExitMs = 200;
// Nejdelsi cekani writeLine na misto v roure.
constexpr int kWriteTimeoutMs = 2000;
// Velikost roury stdin a nejvetsi kus jednoho zapisu. Kus se do prazdne roury vejde vzdy cely,
// takze zapis postupuje, kdykoli proces cte (neblokujici roura bere jen to, co se vejde).
constexpr DWORD kStdinPipeBytes = 64 * 1024;
constexpr DWORD kStdinChunkBytes = 4096;

// Zamek pres zalozeni dedicnych koncu rour a volani CreateProcessW.
std::mutex g_spawn_mutex;

}  // namespace

struct Process::Impl {
    ProcessSpec        spec;
    HANDLE             process = nullptr;
    HANDLE             job = nullptr;
    HANDLE             out_read = nullptr;
    HANDLE             err_read = nullptr;
    HANDLE             in_write = nullptr;
    std::atomic<int64_t> pid{0};
    detail::LineBuffer out_lines;
    detail::LineBuffer err_lines;
    detail::OutputLog  log;
    std::atomic<bool>  running{false};
    bool               exited = false;
    ProcessExit        exit;
    int64_t            start_ms = 0;
    int64_t            exit_ms = 0;
    std::atomic<bool>  terminate_requested{false};
    std::mutex         job_mutex;            // chrani job pri terminate() z jineho vlakna

    bool               raw = false;          // pumpBytes(): vystup jde jako surove bajty do byte_sink
    IByteSink*         byte_sink = nullptr;  // plati jen behem pumpBytes()

    void emit(std::string_view line, bool is_stderr, ILineSink* sink) {
        if (raw) return;                     // v rezimu bajtu radky nevznikaji
        log.line(line, is_stderr);
        if (!sink) return;
        if (is_stderr) sink->onStderrLine(line);
        else sink->onStdoutLine(line);
    }

    // Precte, co je v roure k dispozici (bez cekani). Vraci true, kdyz neco precetl.
    bool readAvailable(HANDLE& pipe, detail::LineBuffer& lines, bool is_stderr, ILineSink* sink) {
        bool any = false;
        while (pipe != nullptr) {
            DWORD available = 0;
            if (!PeekNamedPipe(pipe, nullptr, 0, nullptr, &available, nullptr)) {
                // Roura je zavrena z druhe strany (ERROR_BROKEN_PIPE) = konec vystupu.
                lines.finish([&](std::string_view line) { emit(line, is_stderr, sink); });
                closeHandle(pipe);
                break;
            }
            if (available == 0) break;
            char buffer[8192];
            DWORD count = 0;
            const DWORD wanted = (std::min)(available, static_cast<DWORD>(sizeof buffer));
            if (!ReadFile(pipe, buffer, wanted, &count, nullptr) || count == 0) break;
            any = true;
            if (raw) {
                if (byte_sink != nullptr) {
                    const std::span<const uint8_t> bytes(reinterpret_cast<const uint8_t*>(buffer), count);
                    if (is_stderr) byte_sink->onStderrBytes(bytes);
                    else byte_sink->onStdoutBytes(bytes);
                }
                continue;
            }
            lines.append(buffer, count, [&](std::string_view line) { emit(line, is_stderr, sink); });
        }
        return any;
    }

    void finish(ILineSink* sink) {
        out_lines.finish([&](std::string_view line) { emit(line, false, sink); });
        err_lines.finish([&](std::string_view line) { emit(line, true, sink); });
        closeHandle(out_read);
        closeHandle(err_read);
        closeHandle(in_write);
        closeHandle(process);
        {
            std::lock_guard<std::mutex> lock(job_mutex);
            closeHandle(job);                               // KILL_ON_JOB_CLOSE ukonci zbyle potomky
        }
        log.close();
        pid.store(0);
        running.store(false, std::memory_order_release);
    }
};

Process::Process() : impl_(std::make_unique<Impl>()) {}

Process::~Process() {
    if (!impl_->running.load()) return;
    terminate();
    const int64_t deadline = nowMs() + 5000;
    while (pump(nullptr, 20)) {
        if (nowMs() > deadline) {
            LOG_ERROR("process", "process %lld did not end after termination", static_cast<long long>(pid()));
            break;
        }
    }
}

Status Process::start(const ProcessSpec& spec) {
    if (spec.args.empty() || spec.args[0].empty()) return makeError(ErrorCode::InvalidArgument, "process args are empty");
    if (impl_->running.load()) return makeError(ErrorCode::InvalidArgument, "process is already running");

    const std::filesystem::path exe_path = util::u8path(spec.args[0]);
    if (!spec.search_path && !exe_path.is_absolute()) {
        return makeError(ErrorCode::InvalidArgument,
                         "process executable must be an absolute path when search_path is false: '" + spec.args[0] + "'");
    }
    std::error_code fs_ec;
    const bool pin_application_name = !spec.search_path || (exe_path.is_absolute() && std::filesystem::is_regular_file(exe_path, fs_ec));

    impl_ = std::make_unique<Impl>();
    Impl& impl = *impl_;
    impl.spec = spec;
    if (spec.thread_limit > 0) {
        for (auto& pair : threadLimitEnv(spec.thread_limit)) impl.spec.env.push_back(std::move(pair));
    }
    if (!spec.log_file.empty() && !impl.log.open(spec.log_file)) {
        return makeError(ErrorCode::Io, "cannot open process log file '" + spec.log_file + "'");
    }

    const std::wstring app_name = pin_application_name ? widen(spec.args[0]) : std::wstring();
    std::wstring command_line;
    for (const std::string& arg : spec.args) {
        if (!command_line.empty()) command_line.push_back(L' ');
        appendQuoted(command_line, widen(arg));
    }
    std::wstring environment = buildEnvironmentBlock(impl.spec.env, impl.spec.clear_environment);
    const std::wstring working_dir = widen(spec.working_dir);

    PROCESS_INFORMATION info{};
    BOOL created = FALSE;
    std::string create_error;
    DWORD create_code = 0;
    {
        std::lock_guard<std::mutex> spawn_lock(g_spawn_mutex);

        // Roury: konec pro dite je dedicny, konec pro rodice ne.
        SECURITY_ATTRIBUTES inheritable{sizeof(SECURITY_ATTRIBUTES), nullptr, TRUE};
        HANDLE out_write = nullptr, err_write = nullptr, in_read = nullptr;
        bool ok = CreatePipe(&impl.out_read, &out_write, &inheritable, 0) != 0;
        if (ok) SetHandleInformation(impl.out_read, HANDLE_FLAG_INHERIT, 0);
        if (ok && !spec.merge_stderr) {
            ok = CreatePipe(&impl.err_read, &err_write, &inheritable, 0) != 0;
            if (ok) SetHandleInformation(impl.err_read, HANDLE_FLAG_INHERIT, 0);
        }
        if (ok && spec.open_stdin) {
            ok = CreatePipe(&in_read, &impl.in_write, &inheritable, kStdinPipeBytes) != 0;
            if (ok) SetHandleInformation(impl.in_write, HANDLE_FLAG_INHERIT, 0);
            if (ok) {
                // Neblokujici zapis (plati jen pro nas konec roury; dite cte dal blokujice).
                DWORD mode = PIPE_READMODE_BYTE | PIPE_NOWAIT;
                ok = SetNamedPipeHandleState(impl.in_write, &mode, nullptr, nullptr) != 0;
            }
        } else if (ok) {
            in_read = CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, &inheritable, OPEN_EXISTING, 0, nullptr);
            ok = (in_read != INVALID_HANDLE_VALUE);
            if (!ok) in_read = nullptr;
        }
        if (ok) {
            impl.job = CreateJobObjectW(nullptr, nullptr);
            ok = impl.job != nullptr;
        }
        if (ok) {
            JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};
            limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
            ok = SetInformationJobObject(impl.job, JobObjectExtendedLimitInformation, &limits, sizeof limits) != 0;
        }
        if (!ok) {
            const std::string reason = lastErrorText();
            closeHandle(out_write); closeHandle(err_write); closeHandle(in_read);
            impl.finish(nullptr);
            return makeError(ErrorCode::Io, "cannot prepare pipes or job object: " + reason);
        }

        // L-31: Sestavime deduplikovany seznam platnych dedicnych handlu pro dite (stdin, stdout,
        // stderr). Dite zdedi VYHRADNE tyto handly a zadne otevrene sokety ani soubory rodice.
        const HANDLE err_target = spec.merge_stderr ? out_write : err_write;
        std::vector<HANDLE> inherit_handles;
        auto add_inheritable = [&](HANDLE h) {
            if (h == nullptr || h == INVALID_HANDLE_VALUE) return;
            DWORD h_flags = 0;
            if (!GetHandleInformation(h, &h_flags) || (h_flags & HANDLE_FLAG_INHERIT) == 0) return;
            if (std::find(inherit_handles.begin(), inherit_handles.end(), h) == inherit_handles.end()) {
                inherit_handles.push_back(h);
            }
        };
        add_inheritable(in_read);
        add_inheritable(out_write);
        add_inheritable(err_target);

        STARTUPINFOEXW startup_ex{};
        startup_ex.StartupInfo.dwFlags = STARTF_USESTDHANDLES;
        startup_ex.StartupInfo.hStdInput = in_read;
        startup_ex.StartupInfo.hStdOutput = out_write;
        startup_ex.StartupInfo.hStdError = err_target;

        std::vector<uint8_t> attr_memory;
        bool attr_initialized = false;
        BOOL inherit_flag = FALSE;
        // CREATE_SUSPENDED: proces se zaradi do Job Objectu drive, nez stihne spustit potomky.
        DWORD flags = CREATE_UNICODE_ENVIRONMENT | CREATE_NO_WINDOW | CREATE_SUSPENDED;

        if (!inherit_handles.empty()) {
            SIZE_T attr_size = 0;
            InitializeProcThreadAttributeList(nullptr, 1, 0, &attr_size);
            attr_memory.resize(attr_size);
            startup_ex.lpAttributeList = reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(attr_memory.data());
            if (!InitializeProcThreadAttributeList(startup_ex.lpAttributeList, 1, 0, &attr_size)) {
                const std::string reason = lastErrorText();
                closeHandle(out_write); closeHandle(err_write); closeHandle(in_read);
                impl.finish(nullptr);
                return makeError(ErrorCode::Io, "InitializeProcThreadAttributeList failed: " + reason);
            }
            attr_initialized = true;
            if (!UpdateProcThreadAttribute(startup_ex.lpAttributeList, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST,
                                           inherit_handles.data(), inherit_handles.size() * sizeof(HANDLE),
                                           nullptr, nullptr)) {
                const std::string reason = lastErrorText();
                DeleteProcThreadAttributeList(startup_ex.lpAttributeList);
                closeHandle(out_write); closeHandle(err_write); closeHandle(in_read);
                impl.finish(nullptr);
                return makeError(ErrorCode::Io, "UpdateProcThreadAttribute(HANDLE_LIST) failed: " + reason);
            }
            startup_ex.StartupInfo.cb = sizeof(STARTUPINFOEXW);
            flags |= EXTENDED_STARTUPINFO_PRESENT;
            inherit_flag = TRUE;
        } else {
            startup_ex.StartupInfo.cb = sizeof(STARTUPINFOW);
            inherit_flag = FALSE;
        }

        created = CreateProcessW(pin_application_name ? app_name.c_str() : nullptr,
                                 command_line.data(), nullptr, nullptr, inherit_flag, flags,
                                 environment.data(), working_dir.empty() ? nullptr : working_dir.c_str(),
                                 &startup_ex.StartupInfo, &info);
        if (!created) {
            create_code = GetLastError();
            create_error = lastErrorText();
        }
        if (attr_initialized) {
            DeleteProcThreadAttributeList(startup_ex.lpAttributeList);
        }
        closeHandle(out_write);
        closeHandle(err_write);
        closeHandle(in_read);
    }

    if (!created) {
        impl.finish(nullptr);
        const bool missing = create_code == ERROR_FILE_NOT_FOUND || create_code == ERROR_PATH_NOT_FOUND ||
                             create_code == ERROR_DIRECTORY;
        return makeError(missing ? ErrorCode::NotFound : ErrorCode::Io, "cannot start '" + spec.args[0] + "': " + create_error);
    }
    AssignProcessToJobObject(impl.job, info.hProcess);
    ResumeThread(info.hThread);
    CloseHandle(info.hThread);

    impl.process = info.hProcess;
    impl.pid.store(static_cast<int64_t>(info.dwProcessId));
    impl.start_ms = nowMs();
    impl.running.store(true, std::memory_order_release);
    started_once_ = true;
    return okStatus();
}

bool Process::pump(ILineSink* sink, int timeout_ms) {
    Impl& impl = *impl_;
    if (!impl.running.load()) return false;

    // Anonymni roury neumeji cekat s limitem: ptame se po 5 ms, dokud neco neprijde nebo nevyprsi cas.
    const int64_t deadline = nowMs() + (timeout_ms < 0 ? 0 : timeout_ms);
    for (;;) {
        bool any = impl.readAvailable(impl.out_read, impl.out_lines, false, sink);
        any = impl.readAvailable(impl.err_read, impl.err_lines, true, sink) || any;

        if (!impl.exited && WaitForSingleObject(impl.process, 0) == WAIT_OBJECT_0) {
            DWORD code = 0;
            GetExitCodeProcess(impl.process, &code);
            impl.exited = true;
            impl.exit_ms = nowMs();
            impl.exit.code = static_cast<int>(code);
            impl.exit.signaled = code >= 0xC0000000u;      // kody vyjimek (pad procesu)
            impl.exit.cancelled = impl.terminate_requested.load() && !impl.exit.timed_out;
        }
        if (any || impl.exited || nowMs() >= deadline) break;
        Sleep(5);
    }

    const int64_t now = nowMs();
    if (!impl.exited && impl.spec.timeout_s > 0 && !impl.terminate_requested.load() &&
        now - impl.start_ms > static_cast<int64_t>(impl.spec.timeout_s) * 1000) {
        impl.exit.timed_out = true;
        terminate();
    }
    if (impl.exited) {
        const bool pipes_closed = impl.out_read == nullptr && impl.err_read == nullptr;
        if (pipes_closed || now - impl.exit_ms > kDrainAfterExitMs) {
            impl.finish(sink);
            return false;
        }
    }
    return true;
}

bool Process::pumpBytes(IByteSink* sink, int timeout_ms) {
    Impl& impl = *impl_;
    impl.raw = true;
    impl.byte_sink = sink;
    const bool more = pump(nullptr, timeout_ms);
    impl_->byte_sink = nullptr;
    return more;
}

Status Process::writeLine(std::string_view line) {
    std::string data(line);
    data.push_back('\n');
    return write(std::span<const uint8_t>(reinterpret_cast<const uint8_t*>(data.data()), data.size()));
}

Status Process::write(std::span<const uint8_t> data) {
    Impl& impl = *impl_;
    if (impl.in_write == nullptr) return makeError(ErrorCode::InvalidArgument, "process stdin is not open");
    size_t written = 0;
    const int64_t deadline = nowMs() + kWriteTimeoutMs;
    while (written < data.size()) {
        const DWORD chunk = static_cast<DWORD>(std::min<size_t>(data.size() - written, kStdinChunkBytes));
        DWORD count = 0;
        if (!WriteFile(impl.in_write, data.data() + written, chunk, &count, nullptr)) {
            // Proces vstup zavrel nebo skoncil.
            return makeError(ErrorCode::Io, "cannot write to process input: " + lastErrorText());
        }
        if (count > 0) {
            written += count;
            continue;
        }
        // Roura je plna: proces necte. Pockame na misto, ale ne dele nez limit.
        if (nowMs() >= deadline) return makeError(ErrorCode::Timeout, "process does not read its input");
        Sleep(5);
    }
    return okStatus();
}

void Process::closeStdin() { closeHandle(impl_->in_write); }

void Process::terminate() {
    Impl& impl = *impl_;
    if (!impl.running.load()) return;
    bool expected = false;
    if (impl.terminate_requested.compare_exchange_strong(expected, true)) {
        std::lock_guard<std::mutex> lock(impl.job_mutex);
        if (impl.job != nullptr) TerminateJobObject(impl.job, 130);   // 130 = kod "zruseno" protokolu
    }
}

bool Process::running() const { return impl_->running.load(std::memory_order_acquire); }

ProcessExit Process::exitInfo() const { return impl_->exit; }

int64_t Process::pid() const { return impl_->pid.load(std::memory_order_acquire); }

}  // namespace ithaca::process
