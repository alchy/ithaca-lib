# Cil ithaca::crypto (STATIC, jen s ITHACA_LIB_WITH_APSSH): tenka obalka nad mbedTLS (PSA Crypto)
# a port identity zarizeni DeviceKeys se softwarovou implementaci. Bez I/O a bez vlaken.
# Viz docs/apssh/design.md (A2, radek crypto) a docs/api/crypto.md.
if(ITHACA_LIB_WITH_APSSH)
    add_library(ithaca_crypto STATIC
        aead.cpp
        hash.cpp
        p256.cpp
        psa_support.cpp
        random.cpp
        secret_bytes.cpp
        software_device_keys.cpp
        x25519.cpp)
    add_library(ithaca::crypto ALIAS ithaca_crypto)

    ithaca_target_defaults(ithaca_crypto)
    target_compile_features(ithaca_crypto PUBLIC cxx_std_20)

    # mbedTLS je vnitrni detail: zadna verejna hlavicka z include/ithaca/crypto ho nevklada.
    target_link_libraries(ithaca_crypto
        PUBLIC  ithaca::core
        PRIVATE ithaca::3p_mbedtls)
endif()
