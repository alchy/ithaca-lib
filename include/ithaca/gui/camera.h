// @component gui
// @purpose   Snimani obrazu z lokalni webkamery (CameraCapture) pro zivy nahled v Ui a offline skenovani QR kodu bez sitovych zavislosti.
// @depends   core, io
// @thread    gui
//
// Tenka RAII obalka nad nativnim kamerovym podsystemem (CoreMedia/AVFoundation na macOS, Media
// Foundation na Windows, V4L2/PipeWire na Linuxu; v headless rezimu prazdny seznam zarizeni).
// Ve verejne hlavicce nevystavuje zadne symboly SDL ani OS API.
#pragma once

#include <ithaca/core/result.h>
#include <ithaca/io/image.h>

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace ithaca::gui {

// Stav opravneni systemu k pouziti kamery.
enum class CameraPermission : uint8_t {
    Pending  = 0,  // ceka na rozhodnuti uzivatele v dialogu OS
    Approved = 1,  // pristup povolen, kamera muze dodavat snimky
    Denied   = 2,  // uzivatel nebo politika OS pristup ke kamere zamitla
};

// Popis jedne dostupne kamery v systemu.
struct CameraDeviceInfo {
    uint32_t    id = 0;      // identifikator zarizeni (0 = neplatne / vychozi prvni kamera)
    std::string name;        // citelny nazev kamery pro vyber v UI
};

class CameraCapture {
public:
    CameraCapture();
    ~CameraCapture();
    CameraCapture(const CameraCapture&) = delete;
    CameraCapture& operator=(const CameraCapture&) = delete;
    CameraCapture(CameraCapture&&) noexcept;
    CameraCapture& operator=(CameraCapture&&) noexcept;

    // Vrati seznam aktualne dostupnych kamer (prazdny seznam, pokud stanice nema kameru nebo
    // bezi v headless rezimu). Vlakno: GUI. Chybu nehlasi.
    static std::vector<CameraDeviceInfo> listDevices();

    // Otevre vybranou kameru (`device_id == 0` = prvni dostupna kamera) s preferovanym rozlisenim.
    // Vlakno: GUI. Chyba: NotFound (zadna kamera), Device (nelze otevrit).
    Status open(uint32_t device_id = 0, int preferred_width = 640, int preferred_height = 480);

    // Zavre kameru a okamzite uvolni zarizeni OS (zhasne indikacni LED kamery). Vlakno: GUI.
    void close() noexcept;

    bool             isOpen() const noexcept;
    CameraPermission permission() const noexcept;
    std::string      deviceName() const;

    // Neblokujici odber nejnovejsiho snimku konvertovaneho do RGBA8 (`io::PixelFormat::Rgba8`).
    // Vraci true jen tehdy, kdyz kamera od posledniho volani dodala novy snimek. Vlakno: GUI.
    bool pollFrame(io::Image& out_rgba);

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace ithaca::gui
