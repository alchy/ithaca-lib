// @component io
// @purpose   Otisk obsahu (CRC-32 jako 8 hexadecimalnich znaku) a kanonicky text JSON, ze ktereho se otisk pocita.
// @depends   core
// @thread    worker
//
// To, co vrstva artifact pouziva pro otisky, jako verejne funkce: otisk bloku bajtu, otisk
// souboru (cteny po castech) a KANONICKY text JSON. Kanonicky text je presne dany (viz
// docs/protocols/artifact-header.md, oddil "Kanonicky JSON"), aby stejna hodnota dala stejne
// bajty v C++, v Pythonu (python/ithaca_artifact) i v kazde dalsi implementaci:
//   - klice objektu serazene podle bajtu UTF-8, zadne mezery,
//   - cela cisla desitkove, desetinna cisla nejkratsim zapisem, ktery se precte zpet na stejnou
//     hodnotu (canonicalNumber), nekonecno a NaN jako null,
//   - retezce s nejmensim nutnym escapovanim, UTF-8 beze zmeny.
// Otisk NENI kryptograficky: hlida nahodne poskozeni a zmenu obsahu, ne umysl.
#pragma once

#include <ithaca/core/result.h>
#include <ithaca/io/file_handle.h>
#include <ithaca/io/json_file.h>
#include <ithaca/io/vfs.h>

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

namespace ithaca::io {

// CRC-32 jako 8 malych hexadecimalnich znaku ("0a1b2c3d"). Vlakno: libovolne mimo RT (alokuje).
// Chybu nehlasi.
std::string hashHex(uint32_t crc);

// Otisk bloku bajtu: CRC-32 (IEEE, jako zlib) jako 8 hexadecimalnich znaku.
// Vlakno: libovolne mimo RT (alokuje). Chybu nehlasi.
std::string hashBytes(const void* data, size_t size);
// Totez pro text. Vlakno a chyby jako hashBytes.
inline std::string hashText(std::string_view text) { return hashBytes(text.data(), text.size()); }

// CRC-32 celeho otevreneho souboru, cteno po 1 MiB (pamet nezavisi na velikosti souboru).
// Vlakno: libovolne mimo audio a GUI. Chyba: false = cteni selhalo (`out` se nezmeni).
bool crcOfHandle(const IFileHandle& handle, uint32_t& out);

// Otisk souboru (jako hashBytes nad jeho obsahem), cteno po castech.
// Vlakno: libovolne mimo audio a GUI. Chyby: NotFound (soubor neni), Io (cteni selhalo).
Result<std::string> hashFile(Vfs& vfs, const std::string& path);

// Desetinne cislo v kanonickem zapisu: nejmensi pocet platnych cislic p (1 az 17), pro ktery se
// spravne zaokrouhleny zapis "%.{p-1}e" precte zpet na stejnou hodnotu; rozlozeni cislic:
//   1.0  0.5  -0.0  123456.789  0.0001  1e-05  1.5e+20  1e+15  (vzdy tecka nebo exponent)
// Nezavisi na jazyku systemu (LC_NUMERIC). Nekonecno a NaN vraci "null".
// Vlakno: libovolne mimo RT (alokuje). Chybu nehlasi.
std::string canonicalNumber(double value);

// Kanonicky text JSON. indent < 0 = jeden radek bez mezer (z toho se pocita otisk);
// indent >= 0 = citelny vypis s odsazenim (stejne hodnoty, jen bile znaky navic).
// Binarni hodnota do textu nepatri; vypise se jako u io::dumpJson.
// Vlakno: libovolne mimo RT. Chybu nehlasi.
std::string canonicalJson(const Json& json, int indent = -1);

// Otisk hodnoty JSON = hashText(canonicalJson(json)). Vlakno: libovolne mimo RT. Chybu nehlasi.
std::string hashJson(const Json& json);

}  // namespace ithaca::io
