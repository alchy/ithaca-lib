// @component midi
// @purpose   Implementace C rozhrani hw_midi.h nad RtMidi (jediny soubor, ktery RtMidi vklada).
// @depends   -
// @thread    any
//
// Zamerne jednoduchy primocary kod: ploche funkce, jedna mala struktura, zadna dedicnost.
// RtMidi hlasi chyby vyjimkami - kazda funkce je zachyti a prevede na kod chyby, ven z teto
// vrstvy zadna vyjimka neunikne.
//
// Platformy: macOS (CoreMIDI) overeno. Windows (WinMM) a Linux (ALSA) jsou napsane podle
// stareho projektu, ale v tomto projektu zatim NEJSOU OVERENE.
#include <ithaca/midi/hw_midi.h>

#include "hw_midi_report.h"

#include <RtMidi.h>

#if defined(__APPLE__)
#include <CoreFoundation/CoreFoundation.h>
#include <atomic>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <mutex>
#include <thread>
#endif

#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <new>
#include <string>
#include <vector>

// ---- Hlaseni (budouci napojeni na logger) --------------------------------------------------

namespace {
ithaca_midi_log_fn g_log_fn = nullptr;
void* g_log_user = nullptr;
} // namespace

extern "C" void ithaca_midi_set_log_hook(ithaca_midi_log_fn fn, void* user) {
    g_log_fn = fn;
    g_log_user = user;
}

extern "C" void ithaca_midi_report(int level, const char* format, ...) {
    if (g_log_fn == nullptr || format == nullptr) return;
    char message[512];
    va_list args;
    va_start(args, format);
    std::vsnprintf(message, sizeof(message), format, args);
    va_end(args);
    g_log_fn(g_log_user, level, message);
}

// ---- Otevreny vstup ------------------------------------------------------------------------

struct ithaca_midi_in {
    RtMidiIn* driver = nullptr;
    ithaca_midi_in_fn fn = nullptr;
    void* user = nullptr;
};

namespace {

// Bezi na vlakne RtMidi. Jen preposle bajty prijemci - bez alokace, zamku a hlaseni.
void onRtMidiMessage(double delta_s, std::vector<unsigned char>* message, void* user) {
    ithaca_midi_in* midi = static_cast<ithaca_midi_in*>(user);
    if (midi == nullptr || midi->fn == nullptr || message == nullptr || message->empty()) return;
    midi->fn(midi->user, message->data(), message->size(), delta_s);
}

// RtMidi vypisuje varovani na stderr; tichy prijemce chyb to vypne (chyby hlasime sami).
void onRtMidiError(RtMidiError::Type, const std::string&, void*) {}

#if defined(__APPLE__)
// Priznak ukoncovani procesu mimo samotny objekt CoreMidiRunLoop: chrani proti volani
// ensureCoreMidiReady()/sync() z pozdnich statickych destruktoru po zaniku runloopu.
std::atomic<bool> g_coremidi_shutting_down{false};

// Na macOS CoreMIDI dorucuje oznameni o pripojeni/odpojeni zarizeni z MIDIServeru do CFRunLoop
// toho vlakna, ktere jako prvni zavolalo MIDIClientCreate(). RtMidi vytvari klienta line pri
// prvni konstrukci RtMidiIn; kdyz to probehne na docasnem worker vlakne (napr. uloha skenu
// zarizeni), zanikne s vlaknem i jeho CFRunLoop a vnitrni cache CoreMIDI (MIDIGetNumberOfSources)
// zustane zmrazena az do restartu procesu.
//
// Proto pri prvnim pouziti MIDI spustime jedno vyhrazene vlakno s trvalym CFRunLoop, na nem
// inicializujeme singleton klienta RtMidi a pred kazdym vyctem/otevrenim pockame na otoceni
// tohoto CFRunLoop. Nepouzivame hlavni vlakno (v CLI/testech nemusi bezet jeho CFRunLoop)
// ani MIDIRestart() (ten by shodil otevrene porty v jinych aplikacich).
//
// Omezeni:
// - Dynamicke odmapovani knihovny/pluginu (dlclose) neni podporovano (procesni CoreMIDI runloop
//   a staticky CoreMidiClientSingleton v RtMidi ziji po dobu behu procesu).
// - Pokud jiny kod v procesu vytvori vlastni RtMidiIn/RtMidiOut drive nez prvni volani
//   ithaca_midi_*, CoreMIDI pripne notifikace k jeho vlaknu a tento CoreMidiRunLoop obejde.
class CoreMidiRunLoop {
public:
    CoreMidiRunLoop() noexcept {
        bool failed = false;
        try {
            thread_ = std::thread([this] { run(); });
            {
                std::unique_lock<std::mutex> lock(mutex_);
                cv_.wait(lock, [this] { return ready_; });
                failed = stopped_;
            }
            if (failed && thread_.joinable()) {
                thread_.join();
            }
        } catch (...) {
            try {
                std::lock_guard<std::mutex> lock(mutex_);
                stop_requested_ = true;
                if (!stopped_ && runloop_ != nullptr && wake_source_ != nullptr) {
                    CFRunLoopSourceSignal(wake_source_);
                    CFRunLoopWakeUp(runloop_);
                }
                stopped_ = true;
            } catch (...) {
            }
            failed = true;
            try {
                if (thread_.joinable() && thread_.get_id() != std::this_thread::get_id()) {
                    thread_.join();
                }
            } catch (...) {
            }
        }
        if (failed) {
            try {
                ithaca_midi_report(ITHACA_MIDI_LOG_WARN,
                                   "midi: CoreMIDI runloop init failed; hot-plug refresh may be unavailable");
            } catch (...) {
            }
        }
    }

