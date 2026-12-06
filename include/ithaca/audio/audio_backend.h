// @component audio_port
// @purpose   Port zvukoveho vystupu: rozhrani, za kterym je zvukova karta, offline render nebo test.
// @depends   -
// @thread    any
//
// Skutecny adapter (miniaudio) vyrabi tovarna v audio_factory.h, falesny adapter pro testy
// je ve fake_audio.h. Aplikace zna jen tento port.
//
// Zivotni cyklus: start(spec) -> bezi -> stop(). Zmena bloku nebo zarizeni = stop() a
// start(novy spec). stop() vraci AZ PO dobehu posledniho render().
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace ithaca::audio {

struct AudioSpec {
    // Jmeno vystupniho zarizeni z listDevices(); prazdne = vychozi zarizeni systemu.
    // Uklada se JMENO, ne index (indexy se po pripojeni zarizeni meni). Presna shoda.
    std::string device_name;
    int sample_rate = 48000;
    int block_size  = 256;
    // -- volby latence (vychozi = nejkompatibilnejsi) --
    // Vyhradni pristup k zarizeni (WASAPI exclusive): obejde systemovy mixer (asi 10 ms),
    // ale jine aplikace behem nej nehraji. Nejde-li, start selze.
    bool exclusive = false;
    // Predat blok tak velky, jaky si zarizeni rekne (misto pevneho block_size):
    // bloky pak nemaji stalou delku. Pro mereni latence.
    bool variable_block = false;
    // Pocet period ve vystupnim bufferu zarizeni (0 = vychozi adapteru).
    // Mene period = kratsi buffer = nizsi latence, ale mensi rezerva proti vypadku.
    int periods = 0;
};

// Popis zarizeni: polozka vyctu (listDevices) i skutecne nastaveni otevreneho zarizeni (info).
struct DeviceInfo {
    std::string name;
    std::string backend;            // "WASAPI", "Core Audio", ...
    bool is_default    = false;     // vychozi zarizeni systemu
    int  sample_rate   = 0;         // vnitrni vzorkovaci frekvence zarizeni (0 = neznama)
    int  period_frames = 0;         // velikost periody zarizeni (jen u otevreneho zarizeni)
    int  periods       = 0;         // pocet period v bufferu (jen u otevreneho zarizeni)
    bool exclusive     = false;

    // Zpozdeni vystupniho bufferu zarizeni [ms] = period_frames * periods / sample_rate.
    // Vlakno: libovolne. Chyba: vraci 0, kdyz frekvence neni znama.
    float bufferMs() const {
        if (sample_rate <= 0) return 0.0f;
        return 1000.0f * static_cast<float>(period_frames * periods) / static_cast<float>(sample_rate);
    }
};

// Zdroj zvuku.
struct IAudioCallback {
    virtual ~IAudioCallback() = default;
    // Naplni `frames` framu prokladaneho sterea float32 (L, R, L, R, ...).
    // Vlakno: ZVUKOVE vlakno adapteru; RT-SAFE - zadne zamky, alokace, I/O ani vyjimky.
    // Chyba: zadna navratova hodnota; pri potizi zdroj zapise ticho.
    virtual void render(float* interleaved_stereo, uint32_t frames) noexcept = 0;
};

struct IAudioBackend {
    virtual ~IAudioBackend() = default;

    // Vycte vystupni zarizeni (prida je na konec `out`).
    // DRAHA operace (ovladac), muze kratce zdrzet bezici proud: volat jen na zadost
    // uzivatele (RESCAN) nebo pri startu, NIKDY kazdy snimek.
    // Vlakno: libovolne, ne zvukove. Chyba: false a text do `err` (smi byt nullptr).
    virtual bool listDevices(std::vector<DeviceInfo>& out, std::string* err) = 0;

    // Otevre zarizeni podle `spec` a spusti prehravani ze zdroje `source`. Bezici proud
    // nejdriv zastavi (lisi-li se spec, zarizeni se zavre a otevre znovu).
    // `source` musi zit az do stop(). Vlakno: libovolne, ne zvukove; blokuje.
    // Chyba: false (zarizeni neexistuje, nejde otevrit nebo spustit); duvod jde do hlaseni adapteru.
    virtual bool start(const AudioSpec& spec, IAudioCallback& source) = 0;

    // Zastavi prehravani. Vraci AZ PO dobehu posledniho render(); na nespustenem proudu
    // nedela nic. Vlakno: libovolne, ne zvukove; blokuje. Chyba: zadna.
    virtual void stop() = 0;

    // Rekne, zda proud bezi. Vlakno: libovolne. Chyba: zadna.
    virtual bool running() const = 0;

    // Jmeno naposledy otevreneho zarizeni; plati i po stop(). Prazdne pred prvnim start().
    // Vlakno: to, ktere vola start/stop. Chyba: zadna.
    virtual std::string deviceName() const = 0;

    // Skutecne nastaveni otevreneho zarizeni; prazdne, kdyz proud nebezi.
    // Vlakno: to, ktere vola start/stop. Chyba: zadna (prazdna struktura).
    virtual DeviceInfo info() const = 0;
};

} // namespace ithaca::audio
