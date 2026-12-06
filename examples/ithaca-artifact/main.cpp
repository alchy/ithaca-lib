// @component examples
// @purpose   Nastroj prikazove radky ithaca-artifact: vypis (dump), hlavicka (header) a kontrola (verify) artefaktu.
// @depends   artifact, io
// @thread    any
//
// Pouziti:
//   ithaca-artifact dump <soubor>     citelny JSON: hlavicka + shrnuti priloh
//   ithaca-artifact header <soubor>   jen hlavicka
//   ithaca-artifact verify <soubor>   uplna kontrola otisku a velikosti
// Navratovy kod: 0 = v poradku, 1 = artefakt nejde precist nebo neprosel kontrolou, 2 = spatne pouziti.
// Veskera logika je v knihovne (ithaca/artifact/inspect.h), aby sla testovat bez spousteni programu.
#include <ithaca/artifact/inspect.h>
#include <ithaca/io/native_vfs.h>

#include <cstdio>
#include <string>
#include <vector>

int main(int argc, char** argv) {
    const std::vector<std::string> args(argv + (argc > 0 ? 1 : 0), argv + argc);
    std::string out;
    std::string err;
    const int code = ithaca::artifact::runCli(args, ithaca::io::nativeVfs(), out, err);
    std::fputs(out.c_str(), stdout);
    std::fputs(err.c_str(), stderr);
    return code;
}
