// @component examples
// @purpose   Radkovy program apssh: cely prubeh zarizeni proti skutecnemu relay nad fasadou apssh_device - stav, registrace, pridani a schvaleni zarizeni, seznam, prejmenovani, odvolani, spojeni s merenim, naslouchani (echo) a prikaz na jinem zarizeni (exec).
// @depends   core, crypto, apssh_secure, apssh_device, apssh_identity, apssh_access
// @thread    main
//
// Pouziti:
//   apssh [volby] <prikaz> [argumenty]
//
// Prikazy:
//   status                         profil, ucet, pripnuty klic sluzby a (je-li zadan relay) stav spojeni
//   register <e-mail>              zalozi ucet (prvni zarizeni); kod z telefonu se cte z klavesnice
//   device-add <e-mail>            prida toto zarizeni k uctu; kod z telefonu a potvrzeni parovaciho kodu z klavesnice
//   approve                        ceka na zadost jineho zarizeni a po potvrzeni parovaciho kodu ji schvali
//   devices                        zarizeni uctu a jejich stav
//   rename <zarizeni> <jmeno>      nove jmeno zarizeni v uctu
//   revoke <zarizeni>              odvola zarizeni z uctu (pta se na potvrzeni)
//   connect <zarizeni> --size N    posle N bajtu, ceka je zpet (protejsek: apssh listen) a zmeri prenos
//   connect <zarizeni> --send <soubor>   totez s obsahem souboru
//   connect <zarizeni> --echo      radky z klavesnice posila protejsku a vypisuje, co se vratilo
//   listen                         prijima relace jinych zarizeni uctu a vraci jim, co poslou (echo)
//   listen --allow-exec            navic prijima vzdalene prikazy (apssh exec); bez volby je odmita
//   exec <zarizeni> -- <prikaz>    vykona prikaz na zarizeni uctu (protejsek: apssh listen --allow-exec);
//                                  vystup prikazu jde na stdout / stderr, navratovy kod je kod prikazu
//   reset-account                  smaze ucet z profilu (identita zarizeni zustava; pta se na potvrzeni)
//   forget-service-key             zapomene pripnuty klic sluzby relay (jen profil bez uctu)
//
// Volby:
//   --profile <slozka>   slozka profilu (jinak promenna ITHACA_CONFIG_DIR, jinak vychozi slozka uzivatele)
//   --relay <jmeno>      adresa relay, napr. relay.example.org nebo relay.example.org:8443; ulozi se do profilu
//   --realm <realm>      realm (vychozi "apssh"); ulozi se do profilu
//   --name <jmeno>       jmeno tohoto zarizeni (jen dokud nema ucet); ulozi se do profilu
//   --timeout <s>        mez jednoho kroku se siti (vychozi 30)
//   --wait <s>           jak dlouho approve / listen cekaji na zadost (vychozi: approve 600, listen bez meze)
//   --once               listen: skonci po prvni relaci
//   --yes                revoke / reset-account: neptat se na potvrzeni
//   --allow-exec         listen: povoli vzdalene prikazy (vychozi: zakazano)
//   --end-access         exec: po prikazu zrusi na cili povoleni tohoto zarizeni (priste znovu heslo)
//
// <zarizeni> = jmeno zarizeni ze seznamu, nebo zacatek jeho device_id (aspon 6 znaku hex).
// Kody z telefonu a potvrzeni se ctou ze standardniho vstupu - nikdy z argumentu - a nikam se
// nezapisuji. Log protokolu: <profil>/apssh.log.
// Navratovy kod: 0 = hotovo, 1 = operace selhala nebo byla odmitnuta, 2 = spatne argumenty,
// 3 = spojeni s relay, 4 = profil, 5 = vyprsel cas.
//
// exec: prikaz vykona shell uctu, pod kterym na cili bezi `apssh listen` (Windows PowerShell, jinde
// shell uctu). Cil chce pri prvnim prikazu HESLO TOHO UCTU; pak ma toto zarizeni povoleni, dokud na
// cili bezi `apssh listen` (nebo do --end-access). Heslo se cte z klavesnice bez zobrazeni (neni-li
// vstup klavesnice, jako prvni radek standardniho vstupu) - nikdy z argumentu ani z promenne
// prostredi - a nikam se neuklada. Tri spatna hesla = 15 minut blokace. Navratovy kod exec:
// kod prikazu na cili; 255 = prikaz se nevykonal (spojeni, heslo, zakaz na cili); 2 = spatne argumenty.
// Jen pro testy: promenna APSSH_TEST_ROOT_FILE = soubor s korenovym certifikatem, kteremu se veri
// misto uloziste systemu (program na to upozorni na chybovem vystupu).
#include <ithaca/apssh/device/device.h>
#include <ithaca/apssh/identity/device_list.h>
#include <ithaca/apssh/secure/fingerprint.h>
#include <ithaca/core/result.h>
#include <ithaca/crypto/secret_bytes.h>
#include <ithaca/crypto/tls.h>
#if defined(ITHACA_APSSH_WITH_SSH)
#  include <ithaca/apssh/access/remote_access.h>
#endif

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <iterator>
#include <memory>
#include <optional>
#include <string>
#include <thread>
#include <variant>
#include <vector>

#if defined(_WIN32)
#  include <fcntl.h>
#  include <io.h>
#  include <windows.h>
#else
#  include <termios.h>
#  include <unistd.h>
#endif

using namespace ithaca;
using namespace ithaca::apssh;

