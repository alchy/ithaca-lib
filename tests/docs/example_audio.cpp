// @component audio_port-tests
// @purpose   Priklad ze stranky docs/api/audio.md (cast mezi znackami), prelozeny a spusteny jako test.
// @depends   audio_port
#include <doctest.h>

// [example-begin]
#include <ithaca/audio/audio_backend.h>
#include <ithaca/audio/fake_audio.h>   // v aplikaci: <ithaca/audio/audio_factory.h> a audio::makeOutput()

#include <atomic>
#include <cstdint>
#include <string>
#include <vector>

namespace example {

using namespace ithaca;

// Zdroj zvuku. render() bezi na ZVUKOVEM vlakne: zadne zamky, alokace ani I/O.
// S GUI si vymenuje jen atomiky.
class Silence final : public audio::IAudioCallback {
public:
    void render(float* interleaved_stereo, uint32_t frames) noexcept override {
        for (uint32_t i = 0; i < frames * 2; ++i) interleaved_stereo[i] = 0.0f;
        blocks_.fetch_add(1, std::memory_order_relaxed);
    }
    int blocks() const { return blocks_.load(); }

private:
    std::atomic<int> blocks_{0};
};

// Spusti vystup na zarizeni ulozenem JMENEM; kdyz uz neexistuje, pouzije vychozi.
inline bool startOutput(audio::IAudioBackend& backend, const std::string& saved_device, int block_size,
                        audio::IAudioCallback& source) {
    audio::AudioSpec spec;
    spec.sample_rate = 48000;
    spec.block_size = block_size;
    spec.device_name = saved_device;
    if (backend.start(spec, source)) return true;
    spec.device_name.clear(); // vychozi zarizeni systemu
    return backend.start(spec, source);
}

} // namespace example
// [example-end]

TEST_CASE("priklad docs/api/audio.md: start jmenem, zmena bloku, stop") {
    ithaca::audio::FakeAudioBackend backend; // v aplikaci: auto backend = ithaca::audio::makeOutput();
    example::Silence source;

    // Vycet zarizeni jen na zadost (start, tlacitko RESCAN) - ne kazdy snimek.
    std::vector<ithaca::audio::DeviceInfo> devices;
    std::string error;
    REQUIRE(backend.listDevices(devices, &error));
    REQUIRE(devices.size() == 1);

    // Ulozene zarizeni uz neexistuje -> vychozi.
    REQUIRE(example::startOutput(backend, "Odpojena karta", 256, source));
    CHECK(backend.running());
    CHECK(backend.deviceName() == devices[0].name);
    CHECK(backend.pump(4) == 4); // falesny adapter: bloky na vyzadani misto zvukoveho vlakna
    CHECK(source.blocks() == 4);

    // Zmena velikosti bloku: stop() (vraci az po dobehu render) a start() s novym spec.
    backend.stop();
    REQUIRE(example::startOutput(backend, devices[0].name, 512, source));
    CHECK(backend.info().period_frames == 512);
    backend.stop();
    CHECK_FALSE(backend.running());
    CHECK(backend.deviceName() == devices[0].name); // jmeno plati i po stop()
}
