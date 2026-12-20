// @component crypto
// @purpose   BLAKE2b (RFC 7693): hash s volitelnou delkou vystupu 1-64 B, bez klice i s klicem (MAC).
// @depends   core
// @thread    any
//
// Obalka nad referencni implementaci BLAKE2b, ktera je soucasti referencniho kodu Argon2
// (3rd-party/argon2; mbedTLS BLAKE2b nema). Neni pod zamkem komponenty (nesaha na PSA).
// Vlakno: libovolne mimo RT (alokuje vystup).
#pragma once

#include <ithaca/core/result.h>
#include <ithaca/crypto/secret_bytes.h>

#include <cstddef>
#include <cstdint>
#include <vector>

namespace ithaca::crypto {

// Meze RFC 7693: vystup 1-64 bajtu, klic 0-64 bajtu.
inline constexpr size_t kBlake2bMaxOutputSize = 64;
inline constexpr size_t kBlake2bMaxKeySize = 64;

// BLAKE2b bez klice; vystup ma `output_size` bajtu (vychozi 64 = BLAKE2b-512). Ruzne delky
// vystupu davaji ruzne hodnoty (delka je soucasti parametru), kratsi neni prefix delsiho.
// Chyba: InvalidArgument (output_size mimo 1-64), Internal.
Result<std::vector<uint8_t>> blake2b(ByteView data, size_t output_size = kBlake2bMaxOutputSize);

// BLAKE2b s klicem (RFC 7693, kap. 2.5) - MAC. Prazdny klic = totez jako blake2b() bez klice.
// Klic se nikam neuklada; volajici ho drzi treba v SecretBytes a preda view().
// Chyba: InvalidArgument (output_size mimo 1-64, klic delsi nez 64 B), Internal.
Result<std::vector<uint8_t>> blake2bKeyed(ByteView key, ByteView data, size_t output_size = kBlake2bMaxOutputSize);

}  // namespace ithaca::crypto
