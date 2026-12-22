// @component process
// @purpose   PtyProcess na Windows: ConPTY (CreatePseudoConsole), dve anonymni roury, Job Object pro ukonceni stromu.
// @depends   core
// @thread    worker
//
// Na co si implementace dava pozor:
//   1. Konec. Po skonceni programu drzi vystupni rouru otevrenou konzolovy hostitel; konec vystupu
//      prijde az po ClosePseudoConsole. Ta na starsich Windows ceka, az nekdo vystup precte, proto
//      bezi na vlastnim vlakne a pump() mezitim cte.
//   2. Presmerovany vystup rodice. Bez STARTF_USESTDHANDLES s prazdnymi popisovaci by dite mohlo
//      psat do presmerovaneho stdout rodice misto do pseudoterminalu.
#include <ithaca/core/result.h>
#include <ithaca/process/pty_process.h>

#include "process_win_shared.h"

#include <atomic>
#include <mutex>
#include <thread>

namespace ithaca::process {

namespace {

using win::nowMs;

constexpr int   kQuietAfterExitMs = 100;    // tolik ticha po konci programu, nez se terminal zavre
constexpr int   kDrainLimitMs = 3000;       // nejdelsi dotahovani vystupu po zavreni
constexpr DWORD kPipeBytes = 64 * 1024;
constexpr DWORD kChunkBytes = 4096;

COORD consoleSize(PtySize size) {
    const auto clamp = [](uint16_t value) { return static_cast<SHORT>(value < 1 ? 1 : value > 1000 ? 1000 : value); };
    return COORD{clamp(size.columns), clamp(size.rows)};
}

}  // namespace

struct PtyProcess::Impl {
    HPCON       console = nullptr;
    HANDLE      process = nullptr;
    HANDLE      job = nullptr;
    HANDLE      out_read = nullptr;
    HANDLE      in_write = nullptr;
    std::thread closer;                 // ClosePseudoConsole
    bool        started = false;
    bool        running = false;
    bool        exited = false;
    int         code = 0;
    int64_t     last_output_ms = 0;
    int64_t     close_ms = 0;           // kdy se zacal zavirat terminal; 0 = jeste ne
    std::mutex  job_mutex;              // terminate() z jineho vlakna

    bool readAvailable(IByteSink* sink) {
        bool any = false;
        while (out_read != nullptr) {
            DWORD available = 0;
            if (!PeekNamedPipe(out_read, nullptr, 0, nullptr, &available, nullptr)) {
                win::closeHandle(out_read);   // konec vystupu
                break;
            }
            if (available == 0) break;
            uint8_t     buffer[8192];
            DWORD       count = 0;
            const DWORD wanted = (std::min)(available, static_cast<DWORD>(sizeof buffer));
            if (!ReadFile(out_read, buffer, wanted, &count, nullptr) || count == 0) break;
            any = true;
            if (sink != nullptr) sink->onStdoutBytes(std::span<const uint8_t>(buffer, count));
            if (count == sizeof buffer) break;   // at se pri zaplave vystupu dostane ke slovu i vstup
        }
        return any;
    }

    void startClosing() {
        if (close_ms != 0 || console == nullptr) return;
        close_ms = nowMs();
        closer = std::thread([handle = console] { ClosePseudoConsole(handle); });
        console = nullptr;
    }

    void finish() {
        win::closeHandle(out_read);           // odblokuje pripadne cekajici ClosePseudoConsole
        win::closeHandle(in_write);
        if (console != nullptr) startClosing();
        if (closer.joinable()) closer.join();
        win::closeHandle(process);
        {
            std::lock_guard<std::mutex> lock(job_mutex);
            win::closeHandle(job);
        }
        running = false;
    }
};

PtyProcess::PtyProcess() : impl_(std::make_unique<Impl>()) {}

PtyProcess::~PtyProcess() {
    if (!impl_->running) return;
    terminate();
    const int64_t deadline = nowMs() + 2 * kDrainLimitMs;
    while (pump(nullptr, 20) && nowMs() < deadline) {}
    if (impl_->running) impl_->finish();
}

Status PtyProcess::start(const PtySpec& spec) {
    Impl& impl = *impl_;
    if (impl.started) return makeError(ErrorCode::InvalidArgument, "the terminal was already started");
    if (spec.args.empty() || spec.args[0].empty()) return makeError(ErrorCode::InvalidArgument, "process args are empty");

    HANDLE               in_read = nullptr;
    HANDLE               out_write = nullptr;
    std::vector<uint8_t> attribute_memory;
    STARTUPINFOEXW       startup{};
    bool                 attributes_ready = false;
    const auto cleanup = [&] {
        if (attributes_ready) DeleteProcThreadAttributeList(startup.lpAttributeList);
        attributes_ready = false;
        win::closeHandle(in_read);
        win::closeHandle(out_write);
    };
    const auto fail = [&](const std::string& what, ErrorCode code) {
        const Status failed = makeError(code, what + ": " + win::lastErrorText());
        cleanup();
        impl.finish();
        return failed;
    };

    if (!CreatePipe(&in_read, &impl.in_write, nullptr, kPipeBytes) || !CreatePipe(&impl.out_read, &out_write, nullptr, kPipeBytes)) {
        return fail("cannot create pipes", ErrorCode::Io);
    }
    DWORD mode = PIPE_NOWAIT;
    (void)SetNamedPipeHandleState(impl.in_write, &mode, nullptr, nullptr);
    if (FAILED(CreatePseudoConsole(consoleSize(spec.size), in_read, out_write, 0, &impl.console))) {
        impl.console = nullptr;
        return fail("cannot create the pseudo console", ErrorCode::Io);
    }
    // Sve konce uz drzi pseudoterminal.
    win::closeHandle(in_read);
    win::closeHandle(out_write);

    SIZE_T size = 0;
    InitializeProcThreadAttributeList(nullptr, 1, 0, &size);
    attribute_memory.resize(size);
    startup.StartupInfo.cb = sizeof(startup);
    startup.StartupInfo.dwFlags = STARTF_USESTDHANDLES;   // prazdne popisovace, viz bod 2
    startup.lpAttributeList = reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(attribute_memory.data());
    if (!InitializeProcThreadAttributeList(startup.lpAttributeList, 1, 0, &size)) return fail("cannot prepare the process", ErrorCode::Io);
    attributes_ready = true;
    if (!UpdateProcThreadAttribute(startup.lpAttributeList, 0, PROC_THREAD_ATTRIBUTE_PSEUDOCONSOLE, impl.console,
                                   sizeof(impl.console), nullptr, nullptr)) {
        return fail("cannot prepare the process", ErrorCode::Io);
    }

    impl.job = CreateJobObjectW(nullptr, nullptr);
    if (impl.job == nullptr) return fail("cannot create a job object", ErrorCode::Io);
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};
    limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    if (!SetInformationJobObject(impl.job, JobObjectExtendedLimitInformation, &limits, sizeof(limits))) {
        return fail("cannot configure the job object", ErrorCode::Io);
    }

