// @component apssh_ssh
// @purpose   Typ zamku mbedTLS pro MBEDTLS_THREADING_ALT (Windows): ukazatel, ktery plni zamky vlaken libssh.
// @depends   -
#ifndef ITHACA_LIBSSH_THREADING_ALT_H
#define ITHACA_LIBSSH_THREADING_ALT_H
typedef void *mbedtls_threading_mutex_t;
#endif
