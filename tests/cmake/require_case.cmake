# Skript pro testy funkce ithaca_lib_require (cmake -DITHACA_LIB_SOURCE_DIR=... -DCASE=... -P).
#   ok         pozadavek shodny s aktualni verzi knihovny -> projde
#   newer      pozadavek na novejsi vedlejsi verzi         -> chyba
#   major      pozadavek na jinou hlavni verzi             -> chyba
#   malformed  spatne zapsana verze                        -> chyba
cmake_minimum_required(VERSION 3.22)
include("${ITHACA_LIB_SOURCE_DIR}/cmake/IthacaLib.cmake")

ithaca_lib_read_version(_current)
string(REPLACE "." ";" _parts "${_current}")
list(GET _parts 0 _major)
list(GET _parts 1 _minor)

if(CASE STREQUAL "ok")
    ithaca_lib_require(VERSION "${_major}.${_minor}")
    if(NOT ITHACA_LIB_FOUND_VERSION STREQUAL _current)
        message(FATAL_ERROR "ithaca_lib_require nenastavil ITHACA_LIB_FOUND_VERSION (mam '${ITHACA_LIB_FOUND_VERSION}', cekam '${_current}')")
    endif()
elseif(CASE STREQUAL "newer")
    math(EXPR _next "${_minor} + 1")
    ithaca_lib_require(VERSION "${_major}.${_next}")
elseif(CASE STREQUAL "major")
    math(EXPR _next "${_major} + 1")
    ithaca_lib_require(VERSION "${_next}.0")
elseif(CASE STREQUAL "malformed")
    ithaca_lib_require(VERSION "latest")
else()
    message(FATAL_ERROR "neznamy pripad: ${CASE}")
endif()
