// @component process
// @purpose   Podproces na POSIX (macOS, Linux): posix_spawn s vlastni skupinou procesu, bezpecne spousteni bez PATH, ciste prostredi, roury, poll, SIGTERM a SIGKILL.
// @depends   log
// @thread    worker
//
// Na co si implementace dava pozor:
//   1. UNIK ROUR A POPISOVACU DO DETI. Dve vlakna spoustejici procesy soucasne by si navzajem
//      zdedila konce rour a konec vystupu (EOF) by neprisel, dokud bezi cizi proces. Proto se
//      roury zakladaji a proces spousti pod jednim globalnim zamkem a vsechny konce maji
//      FD_CLOEXEC; na macOS navic POSIX_SPAWN_CLOEXEC_DEFAULT a na Linuxu explicitni zavreni
//      otevrenych FD > 2 zajisti, ze dite nedostane zadny cizi soket ani soubor.
//   2. SIGPIPE. Zapis do stdin mrtveho procesu nesmi zabit aplikaci: macOS F_SETNOSIGPIPE,
//      jinde se SIGPIPE pri prvnim spusteni s open_stdin nastavi na ignorovani.
//   3. PLNA ROURA. Zapisovy konec stdin je neblokujici; kdyz proces necte, writeLine po 2 s vrati
//      Timeout a vlakno sluzby nezamrzne.
//   4. VNUK DRZI ROURU. Konec se nepozna jen podle EOF: kdyz hlavni proces skoncil, cte se jeste
//      kratce zbytek vystupu a pak se roury zavrou, i kdyz je potomek potomka drzi otevrene.
//   5. ZABITI CIZIHO PROCESU. Signal se posila pod zamkem a jen dokud skupina procesu existuje
//      (po dokonceni uz ne - cislo by mohl dostat cizi proces).
#include <ithaca/process/process.h>

#include "process_shared.h"

#include <ithaca/log/log.h>

#include <algorithm>
#include <atomic>
#include <cerrno>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <mutex>

#if !defined(__APPLE__)
#  include <dirent.h>
#endif
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <spawn.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

extern char** environ;

namespace ithaca::process {

namespace {

using Clock = std::chrono::steady_clock;

// Jak dlouho se po skonceni hlavniho procesu jeste cte vystup, ktery drzi otevreny jeho potomek.
constexpr int kDrainAfterExitMs = 200;
// Nejdelsi cekani writeLine na misto v roure.
constexpr int kWriteTimeoutMs = 2000;

// Zamek pres zalozeni rour a spusteni procesu (viz bod 1 v uvodu souboru).
std::mutex g_spawn_mutex;

int64_t nowMs() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now().time_since_epoch()).count();
}

void closeFd(int& fd) {
    if (fd >= 0) ::close(fd);
    fd = -1;
}

void setCloexec(int fd) {
    const int flags = ::fcntl(fd, F_GETFD);
    if (flags >= 0) ::fcntl(fd, F_SETFD, flags | FD_CLOEXEC);
}

void setNonBlocking(int fd) {
    const int flags = ::fcntl(fd, F_GETFL);
    if (flags >= 0) ::fcntl(fd, F_SETFL, flags | O_NONBLOCK);
}

// Roura se vsemi konci FD_CLOEXEC. Vraci false pri chybe.
bool makePipe(int fds[2]) {
#if defined(__linux__)
    if (::pipe2(fds, O_CLOEXEC) == 0) return true;
#endif
    if (::pipe(fds) != 0) return false;
    setCloexec(fds[0]);
    setCloexec(fds[1]);
    return true;
}

