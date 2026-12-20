# Testy komponenty crypto_platform (cil ithaca::crypto_platform): kazdy test_*.cpp -> ctest test_crypto_platform_<x>.
# Pisi do docasnych slozek a do uloziste OS (macOS: Keychain uzivatele) pod jedinecnym jmenem sluzby;
# kazdy test po sobe sve polozky smaze. Na systemech bez uloziste overuji jen Unsupported.
if(ITHACA_LIB_WITH_AP)
    ithaca_add_tests(crypto_platform "${CMAKE_CURRENT_SOURCE_DIR}" ithaca::crypto_platform ithaca::io)
    # Vyhodnoceni paru klicu bez cipu: vnitrni hlavicka os_store.h.
    target_include_directories(test_crypto_platform_pair_presence PRIVATE "${ITHACA_LIB_SOURCE_DIR}/src/crypto/platform")
    # Prekladany priklad ze stranky docs/api/crypto_platform.md.
    ithaca_add_test(test_crypto_platform_example "${CMAKE_CURRENT_SOURCE_DIR}/example_crypto_platform.cpp"
                    ithaca::crypto_platform ithaca::io)
endif()
