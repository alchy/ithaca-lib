// @component view
// @purpose   Stranka (IPage) a hooky aplikace (IApp) v rozsahu, ktery nepotrebuje okno.
// @depends   -
// @thread    gui
//
// IPage je jedna obrazovka nebo krok workflow: dostane `Ui&` a nakresli se. IApp jsou hooky cele
// aplikace - jedine misto, kde knihovna vola aplikaci. Obe rozhrani jdou prelozit a otestovat bez
// okna (testkit::RecordingUi). Spusteni s oknem (runApp, AppServices: titulek, schranka, obrazky,
// dialogy) prida vrstva gui v milniku M6 a na tato rozhrani navaze.
//
// Poradi volani v jednom snimku: onFrameBegin() -> draw() -> (knihovna vykresli a prezentuje).
#pragma once

#include <ithaca/view/input.h>
#include <ithaca/view/ui.h>

#include <string>
#include <vector>

namespace ithaca::view {

// Jedna stranka aplikace (obrazovka, zalozka, krok workflow).
class IPage {
public:
    virtual ~IPage() = default;

    // Staly identifikator stranky anglicky ("play", "fit"); pouziva se v cestach id a v nastaveni.
    // Vlakno: GUI. Chybu nehlasi.
    virtual const char* id() const = 0;
    // Nadpis stranky anglicky (zalozka); GUI ho prelozi. Vlakno: GUI. Chybu nehlasi.
    virtual const char* title() const = 0;
    // Stranka se stala viditelnou (prepnuti zalozky). Vlakno: GUI. Chybu nehlasi.
    virtual void onShow() {}
    // Stranka prestala byt videt. Vlakno: GUI. Chybu nehlasi.
    virtual void onHide() {}
    // Vykresli stranku do obdelniku `box`. Vola se kazdy snimek, dokud je stranka videt; nesmi
    // blokovat ani cekat na jine vlakno. Vlakno: GUI. Chybu nehlasi (chyby ukazuje stranka sama).
    virtual void draw(Ui& ui, Box box) = 0;
    // Soubory pretazene na okno, kdyz je stranka videt (cesty UTF-8). Vraci true, kdyz je prevzala.
    // Vlakno: GUI. Chybu nehlasi.
    virtual bool onDrop(const std::vector<std::string>& /*paths*/) { return false; }
};

// Hooky aplikace: jedine misto, kde knihovna vola aplikaci.
class IApp {
public:
    virtual ~IApp() = default;

    // "Jednou za snimek" pred kreslenim: doruceni vysledku uloh (JobManager::pump), prevzeti novych
    // verzi stavu sluzeb, odlozene zmeny struktury. Vlakno: GUI. Chybu nehlasi.
    virtual void onFrameBegin(const FrameInfo& /*frame*/) {}
    // Cely snimek. Nesmi blokovat. Vlakno: GUI. Chybu nehlasi.
    virtual void draw(Ui& ui) = 0;
    // Soubory pretazene na okno (cesty UTF-8). Vlakno: GUI. Chybu nehlasi.
    virtual void onDrop(const std::vector<std::string>& /*paths*/) {}
    // "Smim zavrit okno?" (neulozena prace, bezici uloha). false = okno zustane otevrene.
    // Vlakno: GUI. Chybu nehlasi.
    virtual bool allowClose() { return true; }
    // true = aplikace chce skoncit (napr. polozka nabidky). Vlakno: GUI. Chybu nehlasi.
    virtual bool quitRequested() const { return false; }
    // Posledni volani pred koncem smycky snimku. Vlakno: GUI. Chybu nehlasi.
    virtual void onShutdown() {}
};

}  // namespace ithaca::view
