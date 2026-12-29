# Maly cizi projekt pro test pomocnych funkci CMake knihovny ithaca-lib - tak, jak je pouzije
# aplikace: knihovna pripojena pres add_subdirectory, vsechny volitelne casti vypnute.
# Test ho jen KONFIGURUJE (tests/cmake/CMakeLists.txt); overuje, ze funkce funguji i z jineho
# projektu (cesty a rozsahy promennych), ze registr odmitne neexistujici polozku a ze cile jdou
# dal upravovat. Preklad neni potreba.
cmake_minimum_required(VERSION 3.22)
project(ithaca_lib_consumer LANGUAGES CXX)

if(NOT ITHACA_LIB_DIR)
    message(FATAL_ERROR "zadej -DITHACA_LIB_DIR=<koren ithaca-lib>")
endif()

set(ITHACA_LIB_WITH_GUI OFF)
set(ITHACA_LIB_WITH_AUDIO OFF)
set(ITHACA_LIB_WITH_MIDI OFF)
set(ITHACA_LIB_WITH_VIEW3D OFF)
add_subdirectory("${ITHACA_LIB_DIR}" "${CMAKE_BINARY_DIR}/ithaca-lib" EXCLUDE_FROM_ALL)

# Verze: aplikace vyzaduje aspon 0.1 a dostane skutecnou verzi pro vypis.
ithaca_lib_require(VERSION 0.1)
if(NOT ITHACA_LIB_FOUND_VERSION)
    message(FATAL_ERROR "ithaca_lib_require nenastavil ITHACA_LIB_FOUND_VERSION")
endif()
message(STATUS "consumer: ithaca-lib ${ITHACA_LIB_FOUND_VERSION}")

# Dva registry jako v ithaca-legacy: moduly (kazdy ve vlastni knihovne, tabulka jmeno -> funkce) a
# efekty (vsechny v jedne knihovne, jen poradi volani).
add_library(consumer_plugin_piano STATIC plugin_piano.cpp)
add_library(consumer_effects STATIC effects.cpp)
set(_plugins piano)
if(CONSUMER_BAD_ITEM)
    list(APPEND _plugins organ)          # neexistuje: konfigurace musi skoncit chybou
endif()
ithaca_generate_registry(
    NAME consumer_builtin_plugins
    ITEMS ${_plugins}
    AVAILABLE piano
    SIGNATURE "consumer::Registrar&"
    NAMESPACE consumer::plugins
    INSTALL_ALL consumer::installBuiltinPlugins
    ENTRIES consumer::builtinPlugins
    ENTRY_TYPE consumer::Plugin
    HEADER consumer.h
    LINK_PREFIX consumer_plugin_
    ALIAS consumer::builtin_plugins)
ithaca_generate_registry(
    NAME consumer_builtin_effects
    ITEMS chorus reverb
    SIGNATURE "consumer::Registrar&"
    NAMESPACE consumer::effects
    INSTALL_ALL consumer::installBuiltinEffects
    HEADER consumer.h
    LINK consumer_effects)
foreach(_target consumer_plugin_piano consumer_effects consumer_builtin_plugins consumer_builtin_effects)
    target_include_directories(${_target} PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
    target_compile_features(${_target} PUBLIC cxx_std_20)
endforeach()
# Aplikace si smi dat vlastni volby prekladu (knihovna zadne nevnucuje).
target_compile_definitions(consumer_builtin_plugins PRIVATE CONSUMER_OWN_FLAG=1)

# Program bez vychozich voleb knihovny (NO_DEFAULTS), vystup do slozky sestaveni.
ithaca_add_executable(consumer-app NO_DEFAULTS
    SOURCES main.cpp
    DEPS consumer::builtin_plugins consumer_builtin_effects ithaca::core
    OUTPUT_DIR "${PROJECT_BINARY_DIR}")
get_target_property(_out consumer-app RUNTIME_OUTPUT_DIRECTORY)
if(NOT _out STREQUAL "${PROJECT_BINARY_DIR}")
    message(FATAL_ERROR "ithaca_add_executable: OUTPUT_DIR se nepouzil (mam '${_out}')")
endif()
get_target_property(_options consumer-app COMPILE_OPTIONS)
if(_options)
    message(FATAL_ERROR "ithaca_add_executable(NO_DEFAULTS) nastavil volby prekladu: ${_options}")
endif()

# Per-target hardening a kontrola zakazanych vazeb.
ithaca_enable_release_hardening(consumer_effects)
ithaca_assert_no_forbidden_links(consumer-app ithaca::io consumer_nonexistent)
if(CONSUMER_FORBIDDEN_LINK)
    # Tranzitivni vazba pres consumer::builtin_plugins -> consumer_plugin_piano (testuje i aliasy a $<LINK_ONLY:...>).
    add_library(consumer_secret_enclave INTERFACE)
    target_link_libraries(consumer_secret_enclave INTERFACE $<LINK_ONLY:consumer::builtin_plugins>)
    ithaca_assert_no_forbidden_links(consumer_secret_enclave consumer_plugin_piano)
endif()
