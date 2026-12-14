// @component process
// @purpose   PtyProcess na POSIX (macOS, Linux): posix_openpt, fork, nova relace s ridicim terminalem, poll, TIOCSWINSZ.
// @depends   core
// @thread    worker
//
// posix_spawn nestaci: program musi dostat vlastni relaci a pseudoterminal jako ridici terminal
// (rizeni uloh v shellu, Ctrl+C). Mezi fork a execve se proto volaji jen funkce bezpecne po fork
// v programu s vice vlakny; vse ostatni (argumenty, prostredi, cesta k programu) je pripravene predem.
#include <ithaca/core/result.h>
#include <ithaca/process/pty_process.h>

#include <algorithm>
#include <atomic>
#include <cerrno>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <mutex>

#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <sys/ioctl.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <termios.h>
#include <unistd.h>

extern char** environ;

namespace ithaca::process {

namespace {

using Clock = std::chrono::steady_clock;

constexpr int  kDrainAfterExitMs = 200;
constexpr int  kKillGraceMs = 2000;       // mezi SIGHUP a SIGKILL
constexpr long kMaxClosedFd = 4096;

int64_t nowMs() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now().time_since_epoch()).count();
}

winsize windowSize(PtySize size) {
    const auto clamp = [](uint16_t value) { return static_cast<unsigned short>(value < 1 ? 1 : value > 1000 ? 1000 : value); };
    winsize out{};
    out.ws_col = clamp(size.columns);
    out.ws_row = clamp(size.rows);
    return out;
}

// Cesta k programu: s lomitkem tak, jak je, jinak hledani v PATH. Prazdne = nenalezen.
std::string resolve(const std::string& program) {
    if (program.find('/') != std::string::npos) return ::access(program.c_str(), X_OK) == 0 ? program : std::string();
    const char*       path = std::getenv("PATH");
    const std::string list = path != nullptr ? path : "/usr/bin:/bin";
    for (size_t at = 0; at <= list.size();) {
        size_t end = list.find(':', at);
        if (end == std::string::npos) end = list.size();
        const std::string candidate = (end == at ? std::string(".") : list.substr(at, end - at)) + "/" + program;
        if (::access(candidate.c_str(), X_OK) == 0) return candidate;
        at = end + 1;
    }
    return {};
}

std::vector<std::string> environmentWith(const std::vector<std::pair<std::string, std::string>>& overrides) {
    std::vector<std::string> result;
    for (char** entry = environ; entry != nullptr && *entry != nullptr; ++entry) {
        const std::string text(*entry);
        const std::string name = text.substr(0, text.find('='));
        const bool overridden = std::any_of(overrides.begin(), overrides.end(), [&](const auto& pair) { return pair.first == name; });
        if (!overridden) result.push_back(text);
    }
    for (const auto& [name, value] : overrides) result.push_back(name + "=" + value);
    return result;
}

}  // namespace

struct PtyProcess::Impl {
    int                  master = -1;
    bool                 started = false;
    bool                 running = false;
    bool                 exited = false;
    int                  code = 0;
    int64_t              exit_ms = 0;
    std::atomic<int64_t> terminate_ms{0};
    bool                 kill_sent = false;
    std::mutex           signal_mutex;              // chrani pid pri terminate() z jineho vlakna
    pid_t                pid = 0;                   // 0 = proces uz neexistuje

    void signal(int number) {
        std::lock_guard<std::mutex> lock(signal_mutex);
        if (pid > 0) ::kill(-pid, number);
    }

    // false = na terminalu uz nic nebude.
    bool readAvailable(IByteSink* sink) {
        uint8_t buffer[8192];
        for (;;) {
            const ssize_t count = ::read(master, buffer, sizeof buffer);
            if (count > 0) {
                if (sink != nullptr) sink->onStdoutBytes(std::span<const uint8_t>(buffer, static_cast<size_t>(count)));
                return true;   // po jednom kuse, at se dostane ke slovu i vstup
            }
            if (count < 0 && errno == EINTR) continue;
            return count < 0 && (errno == EAGAIN || errno == EWOULDBLOCK);   // EOF / EIO = druha strana zavrena
        }
    }

