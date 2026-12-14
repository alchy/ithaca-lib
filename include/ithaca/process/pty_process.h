// @component process
// @purpose   Podproces na pseudoterminalu (Windows ConPTY, POSIX pty): surove bajty obema smery, zmena velikosti, ukonceni, navratovy kod.
// @depends   core
// @thread    worker
//
//   process::PtyProcess terminal;
//   Status started = terminal.start({.args = {"/bin/bash", "-l"}, .size = {120, 40}});
//   while (terminal.pump(&sink, 10)) {                    // vystup jde do sink.onStdoutBytes()
//       size_t taken = terminal.writeSome(input).value();  // vstup: kolik se prave veslo
//   }
//   int code = terminal.exitCode();
//
// Na rozdil od Process (roury) bezi program na terminalu: vystup je jeden proud se sekvencemi VT
// (UTF-8), stdout a stderr se nerozlisuji. Jeden objekt obsluhuje jedno vlakno (start, pump,
// writeSome, resize); terminate() smi volat kdokoli. NENI RT-SAFE.
#pragma once

#include <ithaca/core/result.h>
#include <ithaca/process/process.h>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace ithaca::process {

// Velikost terminalu ve znacich. Meze 1 az 1000; mimo ne se hodnota orizne.
struct PtySize {
    uint16_t columns = 80;
    uint16_t rows = 24;
};

struct PtySpec {
    std::vector<std::string> args;       // args[0] = program (cesta, nebo jmeno hledane v PATH); BEZ shellu
    std::string working_dir;             // prazdne = pracovni slozka rodice
    std::vector<std::pair<std::string, std::string>> env;   // prida / prepise promenne prostredi
    PtySize size;
};

class PtyProcess {
public:
    PtyProcess();
    // Bezici proces ukonci a pocka na nej (nejdele nekolik sekund).
    ~PtyProcess();
    PtyProcess(const PtyProcess&) = delete;
    PtyProcess& operator=(const PtyProcess&) = delete;

    // Spusti program na novem pseudoterminalu. Objekt jde pouzit jen jednou.
    // Chyby: InvalidArgument (prazdne args, uz spusteno), NotFound (program nebo slozka), Io.
    Status start(const PtySpec& spec);

    // Jedno kolo: ceka nejdele `timeout_ms` na vystup a preda ho sink->onStdoutBytes (sink smi byt
    // nullptr = vystup se zahodi). false = program skoncil a vystup je docteny (exitCode() plati).
    bool pump(IByteSink* sink, int timeout_ms);

    // Zapise na vstup terminalu, co se prave vejde, a vrati pocet bajtu (i 0). Neblokuje; zbytek
    // posle volajici po dalsim pump(). Chyby: InvalidArgument (nebezi), Io (terminal zavrel vstup).
    Result<size_t> writeSome(std::span<const uint8_t> data);

    // Nova velikost terminalu. Chyby: InvalidArgument (nebezi), Io.
    Status resize(PtySize size);

    // Ukonci program (Windows: cely strom procesu; POSIX: zaveseni terminalu a skupina programu).
    // Dotazeni udela dalsi pump(). Smi volat kterekoli vlakno.
    void terminate();

    // Navratovy kod; na POSIX u ukonceni signalem 128 + cislo signalu.
    int exitCode() const;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace ithaca::process
