// @component util
// @purpose   Spolecna uzivatelska slozka konfigurace a jmena souboru podle identifikatoru aplikace.
// @depends   core
// @thread    any
//
// Vsechny aplikace projektu Ithaca smeji zapisovat do JEDNE spolecne slozky:
//   macOS    ~/Library/Application Support/.ithaca-config
//   Windows  %APPDATA%\.ithaca-config   (s ConfigDirScope::Local %LOCALAPPDATA%\.ithaca-config)
//   jinde    $XDG_CONFIG_HOME/.ithaca-config, jinak ~/.config/.ithaca-config
//   zalozni  ~/.ithaca-config   (Windows %USERPROFILE%\.ithaca-config)
//
// Aby si aplikace soubory navzajem neprepsaly, jmeno KAZDEHO souboru zacina povinnym
// identifikatorem aplikace (rozhodnuti D6):
//   ithaca-legacy-gui.json, sampler-extractor.json, ithaca-editor.layout.json, ithaca-editor.log
// Bez platneho identifikatoru knihovna cestu nevyda (vrati chybu, zadny tichy vychozi nazev).
//
// Presmerovani slozky (testy, prenosna instalace), v tomto poradi:
//   1. parametr override_dir funkce appDirs(),
//   2. promenna prostredi ITHACA_CONFIG_DIR,
//   3. vychozi umisteni podle platformy (vyse).
// Testy NIKDY nepouzivaji bod 3 - vzdy predaji docasnou slozku.
#pragma once

#include <ithaca/core/result.h>

#include <string>

namespace ithaca::util {

// Jmeno spolecne slozky a promenne prostredi pro jeji presmerovani.
inline constexpr const char* kConfigDirName = ".ithaca-config";
inline constexpr const char* kConfigDirEnv  = "ITHACA_CONFIG_DIR";

// Vychozi umisteni slozky konfigurace podle platformy (cesty v UTF-8).
struct ConfigDirCandidates {
    std::string primary;    // hlavni umisteni; prazdne = nezname (chybi promenna prostredi)
    std::string fallback;   // zalozni umisteni v domovske slozce; prazdne = nezname
};

// Spocita vychozi umisteni. Jen cte promenne prostredi (HOME, APPDATA, ...); NIC nevytvari
// a nezapisuje. Vlakno: libovolne mimo RT. Chyba: nezname umisteni je prazdny retezec.
ConfigDirCandidates defaultConfigDirCandidates();

// Kde ma vychozi slozka lezet. Lisi se jen na Windows; jinde davaji obe hodnoty stejnou slozku.
enum class ConfigDirScope {
    Roaming,   // jako funkce bez teto volby: Windows %APPDATA% (v domene se synchronizuje mezi pocitaci)
    Local,     // mistni, nesynchronizovana: Windows %LOCALAPPDATA% - pro data, ktera nesmi
               // cestovat s profilem uzivatele na jiny stroj (napr. identita zarizeni)
};

// Jako defaultConfigDirCandidates(), s volbou umisteni. Vlakno a chyby stejne.
ConfigDirCandidates defaultConfigDirCandidates(ConfigDirScope scope);

// Vysledek pokusu pripravit slozku pro zapis.
struct ConfigDir {
    std::string dir;                // pouzita slozka (prazdna, kdyz ok == false)
    bool        ok       = false;   // da se do ni zapisovat
    bool        fallback = false;   // hlavni umisteni neslo, pouzito zalozni
    std::string problem;            // co neslo (anglicky, pro log); prazdne = vse v poradku
};

// Vytvori slozku `primary` a overi zapis zkusebnim souborem; kdyz to nejde, zkusi `fallback`.
// Vlakno: libovolne mimo RT (I/O). Chyba: ok == false a text v `problem`.
ConfigDir resolveConfigDir(const std::string& primary, const std::string& fallback);

// Je `app` platny identifikator aplikace? Pravidla: 1 az 48 znaku, jen a-z A-Z 0-9 '-' '_'.
// Tecka ani lomitko v nem byt nesmi: tecka oddeluje identifikator od zbytku jmena souboru, takze
// cast jmena pred prvni teckou je vzdy presne identifikator (dve aplikace se na jmene nepotkaji).
// Vlakno: libovolne, RT-SAFE. Chybu nehlasi.
bool isValidAppId(const std::string& app) noexcept;

// Slozka konfigurace pripravena pro jednu aplikaci.
struct AppDirs {
    std::string app;                // identifikator aplikace, napr. "ithaca-editor"
    std::string config_dir;         // spolecna slozka konfigurace (existuje, jde do ni zapisovat)
    bool        fallback = false;   // pouzito zalozni umisteni
    std::string note;               // upozorneni pro log (proc se pouzilo zalozni); jinak prazdne
};

// Pripravi spolecnou slozku konfigurace pro aplikaci `app`. Poradi umisteni: override_dir ->
// promenna ITHACA_CONFIG_DIR -> vychozi podle platformy (se zalozni slozkou v domove).
// Slozku vytvori a overi, ze do ni jde zapsat. Vysledek se neuklada do cache - volej jednou
// pri startu. Vlakno: libovolne mimo RT (I/O).
// Chyba: InvalidArgument (neplatny identifikator), Io (zadne umisteni nejde vytvorit / zapsat).
Result<AppDirs> appDirs(const std::string& app, const std::string& override_dir = {});

// Jako appDirs(app, override_dir), ale `scope` vybira vychozi umisteni (krok 3); na presmerovani
// (override_dir, promenna prostredi) nema vliv. Vlakno a chyby stejne.
Result<AppDirs> appDirs(const std::string& app, const std::string& override_dir, ConfigDirScope scope);

// Cesta k souboru aplikace: <config_dir>/<app><suffix>. `suffix` zacina teckou:
//   configFile(dirs, ".json")         -> .../ithaca-editor.json          (hlavni konfigurace)
//   configFile(dirs, ".layout.json")  -> .../ithaca-editor.layout.json   (rozvrzeni okna)
// Soubor se nevytvari. Vlakno: libovolne mimo RT (alokuje).
// Chyba: InvalidArgument (dirs bez platneho identifikatoru nebo slozky; suffix prazdny,
// nezacina teckou, nebo obsahuje lomitko ci "..").
Result<std::string> configFile(const AppDirs& dirs, const std::string& suffix);

// Podslozka aplikace: <config_dir>/<app><suffix>, napr. suffix ".presets". Slozku vytvori.
// Vlakno: libovolne mimo RT (I/O). Chyba: InvalidArgument (jako configFile), Io (slozku nejde
// vytvorit).
Result<std::string> configSubdir(const AppDirs& dirs, const std::string& suffix);

}  // namespace ithaca::util