    ~CoreMidiRunLoop() {
        g_coremidi_shutting_down.store(true, std::memory_order_release);
        try {
            {
                std::lock_guard<std::mutex> lock(mutex_);
                stop_requested_ = true;
                if (!stopped_ && runloop_ != nullptr && wake_source_ != nullptr) {
                    CFRunLoopSourceSignal(wake_source_);
                    CFRunLoopWakeUp(runloop_);
                }
            }
            cv_.notify_all();
            if (thread_.joinable()) {
                if (thread_.get_id() == std::this_thread::get_id()) {
                    thread_.detach();
                } else {
                    thread_.join();
                }
            }
            {
                std::unique_lock<std::mutex> lock(mutex_);
                sync_cv_.wait(lock, [this] { return active_syncs_ == 0; });
            }
        } catch (...) {
        }
    }

    CoreMidiRunLoop(const CoreMidiRunLoop&) = delete;
    CoreMidiRunLoop& operator=(const CoreMidiRunLoop&) = delete;

    // Zajisti jedno dokoncene otoceni vyhrazeneho CFRunLoop a overi, ze smycka prubezne bezi
    // (udalosti uz dorucene do jejiho portu jsou zpracovane; nezaruci vycerpani asynchronnich
    // zprav, ktere MIDIServer teprve posila).
    void sync() noexcept {
        if (g_coremidi_shutting_down.load(std::memory_order_acquire)) return;
        try {
            std::unique_lock<std::mutex> lock(mutex_);
            if (g_coremidi_shutting_down.load(std::memory_order_acquire) ||
                stopped_ || stop_requested_ || runloop_ == nullptr || wake_source_ == nullptr) {
                return;
            }
            if (std::this_thread::get_id() == thread_id_) return;
            ++active_syncs_;
            const std::uint64_t target = ++requested_gen_;
            CFRunLoopSourceSignal(wake_source_);
            CFRunLoopWakeUp(runloop_);
            cv_.wait(lock, [this, target] {
                return stopped_ || stop_requested_ || completed_gen_ >= target;
            });
            --active_syncs_;
            if (active_syncs_ == 0) {
                sync_cv_.notify_all();
            }
        } catch (...) {
        }
    }

private:
    static void onWake(void* info) {
        CoreMidiRunLoop* self = static_cast<CoreMidiRunLoop*>(info);
        bool should_stop = false;
        {
            std::lock_guard<std::mutex> lock(self->mutex_);
            self->pending_gen_ = self->requested_gen_;
            should_stop = self->stop_requested_;
        }
        if (should_stop) {
            CFRunLoopStop(CFRunLoopGetCurrent());
        }
    }

    static void onBeforeWaiting(CFRunLoopObserverRef, CFRunLoopActivity, void* info) {
        CoreMidiRunLoop* self = static_cast<CoreMidiRunLoop*>(info);
        bool notify = false;
        {
            std::lock_guard<std::mutex> lock(self->mutex_);
            if (self->completed_gen_ < self->pending_gen_) {
                self->completed_gen_ = self->pending_gen_;
                notify = true;
            }
        }
        if (notify) {
            self->cv_.notify_all();
        }
    }

