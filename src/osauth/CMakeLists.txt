# Cil ithaca::osauth (STATIC, jen s ITHACA_LIB_WITH_APSSH): overeni hesla uctu operacniho systemu,
# pod kterym bezi proces. Windows: LogonUserW (advapi32). Linux a macOS: PAM, kdyz jsou pri
# konfiguraci hlavicky (security/pam_appl.h) a knihovna pam; jinak adapter, ktery overit neumi.
# Viz docs/api/osauth.md.
if(ITHACA_LIB_WITH_APSSH)
    add_library(ithaca_osauth STATIC
        password_verifier.cpp)
    add_library(ithaca::osauth ALIAS ithaca_osauth)
    ithaca_target_defaults(ithaca_osauth)
    target_compile_features(ithaca_osauth PUBLIC cxx_std_20)
    target_link_libraries(ithaca_osauth PUBLIC ithaca::core ithaca::crypto)
    if(WIN32)
        target_sources(ithaca_osauth PRIVATE verifier_windows.cpp)
        target_link_libraries(ithaca_osauth PRIVATE advapi32 secur32)
    else()
        find_path(ITHACA_LIB_PAM_INCLUDE_DIR security/pam_appl.h)
        find_library(ITHACA_LIB_PAM_LIBRARY pam)
        if(ITHACA_LIB_PAM_INCLUDE_DIR AND ITHACA_LIB_PAM_LIBRARY)
            target_sources(ithaca_osauth PRIVATE verifier_pam.cpp)
            target_include_directories(ithaca_osauth SYSTEM PRIVATE "${ITHACA_LIB_PAM_INCLUDE_DIR}")
            target_link_libraries(ithaca_osauth PRIVATE "${ITHACA_LIB_PAM_LIBRARY}")
            message(STATUS "ithaca-lib: osauth overuje heslo uctu pres PAM (${ITHACA_LIB_PAM_LIBRARY})")
        else()
            target_sources(ithaca_osauth PRIVATE verifier_none.cpp)
            message(STATUS "ithaca-lib: osauth BEZ PAM (chybi security/pam_appl.h nebo knihovna pam) - "
                           "heslo uctu nepujde overit; doinstaluj hlavicky PAM (napr. libpam0g-dev, pam-devel)")
        endif()
    endif()
endif()
