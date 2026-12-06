// @component audio
// @purpose   C++ obal zvukoveho vystupu: port IAudioBackend nad C vrstvou hw_audio.h, tovarna makeOutput().
// @depends   audio_port
// @thread    any
//
// Obal je tenky: prevede AudioSpec na ithaca_audio_spec, drzi ukazatel na proud (RAII) a
// zvukova data jen preposila - zadny mezibuffer, zamek ani kopie. C vrstva bere spec pri
// otevreni, proto start() proud vzdy zavre a otevre znovu (zmena bloku nebo zarizeni).
#include <ithaca/audio/audio_backend.h>
#include <ithaca/audio/audio_factory.h>
#include <ithaca/audio/hw_audio.h>

#include "hw_audio_report.h"

#include <atomic>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace ithaca::audio {

namespace {

// Prevede polozku C vrstvy na typ portu.
DeviceInfo toDeviceInfo(const ithaca_audio_device_info& raw) {
    DeviceInfo info;
    info.name = raw.name;
    info.backend = raw.backend;
    info.is_default = raw.is_default != 0;
    info.sample_rate = raw.sample_rate;
    info.period_frames = raw.period_frames;
    info.periods = raw.periods;
    info.exclusive = raw.exclusive != 0;
    return info;
}

class HwAudioOutput final : public IAudioBackend {
public:
    HwAudioOutput() = default;
    ~HwAudioOutput() override { stop(); }
    HwAudioOutput(const HwAudioOutput&) = delete;
    HwAudioOutput& operator=(const HwAudioOutput&) = delete;

    bool listDevices(std::vector<DeviceInfo>& out, std::string* err) override {
        if (err != nullptr) err->clear();
        // Prvni volani zjisti pocet, druhe naplni pole (seznam se mezitim muze zmenit,
        // proto se bere mensi z obou poctu).
        int count = 0;
        int code = ithaca_audio_list_outputs(nullptr, 0, &count);
        std::vector<ithaca_audio_device_info> raw(static_cast<size_t>(count > 0 ? count : 0));
        if (code == ITHACA_AUDIO_OK && count > 0) {
            int filled = 0;
            code = ithaca_audio_list_outputs(raw.data(), count, &filled);
            if (filled < count) count = filled;
        }
        if (code != ITHACA_AUDIO_OK) {
            if (err != nullptr) *err = ithaca_audio_error_text(code);
            return false;
        }
        for (int i = 0; i < count; ++i) out.push_back(toDeviceInfo(raw[static_cast<size_t>(i)]));
        return true;
    }

    bool start(const AudioSpec& spec, IAudioCallback& source) override {
        stop();

        ithaca_audio_spec raw{};
        raw.device_index = -1;
        raw.device_name = spec.device_name.empty() ? nullptr : spec.device_name.c_str();
        raw.sample_rate = spec.sample_rate;
        raw.block_size = spec.block_size;
        raw.channels = 2; // port je vzdy prokladane stereo
        raw.exclusive = spec.exclusive ? 1 : 0;
        raw.variable_block = spec.variable_block ? 1 : 0;
        raw.periods = spec.periods;

        // Uzivatelskym ukazatelem je primo zdroj: zvukove vlakno neprochazi pres tento objekt.
        int code = ithaca_audio_open_output(&raw, &HwAudioOutput::renderTrampoline, &source, &stream_);
        if (code != ITHACA_AUDIO_OK) {
            stream_ = nullptr;
            return false; // duvod uz ohlasila C vrstva
        }
        ithaca_audio_device_info opened{};
        ithaca_audio_info(stream_, &opened);
        device_name_ = opened.name;

        code = ithaca_audio_start(stream_);
        if (code != ITHACA_AUDIO_OK) {
            ithaca_audio_close(stream_);
            stream_ = nullptr;
            return false;
        }
        running_.store(true);
        const DeviceInfo current = toDeviceInfo(opened);
        ithaca_audio_report(ITHACA_AUDIO_LOG_INFO, "Audio start: %s SR=%d block=%d | %s%s, period %d x %d = buffer %.1f ms",
                            device_name_.c_str(), spec.sample_rate, spec.block_size, current.backend.c_str(),
                            current.exclusive ? " exclusive" : "", current.period_frames, current.periods,
                            static_cast<double>(current.bufferMs()));
        return true;
    }

    void stop() override {
        if (stream_ != nullptr) {
            ithaca_audio_stop(stream_);  // vraci az po dobehu posledniho render()
            ithaca_audio_close(stream_);
            stream_ = nullptr;
        }
        running_.store(false);
    }

    bool running() const override { return running_.load(); }
    std::string deviceName() const override { return device_name_; }

    DeviceInfo info() const override {
        if (stream_ == nullptr) return DeviceInfo{};
        ithaca_audio_device_info raw{};
        if (ithaca_audio_info(stream_, &raw) != ITHACA_AUDIO_OK) return DeviceInfo{};
        return toDeviceInfo(raw);
    }

private:
    // Bezi na ZVUKOVEM vlakne: jedine neprime volani navic, nic dalsiho.
    static void renderTrampoline(void* user, float* interleaved, uint32_t frames) {
        static_cast<IAudioCallback*>(user)->render(interleaved, frames);
    }

    ithaca_audio_stream* stream_ = nullptr;
    std::atomic<bool> running_{false};
    std::string device_name_;
};

} // namespace

std::unique_ptr<IAudioBackend> makeOutput() {
    return std::make_unique<HwAudioOutput>();
}

} // namespace ithaca::audio
