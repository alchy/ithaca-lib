// @component log
// @purpose   Sdileny logger: urovne, kanaly, zapis z beznych i real-time vlaken, odberatele, soubor.
// @depends   core
// @thread    any
//
// Dve cesty zapisu:
//   - bezna vlakna:  LOG_INFO("bank", "nacteno %d vrstev", n)   -> zamek, hned na konzoli / do souboru
//   - RT vlakna:     LOG_RT_WARN("voice", "underrun midi=%d", m) -> bezzamkova fronta, BEZ alokace;
//                    na vystup ji prenasi flush vlakno loggeru (startRtFlush) kazdych 10 ms
//
// Format radku:  [HH:MM:SS.mmm] [component] [SEVERITY]: message
//
// Kanal = jmeno komponenty (1. argument LOG_*), hierarchicky teckou: "sampler.stream". Uroven
// kanalu prebiji globalni uroven pro kanal i jeho potomky; presnejsi jmeno ma prednost.
//
// Cerna skrinka: poslednich 512 zaznamu VSECH urovni (i tech pod nastavenou urovni) pro zpravu
// o padu (util/crash_handler.h).
//
// Pravidla pro odberatele (addSubscriber): odberatel bezi na vlakne, ktere loguje, nebo na flush
// vlakne. Smi logovat - takove vnorene zaznamy jdou na konzoli a do souboru, ale odberatelum se
// uz nedoruci (pocita je nestedSuppressedCount()). Z odberatele se NESMI volat addSubscriber,
// removeSubscriber, clearSubscribers, flushRtNow, startRtFlush ani stopRtFlush - logger takove
// volani odmitne (nic neudela).
#pragma once

#include <ithaca/core/result.h>

#include <atomic>
#include <condition_variable>
#include <cstdarg>
#include <cstddef>
#include <cstdint>
#include <fstream>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

// Kontrola formatovaciho retezce prekladacem (GCC / Clang); jinde prazdne.
#if defined(__GNUC__) || defined(__clang__)
#  define ITHACA_LOG_PRINTF_CHECK(format_index, first_arg_index) \
      __attribute__((format(printf, format_index, first_arg_index)))
#else
#  define ITHACA_LOG_PRINTF_CHECK(format_index, first_arg_index)
#endif

namespace ithaca::log {

enum class Severity : uint8_t {
    Debug = 0,
    Info = 1,
    Warning = 2,
    Error = 3,
    Fatal = 4,
    // Off je vys nez vsechny skutecne urovne: setMinSeverity(Off) potlaci veskery vystup.
    // Zadny zaznam nikdy nema uroven Off.
    Off = 5,
};

// Zaznam predavany odberatelum (napr. stranka logu v GUI). Beze zmeny proti ithaca-legacy.
// timestamp_us = mikrosekundy od roku 1970 (systemove hodiny).
struct LogEntry {
    long long   timestamp_us = 0;
    std::string topic;                    // kanal (komponenta)
    Severity    sev = Severity::Info;
    std::string message;
};

// Jmeno urovne velkymi pismeny: "DEBUG", "INFO", "WARNING", "ERROR", "FATAL", "OFF".
// Vlakno: libovolne, RT-SAFE (vraci staticky retezec). Chybu nehlasi.
const char* severity_to_string(Severity severity) noexcept;

// Prevede text na uroven. Prijima "debug", "info", "warn", "warning", "error", "fatal", "off"
// bez ohledu na velikost pismen. Vlakno: libovolne mimo RT.
// Chyba: vraci false a `out` necha beze zmeny, kdyz text neni znama uroven.
bool severity_from_string(const std::string& text, Severity& out);

class Logger {
public:
    // Pevne velikosti (zadna z nich se za behu nemeni).
    static constexpr size_t kComponentMax = 32;     // delka jmena kanalu vcetne koncove nuly
    static constexpr size_t kMessageMax   = 256;    // delka zpravy vcetne koncove nuly; delsi se orizne
    static constexpr size_t kRtQueueSize  = 1024;   // kapacita RT fronty (mocnina dvou)
    static constexpr size_t kBlackBoxSize = 512;    // pocet zaznamu cerne skrinky
    static constexpr size_t kChannelMax   = 32;     // pocet kanalu s vlastni urovni