#if !defined(__APPLE__)
// Na systemech bez POSIX_SPAWN_CLOEXEC_DEFAULT (Linux) zavre v diteti vsechny otevrene FD > 2,
// ktere nemaji nastaveny FD_CLOEXEC (konce rour vytvorene v makePipe FD_CLOEXEC maji a po dup2
// na 0/1/2 je jadro pri exec samo zavre).
void addCloseExtraChildFds(posix_spawn_file_actions_t* actions) {
    DIR* dir = ::opendir("/proc/self/fd");
    if (dir != nullptr) {
        const int self_dir_fd = ::dirfd(dir);
        while (const dirent* entry = ::readdir(dir)) {
            if (entry->d_name[0] < '0' || entry->d_name[0] > '9') continue;
            char* end = nullptr;
            const long parsed = std::strtol(entry->d_name, &end, 10);
            if (end == nullptr || *end != '\0' || parsed <= STDERR_FILENO) continue;
            const int fd = static_cast<int>(parsed);
            if (fd == self_dir_fd) continue;
            const int fd_flags = ::fcntl(fd, F_GETFD);
            if (fd_flags >= 0 && (fd_flags & FD_CLOEXEC) == 0) {
                posix_spawn_file_actions_addclose(actions, fd);
            }
        }
        ::closedir(dir);
        return;
    }
    long max_fd = ::sysconf(_SC_OPEN_MAX);
    if (max_fd < 0 || max_fd > 4096) max_fd = 4096;
    for (int fd = STDERR_FILENO + 1; fd < static_cast<int>(max_fd); ++fd) {
        const int fd_flags = ::fcntl(fd, F_GETFD);
        if (fd_flags >= 0 && (fd_flags & FD_CLOEXEC) == 0) {
            posix_spawn_file_actions_addclose(actions, fd);
        }
    }
}
#endif

// Pracovni slozka ditete. Pouziva se varianta _np: je na macOS od 10.15 i v glibc od 2.29.
// Novejsi SDK macOS ji znaci jako zastaralou ve prospech stejne funkce bez pripony, ta ale na
// starsich systemech chybi - proto je varovani tady vypnute.
void addChdir(posix_spawn_file_actions_t* actions, const char* dir) {
#if defined(__clang__)
#  pragma clang diagnostic push
#  pragma clang diagnostic ignored "-Wdeprecated-declarations"
#endif
    posix_spawn_file_actions_addchdir_np(actions, dir);
#if defined(__clang__)
#  pragma clang diagnostic pop
#endif
}

// Prostredi ditete: bud prostredi rodice, nebo minimalni ciste prostredi OS (kdyz
// clear_environment == true, bez ITHACA_*, DYLD_*, LD_* apod.), doplnene o `overrides`.
std::vector<std::string> buildEnvironment(const std::vector<std::pair<std::string, std::string>>& overrides,
                                          bool clear_environment) {
    std::vector<std::pair<std::string, std::string>> base;
    if (clear_environment) {
        base.emplace_back("PATH", "/usr/bin:/bin");
        static constexpr const char* kSafeKeys[] = {
            "HOME",
            "USER",
            "LOGNAME",
            "TMPDIR",
            "LANG",
            "LC_CTYPE",
            "TERM",
            "DISPLAY",
            "WAYLAND_DISPLAY",
            "XDG_RUNTIME_DIR",
            "XDG_SESSION_TYPE",
            "XAUTHORITY",
            "DBUS_SESSION_BUS_ADDRESS",
            "__CF_USER_TEXT_ENCODING",
        };
        for (const char* key : kSafeKeys) {
            const char* val = std::getenv(key);
            if (val != nullptr && val[0] != '\0') {
                base.emplace_back(key, val);
            }
        }
    } else {
        for (char** entry = environ; entry != nullptr && *entry != nullptr; ++entry) {
            const std::string text(*entry);
            const size_t eq = text.find('=');
            if (eq == std::string::npos) continue;
            base.emplace_back(text.substr(0, eq), text.substr(eq + 1));
        }
    }

    std::vector<std::string> result;
    for (const auto& [name, val] : base) {
        const bool overridden = std::any_of(overrides.begin(), overrides.end(),
                                            [&](const auto& pair) { return pair.first == name; });
        if (!overridden) result.push_back(name + "=" + val);
    }
    // Pozdejsi zaznam se stejnym jmenem ma prednost.
    for (size_t i = 0; i < overrides.size(); ++i) {
        bool later_duplicate = false;
        for (size_t j = i + 1; j < overrides.size(); ++j) {
            if (overrides[j].first == overrides[i].first) later_duplicate = true;
        }
        if (!later_duplicate) result.push_back(overrides[i].first + "=" + overrides[i].second);
    }
    return result;
}

}  // namespace

