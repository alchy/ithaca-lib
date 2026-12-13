// @component crypto
// @purpose   Kryptograficky bezpecna nahoda (CTR-DRBG nad entropii operacniho systemu).
// @depends   core
// @thread    any
#pragma once

#include <ithaca/core/result.h>
#include <ithaca/crypto/secret_bytes.h>

#include <cstddef>
#include <cstdint>
#include <span>

namespace ithaca::crypto {

// Vyplni `output` nahodnymi bajty. Vlakno: libovolne mimo RT (zamek, pri prvnim volani cte
// entropii systemu). Chyba: Internal (generator se nepodarilo inicializovat) - vystup pak NEPOUZIVEJ.
Status randomBytes(std::span<uint8_t> output);

// `size` nahodnych bajtu jako tajemstvi (klic, semeno). Vlakno a chyby jako randomBytes.
Result<SecretBytes> randomSecret(size_t size);

}  // namespace ithaca::crypto
