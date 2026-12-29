// @component core
// @purpose   Base32 podle RFC 4648 (s vyplni '=' nebo bez ni) a Crockford Base32: kodovani bajtu a striktni dekodovani.
// @depends   -
// @thread    any
//
// Bez I/O a bez tretich stran. Poradi bitu je u obou abeced stejne (RFC 4648, kap. 6): bajty se
// ctou jako jeden proud bitu od nejvyssiho bitu prvniho bajtu, kazdy znak nese dalsich 5 bitu,
// posledni znak se doplni nulovymi bity. Z n znaku tedy vznikne floor(5n / 8) bajtu.
//
// Dekodovani je STRIKTNI - prijme jen jediny kanonicky zapis bajtu:
//   - jen znaky abecedy (RFC 4648: velka pismena A-Z a cislice 2-7), zadne mezery ani konce radku,
//   - delka, ktera muze vzniknout zakodovanim (pocet znaku bez vyplne mod 8 je 0, 2, 4, 5 nebo 7),
//   - doplnkove bity v poslednim znaku jsou nulove,
//   - vypln '=' presne podle volby Base32Padding (Required: delka nasobkem 8 a vypln jen na konci;
//     None: zadne '=').
// Chyby nikdy neobsahuji dekodovany text (muze to byt tajemstvi, napr. seed TOTP).
//
// Tajemstvi: varianty *Into zapisuji do pameti volajiciho (napr. crypto::SecretBytes::mutableView()),
// takze dekodovany klic nevznikne v docasnem std::vector. Pri chybe muze byt vystup castecne
// prepsany - volajici ho zahodi (SecretBytes se pri zaniku vynuluje).
//
// Crockford Base32 (https://www.crockford.com/base32.html) definuje zapis CISEL; tady se pouziva
// na bajty se stejnym poradim bitu jako RFC 4648 (abeceda 0-9 A-Z bez I, L, O, U, bez vyplne).
// Kontrolni znak (mod 37) ze specifikace se nepouziva - kontrolu si dela aplikace sama.
// Pro kody, ktere nejsou zarovnane na bajty (napr. 202 bitu ve 41 znacich), jsou funkce po
// jednom znaku: crockfordSymbol a crockfordValue.
#pragma once

