// @component workflow
// @purpose   Relace workflow: kroky projektu, jejich soubory podle propojeni, stav kazdeho kroku z hlavicek a sledovani zmen.
// @depends   core, io, artifact, tasks
// @thread    gui
//
// NENI RT-SAFE. Relace sklada z registru kroku a popisu workflow (seznam Link) bezici projekt:
//   - kazdemu kroku urci soubory: vystup "<projekt>/<krok>/<role>.artifact.json", pracovni slozka
//     "<projekt>/<krok>/work", vstupy podle propojeni a podle vnejsich zdroju (SessionSpec::sources),
//   - sleduje vsechny tyto soubory jednim artifact::Watcher a drzi jejich hlavicky v pameti,
//   - z hlavicek pocita stav kazdeho kroku (workflow/state.h).
//
// Vlakna: configure(), refreshNow(), open(), close() ctou nebo pisou disk - NE Z GUI VLAKNA za
// behu (pri startu aplikace ano). pump(), status(), setRunning(), setFailed() jsou pro vlakno GUI:
// NIKDY nectou disk a necekaji. Relaci pouziva jedno vlakno naraz (vlakno GUI).
//
// Tok zmeny mezi dvema moduly: krok A prepise svuj vystup -> Watcher (pracovni vlakno) precte
// novou hlavicku -> pump() ji prevezme -> krok B, ktery z vystupu A pocital, je Stale. Jakmile B
// prepocita a zapise vystup s novymi odkazy na vstupy, pump() ho ohlasi jako Draft / Done.
#pragma once

#include <ithaca/artifact/watcher.h>
#include <ithaca/core/result.h>
#include <ithaca/io/vfs.h>
#include <ithaca/tasks/job_manager.h>
#include <ithaca/workflow/registry.h>
#include <ithaca/workflow/state.h>
#include <ithaca/workflow/step.h>

#include <map>
#include <memory>
#include <string>
#include <vector>

namespace ithaca::workflow {

// Popis bezici relace.
struct SessionSpec {
    std::string       project_dir;       // slozka projektu; kazdy krok v ni ma podslozku se svym id
    std::vector<Link> links;             // popis workflow aplikace: vystup -> vstup
    // Vnejsi zdroje: krok -> role -> cesty k hlavickam artefaktu, ktere nevyrabi zadny krok
    // (importovana videa a fotky, sablona hlavy). U role s `many` jich smi byt vice.
    std::map<std::string, std::map<std::string, std::vector<std::string>>> sources;
};

class Session {
public:
    // `vfs`, `registry` i `jobs` musi relaci prezit. Nic necte. Vlakno: libovolne. Chybu nehlasi.
    Session(io::Vfs& vfs, const StepRegistry& registry, tasks::JobManager& jobs,
            int watch_interval_ms = artifact::Watcher::kDefaultPollIntervalMs);
    // Zavre otevrene kroky a zastavi sledovani. NE Z GUI VLAKNA uprostred prace.
    ~Session();

    Session(const Session&) = delete;
    Session& operator=(const Session&) = delete;

    // Sestavi relaci: overi registr a propojeni, vytvori kroky, urci jejich soubory, zacne je
    // sledovat a jednou precte hlavicky (stavy plati hned po navratu). NE Z GUI VLAKNA za behu.
    // Chyby: jako StepRegistry::check() a checkLinks(); InvalidArgument (prazdna slozka projektu,
    // zdroj pro neznamy krok nebo roli).
    Status configure(const SessionSpec& spec);

    // Kroky relace ve stromovem poradi (hlavni kroky a jejich podzalozky).
    // Vlakno: GUI. Chybu nehlasi.
    const std::vector<StepNode>& steps() const { return nodes_; }

    // Soubory kroku; nullptr = neznamy krok. Vlakno: GUI. Chybu nehlasi.
    const StepPaths* paths(const std::string& id) const;

    // Jednou za snimek: prevezme zmeny hlavicek od Watcheru (bez cteni disku) a prepocita stavy.
    // Vraci pocet kroku, jejichz stav nebo duvod se zmenil. Vlakno: GUI. Chybu nehlasi.
    int pump();

    // Stav kroku z posledniho pump(). Neznamy krok = Blocked s duvodem. Vlakno: GUI. Chybu nehlasi.
    StepStatus status(const std::string& id) const;

    // Oznaci krok jako bezici (bezi jeho uloha nebo sluzba). Vlakno: GUI. Chybu nehlasi.
    void setRunning(const std::string& id, bool running);
    // Oznaci posledni beh kroku jako neuspesny (`reason` = text chyby); prazdny text chybu zrusi.
    // Vlakno: GUI. Chybu nehlasi.
    void setFailed(const std::string& id, const std::string& reason);

    // Precte hlavicky vsech sledovanych souboru HNED na volajicim vlakne a prepocita stavy
    // (start, testy, prikazova radka). Vraci jako pump(). NE Z GUI VLAKNA za behu.
    int refreshNow();

    // Otevre krok (IWorkflowStep::open) s jeho soubory a vlastnim Watcherem a vrati ho. Otevreny
    // krok vraci znovu bez dalsiho open(). NE Z GUI VLAKNA za behu.
    // Chyby: NotFound (neznamy krok), chyba z IWorkflowStep::open.
    Result<IWorkflowStep*> open(const std::string& id);
    // Zavre krok (IWorkflowStep::close). Neotevreny krok se ignoruje. NE Z GUI VLAKNA za behu.
    void close(const std::string& id);
    // Instance kroku (i neotevreneho - pro kresleni zalozky); nullptr = neznamy krok.
    // Vlakno: GUI. Chybu nehlasi.
    IWorkflowStep* step(const std::string& id) const;
    // Je krok otevreny? Vlakno: GUI. Chybu nehlasi.
    bool isOpen(const std::string& id) const;

private:
    struct Entry {
        StepInfo                           info;
        std::vector<Slot>                  inputs;
        std::vector<Slot>                  outputs;
        StepPaths                          paths;
        std::unique_ptr<artifact::Watcher> watcher;   // jen pro otevreny krok
        std::unique_ptr<StepContext>       context;   // jen pro otevreny krok
        // Krok je deklarovan AZ ZA watcher a context: zanika jako prvni, dokud oba jeste ziji.
        std::unique_ptr<IWorkflowStep>     step;
        bool                               opened = false;
        bool                               running = false;
        std::string                        failure;
        StepStatus                         status;
    };

    Entry* find(const std::string& id);
    const Entry* find(const std::string& id) const;
    // Zapise zmenu do pameti hlavicek.
    void applyChange(const artifact::Change& change);
    // Prepocita stavy vsech kroku; vraci pocet zmenenych.
    int recompute();

    io::Vfs&             vfs_;
    const StepRegistry&  registry_;
    tasks::JobManager&   jobs_;
    int                  watch_interval_ms_;
    std::unique_ptr<artifact::Watcher> watcher_;      // sleduje soubory vsech kroku
    std::vector<Entry>   entries_;
    std::vector<StepNode> nodes_;
    HeaderCache          headers_;
};

}  // namespace ithaca::workflow
