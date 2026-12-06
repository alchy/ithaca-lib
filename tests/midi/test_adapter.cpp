// @component midi-tests
// @purpose   Testy adapteru MIDI bez zarizeni: vycet nespadne, neexistujici port vrati chybu, zavirani je bezpecne.
// @depends   midi, midi_port
#include <doctest.h>

#include <ithaca/midi/hw_midi.h>
#include <ithaca/midi/midi_backend.h>
#include <ithaca/midi/midi_factory.h>

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

using namespace ithaca::midi;

namespace {

const char* const kMissingPort = "ithaca-test-port-that-does-not-exist-xyz";

struct NullSink final : IMidiSink {
    void onMidi(const uint8_t*, size_t, double) override {}
};

void ignoreMessage(void*, const uint8_t*, size_t, double) {}

// Posbirana hlaseni adapteru (nahrada loggeru).
struct Reports {
    std::vector<std::string> messages;
    std::vector<int> levels;
};

void collectReport(void* user, int level, const char* message) {
    Reports* reports = static_cast<Reports*>(user);
    reports->levels.push_back(level);
    reports->messages.push_back(message);
}

} // namespace

TEST_CASE("makeInput: novy adapter je zavreny a zavirani je bezpecne") {
    std::unique_ptr<IMidiBackend> midi = makeInput();
    REQUIRE(midi != nullptr);
    CHECK_FALSE(midi->isOpen());
    CHECK(midi->portName().empty());
    midi->close();
    midi->close(); // opakovane zavreni
    CHECK_FALSE(midi->isOpen());
}

TEST_CASE("makeInput: vycet portu nespadne a jmena jsou jedinecna") {
    std::unique_ptr<IMidiBackend> midi = makeInput();
    const std::vector<std::string> ports = midi->ports();
    MESSAGE("MIDI vstupu: ", ports.size());
    for (size_t i = 0; i < ports.size(); ++i) {
        MESSAGE("  ", i, ": ", ports[i]);
        for (size_t j = 0; j < i; ++j) CHECK(ports[i] != ports[j]);
    }
}

TEST_CASE("makeInput: neexistujici port vrati false a adapter zustane zavreny") {
    std::unique_ptr<IMidiBackend> midi = makeInput();
    NullSink sink;
    CHECK_FALSE(midi->open(kMissingPort, sink));
    CHECK_FALSE(midi->isOpen());
    CHECK(midi->portName().empty());
    CHECK_FALSE(midi->open("", sink));
    midi->close();
}

TEST_CASE("hw_midi: neplatne argumenty vraci kod chyby") {
    ithaca_midi_in* midi = reinterpret_cast<ithaca_midi_in*>(static_cast<uintptr_t>(1));
    CHECK(ithaca_midi_in_open(0, nullptr, nullptr, &midi) == ITHACA_MIDI_ERR_INVALID_ARGUMENT);
    CHECK(midi == nullptr); // vystup se pri chybe vynuluje
    CHECK(ithaca_midi_in_open(-1, &ignoreMessage, nullptr, &midi) == ITHACA_MIDI_ERR_INVALID_ARGUMENT);
    CHECK(ithaca_midi_in_open(0, &ignoreMessage, nullptr, nullptr) == ITHACA_MIDI_ERR_INVALID_ARGUMENT);
    CHECK(ithaca_midi_in_open_named(nullptr, 0, &ignoreMessage, nullptr, &midi) == ITHACA_MIDI_ERR_INVALID_ARGUMENT);
    CHECK(ithaca_midi_in_open_named("x", -1, &ignoreMessage, nullptr, &midi) == ITHACA_MIDI_ERR_INVALID_ARGUMENT);
    CHECK(ithaca_midi_in_open_virtual("", &ignoreMessage, nullptr, &midi) == ITHACA_MIDI_ERR_INVALID_ARGUMENT);
    CHECK(ithaca_midi_in_open_virtual(nullptr, &ignoreMessage, nullptr, &midi) == ITHACA_MIDI_ERR_INVALID_ARGUMENT);

    int count = -1;
    char names[8];
    CHECK(ithaca_midi_in_list(nullptr, 8, &count) == ITHACA_MIDI_ERR_INVALID_ARGUMENT);
    CHECK(ithaca_midi_in_list(names, 0, &count) == ITHACA_MIDI_ERR_INVALID_ARGUMENT);
    CHECK(ithaca_midi_in_list(names, sizeof(names), nullptr) == ITHACA_MIDI_ERR_INVALID_ARGUMENT);
    ithaca_midi_in_close(nullptr); // povoleno
}