    void reap() {
        if (exited) return;
        std::lock_guard<std::mutex> lock(signal_mutex);
        if (pid <= 0) return;
        int         status = 0;
        const pid_t result = ::waitpid(pid, &status, WNOHANG);
        if (result == 0 || (result < 0 && errno == EINTR)) return;
        exited = true;
        exit_ms = nowMs();
        if (result == pid && WIFEXITED(status)) code = WEXITSTATUS(status);
        else if (result == pid && WIFSIGNALED(status)) code = 128 + WTERMSIG(status);
        else code = -1;
        pid = 0;
    }

    void finish() {
        if (master >= 0) ::close(master);
        master = -1;
        running = false;
    }
};

PtyProcess::PtyProcess() : impl_(std::make_unique<Impl>()) {}

PtyProcess::~PtyProcess() {
    if (!impl_->running) return;
    terminate();
    const int64_t deadline = nowMs() + kKillGraceMs + 3000;
    while (pump(nullptr, 20) && nowMs() < deadline) {}
    if (impl_->running) impl_->finish();
}

Status PtyProcess::start(const PtySpec& spec) {
    Impl& impl = *impl_;
    if (impl.started) return makeError(ErrorCode::InvalidArgument, "the terminal was already started");
    if (spec.args.empty() || spec.args[0].empty()) return makeError(ErrorCode::InvalidArgument, "process args are empty");
    const std::string program = resolve(spec.args[0]);
    if (program.empty()) return makeError(ErrorCode::NotFound, "cannot start '" + spec.args[0] + "': not found");

    std::vector<char*> argv;
    for (const std::string& argument : spec.args) argv.push_back(const_cast<char*>(argument.c_str()));
    argv.push_back(nullptr);
    const std::vector<std::string> environment = environmentWith(spec.env);
    std::vector<char*>             envp;
    for (const std::string& entry : environment) envp.push_back(const_cast<char*>(entry.c_str()));
    envp.push_back(nullptr);

    const int master = ::posix_openpt(O_RDWR | O_NOCTTY);
    if (master < 0 || ::grantpt(master) != 0 || ::unlockpt(master) != 0) {
        const std::string why = std::strerror(errno);
        if (master >= 0) ::close(master);
        return makeError(ErrorCode::Io, "cannot create a pseudo terminal: " + why);
    }
    (void)::fcntl(master, F_SETFD, FD_CLOEXEC);
    const char*       slave_name = ::ptsname(master);
    const std::string slave_path = slave_name != nullptr ? slave_name : "";
    const int         slave = slave_path.empty() ? -1 : ::open(slave_path.c_str(), O_RDWR | O_NOCTTY);
    int               report[2] = {-1, -1};   // dite sem zapise errno, kdyz se program nespusti
    if (slave < 0 || ::pipe(report) != 0) {
        const std::string why = std::strerror(errno);
        if (slave >= 0) ::close(slave);
        ::close(master);
        return makeError(ErrorCode::Io, "cannot create a pseudo terminal: " + why);
    }
    (void)::fcntl(report[0], F_SETFD, FD_CLOEXEC);
    (void)::fcntl(report[1], F_SETFD, FD_CLOEXEC);
    const winsize size = windowSize(spec.size);
    (void)::ioctl(slave, TIOCSWINSZ, &size);
    long limit = ::sysconf(_SC_OPEN_MAX);
    if (limit < 0 || limit > kMaxClosedFd) limit = kMaxClosedFd;

    const pid_t child = ::fork();
    if (child == 0) {
        // Jen funkce bezpecne po fork.
        (void)::setsid();
        (void)::ioctl(slave, TIOCSCTTY, 0);
        (void)::dup2(slave, STDIN_FILENO);
        (void)::dup2(slave, STDOUT_FILENO);
        (void)::dup2(slave, STDERR_FILENO);
        for (int fd = 3; fd < static_cast<int>(limit); ++fd) {
            if (fd != report[1]) (void)::close(fd);
        }
        for (const int number : {SIGPIPE, SIGINT, SIGQUIT, SIGTERM, SIGHUP, SIGTSTP, SIGTTIN, SIGTTOU, SIGCHLD}) {
            (void)::signal(number, SIG_DFL);
        }
        sigset_t empty;
        sigemptyset(&empty);
        (void)::sigprocmask(SIG_SETMASK, &empty, nullptr);
        if (!spec.working_dir.empty()) (void)!::chdir(spec.working_dir.c_str());
        ::execve(program.c_str(), argv.data(), envp.data());
        const int failed = errno;
        (void)!::write(report[1], &failed, sizeof failed);
        ::_exit(127);
    }
    const int fork_error = errno;
    ::close(slave);
    ::close(report[1]);
    if (child < 0) {
        ::close(report[0]);
        ::close(master);
        return makeError(ErrorCode::Io, std::string("cannot start a process: ") + std::strerror(fork_error));
    }
    int     exec_error = 0;
    ssize_t got = 0;
    do { got = ::read(report[0], &exec_error, sizeof exec_error); } while (got < 0 && errno == EINTR);
    ::close(report[0]);
    if (got > 0) {
        int status = 0;
        (void)::waitpid(child, &status, 0);
        ::close(master);
        return makeError(exec_error == ENOENT ? ErrorCode::NotFound : ErrorCode::Io,
                         "cannot start '" + spec.args[0] + "': " + std::strerror(exec_error));
    }
    const int flags = ::fcntl(master, F_GETFL);
    if (flags >= 0) (void)::fcntl(master, F_SETFL, flags | O_NONBLOCK);
    impl.master = master;
    impl.pid = child;
    impl.started = true;
    impl.running = true;
    return okStatus();
}

