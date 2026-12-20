# Cil ithaca::crypto_platform (STATIC, jen s ITHACA_LIB_WITH_AP): PlatformSecretStore a PlatformDeviceKeys
# nad ulozistem OS (doplnek S19 body 17-18, docs/api/crypto_platform.md). Port + adapter: spolecna
# pravidla v secret_store.cpp a device_keys.cpp, volani systemu v jedinem adapteru na platformu.
if(ITHACA_LIB_WITH_AP)
    add_library(ithaca_crypto_platform STATIC
        device_keys.cpp
        os_store_common.cpp
        secret_store.cpp)
    if(WIN32)
        target_sources(ithaca_crypto_platform PRIVATE os_store_windows.cpp)
    elseif(APPLE)
        target_sources(ithaca_crypto_platform PRIVATE os_store_macos.cpp)
    else()
        target_sources(ithaca_crypto_platform PRIVATE os_store_none.cpp)   # Linux: zatim bez trvaleho uloziste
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
endif()