#include <ithaca/core/result.h>

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace ithaca::core {

// Vypln '=' u Base32 podle RFC 4648.
enum class Base32Padding {
    Required,   // vystup kodovani ma delku nasobkem 8; dekodovani vyplnu vyzaduje
    None,       // bez '=' (RFC 4648, kap. 3.2 pripousti vynechani); dekodovani '=' odmitne
};

// Nejvetsi pocet bajtu, ktery muze vzniknout dekodovanim textu dane delky (Base32 i Crockford).
// Vlakno: libovolne, RT-SAFE. Chybu nehlasi.
constexpr size_t base32DecodedMaxSize(size_t text_size) noexcept { return text_size / 8 * 5 + (text_size % 8) * 5 / 8; }

// Base32 RFC 4648 (abeceda A-Z 2-7). Vlakno: libovolne mimo RT (alokuje). Chybu nehlasi.
std::string base32Encode(std::span<const uint8_t> data, Base32Padding padding = Base32Padding::Required);

// Striktni dekodovani Base32 RFC 4648 (viz pravidla nahore).
// Chyba: Format (neplatny znak, delka, nenulove doplnkove bity, vypln jinak nez dle volby).
Result<std::vector<uint8_t>> base32Decode(std::string_view text, Base32Padding padding = Base32Padding::Required);

// Totez do pameti volajiciho; vraci pocet zapsanych bajtu. Vystup musi mit aspon
// base32DecodedMaxSize(text.size()) bajtu. Nealokuje. Chyba: Format (jako base32Decode),
// InvalidArgument (maly vystup).
Result<size_t> base32DecodeInto(std::string_view text, Base32Padding padding, std::span<uint8_t> output);

// Jak se ma cist text v Crockford Base32.
enum class CrockfordInput {
    Canonical,              // jen velka pismena kanonicke abecedy 0-9 A-Z bez I, L, O, U (presne vystup kodovani)
    Human,                  // text psany clovekem podle specifikace: mala pismena = velka, I a L = 1, O = 0,
                            // pomlcky '-' se preskoci. U a jine znaky (i mezery) jsou chyba.
    StrictCaseInsensitive,  // mala pismena = velka, pomlcky '-' se preskoci, ale PRISNE odmita I, L, O, U
                            // (zadne premapovani I/L -> 1 ani O -> 0).
};

// Crockford Base32 bez vyplne, velkymi pismeny. Vlakno: libovolne mimo RT (alokuje). Chybu nehlasi.
std::string crockfordEncode(std::span<const uint8_t> data);

// Striktni dekodovani Crockford Base32 (delka a doplnkove bity jako u Base32 bez vyplne; pomlcky
// v rezimech Human a StrictCaseInsensitive se do delky nepocitaji).
// Chyba: Format (neplatny znak, delka, nenulove doplnkove bity).
Result<std::vector<uint8_t>> crockfordDecode(std::string_view text, CrockfordInput input = CrockfordInput::Canonical);

// Totez do pameti volajiciho; vraci pocet zapsanych bajtu. Vystup musi mit aspon
// base32DecodedMaxSize(text.size()) bajtu. Nealokuje. Chyba: Format, InvalidArgument (maly vystup).
Result<size_t> crockfordDecodeInto(std::string_view text, CrockfordInput input, std::span<uint8_t> output);

// Nejmensi pocet bajtu potrebny pro `symbol_count` 5bitovych znaku: ceil(symbol_count * 5 / 8).
// Vlakno: libovolne, RT-SAFE. Chybu nehlasi.
constexpr size_t crockfordBitBufferSize(size_t symbol_count) noexcept {
    return (symbol_count * 5 + 7) / 8;
}

// Zakoduje presne `symbol_count` 5bitovych znaku (MSB-first) z `msb_bits` (delka >= crockfordBitBufferSize).
// Kdyz `group_size > 0`, vlozi '-' po kazdych `group_size` znacich (napr. 4 -> "XXXX-XXXX-...").
// Vhodne pro kody nezarovnane na bajty (napr. 202bitove kody = 41 znaku, 120bitove fraze = 24 znaku).
// Vlakno: libovolne mimo RT (alokuje). Chyba: InvalidArgument (maly vstupni buffer nebo preteceni).
Result<std::string> crockfordEncodeBits(std::span<const uint8_t> msb_bits,
                                        size_t symbol_count,
                                        size_t group_size = 0);

// Dekoduje presne `expected_symbols` 5bitovych znaku do MSB-first bitoveho bufferu `out_msb_bits`
// (vystup se nejdriv vynuluje; prebytecne dolni bity posledniho bajtu zustanou 0).
// Pokud `skip_whitespace == true`, preskakuje i ASCII bile znaky (' ', '\t', '\r', '\n').
// Pomlcky '-' se preskakuji v rezimech Human a StrictCaseInsensitive (ne v Canonical).
// Pri jakekoli chybe bezpecne vynuluje docasne promene i `out_msb_bits`.
// Vlakno: libovolne, RT-SAFE (nealokuje pri uspechu).
// Chyba: InvalidArgument (maly vystup), Format (neplatny znak nebo jiny pocet znaku nez expected_symbols).
Status crockfordDecodeBitsInto(std::string_view text,
                               size_t expected_symbols,
                               CrockfordInput input,
                               std::span<uint8_t> out_msb_bits,
                               bool skip_whitespace = false);

// Znak kanonicke abecedy pro hodnotu 0-31; jina hodnota = '\0'. Vlakno: libovolne, RT-SAFE.
char crockfordSymbol(uint8_t value) noexcept;

// Hodnota 0-31 jednoho znaku; -1 = znak neni platny (v rezimu Human i '-', ktery si volajici
// preskoci sam). Vlakno: libovolne, RT-SAFE.
int crockfordValue(char symbol, CrockfordInput input = CrockfordInput::Canonical) noexcept;

}  // namespace ithaca::core
