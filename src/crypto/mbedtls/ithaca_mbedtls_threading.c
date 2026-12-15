// @component crypto
// @purpose   Zamky vlaken pro mbedTLS na Windows (SRWLOCK) a jejich jednorazove zapnuti; jen s doplnkem konfigurace od aplikace.
// @depends   -
// @thread    any
//
// Preklada se do cile ithaca_3p_mbedtls, kdyz aplikace preda doplnek konfigurace
// (ITHACA_LIB_MBEDTLS_USER_CONFIG); bez MBEDTLS_THREADING_C nedela nic. Zamky mbedTLS
// nejsou rekurzivni, SRWLOCK take ne. Zamek nepotrebuje uvolneni (nedrzi zadny prostredek systemu).
#include "ithaca_mbedtls_threading.h"

#include <mbedtls/build_info.h>

#if defined(MBEDTLS_THREADING_C) && defined(MBEDTLS_THREADING_ALT) && defined(_WIN32)

#include <mbedtls/threading.h>

#ifndef WIN32_LEAN_AND_MEAN
#  define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

// Typ zamku z threading_alt.h musi presne pokryt SRWLOCK.
typedef char ithaca_mutex_size_check[(sizeof(mbedtls_threading_mutex_t) == sizeof(SRWLOCK)) ? 1 : -1];

static void ithaca_mutex_init(mbedtls_threading_mutex_t *mutex)
{
    if (mutex != NULL) {
        InitializeSRWLock((PSRWLOCK)mutex);
    }
}

static void ithaca_mutex_free(mbedtls_threading_mutex_t *mutex)
{
    (void)mutex;
}

static int ithaca_mutex_lock(mbedtls_threading_mutex_t *mutex)
{
    if (mutex == NULL) {
        return MBEDTLS_ERR_THREADING_BAD_INPUT_DATA;
    }
    AcquireSRWLockExclusive((PSRWLOCK)mutex);
    return 0;
}

static int ithaca_mutex_unlock(mbedtls_threading_mutex_t *mutex)
{
    if (mutex == NULL) {
        return MBEDTLS_ERR_THREADING_BAD_INPUT_DATA;
    }
    ReleaseSRWLockExclusive((PSRWLOCK)mutex);
    return 0;
}

static BOOL CALLBACK ithaca_threading_once(PINIT_ONCE once, PVOID parameter, PVOID *context)
{
    (void)once;
    (void)parameter;
    (void)context;
    mbedtls_threading_set_alt(ithaca_mutex_init, ithaca_mutex_free, ithaca_mutex_lock, ithaca_mutex_unlock);
    return TRUE;
}

void ithaca_mbedtls_threading_setup(void)
{
    static INIT_ONCE once = INIT_ONCE_STATIC_INIT;
    (void)InitOnceExecuteOnce(&once, ithaca_threading_once, NULL, NULL);
}

#else

void ithaca_mbedtls_threading_setup(void)
{
}

#endif
