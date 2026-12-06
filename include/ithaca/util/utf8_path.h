// @component util
// @purpose   Jediny prevod mezi cestou v UTF-8 (std::string) a std::filesystem::path.
// @depends   -
// @thread    any
//
// Cesty jsou v cele knihovne i v aplikacich retezce UTF-8 (std::string). Prevod na
// std::filesystem::path a zpet jde VZDY pres tyto dve funkce - na Windows tak nezavisi na
// kodove strance procesu (path::string() tam u znaku mimo kodovou stranku vyhodi vyjimku).
// Spustitelne programy navic nesou manifest "activeCodePage UTF-8", takze i fopen, argv a
// getenv pracuji v UTF-8; processIsUtf8() overi, ze manifest plati.
#pragma once

#include <filesystem>
#include <string>
#include <string_view>

namespace ithaca::util {

// Prevede retezec UTF-8 na cestu. Vlakno: libovolne mimo RT (alokuje). Chybu nehlasi.
inline std::filesystem::path u8path(std::string_view utf8) {
    return std::filesystem::path(std::u8string(utf8.begin(), utf8.end()));
}

// Prevede cestu na retezec UTF-8. Vlakno: libovolne mimo RT (alokuje). Chybu nehlasi.
inline std::string u8str(const std::filesystem::path& path) {
    const std::u8string text = path.u8string();
    return std::string(text.begin(), text.end());
}

// Jsou uzke retezce procesu v UTF-8? Na Windows: aktivni kodova stranka je 65001 (manifest);
// jinde vzdy true. Vlakno: libovolne. Chybu nehlasi.
bool processIsUtf8() noexcept;

}  // namespace ithaca::util
