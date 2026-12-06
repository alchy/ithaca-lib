// @component audio_port-tests
// @purpose   Testy portu zvukoveho vystupu a vstupu pres falesne adaptery (bez zarizeni).
// @depends   audio_port
#include <doctest.h>

#include <ithaca/audio/audio_backend.h>
#include <ithaca/audio/audio_capture.h>
#include <ithaca/audio/fake_audio.h>

#include <cstdint>
#include <string>
#include <vector>

using namespace ithaca::audio;

namespace {

// Zdroj, ktery pise znamou hodnotu a pocita volani.
struct CountingSource final : IAudioCallback {
    int calls = 0;
    uint32_t last_frames = 0;
    float value = 0.25f;

    void render(float* interleaved_stereo, uint32_t frames) noexcept override {
        for (uint32_t i = 0; i < frames * 2; ++i) interleaved_stereo[i] = value;
        ++calls;
        last_frames = frames;
    }
};

struct CountingSink final : ICaptureSink {
    int calls = 0;
    uint32_t frames_total = 0;
    int last_channels = 0;
    float last_sample = 0.0f;

    void captured(const float* interleaved, uint32_t frames, int channels) noexcept override {
        ++calls;
        frames_total += frames;
        last_channels = channels;
        last_sample = interleaved[frames * static_cast<uint32_t>(channels) - 1];
    }
};

} // namespace

TEST_CASE("AudioSpec a DeviceInfo: vychozi hodnoty a bufferMs") {
    const AudioSpec spec;
    CHECK(spec.device_name.empty()); // prazdne = vychozi zarizeni
    CHECK(spec.sample_rate == 48000);
    CHECK(spec.block_size == 256);
    CHECK_FALSE(spec.exclusive);
    CHECK_FALSE(spec.variable_block);
    CHECK(spec.periods == 0);

    DeviceInfo info;
    CHECK(info.bufferMs() == doctest::Approx(0.0f)); // neznama frekvence
    info.sample_rate = 48000;
    info.period_frames = 480;
    info.periods = 3;
    CHECK(info.bufferMs() == doctest::Approx(30.0f));

    const CaptureSpec capture;
    CHECK(capture.device == -1);
    CHECK(capture.sample_rate == 48000);
    CHECK(capture.channels == 2);
    CHECK(capture.device_name.empty());
}

TEST_CASE("FakeAudioBackend: start, bloky na vyzadani, stop") {
    FakeAudioBackend backend;
    CountingSource source;

    CHECK_FALSE(backend.running());
    CHECK(backend.deviceName().empty());
    CHECK(backend.info().name.empty());
    backend.stop(); // stop na nespustenem proudu je bezpecny
    CHECK(backend.pump(3) == 0);

    AudioSpec spec;
    spec.block_size = 128;
    REQUIRE(backend.start(spec, source));
    CHECK(backend.running());
    CHECK(backend.deviceName() == "Fake Output");
    CHECK(backend.info().period_frames == 128);
    CHECK(backend.info().sample_rate == 48000);
    CHECK(backend.info().is_default);

    CHECK(backend.pump(5) == 5);
    CHECK(source.calls == 5);
    CHECK(source.last_frames == 128u);
    REQUIRE(backend.lastBlock().size() == 256u);
    CHECK(backend.lastBlock().front() == doctest::Approx(0.25f));
    CHECK(backend.lastBlock().back() == doctest::Approx(0.25f));

    backend.stop();
    CHECK_FALSE(backend.running());
    CHECK(backend.pump(1) == 0);              // po stop() uz se zdroj nevola
    CHECK(source.calls == 5);
    CHECK(backend.deviceName() == "Fake Output"); // jmeno plati i po stop()
    CHECK(backend.info().name.empty());       // info je prazdne, kdyz proud nebezi
}

TEST_CASE("FakeAudioBackend: zmena bloku = stop a start s novym spec") {
    FakeAudioBackend backend;
    CountingSource source;
    AudioSpec spec;
    spec.block_size = 256;
    REQUIRE(backend.start(spec, source));
    backend.pump(1);
    CHECK(source.last_frames == 256u);

    spec.block_size = 64;
    REQUIRE(backend.start(spec, source)); // start na bezicim proudu ho nejdriv zastavi
    backend.pump(1);
    CHECK(source.last_frames == 64u);
    CHECK(backend.startCount() == 2);
    CHECK(backend.spec().block_size == 64);
}

