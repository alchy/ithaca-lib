// @component util
// @purpose   Obsluha padu aplikace: zprava o padu se zasobnikem a poslednimi zaznamy logu.
// @depends   core
// @thread    any
//
// Pri padu zapise do zadane slozky zpravu <app>-crash-<datum-cas>.txt: aplikace, verze, duvod,
// vypis zasobniku a posledni zaznamy logu ("cerna skrinka"). Na Windows navic minidump
// <app>-crash-<datum-cas>.dmp.
//
// Chyta: std::terminate (neosetrena vyjimka C++, zniceni bezici std::thread, ...), na macOS
// signaly SIGSEGV, SIGBUS, SIGILL, SIGFPE, SIGABRT; na Windows neosetrenou vyjimku SEH, abort,
// volani ciste virtualni funkce a neplatny parametr funkce C runtime.
//
// Pri dalsim startu install() ohlasi, ze predchozi beh TETO aplikace skoncil necekane (znacka
// <app>.running zustala), a vrati cestu ke zprave. Drzi se poslednich kKeepReports zprav teto
// aplikace, starsi se mazou. Slozka muze byt spolecna vice aplikacim - vsechna jmena souboru
// zacinaji identifikatorem aplikace, takze si zpravy navzajem nemazou.
//
// Cerna skrinka: util nesmi zaviset na loggeru, proto se predava ukazatelem na funkci.
// Pro logger procesu je pripravena ithaca::log::dumpProcessBlackBox (log/log.h).
#pragma once

#include <ithaca/core/result.h>

#include <cstddef>
#include <string>

namespace ithaca::crash {

// Kolik poslednich zprav o padu jedne aplikace se ponechava.
inline constexpr int kKeepReports = 5;

// Prijemce textu cerne skrinky (jeden nebo vice radku na volani).
using BlackBoxSink = void (*)(const char* text, size_t len, void* user);
// Funkce, ktera vypise cernou skrinku do `sink`. Bezi UPROSTRED PADU: nesmi alokovat ani zamykat.
using BlackBoxDump = void (*)(BlackBoxSink sink, void* user);

struct Options {
    std::string  app;                   // identifikator aplikace (povinny), napr. "ithaca-legacy-gui"
    std::string  version;               // verze aplikace do hlavicky zpravy
    std::string  dir;                   // slozka pro zpravy (UTF-8); prazdna = jen obsluha bez souboru
    BlackBoxDump black_box = nullptr;   // vypis poslednich zaznamu logu; nullptr = bez nich
};

struct PreviousRun {
    bool        unclean = false;   // predchozi beh nedobehl do markCleanExit()
    std::string report;            // zprava o padu z toho behu ("" = zadna, napr. zabity proces)
};

// Nainstaluje obsluhu padu pro cely proces a vrati stav predchoziho behu. Volat jednou, co
// nejdriv v main (po otevreni logu). Opakovane volani prepise nastaveni (pouzivaji testy).
// Vlakno: hlavni, pri startu (neni chranena zamkem).
// Chyba: InvalidArgument (neplatny identifikator aplikace), Io (slozku nejde vytvorit).
Result<PreviousRun> install(const Options& options);

// Radny konec aplikace: smaze znacku <app>.running. Vola se i sama pri kazdem beznem konci
// procesu (return z main, exit). Vlakno: hlavni. Chybu nehlasi.
void markCleanExit();

// JEN PRO TESTY: zapise zpravu o "padu" s danym duvodem bez ukonceni procesu.
// Vlakno: libovolne mimo RT. Chyba: vraci prazdny retezec, kdyz zpravu nejde zapsat;
// jinak cestu ke zprave.
std::string writeTestReport(const char* reason);

}  // namespace ithaca::crash
