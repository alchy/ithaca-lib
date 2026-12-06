// @component io
// @purpose   Pracovni slozka nastroje nebo kroku: smazatelna mezipamet se znackou, podle ktere se smi vycistit.
// @depends   core
// @thread    worker
//
// Pracovni slozka drzi to, co patri rozpracovane praci a da se kdykoli spocitat znovu (nahledy
// snimku, vyrezy, mezivysledky) - NE vysledky (ty jsou artefakty) a NE nastaveni (to je ve slozce
// konfigurace). Jmeno podle ithaca-legacy lib/tooling/work_dir.h:
//   <koren>/<program>-work            workDirPath(vfs, root, "vpiano-studio")
//   <koren>/<program>-work/<polozka>  workDirPath(vfs, root, "vpiano-studio", "PETROVICE")
//
// Aby cisteni nikdy nesmazalo cizi slozku, prepareWorkDir() do slozky zapise znacku
// (soubor ".ithaca-work") a clearWorkDir() bez znacky odmitne cokoli mazat.
#pragma once

#include <ithaca/core/result.h>
#include <ithaca/io/vfs.h>

#include <cstddef>
#include <string>

namespace ithaca::io {

// Jmeno souboru znacky v pracovni slozce.
inline constexpr const char* kWorkDirMarker = ".ithaca-work";

// Je to pouzitelne jmeno programu nebo polozky? 1 az 64 bajtu UTF-8 z beznych znaku vcetne
// mezery (napr. "Steinway D", "clip_01.v2"). Odmita: "." a "..", oddelovace cest '/' a '\',
// znaky zakazane ve jmenech souboru na Windows (: * ? " < > |), ridici znaky a mezeru nebo
// tecku na konci (Windows je tise uriznou) a mezeru na zacatku. Vlakno: libovolne, RT-SAFE.
// Chybu nehlasi.
bool isValidWorkName(const std::string& name) noexcept;

// Cesta pracovni slozky: <root>/<program>-work[/<item>]. Nic nevytvari. Prazdny `root` =
// pracovni slozka procesu. Vlakno: libovolne mimo RT.
// Chyba: InvalidArgument (neplatne jmeno programu nebo polozky).
Result<std::string> workDirPath(Vfs& vfs, const std::string& root, const std::string& program,
                                const std::string& item = {});

// Vytvori pracovni slozku (vcetne nadrazenych) a zapise do ni znacku. Opakovane volani nevadi.
// Vlakno: libovolne mimo audio a GUI. Chyby: InvalidArgument (jako workDirPath), Io (slozku
// nebo znacku nejde vytvorit).
Result<std::string> prepareWorkDir(Vfs& vfs, const std::string& root, const std::string& program,
                                   const std::string& item = {});

// Je `dir` pracovni slozka (lezi v ni znacka)? Vlakno: libovolne mimo audio a GUI. Chybu nehlasi.
bool isWorkDir(Vfs& vfs, const std::string& dir);

// Smaze obsah pracovni slozky (soubory i podslozky); slozka sama a znacka zustanou. Vraci pocet
// smazanych souboru. Symbolicky odkaz ve slozce se smaze jako odkaz - jeho cil zustane.
// Vlakno: libovolne mimo audio a GUI.
// Chyby: InvalidArgument (ve slozce neni znacka - neni to pracovni slozka, nic se nesmaze),
// Io (neco smazat neslo; co slo, je smazano).
Result<size_t> clearWorkDir(Vfs& vfs, const std::string& dir);

}  // namespace ithaca::io
