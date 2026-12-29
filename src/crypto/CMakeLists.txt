# Cil ithaca::crypto (STATIC, jen s ITHACA_LIB_WITH_AP): tenka obalka nad mbedTLS (PSA Crypto) a
# referencnim Argon2 (Argon2id, BLAKE2b),
# port identity zarizeni DeviceKeys se softwarovou implementaci a klient TLS (motor bez soketu,
# overeni certifikatu ulozistem duvery systemu). Bez soketu a bez vlaken.
# Viz docs/ap/design.md (A2, radek crypto) a docs/api/crypto.md.
if(ITHACA_LIB_WITH_AP)
    add_library(ithaca_crypto STATIC
        aead.cpp
        aead_pages.cpp
        argon2.cpp
        blake2b.cpp
        callback_device_keys.cpp
        hash.cpp
        p256.cpp
        pbkdf2.cpp
        psa_support.cpp
        random.cpp
        secret_bytes.cpp
        software_device_keys.cpp
        tls_client.cpp
        x25519.cpp)
    # Uloziste duvery systemu: jedna jednotka na system (src/crypto/tls_internal.h).
    if(WIN32)
        target_sources(ithaca_crypto PRIVATE system_trust_windows.cpp)
    elseif(APPLE)
        target_sources(ithaca_crypto PRIVATE system_trust_macos.cpp)
    else()
        target_sources(ithaca_crypto PRIVATE system_trust_files.cpp)
    endif()
    # Slozka CA ve tvaru Androidu (vyuziva system_trust_files.cpp na Androidu); preklada se na vsech
    # systemech s POSIX, aby ji test test_crypto_ca_directory overil i na macOS a Linuxu.
    if(NOT WIN32)
        target_sources(ithaca_crypto PRIVATE ca_directory.cpp)
    endif()
    add_library(ithaca::crypto ALIAS ithaca_crypto)

    ithaca_target_defaults(ithaca_crypto)
    target_compile_features(ithaca_crypto PUBLIC cxx_std_20)

    # mbedTLS je vnitrni detail: zadna verejna hlavicka z include/ithaca/crypto ho nevklada.
    target_link_libraries(ithaca_crypto
        PUBLIC  ithaca::core
        PRIVATE ithaca::3p_mbedtls ithaca::3p_argon2)
    if(WIN32)
        target_link_libraries(ithaca_crypto PRIVATE crypt32)
    elseif(APPLE)
        target_link_libraries(ithaca_crypto PRIVATE "-framework Security" "-framework CoreFoundation")
    endif()
endif()

# Uloziste klicu a tajemstvi OS (komponenta crypto_platform, doplnek S19 body 17-18): vlastni cil nad
# ithaca::crypto a ithaca::io, aby crypto zustalo bez souboru (docs/layers.json).
add_subdirectory(platform)