    std::wstring command_line;
    for (const std::string& argument : spec.args) {
        if (!command_line.empty()) command_line.push_back(L' ');
        win::appendQuoted(command_line, win::widen(argument));
    }
    std::wstring        environment = win::buildEnvironmentBlock(spec.env);
    const std::wstring  directory = win::widen(spec.working_dir);
    PROCESS_INFORMATION info{};
    if (!CreateProcessW(nullptr, command_line.data(), nullptr, nullptr, FALSE,
                        EXTENDED_STARTUPINFO_PRESENT | CREATE_UNICODE_ENVIRONMENT | CREATE_SUSPENDED, environment.data(),
                        directory.empty() ? nullptr : directory.c_str(), &startup.StartupInfo, &info)) {
        const DWORD error = GetLastError();
        const bool  missing = error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND || error == ERROR_DIRECTORY;
        return fail("cannot start '" + spec.args[0] + "'", missing ? ErrorCode::NotFound : ErrorCode::Io);
    }
    // Proces mimo Job Object by prezil ukonceni stromu: radsi ho (jeste uspany) ukoncit a vratit chybu.
    if (!AssignProcessToJobObject(impl.job, info.hProcess)) {
        const Status failed = makeError(ErrorCode::Io, "cannot assign '" + spec.args[0] + "' to the job object: " + win::lastErrorText());
        if (TerminateProcess(info.hProcess, 1)) WaitForSingleObject(info.hProcess, win::kTerminateWaitMs);
        CloseHandle(info.hThread);
        CloseHandle(info.hProcess);
        cleanup();
        impl.finish();
        return failed;
    }
    ResumeThread(info.hThread);
    CloseHandle(info.hThread);
    impl.process = info.hProcess;
    impl.started = true;
    impl.running = true;
    impl.last_output_ms = nowMs();
    cleanup();
    return okStatus();
}

bool PtyProcess::pump(IByteSink* sink, int timeout_ms) {
    Impl& impl = *impl_;
    if (!impl.running) return false;
    const int64_t deadline = nowMs() + (timeout_ms < 0 ? 0 : timeout_ms);
    for (;;) {
        const bool any = impl.readAvailable(sink);
        if (any) impl.last_output_ms = nowMs();
        if (!impl.exited && WaitForSingleObject(impl.process, 0) == WAIT_OBJECT_0) {
            DWORD code = 0;
            GetExitCodeProcess(impl.process, &code);
            impl.code = static_cast<int>(code);
            impl.exited = true;
            impl.last_output_ms = nowMs();
        }
        if (any || nowMs() >= deadline) break;
        Sleep(5);
    }
    if (!impl.exited) return true;
    if (nowMs() - impl.last_output_ms >= kQuietAfterExitMs) impl.startClosing();
    if (impl.out_read == nullptr || (impl.close_ms != 0 && nowMs() - impl.close_ms > kDrainLimitMs)) {
        impl.finish();
        return false;
    }
    return true;
}

Result<size_t> PtyProcess::writeSome(std::span<const uint8_t> data) {
    Impl& impl = *impl_;
    if (!impl.running || impl.in_write == nullptr) return makeError(ErrorCode::InvalidArgument, "the terminal is not running");
    size_t written = 0;
    while (written < data.size()) {
        const DWORD chunk = static_cast<DWORD>((std::min<size_t>)(data.size() - written, kChunkBytes));
        DWORD       count = 0;
        if (!WriteFile(impl.in_write, data.data() + written, chunk, &count, nullptr)) {
            return makeError(ErrorCode::Io, "cannot write to the terminal: " + win::lastErrorText());
        }
        if (count == 0) break;   // roura je plna
        written += count;
    }
    return written;
}

Status PtyProcess::resize(PtySize size) {
    Impl& impl = *impl_;
    if (!impl.running || impl.console == nullptr) return makeError(ErrorCode::InvalidArgument, "the terminal is not running");
    if (FAILED(ResizePseudoConsole(impl.console, consoleSize(size)))) return makeError(ErrorCode::Io, "cannot resize the terminal");
    return okStatus();
}

void PtyProcess::terminate() {
    std::lock_guard<std::mutex> lock(impl_->job_mutex);
    if (impl_->job != nullptr) TerminateJobObject(impl_->job, 130);
}

int PtyProcess::exitCode() const { return impl_->code; }

}  // namespace ithaca::process
