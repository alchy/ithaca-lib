// @component apssh_ssh
// @purpose   Napojeni zamku mbedTLS na zamky vlaken libssh: nahrada souboru libssh src/threads/mbedtls.c.
// @depends   -
// @thread    any
//
// Puvodni soubor libssh 0.12.2 ve vetvi MBEDTLS_THREADING_ALT nevraci hodnotu, takze ssh_init()
// na Windows nahodne selze. Zdroje v 3rd-party/ se neupravuji, proto se misto nej preklada tento
// soubor (stejne dve funkce: crypto_thread_init, crypto_thread_finalize). Je soucasti sdilene
// knihovny apssh-libssh a jako jeji cast se siri pod LGPL-2.1.
#include "config.h"

#include <string.h>

#include "libssh/crypto.h"
#include "libssh/threads.h"
#include <libssh/callbacks.h>

#include <mbedtls/threading.h>

#if defined(MBEDTLS_THREADING_ALT)
static struct ssh_threads_callbacks_struct *ithaca_callbacks = NULL;

static void ithaca_mutex_init(mbedtls_threading_mutex_t *mutex)
{
    *mutex = NULL;
    if (ithaca_callbacks != NULL) {
        (void)ithaca_callbacks->mutex_init(mutex);
    }
}

static void ithaca_mutex_free(mbedtls_threading_mutex_t *mutex)
{
    if (ithaca_callbacks != NULL && mutex != NULL && *mutex != NULL) {
        (void)ithaca_callbacks->mutex_destroy(mutex);
        *mutex = NULL;
    }
}

static int ithaca_mutex_lock(mbedtls_threading_mutex_t *mutex)
{
    if (ithaca_callbacks == NULL || mutex == NULL || *mutex == NULL) {
        return MBEDTLS_ERR_THREADING_BAD_INPUT_DATA;
    }
    return ithaca_callbacks->mutex_lock(mutex) == 0 ? 0 : MBEDTLS_ERR_THREADING_MUTEX_ERROR;
}

static int ithaca_mutex_unlock(mbedtls_threading_mutex_t *mutex)
{
    if (ithaca_callbacks == NULL || mutex == NULL || *mutex == NULL) {
        return MBEDTLS_ERR_THREADING_BAD_INPUT_DATA;
    }
    return ithaca_callbacks->mutex_unlock(mutex) == 0 ? 0 : MBEDTLS_ERR_THREADING_MUTEX_ERROR;
}
#endif

int crypto_thread_init(struct ssh_threads_callbacks_struct *user_callbacks)
{
    if (user_callbacks == NULL) {
        return SSH_OK;
    }
    if (strcmp(user_callbacks->type, "threads_noop") == 0) {
        return SSH_OK;
    }
#if defined(MBEDTLS_THREADING_ALT)
    if (ithaca_callbacks != NULL) {
        mbedtls_threading_free_alt();
    }
    ithaca_callbacks = user_callbacks;
    mbedtls_threading_set_alt(ithaca_mutex_init, ithaca_mutex_free, ithaca_mutex_lock, ithaca_mutex_unlock);
    return SSH_OK;
#elif defined(MBEDTLS_THREADING_PTHREAD)
    return SSH_OK;
#else
#error "mbedTLS for libssh needs MBEDTLS_THREADING_PTHREAD or MBEDTLS_THREADING_ALT"
#endif
}

void crypto_thread_finalize(void)
{
#if defined(MBEDTLS_THREADING_ALT)
    if (ithaca_callbacks != NULL) {
        mbedtls_threading_free_alt();
        ithaca_callbacks = NULL;
    }
#endif
}
