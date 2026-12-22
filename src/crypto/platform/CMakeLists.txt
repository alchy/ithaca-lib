# Cil ithaca::crypto_platform (STATIC, jen s ITHACA_LIB_WITH_AP): PlatformSecretStore a PlatformDeviceKeys
# nad ulozistem OS (doplnek S19 body 17-18, docs/api/crypto_platform.md). Port + adapter: spolecna
# pravidla v secret_store.cpp a device_keys.cpp, volani systemu v jedinem adapteru na platformu.
# Linux (doplnek add/linux-keys): adapter os_store_linux.cpp nad linux_store.cpp (Secret Service, jinak
# soubor v profilu); libsecret-1 je volitelna (ITHACA_LIB_WITH_LIBSECRET, detekce pres pkg-config).
if(ITHACA_LIB_WITH_AP)
    # Linuxova logika bez volani systemu (POSIX): v knihovne na Linuxu, na macOS jen pro testy (linux_sim).
    set(_ithaca_linux_store_sources
        "${CMAKE_CURRENT_SOURCE_DIR}/os_store_linux.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/linux_store.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/secret_file_posix.cpp")

    add_library(ithaca_crypto_platform STATIC
        device_keys.cpp
        os_store_common.cpp
        secret_store.cpp)
    if(WIN32)
        target_sources(ithaca_crypto_platform PRIVATE os_store_windows.cpp os_store_native_at.cpp)
    elseif(APPLE)
        target_sources(ithaca_crypto_platform PRIVATE os_store_macos.cpp os_store_native_at.cpp)
    elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
        target_sources(ithaca_crypto_platform PRIVATE ${_ithaca_linux_store_sources})
        set(ITHACA_LIBSECRET_FOUND FALSE)
        if(ITHACA_LIB_WITH_LIBSECRET)
            find_package(PkgConfig QUIET)
            if(PKG_CONFIG_FOUND)
                pkg_check_modules(ITHACA_LIBSECRET QUIET IMPORTED_TARGET GLOBAL libsecret-1)
            endif()
        endif()
        if(ITHACA_LIBSECRET_FOUND)
            target_sources(ithaca_crypto_platform PRIVATE secret_service_libsecret.cpp)
            target_link_libraries(ithaca_crypto_platform PRIVATE PkgConfig::ITHACA_LIBSECRET)
            message(STATUS "ithaca crypto_platform: Linux Secret Service pres libsecret-1 ${ITHACA_LIBSECRET_VERSION}")
        else()
            target_sources(ithaca_crypto_platform PRIVATE secret_service_none.cpp)
            message(STATUS "ithaca crypto_platform: libsecret-1 neni nebo je vypnuta - jen souborova zaloha linux_file")
        endif()
    else()
        target_sources(ithaca_crypto_platform PRIVATE os_store_none.cpp os_store_native_at.cpp)   # jine systemy: bez uloziste
    endif()
    add_library(ithaca::crypto_platform ALIAS ithaca_crypto_platform)

    ithaca_target_defaults(ithaca_crypto_platform)
    target_compile_features(ithaca_crypto_platform PUBLIC cxx_std_20)
    target_link_libraries(ithaca_crypto_platform
        PUBLIC  ithaca::crypto
        PRIVATE ithaca::io)
    if(WIN32)
        target_link_libraries(ithaca_crypto_platform PRIVATE ncrypt crypt32 advapi32)
    elseif(APPLE)
        target_link_libraries(ithaca_crypto_platform PRIVATE "-framework Security" "-framework CoreFoundation")
    endif()

    # Testy linuxove logiky mimo Linux (macOS): stejne zdroje PlatformDeviceKeys a PlatformSecretStore
    # s linuxovym adapterem a trezorem "neni" (testy podstrci fake). Jen pro testy, nikdy do aplikace.
    if(ITHACA_LIB_BUILD_TESTS AND NOT WIN32 AND NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
        add_library(ithaca_crypto_platform_linux_sim STATIC
            device_keys.cpp
            os_store_common.cpp
            secret_store.cpp
            secret_service_none.cpp
            ${_ithaca_linux_store_sources})
        ithaca_target_defaults(ithaca_crypto_platform_linux_sim)
        target_compile_features(ithaca_crypto_platform_linux_sim PUBLIC cxx_std_20)
        target_link_libraries(ithaca_crypto_platform_linux_sim PUBLIC ithaca::crypto ithaca::io)
        target_include_directories(ithaca_crypto_platform_linux_sim PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
    endif()
endif()
