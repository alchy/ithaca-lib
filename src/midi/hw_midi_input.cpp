// @component midi
// @purpose   C++ obal MIDI vstupu: port IMidiBackend nad C vrstvou hw_midi.h, tovarna makeInput().
// @depends   midi_port
// @thread    any
//
// Obal prevadi surova jmena ovladace na jedinecna (" #2") a zpet a drzi otevreny port
// (RAII). Zpravy z vlakna adapteru jdou primo prijemci - zadna fronta ani zamek v obalu.
#include <ithaca/midi/hw_midi.h>
#include <ithaca/midi/midi_backend.h>
#include <ithaca/midi/midi_factory.h>
#include <ithaca/midi/port_names.h>

#include "hw_midi_report.h"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace ithaca::midi {

namespace {

// Precte surova jmena vsech vstupnich portu jednim volanim C vrstvy.
// Chyba: false (seznam zustane prazdny).
bool listRawNames(std::vector<std::string>& raw) {
    raw.clear();
    // Buffer se zvetsuje, dokud se seznam nevejde (bezne staci prvni pokus).
    for (size_t capacity = 4096; capacity <= (static_cast<size_t>(1) << 20); capacity *= 4) {
        std::vector<char> buffer(capacity);
        int count = 0;
        const int code = ithaca_midi_in_list(buffer.data(), buffer.size(), &count);
        if (code == ITHACA_MIDI_ERR_BUFFER_TOO_SMALL) continue;
        if (code != ITHACA_MIDI_OK) return false;
        // Jmena jsou oddelena '\0'; cte se presne `count` jmen (jmeno portu smi byt i prazdne).
        const char* cursor = buffer.data();
        for (int i = 0; i < count; ++i) {
            raw.emplace_back(cursor);
            cursor += raw.back().size() + 1;
        }
        return true;
    }
    return false;
}

class HwMidiInput final : public IMidiBackend {
public:
    HwMidiInput() = default;
    ~HwMidiInput() override { close(); }
    HwMidiInput(const HwMidiInput&) = delete;
    HwMidiInput& operator=(const HwMidiInput&) = delete;

    std::vector<std::string> ports() override {
        std::vector<std::string> raw;
        if (!listRawNames(raw)) return {};
        return uniqueNames(raw);
    }

    bool open(const std::string& name, IMidiSink& sink) override {
        close();
        std::vector<std::string> raw;
        if (!listRawNames(raw)) return false;
        const int index = findPort(uniqueNames(raw), name);
        if (index < 0) {
            ithaca_midi_report(ITHACA_MIDI_LOG_WARN, "midi: port not found: '%s'", name.c_str());
            return false;
        }
        // Jedinecne jmeno -> surove jmeno + kolikaty port tohoto jmena to je. C vrstva pak
        // jmeno najde na teze instanci ovladace, ktera port otevira.
        const std::string& raw_name = raw[static_cast<size_t>(index)];
        int occurrence = 0;
        for (int i = 0; i < index; ++i) {
            if (raw[static_cast<size_t>(i)] == raw_name) ++occurrence;
        }
        const int code = ithaca_midi_in_open_named(raw_name.c_str(), occurrence, &HwMidiInput::sinkTrampoline, &sink, &midi_);
        if (code != ITHACA_MIDI_OK) {
            midi_ = nullptr;
            return false;
        }
        port_name_ = name;
        return true;
    }

    bool openVirtual(const std::string& name, IMidiSink& sink) override {
        close();
        const int code = ithaca_midi_in_open_virtual(name.c_str(), &HwMidiInput::sinkTrampoline, &sink, &midi_);
        if (code != ITHACA_MIDI_OK) {
            midi_ = nullptr;
            return false;
        }
        port_name_ = name + " (virtual)";
        return true;
    }

    void close() override {
        if (midi_ != nullptr) {
            ithaca_midi_in_close(midi_); // blokuje; po navratu uz se onMidi nevola
            midi_ = nullptr;
        }
        port_name_.clear();
    }

    bool isOpen() const override { return midi_ != nullptr; }
    std::string portName() const override { return port_name_; }

private:
    // Bezi na vlakne MIDI adapteru: jedine neprime volani navic. Uzivatelskym ukazatelem je
    // primo prijemce.
    static void sinkTrampoline(void* user, const uint8_t* bytes, size_t count, double delta_s) {
        static_cast<IMidiSink*>(user)->onMidi(bytes, count, delta_s);
    }

    ithaca_midi_in* midi_ = nullptr;
    std::string port_name_;
};

} // namespace

std::unique_ptr<IMidiBackend> makeInput() {
    return std::make_unique<HwMidiInput>();
}

} // namespace ithaca::midi