struct Process::Impl {
    ProcessSpec        spec;
    std::atomic<pid_t> pid{0};               // 0 = zadny bezici proces
    int                out_fd = -1;          // cteci konec stdout ditete
    int                err_fd = -1;          // cteci konec stderr ditete
    int                in_fd = -1;           // zapisovy konec stdin ditete
    detail::LineBuffer out_lines;
    detail::LineBuffer err_lines;
    detail::OutputLog  log;
    std::atomic<bool>  running{false};       // spusteno a jeste nedokonceno
    bool               exited = false;       // hlavni proces skoncil a kod je vyzvednuty
    ProcessExit        exit;
    int64_t            start_ms = 0;
    int64_t            exit_ms = 0;
    std::atomic<bool>    terminate_requested{false};
    std::atomic<int64_t> terminate_ms{0};    // kdy prisla zadost o ukonceni
    bool               kill_sent = false;

    std::mutex         signal_mutex;         // chrani group a posilani signalu
    pid_t              group = 0;            // skupina procesu; 0 = uz neexistuje / nesmi se signalizovat

    // Posle signal cele skupine procesu (pokud jeste existuje).
    void signalGroup(int signal_number) {
        std::lock_guard<std::mutex> lock(signal_mutex);
        if (group > 0) ::kill(-group, signal_number);
    }

    // Precte, co je v roure, a preda hotove radky. Na konci vstupu (EOF) rouru zavre.
    void readAvailable(int& fd, detail::LineBuffer& lines, bool is_stderr, ILineSink* sink) {
        char buffer[8192];
        for (;;) {
            const ssize_t count = ::read(fd, buffer, sizeof buffer);
            if (count > 0 && raw) {
                if (byte_sink != nullptr) {
                    const std::span<const uint8_t> bytes(reinterpret_cast<const uint8_t*>(buffer), static_cast<size_t>(count));
                    if (is_stderr) byte_sink->onStderrBytes(bytes);
                    else byte_sink->onStdoutBytes(bytes);
                }
                continue;
            }
            if (count > 0) {
                lines.append(buffer, static_cast<size_t>(count), [&](std::string_view line) {
                    emit(line, is_stderr, sink);
                });
                continue;
            }
            if (count < 0 && errno == EINTR) continue;
            if (count < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) return;   // zatim nic dalsiho
            // count == 0 (EOF) nebo chyba cteni: roura konci.
            lines.finish([&](std::string_view line) { emit(line, is_stderr, sink); });
            closeFd(fd);
            return;
        }
    }

    bool               raw = false;          // pumpBytes(): vystup jde jako surove bajty do byte_sink
    IByteSink*         byte_sink = nullptr;  // plati jen behem pumpBytes()

    void emit(std::string_view line, bool is_stderr, ILineSink* sink) {
        if (raw) return;                     // v rezimu bajtu radky nevznikaji
        log.line(line, is_stderr);
        if (!sink) return;
        if (is_stderr) sink->onStderrLine(line);
        else sink->onStdoutLine(line);
    }

    // Zjisti, zda hlavni proces skoncil, a vyzvedne jeho kod.
    void reapIfExited() {
        if (exited) return;
        const pid_t child = pid.load(std::memory_order_acquire);
        int status = 0;
        const pid_t result = ::waitpid(child, &status, WNOHANG);
        if (result == 0) return;                           // jeste bezi
        if (result < 0 && errno == EINTR) return;
        exited = true;
        exit_ms = nowMs();
        if (result == child && WIFEXITED(status)) {
            exit.code = WEXITSTATUS(status);
        } else if (result == child && WIFSIGNALED(status)) {
            exit.signaled = true;
            exit.code = 128 + WTERMSIG(status);
        } else {
            exit.code = -1;                                // waitpid selhal (proces vyzvedl nekdo jiny)
        }
        // Zruseni plati, jen kdyz prislo drive, nez proces skoncil sam.
        exit.cancelled = terminate_requested.load() && !exit.timed_out;
        pid.store(0, std::memory_order_release);
    }