    // Vytvori samostatny logger (testy si stavi vlastni instanci, aby se neovlivnovaly).
    // Vystup na konzoli je zapnuty, soubor zavreny, uroven Info. Vlakno: libovolne mimo RT (alokuje).
    Logger();
    // Zastavi flush vlakno (a vyprazdni RT frontu) a zavre soubor. Vlakno: libovolne mimo RT.
    ~Logger();
    Logger(const Logger&) = delete;
    Logger& operator=(const Logger&) = delete;

    // Logger procesu, ktery pouzivaji makra LOG_*. Vytvori se pri prvnim volani - to prvni
    // volani proto udelej pri startu mimo audio vlakno. Vlakno: libovolne. Chybu nehlasi.
    static Logger& instance();

    // ---- Nastaveni (ne-RT) ----------------------------------------------------------------

    // Globalni nejnizsi uroven, ktera jde na vystup. Vlakno: libovolne (atomicky zapis). Chybu nehlasi.
    void setMinSeverity(Severity severity) noexcept;
    // Vlakno: libovolne, RT-SAFE. Chybu nehlasi.
    Severity getMinSeverity() const noexcept;

    // Zapne / vypne vystup na konzoli (Warning a vys na stderr, ostatni na stdout).
    // Vlakno: libovolne. Chybu nehlasi.
    void setConsole(bool enabled) noexcept;

    // Otevre soubor logu (pripisuje na konec) a zapne zapis do nej. Chybejici slozky vytvori.
    // Je-li soubor pri otevreni nebo pozdeji za behu vetsi nez rotate_bytes, presune se na
    // "<path>.1" (jedna starsi kopie) a zacne se novy; rotate_bytes == 0 rotaci vypina.
    // Vlakno: libovolne mimo RT. Chyba: Io (slozku nebo soubor nejde vytvorit / otevrit).
    Status openFile(const std::string& path, uint64_t rotate_bytes = 5u * 1024u * 1024u);
    // Zavre soubor logu a vypne zapis do nej. Vlakno: libovolne mimo RT. Chybu nehlasi.
    void closeFile();
    // Cesta k otevrenemu souboru logu; prazdna, kdyz zadny neni. Vlakno: libovolne mimo RT. Chybu nehlasi.
    std::string filePath() const;

    // ---- Kanaly: uroven po castech programu (nastaveni ne-RT, cteni bez zamku) --------------

    // Nastavi uroven kanalu (plati i pro potomky "kanal.neco"). Severity::Off kanal umlci.
    // Vlakno: libovolne mimo RT. Chyba: tise ignoruje prazdne nebo prilis dlouhe jmeno
    // (>= kComponentMax) a kanaly nad kChannelMax.
    void setChannelLevel(const std::string& channel, Severity severity);
    // Zrusi urovne vsech kanalu (plati zase jen globalni). Vlakno: libovolne mimo RT. Chybu nehlasi.
    void clearChannelLevels();
    // Nastavi kanaly z textu "sampler.stream=debug,midi=warn,voice_on=off" a nahradi tim
    // dosavadni nastaveni. Mezery se ignoruji. Vlakno: libovolne mimo RT.
    // Chyba: neplatne polozky se tise preskoci.
    void setChannelLevels(const std::string& spec);
    // Aktualni nastaveni kanalu jako text (lze nacist zpet pres setChannelLevels).
    // Vlakno: libovolne mimo RT. Chybu nehlasi.
    std::string channelLevelsSpec() const;
    // Uroven, ktera pro komponentu plati (nejpresnejsi kanal, jinak globalni).
    // Vlakno: libovolne, RT-SAFE (cteni bez zamku). Chybu nehlasi.
    Severity effectiveSeverity(const char* component) const noexcept;
    // Kanaly, ktere uz neco zalogovaly (pro GUI: filtr, nastaveni urovni).
    // Vlakno: libovolne mimo RT. Chybu nehlasi.
    std::vector<std::string> channels() const;

    // ---- Zapis z beznych vlaken (styl printf, zamek) ----------------------------------------

