// @component util
// @purpose   Obsluha padu: signaly / SEH / std::terminate, zapis zpravy o padu bez alokaci.
// @depends   -
// @thread    any
//
// Zapis zpravy bezi uprostred padu: pameti a zamkum se neda verit. Proto:
//   - cesty a hlavicka se pripravi pri install() do statickych bufferu,
//   - zprava se sklada do bufferu na zasobniku a zapisuje primo (write / WriteFile),
//   - cerna skrinka loggeru se cte pres ukazatel na funkci, ktera nezamyka a nealokuje,
//   - druhy pad behem zapisu (rekurze) se ignoruje (g_in_crash).
#include <ithaca/util/crash_handler.h>

#include <ithaca/util/config_dir.h>
#include <ithaca/util/utf8_path.h>

#include <algorithm>
#include <atomic>
#include <csignal>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <exception>
#include <filesystem>
#include <vector>

#if defined(_WIN32)
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  ifndef NOMINMAX
#    define NOMINMAX
#  endif
#  include <windows.h>
#  include <dbghelp.h>
#else
#  if !defined(__ANDROID__) || __ANDROID_API__ >= 33
#    include <execinfo.h>
#    define ITHACA_CRASH_HAS_BACKTRACE 1
#  endif
#  include <fcntl.h>
#  include <unistd.h>
#endif

namespace ithaca::crash {

namespace fs = std::filesystem;

namespace {

// -- Stav pripraveny pri install() (cte se uprostred padu, proto pevne buffery) -----------------

std::atomic<bool> g_in_crash{false};
char g_app[64] = "";
char g_version[64] = "?";
BlackBoxDump g_black_box = nullptr;
bool g_has_dir = false;
#if defined(_WIN32)
wchar_t g_dir_w[1024] = L"";
#else
char g_dir_c[1024] = "";
#endif

// Tyto dve promenne se pouzivaji jen mimo pad (install, markCleanExit, mazani starych zprav).
fs::path g_dir;
fs::path g_marker;

// -- Zapis do souboru bez alokaci ---------------------------------------------------------------

struct Out {
#if defined(_WIN32)
    HANDLE handle = INVALID_HANDLE_VALUE;
#else
    int fd = -1;
#endif

    bool ok() const {
#if defined(_WIN32)
        return handle != INVALID_HANDLE_VALUE;
#else
        return fd >= 0;
#endif
    }

    void write(const char* text, size_t size) {
        if (!ok() || size == 0) return;
#if defined(_WIN32)
        DWORD written = 0;
        WriteFile(handle, text, static_cast<DWORD>(size), &written, nullptr);
#else
        const ssize_t result = ::write(fd, text, size);
        (void)result;   // uprostred padu neni komu chybu hlasit
#endif
    }

    void puts(const char* text) { write(text, std::strlen(text)); }

    void printf(const char* format, ...) {
        char buffer[1024];
        va_list args;
        va_start(args, format);
        const int length = std::vsnprintf(buffer, sizeof(buffer), format, args);
        va_end(args);
        if (length > 0) write(buffer, static_cast<size_t>((std::min)(length, static_cast<int>(sizeof(buffer)) - 1)));
    }

