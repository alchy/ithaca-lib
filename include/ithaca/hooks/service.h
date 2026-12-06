// @component hooks
// @purpose   Rozhrani sluzby z pohledu GUI: start, pauza, pokracovani, stop a stav (IServiceControl).
// @depends   core
// @thread    gui
//
// Sluzba = dlouho zijici objekt s vlastni smyckou (napr. deformace hlavy). GUI ji jen ZADA:
// vsechna volani jsou zadosti, ktere neblokuji. Stav si GUI cte jednou za snimek pres status().
// Implementace prijde ve vrstve tasks (milnik M4); zde je jen kontrakt.
#pragma once

#include <ithaca/core/result.h>

#include <cstdint>
#include <string>

namespace ithaca::hooks {

// Faze sluzby. Pauza neni faze, ale priznak ServiceStatus::paused.
enum class ServicePhase : uint8_t {
    Stopped,   // nebezi
    Running,   // bezi a pocita
    Waiting,   // bezi, ale nema co pocitat (ceka na prikaz nebo na nova data)
    Failed,    // skoncila chybou (text v ServiceStatus::error)
};

// Jmeno faze anglicky ("Running"). Vraci staticky retezec.
// Vlakno: libovolne, RT-SAFE. Chybu nehlasi (neznama faze vrati "Unknown").
inline const char* servicePhaseName(ServicePhase phase) noexcept {
    switch (phase) {
        case ServicePhase::Stopped: return "Stopped";
        case ServicePhase::Running: return "Running";
        case ServicePhase::Waiting: return "Waiting";
        case ServicePhase::Failed:  return "Failed";
    }
    return "Unknown";
}

// Stav sluzby, jak ho vidi GUI.
struct ServiceStatus {
    ServicePhase phase = ServicePhase::Stopped;
    bool         paused = false;
    uint64_t     iteration = 0;          // kolik kroku sluzba udelala
    uint64_t     version = 0;            // verze posledniho publikovaneho stavu
    uint64_t     applied_command = 0;    // poradove cislo posledniho zapracovaneho prikazu
    std::string  error;                  // vyplneno pri Failed
};

// Ovladani sluzby. Vsechna volani jsou ZADOSTI a neblokuji; vysledek se projevi ve status().
class IServiceControl {
public:
    virtual ~IServiceControl() = default;

    // Pozada o spusteni. Vlakno: GUI, neblokuje. Chyba: Busy (uz bezi), jinak podle sluzby.
    virtual Status start() = 0;
    // Pozada o pozastaveni (sluzba dal zije, jen nepocita). Vlakno: GUI, neblokuje. Chybu nehlasi.
    virtual void pause() = 0;
    // Pozada o pokracovani po pauze. Vlakno: GUI, neblokuje. Chybu nehlasi.
    virtual void resume() = 0;
    // Pozada o zastaveni. Vlakno: GUI, neblokuje (na dobeh se neceka). Chybu nehlasi.
    virtual void stop() = 0;
    // Aktualni stav. Vlakno: GUI, jednou za snimek; kratke. Chybu hlasi polem `error` pri Failed.
    virtual ServiceStatus status() const = 0;
};

}  // namespace ithaca::hooks
