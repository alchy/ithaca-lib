// @component io
// @purpose   Uzivatelske predvolby aplikace (jazyk, motiv, nedavne polozky) v souboru <app>.prefs.json ve spolecne slozce konfigurace.
// @depends   core, util
// @thread    worker
//
// Predvolby jsou to, co si aplikace pamatuje mezi behy a co uzivatel meni v GUI: jazyk, motiv,
// seznam nedavnych polozek a dalsi klice aplikace. Soubor je plochy JSON (io/flat_json.h) a lezi
// ve SPOLECNE slozce konfigurace (util/config_dir.h); jmeno zacina identifikatorem aplikace
// (rozhodnuti D6), takze si aplikace soubory navzajem neprepisi:
//   ~/Library/Application Support/.ithaca-config/ithaca-editor.prefs.json
// Prevzato z ithaca-legacy lib/app/prefs (jen jazyk, motiv a RecentList; MIDI port a maska
// kanalu jsou vec hudebnich aplikaci a zustavaji v ithaca-legacy-wlib).
//
//   Result<util::AppDirs> dirs = util::appDirs("ithaca-editor");
//   FlatJson file = loadPrefsFile(vfs, dirs.value()).take();     // chybejici soubor = prazdne predvolby
//   AppPrefs prefs = readPrefs(file);
//   ...
//   FlatJsonWriter writer;
//   writePrefs(writer, prefs);
//   savePrefsFile(vfs, dirs.value(), writer);
//
// Jen data a soubor: vzhled (jazyk, motiv) aplikuje vrstva GUI.
#pragma once

#include <ithaca/core/result.h>
#include <ithaca/io/flat_json.h>
#include <ithaca/io/vfs.h>
#include <ithaca/util/config_dir.h>

#include <cstddef>
#include <string>
#include <vector>

namespace ithaca::io {

// Spolecne predvolby vsech aplikaci.
struct AppPrefs {
    std::string language = "en";   // kod jazyka: "en", "cz"
    std::string theme;             // klic motivu; prazdny = vychozi motiv aplikace
    bool operator==(const AppPrefs&) const = default;
};

// Klice v souboru (stejne ve vsech aplikacich).
inline constexpr const char* kPrefLanguage = "language";
inline constexpr const char* kPrefTheme    = "theme";
// Pripona souboru predvoleb za identifikatorem aplikace.
inline constexpr const char* kPrefsFileSuffix = ".prefs.json";

// Precte spolecne predvolby; chybejici nebo prazdny klic = hodnota z `defaults`.
// Vlakno: libovolne mimo RT. Chybu nehlasi.
AppPrefs readPrefs(const FlatJson& file, const AppPrefs& defaults = {});

// Prida spolecne predvolby do zapisovace. Vlakno: jako FlatJsonWriter. Chybu nehlasi.
void writePrefs(FlatJsonWriter& writer, const AppPrefs& prefs);

// Seznam nedavnych polozek (nejnovejsi prvni, bez opakovani, nejvys `max`).
// V souboru jako "<prefix>.0", "<prefix>.1", ...
// Vsechny metody: jedno vlakno na objekt, mimo RT. Chybu nehlasi.
class RecentList {
public:
    explicit RecentList(size_t max = 6) : max_(max) {}

    // Zaradi polozku na zacatek (drivejsi vyskyt se odstrani); prazdna se ignoruje.
    void push(const std::string& item);
    // Polozky od nejnovejsi.
    const std::vector<std::string>& items() const { return items_; }
    // Nacte polozky "<prefix>.N" ze souboru (prazdne a chybejici preskoci).
    void read(const FlatJson& file, const std::string& prefix);
    // Prida polozky do zapisovace.
    void write(FlatJsonWriter& writer, const std::string& prefix) const;

private:
    size_t max_;
    std::vector<std::string> items_;
};

// Cesta k souboru predvoleb aplikace: <config_dir>/<app>.prefs.json. Soubor se nevytvari.
// Vlakno: libovolne mimo RT. Chyba: InvalidArgument (dirs bez platneho identifikatoru nebo slozky).
Result<std::string> prefsFile(const util::AppDirs& dirs);

// Nacte soubor predvoleb. Chybejici soubor NENI chyba (prvni spusteni): vrati prazdny FlatJson.
// Vadny obsah take neni chyba (tolerantni cteni - viz flat_json.h).
// Vlakno: libovolne mimo audio a GUI. Chyby: InvalidArgument (jako prefsFile, soubor nad 64 MiB), Io.
Result<FlatJson> loadPrefsFile(Vfs& vfs, const util::AppDirs& dirs);

// Zapise soubor predvoleb atomicky (pri chybe zustane puvodni soubor).
// Vlakno: libovolne mimo audio a GUI. Chyby: InvalidArgument (jako prefsFile), Io.
Status savePrefsFile(Vfs& vfs, const util::AppDirs& dirs, const FlatJsonWriter& writer);

}  // namespace ithaca::io
