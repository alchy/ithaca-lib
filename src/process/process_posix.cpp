// @component process
// @purpose   Podproces na POSIX (macOS, Linux, Android): posix_spawn (a fork+chdir zaloha pro Android API < 34) s vlastni skupinou procesu, rourami, poll, SIGTERM a SIGKILL.
// @depends   log
// @thread    worker
//
// Na co si implementace dava pozor:
//   1. UNIK ROUR DO CIZICH DETI. Dve vlakna spoustejici procesy soucasne by si navzajem zdedila
//      konce rour a konec vystupu (EOF) by neprisel, dokud bezi cizi proces. Proto se roury
//      zakladaji a proces spousti pod jednim globalnim zamkem a vsechny konce maji FD_CLOEXEC;
//      na macOS navic POSIX_SPAWN_CLOEXEC_DEFAULT zavre v diteti vse, co mu vyslovne nepredame.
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
#include <cstring>
#include <mutex>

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
    if (::pipe(fds) != 0) return false;
    setCloexec(fds[0]);
    setCloexec(fds[1]);
    return true;
}

// Android Bionic pridal posix_spawn_file_actions_addchdir_np az od API 34. Na starsim API (napr.
// minSdk 26..33) se pri neprazdnem working_dir pouzije bezpecna POSIX zaloha fork + chdir + execve
// se stavovou rourou FD_CLOEXEC pro presny prenos errno z ditete zpet rodici.
// Zaloha se preklada na vsech POSIX systemech (overitelna unit testy na macOS/Linux bez bitrotu).
#if defined(ITHACA_PROCESS_FORCE_FORK_CHDIR) || (defined(__ANDROID__) && (__ANDROID_API__ < 34))
#  define ITHACA_PROCESS_HAS_SPAWN_CHDIR 0
#else
#  define ITHACA_PROCESS_HAS_SPAWN_CHDIR 1
#endif

std::atomic<bool> g_force_fork_chdir_for_tests{false};

#if ITHACA_PROCESS_HAS_SPAWN_CHDIR
// Pracovni slozka ditete. Pouziva se varianta _np: je na macOS od 10.15, v glibc od 2.29 a v Android
// Bionic od API 34. Novejsi SDK macOS ji znaci jako zastaralou ve prospech varianty bez pripony,
// ta ale na starsich systemech chybi - proto je varovani tady vypnute.
void addChdir(posix_spawn_file_actions_t* actions, const char* dir) {
#  if defined(__clang__)
#    pragma clang diagnostic push
#    pragma clang diagnostic ignored "-Wdeprecated-declarations"
#  endif
    posix_spawn_file_actions_addchdir_np(actions, dir);
#  if defined(__clang__)
#    pragma clang diagnostic pop
#  endif
}
#endif

[[noreturn]] void reportChildErrorAndExit(int status_fd, int err) noexcept {
    const int code = err != 0 ? err : EIO;
    const auto* ptr = reinterpret_cast<const uint8_t*>(&code);
    size_t      written = 0;
    while (written < sizeof(code)) {
        const ssize_t n = ::write(status_fd, ptr + written, sizeof(code) - written);
        if (n > 0) {
            written += static_cast<size_t>(n);
        } else if (n < 0 && errno == EINTR) {
            continue;
        } else {
            break;
        }
    }
    ::close(status_fd);
    ::_exit(127);
}

// Presune deskriptor nad STDERR_FILENO (s FD_CLOEXEC), aby nekolizoval s dup2(0/1/2).
int moveFdAboveStdio(int fd, int status_fd) noexcept {
    if (fd < 0 || fd > STDERR_FILENO) return fd;
    const int moved = ::fcntl(fd, F_DUPFD_CLOEXEC, STDERR_FILENO + 1);
    if (moved < 0) reportChildErrorAndExit(status_fd, errno);
    ::close(fd);
    return moved;
}

