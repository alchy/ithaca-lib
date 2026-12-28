# Testy komponenty crypto_platform (cil ithaca::crypto_platform): kazdy test_*.cpp -> ctest test_crypto_platform_<x>.
# Testy se skutecnym ulozistem OS (macOS: Keychain uzivatele) bezi jen na vyzadani: ITHACA_TEST_OS_KEYSTORE=1
# (stitek os_keystore; bez promenne Skipped, vychozi beh je vynechava). Pak pisi pod jedinecnym jmenem sluzby
# a po sobe polozky smazou. Na systemech bez uloziste overuji jen Unsupported.
if(ITHACA_LIB_WITH_AP)
    ithaca_add_tests(crypto_platform "${CMAKE_CURRENT_SOURCE_DIR}" ithaca::crypto_platform ithaca::io)
    # Vyhodnoceni paru klicu bez cipu: vnitrni hlavicka os_store.h.
    target_include_directories(test_crypto_platform_pair_presence PRIVATE "${ITHACA_LIB_SOURCE_DIR}/src/crypto/platform")
    # Prekladany priklad ze stranky docs/api/crypto_platform.md.
    ithaca_add_test(test_crypto_platform_example "${CMAKE_CURRENT_SOURCE_DIR}/example_crypto_platform.cpp"
                    ithaca::crypto_platform ithaca::io)
    set_tests_properties(test_crypto_platform_secret_store test_crypto_platform_device_keys test_crypto_platform_example
                         PROPERTIES LABELS os_keystore SKIP_REGULAR_EXPRESSION "ITHACA_OS_KEYSTORE_SKIPPED")
endif()

# Doplnek add/linux-keys: linuxova logika (secret_file, linux_store) s fake Secret Service, bez
# systemoveho trezoru. Na Linuxu proti ithaca::crypto_platform, na macOS proti linux_sim (stejne zdroje).
if(ITHACA_LIB_WITH_AP AND NOT WIN32)
    if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
        set(_linux_store_target ithaca::crypto_platform)
    else()
        set(_linux_store_target ithaca_crypto_platform_linux_sim)
    endif()
    if(TARGET ${_linux_store_target})
        ithaca_add_tests(crypto_platform_linux "${CMAKE_CURRENT_SOURCE_DIR}/linux" ${_linux_store_target} ithaca::crypto ithaca::io)
        foreach(_test test_crypto_platform_linux_secret_file test_crypto_platform_linux_store)
            target_include_directories(${_test} PRIVATE "${ITHACA_LIB_SOURCE_DIR}/src/crypto/platform")
        endforeach()
    endif()
endif()
