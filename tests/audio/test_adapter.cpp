// @component audio-tests
// @purpose   Testy zvukoveho adapteru bez zarizeni: vycet nespadne, neexistujici zarizeni vrati chybu, stop je bezpecny.
// @depends   audio, audio_port
//
// Zadny test tady neotvira skutecne zarizeni (ani vstup - na macOS by se system ptal na
// pristup k mikrofonu). Otevreni vychoziho vystupu zkousi test_audio_device.
#include <doctest.h>

#include <ithaca/audio/audio_backend.h>
#include <ithaca/audio/audio_capture.h>
#include <ithaca/audio/audio_factory.h>
#include <ithaca/audio/hw_audio.h>

#include <cstdint>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

using namespace ithaca::audio;

namespace {

const char* const kMissingDevice = "ithaca-test-device-that-does-not-exist-xyz";

struct SilentSource final : IAudioCallback {
    void render(float* interleaved_stereo, uint32_t frames) noexcept override {
        std::memset(interleaved_stereo, 0, sizeof(float) * 2 * frames);
    }
};

struct NullSink final : ICaptureSink {
    void captured(const float*, uint32_t, int) noexcept override {}
};

void silentRender(void*, float* interleaved, uint32_t frames) {
    std::memset(interleaved, 0, sizeof(float) * 2 * frames);
}

void ignoreCapture(void*, const float*, uint32_t, int) {}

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

ithaca_audio_spec validSpec() {
    ithaca_audio_spec spec{};
    spec.device_index = -1;
    spec.sample_rate = 48000;
    spec.block_size = 256;
    spec.channels = 2;
    return spec;
}

} // namespace

TEST_CASE("makeOutput: novy adapter nebezi a stop je bezpecny") {
    std::unique_ptr<IAudioBackend> output = makeOutput();
    REQUIRE(output != nullptr);
    CHECK_FALSE(output->running());
    CHECK(output->deviceName().empty());
    CHECK(output->info().name.empty());
    CHECK(output->info().sample_rate == 0);
    output->stop();
    output->stop(); // opakovane
    CHECK_FALSE(output->running());
}

TEST_CASE("makeOutput: vycet zarizeni nespadne") {
    std::unique_ptr<IAudioBackend> output = makeOutput();
    std::vector<DeviceInfo> devices;
    std::string error;
    const bool ok = output->listDevices(devices, &error);
    if (!ok) {
        // Stroj bez zvukoveho podsystemu: chyba s textem, nic nespadne.
        CHECK_FALSE(error.empty());
        MESSAGE("POZNAMKA: vycet vystupu selhal: ", error);
        return;
    }
    CHECK(error.empty());
    MESSAGE("zvukovych vystupu: ", devices.size());
    int defaults = 0;
    for (const DeviceInfo& device : devices) {
        MESSAGE("  ", device.name, " [", device.backend, "] ", device.sample_rate, " Hz",
                device.is_default ? " (vychozi)" : "");
        CHECK_FALSE(device.name.empty());
        CHECK_FALSE(device.backend.empty());
        if (device.is_default) ++defaults;
    }
    CHECK(defaults <= 1);
    CHECK(output->listDevices(devices, nullptr)); // err smi byt nullptr
}

TEST_CASE("makeOutput: neexistujici zarizeni a nesmyslny spec vrati false") {
    std::unique_ptr<IAudioBackend> output = makeOutput();
    SilentSource source;

    AudioSpec spec;
    spec.device_name = kMissingDevice;
    CHECK_FALSE(output->start(spec, source));
    CHECK_FALSE(output->running());
    CHECK(output->deviceName().empty());

    AudioSpec broken;
    broken.sample_rate = 0;
    CHECK_FALSE(output->start(broken, source));
    broken = AudioSpec{};
    broken.block_size = 0;
    CHECK_FALSE(output->start(broken, source));
    CHECK_FALSE(output->running());
    output->stop();
}

