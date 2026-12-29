// @component crypto
// @purpose   Konfigurace mbedTLS 3.6 pro ithaca-lib: jen moduly, ktere potrebuje komponenta crypto (PSA Crypto a klient TLS).
// @depends   -
//
// Soubor vklada mbedTLS misto sveho mbedtls_config.h (definice MBEDTLS_CONFIG_FILE, viz
// cmake/ThirdParty.cmake). Zdroje v 3rd-party/mbedtls se neupravuji - vse se ridi odtud.
//
// Zapnuto: PSA Crypto (bez trvaleho uloziste klicu, klice v pameti bez pevneho stropu), SHA-256, SHA-1 (jen pro HMAC-SHA1, TOTP), HMAC, HKDF, ChaCha20-Poly1305, AES-256-GCM,
// krivky secp256r1 a Curve25519, ECDSA vcetne deterministickeho (RFC 6979), ECDH, generator
// CTR-DRBG se zdrojem entropie operacniho systemu.
// Klient TLS (crypto::TlsClient, transport ap): TLS 1.3 a 1.2 jen jako klient, jen vymena klice
// ECDHE (X25519, P-256, P-384) s AEAD, cteni certifikatu X.509 (RSA i ECDSA, SHA-256/384/512),
// SNI. Kvuli TLS 1.3 je zapnute MBEDTLS_USE_PSA_CRYPTO.
// Uloziste klicu PSA v pameti roste podle potreby (MBEDTLS_PSA_KEY_STORE_DYNAMIC, vychozi stav mbedTLS 3.6).
// Vypnuto: server TLS, DTLS, obnova relace (tickets), renegociace, CBC, PSK, zapis certifikatu,
// sokety mbedTLS (sit dela komponenta net), trvale uloziste klicu PSA, vlakna mbedTLS (zamyka si
// komponenta crypto).
//
// Aplikace muze k tomuto souboru pridat vlastni doplnek (ITHACA_LIB_MBEDTLS_USER_CONFIG, napr. moduly
// pro dalsi cizi knihovnu nad stejnou kopii mbedTLS, hlavne zamky vlaken); tento soubor se nemeni.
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
// SHA-1 jen kvuli crypto::hmacSha1 (TOTP RFC 6238). TLS ho nepouzije: vychozi profil X.509
// (mbedtls_x509_crt_profile_default) i vychozi podpisove algoritmy TLS SHA-1 nepovoluji a sady
// s HMAC-SHA1 jsou jen CBC, ktere je vypnute.
#define MBEDTLS_SHA1_C
#define MBEDTLS_MD_C
#define MBEDTLS_HKDF_C
#define MBEDTLS_PKCS5_C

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

// --- TLS klient (crypto::TlsClient) --------------------------------------------------------------
// Cas: platnost certifikatu se kontroluje proti hodinam systemu.
#define MBEDTLS_HAVE_TIME
#define MBEDTLS_HAVE_TIME_DATE
// Hash a klice, ktere nesou certifikaty a sady TLS (retez overuje system; na Linuxu mbedTLS).
#define MBEDTLS_SHA384_C
#define MBEDTLS_SHA512_C
#define MBEDTLS_ECP_DP_SECP384R1_ENABLED
#define MBEDTLS_RSA_C
#define MBEDTLS_PKCS1_V15
#define MBEDTLS_PKCS1_V21              // RSA-PSS (podpisy TLS 1.3)
#define MBEDTLS_OID_C
#define MBEDTLS_PK_C
#define MBEDTLS_PK_PARSE_C
// X.509: jen cteni a overeni.
#define MBEDTLS_X509_USE_C
#define MBEDTLS_X509_CRT_PARSE_C
#define MBEDTLS_X509_RSASSA_PSS_SUPPORT
#define MBEDTLS_X509_TRUSTED_CERTIFICATE_CALLBACK   // Windows a macOS: retez posuzuje system, mbedTLS zadne koreny nema
#define MBEDTLS_PEM_PARSE_C            // svazky CA systemu (Linux) a testovaci koren jsou PEM
#define MBEDTLS_BASE64_C
#define MBEDTLS_FS_IO                  // cteni svazku CA ze souboru (Linux)
// Protokol.
#define MBEDTLS_USE_PSA_CRYPTO         // vyzaduje TLS 1.3
#define MBEDTLS_SSL_TLS_C
#define MBEDTLS_SSL_CLI_C
#define MBEDTLS_SSL_PROTO_TLS1_2
#define MBEDTLS_SSL_PROTO_TLS1_3
#define MBEDTLS_SSL_TLS1_3_COMPATIBILITY_MODE                  // kvuli zarizenim po ceste (RFC 8446, D.4)
#define MBEDTLS_SSL_TLS1_3_KEY_EXCHANGE_MODE_EPHEMERAL_ENABLED
#define MBEDTLS_KEY_EXCHANGE_ECDHE_RSA_ENABLED
#define MBEDTLS_KEY_EXCHANGE_ECDHE_ECDSA_ENABLED
#define MBEDTLS_SSL_SERVER_NAME_INDICATION
#define MBEDTLS_SSL_KEEP_PEER_CERTIFICATE                      // retez z handshaku dostane uloziste systemu
#define MBEDTLS_SSL_EXTENDED_MASTER_SECRET
#define MBEDTLS_SSL_ALL_ALERT_MESSAGES

// --- PSA Crypto --------------------------------------------------------------------------------
// Bez MBEDTLS_PSA_CRYPTO_CONFIG: sada algoritmu PSA se odvodi z modulu zapnutych vyse.
// Bez MBEDTLS_PSA_CRYPTO_STORAGE_C: klice jsou jen v pameti procesu.
#define MBEDTLS_PSA_CRYPTO_C
// Pocet klicu v pameti neni pevny: bez teto volby ma cely proces tabulku MBEDTLS_PSA_KEY_SLOT_COUNT = 32
// klicu. Kazde otevrene spojeni TLS 1.3 (crypto::TlsClient) v ni drzi dva klice zaznamove vrstvy (sifrovani
// prenasenych dat) a pri navazovani spojeni (handshake) docasne dalsi. Zhruba 15 soubeznych spojeni
// TLS tabulku vycerpa a navazani dalsiho skonci MBEDTLS_ERR_SSL_ALLOC_FAILED (-0x7F00). Klice spojeni se
// uvolni, kdyz spojeni TLS zanikne. Vychozi mbedtls_config.h verze 3.6 volbu zapina; tento soubor ho
// nahrazuje, proto ji uvadi vyslovne.
#define MBEDTLS_PSA_KEY_STORE_DYNAMIC

#endif  // ITHACA_MBEDTLS_CONFIG_H