    void close() {
#if defined(_WIN32)
        if (ok()) {
            FlushFileBuffers(handle);
            CloseHandle(handle);
        }
        handle = INVALID_HANDLE_VALUE;
#else
        if (ok()) {
            fsync(fd);
            ::close(fd);
        }
        fd = -1;
#endif
    }
};

// Zaklad jmena zpravy "<app>.crash-YYYYMMDD-HHMMSS" (mistni cas) do bufferu.
void makeReportBaseName(char* buffer, size_t size) {
    const std::time_t now = std::time(nullptr);
    std::tm local{};
#if defined(_WIN32)
    localtime_s(&local, &now);
#else
    localtime_r(&now, &local);
#endif
    std::snprintf(buffer, size, "%s.crash-%04d%02d%02d-%02d%02d%02d", g_app, local.tm_year + 1900, local.tm_mon + 1,
                  local.tm_mday, local.tm_hour, local.tm_min, local.tm_sec);
}

// Otevre soubor <slozka>/<base><ext> pro zapis. Do path_out (smi byt nullptr) ulozi cestu v UTF-8.
Out openOut(const char* base, const char* ext, char* path_out, size_t path_size) {
    Out out;
    if (!g_has_dir) return out;
#if defined(_WIN32)
    wchar_t path[1300];
    _snwprintf_s(path, _countof(path), _TRUNCATE, L"%s\\%S%S", g_dir_w, base, ext);
    out.handle = CreateFileW(path, GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (path_out) WideCharToMultiByte(CP_UTF8, 0, path, -1, path_out, static_cast<int>(path_size), nullptr, nullptr);
#else
    char path[1300];
    std::snprintf(path, sizeof(path), "%s/%s%s", g_dir_c, base, ext);
    out.fd = ::open(path, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (path_out) std::snprintf(path_out, path_size, "%s", path);
#endif
    return out;
}

// -- Vypis zasobniku ----------------------------------------------------------------------------

#if defined(_WIN32)
void writeStack(Out& out, CONTEXT* context) {
    HANDLE process = GetCurrentProcess();
    void* frames[64];
    USHORT count = 0;
    if (!context) {
        count = CaptureStackBackTrace(2, 64, frames, nullptr);
    } else {
        // Zasobnik z kontextu vyjimky (misto padu, ne obsluha).
        CONTEXT copy = *context;
        STACKFRAME64 frame{};
#  if defined(_M_X64)
        const DWORD machine = IMAGE_FILE_MACHINE_AMD64;
        frame.AddrPC.Offset = copy.Rip;
        frame.AddrFrame.Offset = copy.Rbp;
        frame.AddrStack.Offset = copy.Rsp;
#  elif defined(_M_ARM64)
        const DWORD machine = IMAGE_FILE_MACHINE_ARM64;
        frame.AddrPC.Offset = copy.Pc;
        frame.AddrFrame.Offset = copy.Fp;
        frame.AddrStack.Offset = copy.Sp;
#  else
        const DWORD machine = IMAGE_FILE_MACHINE_I386;
        frame.AddrPC.Offset = copy.Eip;
        frame.AddrFrame.Offset = copy.Ebp;
        frame.AddrStack.Offset = copy.Esp;
#  endif
        frame.AddrPC.Mode = AddrModeFlat;
        frame.AddrFrame.Mode = AddrModeFlat;
        frame.AddrStack.Mode = AddrModeFlat;
        while (count < 64 && StackWalk64(machine, process, GetCurrentThread(), &frame, &copy, nullptr,
                                         SymFunctionTableAccess64, SymGetModuleBase64, nullptr)) {
            if (frame.AddrPC.Offset == 0) break;
            frames[count++] = reinterpret_cast<void*>(frame.AddrPC.Offset);
        }
    }
    alignas(SYMBOL_INFO) char symbol_buffer[sizeof(SYMBOL_INFO) + 256];
    for (USHORT i = 0; i < count; ++i) {
        const DWORD64 address = reinterpret_cast<DWORD64>(frames[i]);
        SYMBOL_INFO* symbol = reinterpret_cast<SYMBOL_INFO*>(symbol_buffer);
        std::memset(symbol_buffer, 0, sizeof(symbol_buffer));
        symbol->SizeOfStruct = sizeof(SYMBOL_INFO);
        symbol->MaxNameLen = 255;
        DWORD64 displacement = 0;
        IMAGEHLP_LINE64 line{};
        line.SizeOfStruct = sizeof(line);
        DWORD line_displacement = 0;
        char module_name[MAX_PATH] = "?";
        HMODULE module = nullptr;
        DWORD64 offset_in_module = address;
        if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                               reinterpret_cast<LPCSTR>(address), &module)) {
            offset_in_module = address - reinterpret_cast<DWORD64>(module);   // dohledatelne v archivovanem .pdb
            char full[MAX_PATH];
            if (GetModuleFileNameA(module, full, MAX_PATH)) {
                const char* slash = std::strrchr(full, '\\');
                std::snprintf(module_name, sizeof(module_name), "%s", slash ? slash + 1 : full);
            }
        }
        if (SymFromAddr(process, address, &displacement, symbol)) {
            if (SymGetLineFromAddr64(process, address, &line_displacement, &line)) {
                out.printf("  #%02u %s!%s+0x%llx  (%s:%lu)\r\n", i, module_name, symbol->Name,
                           static_cast<unsigned long long>(displacement), line.FileName, line.LineNumber);
            } else {
                out.printf("  #%02u %s!%s+0x%llx\r\n", i, module_name, symbol->Name,
                           static_cast<unsigned long long>(displacement));
            }
        } else {
            out.printf("  #%02u %s+0x%llx\r\n", i, module_name, static_cast<unsigned long long>(offset_in_module));
        }
    }
}

void writeMinidump(const char* base, EXCEPTION_POINTERS* exception) {
    Out dump = openOut(base, ".dmp", nullptr, 0);
    if (!dump.ok()) return;
    MINIDUMP_EXCEPTION_INFORMATION info{};
    info.ThreadId = GetCurrentThreadId();
    info.ExceptionPointers = exception;
    info.ClientPointers = FALSE;
    MiniDumpWriteDump(GetCurrentProcess(), GetCurrentProcessId(), dump.handle,
                      static_cast<MINIDUMP_TYPE>(MiniDumpWithThreadInfo | MiniDumpWithIndirectlyReferencedMemory),
                      exception ? &info : nullptr, nullptr, nullptr);
    dump.close();
}
#else
void writeStack(Out& out) {
#  if defined(ITHACA_CRASH_HAS_BACKTRACE)
    void* frames[64];
    const int count = backtrace(frames, 64);
    backtrace_symbols_fd(frames, count, out.fd);   // zapisuje primo do souboru, bez alokace
#  else
    // Android pod API 33: bionic nema backtrace(); zasobnik zapise systemovy tombstone (debuggerd)
    static const char kNoStack[] = "stack: nedostupny (Android API < 33, viz tombstone)\n";
    out.write(kNoStack, sizeof(kNoStack) - 1);
#  endif
}
#endif

void blackBoxToFile(const char* text, size_t size, void* user) { static_cast<Out*>(user)->write(text, size); }

// Hlavni zapis zpravy. `exception` = ukazatele vyjimky (jen Windows SEH), jinak nullptr.
// Vraci true, kdyz se zpravu podarilo otevrit; cestu ulozi do path_out (smi byt nullptr).
bool writeReport(const char* reason, void* exception, char* path_out = nullptr, size_t path_size = 0) {
    char base[160];
    makeReportBaseName(base, sizeof(base));
    char path[1300] = "";
    Out out = openOut(base, ".txt", path, sizeof(path));
    if (path_out) std::snprintf(path_out, path_size, "%s", out.ok() ? path : "");
#if defined(_WIN32)
    const char* newline = "\r\n";
#else
    const char* newline = "\n";
#endif
    out.printf("%s %s - necekany konec (crash)%s", g_app, g_version, newline);
    out.printf("duvod: %s%s%s", reason, newline, newline);
    out.printf("zasobnik:%s", newline);
#if defined(_WIN32)
    EXCEPTION_POINTERS* pointers = static_cast<EXCEPTION_POINTERS*>(exception);
    writeStack(out, pointers ? pointers->ContextRecord : nullptr);
#else
    (void)exception;
    if (out.ok()) writeStack(out);
#endif
    out.printf("%sposledni zaznamy logu (cerna skrinka, vsechny urovne):%s", newline, newline);
    if (g_black_box) g_black_box(&blackBoxToFile, &out);
    const bool opened = out.ok();
    out.close();
#if defined(_WIN32)
    writeMinidump(base, pointers);
#endif
    return opened;
}

// true jen pro prvni pad; dalsi (pad behem zapisu zpravy) se ignoruji.
bool enterCrash() { return !g_in_crash.exchange(true); }

// -- Obsluhy ------------------------------------------------------------------------------------

[[noreturn]] void onTerminate() {
    if (enterCrash()) {
        char reason[512] = "std::terminate";
        if (std::exception_ptr pending = std::current_exception()) {
            // Jedine misto v knihovne, kde se chyta vyjimka: zjistuje se text neosetrene vyjimky
            // pro zpravu o padu.
            try {
                std::rethrow_exception(pending);
            } catch (const std::exception& e) {
                std::snprintf(reason, sizeof(reason), "std::terminate - neosetrena vyjimka: %s", e.what());
            } catch (...) {
                std::snprintf(reason, sizeof(reason), "std::terminate - neosetrena vyjimka neznameho typu");
            }
        } else {
            std::snprintf(reason, sizeof(reason),
                          "std::terminate bez vyjimky (napr. prirazeni do / zniceni bezici std::thread)");
        }
        writeReport(reason, nullptr);
    }
    std::_Exit(3);
}

#if defined(_WIN32)
LONG WINAPI onSehException(EXCEPTION_POINTERS* pointers) {
    if (enterCrash()) {
        char reason[256];
        const DWORD code = pointers && pointers->ExceptionRecord ? pointers->ExceptionRecord->ExceptionCode : 0;
        const char* name = "SEH vyjimka";
        if (code == EXCEPTION_ACCESS_VIOLATION) name = "pristup do neplatne pameti";
        else if (code == EXCEPTION_STACK_OVERFLOW) name = "preteceni zasobniku";
        else if (code == EXCEPTION_INT_DIVIDE_BY_ZERO) name = "celociselne deleni nulou";
        else if (code == EXCEPTION_ILLEGAL_INSTRUCTION) name = "neplatna instrukce";
        else if (code == EXCEPTION_ARRAY_BOUNDS_EXCEEDED) name = "mimo meze pole";
        std::snprintf(reason, sizeof(reason), "%s (kod 0x%08lX, adresa %p)", name, static_cast<unsigned long>(code),
                      pointers && pointers->ExceptionRecord ? pointers->ExceptionRecord->ExceptionAddress : nullptr);
        writeReport(reason, pointers);
    }
    return EXCEPTION_EXECUTE_HANDLER;   // ukoncit proces
}

void onAbortSignal(int) {
    if (enterCrash()) writeReport("abort()", nullptr);
    std::_Exit(3);
}

void onPureCall() {
    if (enterCrash()) writeReport("volani ciste virtualni funkce (pure virtual call)", nullptr);
    std::_Exit(3);
}

void onInvalidParameter(const wchar_t*, const wchar_t*, const wchar_t*, unsigned int, uintptr_t) {
    if (enterCrash()) writeReport("neplatny parametr funkce C runtime", nullptr);
    std::_Exit(3);
}
#else
void onSignal(int signal_number, siginfo_t* info, void* context) {
    (void)context;
    if (enterCrash()) {
        const char* name = "signal";
        if (signal_number == SIGSEGV) name = "SIGSEGV (pristup do neplatne pameti)";
        else if (signal_number == SIGBUS) name = "SIGBUS";
        else if (signal_number == SIGILL) name = "SIGILL (neplatna instrukce)";
        else if (signal_number == SIGFPE) name = "SIGFPE (aritmeticka chyba)";
        else if (signal_number == SIGABRT) name = "SIGABRT (abort)";
        char reason[160];
        std::snprintf(reason, sizeof(reason), "%s, adresa %p", name, info ? info->si_addr : nullptr);
        writeReport(reason, nullptr);
    }
    // Vratit vychozi chovani a signal zopakovat: proces skonci stejne, jako by obsluha nebyla.
    std::signal(signal_number, SIG_DFL);
    raise(signal_number);
}
#endif

// -- Sprava zprav (mimo pad) --------------------------------------------------------------------

// Predpona jmen zprav teto aplikace: "<app>.crash-".
std::string reportPrefix() { return std::string(g_app) + ".crash-"; }

// Je soubor zprava o padu TETO aplikace (<app>.crash-*.txt)?
bool isOwnReport(const fs::path& path) {
    const std::string name = util::u8str(path.filename());
    return name.rfind(reportPrefix(), 0) == 0 && path.extension() == ".txt";
}

// Ponecha poslednich `keep` zprav teto aplikace (.txt i .dmp), starsi smaze.
void pruneReports(int keep) {
    std::error_code ec;
    std::vector<fs::path> reports;
    for (fs::directory_iterator it(g_dir, ec), end; !ec && it != end; it.increment(ec)) {
        if (isOwnReport(it->path())) reports.push_back(it->path());
    }
    std::sort(reports.begin(), reports.end());   // jmeno nese datum a cas -> abecedne = chronologicky
    for (size_t i = 0; i + static_cast<size_t>(keep) < reports.size(); ++i) {
        fs::remove(reports[i], ec);
        fs::path dump = reports[i];
        dump.replace_extension(".dmp");
        fs::remove(dump, ec);
    }
}

// Nejnovejsi zprava teto aplikace, ktera neni starsi nez `since`.
std::string newestReportSince(fs::file_time_type since) {
    std::error_code ec;
    fs::path best;
    fs::file_time_type best_time{};
    for (fs::directory_iterator it(g_dir, ec), end; !ec && it != end; it.increment(ec)) {
        if (!isOwnReport(it->path())) continue;
        std::error_code time_ec;
        const fs::file_time_type time = fs::last_write_time(it->path(), time_ec);
        if (time_ec || time < since) continue;
        if (best.empty() || time > best_time) {
            best = it->path();
            best_time = time;
        }
    }
    return best.empty() ? std::string() : util::u8str(best);
}

}  // namespace

Result<PreviousRun> install(const Options& options) {
    if (!util::isValidAppId(options.app)) {
        return makeError(ErrorCode::InvalidArgument, "crash handler: application id is missing or invalid: '" + options.app + "'");
    }

    PreviousRun previous;
    std::snprintf(g_app, sizeof(g_app), "%s", options.app.c_str());
    std::snprintf(g_version, sizeof(g_version), "%s", options.version.empty() ? "?" : options.version.c_str());
    g_black_box = options.black_box;
    g_in_crash.store(false);
    g_has_dir = false;
    g_dir.clear();
    g_marker.clear();

    if (!options.dir.empty()) {
        g_dir = util::u8path(options.dir);
        std::error_code ec;
        fs::create_directories(g_dir, ec);
        if (ec) return makeError(ErrorCode::Io, "crash handler: cannot create " + options.dir + ": " + ec.message());
#if defined(_WIN32)
        wcsncpy_s(g_dir_w, g_dir.wstring().c_str(), _TRUNCATE);
#else
        std::snprintf(g_dir_c, sizeof(g_dir_c), "%s", options.dir.c_str());
#endif
        g_has_dir = true;

        // Znacka behu: zustala-li z minula, predchozi beh teto aplikace nedobehl.
        g_marker = g_dir / util::u8path(options.app + ".running");
        if (fs::exists(g_marker, ec)) {
            previous.unclean = true;
            std::error_code time_ec;
            const fs::file_time_type since = fs::last_write_time(g_marker, time_ec);
            previous.report = newestReportSince(time_ec ? fs::file_time_type{} : since);
        }
        {
            std::FILE* file = nullptr;
#if defined(_WIN32)
            _wfopen_s(&file, g_marker.wstring().c_str(), L"wb");
#else
            file = std::fopen(g_marker.c_str(), "wb");
#endif
            if (file) {
                std::fputs(g_version, file);
                std::fclose(file);
            }
        }
        // Kazdy radny konec (return z main, exit) znacku smaze; pad (terminate, signal, _Exit)
        // funkce registrovane pres atexit nespousti -> znacka zustane a priste se ohlasi.
        static bool atexit_registered = false;
        if (!atexit_registered) {
            std::atexit([] { markCleanExit(); });
            atexit_registered = true;
        }
        pruneReports(kKeepReports);
    }

    std::set_terminate(&onTerminate);
#if defined(_WIN32)
    SymSetOptions(SYMOPT_UNDNAME | SYMOPT_DEFERRED_LOADS | SYMOPT_LOAD_LINES);
    SymInitialize(GetCurrentProcess(), nullptr, TRUE);   // symboly (.pdb vedle .exe)
    SetUnhandledExceptionFilter(&onSehException);
    _set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
    std::signal(SIGABRT, &onAbortSignal);
    _set_purecall_handler(&onPureCall);
    _set_invalid_parameter_handler(&onInvalidParameter);
#else
    // Vlastni zasobnik pro obsluhu signalu: preteceni zasobniku by jinak obsluhu znemoznilo.
    static char alternate_stack[64 * 1024];
    stack_t stack{};
    stack.ss_sp = alternate_stack;
    stack.ss_size = sizeof(alternate_stack);
    sigaltstack(&stack, nullptr);
    struct sigaction action {};
    action.sa_sigaction = &onSignal;
    action.sa_flags = SA_SIGINFO | SA_ONSTACK;
    sigemptyset(&action.sa_mask);
    for (const int signal_number : {SIGSEGV, SIGBUS, SIGILL, SIGFPE, SIGABRT}) {
        sigaction(signal_number, &action, nullptr);
    }
#endif
    return previous;
}

void markCleanExit() {
    if (g_marker.empty()) return;
    std::error_code ec;
    fs::remove(g_marker, ec);
}

std::string writeTestReport(const char* reason) {
    char path[1300] = "";
    const bool written = writeReport(reason ? reason : "test", nullptr, path, sizeof(path));
    return written ? std::string(path) : std::string();
}

}  // namespace ithaca::crash