    void run() {
        CFRunLoopRef rl = CFRunLoopGetCurrent();
        CFRetain(rl);

        CFRunLoopSourceContext source_ctx{};
        source_ctx.info = this;
        source_ctx.perform = &CoreMidiRunLoop::onWake;
        CFRunLoopSourceRef source = CFRunLoopSourceCreate(kCFAllocatorDefault, 0, &source_ctx);

        CFRunLoopObserverContext observer_ctx{};
        observer_ctx.info = this;
        CFRunLoopObserverRef observer =
            CFRunLoopObserverCreate(kCFAllocatorDefault, kCFRunLoopBeforeWaiting, true, 0,
                                    &CoreMidiRunLoop::onBeforeWaiting, &observer_ctx);

        const bool attached = (source != nullptr && observer != nullptr);
        if (attached) {
            CFRunLoopAddSource(rl, source, kCFRunLoopDefaultMode);
            CFRunLoopAddObserver(rl, observer, kCFRunLoopDefaultMode);
        }

        // Prvni instance RtMidiIn na tomto vlakne pripne klienta CoreMIDI k nasemu CFRunLoop
        // a zaroven bezpecne inicializuje vnitrni staticky singleton RtMidi.
        bool primed = false;
        if (attached) {
            try {
                RtMidiIn prime;
                primed = (prime.getCurrentApi() == RtMidi::MACOSX_CORE);
            } catch (...) {
                primed = false;
            }
        }

        bool enter_loop = false;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            thread_id_ = std::this_thread::get_id();
            if (primed && !stop_requested_) {
                runloop_ = rl;
                wake_source_ = source;
                enter_loop = true;
            } else {
                stopped_ = true;
            }
            ready_ = true;
        }
        cv_.notify_all();

        if (enter_loop) {
            CFRunLoopRun();
        }

        {
            std::lock_guard<std::mutex> lock(mutex_);
            stopped_ = true;
            runloop_ = nullptr;
            wake_source_ = nullptr;
        }
        cv_.notify_all();

        if (attached) {
            CFRunLoopRemoveObserver(rl, observer, kCFRunLoopDefaultMode);
            CFRunLoopRemoveSource(rl, source, kCFRunLoopDefaultMode);
        }
        if (observer != nullptr) {
            CFRunLoopObserverInvalidate(observer);
            CFRelease(observer);
        }
        if (source != nullptr) {
            CFRunLoopSourceInvalidate(source);
            CFRelease(source);
        }
        CFRelease(rl);
    }

    std::mutex mutex_;
    std::condition_variable cv_;
    std::condition_variable sync_cv_;
    bool ready_ = false;
    bool stop_requested_ = false;
    bool stopped_ = false;
    std::size_t active_syncs_ = 0;
    std::uint64_t requested_gen_ = 0;
    std::uint64_t pending_gen_ = 0;
    std::uint64_t completed_gen_ = 0;
    std::thread::id thread_id_{};
    CFRunLoopRef runloop_ = nullptr;
    CFRunLoopSourceRef wake_source_ = nullptr;
    std::thread thread_;
};

// Zajisti bezici CFRunLoop pro CoreMIDI a jedno jeho dokoncene otoceni pred praci s porty.
void ensureCoreMidiReady() noexcept {
    if (g_coremidi_shutting_down.load(std::memory_order_acquire)) return;
    static CoreMidiRunLoop runloop;
    runloop.sync();
}
#else
void ensureCoreMidiReady() noexcept {}
#endif

// Zavre port a zrusi ovladac; zadna vyjimka neunikne.
void destroyDriver(RtMidiIn* driver) noexcept {
    if (driver == nullptr) return;
    // closePort() umi na Windows (WinMM) hlasit chybu ovladace vyjimkou; port je v tu chvili
    // stejne zavreny.
    try {
        if (driver->isPortOpen()) driver->closePort();
    } catch (...) {
    }
    try {
        delete driver;
    } catch (...) {
    }
}

// Spolecna priprava: nova instance ovladace s nastavenym prijemcem zprav.
// Callback a filtr typu se nastavuji PRED otevrenim portu (zadna zprava se neztrati).
// SysEx, casovani a active sensing se ignoruji: s povolenym SysExem RtMidi na Windows
// predava ovladaci vstupni buffery a closePort() pak na nekterych ovladacich zamrzne.
int createInput(ithaca_midi_in_fn fn, void* user, ithaca_midi_in** out_midi) {
    ithaca_midi_in* midi = new (std::nothrow) ithaca_midi_in();
    if (midi == nullptr) return ITHACA_MIDI_ERR_OUT_OF_MEMORY;
    midi->fn = fn;
    midi->user = user;
    ensureCoreMidiReady();
    try {
        midi->driver = new RtMidiIn();
        midi->driver->setCallback(&onRtMidiMessage, midi);
        midi->driver->ignoreTypes(true, true, true);
    } catch (const RtMidiError& error) {
        ithaca_midi_report(ITHACA_MIDI_LOG_ERROR, "midi: driver init failed (%s)", error.getMessage().c_str());
        destroyDriver(midi->driver);
        delete midi;
        return ITHACA_MIDI_ERR_DRIVER;
    } catch (...) {
        destroyDriver(midi->driver);
        delete midi;
        return ITHACA_MIDI_ERR_DRIVER;
    }
    *out_midi = midi;
    return ITHACA_MIDI_OK;
}

