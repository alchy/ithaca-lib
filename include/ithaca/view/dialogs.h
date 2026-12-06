// @component view
// @purpose   Rozhrani asynchronnich systemovych dialogu (otevrit soubor, slozku, ulozit) bez SDL.
// @depends   -
// @thread    gui
//
// Systemovy dialog NEBLOKUJE: stranka o nej pozada, dostane cislo a v dalsich snimcich se pta
// take(), zda uz uzivatel vybral. Dialogy uvnitr okna (potvrzeni, zprava, prohlizec slozek) jsou
// widgety Ui::beginModal a Ui::folderBrowser.
//
// Implementace: ithaca::gui (SDL, milnik M7); testkit::FakeDialogs (testy bez okna).
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace ithaca::view {

// Filtr souboru: jmeno pro uzivatele a pripony oddelene strednikem ("WAV recordings", "wav;wave").
struct FileFilter {
    std::string name;
    std::string pattern;
};

// Cislo otevreneho dialogu. 0 = zadny.
using DialogId = uint32_t;

class Dialogs {
public:
    virtual ~Dialogs() = default;

    // Otevre dialog vyberu souboru (`many` = vice souboru). Vlakno: GUI; neblokuje.
    // Chyba: 0, kdyz dialog nejde otevrit.
    virtual DialogId openFile(const std::vector<FileFilter>& filters, const std::string& start_dir, bool many) = 0;
    // Otevre dialog vyberu slozky. Vlakno: GUI; neblokuje. Chyba: 0, kdyz dialog nejde otevrit.
    virtual DialogId openFolder(const std::string& start_dir) = 0;
    // Otevre dialog ulozeni souboru. Vlakno: GUI; neblokuje. Chyba: 0, kdyz dialog nejde otevrit.
    virtual DialogId saveFile(const std::vector<FileFilter>& filters, const std::string& start_path) = 0;
    // Vyzvedne vysledek: vraci true PRAVE JEDNOU, az uzivatel dialog zavre. Prazdny seznam `paths`
    // = uzivatel zrusil. Cesty jsou v UTF-8. Vlakno: GUI, kazdy snimek; neblokuje.
    // Chybu nehlasi (nezname cislo vraci false).
    virtual bool take(DialogId id, std::vector<std::string>& paths) = 0;
};

}  // namespace ithaca::view
