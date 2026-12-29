// @component util
// @purpose   Prisna kontrola a kraceni UTF-8 (RFC 3629) a deterministicka normalizace UTF-8 do tvaru NFC bez ICU, vhodna i pro hesla (nulovani docasnych bufferu).
// @depends   core
// @thread    any
//
// Soucast cile ithaca::core (v dostupnosti i pri ITHACA_LIB_WITH_AP=OFF). Bez I/O a bez tretich stran.
//
// Normalizace NFC (UAX #15) pouziva kompaktni vestavene tabulky a pokryva:
//   - Latin-1, Latin Extended-A, Latin Extended-B, Latin Extended Additional,
//   - rectinu (Greek), azbuku (Cyrillic),
//   - Hangul (algoritmicky rozklad a slozeni podle Unicode Standardu),
//   - Hiraganu a Katakanu (dakuten / handakuten U+3099 / U+309A),
//   - kanonicke singletony a Canonical Combining Class (CCC) pro U+0300..U+036F a U+3099/U+309A.
// Vnitrni docasne vektory codepointu se vzdy bezpecne nuluji (volatile smycka v RAII strazi),
// takze funkce jsou bezpecne i pro normalizaci tajnych hesel pred KDF.
#pragma once

#include <ithaca/core/result.h>

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>

namespace ithaca::util {

// Prisna kontrola UTF-8 podle RFC 3629 (zadne overlong sekvence, zadne nahradni pary
// U+D800..U+DFFF, nejvys U+10FFFF). Vlakno: libovolne, RT-SAFE. Chybu nehlasi.
bool isValidUtf8(std::string_view text) noexcept;

// Pocet bajtu nejvyse `max_code_points` platnych znaku UTF-8 na zacatku `text`
// (pri vadnem bajtu konci pred nim). Vlakno: libovolne, RT-SAFE. Chybu nehlasi.
size_t utf8PrefixSize(std::string_view text, size_t max_code_points) noexcept;

// Nejvetsi delka <= `max_bytes` koncici na hranici platneho znaku UTF-8
// (pri vadnem bajtu konci pred nim). Vlakno: libovolne, RT-SAFE. Chybu nehlasi.
size_t utf8TruncateBytes(std::string_view text, size_t max_bytes) noexcept;

// Pocet Unicode codepointu v platnem UTF-8.
// Chyba: Format (neplatne UTF-8). Vlakno: libovolne, RT-SAFE (bez alokace pri uspechu).
Result<size_t> utf8CodepointCount(std::string_view text) noexcept;

// Deterministicka normalizace UTF-8 do tvaru NFC (bez ICU). Vnitrni docasne vektory se vzdy
// bezpecne nuluji. Vlakno: libovolne mimo RT (alokuje).
// Chyba: Format (neplatne UTF-8).
Result<std::string> normalizeUtf8Nfc(std::string_view input);

// Presna velikost vystupu v bajtech po normalizaci `input` do NFC (pro presne alokovani
// cile u normalizeUtf8NfcInto). Vnitrni docasne vektory se bezpecne nuluji.
// Chyba: Format (neplatne UTF-8).
Result<size_t> utf8NfcEncodedSize(std::string_view input);

// Deterministicka normalizace UTF-8 do NFC primo do pameti volajiciho (bez heap alokace
// vystupniho std::string - vhodne pro citliva hesla primo do crypto::SecretBytes).
// Vraci pocet zapsanych bajtu. Pokud `output` nestaci, vrati InvalidArgument a cely `output`
// bezpecne vynuluje. Horni odhad velikosti: `input.size() * 3 + 4` nebo presne `utf8NfcEncodedSize(input)`.
// Chyba: Format (neplatne UTF-8), InvalidArgument (maly vystupni buffer).
Result<size_t> normalizeUtf8NfcInto(std::string_view input, std::span<uint8_t> output);

}  // namespace ithaca::util