TEST_CASE("hw_midi: seznam jmen jednim volanim, konec seznamu a maly buffer") {
    std::vector<char> names(64 * 1024, 'x');
    int count = -1;
    const int code = ithaca_midi_in_list(names.data(), names.size(), &count);
    if (code != ITHACA_MIDI_OK) {
        // Stroj bez ovladace MIDI: chyba se ohlasi kodem, nic nespadne.
        CHECK(code == ITHACA_MIDI_ERR_DRIVER);
        CHECK(count == 0);
        MESSAGE("POZNAMKA: ovladac MIDI neni k dispozici (", ithaca_midi_error_text(code), ")");
        return;
    }
    REQUIRE(count >= 0);
    // Projdi presne `count` jmen; za poslednim musi byt prazdny retezec (konec seznamu).
    const char* cursor = names.data();
    size_t total = 0;
    for (int i = 0; i < count; ++i) {
        const size_t length = std::strlen(cursor);
        total += length + 1;
        cursor += length + 1;
    }
    CHECK(*cursor == '\0');
    REQUIRE(total + 1 <= names.size());

    if (count > 0) {
        // Buffer o bajt mensi nez je potreba: chyba, ale pocet portu se dozvime.
        std::vector<char> small(total, 'x');
        int small_count = -1;
        CHECK(ithaca_midi_in_list(small.data(), small.size(), &small_count) == ITHACA_MIDI_ERR_BUFFER_TOO_SMALL);
        CHECK(small_count == count);
        CHECK(small[0] == '\0');
        // Buffer presne na miru projde.
        std::vector<char> exact(total + 1, 'x');
        CHECK(ithaca_midi_in_list(exact.data(), exact.size(), &small_count) == ITHACA_MIDI_OK);
    } else {
        MESSAGE("POZNAMKA: zadny MIDI vstup, test maleho bufferu se nespustil.");
        CHECK(names[0] == '\0');
    }
}

TEST_CASE("hw_midi: neexistujici port a hlaseni pres prijemce") {
    Reports reports;
    ithaca_midi_set_log_hook(&collectReport, &reports);

    ithaca_midi_in* midi = nullptr;
    const int by_index = ithaca_midi_in_open(100000, &ignoreMessage, nullptr, &midi);
    CHECK((by_index == ITHACA_MIDI_ERR_NO_PORT || by_index == ITHACA_MIDI_ERR_DRIVER));
    CHECK(midi == nullptr);
    const int by_name = ithaca_midi_in_open_named(kMissingPort, 0, &ignoreMessage, nullptr, &midi);
    CHECK((by_name == ITHACA_MIDI_ERR_NO_PORT || by_name == ITHACA_MIDI_ERR_DRIVER));
    CHECK(midi == nullptr);

    ithaca_midi_set_log_hook(nullptr, nullptr);

    // Kazde selhani ohlasilo duvod (misto budouciho logu).
    REQUIRE(reports.messages.size() >= 2);
    bool mentions_port = false;
    for (const std::string& message : reports.messages) {
        if (message.find(kMissingPort) != std::string::npos) mentions_port = true;
    }
    if (by_name == ITHACA_MIDI_ERR_NO_PORT) CHECK(mentions_port);
    for (int level : reports.levels) CHECK(level >= ITHACA_MIDI_LOG_WARN);

    // Bez prijemce se hlaseni zahazuji a nic nespadne.
    CHECK(ithaca_midi_in_open_named(kMissingPort, 0, &ignoreMessage, nullptr, &midi) != ITHACA_MIDI_OK);
}

TEST_CASE("hw_midi: texty chyb") {
    CHECK(std::string(ithaca_midi_error_text(ITHACA_MIDI_OK)) == "ok");
    for (int code = ITHACA_MIDI_OK; code <= ITHACA_MIDI_ERR_OUT_OF_MEMORY; ++code) {
        const char* text = ithaca_midi_error_text(code);
        REQUIRE(text != nullptr);
        CHECK(text[0] != '\0');
        CHECK(std::string(text) != "unknown error");
    }
    CHECK(std::string(ithaca_midi_error_text(12345)) == "unknown error");
    CHECK(std::string(ithaca_midi_error_text(-1)) == "unknown error");
}