TEST_CASE("makeCapture: vycet nespadne, neexistujici vstup vrati chybu s textem") {
    std::unique_ptr<IAudioCapture> capture = makeCapture();
    REQUIRE(capture != nullptr);
    CHECK_FALSE(capture->running());
    capture->stop();

    std::vector<CaptureDevice> devices;
    std::string error;
    if (capture->listDevices(devices, error)) {
        MESSAGE("zvukovych vstupu: ", devices.size());
        for (size_t i = 0; i < devices.size(); ++i) {
            CHECK(devices[i].index == static_cast<int>(i));
            CHECK_FALSE(devices[i].name.empty());
        }
    } else {
        CHECK_FALSE(error.empty());
    }

    NullSink sink;
    CaptureSpec spec;
    spec.device_name = kMissingDevice;
    CHECK_FALSE(capture->start(spec, sink, error));
    CHECK_FALSE(error.empty());
    CHECK_FALSE(capture->running());

    spec = CaptureSpec{};
    spec.device = 100000;
    error.clear();
    CHECK_FALSE(capture->start(spec, sink, error));
    CHECK_FALSE(error.empty());

    spec = CaptureSpec{};
    spec.channels = 0;
    CHECK_FALSE(capture->start(spec, sink, error));
    CHECK(error == ithaca_audio_error_text(ITHACA_AUDIO_ERR_INVALID_ARGUMENT));
}

TEST_CASE("hw_audio: neplatne argumenty vraci kod chyby") {
    ithaca_audio_stream* stream = reinterpret_cast<ithaca_audio_stream*>(static_cast<uintptr_t>(1));
    ithaca_audio_spec spec = validSpec();

    CHECK(ithaca_audio_open_output(nullptr, &silentRender, nullptr, &stream) == ITHACA_AUDIO_ERR_INVALID_ARGUMENT);
    CHECK(stream == nullptr); // vystup se pri chybe vynuluje
    CHECK(ithaca_audio_open_output(&spec, nullptr, nullptr, &stream) == ITHACA_AUDIO_ERR_INVALID_ARGUMENT);
    CHECK(ithaca_audio_open_output(&spec, &silentRender, nullptr, nullptr) == ITHACA_AUDIO_ERR_INVALID_ARGUMENT);
    CHECK(ithaca_audio_open_input(&spec, nullptr, nullptr, &stream) == ITHACA_AUDIO_ERR_INVALID_ARGUMENT);

    spec.sample_rate = 0;
    CHECK(ithaca_audio_open_output(&spec, &silentRender, nullptr, &stream) == ITHACA_AUDIO_ERR_INVALID_ARGUMENT);
    spec = validSpec();
    spec.channels = 0;
    CHECK(ithaca_audio_open_output(&spec, &silentRender, nullptr, &stream) == ITHACA_AUDIO_ERR_INVALID_ARGUMENT);
    spec = validSpec();
    spec.block_size = 0; // vystup potrebuje velikost bloku
    CHECK(ithaca_audio_open_output(&spec, &silentRender, nullptr, &stream) == ITHACA_AUDIO_ERR_INVALID_ARGUMENT);
    spec = validSpec();
    spec.periods = -1;
    CHECK(ithaca_audio_open_output(&spec, &silentRender, nullptr, &stream) == ITHACA_AUDIO_ERR_INVALID_ARGUMENT);

    CHECK(ithaca_audio_start(nullptr) == ITHACA_AUDIO_ERR_INVALID_ARGUMENT);
    CHECK(ithaca_audio_stop(nullptr) == ITHACA_AUDIO_ERR_INVALID_ARGUMENT);
    ithaca_audio_device_info info;
    CHECK(ithaca_audio_info(nullptr, &info) == ITHACA_AUDIO_ERR_INVALID_ARGUMENT);
    ithaca_audio_close(nullptr); // povoleno

    int count = -1;
    CHECK(ithaca_audio_list_outputs(nullptr, 4, &count) == ITHACA_AUDIO_ERR_INVALID_ARGUMENT);
    CHECK(ithaca_audio_list_outputs(&info, 1, nullptr) == ITHACA_AUDIO_ERR_INVALID_ARGUMENT);
    CHECK(ithaca_audio_list_inputs(&info, -1, &count) == ITHACA_AUDIO_ERR_INVALID_ARGUMENT);
}

