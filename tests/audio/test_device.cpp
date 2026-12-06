// @component audio-tests
// @purpose   Test zvukoveho adapteru se skutecnym vystupem: bloky ticha, pevna velikost bloku, zaruka stop().
// @depends   audio, audio_port
//
// Test ma vlastni main(): kdyz stroj nema zadny zvukovy vystup (CI), skonci kodem 77 a CTest
// ho oznaci jako preskoceny (Skipped), ne jako chybu.
//
// Nic slysitelneho se neprehrava: zdroj pise jen nuly. Vstup (mikrofon) se tu neotvira -
// na macOS by se system ptal na povoleni.
#define DOCTEST_CONFIG_IMPLEMENT
#include <doctest.h>

#include <ithaca/audio/audio_backend.h>
#include <ithaca/audio/audio_factory.h>
#include <ithaca/audio/hw_audio.h>

#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include <thread>
#include <vector>

using namespace ithaca::audio;

namespace {

const int kSkipExitCode = 77; // shodne se SKIP_RETURN_CODE v tests/audio/CMakeLists.txt
const std::chrono::milliseconds kDeadline(5000);

// Zdroj ticha, ktery si jen atomicky poznamenava, co se delo (bez zamku a alokace).
struct SilenceProbe final : IAudioCallback {
    std::atomic<int> blocks{0};
    std::atomic<bool> inside{false};      // prave bezi render()
    std::atomic<uint32_t> min_frames{UINT32_MAX};
    std::atomic<uint32_t> max_frames{0};

    void render(float* interleaved_stereo, uint32_t frames) noexcept override {
        inside.store(true);
        std::memset(interleaved_stereo, 0, sizeof(float) * 2 * frames); // ticho
        if (frames < min_frames.load()) min_frames.store(frames);
        if (frames > max_frames.load()) max_frames.store(frames);
        blocks.fetch_add(1);
        inside.store(false);
    }