namespace {

constexpr int kExitOk = 0;
constexpr int kExitFailed = 1;
constexpr int kExitUsage = 2;
constexpr int kExitConnection = 3;
constexpr int kExitProfile = 4;
constexpr int kExitTimeout = 5;
constexpr int kExitExecFailed = 255;   // exec: prikaz se nevykonal (jako ssh)

constexpr const char* kApplication = "apsshtest";
constexpr const char* kRemoteApplication = "apssh";   // relace vzdaleneho pristupu (access::kApplication)
constexpr size_t kSendChunk = 64 * 1024;

using Clock = std::chrono::steady_clock;

struct Arguments {
    std::string              profile;
    std::string              relay;
    std::string              realm;
    std::string              name;
    int                      timeout_s = 30;
    int                      wait_s = -1;      // -1 = vychozi podle prikazu
    bool                     once = false;
    bool                     yes = false;
    bool                     echo = false;
    bool                     allow_exec = false;
    bool                     end_access = false;
    std::string              remote_command;   // exec: vse za "--"
    std::string              send_file;
    long long                size = -1;
    std::string              command;
    std::vector<std::string> positional;
};

int usage(const char* problem = nullptr) {
    if (problem != nullptr) std::fprintf(stderr, "chyba: %s\n", problem);
    std::fprintf(stderr,
                 "pouziti: apssh [--profile <slozka>] [--relay <jmeno>] [--realm <realm>] [--name <jmeno>]\n"
                 "              [--timeout <s>] [--wait <s>] <prikaz> [argumenty]\n"
                 "prikazy:\n"
                 "  status                          profil, ucet a stav spojeni\n"
                 "  register <e-mail>               zalozi ucet (prvni zarizeni)\n"
                 "  device-add <e-mail>             prida toto zarizeni k uctu\n"
                 "  approve                         schvali zadost jineho zarizeni\n"
                 "  devices                         zarizeni uctu\n"
                 "  rename <zarizeni> <jmeno>       nove jmeno zarizeni\n"
                 "  revoke <zarizeni> [--yes]       odvola zarizeni z uctu\n"
                 "  connect <zarizeni> --size N | --send <soubor> | --echo\n"
                 "  listen [--once] [--allow-exec]  prijima relace a vraci data (echo); s --allow-exec i prikazy\n"
                 "  exec <zarizeni> [--end-access] -- <prikaz>   vykona prikaz na zarizeni uctu\n"
                 "  reset-account [--yes]           smaze ucet z profilu\n"
                 "  forget-service-key              zapomene pripnuty klic sluzby relay\n");
    return kExitUsage;
}

bool parseNumber(const std::string& text, long long& out) {
    if (text.empty() || text.size() > 15) return false;
    long long value = 0;
    for (const char c : text) {
        if (c < '0' || c > '9') return false;
        value = value * 10 + (c - '0');
    }
    out = value;
    return true;
}

// false = spatne argumenty (problem je vypsany).
bool parseArguments(int argc, char** argv, Arguments& out) {
    for (int index = 1; index < argc; ++index) {
        const std::string argument = argv[index];
        const auto value = [&](std::string& target) {
            if (index + 1 >= argc) return false;
            target = argv[++index];
            return true;
        };
        const auto number = [&](long long& target) {
            std::string text;
            return value(text) && parseNumber(text, target);
        };
        long long parsed = 0;
        bool      ok = true;
        if (argument == "--" && out.command == "exec") {
            // Vse za "--" je prikaz pro cil (slova spojena mezerou, jako u ssh).
            for (++index; index < argc; ++index) {
                if (!out.remote_command.empty()) out.remote_command += ' ';
                out.remote_command += argv[index];
            }
            break;
        }
        if (argument == "--profile") ok = value(out.profile);
        else if (argument == "--relay") ok = value(out.relay);
        else if (argument == "--realm") ok = value(out.realm);
        else if (argument == "--name") ok = value(out.name);
        else if (argument == "--send") ok = value(out.send_file);
        else if (argument == "--timeout") { ok = number(parsed) && parsed > 0 && parsed <= 86400; out.timeout_s = static_cast<int>(parsed); }
        else if (argument == "--wait") { ok = number(parsed) && parsed <= 86400 * 30; out.wait_s = static_cast<int>(parsed); }
        else if (argument == "--size") { ok = number(parsed) && parsed > 0; out.size = parsed; }
        else if (argument == "--once") out.once = true;
        else if (argument == "--yes") out.yes = true;
        else if (argument == "--echo") out.echo = true;
        else if (argument == "--allow-exec") out.allow_exec = true;
        else if (argument == "--end-access") out.end_access = true;
        else if (argument.rfind("--", 0) == 0) ok = false;
        else if (out.command.empty()) out.command = argument;
        else out.positional.push_back(argument);
        if (!ok) {
            usage(("spatna volba nebo jeji hodnota: " + argument).c_str());
            return false;
        }
    }
    if (out.command.empty()) {
        usage();
        return false;
    }
    return true;
}

// ---- Vstup z klavesnice ------------------------------------------------------------------------------

// Radek ze standardniho vstupu bez koncovych mezer; nullopt = vstup skoncil.
std::optional<std::string> readLine(const char* prompt) {
    std::printf("%s", prompt);
    std::fflush(stdout);
    std::string line;
    if (!std::getline(std::cin, line)) return std::nullopt;
    while (!line.empty() && (line.back() == '\r' || line.back() == ' ' || line.back() == '\t')) line.pop_back();
    return line;
}

// Heslo bez zobrazeni: z klavesnice (konzole / terminal), jinak radek standardniho vstupu.
// Vyzva jde na chybovy vystup (standardni vystup patri vystupu prikazu). nullopt = zadne heslo.
std::optional<crypto::SecretBytes> readPassword(const std::string& prompt) {
    std::fprintf(stderr, "%s", prompt.c_str());
    std::fflush(stderr);
#if defined(_WIN32)
    const HANDLE input = GetStdHandle(STD_INPUT_HANDLE);
    DWORD        mode = 0;
    if (input != INVALID_HANDLE_VALUE && GetConsoleMode(input, &mode) != 0) {
        wchar_t wide[512];
        DWORD   count = 0;
        SetConsoleMode(input, (mode & ~static_cast<DWORD>(ENABLE_ECHO_INPUT)) | ENABLE_LINE_INPUT | ENABLE_PROCESSED_INPUT);
        const BOOL read = ReadConsoleW(input, wide, 511, &count, nullptr);
        SetConsoleMode(input, mode);
        std::fprintf(stderr, "\n");
        if (read == 0) {
            crypto::secureZero(wide, sizeof(wide));
            return std::nullopt;
        }
        while (count > 0 && (wide[count - 1] == L'\r' || wide[count - 1] == L'\n')) --count;
        const int size = count == 0 ? 0 : WideCharToMultiByte(CP_UTF8, 0, wide, static_cast<int>(count), nullptr, 0, nullptr, nullptr);
        crypto::SecretBytes password(static_cast<size_t>(size));
        if (size > 0) WideCharToMultiByte(CP_UTF8, 0, wide, static_cast<int>(count), reinterpret_cast<char*>(password.data()), size, nullptr, nullptr);
        crypto::secureZero(wide, sizeof(wide));
        return password;
    }
#else
    termios   saved{};
    const bool terminal = isatty(STDIN_FILENO) != 0 && tcgetattr(STDIN_FILENO, &saved) == 0;
    if (terminal) {
        termios quiet = saved;
        quiet.c_lflag &= ~static_cast<tcflag_t>(ECHO);
        tcsetattr(STDIN_FILENO, TCSAFLUSH, &quiet);
    }
#endif
    std::string line;
    const bool  got = static_cast<bool>(std::getline(std::cin, line));
#if !defined(_WIN32)
    if (terminal) {
        tcsetattr(STDIN_FILENO, TCSAFLUSH, &saved);
        std::fprintf(stderr, "\n");
    }
#endif
    while (!line.empty() && (line.back() == '\r' || line.back() == '\n')) line.pop_back();
    std::optional<crypto::SecretBytes> password;
    if (got) password.emplace(crypto::ByteView(reinterpret_cast<const uint8_t*>(line.data()), line.size()));
    crypto::secureZero(line.data(), line.size());
    return password;
}

bool confirm(const char* question) {
    const std::optional<std::string> answer = readLine(question);
    return answer.has_value() && (*answer == "a" || *answer == "A" || *answer == "ano" || *answer == "y" || *answer == "yes");
}

// ---- Vypis -------------------------------------------------------------------------------------------

std::string hexOf(const uint8_t* data, size_t size) {
    static const char* const kDigits = "0123456789abcdef";
    std::string out;
    for (size_t index = 0; index < size; ++index) {
        out += kDigits[data[index] >> 4];
        out += kDigits[data[index] & 15];
    }
    return out;
}
template <size_t N>
std::string hexOf(const std::array<uint8_t, N>& bytes) { return hexOf(bytes.data(), N); }

// Kod ve skupinach, kazdy radek odsazeny.
void printCode(const secure::Fingerprint& code) {
    const std::string display = secure::fingerprintDisplay(code);
    size_t start = 0;
    while (start <= display.size()) {
        const size_t end = display.find('\n', start);
        std::printf("    %s\n", display.substr(start, end == std::string::npos ? std::string::npos : end - start).c_str());
        if (end == std::string::npos) break;
        start = end + 1;
    }
}

int exitCodeOf(const Status& status, int fallback) {
    switch (status.code) {
        case ErrorCode::Timeout: return kExitTimeout;
        case ErrorCode::Busy:
        case ErrorCode::Format:
        case ErrorCode::Unsupported: return fallback;
        default: return fallback;
    }
}

int report(const char* what, const Status& status, int exit_code) {
    std::fprintf(stderr, "chyba: %s: %s\n", what, errorText(status).c_str());
    return exitCodeOf(status, exit_code);
}

const char* linkText(connection::ControlConnection::LinkPhase phase) {
    switch (phase) {
        case connection::ControlConnection::LinkPhase::Connecting: return "navazuje se";
        case connection::ControlConnection::LinkPhase::Open:       return "otevrene";
        case connection::ControlConnection::LinkPhase::Waiting:    return "ceka na dalsi pokus";
        case connection::ControlConnection::LinkPhase::Stopped:    return "zastavene";
    }
    return "zastavene";
}

// ---- Spolecne kroky ----------------------------------------------------------------------------------

struct Program {
    Arguments                       arguments;
    std::unique_ptr<device::Device> device;