TEST_CASE("hw_audio: vycet s malou kapacitou vrati celkovy pocet") {
    int total = -1;
    const int code = ithaca_audio_list_outputs(nullptr, 0, &total);
    if (code != ITHACA_AUDIO_OK) {
        CHECK(total == 0);
        MESSAGE("POZNAMKA: vycet vystupu selhal: ", ithaca_audio_error_text(code));
        return;
    }
    REQUIRE(total >= 0);
    if (total == 0) {
        MESSAGE("POZNAMKA: zadny zvukovy vystup.");
        return;
    }
    // Kapacita 1: zapise se jedna polozka, pocet je porad celkovy.
    ithaca_audio_device_info first;
    int count = -1;
    REQUIRE(ithaca_audio_list_outputs(&first, 1, &count) == ITHACA_AUDIO_OK);
    CHECK(count == total);
    CHECK(first.index == 0);
    CHECK(first.name[0] != '\0');
    CHECK(first.backend[0] != '\0');
}

TEST_CASE("hw_audio: neexistujici zarizeni a hlaseni pres prijemce") {
    Reports reports;
    ithaca_audio_set_log_hook(&collectReport, &reports);

    ithaca_audio_stream* stream = nullptr;
    ithaca_audio_spec spec = validSpec();
    spec.device_name = kMissingDevice;
    const int by_name = ithaca_audio_open_output(&spec, &silentRender, nullptr, &stream);
    CHECK((by_name == ITHACA_AUDIO_ERR_NO_DEVICE || by_name == ITHACA_AUDIO_ERR_NO_BACKEND));
    CHECK(stream == nullptr);

    spec = validSpec();
    spec.device_index = 100000;
    const int by_index = ithaca_audio_open_output(&spec, &silentRender, nullptr, &stream);
    CHECK((by_index == ITHACA_AUDIO_ERR_NO_DEVICE || by_index == ITHACA_AUDIO_ERR_NO_BACKEND));
    CHECK(stream == nullptr);

    const int input = ithaca_audio_open_input(&spec, &ignoreCapture, nullptr, &stream);
    CHECK((input == ITHACA_AUDIO_ERR_NO_DEVICE || input == ITHACA_AUDIO_ERR_NO_BACKEND));
    CHECK(stream == nullptr);

    ithaca_audio_set_log_hook(nullptr, nullptr);

    // Kazde selhani ohlasilo duvod (misto budouciho logu).
    REQUIRE(reports.messages.size() == 3);
    if (by_name == ITHACA_AUDIO_ERR_NO_DEVICE) {
        CHECK(reports.messages[0].find(kMissingDevice) != std::string::npos);
        CHECK(reports.levels[0] == ITHACA_AUDIO_LOG_WARN);
    }

    // Bez prijemce se hlaseni zahazuji a nic nespadne.
    CHECK(ithaca_audio_open_output(&spec, &silentRender, nullptr, &stream) != ITHACA_AUDIO_OK);
}

TEST_CASE("hw_audio: texty chyb") {
    CHECK(std::string(ithaca_audio_error_text(ITHACA_AUDIO_OK)) == "ok");
    for (int code = ITHACA_AUDIO_OK; code <= ITHACA_AUDIO_ERR_OUT_OF_MEMORY; ++code) {
        const char* text = ithaca_audio_error_text(code);
        REQUIRE(text != nullptr);
        CHECK(text[0] != '\0');
        CHECK(std::string(text) != "unknown error");
    }
    CHECK(std::string(ithaca_audio_error_text(12345)) == "unknown error");
    CHECK(std::string(ithaca_audio_error_text(-1)) == "unknown error");
}