    void reset() {
        blocks.store(0);
        min_frames.store(UINT32_MAX);
        max_frames.store(0);
    }
};

// Ceka na aspon `wanted` bloku nejdele kDeadline (zadne pevne uspani).
bool waitForBlocks(const std::atomic<int>& blocks, int wanted) {
    const auto deadline = std::chrono::steady_clock::now() + kDeadline;
    while (std::chrono::steady_clock::now() < deadline) {
        if (blocks.load() >= wanted) return true;
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    return false;
}

// Trampolina pro test C vrstvy.
void probeRender(void* user, float* interleaved, uint32_t frames) {
    static_cast<SilenceProbe*>(user)->render(interleaved, frames);
}

} // namespace

TEST_CASE("vychozi vystup: bloky ticha pevne velikosti, stop() ceka na dobeh render()") {
    std::unique_ptr<IAudioBackend> output = makeOutput();
    SilenceProbe probe;

    AudioSpec spec; // prazdne jmeno = vychozi zarizeni
    spec.sample_rate = 48000;
    spec.block_size = 256;
    REQUIRE(output->start(spec, probe));
    CHECK(output->running());
    CHECK_FALSE(output->deviceName().empty());

    const DeviceInfo info = output->info();
    MESSAGE("otevreno: ", info.name, " [", info.backend, "] ", info.sample_rate, " Hz, perioda ", info.period_frames,
            " x ", info.periods, " = ", info.bufferMs(), " ms");
    CHECK(info.name == output->deviceName());
    CHECK_FALSE(info.backend.empty());
    CHECK(info.sample_rate > 0);
    CHECK(info.period_frames > 0);
    CHECK(info.periods > 0);

    REQUIRE_MESSAGE(waitForBlocks(probe.blocks, 8), "zvukove vlakno nevolalo render() do ", kDeadline.count(), " ms");
    output->stop();

    // Zaruka 1: po navratu ze stop() uz render() nebezi a nezavola se.
    CHECK_FALSE(probe.inside.load());
    const int blocks_after_stop = probe.blocks.load();
    std::this_thread::sleep_for(std::chrono::milliseconds(60));
    CHECK(probe.blocks.load() == blocks_after_stop);
    CHECK_FALSE(output->running());

    // Zaruka 2: pevny blok - kazde volani dostalo presne block_size framu.
    CHECK(probe.min_frames.load() == 256u);
    CHECK(probe.max_frames.load() == 256u);

    // Jmeno plati i po stop(), info je prazdne.
    CHECK(output->deviceName() == info.name);
    CHECK(output->info().name.empty());
}

TEST_CASE("zmena velikosti bloku: stop() a start() s novym spec, opakovane") {
    std::unique_ptr<IAudioBackend> output = makeOutput();
    SilenceProbe probe;
    const int block_sizes[] = {128, 512, 256};
    for (int block_size : block_sizes) {
        probe.reset();
        AudioSpec spec;
        spec.block_size = block_size;
        REQUIRE(output->start(spec, probe));
        REQUIRE(waitForBlocks(probe.blocks, 4));
        output->stop();
        CHECK_FALSE(probe.inside.load());
        CHECK(probe.min_frames.load() == static_cast<uint32_t>(block_size));
        CHECK(probe.max_frames.load() == static_cast<uint32_t>(block_size));
    }

    // start() na bezicim proudu ho sam zastavi a otevre znovu.
    AudioSpec spec;
    spec.block_size = 256;
    REQUIRE(output->start(spec, probe));
    probe.reset();
    spec.block_size = 384;
    REQUIRE(output->start(spec, probe));
    probe.reset();
    REQUIRE(waitForBlocks(probe.blocks, 4));
    output->stop();
    CHECK(probe.max_frames.load() == 384u);
}

TEST_CASE("vyber zarizeni PRESNYM jmenem z vyctu") {
    std::unique_ptr<IAudioBackend> output = makeOutput();
    std::vector<DeviceInfo> devices;
    std::string error;
    REQUIRE_MESSAGE(output->listDevices(devices, &error), error);
    REQUIRE_FALSE(devices.empty());

    SilenceProbe probe;
    for (const DeviceInfo& device : devices) {
        probe.reset();
        AudioSpec spec;
        spec.device_name = device.name;
        const bool started = output->start(spec, probe);
        if (!started) {
            // Zarizeni ve vyctu, ktere prave nejde otevrit (odpojene, obsazene), neni chyba knihovny.
            MESSAGE("POZNAMKA: zarizeni '", device.name, "' neslo otevrit, preskakuji.");
            continue;
        }
        CHECK(output->deviceName() == device.name);
        CHECK(waitForBlocks(probe.blocks, 2));
        output->stop();
    }

    // Podretezec jmena zarizeni neotevre.
    const std::string& full_name = devices.front().name;
    if (full_name.size() > 1) {
        AudioSpec spec;
        spec.device_name = full_name.substr(0, full_name.size() - 1);
        bool is_other_device = false;
        for (const DeviceInfo& device : devices) {
            if (device.name == spec.device_name) is_other_device = true;
        }
        if (!is_other_device) {
            CHECK_FALSE(output->start(spec, probe));
            CHECK_FALSE(output->running());
        }
    }
}

TEST_CASE("variable_block: bloky podle zarizeni a volba periods") {
    std::unique_ptr<IAudioBackend> output = makeOutput();
    SilenceProbe probe;
    AudioSpec spec;
    spec.block_size = 256;
    spec.variable_block = true;
    spec.periods = 2;
    REQUIRE(output->start(spec, probe));
    REQUIRE(waitForBlocks(probe.blocks, 4));
    const DeviceInfo info = output->info();
    output->stop();
    CHECK(probe.min_frames.load() > 0u);
    MESSAGE("variable_block: bloky ", probe.min_frames.load(), " az ", probe.max_frames.load(), " framu, perioda ",
            info.period_frames, " x ", info.periods);
}

TEST_CASE("hw_audio (C vrstva): open -> start -> stop -> start -> stop -> close") {
    SilenceProbe probe;
    ithaca_audio_spec spec{};
    spec.device_index = -1;
    spec.sample_rate = 48000;
    spec.block_size = 256;
    spec.channels = 2;

    ithaca_audio_stream* stream = nullptr;
    REQUIRE(ithaca_audio_open_output(&spec, &probeRender, &probe, &stream) == ITHACA_AUDIO_OK);
    REQUIRE(stream != nullptr);

    // Otevreny, ale nespusteny proud callback nevola; stop na nem nic nedela.
    std::this_thread::sleep_for(std::chrono::milliseconds(30));
    CHECK(probe.blocks.load() == 0);
    CHECK(ithaca_audio_stop(stream) == ITHACA_AUDIO_OK);

    ithaca_audio_device_info info;
    REQUIRE(ithaca_audio_info(stream, &info) == ITHACA_AUDIO_OK);
    CHECK(info.name[0] != '\0');
    CHECK(info.index == -1); // otevreno jako vychozi zarizeni
    CHECK(info.is_default == 1);
    CHECK(info.sample_rate > 0);

    for (int round = 0; round < 2; ++round) {
        probe.reset();
        REQUIRE(ithaca_audio_start(stream) == ITHACA_AUDIO_OK);
        CHECK(ithaca_audio_start(stream) == ITHACA_AUDIO_OK); // start na bezicim proudu nevadi
        REQUIRE(waitForBlocks(probe.blocks, 4));
        REQUIRE(ithaca_audio_stop(stream) == ITHACA_AUDIO_OK);
        // Po navratu ze stop uz callback nebezi a nezavola se.
        CHECK_FALSE(probe.inside.load());
        const int blocks_after_stop = probe.blocks.load();
        std::this_thread::sleep_for(std::chrono::milliseconds(60));
        CHECK(probe.blocks.load() == blocks_after_stop);
        CHECK(probe.max_frames.load() == 256u);
    }
    ithaca_audio_close(stream);
}

int main(int argc, char** argv) {
    // Zkouska: je tu vubec nejaky zvukovy vystup? (Stroj bez zvukove karty, CI.)
    int count = 0;
    const int code = ithaca_audio_list_outputs(nullptr, 0, &count);
    if (code != ITHACA_AUDIO_OK || count == 0) {
        std::printf("PRESKOCENO: zadne zvukove vystupni zarizeni (%s).\n", ithaca_audio_error_text(code));
        return kSkipExitCode;
    }
    doctest::Context context(argc, argv);
    return context.run();
}
