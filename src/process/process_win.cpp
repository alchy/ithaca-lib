// @component process
// @purpose   Podproces na Windows: CreateProcessW, anonymni roury, Job Object pro ukonceni celeho stromu.
// @depends   log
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
//     WriteFile nic nezapise a writeLine po 2 s vrati Timeout - stejne jako na POSIX.
#include <ithaca/process/process.h>

#include "process_shared.h"

#include <ithaca/log/log.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <mutex>

#include <windows.h>

namespace ithaca::process {

namespace {

using Clock = std::chrono::steady_clock;

constexpr int kDrainAfterExitMs = 200;
// Nejdelsi cekani writeLine na misto v roure.
constexpr int kWriteTimeoutMs = 2000;
// Velikost roury stdin a nejvetsi kus jednoho zapisu. Kus se do prazdne roury vejde vzdy cely,
// takze zapis postupuje, kdykoli proces cte (neblokujici roura bere jen to, co se vejde).
constexpr DWORD kStdinPipeBytes = 64 * 1024;
constexpr DWORD kStdinChunkBytes = 4096;

int64_t nowMs() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now().time_since_epoch()).count();
}

std::wstring widen(const std::string& utf8) {
    if (utf8.empty()) return std::wstring();
    const int length = MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), nullptr, 0);
    std::wstring wide(static_cast<size_t>(length), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), wide.data(), length);
    return wide;
}

std::string narrow(const std::wstring& wide) {
    if (wide.empty()) return std::string();
    const int length = WideCharToMultiByte(CP_UTF8, 0, wide.data(), static_cast<int>(wide.size()), nullptr, 0, nullptr, nullptr);
    std::string utf8(static_cast<size_t>(length), '\0');
    WideCharToMultiByte(CP_UTF8, 0, wide.data(), static_cast<int>(wide.size()), utf8.data(), length, nullptr, nullptr);
    return utf8;
}

// Uvozeni jednoho argumentu podle pravidel CommandLineToArgvW (zpetna lomitka pred uvozovkou se zdvoji).
void appendQuoted(std::wstring& command_line, const std::wstring& argument) {
    if (!argument.empty() && argument.find_first_of(L" \t\n\v\"") == std::wstring::npos) {
        command_line += argument;
        return;
    }
    command_line.push_back(L'"');
    size_t backslashes = 0;
    for (wchar_t c : argument) {
        if (c == L'\\') {
            ++backslashes;
        } else if (c == L'"') {
            command_line.append(backslashes * 2 + 1, L'\\');
            command_line.push_back(L'"');
            backslashes = 0;
        } else {
            command_line.append(backslashes, L'\\');
            command_line.push_back(c);
            backslashes = 0;
        }
    }
    command_line.append(backslashes * 2, L'\\');
    command_line.push_back(L'"');
}

// Blok prostredi (UTF-16, polozky oddelene nulou, na konci dve nuly): prostredi rodice + zmeny.
std::wstring buildEnvironmentBlock(const std::vector<std::pair<std::string, std::string>>& overrides) {
    std::vector<std::pair<std::wstring, std::wstring>> entries;
    if (wchar_t* block = GetEnvironmentStringsW()) {
        for (const wchar_t* entry = block; *entry != L'\0'; entry += wcslen(entry) + 1) {
            const std::wstring text(entry);
            const size_t equals = text.find(L'=', 1);      // jmena typu "=C:" zacinaji rovnitkem
            if (equals == std::wstring::npos) continue;
            entries.emplace_back(text.substr(0, equals), text.substr(equals + 1));
        }
        FreeEnvironmentStringsW(block);
    }
    for (const auto& [name, value] : overrides) {
        const std::wstring wide_name = widen(name);
        bool replaced = false;
        for (auto& entry : entries) {
            if (_wcsicmp(entry.first.c_str(), wide_name.c_str()) == 0) {   // jmena promennych nerozlisuji velikost
                entry.second = widen(value);
                replaced = true;
            }
        }
        if (!replaced) entries.emplace_back(wide_name, widen(value));
    }
    std::wstring block;
    for (const auto& entry : entries) {
        block += entry.first;
        block.push_back(L'=');
        block += entry.second;
        block.push_back(L'\0');
    }
    block.push_back(L'\0');
    return block;
}

void closeHandle(HANDLE& handle) {
    if (handle != nullptr && handle != INVALID_HANDLE_VALUE) CloseHandle(handle);
    handle = nullptr;
}

std::string lastErrorText() {
    const DWORD code = GetLastError();
    wchar_t buffer[512] = {};
    FormatMessageW(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, nullptr, code, 0, buffer, 511, nullptr);
    std::string text = narrow(buffer);
    while (!text.empty() && (text.back() == '\n' || text.back() == '\r')) text.pop_back();
    return text + " (" + std::to_string(code) + ")";
}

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

    impl_ = std::make_unique<Impl>();
    Impl& impl = *impl_;
    impl.spec = spec;
    if (spec.thread_limit > 0) {
        for (auto& pair : threadLimitEnv(spec.thread_limit)) impl.spec.env.push_back(std::move(pair));
    }
    if (!spec.log_file.empty() && !impl.log.open(spec.log_file)) {
        return makeError(ErrorCode::Io, "cannot open process log file '" + spec.log_file + "'");
    }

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

    std::wstring command_line;
    for (const std::string& arg : spec.args) {
        if (!command_line.empty()) command_line.push_back(L' ');
        appendQuoted(command_line, widen(arg));
    }
    std::wstring environment = buildEnvironmentBlock(impl.spec.env);
    const std::wstring working_dir = widen(spec.working_dir);

    STARTUPINFOW startup{};
    startup.cb = sizeof startup;
    startup.dwFlags = STARTF_USESTDHANDLES;
    startup.hStdInput = in_read;
    startup.hStdOutput = out_write;
    startup.hStdError = spec.merge_stderr ? out_write : err_write;
    PROCESS_INFORMATION info{};
    // CREATE_SUSPENDED: proces se zaradi do Job Objectu drive, nez stihne spustit potomky.
    const DWORD flags = CREATE_UNICODE_ENVIRONMENT | CREATE_NO_WINDOW | CREATE_SUSPENDED;
    const BOOL created = CreateProcessW(nullptr, command_line.data(), nullptr, nullptr, TRUE, flags, environment.data(),
                                        working_dir.empty() ? nullptr : working_dir.c_str(), &startup, &info);
    const std::string create_error = created ? std::string() : lastErrorText();
    const DWORD create_code = created ? 0 : GetLastError();
    closeHandle(out_write); closeHandle(err_write); closeHandle(in_read);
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
