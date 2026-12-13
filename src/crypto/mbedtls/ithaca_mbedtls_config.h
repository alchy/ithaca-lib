// @component crypto
// @purpose   Konfigurace mbedTLS 3.6 pro ithaca-lib: jen moduly, ktere potrebuje komponenta crypto.
// @depends   -
//
// Soubor vklada mbedTLS misto sveho mbedtls_config.h (definice MBEDTLS_CONFIG_FILE, viz
// cmake/ThirdParty.cmake). Zdroje v 3rd-party/mbedtls se neupravuji - vse se ridi odtud.
//
// Zapnuto: PSA Crypto (bez uloziste klicu), SHA-256, HMAC, HKDF, ChaCha20-Poly1305, AES-256-GCM,
// krivky secp256r1 a Curve25519, ECDSA vcetne deterministickeho (RFC 6979), ECDH, generator
// CTR-DRBG se zdrojem entropie operacniho systemu.
// Vypnuto: TLS, X.509, RSA, PK, uloziste klicu PSA, vlakna mbedTLS (zamyka si komponenta crypto).
// TLS prijde s transportem: staci tady doplnit MBEDTLS_SSL_*, X509, PK a dalsi podle check_config.h.
//
// Soubor je cisty C (vkladaji ho zdroje mbedTLS), bez #pragma once kvuli starsim prekladacum C.
#ifndef ITHACA_MBEDTLS_CONFIG_H
#define ITHACA_MBEDTLS_CONFIG_H

// --- Platforma ---------------------------------------------------------------------------------
// Vrstva platformy mbedTLS (calloc/free, snprintf); nektere prekladace na Windows ji vyzaduji.
#define MBEDTLS_PLATFORM_C
// Assembler a instrukce procesoru pro AES (AES-NI na x86-64, ARMv8 Crypto Extensions na arm64);
// dostupnost se zjistuje za behu, bez nich se pouzije softwarova varianta.
#define MBEDTLS_HAVE_ASM
#define MBEDTLS_AESNI_C
#define MBEDTLS_AESCE_C

// --- Hash, MAC, odvozeni klice -----------------------------------------------------------------
#define MBEDTLS_SHA256_C
#define MBEDTLS_MD_C
#define MBEDTLS_HKDF_C

// --- Sifry a AEAD ------------------------------------------------------------------------------
#define MBEDTLS_CIPHER_C
#define MBEDTLS_AES_C
#define MBEDTLS_GCM_C
#define MBEDTLS_CHACHA20_C
#define MBEDTLS_POLY1305_C
#define MBEDTLS_CHACHAPOLY_C

// --- Elipticke krivky --------------------------------------------------------------------------
#define MBEDTLS_BIGNUM_C
#define MBEDTLS_ECP_C
#define MBEDTLS_ECP_DP_SECP256R1_ENABLED
#define MBEDTLS_ECP_DP_CURVE25519_ENABLED
#define MBEDTLS_ECP_NIST_OPTIM
#define MBEDTLS_ECDH_C
#define MBEDTLS_ECDSA_C
#define MBEDTLS_ECDSA_DETERMINISTIC   // RFC 6979; potrebuje HMAC_DRBG
#define MBEDTLS_HMAC_DRBG_C
#define MBEDTLS_ASN1_PARSE_C          // vyzaduje ECDSA_C
#define MBEDTLS_ASN1_WRITE_C          // vyzaduje ECDSA_C

// --- Nahoda ------------------------------------------------------------------------------------
// Entropie z operacniho systemu (BCryptGenRandom, getrandom, /dev/urandom), nad ni CTR-DRBG.
#define MBEDTLS_ENTROPY_C
#define MBEDTLS_CTR_DRBG_C

// --- PSA Crypto --------------------------------------------------------------------------------
// Bez MBEDTLS_PSA_CRYPTO_CONFIG: sada algoritmu PSA se odvodi z modulu zapnutych vyse.
// Bez MBEDTLS_PSA_CRYPTO_STORAGE_C: klice jsou jen v pameti procesu.
#define MBEDTLS_PSA_CRYPTO_C

#endif  // ITHACA_MBEDTLS_CONFIG_H
