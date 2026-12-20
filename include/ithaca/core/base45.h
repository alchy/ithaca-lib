// @component core
// @purpose   Base45 podle RFC 9285 (text pro alfanumericky rezim QR kodu): kodovani bajtu a striktni dekodovani.
// @depends   -
// @thread    any
//
// Bez I/O a bez tretich stran. Abeceda (RFC 9285, kap. 4.2): 0-9, A-Z, mezera a $ % * + - . / :
// Dvojice bajtu [a, b] -> n = a * 256 + b -> tri znaky c d e, kde n = c + d * 45 + e * 45^2;
// posledni samostatny bajt -> dva znaky. Ze 2 bajtu jsou 3 znaky, z 1 bajtu 2 znaky.
//
// Dekodovani je STRIKTNI (RFC 9285, kap. 6: "MUST be rejected"): jen znaky abecedy (mala pismena
// ne), delka mod 3 neni 1, trojice nad 65535 a posledni dvojice nad 255 jsou chyba.
// Chyby nikdy neobsahuji dekodovany text.
//
// Varianta *Into zapisuje do pameti volajiciho (tajemstvi bez docasneho std::vector); pri chybe
// muze byt vystup castecne prepsany.
#pragma once

#include <ithaca/core/result.h>

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace ithaca::core {

// Nejvetsi pocet bajtu z textu dane delky. Vlakno: libovolne, RT-SAFE. Chybu nehlasi.
constexpr size_t base45DecodedMaxSize(size_t text_size) noexcept { return text_size / 3 * 2 + (text_size % 3 == 2 ? 1 : 0); }

// Base45 RFC 9285. Vlakno: libovolne mimo RT (alokuje). Chybu nehlasi.
std::string base45Encode(std::span<const uint8_t> data);

// Striktni dekodovani Base45. Chyba: Format (neplatny znak, delka mod 3 == 1, hodnota mimo rozsah).
Result<std::vector<uint8_t>> base45Decode(std::string_view text);

// Totez do pameti volajiciho; vraci pocet zapsanych bajtu. Vystup musi mit aspon
// base45DecodedMaxSize(text.size()) bajtu. Nealokuje. Chyba: Format, InvalidArgument (maly vystup).
Result<size_t> base45DecodeInto(std::string_view text, std::span<uint8_t> output);

}  // namespace ithaca::core