    // Zaloguje zpravu. Vlakno: libovolne KROME real-time (zamyka, zapisuje, muze alokovat).
    // Chybu nehlasi; zprava delsi nez kMessageMax se orizne.
    void log(const char* component, Severity severity, const char* format, ...) ITHACA_LOG_PRINTF_CHECK(4, 5);
    // Totez s va_list. Vlakno a chyby jako log().
    void vlog(const char* component, Severity severity, const char* format, va_list args);

    // Zaloguje HOTOVOU zpravu libovolne delky BEZ orezu a bez formatovani (zadne znacky printf):
    // konzole, soubor i odberatele dostanou zpravu celou. Pro strojove zaznamy, ktere se oriznout
    // nesmeji (napr. JSON udalosti protokolu apssh). Zprava ma byt jeden radek bez znaku konce
    // radku a bez nuloveho bajtu (jinak se rozbije format radku; logger to nekontroluje).
    // Cerna skrinka ma zaznamy pevne delky: ulozi jen prvnich kMessageMax - 1 bajtu.
    // Vlakno: libovolne KROME real-time (zamyka, zapisuje, alokuje). Chybu nehlasi.
    void logFull(const char* component, Severity severity, std::string_view message);

    // ---- Zapis z real-time vlaken -------------------------------------------------------------

    // Ulozi zpravu do bezzamkove fronty; na vystup ji prenese flush vlakno nebo flushRtNow().
    // RT-SAFE: zadna alokace, zadny zamek, zadna vyjimka; vice zapisovatelu soucasne (MPSC).
    // Zaznam jde do fronty VZDY (bez ohledu na uroven - kvuli cerne skrince), filtruje se az
    // pri vyprazdneni. Vlakno: jen vlakna s real-time prioritou (audio vystup, audio vstup);
    // vlakno s nizkou prioritou prerusene uprostred zapisu by zdrzelo vyprazdnovani.
    // Chyba: plna fronta = zprava se zahodi a zapocita (rtDroppedCount). Formatuj jen cisla a
    // retezce (%d, %u, %s, %x) - formatovani desetinnych cisel muze v nekterych knihovnach C alokovat.
    void logRT(const char* component, Severity severity, const char* format, ...) noexcept
        ITHACA_LOG_PRINTF_CHECK(4, 5);
    // Totez s va_list. Vlakno a chyby jako logRT(); RT-SAFE.
    void vlogRT(const char* component, Severity severity, const char* format, va_list args) noexcept;
    // Pocet RT zprav zahozenych kvuli plne fronte. Vlakno: libovolne, RT-SAFE. Chybu nehlasi.
    uint64_t rtDroppedCount() const noexcept;

    // ---- Vyprazdnovani RT fronty --------------------------------------------------------------

    // Spusti vlakno, ktere kazdych period_ms vyprazdni RT frontu. Opakovane volani pri bezicim
    // vlakne nic nedela. Vlakno: libovolne mimo RT, ne z odberatele. Chybu nehlasi.
    void startRtFlush(int period_ms = 10);
    // Zastavi flush vlakno, pocka na nej a naposledy vyprazdni frontu. Bez beziciho vlakna nic
    // nedela. Vlakno: libovolne mimo RT, ne z odberatele. Chybu nehlasi.
    void stopRtFlush();
    // Bezi flush vlakno? Vlakno: libovolne. Chybu nehlasi.
    bool rtFlushRunning() const noexcept;
    // Vyprazdni RT frontu hned (konzole, soubor, odberatele). Smi se volat i vedle beziciho flush
    // vlakna - ctenar fronty je serializovany zamkem. Vraci pocet zaznamu, ktere prosly filtrem
    // urovne na vystup. Vlakno: libovolne mimo RT, ne z odberatele (tam vraci 0). Chybu nehlasi.
    int flushRtNow();

    // ---- Odberatele ---------------------------------------------------------------------------

    using Subscriber   = std::function<void(const LogEntry&)>;
    using SubscriberId = uint32_t;   // 0 = neplatne id

