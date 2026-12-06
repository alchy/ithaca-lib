// @component artifact
// @purpose   Citelny vypis artefaktu (hlavicka + shrnuti priloh) a logika nastroje prikazove radky ithaca-artifact.
// @depends   core, io
// @thread    worker
//
// Slouzi k ladeni: "co v tom souboru je?". Velka data se nevypisuji - binarni blok a ciselne
// pole se nahradi shrnutim (typ, rozmery, pocet bajtu), dlouha pole se zkrati.
#pragma once

#include <ithaca/core/result.h>
#include <ithaca/io/json_file.h>
#include <ithaca/io/vfs.h>

#include <cstddef>
#include <string>
#include <vector>

namespace ithaca::artifact {

// Shrne hodnotu JSON pro vypis:
//   binarni blok          -> {"$binary": <pocet bajtu>}
//   pole {dtype, shape, data} -> {"$array": {"dtype": ..., "shape": [...], "bytes": ...}}
//   pole delsi nez max_items  -> prvnich max_items prvku + {"$more": <kolik chybi>}
//   retezec delsi nez 200 znaku -> zkraceny, s "..." na konci
// Vlakno: libovolne mimo RT. Chybu nehlasi.
io::Json summarizeJson(const io::Json& value, size_t max_items = 16);

// Popis artefaktu: {"header": {...}, "attachments": [{name, path, bytes, fingerprint, content}]}.
// "content" je shrnuti prilohy s binarnim JSON; u jinych priloh (PNG ...) null.
// Vlakno: libovolne mimo audio a GUI. Chyby: jako artifact::open(); poskozena priloha se
// nehlasi chybou, ale polem "error" u prilohy (vypis ma ukazat co nejvic).
Result<io::Json> describe(io::Vfs& vfs, const std::string& path);

// Logika nastroje `ithaca-artifact` (examples/ithaca-artifact). `args` jsou argumenty bez jmena programu:
//   dump <soubor>     citelny JSON: hlavicka + shrnuti priloh
//   header <soubor>   jen hlavicka
//   verify <soubor>   uplna kontrola otisku a velikosti
// Vystup jde do `out`, chyby do `err` (anglicky). Navratovy kod: 0 = v poradku, 1 = artefakt
// nejde precist nebo neprosel kontrolou, 2 = spatne pouziti.
// Vlakno: libovolne mimo audio a GUI. Chybu nehlasi jinak nez navratovym kodem.
int runCli(const std::vector<std::string>& args, io::Vfs& vfs, std::string& out, std::string& err);

}  // namespace ithaca::artifact