// Bezpecna zaloha pro platformy bez posix_spawn_file_actions_addchdir_np (Android API < 34):
// fork() + presmerovani stdin/stdout/stderr + obnova signalu a skupiny procesu + chdir() + execve().
// Chyba chdir/execve jde pres CLOEXEC stavovou rouru jako presny errno zpet rodici; pri uspechu
// execve rouru automaticky zavre a rodic cte EOF.
int spawnWithForkAndChdir(pid_t& out_child,
                          const ProcessSpec& spec,
                          const std::vector<const char*>& exec_candidates,
                          char* const* argv,
                          char* const* envp,
                          const int out_pipe[2],
                          const int err_pipe[2],
                          const int in_pipe[2]) {
    int status_pipe[2] = {-1, -1};
    if (!makePipe(status_pipe)) return errno != 0 ? errno : EIO;

    // Presun zapisoveho konce stavove roury nad fd 2, aby nekolizoval s dup2(0/1/2).
    if (status_pipe[1] <= STDERR_FILENO) {
        const int moved = ::fcntl(status_pipe[1], F_DUPFD_CLOEXEC, STDERR_FILENO + 1);
        if (moved < 0) {
            const int err = errno;
            closeFd(status_pipe[0]);
            closeFd(status_pipe[1]);
            return err;
        }
        ::close(status_pipe[1]);
        status_pipe[1] = moved;
    }

    const pid_t pid = ::fork();
    if (pid < 0) {
        const int err = errno;
        closeFd(status_pipe[0]);
        closeFd(status_pipe[1]);
        return err;
    }

    if (pid == 0) {
        // Dite: pouze async-signal-safe volani, zadne alokace.
        ::close(status_pipe[0]);
        const int status_fd = status_pipe[1];

        ::setpgid(0, 0);

        struct sigaction sa{};
        sa.sa_handler = SIG_DFL;
        sigemptyset(&sa.sa_mask);
        sa.sa_flags = 0;
        ::sigaction(SIGPIPE, &sa, nullptr);
        ::sigaction(SIGINT, &sa, nullptr);
        ::sigaction(SIGTERM, &sa, nullptr);
        sigset_t empty_mask;
        sigemptyset(&empty_mask);
        ::sigprocmask(SIG_SETMASK, &empty_mask, nullptr);

        // Zajisti, ze zdrojove konce rour nelezi na fd 0/1/2 (napr. kdyz rodic stdio zavrel).
        const int child_in = spec.open_stdin ? moveFdAboveStdio(in_pipe[0], status_fd) : -1;
        const int child_out = moveFdAboveStdio(out_pipe[1], status_fd);
        const int child_err = spec.merge_stderr ? child_out : moveFdAboveStdio(err_pipe[1], status_fd);

        if (spec.open_stdin) {
            if (::dup2(child_in, STDIN_FILENO) < 0) reportChildErrorAndExit(status_fd, errno);
        } else {
            const int devnull = ::open("/dev/null", O_RDONLY);
            if (devnull < 0) reportChildErrorAndExit(status_fd, errno);
            if (devnull != STDIN_FILENO) {
                if (::dup2(devnull, STDIN_FILENO) < 0) reportChildErrorAndExit(status_fd, errno);
                ::close(devnull);
            }
        }
        if (::dup2(child_out, STDOUT_FILENO) < 0) reportChildErrorAndExit(status_fd, errno);
        if (::dup2(child_err, STDERR_FILENO) < 0) reportChildErrorAndExit(status_fd, errno);

        // Zavreme vsechny konce rour krome stdin/stdout/stderr a stavove roury.
        const int to_close[] = {out_pipe[0], child_out, err_pipe[0], child_err, child_in, in_pipe[1]};
        for (size_t i = 0; i < sizeof(to_close) / sizeof(to_close[0]); ++i) {
            const int fd = to_close[i];
            if (fd <= STDERR_FILENO || fd == status_fd) continue;
            bool duplicate = false;
            for (size_t j = 0; j < i; ++j) {
                if (to_close[j] == fd) duplicate = true;
            }
            if (!duplicate) ::close(fd);
        }

        if (::chdir(spec.working_dir.c_str()) != 0) {
            reportChildErrorAndExit(status_fd, errno);
        }

        int final_err = ENOENT;
        bool saw_eacces = false;
        for (const char* candidate : exec_candidates) {
            ::execve(candidate, argv, envp);
            const int err = errno;
            if (err == EACCES) {
                saw_eacces = true;
            } else if (err != ENOENT && err != ENOTDIR) {
                final_err = err;
                saw_eacces = false;
                break;
            }
        }
        reportChildErrorAndExit(status_fd, saw_eacces ? EACCES : final_err);
    }

    // Rodic: cte presny errno z ditete (EOF = execve uspel).
    closeFd(status_pipe[1]);
    int    child_err = 0;
    auto*  dst = reinterpret_cast<uint8_t*>(&child_err);
    size_t got = 0;
    while (got < sizeof(child_err)) {
        const ssize_t n = ::read(status_pipe[0], dst + got, sizeof(child_err) - got);
        if (n > 0) {
            got += static_cast<size_t>(n);
        } else if (n == 0) {
            break;
        } else if (errno == EINTR) {
            continue;
        } else {
            child_err = errno;
            got = sizeof(child_err);
            break;
        }
    }
    closeFd(status_pipe[0]);

    if (got > 0) {
        // Dite selhalo pred nebo pri execve: sklidime jej ihned, zadna zombie.
        int wstatus = 0;
        while (::waitpid(pid, &wstatus, 0) < 0 && errno == EINTR) {}
        out_child = 0;
        return child_err != 0 ? child_err : EIO;
    }
    out_child = pid;
    return 0;
}

