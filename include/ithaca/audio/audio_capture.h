// @component audio_port
// @purpose   Port zvukoveho VSTUPU: nahravani ze zvukove karty (napr. zabery pro extraktor).
// @depends   -
// @thread    any
//
// Skutecny adapter (miniaudio) vyrabi tovarna v audio_factory.h, falesny adapter pro testy
// je ve fake_audio.h.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace ithaca::audio {

struct CaptureDevice {
    int index = 0;
    std::string name;
    bool is_default = false;
};

struct CaptureSpec {
    int device = -1;            // index z listDevices(); -1 = vychozi vstup
    int sample_rate = 48000;
    int channels = 2;
    // Jmeno vstupniho zarizeni z listDevices(); neprazdne ma prednost pred `device`.
    // Do nastaveni aplikace se uklada JMENO (indexy se po pripojeni zarizeni meni).
    std::string device_name;
};

// Prijemce nahranych dat.
struct ICaptureSink {
    virtual ~ICaptureSink() = default;
    // Prevezme `frames` framu prokladanych vzorku float32 o `channels` kanalech.
    // Vlakno: ZVUKOVE vlakno adapteru; RT-SAFE - kratce, bez zamku, alokace a I/O.
    // Chyba: zadna navratova hodnota.
    virtual void captured(const float* interleaved, uint32_t frames, int channels) noexcept = 0;
};

struct IAudioCapture {
    virtual ~IAudioCapture() = default;

    // Vycte vstupni zarizeni (prida je na konec `out`). DRAHA operace: volat na zadost,
    // ne kazdy snimek. Vlakno: libovolne, ne zvukove. Chyba: false a text do `err`.
    virtual bool listDevices(std::vector<CaptureDevice>& out, std::string& err) = 0;

    // Otevre vstup a spusti nahravani do `sink` (bezici nahravani nejdriv zastavi).
    // `sink` musi zit az do stop(). Vlakno: libovolne, ne zvukove; blokuje.
    // Chyba: false a text do `err`.
    virtual bool start(const CaptureSpec& spec, ICaptureSink& sink, std::string& err) = 0;

    // Zastavi nahravani. Vraci AZ PO dobehu posledniho captured(); na nespustenem vstupu
    // nedela nic. Vlakno: libovolne, ne zvukove; blokuje. Chyba: zadna.
    virtual void stop() = 0;

    // Rekne, zda nahravani bezi. Vlakno: libovolne. Chyba: zadna.
    virtual bool running() const = 0;
};

} // namespace ithaca::audio
