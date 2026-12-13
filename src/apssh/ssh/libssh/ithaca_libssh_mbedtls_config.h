// @component apssh_ssh
// @purpose   Konfigurace mbedTLS 3.6 pro soukromou kopii uvnitr sdilene knihovny apssh-libssh: jen moduly, ktere potrebuje libssh.
// @depends   -
//
// libssh je LGPL a stavi se jako samostatna sdilena knihovna; kryptografii si nese s sebou
// (vlastni preklad stejnych zdroju 3rd-party/mbedtls s touto konfiguraci, symboly zustavaji uvnitr
// knihovny). Konfigurace komponenty crypto (src/crypto/mbedtls) se tim nemeni.
// Oproti ni navic: zamky vlaken (libssh ma spolecny generator nahodnych cisel pro vsechna
// spojeni), SHA-1 a MD5 (jen kvuli formatum SSH), rezimy CTR a CBC, krivka P-521, zapis klicu.
// Bez TLS, X.509 a PSA.
#ifndef ITHACA_LIBSSH_MBEDTLS_CONFIG_H
#define ITHACA_LIBSSH_MBEDTLS_CONFIG_H
#define MBEDTLS_PLATFORM_C
#define MBEDTLS_HAVE_ASM
#define MBEDTLS_AESNI_C
#define MBEDTLS_AESCE_C
#define MBEDTLS_ERROR_C
#define MBEDTLS_VERSION_C
#define MBEDTLS_THREADING_C
#if defined(_WIN32)
#  define MBEDTLS_THREADING_ALT
#else
#  define MBEDTLS_THREADING_PTHREAD
#endif
#define MBEDTLS_MD_C
#define MBEDTLS_MD5_C
#define MBEDTLS_SHA1_C
#define MBEDTLS_SHA224_C
#define MBEDTLS_SHA256_C
#define MBEDTLS_SHA384_C
#define MBEDTLS_SHA512_C
#define MBEDTLS_CIPHER_C
#define MBEDTLS_CIPHER_MODE_CBC
#define MBEDTLS_CIPHER_MODE_CTR
#define MBEDTLS_AES_C
#define MBEDTLS_GCM_C
#define MBEDTLS_CHACHA20_C
#define MBEDTLS_POLY1305_C
#define MBEDTLS_BIGNUM_C
#define MBEDTLS_GENPRIME
#define MBEDTLS_ECP_C
#define MBEDTLS_ECP_DP_SECP256R1_ENABLED
#define MBEDTLS_ECP_DP_SECP384R1_ENABLED
#define MBEDTLS_ECP_DP_SECP521R1_ENABLED
#define MBEDTLS_ECP_DP_CURVE25519_ENABLED
#define MBEDTLS_ECP_NIST_OPTIM
#define MBEDTLS_ECDH_C
#define MBEDTLS_ECDSA_C
#define MBEDTLS_ASN1_PARSE_C
#define MBEDTLS_ASN1_WRITE_C
#define MBEDTLS_OID_C
#define MBEDTLS_RSA_C
#define MBEDTLS_PKCS1_V15
#define MBEDTLS_PKCS1_V21
#define MBEDTLS_PK_C
#define MBEDTLS_PK_PARSE_C
#define MBEDTLS_PK_WRITE_C
#define MBEDTLS_PEM_PARSE_C
#define MBEDTLS_PEM_WRITE_C
#define MBEDTLS_BASE64_C
#define MBEDTLS_ENTROPY_C
#define MBEDTLS_CTR_DRBG_C
#endif
