// @component audio_port
// @purpose   Falesny zvukovy vystup a vstup v pameti pro testy knihovny i aplikaci (bez zarizeni).
// @depends   -
// @thread    any
//
// FakeAudioBackend nema vlastni vlakno: bloky si test vyzada metodou pump() a zdroj se
// zavola primo na vlakne testu. Diky tomu je test deterministicky a nic nehraje.
// FakeAudioCapture stejne tak predava data metodou feed().
#pragma once

#include <ithaca/audio/audio_backend.h>
#include <ithaca/audio/audio_capture.h>

#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace ithaca::audio {

class FakeAudioBackend final : public IAudioBackend {
public:
    // Vytvori falesny vystup s jednim vychozim zarizenim "Fake Output". Chyba: zadna.
    FakeAudioBackend() {
        DeviceInfo device;
        device.name = "Fake Output";
        device.backend = "Fake";
        device.is_default = true;
        device.sample_rate = 48000;
        devices_.push_back(device);
    }

    // Nahradi seznam zarizeni, ktera "hlasi system". Vlakno: testovaci. Chyba: zadna.
    void setDevices(std::vector<DeviceInfo> devices) { devices_ = std::move(devices); }

    // Vyzada `blocks` bloku ze zdroje (kazdy o block_size framech) na vlakne volajiciho.
    // Vlakno: testovaci (nahrazuje zvukove vlakno). Chyba: vraci pocet skutecne
    // vyzadanych bloku - 0, kdyz proud nebezi.
    int pump(int blocks) {
        if (!running_ || source_ == nullptr) return 0;
        for (int i = 0; i < blocks; ++i) {
            source_->render(buffer_.data(), static_cast<uint32_t>(spec_.block_size));
            ++rendered_blocks_;
        }
        return blocks;
    }

    // Posledni vyrendrovany blok (prokladane stereo, block_size * 2 vzorku).
    // Vlakno: testovaci. Chyba: prazdny vektor pred prvnim start().
    const std::vector<float>& lastBlock() const { return buffer_; }

    // Spec z posledniho uspesneho start(). Vlakno: testovaci. Chyba: zadna.
    const AudioSpec& spec() const { return spec_; }

    // Pocet bloku vyzadanych od vytvoreni objektu. Vlakno: testovaci. Chyba: zadna.
    int renderedBlocks() const { return rendered_blocks_; }
    // Pocet uspesnych start(). Vlakno: testovaci. Chyba: zadna.
    int startCount() const { return start_count_; }
    // Kolikrat se volalo listDevices() - test tim overi, ze aplikace nevycita kazdy snimek.
    // Vlakno: testovaci. Chyba: zadna.
    int listCallCount() const { return list_call_count_; }

    // --- IAudioBackend (popis metod je u rozhrani v audio_backend.h) --------------------
    bool listDevices(std::vector<DeviceInfo>& out, std::string* err) override {
        ++list_call_count_;
        if (err != nullptr) err->clear();
        for (const DeviceInfo& device : devices_) out.push_back(device);
        return true;
    }

    bool start(const AudioSpec& spec, IAudioCallback& source) override {
        stop();
        if (spec.sample_rate <= 0 || spec.block_size <= 0) return false;
        const DeviceInfo* device = findDevice(spec.device_name);
        if (device == nullptr) return false;
        spec_ = spec;
        source_ = &source;
        buffer_.assign(static_cast<size_t>(spec.block_size) * 2, 0.0f);
        opened_ = *device;
        opened_.sample_rate = spec.sample_rate;
        opened_.period_frames = spec.block_size;
        opened_.periods = spec.periods > 0 ? spec.periods : 3;
        opened_.exclusive = spec.exclusive;
        device_name_ = device->name;
        running_ = true;
        ++start_count_;
        return true;
    }

    void stop() override {
        running_ = false;
        source_ = nullptr;
    }

    bool running() const override { return running_; }
    std::string deviceName() const override { return device_name_; }
    DeviceInfo info() const override { return running_ ? opened_ : DeviceInfo{}; }

private:
    // Zarizeni podle jmena (presna shoda); prazdne jmeno = vychozi, jinak prvni v seznamu.
    const DeviceInfo* findDevice(const std::string& name) const {
        if (devices_.empty()) return nullptr;
        if (name.empty()) {
            for (const DeviceInfo& device : devices_) {
                if (device.is_default) return &device;
            }
            return &devices_.front();
        }
        for (const DeviceInfo& device : devices_) {
            if (device.name == name) return &device;
        }
        return nullptr;
    }

    std::vector<DeviceInfo> devices_;
    AudioSpec spec_;
    DeviceInfo opened_;
    IAudioCallback* source_ = nullptr;
    std::vector<float> buffer_;
    std::string device_name_;
    bool running_ = false;
    int rendered_blocks_ = 0;
    int start_count_ = 0;
    int list_call_count_ = 0;
};

class FakeAudioCapture final : public IAudioCapture {
public:
    // Vytvori falesny vstup s jednim vychozim zarizenim "Fake Input". Chyba: zadna.
    FakeAudioCapture() { devices_.push_back(CaptureDevice{0, "Fake Input", true}); }

    // Nahradi seznam vstupnich zarizeni. Vlakno: testovaci. Chyba: zadna.
    void setDevices(std::vector<CaptureDevice> devices) { devices_ = std::move(devices); }

    // Preda prijemci `frames` framu, jako by prisly ze zvukove karty; `interleaved` musi mit
    // frames * channels vzorku (channels ze spec). Vlakno: testovaci (nahrazuje zvukove).
    // Chyba: vraci false, kdyz nahravani nebezi.
    bool feed(const float* interleaved, uint32_t frames) {
        if (!running_ || sink_ == nullptr) return false;
        sink_->captured(interleaved, frames, spec_.channels);
        return true;
    }

    // Spec z posledniho uspesneho start(). Vlakno: testovaci. Chyba: zadna.
    const CaptureSpec& spec() const { return spec_; }

    // --- IAudioCapture (popis metod je u rozhrani v audio_capture.h) --------------------
    bool listDevices(std::vector<CaptureDevice>& out, std::string& err) override {
        err.clear();
        for (const CaptureDevice& device : devices_) out.push_back(device);
        return true;
    }

    bool start(const CaptureSpec& spec, ICaptureSink& sink, std::string& err) override {
        stop();
        err.clear();
        if (spec.sample_rate <= 0 || spec.channels <= 0) {
            err = "invalid capture spec";
            return false;
        }
        if (!deviceExists(spec)) {
            err = "no such capture device";
            return false;
        }
        spec_ = spec;
        sink_ = &sink;
        running_ = true;
        return true;
    }

    void stop() override {
        running_ = false;
        sink_ = nullptr;
    }

    bool running() const override { return running_; }

private:
    // Plati stejna pravidla vyberu jako u skutecneho adapteru: jmeno ma prednost pred indexem.
    bool deviceExists(const CaptureSpec& spec) const {
        if (!spec.device_name.empty()) {
            for (const CaptureDevice& device : devices_) {
                if (device.name == spec.device_name) return true;
            }
            return false;
        }
        if (spec.device < 0) return !devices_.empty();
        for (const CaptureDevice& device : devices_) {
            if (device.index == spec.device) return true;
        }
        return false;
    }

    std::vector<CaptureDevice> devices_;
    CaptureSpec spec_;
    ICaptureSink* sink_ = nullptr;
    bool running_ = false;
};

} // namespace ithaca::audio
