// @component log
// @purpose   Implementace loggeru: RT fronta MPSC, flush vlakno, kanaly, odberatele, soubor, cerna skrinka.
// @depends   util
// @thread    any
//
// Zamky a jejich poradi (nikdy se neberou v opacnem poradi):
//   rt_reader_mutex_  ->  output_mutex_  ->  black_box_mutex_
//   rt_reader_mutex_  ->  subscriber_mutex_
// Pri volani odberatelu se drzi subscriber_mutex_ (a pri vyprazdnovani RT fronty navic
// rt_reader_mutex_), nikdy vsak output_mutex_ ani black_box_mutex_ - odberatel proto smi logovat.
// RT cesta (vlogRT) nebere zadny zamek.
#include <ithaca/log/log.h>

#include <ithaca/util/iso_time.h>
#include <ithaca/util/utf8_path.h>

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <system_error>

namespace ithaca::log {

namespace fs = std::filesystem;

namespace {

// Kolik RT zaznamu se zpracuje na jedno drzeni zamku vystupu.
constexpr int kFlushBatch = 64;

// Je toto vlakno prave uvnitr odberatele (kterehokoli loggeru)? Brani zacykleni a deadlocku,
// kdyz odberatel sam loguje nebo vola ridici funkce loggeru.
thread_local bool t_in_subscriber = false;

// Nastavi priznak "jsem v odberateli" a pri opusteni bloku ho vrati.
struct SubscriberScope {
    SubscriberScope() { t_in_subscriber = true; }
    ~SubscriberScope() { t_in_subscriber = false; }
};

// Ukazatel na logger procesu pro obsluhu padu (nullptr, dokud instance() nikdo nezavolal).
std::atomic<Logger*> g_process_logger{nullptr};

// Bezpecne zkopiruje retezec do pevneho bufferu (vzdy ukonci nulou; nullptr = prazdny).
void copyText(char* out, size_t out_size, const char* text) noexcept {
    if (out_size == 0) return;
    size_t i = 0;
    if (text) {
        for (; i + 1 < out_size && text[i] != '\0'; ++i) out[i] = text[i];
    }
    out[i] = '\0';
}

std::string toLower(const std::string& text) {
    std::string lower;
    lower.reserve(text.size());
    for (const char c : text) lower += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return lower;
}

}  // namespace

// ---- Urovne ---------------------------------------------------------------------------------------

const char* severity_to_string(Severity severity) noexcept {
    switch (severity) {
        case Severity::Debug:   return "DEBUG";
        case Severity::Info:    return "INFO";
        case Severity::Warning: return "WARNING";
        case Severity::Error:   return "ERROR";
        case Severity::Fatal:   return "FATAL";
        case Severity::Off:     return "OFF";
    }
    return "INFO";
}

bool severity_from_string(const std::string& text, Severity& out) {
    const std::string lower = toLower(text);
    if (lower == "debug") { out = Severity::Debug; return true; }
    if (lower == "info") { out = Severity::Info; return true; }
    if (lower == "warn" || lower == "warning") { out = Severity::Warning; return true; }
    if (lower == "error") { out = Severity::Error; return true; }
    if (lower == "fatal") { out = Severity::Fatal; return true; }
    if (lower == "off") { out = Severity::Off; return true; }
    return false;
}

// ---- Zivotni cyklus -------------------------------------------------------------------------------

Logger::Logger()
    : rt_slots_(new RtSlot[kRtQueueSize]),
      black_box_(new Record[kBlackBoxSize]),
      channel_levels_(new ChannelLevel[kChannelMax]) {
    // Slot i je na zacatku volny pro zapis na pozici i (viz vlogRT).
    for (size_t i = 0; i < kRtQueueSize; ++i) {
        rt_slots_[i].sequence.store(i, std::memory_order_relaxed);
        rt_slots_[i].record.component[0] = '\0';
        rt_slots_[i].record.message[0] = '\0';
        rt_slots_[i].record.timestamp_us = 0;
        rt_slots_[i].record.severity = Severity::Info;
    }
    for (size_t i = 0; i < kBlackBoxSize; ++i) {
        black_box_[i].component[0] = '\0';
        black_box_[i].message[0] = '\0';
        black_box_[i].timestamp_us = 0;
        black_box_[i].severity = Severity::Info;
    }
    refreshLocalOffset();
}

Logger::~Logger() {
    stopRtFlush();
    flushRtNow();   // i kdyz flush vlakno nebezelo, nic ve fronte nezustane
    closeFile();
    // Obsluha padu uz na tento logger nesmi sahnout.
    Logger* self = this;
    g_process_logger.compare_exchange_strong(self, nullptr);
}

Logger& Logger::instance() {
    static Logger process_logger;   // inicializace staticke promenne je vlaknove bezpecna
    static const bool registered = [] {
        g_process_logger.store(&process_logger, std::memory_order_release);
        return true;
    }();
    (void)registered;
    return process_logger;
}

void dumpProcessBlackBox(Logger::BlackBoxSink sink, void* user) noexcept {
    const Logger* logger = g_process_logger.load(std::memory_order_acquire);
    if (logger) logger->dumpBlackBox(sink, user);
}

// ---- Nastaveni ------------------------------------------------------------------------------------

void Logger::setMinSeverity(Severity severity) noexcept { min_severity_.store(severity, std::memory_order_relaxed); }

Severity Logger::getMinSeverity() const noexcept { return min_severity_.load(std::memory_order_relaxed); }

void Logger::setConsole(bool enabled) noexcept { console_enabled_.store(enabled, std::memory_order_relaxed); }

Status Logger::openFile(const std::string& path, uint64_t rotate_bytes) {
    if (path.empty()) return makeError(ErrorCode::InvalidArgument, "log file path is empty");
    const fs::path file_path = util::u8path(path);

    std::lock_guard<std::mutex> lock(output_mutex_);
    if (file_.is_open()) file_.close();
    file_enabled_.store(false, std::memory_order_relaxed);
    file_path_.clear();
    file_bytes_ = 0;
    rotate_bytes_ = rotate_bytes;

    std::error_code ec;
    if (file_path.has_parent_path()) {
        fs::create_directories(file_path.parent_path(), ec);
        if (ec) return makeError(ErrorCode::Io, "cannot create directory for log file " + path + ": " + ec.message());
    }

    // Rotace pri otevreni: prilis velky soubor z minulych behu se presune na "<path>.1".
    uint64_t existing_bytes = 0;
    if (fs::exists(file_path, ec)) {
        const std::uintmax_t size = fs::file_size(file_path, ec);
        if (!ec) existing_bytes = static_cast<uint64_t>(size);
    }
    if (rotate_bytes > 0 && existing_bytes > rotate_bytes) {
        fs::path old_path = file_path;
        old_path += ".1";
        fs::remove(old_path, ec);
        fs::rename(file_path, old_path, ec);
        existing_bytes = 0;
    }

    file_.clear();
    file_.open(file_path, std::ios::app | std::ios::binary);
    if (!file_.is_open()) return makeError(ErrorCode::Io, "cannot open log file " + path);

    file_path_ = path;
    file_bytes_ = existing_bytes;
    refreshLocalOffset();
    file_enabled_.store(true, std::memory_order_relaxed);
    return okStatus();
}

void Logger::closeFile() {
    std::lock_guard<std::mutex> lock(output_mutex_);
    file_enabled_.store(false, std::memory_order_relaxed);
    if (file_.is_open()) file_.close();
    file_path_.clear();
    file_bytes_ = 0;
}

std::string Logger::filePath() const {
    std::lock_guard<std::mutex> lock(output_mutex_);
    return file_path_;
}

// Presune plny soubor na "<path>.1" a zacne novy. Volajici drzi output_mutex_.
void Logger::rotateFileLocked() {
    const fs::path file_path = util::u8path(file_path_);
    fs::path old_path = file_path;
    old_path += ".1";
    file_.close();
    std::error_code ec;
    fs::remove(old_path, ec);
    fs::rename(file_path, old_path, ec);
    file_.clear();
    // Kdyz prejmenovani selhalo (napr. soubor drzi jiny program), zacne se stejny soubor znovu
    // od nuly - log nesmi rust bez omezeni.
    file_.open(file_path, std::ios::trunc | std::ios::binary);
    file_bytes_ = 0;
    if (!file_.is_open()) file_enabled_.store(false, std::memory_order_relaxed);
}

// ---- Kanaly ---------------------------------------------------------------------------------------

Severity Logger::effectiveSeverity(const char* component) const noexcept {
    // Nejdelsi shoda: kanal sam, nebo jeho predek oddeleny teckou.
    const size_t count = channel_count_.load(std::memory_order_acquire);
    if (count > 0 && component && *component) {
        const size_t component_length = std::strlen(component);
        size_t best_length = 0;
        int best_index = -1;
        for (size_t i = 0; i < count; ++i) {
            const ChannelLevel& channel = channel_levels_[i];
            if (!channel.active.load(std::memory_order_relaxed)) continue;
            const size_t length = std::strlen(channel.name);
            if (length > component_length || length < best_length) continue;
            if (std::strncmp(channel.name, component, length) != 0) continue;
            if (length != component_length && component[length] != '.') continue;   // "samplerx" neni potomek "sampler"
            best_length = length;
            best_index = static_cast<int>(i);
        }
        if (best_index >= 0) {
            return static_cast<Severity>(channel_levels_[static_cast<size_t>(best_index)].level.load(std::memory_order_relaxed));
        }
    }
    return min_severity_.load(std::memory_order_relaxed);
}

bool Logger::shouldLog(const char* component, Severity severity) const noexcept {
    return static_cast<uint8_t>(severity) >= static_cast<uint8_t>(effectiveSeverity(component));
}

void Logger::setChannelLevel(const std::string& channel, Severity severity) {
    if (channel.empty() || channel.size() >= kComponentMax) return;
    std::lock_guard<std::mutex> lock(channel_mutex_);
    const size_t count = channel_count_.load(std::memory_order_relaxed);
    for (size_t i = 0; i < count; ++i) {
        if (channel == channel_levels_[i].name) {
            channel_levels_[i].level.store(static_cast<uint8_t>(severity), std::memory_order_relaxed);
            channel_levels_[i].active.store(true, std::memory_order_relaxed);
            return;
        }
    }
    if (count >= kChannelMax) return;   // plna tabulka: dalsi kanaly se ignoruji
    ChannelLevel& slot = channel_levels_[count];
    copyText(slot.name, kComponentMax, channel.c_str());
    slot.level.store(static_cast<uint8_t>(severity), std::memory_order_relaxed);
    slot.active.store(true, std::memory_order_relaxed);
    // Zverejnit az po zapisu jmena: ctenar bez zamku uvidi jen hotovou polozku.
    channel_count_.store(count + 1, std::memory_order_release);
}

void Logger::clearChannelLevels() {
    std::lock_guard<std::mutex> lock(channel_mutex_);
    const size_t count = channel_count_.load(std::memory_order_relaxed);
    for (size_t i = 0; i < count; ++i) channel_levels_[i].active.store(false, std::memory_order_relaxed);
}

void Logger::setChannelLevels(const std::string& spec) {
    clearChannelLevels();
    size_t item_begin = 0;
    while (item_begin <= spec.size()) {
        size_t item_end = spec.find(',', item_begin);
        if (item_end == std::string::npos) item_end = spec.size();

        // Polozka "kanal=uroven" bez mezer a tabulatoru.
        std::string item;
        for (size_t k = item_begin; k < item_end; ++k) {
            if (spec[k] != ' ' && spec[k] != '\t') item += spec[k];
        }
        const size_t equals = item.find('=');
        if (equals != std::string::npos && equals > 0 && equals + 1 < item.size()) {
            Severity severity = Severity::Info;
            if (severity_from_string(item.substr(equals + 1), severity)) {
                setChannelLevel(item.substr(0, equals), severity);
            }
        }
        item_begin = item_end + 1;
    }
}

std::string Logger::channelLevelsSpec() const {
    std::lock_guard<std::mutex> lock(channel_mutex_);
    std::string spec;
    const size_t count = channel_count_.load(std::memory_order_relaxed);
    for (size_t i = 0; i < count; ++i) {
        const ChannelLevel& channel = channel_levels_[i];
        if (!channel.active.load(std::memory_order_relaxed)) continue;
        const Severity severity = static_cast<Severity>(channel.level.load(std::memory_order_relaxed));
        if (!spec.empty()) spec += ",";
        spec += channel.name;
        spec += "=";
        spec += toLower(severity_to_string(severity));
    }
    return spec;
}

std::vector<std::string> Logger::channels() const {
    std::lock_guard<std::mutex> lock(black_box_mutex_);
    return seen_channels_;
}

// ---- Cas ------------------------------------------------------------------------------------------

// Zjisti posun mistniho casu proti UTC a ulozi ho. Vola se mimo RT (konstruktor, openFile).
// Formatovani radku pak vystaci s celociselnou aritmetikou - bez localtime(), ktere smi zamykat
// a nepatri do obsluhy padu. Zmena letniho casu za behu se projevi az po dalsim openFile().
void Logger::refreshLocalOffset() noexcept {
    const std::time_t now = std::time(nullptr);
    std::tm local{};
    std::tm utc{};
#if defined(_WIN32)
    localtime_s(&local, &now);
    gmtime_s(&utc, &now);
#else
    localtime_r(&now, &local);
    gmtime_r(&now, &utc);
#endif
    // Mistni cas a UTC se lisi nejvys o den: rozdil dni je -1, 0 nebo +1.
    int day_difference = 0;
    if (local.tm_year != utc.tm_year) {
        day_difference = (local.tm_year > utc.tm_year) ? 1 : -1;
    } else {
        day_difference = local.tm_yday - utc.tm_yday;
    }
    const int offset = day_difference * 86400 + (local.tm_hour - utc.tm_hour) * 3600 +
                       (local.tm_min - utc.tm_min) * 60 + (local.tm_sec - utc.tm_sec);
    local_offset_seconds_.store(offset, std::memory_order_relaxed);
}

// Zapise "HH:MM:SS.mmm" mistniho casu. Bez alokace a zamku (pouziva se i pri padu).
void Logger::formatClock(uint64_t timestamp_us, char* out, size_t out_size) const noexcept {
    const int64_t offset = local_offset_seconds_.load(std::memory_order_relaxed);
    const int64_t seconds = static_cast<int64_t>(timestamp_us / 1000000ull) + offset;
    const int milliseconds = static_cast<int>((timestamp_us / 1000ull) % 1000ull);
    int64_t second_of_day = seconds % 86400;
    if (second_of_day < 0) second_of_day += 86400;
    std::snprintf(out, out_size, "%02d:%02d:%02d.%03d", static_cast<int>(second_of_day / 3600),
                  static_cast<int>((second_of_day / 60) % 60), static_cast<int>(second_of_day % 60), milliseconds);
}

// ---- Vystup ---------------------------------------------------------------------------------------

// Zapise jeden radek na konzoli a do souboru. Volajici drzi output_mutex_.
void Logger::writeLine(const char* component, Severity severity, const char* message, uint64_t timestamp_us) {
    char clock[16];
    formatClock(timestamp_us, clock, sizeof(clock));
    char line[kComponentMax + kMessageMax + 64];
    int length = std::snprintf(line, sizeof(line), "[%s] [%s] [%s]: %s\n", clock, component ? component : "",
                               severity_to_string(severity), message);
    if (length <= 0) return;
    length = (std::min)(length, static_cast<int>(sizeof(line)) - 1);

    if (console_enabled_.load(std::memory_order_relaxed)) {
        std::FILE* stream = (static_cast<uint8_t>(severity) >= static_cast<uint8_t>(Severity::Warning)) ? stderr : stdout;
        std::fwrite(line, 1, static_cast<size_t>(length), stream);
        std::fflush(stream);
    }
    if (file_enabled_.load(std::memory_order_relaxed) && file_.is_open()) {
        file_.write(line, length);
        file_.flush();
        file_bytes_ += static_cast<uint64_t>(length);
        if (rotate_bytes_ > 0 && file_bytes_ > rotate_bytes_) rotateFileLocked();
    }
}

// Zapise jeden radek se zpravou libovolne delky (logFull): hlavicka radku do maleho bufferu,
// zprava primo z pameti volajiciho. Volajici drzi output_mutex_.
void Logger::writeFullLine(const char* component, Severity severity, std::string_view message, uint64_t timestamp_us) {
    char clock[16];
    formatClock(timestamp_us, clock, sizeof(clock));
    char head[kComponentMax + 64];
    int head_length = std::snprintf(head, sizeof(head), "[%s] [%.*s] [%s]: ", clock, static_cast<int>(kComponentMax - 1),
                                    component ? component : "", severity_to_string(severity));
    if (head_length <= 0) return;
    head_length = (std::min)(head_length, static_cast<int>(sizeof(head)) - 1);

    if (console_enabled_.load(std::memory_order_relaxed)) {
        std::FILE* stream = (static_cast<uint8_t>(severity) >= static_cast<uint8_t>(Severity::Warning)) ? stderr : stdout;
        std::fwrite(head, 1, static_cast<size_t>(head_length), stream);
        std::fwrite(message.data(), 1, message.size(), stream);
        std::fputc('\n', stream);
        std::fflush(stream);
    }
    if (file_enabled_.load(std::memory_order_relaxed) && file_.is_open()) {
        file_.write(head, head_length);
        file_.write(message.data(), static_cast<std::streamsize>(message.size()));
        file_.put('\n');
        file_.flush();
        file_bytes_ += static_cast<uint64_t>(head_length) + message.size() + 1;
        if (rotate_bytes_ > 0 && file_bytes_ > rotate_bytes_) rotateFileLocked();
    }
}

// Ulozi zaznam do cerne skrinky (vzdy, i pod nastavenou urovni) a eviduje jmeno kanalu.
void Logger::recordBlackBox(const char* component, Severity severity, const char* message, uint64_t timestamp_us) {
    std::lock_guard<std::mutex> lock(black_box_mutex_);
    const uint64_t write_index = black_box_write_.load(std::memory_order_relaxed);
    Record& record = black_box_[write_index % kBlackBoxSize];
    copyText(record.component, kComponentMax, component);
    copyText(record.message, kMessageMax, message);
    record.severity = severity;
    record.timestamp_us = timestamp_us;
    black_box_write_.store(write_index + 1, std::memory_order_release);

    // Evidence kanalu pro GUI: jmeno se zapise pri prvnim zaznamu.
    if (component && *component && seen_channels_.size() < 256) {
        bool known = false;
        for (const std::string& channel : seen_channels_) {
            if (channel == component) {
                known = true;
                break;
            }
        }
        if (!known) seen_channels_.emplace_back(component);
    }
}

void Logger::dumpBlackBox(BlackBoxSink sink, void* user) const noexcept {
    if (!sink) return;
    char line[kComponentMax + kMessageMax + 64];
    char clock[16];

    // 1. Posledni zaznamy, ktere uz prosly loggerem.
    const uint64_t written = black_box_write_.load(std::memory_order_acquire);
    const uint64_t first = written > kBlackBoxSize ? written - kBlackBoxSize : 0;
    for (uint64_t i = first; i < written; ++i) {
        const Record& record = black_box_[i % kBlackBoxSize];
        formatClock(record.timestamp_us, clock, sizeof(clock));
        const int length = std::snprintf(line, sizeof(line), "[%s] [%s] [%s]: %s\n", clock, record.component,
                                         severity_to_string(record.severity), record.message);
        if (length > 0) sink(line, static_cast<size_t>((std::min)(length, static_cast<int>(sizeof(line)) - 1)), user);
    }

    // 2. RT zaznamy, ktere flush jeste nevyzvedl (audio vlakno tesne pred padem). Fronta se jen
    //    prochazi, nic se nespotrebuje. Slot je hotovy, kdyz sequence == pozice + 1; rozepsany
    //    slot (zapisovatel prave formatuje) se preskoci.
    const uint64_t read_pos = rt_dequeue_pos_.load(std::memory_order_acquire);
    const uint64_t write_pos = rt_enqueue_pos_.load(std::memory_order_acquire);
    for (uint64_t pos = read_pos; pos != write_pos && pos - read_pos < kRtQueueSize; ++pos) {
        const RtSlot& slot = rt_slots_[pos & (kRtQueueSize - 1)];
        if (slot.sequence.load(std::memory_order_acquire) != pos + 1) continue;
        formatClock(slot.record.timestamp_us, clock, sizeof(clock));
        const int length = std::snprintf(line, sizeof(line), "[%s] RT [%s] [%s]: %s\n", clock, slot.record.component,
                                         severity_to_string(slot.record.severity), slot.record.message);
        if (length > 0) sink(line, static_cast<size_t>((std::min)(length, static_cast<int>(sizeof(line)) - 1)), user);
    }
}

// ---- Zapis z beznych vlaken -----------------------------------------------------------------------

void Logger::log(const char* component, Severity severity, const char* format, ...) {
    va_list args;
    va_start(args, format);
    vlog(component, severity, format, args);
    va_end(args);
}

void Logger::vlog(const char* component, Severity severity, const char* format, va_list args) {
    char message[kMessageMax];
    std::vsnprintf(message, sizeof(message), format, args);
    const uint64_t timestamp_us = util::nowMicros();

    recordBlackBox(component, severity, message, timestamp_us);   // vzdy, i pod nastavenou urovni
    if (!shouldLog(component, severity)) return;
    {
        std::lock_guard<std::mutex> lock(output_mutex_);
        writeLine(component, severity, message, timestamp_us);
    }
    // Odberatele az po zapisu a mimo zamek vystupu.
    if (subscriber_count_.load(std::memory_order_acquire) > 0) {
        LogEntry entry;
        entry.timestamp_us = static_cast<long long>(timestamp_us);
        entry.topic = component ? component : "";
        entry.sev = severity;
        entry.message = message;
        deliverToSubscribers(&entry, 1);
    }
}

void Logger::logFull(const char* component, Severity severity, std::string_view message) {
    const uint64_t timestamp_us = util::nowMicros();

    // Cerna skrinka ma zaznamy pevne delky: dostane zacatek zpravy (vzdy, i pod nastavenou urovni).
    char black_box_message[kMessageMax];
    const size_t black_box_length = (std::min)(message.size(), kMessageMax - 1);
    if (black_box_length > 0) std::memcpy(black_box_message, message.data(), black_box_length);
    black_box_message[black_box_length] = '\0';
    recordBlackBox(component, severity, black_box_message, timestamp_us);

    if (!shouldLog(component, severity)) return;
    {
        std::lock_guard<std::mutex> lock(output_mutex_);
        writeFullLine(component, severity, message, timestamp_us);
    }
    // Odberatele az po zapisu a mimo zamek vystupu.
    if (subscriber_count_.load(std::memory_order_acquire) > 0) {
        LogEntry entry;
        entry.timestamp_us = static_cast<long long>(timestamp_us);
        entry.topic = component ? component : "";
        entry.sev = severity;
        entry.message.assign(message.data(), message.size());
        deliverToSubscribers(&entry, 1);
    }
}

// ---- Zapis z real-time vlaken ---------------------------------------------------------------------

void Logger::logRT(const char* component, Severity severity, const char* format, ...) noexcept {
    va_list args;
    va_start(args, format);
    vlogRT(component, severity, format, args);
    va_end(args);
}

// Ohranicena bezzamkova fronta s vice zapisovateli a jednim ctenarem (vzor D. Vjukova, stejny
// jako midi::Queue). Kazdy slot ma cislo `sequence`:
//   sequence == pos          slot je volny pro zapisovatele, ktery ziska pozici pos
//   sequence == pos + 1      slot je zapsany a ceka na ctenare na pozici pos
//   sequence == pos + N      ctenar slot uvolnil pro dalsi kolo (N = kRtQueueSize)
// Zapisovatel si pozici zabere atomickou vymenou (CAS) na rt_enqueue_pos_, zapise data a teprve
// potom zverejni slot zapisem sequence = pos + 1. Zadny zamek, zadna alokace.
void Logger::vlogRT(const char* component, Severity severity, const char* format, va_list args) noexcept {
    uint64_t pos = rt_enqueue_pos_.load(std::memory_order_relaxed);
    RtSlot* slot = nullptr;
    for (;;) {
        slot = &rt_slots_[pos & (kRtQueueSize - 1)];
        const uint64_t sequence = slot->sequence.load(std::memory_order_acquire);
        if (sequence == pos) {
            // Slot je volny: zkus si zabrat pozici. Neuspech = predbehl nas jiny zapisovatel,
            // `pos` se pritom aktualizuje a zkousi se znovu.
            if (rt_enqueue_pos_.compare_exchange_weak(pos, pos + 1, std::memory_order_relaxed)) break;
        } else if (sequence < pos) {
            // Slot jeste drzi neprecteny zaznam z minuleho kola: fronta je plna. RT vlakno nesmi
            // cekat, proto se zprava zahodi a jen zapocita.
            rt_dropped_.fetch_add(1, std::memory_order_relaxed);
            return;
        } else {
            // Jiny zapisovatel uz tuto pozici zabral; nacti aktualni a zkus znovu.
            pos = rt_enqueue_pos_.load(std::memory_order_relaxed);
        }
    }

    // Slot je nas. Formatovani bezi na RT vlakne (vsnprintf do pevneho bufferu, bez alokace).
    Record& record = slot->record;
    std::vsnprintf(record.message, kMessageMax, format, args);
    copyText(record.component, kComponentMax, component);
    record.severity = severity;
    record.timestamp_us = util::nowMicros();

    // Zverejnit az hotovy zaznam: ctenar, ktery uvidi sequence == pos + 1, uvidi i cela data.
    slot->sequence.store(pos + 1, std::memory_order_release);
}

uint64_t Logger::rtDroppedCount() const noexcept { return rt_dropped_.load(std::memory_order_relaxed); }

// Nejstarsi hotovy zaznam fronty, nebo nullptr (fronta prazdna, nebo zapisovatel jeste pise).
// Vola jen ctenar pod rt_reader_mutex_.
const Logger::RtSlot* Logger::rtFront() const noexcept {
    const uint64_t pos = rt_dequeue_pos_.load(std::memory_order_relaxed);
    const RtSlot& slot = rt_slots_[pos & (kRtQueueSize - 1)];
    if (slot.sequence.load(std::memory_order_acquire) != pos + 1) return nullptr;
    return &slot;
}

// Uvolni nejstarsi zaznam pro dalsi kolo zapisu. Vola jen ctenar pod rt_reader_mutex_ po rtFront().
void Logger::rtPop() noexcept {
    const uint64_t pos = rt_dequeue_pos_.load(std::memory_order_relaxed);
    RtSlot& slot = rt_slots_[pos & (kRtQueueSize - 1)];
    // Nejdriv posunout cteci pozici, potom slot uvolnit: obsluha padu, ktera frontu prochazi,
    // tak nikdy neuvidi uvolneny slot jako cekajici.
    rt_dequeue_pos_.store(pos + 1, std::memory_order_release);
    slot.sequence.store(pos + kRtQueueSize, std::memory_order_release);
}

// ---- Vyprazdnovani RT fronty ----------------------------------------------------------------------

int Logger::flushRtNow() {
    if (t_in_subscriber) return 0;   // z odberatele by se cekalo na vlastni zamek

    // Jediny ctenar: flush vlakno a rucni volani se nikdy neprekryji.
    std::lock_guard<std::mutex> reader_lock(rt_reader_mutex_);

    std::vector<LogEntry> pending;   // zaznamy pro odberatele (alokace na ne-RT vlakne nevadi)
    int flushed = 0;
    for (;;) {
        pending.clear();
        int taken = 0;
        int written = 0;
        {
            std::lock_guard<std::mutex> output_lock(output_mutex_);
            while (taken < kFlushBatch) {
                const RtSlot* slot = rtFront();
                if (!slot) break;
                const Record& record = slot->record;
                // Do cerne skrinky PRED uvolnenim slotu: pad v tuto chvili zaznam neztrati
                // (nejvys ho zprava o padu uvede dvakrat).
                recordBlackBox(record.component, record.severity, record.message, record.timestamp_us);
                if (shouldLog(record.component, record.severity)) {
                    writeLine(record.component, record.severity, record.message, record.timestamp_us);
                    ++written;
                    if (subscriber_count_.load(std::memory_order_acquire) > 0) {
                        LogEntry entry;
                        entry.timestamp_us = static_cast<long long>(record.timestamp_us);
                        entry.topic = record.component;
                        entry.sev = record.severity;
                        entry.message = record.message;
                        pending.push_back(std::move(entry));
                    }
                }
                rtPop();
                ++taken;
            }
        }
        // Odberatele az po uvolneni zamku vystupu (zamky se nedrzi vnorene).
        if (!pending.empty()) deliverToSubscribers(pending.data(), static_cast<int>(pending.size()));
        flushed += written;
        if (taken < kFlushBatch) break;   // fronta je prazdna
    }
    return flushed;
}

void Logger::flushThreadMain(int period_ms) {
    std::unique_lock<std::mutex> lock(flush_wake_mutex_);
    while (!flush_stop_requested_) {
        // Ceka se na periodu, nebo na pozadavek na zastaveni (ten vlakno probudi hned).
        flush_wake_.wait_for(lock, std::chrono::milliseconds(period_ms), [this] { return flush_stop_requested_; });
        lock.unlock();
        flushRtNow();
        lock.lock();
    }
}

void Logger::startRtFlush(int period_ms) {
    if (t_in_subscriber) return;
    std::lock_guard<std::mutex> control_lock(flush_control_mutex_);
    if (flush_thread_.joinable()) return;   // uz bezi
    if (period_ms < 1) period_ms = 1;
    {
        std::lock_guard<std::mutex> lock(flush_wake_mutex_);
        flush_stop_requested_ = false;
    }
    flush_thread_ = std::thread([this, period_ms] { flushThreadMain(period_ms); });
    flush_running_.store(true, std::memory_order_release);
}

void Logger::stopRtFlush() {
    if (t_in_subscriber) return;   // odberatel muze bezet na flush vlakne: cekalo by samo na sebe
    std::lock_guard<std::mutex> control_lock(flush_control_mutex_);
    if (!flush_thread_.joinable()) return;
    {
        std::lock_guard<std::mutex> lock(flush_wake_mutex_);
        flush_stop_requested_ = true;
    }
    flush_wake_.notify_all();
    flush_thread_.join();
    flush_running_.store(false, std::memory_order_release);
    flushRtNow();   // co prislo behem zastavovani
}

bool Logger::rtFlushRunning() const noexcept { return flush_running_.load(std::memory_order_acquire); }

// ---- Odberatele -----------------------------------------------------------------------------------

Logger::SubscriberId Logger::addSubscriber(Subscriber subscriber) {
    if (!subscriber || t_in_subscriber) return 0;
    std::lock_guard<std::mutex> lock(subscriber_mutex_);
    SubscriberSlot slot;
    slot.id = next_subscriber_id_++;
    if (next_subscriber_id_ == 0) next_subscriber_id_ = 1;   // 0 je vyhrazena pro "neplatne id"
    slot.fn = std::move(subscriber);
    const SubscriberId id = slot.id;
    subscribers_.push_back(std::move(slot));
    subscriber_count_.store(static_cast<int>(subscribers_.size()), std::memory_order_release);
    return id;
}

bool Logger::removeSubscriber(SubscriberId id) {
    if (id == 0 || t_in_subscriber) return false;
    // Zamek se drzi i pri volani odberatelu, takze po jeho ziskani uz zadny odberatel nebezi.
    std::lock_guard<std::mutex> lock(subscriber_mutex_);
    for (size_t i = 0; i < subscribers_.size(); ++i) {
        if (subscribers_[i].id != id) continue;
        subscribers_.erase(subscribers_.begin() + static_cast<std::ptrdiff_t>(i));
        subscriber_count_.store(static_cast<int>(subscribers_.size()), std::memory_order_release);
        return true;
    }
    return false;
}

void Logger::clearSubscribers() {
    if (t_in_subscriber) return;
    std::lock_guard<std::mutex> lock(subscriber_mutex_);
    subscribers_.clear();
    subscriber_count_.store(0, std::memory_order_release);
}

uint64_t Logger::nestedSuppressedCount() const noexcept { return nested_suppressed_.load(std::memory_order_relaxed); }

void Logger::deliverToSubscribers(const LogEntry* entries, int count) {
    if (count <= 0) return;
    if (t_in_subscriber) {
        // Zaznam vznikl uvnitr odberatele: odberatelum se nedoruci (jinak nekonecna smycka nebo
        // cekani na vlastni zamek), jen se zapocita.
        nested_suppressed_.fetch_add(static_cast<uint64_t>(count), std::memory_order_relaxed);
        return;
    }
    std::lock_guard<std::mutex> lock(subscriber_mutex_);
    if (subscribers_.empty()) return;
    SubscriberScope scope;
    for (int i = 0; i < count; ++i) {
        for (const SubscriberSlot& slot : subscribers_) slot.fn(entries[i]);
    }
}

}  // namespace ithaca::log