    // Prida odberatele; dostane kazdy zaznam, ktery prosel filtrem urovne (RT zaznamy pri
    // vyprazdneni fronty). Vlakno: libovolne mimo RT, ne z odberatele.
    // Chyba: vraci 0, kdyz je funkce prazdna nebo se vola z odberatele.
    SubscriberId addSubscriber(Subscriber subscriber);
    // Odhlasi odberatele. Po navratu uz odberatel nebezi a nebude zavolan (lze ho bezpecne znicit).
    // Vlakno: libovolne mimo RT, ne z odberatele. Chyba: vraci false pro nezname id nebo volani z odberatele.
    bool removeSubscriber(SubscriberId id);
    // Odhlasi vsechny odberatele (pro testy). Vlakno: libovolne mimo RT, ne z odberatele. Chybu nehlasi.
    void clearSubscribers();
    // Pocet zaznamu zalogovanych Z ODBERATELE, ktere se proto odberatelum nedorucily.
    // Vlakno: libovolne, RT-SAFE. Chybu nehlasi.
    uint64_t nestedSuppressedCount() const noexcept;

    // ---- Cerna skrinka pro zpravu o padu ------------------------------------------------------

    using BlackBoxSink = void (*)(const char* text, size_t len, void* user);
    // Vypise poslednich kBlackBoxSize zaznamu vsech urovni a za ne (se znackou " RT") i zaznamy,
    // ktere jeste cekaji v RT fronte - ty se pritom nespotrebuji; rozepsany zaznam se preskoci.
    // Nezamyka a nealokuje: vola se uprostred padu z obsluhy signalu. Je to "nejlepsi snaha":
    // soubezny zapis jineho vlakna muze jeden radek poskodit.
    // Vlakno: libovolne. Chybu nehlasi.
    void dumpBlackBox(BlackBoxSink sink, void* user) const noexcept;

private:
    // Jeden zaznam v pevnem bufferu (RT fronta, cerna skrinka).
    struct Record {
        char     component[kComponentMax];
        char     message[kMessageMax];
        uint64_t timestamp_us;
        Severity severity;
    };

    // Slot RT fronty. `sequence` rika, v jakem stavu slot je (viz log.cpp, rtEnqueue).
    struct RtSlot {
        std::atomic<uint64_t> sequence;
        Record                record;
    };

    // Uroven jednoho kanalu. Polozky se jen pridavaji; jmeno se po zverejneni uz nemeni.
    struct ChannelLevel {
        char                 name[kComponentMax] = {};
        std::atomic<uint8_t> level{static_cast<uint8_t>(Severity::Info)};
        std::atomic<bool>    active{false};
    };

    struct SubscriberSlot {
        SubscriberId id = 0;
        Subscriber   fn;
    };

    bool shouldLog(const char* component, Severity severity) const noexcept;
    void recordBlackBox(const char* component, Severity severity, const char* message, uint64_t timestamp_us);
    void writeLine(const char* component, Severity severity, const char* message, uint64_t timestamp_us);
    void writeFullLine(const char* component, Severity severity, std::string_view message, uint64_t timestamp_us);
    void rotateFileLocked();
    void deliverToSubscribers(const LogEntry* entries, int count);
    void formatClock(uint64_t timestamp_us, char* out, size_t out_size) const noexcept;
    void refreshLocalOffset() noexcept;
    const RtSlot* rtFront() const noexcept;
    void rtPop() noexcept;
    void flushThreadMain(int period_ms);

    // -- RT fronta (vice zapisovatelu, jeden ctenar) --
    std::unique_ptr<RtSlot[]> rt_slots_;
    std::atomic<uint64_t>     rt_enqueue_pos_{0};   // kam zapise dalsi zapisovatel
    std::atomic<uint64_t>     rt_dequeue_pos_{0};   // odkud cte ctenar (zapisuje jen ctenar)
    std::atomic<uint64_t>     rt_dropped_{0};
    std::mutex                rt_reader_mutex_;     // v jednu chvili cte frontu jen jedno vlakno

    // -- Cerna skrinka --
    std::unique_ptr<Record[]> black_box_;
    std::atomic<uint64_t>     black_box_write_{0};  // celkovy pocet zapsanych zaznamu
    mutable std::mutex        black_box_mutex_;     // chrani zapis do skrinky a seen_channels_
    std::vector<std::string>  seen_channels_;

