// @component workflow
// @purpose   Registr kroku workflow: prihlaseni modulu, strom kroku (podzalozky) a explicitni propojeni vystup -> vstup.
// @depends   core
// @thread    any
//
// NENI RT-SAFE. Registr se naplni pri startu aplikace a pak se nemeni; cteni je pak bezpecne z
// libovolneho vlakna.
//
// Prihlaseni modulu: JEDNA funkce `void install_<modul>(workflow::Registrar&)`, zadna
// samoregistrace statickymi objekty. Ktere moduly jsou v sestaveni, rika seznam v CMake aplikace.
//
// Propojeni je EXPLICITNI (popis workflow aplikace = seznam Link). Nehada se podle formatu, takze
// dva kroky smeji vydavat stejny format (model hlavy z fitu a model hlavy upraveny modulem oka)
// a je jasne, ktery kdo cte. Registr jen overi, ze role existuji a formaty a verze sedi.
// Na jednu vstupni roli smi vest vice propojeni jen u roli s `many` (vice zdroju na roli).
#pragma once

#include <ithaca/core/result.h>
#include <ithaca/workflow/step.h>

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace ithaca::workflow {

// Rozhrani, pres ktere se modul prihlasi.
class Registrar {
public:
    using Factory = std::function<std::unique_ptr<IWorkflowStep>()>;

    virtual ~Registrar() = default;
    // Prihlasi krok. Tovarna musi byt levna (registr si jednou vytvori instanci, aby precetl
    // identitu a kontrakty). Vlakno: start aplikace. Chyby (opakovane id, prazdna tovarna, id se
    // lisi od info().id) se ulozi a vrati je StepRegistry::check().
    virtual void addStep(std::string id, Factory factory) = 0;
};

// Vystup jednoho kroku = vstup druheho.
struct Link {
    std::string from_step;
    std::string from_role;
    std::string to_step;
    std::string to_role;
};

// Krok ve stromu: identita a hloubka (0 = hlavni zalozka, 1 = podzalozka ...).
struct StepNode {
    StepInfo info;
    int      depth = 0;
};

class StepRegistry final : public Registrar {
public:
    // Zavola prihlasovaci funkci modulu. Vlakno: start aplikace. Chybu nehlasi (viz check()).
    void install(const std::function<void(Registrar&)>& install_fn);
    // Prihlasi jeden krok (vola modul pres Registrar). Vlakno: start aplikace.
    void addStep(std::string id, Factory factory) override;

    // Overi registr: zadna chyba pri prihlasovani, kazdy `parent` existuje, zadny cyklus rodicu.
    // Vlakno: libovolne. Chyba: InvalidArgument s vyctem problemu.
    Status check() const;

    // Strom kroku do hloubky: hlavni kroky podle `order` (pri shode podle id) a hned za kazdym
    // jeho podzalozky. Kroky s neznamym rodicem jsou na konci jako hlavni.
    // Vlakno: libovolne. Chybu nehlasi.
    std::vector<StepNode> steps() const;
    // Prime podzalozky kroku (prazdne `parent` = hlavni kroky), serazene.
    // Vlakno: libovolne. Chybu nehlasi.
    std::vector<StepInfo> children(const std::string& parent) const;

    // Je krok prihlasen? Vlakno: libovolne. Chybu nehlasi.
    bool has(const std::string& id) const;
    // Kontrakty kroku bez vytvareni instance. Neznamy krok = prazdny seznam.
    // Vlakno: libovolne. Chybu nehlasi.
    std::vector<Slot> inputsOf(const std::string& id) const;
    std::vector<Slot> outputsOf(const std::string& id) const;

    // Vytvori novou instanci kroku; nullptr = krok neni prihlasen.
    // Vlakno: libovolne. Chybu nehlasi.
    std::unique_ptr<IWorkflowStep> create(const std::string& id) const;

    // Overi propojeni: kroky a role existuji, format vystupu = format vstupu a rozsahy verzi se
    // prekryvaji, vice propojeni na roli jen s `many`, zadny cyklus mezi kroky.
    // Vlakno: libovolne. Chyba: InvalidArgument (neznamy krok nebo role, vice zdroju na roli bez
    // `many`, cyklus), Format (jiny format nebo verze) - vzdy s textem, ktere propojeni nesedi.
    Status checkLinks(const std::vector<Link>& links) const;

private:
    struct Entry {
        StepInfo          info;
        std::vector<Slot> inputs;
        std::vector<Slot> outputs;
        Factory           factory;
    };

    const Entry* find(const std::string& id) const;

    std::vector<Entry>       entries_;
    std::vector<std::string> install_errors_;
};

}  // namespace ithaca::workflow