    int timeoutMs() const { return arguments.timeout_s * 1000; }

    // Otevre profil a ulozi volby z radky. 0 = v poradku.
    int open() {
        device::Device::Options options;
        options.directory = arguments.profile;
        options.log_to_profile = true;
        const char* test_root = std::getenv("APSSH_TEST_ROOT_FILE");   // NOLINT(concurrency-mt-unsafe)
        if (test_root != nullptr && test_root[0] != '\0') {
            std::ifstream file(test_root, std::ios::binary);
            const std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
            Result<crypto::TlsTrust> trust = crypto::TlsTrust::testRoot(bytes);
            if (!trust.ok()) return report("APSSH_TEST_ROOT_FILE", trust.error(), kExitUsage);
            options.transport.trust = trust.take();
            std::fprintf(stderr, "POZOR: APSSH_TEST_ROOT_FILE - certifikat relay se overuje testovacim korenem, ne ulozistem systemu\n");
        }
        Result<std::unique_ptr<device::Device>> opened = device::Device::open(std::move(options));
        if (!opened.ok()) return report("profil nejde otevrit", opened.error(), kExitProfile);
        device = opened.take();
        const device::DeviceStatus status = device->status();
        const std::pair<const char*, const std::string*> settings[] = {
            {"relay", &arguments.relay}, {"realm", &arguments.realm}, {"name", &arguments.name}};
        for (const auto& [key, value] : settings) {
            if (value->empty()) continue;
            const std::string current = std::string(key) == "relay"   ? status.settings.relay
                                        : std::string(key) == "realm" ? status.settings.realm
                                                                      : status.settings.name;
            if (current == *value) continue;
            const Status stored = device->setSetting(key, *value);
            if (!stored.ok()) return report((std::string("volba --") + key).c_str(), stored, kExitUsage);
        }
        return kExitOk;
    }

    // Pripoji se k relay a pocka na vyrizene hello. 0 = v poradku.
    int connect() {
        const Status started = device->connect();
        if (!started.ok()) {
            if (started.code == ErrorCode::VerificationFailed) {
                std::fprintf(stderr, "chyba: relay se neprokazal ocekavanym klicem nebo certifikatem - spojeni bylo odmitnuto\n");
            }
            return report("spojeni s relay", started, started.code == ErrorCode::InvalidArgument ? kExitUsage : kExitConnection);
        }
        const Status ready = device->waitConnected(timeoutMs());
        if (!ready.ok()) return report("spojeni s relay", ready, kExitConnection);
        return kExitOk;
    }

    // Cte udalosti, dokud `handler` nevrati navratovy kod. Hlida konec spojeni, chybu ulozeni a
    // casovou mez (`limit_ms` < 0 = bez meze). Udalost OperationFailed, kterou handler nevyridi, je chyba.
    template <typename Handler>
    int pump(int limit_ms, Handler&& handler) {
        const Clock::time_point deadline = Clock::now() + std::chrono::milliseconds(limit_ms < 0 ? 0 : limit_ms);
        for (;;) {
            int wait_ms = 500;
            if (limit_ms >= 0) {
                const auto left = std::chrono::duration_cast<std::chrono::milliseconds>(deadline - Clock::now()).count();
                if (left <= 0) {
                    std::fprintf(stderr, "chyba: vyprsel cas\n");
                    return kExitTimeout;
                }
                wait_ms = static_cast<int>(left < 500 ? left : 500);
            }
            for (const device::Event& event : device->waitEvents(wait_ms)) {
                const std::optional<int> handled = handler(event);
                if (handled.has_value()) return *handled;
                if (const auto* failed = std::get_if<device::OperationFailed>(&event)) {
                    std::fprintf(stderr, "chyba: relay odmitl operaci %s: %s", failed->operation.c_str(), failed->error.c_str());
                    if (failed->retry_after != 0) std::fprintf(stderr, " (zkuste znovu za %u s)", failed->retry_after);
                    std::fprintf(stderr, "\n");
                    return kExitFailed;
                }
                if (const auto* storage = std::get_if<device::StorageFailed>(&event)) {
                    std::fprintf(stderr, "chyba: zmenu nejde ulozit do profilu (%s): %s\n", storage->what.c_str(), storage->detail.c_str());
                    return kExitProfile;
                }
                if (std::holds_alternative<device::AccountLost>(event)) {
                    std::fprintf(stderr, "relay toto zarizeni v uctu nezna (bylo odvolano nebo byl ucet zalozen znovu)\n");
                }
                if (const auto* changed = std::get_if<device::ConnectionChanged>(&event)) {
                    if (changed->link == connection::ControlConnection::LinkPhase::Stopped) {
                        std::fprintf(stderr, "chyba: spojeni s relay skoncilo (%s)\n", control::closeReasonName(changed->close_reason));
                        return kExitConnection;
                    }
                }
            }
        }
    }

