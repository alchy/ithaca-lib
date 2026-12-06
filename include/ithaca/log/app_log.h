// @component log
// @purpose   Otevreni souboru logu aplikace: urceni slozky logu a jmena souboru podle programu.
// @depends   core
// @thread    any
//
// Slozka logu se urci v tomto poradi:
//   1. AppLogOptions::log_dir (aplikace sem preda napr. hodnotu parametru --log-dir),
//   2. promenna prostredi ITHACA_LOG_DIR (spousteci wrappery ji nastavuji na ./logs),
//   3. <spolecna slozka konfigurace>/logs  (util/config_dir.h).
// Soubor se jmenuje <program>.log. Kazdy PROGRAM ma vlastni soubor: prehravac a nastroj bezi
// bezne soucasne a nesmeji si navzajem rotovat tentyz soubor.
#pragma once

#include <ithaca/core/result.h>
#include <ithaca/log/log.h>

#include <cstdint>
#include <string>

namespace ithaca::log {

// Promenna prostredi se slozkou logu.
inline constexpr const char* kLogDirEnv = "ITHACA_LOG_DIR";

struct AppLogOptions {
    std::string app;                 // identifikator aplikace (povinny), napr. "ithaca-legacy-gui"
    std::string program;             // jmeno souboru logu bez pripony; prazdne = stejne jako app
    std::string log_dir;             // slozka logu; prazdna = rozhodni podle poradi vyse
    std::string config_dir;          // presmerovani slozky konfigurace pro bod 3 (testy); prazdne = vychozi
    uint64_t    rotate_bytes = 5u * 1024u * 1024u;   // velikost, nad kterou se soubor presune na .1
    bool        start_rt_flush = true;               // spustit flush vlakno RT zprav
    Logger*     logger = nullptr;                    // nullptr = Logger::instance()
};

// Urci slozku logu podle poradi vyse a vytvori ji. Hodi se i pro zpravy o padu, ktere patri do
// teze slozky (crash::Options::dir). Vlakno: libovolne mimo RT (I/O).
// Chyba: InvalidArgument (neplatny identifikator aplikace), Io (slozku nejde vytvorit).
Result<std::string> resolveLogDir(const AppLogOptions& options);

// Otevre soubor <slozka logu>/<program>.log na loggeru (s rotaci), zapise uvodni radek behu a
// - kdyz start_rt_flush - spusti flush vlakno. Vraci skutecnou cestu k souboru.
// Vlakno: hlavni, pri startu (mimo RT).
// Chyba: InvalidArgument (neplatny identifikator aplikace nebo programu), Io (slozku nebo soubor
// nejde vytvorit). Pri chybe logger dal pise jen na konzoli.
Result<std::string> openAppLog(const AppLogOptions& options);

}  // namespace ithaca::log