bool PtyProcess::pump(IByteSink* sink, int timeout_ms) {
    Impl& impl = *impl_;
    if (!impl.running) return false;
    pollfd fd{impl.master, POLLIN, 0};
    int    wait_ms = timeout_ms < 0 ? 0 : timeout_ms;
    if (impl.exited) wait_ms = std::min(wait_ms, 10);
    (void)::poll(&fd, 1, wait_ms);
    const bool open = impl.readAvailable(sink);
    impl.reap();
    const int64_t terminated = impl.terminate_ms.load();
    if (!impl.exited && terminated != 0 && !impl.kill_sent && nowMs() - terminated > kKillGraceMs) {
        impl.kill_sent = true;
        impl.signal(SIGKILL);
    }
    if (!impl.exited && !open) (void)::poll(nullptr, 0, std::min(wait_ms, 10));   // terminal zavren, ceka se na konec
    if (impl.exited && (!open || nowMs() - impl.exit_ms > kDrainAfterExitMs)) {
        impl.finish();
        return false;
    }
    return true;
}

Result<size_t> PtyProcess::writeSome(std::span<const uint8_t> data) {
    Impl& impl = *impl_;
    if (!impl.running || impl.master < 0) return makeError(ErrorCode::InvalidArgument, "the terminal is not running");
    size_t written = 0;
    while (written < data.size()) {
        const ssize_t count = ::write(impl.master, data.data() + written, data.size() - written);
        if (count > 0) {
            written += static_cast<size_t>(count);
            continue;
        }
        if (count < 0 && errno == EINTR) continue;
        if (count < 0 && errno != EAGAIN && errno != EWOULDBLOCK) {
            return makeError(ErrorCode::Io, std::string("cannot write to the terminal: ") + std::strerror(errno));
        }
        break;
    }
    return written;
}

Status PtyProcess::resize(PtySize size) {
    Impl& impl = *impl_;
    if (!impl.running || impl.master < 0) return makeError(ErrorCode::InvalidArgument, "the terminal is not running");
    const winsize value = windowSize(size);
    if (::ioctl(impl.master, TIOCSWINSZ, &value) != 0) return makeError(ErrorCode::Io, "cannot resize the terminal");
    return okStatus();
}

void PtyProcess::terminate() {
    int64_t never = 0;
    if (impl_->terminate_ms.compare_exchange_strong(never, nowMs())) impl_->signal(SIGHUP);
}

int PtyProcess::exitCode() const { return impl_->code; }

}  // namespace ithaca::process
