// @component workflow
// @purpose   Vypocet stavu kroku (fresh / stale / missing, zalozka) jen z hlavicek artefaktu.
// @depends   core, io, artifact
// @thread    any
//
// NENI RT-SAFE. Stav kroku se zjistuje JEN z malych hlavicek artefaktu - nic se neprepocitava
// (otisky spocital zapisovatel). Dve cesty:
//   evaluateStep()  - cista funkce nad hlavickami v pameti (HeaderCache). Smi se volat z GUI.
//   defaultState()  - precte hlavicky z disku a zavola evaluateStep(). NE Z GUI VLAKNA.
// Za behu aplikace drzi hlavicky v pameti workflow::Session (plni je artifact::Watcher).
//
// Pravidla stavu:
//   Blocked  povinny vstup neni propojen, chybi, nejde precist nebo ma jiny format ci verzi
//   Ready    vstupy jsou, zadny vystup jeste neexistuje
//   Stale    nektery vystup vznikl z jine revize vstupu, nez jaka dnes lezi na disku
//   Draft    vystupy jsou cerstve, ale nektery je rozpracovany (draft) nebo jeste chybi
//   Done     vsechny vystupy existuji, jsou final a cerstve
//   Running / Failed  rika volajici (bezi uloha nebo sluzba kroku; posledni beh selhal)
// Poradi: Running > Failed > Blocked > Ready > Stale > Draft > Done.
//
// VICE ZDROJU NA ROLI: artifact::freshness() paruje vstupy podle role. U role s `many` proto
// kazdy soubor dostane vlastni klic "role#index" (inputKey). Stejny klic MUSI krok zapsat do
// Header::inputs sveho vystupu - pouzij makeInputRef() odtud.
#pragma once

#include <ithaca/artifact/artifact.h>
#include <ithaca/core/result.h>
#include <ithaca/io/vfs.h>
#include <ithaca/workflow/step.h>

#include <map>
#include <string>
#include <vector>

namespace ithaca::workflow {

// Co se vi o jednom souboru artefaktu.
struct CachedHeader {
    bool             valid = false;      // hlavicka je prectena a v poradku
    artifact::Header header;             // plati, kdyz valid
    std::string      error;              // proc hlavicka nejde precist (kdyz !valid)
};

// Hlavicky v pameti podle cesty. Cesta, ktera v mape neni = soubor neexistuje.
using HeaderCache = std::map<std::string, CachedHeader>;

// Vysledek vypoctu stavu kroku.
struct StepStatus {
    StepState           state = StepState::Blocked;
    std::string         reason;                                   // u Blocked, Stale, Failed, Draft
    artifact::Freshness freshness = artifact::Freshness::Missing; // souhrn pres vystupy:
                                                                  // Missing = zadny vystup neexistuje
};

// Klic vstupu pro artifact::freshness a Header::inputs: "role", u role s `many` "role#index".
// Vlakno: libovolne. Chybu nehlasi.
std::string inputKey(const std::string& role, size_t index, bool many);

// Odkaz na vstup pro Header::inputs vystupu kroku (spravny klic role i u `many`).
// `input` je hlavicka vstupu, ze ktere krok skutecne pocital. Vlakno: libovolne. Chybu nehlasi.
artifact::InputRef makeInputRef(const Slot& slot, size_t index, const std::string& path,
                                const artifact::Header& input);

// Co o kroku vi volajici mimo hlavicky artefaktu.
struct StepFlags {
    bool        running = false;         // bezi uloha nebo sluzba kroku
    std::string failure;                 // neprazdne = posledni beh selhal (text chyby)
    std::string blocked;                 // neprazdne = krok sam hlasi, ze pracovat nemuze
                                         // (IWorkflowStep::blockedReason)
};

// Spocita stav kroku z hlavicek v pameti. Nic necte z disku.
// Vlakno: libovolne (i GUI). Chybu nehlasi (problem je stav Blocked s duvodem).
StepStatus evaluateStep(const std::vector<Slot>& inputs, const std::vector<Slot>& outputs,
                        const StepPaths& paths, const HeaderCache& headers, const StepFlags& flags = {});

// Precte hlavicky vsech vstupu a vystupu kroku z disku do `out` (existujici zaznamy prepise).
// NE Z GUI VLAKNA. Chybu nehlasi (necitelna hlavicka je zaznam s valid = false).
void readHeaders(io::Vfs& vfs, const StepPaths& paths, HeaderCache& out);

// Vychozi vypocet stavu kroku primo z disku (prikazova radka, testy, start aplikace).
// NE Z GUI VLAKNA. Chybu nehlasi; `reason` smi byt nullptr.
StepState defaultState(const IWorkflowStep& step, const StepContext& context, bool running = false,
                       std::string* reason = nullptr);

}  // namespace ithaca::workflow
