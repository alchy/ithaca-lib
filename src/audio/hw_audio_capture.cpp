// @component audio
// @purpose   C++ obal zvukoveho vstupu: port IAudioCapture nad C vrstvou hw_audio.h, tovarna makeCapture().
// @depends   audio_port
// @thread    any
//
// Stejne tenky jako obal vystupu: zadny mezibuffer, data z karty jdou primo prijemci.
#include <ithaca/audio/audio_capture.h>
#include <ithaca/audio/audio_factory.h>
#include <ithaca/audio/hw_audio.h>

#include <atomic>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace ithaca::audio {

namespace {

class HwAudioCapture final : public IAudioCapture {
public:
    HwAudioCapture() = default;
    ~HwAudioCapture() override { stop(); }
    HwAudioCapture(const HwAudioCapture&) = delete;
    HwAudioCapture& operator=(const HwAudioCapture&) = delete;

    bool listDevices(std::vector<CaptureDevice>& out, std::string& err) override {
        err.clear();
        int count = 0;
        int code = ithaca_audio_list_inputs(nullptr, 0, &count);
        std::vector<ithaca_audio_device_info> raw(static_cast<size_t>(count > 0 ? count : 0));
        if (code == ITHACA_AUDIO_OK && count > 0) {
            int filled = 0;
            code = ithaca_audio_list_inputs(raw.data(), count, &filled);
            if (filled < count) count = filled;
        }
        if (code != ITHACA_AUDIO_OK) {
            err = ithaca_audio_error_text(code);
            return false;
        }
        for (int i = 0; i < count; ++i) {
            const ithaca_audio_device_info& item = raw[static_cast<size_t>(i)];
            out.push_back(CaptureDevice{item.index, item.name, item.is_default != 0});
        }
        return true;
    }

    bool start(const CaptureSpec& spec, ICaptureSink& sink, std::string& err) override {
        stop();
        err.clear();

        ithaca_audio_spec raw{};
        raw.device_index = spec.device;
        raw.device_name = spec.device_name.empty() ? nullptr : spec.device_name.c_str();
        raw.sample_rate = spec.sample_rate;
        raw.block_size = 0; // velikost bloku nahravani se necha na zarizeni
        raw.channels = spec.channels;

        int code = ithaca_audio_open_input(&raw, &HwAudioCapture::captureTrampoline, &sink, &stream_);
        if (code == ITHACA_AUDIO_OK) {
            code = ithaca_audio_start(stream_);
            if (code != ITHACA_AUDIO_OK) {
                ithaca_audio_close(stream_);
            }
        }
        if (code != ITHACA_AUDIO_OK) {
            stream_ = nullptr;
            err = ithaca_audio_error_text(code);
            return false;
        }
        running_.store(true);
        return true;
    }

    void stop() override {
        if (stream_ != nullptr) {
            ithaca_audio_stop(stream_);  // vraci az po dobehu posledniho captured()
            ithaca_audio_close(stream_);
            stream_ = nullptr;
        }
        running_.store(false);
    }

    bool running() const override { return running_.load(); }

private:
    // Bezi na ZVUKOVEM vlakne.
    static void captureTrampoline(void* user, const float* interleaved, uint32_t frames, int channels) {
        static_cast<ICaptureSink*>(user)->captured(interleaved, frames, channels);
    }

    ithaca_audio_stream* stream_ = nullptr;
    std::atomic<bool> running_{false};
};

} // namespace

std::unique_ptr<IAudioCapture> makeCapture() {
    return std::make_unique<HwAudioCapture>();
}

} // namespace ithaca::audio