// Prostredi ditete: prostredi rodice s pridanymi / prepsanymi promennymi.
std::vector<std::string> buildEnvironment(const std::vector<std::pair<std::string, std::string>>& overrides) {
    std::vector<std::string> result;
    for (char** entry = environ; entry != nullptr && *entry != nullptr; ++entry) {
        const std::string text(*entry);
        const std::string name = text.substr(0, text.find('='));
        const bool overridden = std::any_of(overrides.begin(), overrides.end(),
                                            [&](const auto& pair) { return pair.first == name; });
        if (!overridden) result.push_back(text);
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

namespace detail {

// Priprava kandidatu cesty k programu PRED fork() (v diteti se pak uz nic nealokuje).
std::vector<std::string> resolveExecCandidates(const std::string& program, const std::vector<std::string>& env) {
    if (program.find('/') != std::string::npos) return {program};
    std::string path_value;
    bool        found_path = false;
    for (const std::string& entry : env) {
        if (entry.rfind("PATH=", 0) == 0) {
            path_value = entry.substr(5);
            found_path = true;
            break;
        }
    }
    if (!found_path) {
        const char* parent_path = ::getenv("PATH");
        path_value = (parent_path != nullptr && *parent_path != '\0') ? parent_path : "/system/bin:/bin:/usr/bin";
    }
    std::vector<std::string> candidates;
    size_t                   pos = 0;
    while (true) {
        const size_t sep = path_value.find(':', pos);
        const std::string dir = (sep == std::string::npos) ? path_value.substr(pos) : path_value.substr(pos, sep - pos);
        if (dir.empty()) {
            candidates.push_back("./" + program);
        } else if (dir.back() == '/') {
            candidates.push_back(dir + program);
        } else {
            candidates.push_back(dir + "/" + program);
        }
        if (sep == std::string::npos) break;
        pos = sep + 1;
    }
    return candidates;
}

void setForceForkChdirForTests(bool enable) noexcept {
    g_force_fork_chdir_for_tests.store(enable, std::memory_order_release);
}

bool forceForkChdirForTests() noexcept {
    return g_force_fork_chdir_for_tests.load(std::memory_order_acquire);
}

}  // namespace detail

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
    const std::vector<std::string> environment = buildEnvironment(impl.spec.env);
    std::vector<char*> envp;
    for (const std::string& entry : environment) envp.push_back(const_cast<char*>(entry.c_str()));
    envp.push_back(nullptr);
    const bool use_fork_chdir =
        !spec.working_dir.empty() && (!ITHACA_PROCESS_HAS_SPAWN_CHDIR || detail::forceForkChdirForTests());
    std::vector<std::string> exec_candidates;
    std::vector<const char*> exec_ptrs;
    if (use_fork_chdir) {
        exec_candidates = detail::resolveExecCandidates(impl.spec.args[0], environment);
        exec_ptrs.reserve(exec_candidates.size());
        for (const std::string& path : exec_candidates) exec_ptrs.push_back(path.c_str());
    }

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
            if (use_fork_chdir) {
                spawn_error = spawnWithForkAndChdir(child, spec, exec_ptrs, argv.data(), envp.data(),
                                                    out_pipe, err_pipe, in_pipe);
            } else {
                posix_spawn_file_actions_t actions;
                posix_spawn_file_actions_init(&actions);
                if (spec.open_stdin) posix_spawn_file_actions_adddup2(&actions, in_pipe[0], STDIN_FILENO);
                else posix_spawn_file_actions_addopen(&actions, STDIN_FILENO, "/dev/null", O_RDONLY, 0);
                posix_spawn_file_actions_adddup2(&actions, out_pipe[1], STDOUT_FILENO);
                posix_spawn_file_actions_adddup2(&actions, spec.merge_stderr ? out_pipe[1] : err_pipe[1], STDERR_FILENO);
#if ITHACA_PROCESS_HAS_SPAWN_CHDIR
                if (!spec.working_dir.empty()) addChdir(&actions, spec.working_dir.c_str());
#endif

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

                spawn_error = ::posix_spawnp(&child, argv[0], &actions, &attributes, argv.data(), envp.data());
                posix_spawnattr_destroy(&attributes);
                posix_spawn_file_actions_destroy(&actions);
            }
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

Result<size_t> Process::writeSome(std::span<const uint8_t> data) {
    Impl& impl = *impl_;
    if (impl.in_fd < 0) return makeError(ErrorCode::InvalidArgument, "process stdin is not open");
    if (data.empty()) return size_t{0};
    for (;;) {
        const ssize_t count = ::write(impl.in_fd, data.data(), data.size());
        if (count >= 0) return static_cast<size_t>(count);
        if (errno == EINTR) continue;
        if (errno == EAGAIN || errno == EWOULDBLOCK) return size_t{0};   // roura plna: neceka se
        // EPIPE a jine chyby: proces vstup zavrel nebo skoncil.
        return makeError(ErrorCode::Io, std::string("cannot write to process input: ") + std::strerror(errno));
    }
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
