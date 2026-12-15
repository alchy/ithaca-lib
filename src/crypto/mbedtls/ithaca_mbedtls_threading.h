// @component crypto
// @purpose   Zapnuti zamku vlaken mbedTLS (jen s doplnkem konfigurace od aplikace): jedno volani pred prvnim pouzitim mbedTLS.
// @depends   -
// @thread    any
#ifndef ITHACA_MBEDTLS_THREADING_H
#define ITHACA_MBEDTLS_THREADING_H

#ifdef __cplusplus
extern "C" {
#endif

// Preda mbedTLS funkce zamku (Windows, MBEDTLS_THREADING_ALT). Musi probehnout pred prvnim
// volanim mbedTLS, ktere zamyka (psa_crypto_init, generator nahodnych cisel); vola ji komponenta
// crypto (PsaSession) i cizi knihovna aplikace nad stejnou kopii mbedTLS. Smi se volat opakovane a z vice vlaken - provede se
// jednou za proces a zamky uz se nikdy nerusi. Jinde nez na Windows nedela nic (pthread).
// Chybu nehlasi.
void ithaca_mbedtls_threading_setup(void);

#ifdef __cplusplus
}
#endif

#endif  // ITHACA_MBEDTLS_THREADING_H
