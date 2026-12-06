// @component process
// @purpose   Kodek protokolu ithaca-job-events/1 (JSON Lines): udalosti podprocesu a prikazy pro trvaly pracovni proces.
// @depends   -
// @thread    any
//
// NENI RT-SAFE (alokuje). Zavazny popis protokolu: docs/protocols/job-events.md.
//
// Jeden objekt JSON na radek. Podproces -> aplikace (stdout): hello, progress, log, state, ack,
// result, error. Aplikace -> trvaly pracovni proces (stdin): set, sync, request, pause, resume,
// stop, ping - kazdy s rostoucim `id`. Radek, ktery neni objekt JSON s polem "event", neni chyba:
// vrati se jako udalost Text (cizi knihovny obcas tisknou na stdout).
//
// Zadna funkce odtud nevyhazuje vyjimku. Tato hlavicka je jedno ze dvou mist knihovny, ktera smi
// vlozit nlohmann/json.hpp (druhe je io).
#pragma once

#include <ithaca/process/process.h>

#include <nlohmann/json.hpp>

#include <cstdint>
#include <string>
#include <string_view>

namespace ithaca::process {

using Json = nlohmann::json;

// Jmeno a verze protokolu; musi se shodovat s polem "protocol" v udalosti hello.
inline constexpr const char* kJobEventsProtocol = "ithaca-job-events/1";

// Navratove kody procesu podle protokolu.
inline constexpr int kExitOk = 0;             // uspech
inline constexpr int kExitInputError = 1;     // chyba vstupu (chybi soubor, spatna verze)
inline constexpr int kExitComputeError = 2;   // chyba vypoctu
inline constexpr int kExitCancelled = 130;    // zruseno

// Druh udalosti. Prvnich sedm prichazi od procesu; posledni tri vyrabi knihovna sama.
enum class JobEventType : uint8_t {
    Hello,      // prvni radek: protokol, jmeno ulohy, schopnosti
    Progress,   // prubeh
    Log,        // zprava do logu
    State,      // mezivysledek trvaleho procesu
    Ack,        // potvrzeni PRIJETI prikazu (ne jeho zapracovani)
    Result,     // konec uspesne prace
    Error,      // chyba
    Text,       // radek mimo protokol (neni JSON, nebo nezna udalost)
    Exited,     // proces skoncil (vyrabi knihovna; `exit` rika jak)
    Stalled,    // proces se zasekl: nepotvrdil prikaz, neodpovedel na ping nebo neposlal hello
                // (vyrabi knihovna; `code` = "ack_timeout" / "hello_timeout")
};

// Jmeno druhu udalosti pro vypisy ("hello", "exited"). Vlakno: libovolne, RT-SAFE. Chybu nehlasi.
const char* jobEventTypeName(JobEventType type) noexcept;

// Jedna udalost. Vyplnena jsou jen pole, ktera k danemu druhu patri; ostatni maji vychozi hodnotu.
struct JobEvent {
    JobEventType type = JobEventType::Text;

    // hello
    std::string protocol;
    std::string job;
    std::string worker_version;
    int64_t     pid = 0;
    Json        capabilities;            // objekt, nebo null

    // progress, log, error
    std::string phase;
    std::string message;                 // progress, log, error: anglicky text
    std::string level;                   // log: "debug" | "info" | "warning" | "error"
    int64_t     done = 0;
    int64_t     total = 0;
    std::string code;                    // error: kod chyby ("input_missing"); Stalled: duvod
    std::string detail;                  // error: podrobnosti (napr. vypis zasobniku)
    bool        fatal = false;           // error: proces po chybe skonci

    // state, result
    uint64_t    seq = 0;                 // state: poradove cislo stavu
    uint64_t    applied = 0;             // state: id posledniho ZAPRACOVANEHO prikazu (0 = zadny)
    uint64_t    applied_tag = 0;         // state: znacka volajiciho k `applied` (doplni WorkerProcess)
    uint64_t    iteration = 0;
    std::string path;                    // state, result: cesta k souboru s daty
    Json        data;                    // state, result: mala data, nebo null

    // ack (a Stalled: id prikazu, ktery zustal bez potvrzeni)
    uint64_t    id = 0;
    bool        ok = true;
    std::string error;                   // ack s ok = false: proc prikaz neprosel

    // exited
    ProcessExit exit;

    std::string text;                    // Text: puvodni radek
    Json        raw;                     // cely rozebrany objekt (i pole, ktera knihovna nezna)
};

// Rozebere jeden radek stdout na udalost. Nikdy nevyhodi vyjimku; cokoli mimo protokol je Text.
// Pole spatneho typu se ignoruje (zustane vychozi hodnota). Vlakno: libovolne. Chybu nehlasi.
JobEvent parseEventLine(std::string_view line);

// ---- prikazy pro trvaly pracovni proces -------------------------------------------------------
// Pole "id" doplni WorkerProcess::send(). Vlakno: libovolne. Chybu nehlasi.

// {"cmd":"set","key":...,"value":...} - zmena jednoho parametru nebo cile za behu.
Json makeSetCommand(std::string key, Json value);
// {"cmd":"sync","state":...} - CELY stav parametru sluzby (po startu a po restartu procesu).
Json makeSyncCommand(Json state);
// {"cmd":"request","what":...,"args":...} - jednorazova zadost uvnitr sluzby.
Json makeRequestCommand(std::string what, Json args);
// {"cmd":<name>} pro prikazy bez dalsich poli: "pause", "resume", "stop", "ping".
Json makeSimpleCommand(std::string name);

// Prevede prikaz (nebo jakykoli JSON) na JEDEN radek bez '\n'. Neplatne UTF-8 nahradi znakem
// U+FFFD, nikdy nevyhodi vyjimku. Vlakno: libovolne. Chybu nehlasi.
std::string encodeLine(const Json& json);

}  // namespace ithaca::process
