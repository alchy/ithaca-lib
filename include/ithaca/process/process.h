// @component process
// @purpose   Podproces: spusteni bez shellu, stdout/stderr po radcich nebo jako surove bajty bez blokovani, stdin, ukonceni stromu, casovy limit.
// @depends   core
// @thread    worker
//
// NENI RT-SAFE. Knihovna nevi nic o Pythonu ani o avataru - spousti jakykoli program.
//
// Zakladni pravidlo: VLAKNO GUI NIKDY NECEKA NA PODPROCES. Process obsluhuje jedno pracovni
// vlakno (uloha spravce uloh nebo vlakno sluzby): to vola start(), pump() / wait(), writeLine().
// Z jineho vlakna se smi volat jen terminate(), running() a pid().
//
// Jak se cte vystup: pump() pocka nejdele zadanou dobu na data, rozdeli je na radky a preda je
// ILineSink na volajicim vlakne. Nikdy neblokuje dele nez `timeout_ms`. wait() je smycka nad pump().
//
// Ukonceni: terminate() ukonci CELY strom procesu (Python si pousti dalsi procesy): POSIX posle
// SIGTERM skupine procesu a po ProcessSpec::kill_grace_ms SIGKILL; Windows zavre Job Object.
//
// Platformy: POSIX (macOS, Linux) v process_posix.cpp - overeno testy na macOS.
//            Windows v process_win.cpp - overeno testy na Windows 11 (MSVC).
#pragma once

#include <ithaca/core/result.h>

#include <atomic>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace ithaca::process {

// Jmeno promenne prostredi, kterou podproces dostane strop vlaken (rozhodnuti D7).
inline constexpr const char* kThreadsEnv = "ITHACA_THREADS";

// Co a jak spustit.
struct ProcessSpec {
    std::vector<std::string> args;       // args[0] = program (cesta, nebo jmeno hledane v PATH); BEZ shellu
    std::string working_dir;             // prazdne = pracovni slozka rodice
    std::vector<std::pair<std::string, std::string>> env;   // prida / prepise promenne prostredi
    bool merge_stderr = false;           // false: stdout = protokol, stderr = volny text do logu
    bool open_stdin = false;             // true: lze posilat radky dovnitr (trvaly pracovni proces)
    int  timeout_s = 0;                  // 0 = bez limitu; po limitu se strom procesu ukonci
    std::string log_file;                // kam zapsat cely vystup (prazdne = nikam); soubor se prepise
    int  thread_limit = 0;               // > 0: strop vlaken podprocesu (ITHACA_THREADS a promenne
                                         // knihoven BLAS / OpenMP); 0 = nenastavovat
    int  kill_grace_ms = 3000;           // odstup mezi SIGTERM a SIGKILL pri ukonceni stromu
};

// Jak proces skoncil.
struct ProcessExit {
    int  code = 0;                       // navratovy kod; u zabiti signalem 128 + cislo signalu
    bool signaled = false;               // skoncil signalem (pad, zabiti)
    bool timed_out = false;              // ukoncen kvuli ProcessSpec::timeout_s
    bool cancelled = false;              // ukoncen pres terminate() nebo priznak zruseni
};

// Prijemce radku. Vola se na vlakne, ktere vola pump() / wait(). Radek je bez koncoveho '\n' a '\r'.
class ILineSink {
public:
    virtual ~ILineSink() = default;
    // Jeden radek ze stdout (s merge_stderr i ze stderr). Vlakno: obsluhy procesu. Chybu nehlasi.
    virtual void onStdoutLine(std::string_view line) = 0;
    // Jeden radek ze stderr. Vlakno: obsluhy procesu. Chybu nehlasi.
    virtual void onStderrLine(std::string_view line) = 0;
};