    // -- Vystup --
    mutable std::mutex    output_mutex_;            // konzole + soubor
    std::ofstream         file_;
    std::string           file_path_;
    uint64_t              file_bytes_ = 0;
    uint64_t              rotate_bytes_ = 0;
    std::atomic<bool>     console_enabled_{true};
    std::atomic<bool>     file_enabled_{false};
    std::atomic<Severity> min_severity_{Severity::Info};
    std::atomic<int>      local_offset_seconds_{0}; // posun mistniho casu proti UTC

    // -- Kanaly --
    std::unique_ptr<ChannelLevel[]> channel_levels_;
    std::atomic<size_t>             channel_count_{0};
    mutable std::mutex              channel_mutex_;

    // -- Odberatele --
    mutable std::mutex          subscriber_mutex_;
    std::vector<SubscriberSlot> subscribers_;
    SubscriberId                next_subscriber_id_ = 1;
    std::atomic<int>            subscriber_count_{0};
    std::atomic<uint64_t>       nested_suppressed_{0};

    // -- Flush vlakno --
    std::mutex              flush_control_mutex_;   // start / stop se nesmi prekryvat
    std::thread             flush_thread_;
    std::mutex              flush_wake_mutex_;
    std::condition_variable flush_wake_;
    bool                    flush_stop_requested_ = false;   // pod flush_wake_mutex_
    std::atomic<bool>       flush_running_{false};
};

// Vypise cernou skrinku loggeru procesu (Logger::instance()), pokud uz vznikl. Ma tvar, ktery
// ceka obsluha padu:  options.black_box = &ithaca::log::dumpProcessBlackBox;
// Nezamyka a nealokuje. Vlakno: libovolne (i obsluha signalu). Chybu nehlasi.
void dumpProcessBlackBox(Logger::BlackBoxSink sink, void* user) noexcept;

}  // namespace ithaca::log

// -- Kanal modulu ---------------------------------------------------------------------------------
// ITHACA_LOG_CHANNEL(kLog, "stream") zavede jmeno kanalu pro LOG_* v tomto souboru. V zasuvnem
// modulu (sestaveni definuje ITHACA_MODULE jako retezec) je to "<modul>.stream", jinde "stream".
#ifdef ITHACA_MODULE
#  define ITHACA_LOG_CHANNEL(var_, name_) static constexpr const char* var_ = ITHACA_MODULE "." name_
#else
#  define ITHACA_LOG_CHANNEL(var_, name_) static constexpr const char* var_ = name_
#endif

// -- Makra pro bezna vlakna (styl printf) ---------------------------------------------------------
#define ITHACA_LOG_(sev_, comp_, ...) ::ithaca::log::Logger::instance().log((comp_), (sev_), __VA_ARGS__)

#define LOG_DEBUG(comp_, ...) ITHACA_LOG_(::ithaca::log::Severity::Debug, comp_, __VA_ARGS__)
#define LOG_INFO(comp_, ...)  ITHACA_LOG_(::ithaca::log::Severity::Info, comp_, __VA_ARGS__)
#define LOG_WARN(comp_, ...)  ITHACA_LOG_(::ithaca::log::Severity::Warning, comp_, __VA_ARGS__)
#define LOG_ERROR(comp_, ...) ITHACA_LOG_(::ithaca::log::Severity::Error, comp_, __VA_ARGS__)
#define LOG_FATAL(comp_, ...) ITHACA_LOG_(::ithaca::log::Severity::Fatal, comp_, __VA_ARGS__)

// -- Makra pro real-time vlakna (RT-SAFE) ---------------------------------------------------------
#define ITHACA_LOG_RT_(sev_, comp_, ...) ::ithaca::log::Logger::instance().logRT((comp_), (sev_), __VA_ARGS__)

#define LOG_RT_DEBUG(comp_, ...) ITHACA_LOG_RT_(::ithaca::log::Severity::Debug, comp_, __VA_ARGS__)
#define LOG_RT_INFO(comp_, ...)  ITHACA_LOG_RT_(::ithaca::log::Severity::Info, comp_, __VA_ARGS__)
#define LOG_RT_WARN(comp_, ...)  ITHACA_LOG_RT_(::ithaca::log::Severity::Warning, comp_, __VA_ARGS__)
#define LOG_RT_ERROR(comp_, ...) ITHACA_LOG_RT_(::ithaca::log::Severity::Error, comp_, __VA_ARGS__)