// Otevre port s indexem `index` na pripravene instanci; pri chybe instanci zrusi.
int openPortAt(ithaca_midi_in* midi, unsigned int index, ithaca_midi_in** out) {
    try {
        const std::string name = midi->driver->getPortName(index);
        midi->driver->openPort(index);
        ithaca_midi_report(ITHACA_MIDI_LOG_INFO, "midi: opened port '%s'", name.c_str());
    } catch (const RtMidiError& error) {
        ithaca_midi_report(ITHACA_MIDI_LOG_ERROR, "midi: cannot open port (%s)", error.getMessage().c_str());
        destroyDriver(midi->driver);
        delete midi;
        return ITHACA_MIDI_ERR_OPEN_FAILED;
    } catch (...) {
        destroyDriver(midi->driver);
        delete midi;
        return ITHACA_MIDI_ERR_OPEN_FAILED;
    }
    *out = midi;
    return ITHACA_MIDI_OK;
}

} // namespace

// ---- Vycet portu ---------------------------------------------------------------------------

extern "C" int ithaca_midi_in_list(char* names, size_t capacity, int* count) {
    if (names == nullptr || capacity == 0 || count == nullptr) return ITHACA_MIDI_ERR_INVALID_ARGUMENT;
    *count = 0;
    names[0] = '\0';
    ensureCoreMidiReady();
    try {
        RtMidiIn driver;
        driver.setErrorCallback(&onRtMidiError, nullptr);
        const unsigned int port_count = driver.getPortCount();
        size_t used = 0;
        bool fits = true;
        for (unsigned int i = 0; i < port_count; ++i) {
            const std::string name = driver.getPortName(i);
            // Jmeno + jeho '\0' + zaverecne '\0' seznamu se musi vejit.
            if (used + name.size() + 2 > capacity) {
                fits = false;
                continue;
            }
            std::memcpy(names + used, name.c_str(), name.size() + 1);
            used += name.size() + 1;
        }
        *count = static_cast<int>(port_count);
        if (!fits) {
            names[0] = '\0';
            return ITHACA_MIDI_ERR_BUFFER_TOO_SMALL;
        }
        names[used] = '\0'; // prazdny retezec = konec seznamu
        return ITHACA_MIDI_OK;
    } catch (const RtMidiError& error) {
        ithaca_midi_report(ITHACA_MIDI_LOG_ERROR, "midi: cannot list ports (%s)", error.getMessage().c_str());
    } catch (...) {
    }
    *count = 0;
    names[0] = '\0';
    return ITHACA_MIDI_ERR_DRIVER;
}

// ---- Otevreni a zavreni --------------------------------------------------------------------

extern "C" int ithaca_midi_in_open(int index, ithaca_midi_in_fn fn, void* user, ithaca_midi_in** out) {
    if (out == nullptr) return ITHACA_MIDI_ERR_INVALID_ARGUMENT;
    *out = nullptr;
    if (fn == nullptr || index < 0) return ITHACA_MIDI_ERR_INVALID_ARGUMENT;

    ithaca_midi_in* midi = nullptr;
    const int code = createInput(fn, user, &midi);
    if (code != ITHACA_MIDI_OK) return code;

    unsigned int port_count = 0;
    try {
        port_count = midi->driver->getPortCount();
    } catch (...) {
        port_count = 0;
    }
    if (static_cast<unsigned int>(index) >= port_count) {
        ithaca_midi_report(ITHACA_MIDI_LOG_WARN, "midi: no port with index %d", index);
        destroyDriver(midi->driver);
        delete midi;
        return ITHACA_MIDI_ERR_NO_PORT;
    }
    return openPortAt(midi, static_cast<unsigned int>(index), out);
}