    // Uzavre obsluhu: zbytek radku, roury, skupina procesu.
    void finish(ILineSink* sink) {
        out_lines.finish([&](std::string_view line) { emit(line, false, sink); });
        err_lines.finish([&](std::string_view line) { emit(line, true, sink); });
        closeFd(out_fd);
        closeFd(err_fd);
        closeFd(in_fd);
        {
            std::lock_guard<std::mutex> lock(signal_mutex);
            // Po zruseni nebo limitu nesmi zustat zadny potomek (i ten, ktery ignoroval SIGTERM).
            if (group > 0 && terminate_requested.load()) ::kill(-group, SIGKILL);
            group = 0;
        }
        log.close();
        running.store(false, std::memory_order_release);
    }
};

Process::Process() : impl_(std::make_unique<Impl>()) {}

Process::~Process() {
    if (!impl_->running.load()) return;
    terminate();
    // Dotahne ukonceni: po kill_grace_ms prijde SIGKILL, pak proces skonci.
    const int64_t deadline = nowMs() + impl_->spec.kill_grace_ms + 5000;
    while (pump(nullptr, 20)) {
        if (nowMs() > deadline) {
            LOG_ERROR("process", "process %lld did not end after SIGKILL", static_cast<long long>(pid()));
            break;
        }
    }
}