    // Najde zarizeni uctu podle jmena nebo zacatku device_id.
    std::optional<device::DeviceRecord> findDevice(const std::string& text) {
        const std::vector<device::DeviceRecord> devices = device->devices();
        std::vector<device::DeviceRecord> matches;
        for (const device::DeviceRecord& record : devices) {
            if (record.name == text) return record;
            if (text.size() >= 6 && hexOf(record.device_id).rfind(text, 0) == 0) matches.push_back(record);
        }
        if (matches.size() == 1) return matches.front();
        std::fprintf(stderr, matches.empty() ? "chyba: zarizeni '%s' v uctu neni (viz apssh devices)\n"
                                             : "chyba: zacatek '%s' odpovida vice zarizenim\n",
                     text.c_str());
        return std::nullopt;
    }

    int requireAccount() {
        if (device->status().registration == profile::RegistrationState::Registered) return kExitOk;
        std::fprintf(stderr, "chyba: toto zarizeni nema ucet (apssh register nebo apssh device-add)\n");
        return kExitFailed;
    }

    int status();
    int registerAccount();
    int deviceAdd();
    int approve();
    int devices();
    int changeList(bool revoke);
    int connectTo();
    int listen();
    int exec();
    int resetAccount();
    int forgetServiceKey();
};

void printDevices(const std::vector<device::DeviceRecord>& devices) {
    for (const device::DeviceRecord& record : devices) {
        const char* state = !record.status_known && !record.this_device ? "?" : (record.online ? "online" : "offline");
        std::printf("  %-32s %-8s %s  %s%s\n", record.name.c_str(), identity::deviceClassName(record.device_class),
                    hexOf(record.device_id).substr(0, 12).c_str(), state, record.this_device ? "  (toto zarizeni)" : "");
    }
}

int Program::status() {
    const device::DeviceStatus before = device->status();
    std::printf("profil:        %s\n", before.directory.c_str());
    std::printf("verze:         %s\n", before.version.c_str());
    std::printf("zarizeni:      %s (%s, %s)\n", before.settings.name.c_str(), identity::deviceClassName(before.settings.device_class),
                control::deviceRoleName(before.settings.role));
    std::printf("device_id:     %s\n", hexOf(before.device_id).c_str());
    std::printf("klice:         %s\n", before.key_store.c_str());
    std::printf("relay:         %s (realm %s)\n", before.settings.relay.empty() ? "(nezadan)" : before.settings.relay.c_str(),
                before.settings.realm.c_str());
    if (before.service_pin.has_value()) {
        std::printf("klic sluzby:   pripnuty pro %s, otisk:\n", before.service_pin->relay.c_str());
        printCode(before.service_pin->fingerprint);
    } else {
        std::printf("klic sluzby:   zatim nepripnuty\n");
    }
    std::printf("ucet:          %s", profile::registrationStateName(before.registration));
    if (!before.user_id.empty()) std::printf(" (%s, seznam verze %u, zarizeni %zu)", before.user_id.c_str(), before.device_list_version, before.device_count);
    std::printf("\n");
    if (before.safety_code.has_value()) {
        std::printf("otisk uctu:\n");
        printCode(*before.safety_code);
    }
    if (before.settings.relay.empty()) return kExitOk;
    const int connected = connect();
    if (connected != kExitOk) return connected;
    const device::DeviceStatus after = device->status();
    std::printf("spojeni:       %s, relay zarizeni %s\n", linkText(after.link),
                after.registration == profile::RegistrationState::Registered ? "zna jako clena uctu" : "nezna (neregistrovane)");
    if (after.pending != device::PendingOperation::None) std::printf("rozpracovano:  %s\n", device::pendingOperationName(after.pending));
    return kExitOk;
}

// Zepta se na kod z telefonu; nullopt = vstup skoncil.
std::optional<std::string> askCode() { return readLine("Kod z telefonu (6 cislic): "); }

int Program::registerAccount() {
    if (arguments.positional.size() != 1) return usage("register <e-mail>");
    if (device->status().registration == profile::RegistrationState::Registered) {
        std::fprintf(stderr, "chyba: toto zarizeni uz ucet ma (apssh status)\n");
        return kExitFailed;
    }
    const int connected = connect();
    if (connected != kExitOk) return connected;

    const auto sendCode = [&]() -> std::optional<int> {
        const std::optional<std::string> code = askCode();
        if (!code.has_value()) {
            (void)device->cancelRegistration();
            std::fprintf(stderr, "chyba: kod nebyl zadan, registrace zrusena\n");
            return kExitFailed;
        }
        const Status sent = device->completeRegistration(*code);
        if (!sent.ok()) return report("kod z telefonu", sent, kExitFailed);
        return std::nullopt;
    };

    const device::PendingOperation pending = device->status().pending;
    if (pending == device::PendingOperation::RegistrationWaitingEmail) {
        std::printf("Registrace uz bezi: potvrdte odkaz v e-mailu.\n");
    } else if (pending == device::PendingOperation::RegistrationWaitingCode) {
        std::printf("Registrace uz bezi: e-mail je potvrzeny.\n");
        if (const std::optional<int> failed = sendCode()) return *failed;
    } else {
        const Status started = device->registerAccount(arguments.positional[0]);
        if (!started.ok()) return report("registrace", started, kExitFailed);
    }
    return pump(-1, [&](const device::Event& event) -> std::optional<int> {
        if (const auto* started = std::get_if<device::RegistrationStarted>(&event)) {
            std::printf("Na zadanou adresu odesel e-mail s odkazem. Kod registrace: %s\n"
                        "Stranka z e-mailu musi ukazat stejny kod. Cekam na potvrzeni e-mailu...\n",
                        started->registration_code.c_str());
        } else if (std::holds_alternative<device::RegistrationEmailConfirmed>(event)) {
            std::printf("E-mail je potvrzeny. Pridejte ucet do aplikace v telefonu (kod QR na strance).\n");
            return sendCode();
        } else if (const auto* failed = std::get_if<device::OperationFailed>(&event)) {
            if (failed->operation == "register_confirm" && device->status().pending == device::PendingOperation::RegistrationWaitingCode) {
                std::printf("Kod neprosel (%s). Zkuste to znovu.\n", failed->error.c_str());
                return sendCode();
            }
        } else if (const auto* completed = std::get_if<device::RegistrationCompleted>(&event)) {
            std::printf("Ucet je zalozen: %s\nOtisk uctu (porovnava se pri pridani dalsiho zarizeni):\n", completed->user_id.c_str());
            printCode(completed->safety_code);
            return kExitOk;
        } else if (const auto* ended = std::get_if<device::RegistrationEnded>(&event)) {
            std::fprintf(stderr, "chyba: registrace skoncila bez uctu (%s)\n", ended->reason.c_str());
            return kExitFailed;
        }
        return std::nullopt;
    });
}

int Program::deviceAdd() {
    if (arguments.positional.size() != 1) return usage("device-add <e-mail>");
    if (device->status().registration == profile::RegistrationState::Registered) {
        std::fprintf(stderr, "chyba: toto zarizeni uz ucet ma (apssh status)\n");
        return kExitFailed;
    }
    const int connected = connect();
    if (connected != kExitOk) return connected;

    const auto sendCode = [&]() -> std::optional<int> {
        const std::optional<std::string> code = askCode();
        if (!code.has_value()) {
            std::fprintf(stderr, "chyba: kod nebyl zadan\n");
            return kExitFailed;
        }
        const Status sent = device->confirmDeviceAdd(*code);
        if (!sent.ok()) return report("kod z telefonu", sent, kExitFailed);
        return std::nullopt;
    };
    const auto comparePairingCode = [&](const secure::Fingerprint& code) -> std::optional<int> {
        std::printf("Parovaci kod - musi byt stejny na schvalujicim pocitaci (apssh approve):\n");
        printCode(code);
        if (confirm("Souhlasi kod na obou zarizenich? [a/N]: ")) {
            const Status confirmed = device->confirmPairingCode();
            if (!confirmed.ok()) return report("potvrzeni parovaciho kodu", confirmed, kExitFailed);
            std::printf("Cekam na schvaleni na pocitaci uctu...\n");
            return std::nullopt;
        }
        (void)device->discardDeviceAdd();
        std::fprintf(stderr, "Pridani zruseno: parovaci kod nebyl potvrzen.\n");
        return kExitFailed;
    };

    const device::DeviceStatus current = device->status();
    if (current.pending == device::PendingOperation::DeviceAddWaitingCode) {
        std::printf("Pridani uz bezi.\n");
        if (const std::optional<int> failed = sendCode()) return *failed;
    } else if (current.pending == device::PendingOperation::DeviceAddWaitingPairing && current.pairing_code.has_value()) {
        std::printf("Pridani uz bezi.\n");
        if (const std::optional<int> failed = comparePairingCode(*current.pairing_code)) return *failed;
    } else {
        const Status started = device->requestDeviceAdd(arguments.positional[0]);
        if (!started.ok()) return report("pridani zarizeni", started, kExitFailed);
    }
    bool completed = false;
    return pump(-1, [&](const device::Event& event) -> std::optional<int> {
        if (std::holds_alternative<device::DeviceAddStarted>(event)) {
            std::printf("Zadost je u relay. Na pocitaci uctu spustte: apssh approve\n");
            return sendCode();
        }
        if (const auto* failed = std::get_if<device::OperationFailed>(&event)) {
            if (failed->operation == "device_add_confirm" && device->status().pending == device::PendingOperation::DeviceAddWaitingCode) {
                std::printf("Kod neprosel (%s). Zkuste to znovu.\n", failed->error.c_str());
                return sendCode();
            }
        } else if (const auto* ready = std::get_if<device::PairingCodeReady>(&event)) {
            return comparePairingCode(ready->pairing_code);
        } else if (const auto* done = std::get_if<device::DeviceAddCompleted>(&event)) {
            std::printf("Zarizeni je v uctu %s. Otisk uctu:\n", done->user_id.c_str());
            printCode(done->safety_code);
            completed = true;   // jeste pockat, az relay prijme hello se seznamem
        } else if (const auto* hello = std::get_if<device::Connected>(&event)) {
            if (completed && hello->registered) return kExitOk;
        } else if (const auto* ended = std::get_if<device::DeviceAddEnded>(&event)) {
            std::fprintf(stderr, "chyba: pridani skoncilo bez vysledku (%s)\n", ended->reason.c_str());
            return kExitFailed;
        }
        return std::nullopt;
    });
}

int Program::approve() {
    const int account = requireAccount();
    if (account != kExitOk) return account;
    const int connected = connect();
    if (connected != kExitOk) return connected;
    std::printf("Cekam na zadost o pridani zarizeni...\n");
    const int wait_s = arguments.wait_s < 0 ? 600 : arguments.wait_s;
    std::optional<control::Id16> decided;
    bool                         approved = false;
    return pump(wait_s == 0 ? -1 : wait_s * 1000, [&](const device::Event& event) -> std::optional<int> {
        if (const auto* request = std::get_if<device::DeviceAddRequested>(&event)) {
            if (decided.has_value()) return std::nullopt;
            std::printf("Zarizeni '%s' (%s) z adresy %s zada o pridani do uctu.\n", request->device_name.c_str(),
                        identity::deviceClassName(request->device_class), request->client_address.c_str());
            if (request->replaces_device_id.has_value()) {
                std::printf("POZOR: nahradi zarizeni stejneho jmena (%s).\n", hexOf(*request->replaces_device_id).substr(0, 12).c_str());
            }
            std::printf("Parovaci kod - musi byt stejny na novem zarizeni:\n");
            printCode(request->pairing_code);
            approved = confirm("Souhlasi kod a chcete zarizeni pridat? [a/N]: ");
            const Status sent = approved ? device->approveDeviceAdd(request->pairing_id) : device->rejectDeviceAdd(request->pairing_id);
            if (!sent.ok()) return report("rozhodnuti o zadosti", sent, kExitFailed);
            decided = request->pairing_id;
        } else if (const auto* resolved = std::get_if<device::DeviceAddResolved>(&event)) {
            if (!decided.has_value() || resolved->pairing_id != *decided) {
                std::printf("Zadost byla mezitim vyrizena jinde (%s).\n", resolved->outcome.c_str());
                return std::nullopt;
            }
            std::printf(resolved->outcome == "approved" ? "Zarizeni bylo pridano do uctu.\n" : "Zadost byla odmitnuta.\n");
            return resolved->outcome == "approved" || !approved ? kExitOk : kExitFailed;
        }
        return std::nullopt;
    });
}

int Program::devices() {
    const int account = requireAccount();
    if (account != kExitOk) return account;
    if (device->status().settings.relay.empty() || connect() != kExitOk) {
        std::printf("Zarizeni uctu podle profilu (bez spojeni s relay):\n");
        printDevices(device->devices());
        return device->status().settings.relay.empty() ? kExitOk : kExitConnection;
    }
    // Stav zarizeni posila relay po hello: chvili pockat, az ho bude mit kazde zarizeni seznamu.
    const Clock::time_point deadline = Clock::now() + std::chrono::milliseconds(3000);
    for (;;) {
        const std::vector<device::DeviceRecord> list = device->devices();
        bool complete = true;
        for (const device::DeviceRecord& record : list) complete = complete && (record.status_known || record.this_device);
        if (complete || Clock::now() >= deadline) break;
        (void)device->waitEvents(200);
    }
    const device::DeviceStatus current = device->status();
    std::printf("Ucet %s, seznam verze %u:\n", current.user_id.c_str(), current.device_list_version);
    printDevices(device->devices());
    return kExitOk;
}

int Program::changeList(bool revoke) {
    if (arguments.positional.size() != (revoke ? 1u : 2u)) return usage(revoke ? "revoke <zarizeni>" : "rename <zarizeni> <nove jmeno>");
    const int account = requireAccount();
    if (account != kExitOk) return account;
    const int connected = connect();
    if (connected != kExitOk) return connected;
    const std::optional<device::DeviceRecord> target = findDevice(arguments.positional[0]);
    if (!target.has_value()) return kExitFailed;
    if (revoke && !arguments.yes) {
        std::printf("Zarizeni '%s' (%s) prijde o pristup k uctu.\n", target->name.c_str(), hexOf(target->device_id).substr(0, 12).c_str());
        if (!confirm("Opravdu odvolat? [a/N]: ")) {
            std::fprintf(stderr, "Odvolani zruseno.\n");
            return kExitFailed;
        }
    }
    const Status sent = revoke ? device->revoke(target->device_id) : device->rename(target->device_id, arguments.positional[1]);
    if (!sent.ok()) return report(revoke ? "odvolani" : "prejmenovani", sent, kExitFailed);
    // Novy seznam je podepsany a ulozeny; relay ho prijme s novym hello.
    return pump(timeoutMs(), [&](const device::Event& event) -> std::optional<int> {
        if (std::holds_alternative<device::Connected>(event)) {
            std::printf(revoke ? "Zarizeni '%s' bylo odvolano (seznam verze %u).\n" : "Zarizeni '%s' ma nove jmeno (seznam verze %u).\n",
                        target->name.c_str(), device->status().device_list_version);
            return kExitOk;
        }
        return std::nullopt;
    });
}

// Vzor dat pro mereni: bajt i = (i * 31 + 7) % 251.
std::vector<uint8_t> patternBytes(size_t size) {
    std::vector<uint8_t> data(size);
    for (size_t index = 0; index < size; ++index) data[index] = static_cast<uint8_t>((index * 31 + 7) % 251);
    return data;
}

int Program::connectTo() {
    const int modes = (arguments.echo ? 1 : 0) + (arguments.send_file.empty() ? 0 : 1) + (arguments.size > 0 ? 1 : 0);
    if (arguments.positional.size() != 1 || modes != 1) return usage("connect <zarizeni> --size N | --send <soubor> | --echo");
    const int account = requireAccount();
    if (account != kExitOk) return account;
    std::vector<uint8_t> payload;
    if (!arguments.send_file.empty()) {
        std::ifstream file(arguments.send_file, std::ios::binary);
        if (!file.good()) {
            std::fprintf(stderr, "chyba: soubor '%s' nejde cist\n", arguments.send_file.c_str());
            return kExitUsage;
        }
        payload.assign(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
    } else if (arguments.size > 0) {
        payload = patternBytes(static_cast<size_t>(arguments.size));
    }
    const int connected = connect();
    if (connected != kExitOk) return connected;
    const std::optional<device::DeviceRecord> target = findDevice(arguments.positional[0]);
    if (!target.has_value()) return kExitFailed;

    const Clock::time_point started = Clock::now();
    Result<std::unique_ptr<device::Session>> opened = device->connectTo(target->device_id, kApplication, timeoutMs());
    if (!opened.ok()) return report("spojeni se zarizenim", opened.error(), opened.error().code == ErrorCode::Io ? kExitConnection : kExitFailed);
    device::Session& session = *opened.value();
    const Status open = session.waitOpen(timeoutMs());
    if (!open.ok()) return report("overeni protejsku", open, kExitFailed);
    const double setup_s = std::chrono::duration<double>(Clock::now() - started).count();
    std::printf("Relace s '%s' je otevrena (protejsek overen, %.2f s).\n", target->name.c_str(), setup_s);

    if (arguments.echo) {
        for (;;) {
            const std::optional<std::string> line = readLine("> ");
            if (!line.has_value()) break;
            const std::string text = *line + "\n";
            const Status sent = session.send(control::ByteView(reinterpret_cast<const uint8_t*>(text.data()), text.size()));
            if (!sent.ok()) return report("odeslani", sent, kExitFailed);
            std::string answer;
            while (answer.size() < text.size()) {
                const device::Session::Received received = session.receive(timeoutMs());
                answer.append(received.data.begin(), received.data.end());
                if (received.closed || received.data.empty()) break;
            }
            std::printf("%s", answer.c_str());
            if (answer.size() < text.size()) {
                std::fprintf(stderr, "chyba: protejsek neodpovedel\n");
                return kExitFailed;
            }
        }
        session.close();
        return kExitOk;
    }

    // Odesilani bezi ve vlastnim vlakne: protejsek vraci data hned a obe strany maji zpetny tlak.
    const Clock::time_point transfer_started = Clock::now();
    Status sender_status = okStatus();
    std::thread sender([&] {
        for (size_t offset = 0; offset < payload.size() && sender_status.ok(); offset += kSendChunk) {
            const size_t size = payload.size() - offset < kSendChunk ? payload.size() - offset : kSendChunk;
            sender_status = session.send(control::ByteView(payload.data() + offset, size));
        }
    });
    std::vector<uint8_t> returned;
    returned.reserve(payload.size());
    bool lost = false;
    while (returned.size() < payload.size()) {
        const device::Session::Received received = session.receive(timeoutMs());
        returned.insert(returned.end(), received.data.begin(), received.data.end());
        if (received.closed || received.data.empty()) {
            lost = true;
            break;
        }
    }
    if (lost) session.close();   // odblokuje odesilani
    sender.join();
    const double seconds = std::chrono::duration<double>(Clock::now() - transfer_started).count();
    session.close();
    if (!sender_status.ok()) return report("odeslani", sender_status, kExitFailed);
    if (lost || returned != payload) {
        std::fprintf(stderr, "chyba: vratilo se %zu z %zu B%s\n", returned.size(), payload.size(),
                     returned.size() == payload.size() ? ", data se lisi" : "");
        return kExitFailed;
    }
    const double megabytes = static_cast<double>(payload.size()) / (1024.0 * 1024.0);
    std::printf("Odeslano a prijato zpet %zu B, data souhlasi. Cas %.2f s, %.2f MiB/s kazdym smerem.\n", payload.size(), seconds,
                seconds > 0 ? megabytes / seconds : 0.0);
    return kExitOk;
}

// Obslouzi jednu prichozi relaci: vraci vse, co prijde.
void echoSession(std::unique_ptr<device::Session> session, std::atomic<int>& finished) {
    const Status open = session->waitOpen(30000);
    if (!open.ok()) {
        std::printf("Relace od '%s' se neotevrela: %s\n", session->peerName().c_str(), errorText(open).c_str());
        finished.fetch_add(1);
        return;
    }
    uint64_t total = 0;
    for (;;) {
        const device::Session::Received received = session->receive(1000);
        if (!received.data.empty()) {
            total += received.data.size();
            if (!session->send(received.data).ok()) break;
        }
        if (received.closed) break;
    }
    session->close();
    std::printf("Relace od '%s' skoncila: vraceno %llu B.\n", session->peerName().c_str(), static_cast<unsigned long long>(total));
    finished.fetch_add(1);
}

int Program::listen() {
    const int account = requireAccount();
    if (account != kExitOk) return account;
    const int connected = connect();
    if (connected != kExitOk) return connected;
    std::printf("Nasloucham jako '%s'. Ukonceni: Ctrl+C.\n", device->status().settings.name.c_str());
#if defined(ITHACA_APSSH_WITH_SSH)
    // Sluzba vzdaleneho pristupu: bez --allow-exec kazdou relaci "apssh" odmitne (volajici se dozvi proc).
    std::unique_ptr<access::AccessService> service;
    {
        access::AccessService::Options options;
        options.allow_exec = arguments.allow_exec;
        Result<std::unique_ptr<access::AccessService>> opened = access::AccessService::open(*device, std::move(options));
        if (!opened.ok()) {
            if (arguments.allow_exec) return report("sluzba vzdaleneho pristupu", opened.error(), kExitProfile);
        } else {
            service = opened.take();
        }
    }
    if (arguments.allow_exec) {
        const access::AccessService::Info info = service->info();
        std::printf("Vzdalene prikazy jsou POVOLENE: vykonavaji se pod uctem '%s'; volajici zarizeni zada poprve heslo tohoto uctu.\n",
                    info.account.c_str());
        std::printf("Klic hostitele SSH: %s\n", info.host_key_fingerprint.c_str());
        if (!info.verifier_available) {
            std::fprintf(stderr, "POZOR: heslo uctu na tomto systemu nejde overit (overovac '%s') - vzdalene prikazy budou odmitnuty\n",
                         info.verifier.c_str());
        }
    }
#else
    if (arguments.allow_exec) {
        std::fprintf(stderr, "chyba: tento program je sestaven bez SSH (ITHACA_LIB_WITH_APSSH_SSH) - vzdalene prikazy neumi\n");
        return kExitUsage;
    }
#endif
    std::vector<std::thread> workers;
    std::atomic<int>         finished{0};
    const int                wait_ms = arguments.wait_s <= 0 ? -1 : arguments.wait_s * 1000;
    const Clock::time_point  deadline = Clock::now() + std::chrono::milliseconds(wait_ms < 0 ? 0 : wait_ms);
    int                      result = kExitOk;
    for (;;) {
        if (arguments.once && finished.load() > 0) break;
        if (wait_ms >= 0 && Clock::now() >= deadline) {
            if (arguments.once) {
                std::fprintf(stderr, "chyba: zadna relace neprisla\n");
                result = kExitTimeout;
            }
            break;
        }
        bool stopped = false;
        for (const device::Event& event : device->waitEvents(200)) {
            if (const auto* incoming = std::get_if<device::IncomingSession>(&event)) {
                std::printf("Prichozi relace od '%s' (%s).\n", incoming->from_device_name.c_str(), incoming->application.c_str());
                if (incoming->application == kRemoteApplication) {
                    // Vzdaleny pristup neni echo: obslouzi ho sluzba (bez --allow-exec ho odmitne).
#if defined(ITHACA_APSSH_WITH_SSH)
                    if (service != nullptr) {
                        Result<std::unique_ptr<device::Session>> remote = device->acceptIncoming(incoming->session_id);
                        const Status served = remote.ok() ? service->serve(remote.take()) : Status(remote.error());
                        if (!served.ok()) std::fprintf(stderr, "chyba: relaci vzdaleneho pristupu nejde obslouzit: %s\n", errorText(served).c_str());
                        if (served.ok() && !arguments.allow_exec) std::printf("Vzdaleny prikaz odmitnut (listen bezi bez --allow-exec).\n");
                        continue;
                    }
#endif
                    (void)device->rejectIncoming(incoming->session_id);
                    std::printf("Relace vzdaleneho pristupu odmitnuta.\n");
                    continue;
                }
                Result<std::unique_ptr<device::Session>> accepted = device->acceptIncoming(incoming->session_id);
                if (!accepted.ok()) {
                    std::fprintf(stderr, "chyba: relaci nejde prijmout: %s\n", errorText(accepted.error()).c_str());
                    continue;
                }
                workers.emplace_back(echoSession, accepted.take(), std::ref(finished));
            } else if (const auto* changed = std::get_if<device::ConnectionChanged>(&event)) {
                if (changed->link == connection::ControlConnection::LinkPhase::Stopped) {
                    std::fprintf(stderr, "chyba: spojeni s relay skoncilo (%s)\n", control::closeReasonName(changed->close_reason));
                    stopped = true;
                } else if (!changed->connected && !changed->detail.empty()) {
                    std::printf("Spojeni s relay: %s (%s)\n", linkText(changed->link), changed->detail.c_str());
                }
            } else if (std::holds_alternative<device::AccountLost>(event)) {
                std::fprintf(stderr, "relay toto zarizeni v uctu nezna (bylo odvolano nebo byl ucet zalozen znovu)\n");
            }
        }
        if (stopped) {
            result = kExitConnection;
            break;
        }
    }
    for (std::thread& worker : workers) worker.join();
#if defined(ITHACA_APSSH_WITH_SSH)
    if (service != nullptr) service->shutdown();
#endif
    return result;
}

// Prikaz na jinem zarizeni. Vlastni hlasky jdou jen na chybovy vystup.
int Program::exec() {
    if (arguments.positional.size() != 1 || arguments.remote_command.empty()) return usage("exec <zarizeni> [--end-access] -- <prikaz>");
#if !defined(ITHACA_APSSH_WITH_SSH)
    std::fprintf(stderr, "chyba: tento program je sestaven bez SSH (ITHACA_LIB_WITH_APSSH_SSH) - vzdalene prikazy neumi\n");
    return kExitExecFailed;
#else
    if (requireAccount() != kExitOk || connect() != kExitOk) return kExitExecFailed;
    const std::optional<device::DeviceRecord> target = findDevice(arguments.positional[0]);
    if (!target.has_value()) return kExitExecFailed;

    access::ConnectOptions options;
    options.timeout_ms = timeoutMs();
    const std::string target_name = target->name;
    options.password = [&target_name](const ssh::PasswordRequest& request) -> std::optional<crypto::SecretBytes> {
        if (request.attempt > 1) std::fprintf(stderr, "Heslo nesouhlasi.\n");
        // Vyzvu sestavuje cil (jmeno uctu); zarizeni doplnujeme my.
        return readPassword("[" + target_name + "] " + request.prompt);
    };
#  if defined(_WIN32)
    // Vystup prikazu jsou bajty: zadny prevod koncu radku.
    _setmode(_fileno(stdout), _O_BINARY);
    _setmode(_fileno(stderr), _O_BINARY);
#  endif
    ssh::ExecRequest request;
    request.command = arguments.remote_command;
    request.on_output = [](std::span<const uint8_t> data, bool is_stderr) {
        std::FILE* out = is_stderr ? stderr : stdout;
        std::fwrite(data.data(), 1, data.size(), out);
        std::fflush(out);
    };
    Result<std::unique_ptr<access::RemoteConnection>> connection = access::RemoteConnection::open(*device, target->device_id, options);
    if (!connection.ok()) {
        const Error& error = connection.error();
        if (error.message == "policy_denied") {
            std::fprintf(stderr, "chyba: zarizeni '%s' vzdalene prikazy nepovoluje (na cili: apssh listen --allow-exec)\n", target_name.c_str());
        } else if (error.message == "password_required") {
            std::fprintf(stderr, "chyba: cil chce heslo uctu a zadne nebylo zadano\n");
        } else if (error.message == "bad_password") {
            std::fprintf(stderr, "chyba: heslo nesouhlasi\n");
        } else if (error.message.rfind("blocked:", 0) == 0) {
            std::fprintf(stderr, "chyba: prilis mnoho spatnych hesel - toto zarizeni je na cili blokovano jeste %s s\n", error.message.substr(8).c_str());
        } else if (error.message == "verifier_unavailable") {
            std::fprintf(stderr, "chyba: cil neumi overit heslo uctu (chybi overovac hesla operacniho systemu)\n");
        } else if (error.message == "host_key_mismatch") {
            std::fprintf(stderr, "chyba: cil se v SSH neprokazal klicem, ktery poslal overenou relaci - spojeni bylo odmitnuto\n");
        } else {
            std::fprintf(stderr, "chyba: spojeni se zarizenim '%s': %s\n", target_name.c_str(), errorText(error).c_str());
        }
        return kExitExecFailed;
    }
    Result<ssh::ExecResult> result = connection.value()->ssh().exec(request);
    if (result.ok() && arguments.end_access) {
        const Status ended = connection.value()->ssh().endAccess();
        if (!ended.ok()) std::fprintf(stderr, "chyba: povoleni na cili se nepodarilo zrusit: %s\n", errorText(ended).c_str());
    }
    connection.value()->close();
    if (!result.ok()) {
        std::fprintf(stderr, "chyba: prikaz na zarizeni '%s': %s\n", target_name.c_str(), errorText(result.error()).c_str());
        return kExitExecFailed;
    }
    if (result.value().exit_status < 0) {
        std::fprintf(stderr, "chyba: cil neposlal navratovy kod prikazu%s%s\n", result.value().exit_signal.empty() ? "" : " - signal ",
                     result.value().exit_signal.c_str());
        return kExitExecFailed;
    }
    return result.value().exit_status & 0xff;
#endif
}

int Program::resetAccount() {
    if (device->status().registration == profile::RegistrationState::Unregistered) {
        std::printf("Profil zadny ucet nema.\n");
        return kExitOk;
    }
    if (!arguments.yes) {
        std::printf("Profil prijde o ucet (uzivatelsky klic a seznam zarizeni); ostatni zarizeni uctu ho budou dal vest v seznamu.\n");
        if (!confirm("Opravdu smazat ucet z profilu? [a/N]: ")) return kExitFailed;
    }
    const Status cleared = device->resetAccount();
    if (!cleared.ok()) return report("smazani uctu", cleared, kExitProfile);
    std::printf("Ucet je z profilu smazan.\n");
    return kExitOk;
}

int Program::forgetServiceKey() {
    const Status forgotten = device->forgetServiceKey();
    if (!forgotten.ok()) return report("klic sluzby", forgotten, kExitFailed);
    std::printf("Pripnuty klic sluzby je zapomenut; pristi spojeni pripne klic, ktery relay ukaze.\n");
    return kExitOk;
}

}  // namespace

int main(int argc, char** argv) {
    // Vystup jde i do roury (testy, skripty): kazdy radek hned.
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    Program program;
    if (!parseArguments(argc, argv, program.arguments)) return kExitUsage;
    const std::string& command = program.arguments.command;
    const bool known = command == "status" || command == "register" || command == "device-add" || command == "approve" ||
                       command == "devices" || command == "rename" || command == "revoke" || command == "connect" ||
                       command == "listen" || command == "exec" || command == "reset-account" || command == "forget-service-key";
    if (!known) return usage(("neznamy prikaz: " + command).c_str());
    const int opened = program.open();
    if (opened != kExitOk) return opened;

    int result = kExitUsage;
    if (command == "status") result = program.status();
    else if (command == "register") result = program.registerAccount();
    else if (command == "device-add") result = program.deviceAdd();
    else if (command == "approve") result = program.approve();
    else if (command == "devices") result = program.devices();
    else if (command == "rename") result = program.changeList(false);
    else if (command == "revoke") result = program.changeList(true);
    else if (command == "connect") result = program.connectTo();
    else if (command == "listen") result = program.listen();
    else if (command == "exec") result = program.exec();
    else if (command == "reset-account") result = program.resetAccount();
    else if (command == "forget-service-key") result = program.forgetServiceKey();
    program.device.reset();   // radne bye a zapis logu pred koncem
    return result;
}