extern "C" int ithaca_midi_in_open_named(const char* raw_name, int occurrence, ithaca_midi_in_fn fn, void* user,
                                         ithaca_midi_in** out) {
    if (out == nullptr) return ITHACA_MIDI_ERR_INVALID_ARGUMENT;
    *out = nullptr;
    if (fn == nullptr || raw_name == nullptr || occurrence < 0) return ITHACA_MIDI_ERR_INVALID_ARGUMENT;

    ithaca_midi_in* midi = nullptr;
    const int code = createInput(fn, user, &midi);
    if (code != ITHACA_MIDI_OK) return code;

    // Jmeno se hleda na TEZE instanci, ktera port otevira. Presna shoda, zadny podretezec.
    int found_index = -1;
    try {
        const unsigned int port_count = midi->driver->getPortCount();
        int seen = 0;
        for (unsigned int i = 0; i < port_count; ++i) {
            if (midi->driver->getPortName(i) != raw_name) continue;
            if (seen == occurrence) {
                found_index = static_cast<int>(i);
                break;
            }
            ++seen;
        }
    } catch (...) {
        found_index = -1;
    }
    if (found_index < 0) {
        ithaca_midi_report(ITHACA_MIDI_LOG_WARN, "midi: port not found: '%s' (occurrence %d)", raw_name, occurrence);
        destroyDriver(midi->driver);
        delete midi;
        return ITHACA_MIDI_ERR_NO_PORT;
    }
    return openPortAt(midi, static_cast<unsigned int>(found_index), out);
}

extern "C" int ithaca_midi_in_open_virtual(const char* name, ithaca_midi_in_fn fn, void* user, ithaca_midi_in** out) {
    if (out == nullptr) return ITHACA_MIDI_ERR_INVALID_ARGUMENT;
    *out = nullptr;
    if (fn == nullptr || name == nullptr || name[0] == '\0') return ITHACA_MIDI_ERR_INVALID_ARGUMENT;

#if defined(_WIN32)
    // WinMM virtualni porty neumi (RtMidi by jen vypsalo varovani a port by nevznikl).
    (void)user;
    ithaca_midi_report(ITHACA_MIDI_LOG_WARN, "midi: virtual ports are not supported on Windows");
    return ITHACA_MIDI_ERR_UNSUPPORTED;
#else
    ithaca_midi_in* midi = nullptr;
    const int code = createInput(fn, user, &midi);
    if (code != ITHACA_MIDI_OK) return code;
    try {
        // Prazdny backend RtMidi (system bez podporovaneho ovladace) port nevytvori a nevyhodi.
        // (isPortOpen() tu pouzit nejde: u virtualniho portu vraci RtMidi vzdy false.)
        if (midi->driver->getCurrentApi() == RtMidi::RTMIDI_DUMMY) {
            destroyDriver(midi->driver);
            delete midi;
            return ITHACA_MIDI_ERR_UNSUPPORTED;
        }
        midi->driver->openVirtualPort(name);
        ithaca_midi_report(ITHACA_MIDI_LOG_INFO, "midi: virtual port '%s'", name);
    } catch (const RtMidiError& error) {
        ithaca_midi_report(ITHACA_MIDI_LOG_ERROR, "midi: cannot create virtual port (%s)", error.getMessage().c_str());
        destroyDriver(midi->driver);
        delete midi;
        return ITHACA_MIDI_ERR_OPEN_FAILED;
    } catch (...) {
        destroyDriver(midi->driver);
        delete midi;
        return ITHACA_MIDI_ERR_OPEN_FAILED;
    }
    *out = midi;
    return ITHACA_MIDI_OK;
#endif
}

extern "C" void ithaca_midi_in_close(ithaca_midi_in* midi) {
    if (midi == nullptr) return;
    destroyDriver(midi->driver); // blokuje, dokud ovladac port nezavre
    delete midi;
}

extern "C" const char* ithaca_midi_error_text(int code) {
    switch (code) {
        case ITHACA_MIDI_OK: return "ok";
        case ITHACA_MIDI_ERR_INVALID_ARGUMENT: return "invalid argument";
        case ITHACA_MIDI_ERR_DRIVER: return "MIDI driver failed";
        case ITHACA_MIDI_ERR_NO_PORT: return "no such MIDI port";
        case ITHACA_MIDI_ERR_OPEN_FAILED: return "cannot open the MIDI port";
        case ITHACA_MIDI_ERR_UNSUPPORTED: return "not supported on this platform";
        case ITHACA_MIDI_ERR_BUFFER_TOO_SMALL: return "buffer too small";
        case ITHACA_MIDI_ERR_OUT_OF_MEMORY: return "out of memory";
        default: return "unknown error";
    }
}