TEST_CASE("FakeAudioBackend: vyber zarizeni PRESNYM jmenem") {
    FakeAudioBackend backend;
    DeviceInfo speakers;
    speakers.name = "Speakers";
    DeviceInfo interface_a;
    interface_a.name = "USB Interface";
    interface_a.is_default = true;
    backend.setDevices({speakers, interface_a});

    std::vector<DeviceInfo> devices;
    std::string error = "x";
    REQUIRE(backend.listDevices(devices, &error));
    CHECK(error.empty());
    REQUIRE(devices.size() == 2);
    CHECK(backend.listDevices(devices, nullptr)); // err smi byt nullptr; polozky se pridavaji
    CHECK(devices.size() == 4);
    CHECK(backend.listCallCount() == 2);

    CountingSource source;
    AudioSpec spec;
    REQUIRE(backend.start(spec, source)); // prazdne jmeno = vychozi zarizeni
    CHECK(backend.deviceName() == "USB Interface");

    spec.device_name = "Speakers";
    REQUIRE(backend.start(spec, source));
    CHECK(backend.deviceName() == "Speakers");

    spec.device_name = "Speak"; // podretezec nestaci
    CHECK_FALSE(backend.start(spec, source));
    CHECK_FALSE(backend.running());
    CHECK(backend.deviceName() == "Speakers"); // posledni otevrene zarizeni

    backend.setDevices({});
    spec.device_name.clear();
    CHECK_FALSE(backend.start(spec, source)); // zadne zarizeni
}

TEST_CASE("FakeAudioBackend: nesmyslny spec se odmitne") {
    FakeAudioBackend backend;
    CountingSource source;
    AudioSpec spec;
    spec.block_size = 0;
    CHECK_FALSE(backend.start(spec, source));
    spec.block_size = 256;
    spec.sample_rate = -1;
    CHECK_FALSE(backend.start(spec, source));
}

TEST_CASE("FakeAudioCapture: vycet, start, predani dat, stop") {
    FakeAudioCapture capture;
    CountingSink sink;
    std::string error;

    std::vector<CaptureDevice> devices;
    REQUIRE(capture.listDevices(devices, error));
    REQUIRE(devices.size() == 1);
    CHECK(devices[0].name == "Fake Input");
    CHECK(devices[0].is_default);

    const float samples[8] = {0.1f, 0.2f, 0.3f, 0.4f, 0.5f, 0.6f, 0.7f, 0.8f};
    CHECK_FALSE(capture.feed(samples, 4)); // nahravani nebezi
    capture.stop();                        // bezpecne

    CaptureSpec spec;
    spec.channels = 2;
    REQUIRE(capture.start(spec, sink, error));
    CHECK(capture.running());
    REQUIRE(capture.feed(samples, 4));
    CHECK(sink.calls == 1);
    CHECK(sink.frames_total == 4u);
    CHECK(sink.last_channels == 2);
    CHECK(sink.last_sample == doctest::Approx(0.8f));

    capture.stop();
    CHECK_FALSE(capture.running());
    CHECK_FALSE(capture.feed(samples, 4));
    CHECK(sink.calls == 1);
}

TEST_CASE("FakeAudioCapture: vyber zarizeni jmenem ma prednost pred indexem") {
    FakeAudioCapture capture;
    capture.setDevices({CaptureDevice{0, "Mic", true}, CaptureDevice{1, "Line In", false}});
    CountingSink sink;
    std::string error;

    CaptureSpec spec;
    spec.device = 1;
    REQUIRE(capture.start(spec, sink, error));
    spec.device = 7;
    CHECK_FALSE(capture.start(spec, sink, error));
    CHECK_FALSE(error.empty());
    CHECK_FALSE(capture.running());

    spec.device_name = "Line In"; // jmeno ma prednost, spatny index nevadi
    REQUIRE(capture.start(spec, sink, error));
    CHECK(error.empty());
    spec.device_name = "Line";
    CHECK_FALSE(capture.start(spec, sink, error));

    spec = CaptureSpec{};
    spec.channels = 0;
    CHECK_FALSE(capture.start(spec, sink, error));
}
