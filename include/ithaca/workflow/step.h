// @component workflow
// @purpose   Kontrakt modulu kroku workflow: identita, vstupni a vystupni artefakty, zivot kroku, stranka, beh bez okna.
// @depends   core, io, artifact, tasks, view
// @thread    any
//
// NENI RT-SAFE. Kazdy krok workflow je SAMOSTATNY MODUL (rozhodnuti D4):
//   - ma vstupni a vystupni artefakty s formatem a verzi (Slot),
//   - s ostatnimi kroky se potkava VYHRADNE pres soubory (artefakty), i za behu (rozhodnuti D5);
//     zadny typ stavu sluzby modul neopousti,
//   - ma vlastni stranku (kresli jen pres view::Ui), vlastni sluzby a vstupni bod pro prikazovou
//     radku (runHeadless) - stejny kod, ne druha implementace,
//   - stav hotovo / zastarale se pocita z hlavicek artefaktu (workflow/state.h).
//
// Vlakna: info(), inputs(), outputs() - libovolne vlakno, bez I/O. open(), close(), bake(),
// runHeadless() - pracovni vlakno nebo program prikazove radky (ctou a pisou disk), NE Z GUI
// VLAKNA. onFrameBegin(), draw(), blockedReason() - vlakno GUI; nesmeji cekat ani cist disk.
#pragma once

#include <ithaca/artifact/artifact.h>
#include <ithaca/artifact/watcher.h>
#include <ithaca/core/result.h>
#include <ithaca/io/vfs.h>
#include <ithaca/tasks/job_manager.h>
#include <ithaca/view/geometry.h>
#include <ithaca/view/ui.h>

#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace ithaca::workflow {

// Identita kroku.
struct StepInfo {
    std::string id;                      // "eye" = adresar = jmenny prostor = jmeno v prikazove radce
    std::string title;                   // anglicky, GUI prelozi
    std::string version;                 // verze modulu (jde do artifact::Producer)
    std::string parent;                  // prazdne = hlavni zalozka; jinak id kroku, pod kterym je
                                         // modul podzalozkou (napr. "eye" pod "fit")
    int         order = 0;               // poradi mezi sourozenci
};

// Jeden vstup nebo vystup kroku.
struct Slot {
    std::string            role;         // "tracking", "head_model"
    artifact::ArtifactType type;         // format a rozsah verzi
    bool                   optional = false;
    bool                   many = false; // vice souboru na roli (vice videi, vice sledovani)
};

// Stav kroku pro zalozky.
enum class StepState : uint8_t {
    Blocked,   // chybi povinny vstup (nebo krok ohlasil, ze na tomto stroji neumi) - s duvodem
    Ready,     // vstupy jsou, vystup neni
    Running,   // bezi uloha nebo sluzba kroku
    Draft,     // vystup je rozpracovany (nebo zatim neuplny)
    Done,      // vystup je final a cerstvy
    Stale,     // vystup vznikl z jine revize vstupu, nez jaka dnes lezi na disku
    Failed,    // posledni beh kroku skoncil chybou
};

// Jmeno stavu anglicky ("Stale"). Vlakno: libovolne, RT-SAFE. Chybu nehlasi.
inline const char* stepStateName(StepState state) noexcept {
    switch (state) {
        case StepState::Blocked: return "Blocked";
        case StepState::Ready:   return "Ready";
        case StepState::Running: return "Running";
        case StepState::Draft:   return "Draft";
        case StepState::Done:    return "Done";
        case StepState::Stale:   return "Stale";
        case StepState::Failed:  return "Failed";
    }
    return "Unknown";
}

// Soubory kroku: kde lezi vstupy, kam psat vystupy, kde je pracovni slozka.
struct StepPaths {
    std::string work_dir;                                     // slozka kroku (jeho vnitrni soubory)
    std::map<std::string, std::vector<std::string>> inputs;   // role -> cesty k hlavickam artefaktu
    std::map<std::string, std::string>              outputs;  // role -> cesta, kam ma krok zapisovat
};

// Vse, co krok od okoli dostane - zadny jiny modul v tom neni.
struct StepContext : StepPaths {
    // Vsechny tri objekty musi krok prezit. Vlakno: libovolne. Chybu nehlasi.
    StepContext(io::Vfs& vfs_in, tasks::JobManager& jobs_in, artifact::Watcher& watcher_in)
        : vfs(vfs_in), jobs(jobs_in), watcher(watcher_in) {}

    io::Vfs&           vfs;
    tasks::JobManager& jobs;
    // Sledovani zmen vstupu za behu. Watcher patri JEN tomuto kroku (krok si v open() prihlasi
    // sve vstupy pres watch() a zmeny vyzveda pres poll()).
    artifact::Watcher& watcher;
};

// Modul kroku.
class IWorkflowStep {
public:
    virtual ~IWorkflowStep() = default;

    // -- identita a kontrakty; vlakno libovolne, bez I/O, chybu nehlasi --
    virtual StepInfo          info() const = 0;
    virtual std::vector<Slot> inputs() const = 0;
    virtual std::vector<Slot> outputs() const = 0;

    // -- zivot kroku --

    // Nacte vstupy a rozpracovany stav, spusti vlastni sluzby. `context` plati do close().
    // NE Z GUI VLAKNA. Chyba: podle kroku (chybejici nebo necitelny vstup, ...).
    virtual Status open(StepContext& context) = 0;
    // Zastavi sluzby a zapise posledni stav. NE Z GUI VLAKNA. Chybu nehlasi.
    virtual void close() = 0;
    // Vlastni duvod, proc krok na tomto stroji NEMUZE pracovat (chybi zarizeni pro trenink,
    // pracovni proces neohlasil potrebnou schopnost). Prazdny text = krok pracovat muze.
    // Stav zalozky (Ready, Stale, Done ...) krok sam nepocita: pocita ho knihovna z hlavicek
    // artefaktu (workflow/state.h, workflow::Session) a tento duvod do nej zapocita jako Blocked.
    // Vlakno: GUI - nesmi cist disk ani cekat. Chybu nehlasi.
    virtual std::string blockedReason() const { return {}; }

    // Vystupni kontrakt: "zapec" vysledek jako final pro dalsi krok.
    // NE Z GUI VLAKNA. Chyba: podle kroku (vstup neni final, zapis selhal, ...).
    virtual Status bake() = 0;

    // -- vlastni stranka (zalozka); krok bez GUI vraci false. Vlakno: GUI. Chybu nehlasi. --
    virtual bool hasPage() const { return false; }
    virtual void onFrameBegin() {}
    virtual void draw(view::Ui& ui, view::Box area) {
        (void)ui;
        (void)area;
    }

    // Vstupni bod bez okna: stejna prace z prikazove radky a v testech. Vola se mezi open() a
    // close(). Vraci 0 = uspech. NE Z GUI VLAKNA (blokuje do konce prace).
    virtual int runHeadless(const std::vector<std::string>& args) = 0;
};

}  // namespace ithaca::workflow