// Prijemce surovych bajtu vystupu (pumpBytes): presne to, co proces zapsal, bez deleni na radky
// a bez zmeny koncu radku. Vola se na vlakne, ktere vola pumpBytes().
class IByteSink {
public:
    virtual ~IByteSink() = default;
    // Kus stdout (s merge_stderr i stderr). Vlakno: obsluhy procesu. Chybu nehlasi.
    virtual void onStdoutBytes(std::span<const uint8_t> data) = 0;
    // Kus stderr. Vlakno: obsluhy procesu. Chybu nehlasi.
    virtual void onStderrBytes(std::span<const uint8_t> data) = 0;
};

class Process {
public:
    // Nic nespousti. Vlakno: libovolne. Chybu nehlasi.
    Process();
    // Bezici proces ukonci (cely strom) a pocka na nej - nejdele kill_grace_ms a kratkou rezervu.
    // NE Z GUI VLAKNA, pokud proces jeste bezi.
    ~Process();

    Process(const Process&) = delete;
    Process& operator=(const Process&) = delete;

    // Spusti proces. Vlakno: obsluhy (ne GUI - spusteni muze trvat desitky ms).
    // Chyby: InvalidArgument (prazdne args, proces uz bezi), NotFound (program nebo pracovni
    // slozka neexistuje), Io (roury, spusteni, soubor logu).
    Status start(const ProcessSpec& spec);

    // Jedno kolo obsluhy: pocka nejdele `timeout_ms` na vystup, preda hotove radky do `sink`
    // (smi byt nullptr = radky se zahodi, jen se zapisi do logu), ohlida casovy limit a dotahne
    // ukonceni stromu. Vraci true, dokud proces bezi nebo zbyva vystup; false = proces skoncil
    // a vse je precteno (exitInfo() plati). NE Z GUI VLAKNA. Vlakno: obsluhy. Chybu nehlasi.
    bool pump(ILineSink* sink, int timeout_ms);

    // Totez jako pump(), ale vystup preda jako surove bajty (binarni vystup, vzdaleny `exec`): nic
    // se nedeli na radky a do souboru logu (ProcessSpec::log_file) se nezapisuje. `sink` smi byt
    // nullptr (vystup se zahodi). Jeden proces obsluhuj bud pres pump() / wait(), nebo pres
    // pumpBytes() - nemichat. NE Z GUI VLAKNA. Vlakno: obsluhy. Chybu nehlasi.
    bool pumpBytes(IByteSink* sink, int timeout_ms);

    // NE Z GUI VLAKNA: cte po radcich do konce procesu. Priznak `cancel` (smi byt nullptr) se
    // kontroluje nejpozdeji po 50 ms; po zruseni se strom procesu ukonci.
    // Vlakno: obsluhy. Chyba: InvalidArgument (proces nebyl spusten).
    Result<ProcessExit> wait(ILineSink& sink, const std::atomic<bool>* cancel = nullptr);

    // Posle radek na stdin procesu (prida '\n'). Jen s open_stdin. Neblokuje dele nez 2 s.
    // Vlakno: obsluhy. Chyby: InvalidArgument (stdin neni otevreny), Io (proces vstup zavrel
    // nebo skoncil), Timeout (proces vstup necte a roura je plna).
    Status writeLine(std::string_view line);

    // Posle bajty na stdin procesu tak, jak jsou (nic neprida). Jen s open_stdin. Neblokuje dele
    // nez 2 s. Vlakno: obsluhy. Chyby jako writeLine().
    Status write(std::span<const uint8_t> data);

    // Zapise na stdin, co se do roury prave vejde, a NIKDY neceka: vrati pocet zapsanych bajtu (0 =
    // roura je plna, proces zatim necte - zkus pozdeji). Pro smycku, ktera obsluhuje vic veci najednou
    // (vzdaleny exec): zbytek si podrzi a zkusi v dalsim kole. Jen s open_stdin. Vlakno: obsluhy.
    // Chyby: InvalidArgument (stdin neni otevreny), Io (proces vstup zavrel nebo skoncil).
    //   size_t taken = 0;
    //   while (taken < data.size()) {
    //       auto written = process.writeSome(data.subspan(taken));
    //       if (!written.ok()) break;              // proces vstup zavrel
    //       if (written.value() == 0) break;       // roura plna: zbytek v dalsim kole
    //       taken += written.value();
    //   }
    Result<size_t> writeSome(std::span<const uint8_t> data);

