// @component hooks
// @purpose   Cteni stavu enginu a sluzeb z GUI: snimek na pozadani a proud nemennych snimku s verzi.
// @depends   -
// @thread    gui
//
// GUI NIKDY nedostane holy ukazatel dovnitr beziciho enginu. Dostane bud:
//   ISnapshotSource<State>  - "zkopiruj mi stav ted" (real-time engine: kopie atomik, bez alokace),
//   IStateStream<State>     - "dej mi posledni publikovany nemenny snimek" (sluzby).
// Typ State si definuje aplikace (PlayerState, HeadFitState); knihovna ho nezna.
#pragma once

#include <cstdint>
#include <memory>

namespace ithaca::hooks {

// Stav na pozadani. Zdroj zkopiruje svuj stav do pripravene struktury volajiciho.
template <class State>
class ISnapshotSource {
public:
    virtual ~ISnapshotSource() = default;

    // Zkopiruje aktualni stav do `out`. Vlakno: GUI, jednou za snimek; kratke, bez cekani
    // a bez alokace (implementace cte atomiky nebo bere kratky zamek). Chybu nehlasi.
    virtual void snapshot(State& out) const = 0;
};

// Proud stavu: posledni publikovany NEMENNY snimek a jeho cislo verze.
template <class State>
class IStateStream {
public:
    virtual ~IStateStream() = default;

    // Posledni publikovany snimek; nullptr, dokud zdroj nic nepublikoval.
    // Vlakno: libovolne (snimek je nemenny, sdileny ukazatel). Chybu nehlasi.
    virtual std::shared_ptr<const State> latest() const = 0;

    // Cislo verze posledniho snimku (roste s kazdou publikaci; 0 = jeste nic).
    // Stranka si pamatuje posledni videnou verzi a prevezme data, jen kdyz se zmeni.
    // Vlakno: libovolne. Chybu nehlasi.
    virtual uint64_t version() const = 0;
};

}  // namespace ithaca::hooks