Status Process::start(const ProcessSpec& spec) {
    if (spec.args.empty() || spec.args[0].empty()) return makeError(ErrorCode::InvalidArgument, "process args are empty");
    if (impl_->running.load()) return makeError(ErrorCode::InvalidArgument, "process is already running");

    const bool is_absolute = spec.args[0][0] == '/';
    if (!spec.search_path && !is_absolute) {
        return makeError(ErrorCode::InvalidArgument,
                         "process executable must be an absolute path when search_path is false: '" + spec.args[0] + "'");
    }
    const bool use_path_lookup = spec.search_path && !is_absolute;

    // Novy beh: cisty stav (objekt jde pouzit opakovane).
    impl_ = std::make_unique<Impl>();
    Impl& impl = *impl_;
    impl.spec = spec;
    if (spec.thread_limit > 0) {
        for (auto& pair : threadLimitEnv(spec.thread_limit)) impl.spec.env.push_back(std::move(pair));
    }
    if (!spec.log_file.empty() && !impl.log.open(spec.log_file)) {
        return makeError(ErrorCode::Io, "cannot open process log file '" + spec.log_file + "'");
    }

    // Argumenty a prostredi jako pole ukazatelu pro posix_spawn.
    std::vector<char*> argv;
    for (const std::string& arg : impl.spec.args) argv.push_back(const_cast<char*>(arg.c_str()));
    argv.push_back(nullptr);
    const std::vector<std::string> environment = buildEnvironment(impl.spec.env, impl.spec.clear_environment);
    std::vector<char*> envp;
    for (const std::string& entry : environment) envp.push_back(const_cast<char*>(entry.c_str()));
    envp.push_back(nullptr);

    int out_pipe[2] = {-1, -1};
    int err_pipe[2] = {-1, -1};
    int in_pipe[2] = {-1, -1};
    pid_t child = 0;
    int spawn_error = 0;
    bool pipes_ok = true;
    {
        std::lock_guard<std::mutex> spawn_lock(g_spawn_mutex);
        pipes_ok = makePipe(out_pipe);
        if (pipes_ok && !spec.merge_stderr) pipes_ok = makePipe(err_pipe);
        if (pipes_ok && spec.open_stdin) pipes_ok = makePipe(in_pipe);

        if (pipes_ok) {
            posix_spawn_file_actions_t actions;
            posix_spawn_file_actions_init(&actions);
            if (spec.open_stdin) posix_spawn_file_actions_adddup2(&actions, in_pipe[0], STDIN_FILENO);
            else posix_spawn_file_actions_addopen(&actions, STDIN_FILENO, "/dev/null", O_RDONLY, 0);
            posix_spawn_file_actions_adddup2(&actions, out_pipe[1], STDOUT_FILENO);
            posix_spawn_file_actions_adddup2(&actions, spec.merge_stderr ? out_pipe[1] : err_pipe[1], STDERR_FILENO);
#if !defined(__APPLE__)
            addCloseExtraChildFds(&actions);
#endif
            if (!spec.working_dir.empty()) addChdir(&actions, spec.working_dir.c_str());

            posix_spawnattr_t attributes;
            posix_spawnattr_init(&attributes);
            short flags = POSIX_SPAWN_SETPGROUP | POSIX_SPAWN_SETSIGDEF | POSIX_SPAWN_SETSIGMASK;
#if defined(__APPLE__)
            flags |= POSIX_SPAWN_CLOEXEC_DEFAULT;          // dite dostane jen stdin, stdout, stderr
#endif
            posix_spawnattr_setflags(&attributes, flags);
            posix_spawnattr_setpgroup(&attributes, 0);     // dite = vedouci nove skupiny procesu
            sigset_t default_signals;
            sigemptyset(&default_signals);
            sigaddset(&default_signals, SIGPIPE);
            sigaddset(&default_signals, SIGINT);
            sigaddset(&default_signals, SIGTERM);
            posix_spawnattr_setsigdefault(&attributes, &default_signals);
            sigset_t empty_mask;
            sigemptyset(&empty_mask);
            posix_spawnattr_setsigmask(&attributes, &empty_mask);

            if (use_path_lookup) {
                spawn_error = ::posix_spawnp(&child, argv[0], &actions, &attributes, argv.data(), envp.data());
            } else {
                spawn_error = ::posix_spawn(&child, argv[0], &actions, &attributes, argv.data(), envp.data());
            }
            posix_spawnattr_destroy(&attributes);
            posix_spawn_file_actions_destroy(&actions);
        }
        // Konce rour, ktere patri diteti, rodic zavre jeste pod zamkem.
        closeFd(out_pipe[1]);
        closeFd(err_pipe[1]);
        closeFd(in_pipe[0]);
    }

    if (!pipes_ok || spawn_error != 0) {
        const int error_number = pipes_ok ? spawn_error : errno;
        closeFd(out_pipe[0]);
        closeFd(err_pipe[0]);
        closeFd(in_pipe[1]);
        impl.log.close();
        const std::string what = pipes_ok ? "cannot start '" + spec.args[0] + "'" : "cannot create pipes";
        const ErrorCode code = (pipes_ok && error_number == ENOENT) ? ErrorCode::NotFound : ErrorCode::Io;
        return makeError(code, what + ": " + std::strerror(error_number));
    }

    impl.out_fd = out_pipe[0];
    impl.err_fd = err_pipe[0];
    impl.in_fd = in_pipe[1];
    setNonBlocking(impl.out_fd);
    if (impl.err_fd >= 0) setNonBlocking(impl.err_fd);
    if (impl.in_fd >= 0) {
        setNonBlocking(impl.in_fd);
#if defined(__APPLE__)
        ::fcntl(impl.in_fd, F_SETNOSIGPIPE, 1);
#else
        // NEOVERENO (Linux): zapis do zavrene roury nesmi zabit aplikaci.
        static std::once_flag ignore_sigpipe;
        std::call_once(ignore_sigpipe, [] { ::signal(SIGPIPE, SIG_IGN); });
#endif
    }
    impl.pid.store(child, std::memory_order_release);
    {
        std::lock_guard<std::mutex> lock(impl.signal_mutex);
        impl.group = child;
    }
    impl.start_ms = nowMs();
    impl.running.store(true, std::memory_order_release);
    started_once_ = true;
    return okStatus();
}

