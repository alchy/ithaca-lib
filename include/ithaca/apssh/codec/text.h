// @component apssh_codec
// @purpose   Drobne prevody textu pro protokol apssh: hex <-> bajty a kontrola a kraceni UTF-8.
// @depends   core
// @thread    any
//
// Vlakno: libovolne mimo RT (alokace), neni-li receno jinak. Bez I/O.
#pragma once

#include <ithaca/core/result.h>

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace ithaca::apssh::codec {

// Hex malymi pismeny (tvar zlatych vektoru). Chybu nehlasi.
std::string toHexLower(std::span<const uint8_t> bytes);
// Hex velkymi pismeny (tvar otisku a id v logu). Chybu nehlasi.
std::string toHexUpper(std::span<const uint8_t> bytes);
// Bajty z hex textu (mala i velka pismena, zadne mezery). Chyba: Format (lichy pocet znaku,
// jiny znak nez 0-9, a-f, A-F).
Result<std::vector<uint8_t>> fromHex(std::string_view hex);

// Je text platne UTF-8 (nejkratsi tvar, zadne nahradni pary, nejvys U+10FFFF)?
// Vlakno: libovolne, RT-SAFE. Chybu nehlasi.
bool isValidUtf8(std::string_view text) noexcept;

// Delka v bajtech prvnich `max_code_points` znaku Unicode textu (cely text, je-li kratsi).
// Text musi byt platne UTF-8. Vlakno: libovolne, RT-SAFE. Chybu nehlasi.
size_t utf8PrefixSize(std::string_view text, size_t max_code_points) noexcept;

}  // namespace ithaca::apssh::codec
