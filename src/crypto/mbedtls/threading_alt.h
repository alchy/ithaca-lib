// @component crypto
// @purpose   Typ zamku mbedTLS pro MBEDTLS_THREADING_ALT (Windows, jen s doplnkem konfigurace od aplikace): misto pro jeden SRWLOCK.
// @depends   -
//
// Hlavicku vklada mbedtls/threading.h. Zamerne bez <windows.h>: SRWLOCK je jeden ukazatel
// a nulova hodnota je platny odemceny zamek (ithaca_mbedtls_threading.c to overuje pri prekladu).
#ifndef ITHACA_MBEDTLS_THREADING_ALT_H
#define ITHACA_MBEDTLS_THREADING_ALT_H
typedef struct ithaca_mbedtls_mutex {
    void *lock;
} mbedtls_threading_mutex_t;
#endif