bool Process::pump(ILineSink* sink, int timeout_ms) {
    Impl& impl = *impl_;
    if (!impl.running.load()) return false;

    // 1. Pockej na vystup (nejdele timeout_ms; po skonceni procesu uz jen kratce).
    pollfd fds[2];
    int count = 0;
    if (impl.out_fd >= 0) fds[count++] = pollfd{impl.out_fd, POLLIN, 0};
    if (impl.err_fd >= 0) fds[count++] = pollfd{impl.err_fd, POLLIN, 0};
    int wait_ms = timeout_ms < 0 ? 0 : timeout_ms;
    if (impl.exited) wait_ms = std::min(wait_ms, 10);
    if (count > 0) {
        ::poll(fds, static_cast<nfds_t>(count), wait_ms);
    } else if (wait_ms > 0) {
        // Roury uz jsou zavrene (proces je zavrel sam) a ceka se jen na konec procesu.
        ::poll(nullptr, 0, std::min(wait_ms, 10));
    }

    // 2. Precti, co prislo.
    if (impl.out_fd >= 0) impl.readAvailable(impl.out_fd, impl.out_lines, false, sink);
    if (impl.err_fd >= 0) impl.readAvailable(impl.err_fd, impl.err_lines, true, sink);

    // 3. Skoncil hlavni proces?
    impl.reapIfExited();
    const int64_t now = nowMs();

    // 4. Casovy limit.
    if (!impl.exited && impl.spec.timeout_s > 0 && !impl.terminate_requested.load() &&
        now - impl.start_ms > static_cast<int64_t>(impl.spec.timeout_s) * 1000) {
        impl.exit.timed_out = true;
        terminate();
    }

    // 5. Dotazeni ukonceni: po odstupu SIGKILL.
    if (!impl.exited && impl.terminate_requested.load() && !impl.kill_sent &&
        now - impl.terminate_ms.load() > impl.spec.kill_grace_ms) {
        impl.kill_sent = true;
        impl.signalGroup(SIGKILL);
    }

    // 6. Hotovo: proces skoncil a vystup je docteny (nebo ho drzi potomek dele nez kratky odklad).
    if (impl.exited) {
        const bool pipes_closed = impl.out_fd < 0 && impl.err_fd < 0;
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
    if (impl.in_fd < 0) return makeError(ErrorCode::InvalidArgument, "process stdin is not open");
    size_t written = 0;
    const int64_t deadline = nowMs() + kWriteTimeoutMs;
    while (written < data.size()) {
        const ssize_t count = ::write(impl.in_fd, data.data() + written, data.size() - written);
        if (count > 0) {
            written += static_cast<size_t>(count);
            continue;
        }
        if (count < 0 && errno == EINTR) continue;
        if (count < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) {
            // Roura je plna: proces necte. Pockame na misto, ale ne dele nez limit.
            const int64_t remaining = deadline - nowMs();
            if (remaining <= 0) return makeError(ErrorCode::Timeout, "process does not read its input");
            pollfd fd{impl.in_fd, POLLOUT, 0};
            ::poll(&fd, 1, static_cast<int>(std::min<int64_t>(remaining, 50)));
            continue;
        }
        // EPIPE a jine chyby: proces vstup zavrel nebo skoncil.
        return makeError(ErrorCode::Io, std::string("cannot write to process input: ") + std::strerror(errno));
    }
    return okStatus();
}

void Process::closeStdin() { closeFd(impl_->in_fd); }

void Process::terminate() {
    Impl& impl = *impl_;
    if (!impl.running.load()) return;
    // Cas zadosti se zapise DRIV nez priznak, aby pump() nikdy nevidel priznak bez casu.
    int64_t never = 0;
    if (impl.terminate_ms.compare_exchange_strong(never, nowMs())) {
        impl.terminate_requested.store(true, std::memory_order_release);
        impl.signalGroup(SIGTERM);
    }
}

bool Process::running() const { return impl_->running.load(std::memory_order_acquire); }

ProcessExit Process::exitInfo() const { return impl_->exit; }

int64_t Process::pid() const { return static_cast<int64_t>(impl_->pid.load(std::memory_order_acquire)); }

}  // namespace ithaca::process