    // Zavre stdin (proces pozna konec vstupu). Vlakno: obsluhy. Chybu nehlasi.
    void closeStdin();

    // Pozada o ukonceni CELEHO stromu procesu; neceka. Dotazeni (SIGKILL po odstupu, vyzvednuti
    // kodu) udela dalsi pump() / wait() nebo destruktor. Vlakno: libovolne. Chybu nehlasi.
    void terminate();

    // Bezi proces (nebo jeste zbyva neprecteny vystup)? Vlakno: libovolne. Chybu nehlasi.
    bool running() const;

    // Jak proces skoncil; plati, az pump() vrati false. Vlakno: obsluhy. Chybu nehlasi.
    ProcessExit exitInfo() const;

    // Cislo procesu v systemu (0 = nebezi). Vlakno: libovolne. Chybu nehlasi.
    int64_t pid() const;

private:
    struct Impl;                         // platformni cast (process_posix.cpp / process_win.cpp)
    std::unique_ptr<Impl> impl_;
    bool started_once_ = false;          // start() uz jednou uspel (wait() bez startu je chyba)
};

// Cesta k interpretu Pythonu ve virtualnim prostredi: <venv>/bin/python (POSIX) nebo
// <venv>\Scripts\python.exe (Windows). Vlakno: libovolne mimo audio a GUI (pta se disku).
// Chyba: NotFound (interpret tam neni) s textem, jak prostredi vytvorit.
Result<std::string> venvPython(const std::string& venv_dir);

// Absolutni kanonicka cesta (UTF-8) k prave bezicimu programu, primo od OS: macOS
// _NSGetExecutablePath, Linux /proc/self/exe, Windows GetModuleFileNameW - nikdy z argv[0], PATH
// ani pracovni slozky. Vlakno: libovolne mimo audio a GUI (pta se disku). Chyba: Io.
Result<std::string> currentExecutablePath();

// Cesta (UTF-8) k pomocnemu programu `exe_name` ve stejne slozce jako currentExecutablePath()
// (napr. enklava ap-totp vedle aplikace). Na Windows doplni ".exe", kdyz chybi. Nikdy nehleda
// v PATH ani v pracovni slozce. Vlakno: libovolne mimo audio a GUI. Chyby: InvalidArgument (prazdne
// jmeno, ".", "..", oddelovac '/', '\\', ':' nebo nulovy znak), NotFound (soubor tam neni), Io
// (symbolicky odkaz, neni bezny soubor, na POSIX bez prava spusteni, chyba OS).
Result<std::string> resolveSiblingExecutable(std::string_view exe_name);

// Spoji cesty do jedne promenne prostredi: ':' na POSIX, ';' na Windows (PYTHONPATH).
// Vlakno: libovolne. Chybu nehlasi.
std::string joinPathList(const std::vector<std::string>& paths);

// Promenne prostredi, kterymi se podprocesu preda strop vlaken: ITHACA_THREADS a promenne
// beznych pocetnich knihoven (OMP_NUM_THREADS, OPENBLAS_NUM_THREADS, MKL_NUM_THREADS,
// VECLIB_MAXIMUM_THREADS, NUMEXPR_NUM_THREADS). Process::start je prida sam podle
// ProcessSpec::thread_limit; funkce je verejna pro programy, ktere proces spousteji jinak.
// Vlakno: libovolne. Chybu nehlasi (threads < 1 se bere jako 1).
std::vector<std::pair<std::string, std::string>> threadLimitEnv(int threads);

}  // namespace ithaca::process
