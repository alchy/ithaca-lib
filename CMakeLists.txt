# ithaca-lib - korenovy CMake: volby, cile cizich knihoven, vrstvy knihovny, testy.
#
# Pouziti samostatne:   cmake -S . -B build -G Ninja && cmake --build build && ctest --test-dir build
#                       (pohodlneji: ./ithaca-lib-run.sh)
# Pouziti z aplikace:   add_subdirectory(<cesta k ithaca-lib> <binarni slozka> EXCLUDE_FROM_ALL)
#                       target_link_libraries(moje-aplikace PRIVATE ithaca::core)
#
# Zasady (docs/architecture.md, kap. 0.2 a 1):
#   - knihovna nenastavuje globalni volby prekladace; varovani a standard jazyka se nastavuji
#     po cilech funkci ithaca_target_defaults() (cmake/IthacaLib.cmake),
#   - cizi kod lezi v 3rd-party/ beze zmen a jeho cile definuje cmake/ThirdParty.cmake,
#   - preklad nic nestahuje,
#   - cesty se odvozuji od CMAKE_CURRENT_* (ne CMAKE_SOURCE_DIR), aby fungovalo add_subdirectory.
cmake_minimum_required(VERSION 3.22)

# Verze knihovny ma jediny zdroj pravdy: include/ithaca/core/version.h.
set(_ithaca_version_header "${CMAKE_CURRENT_LIST_DIR}/include/ithaca/core/version.h")
foreach(_part MAJOR MINOR PATCH)
    file(STRINGS "${_ithaca_version_header}" _line REGEX "^#define ITHACA_LIB_VERSION_${_part} [0-9]+$")
    if(NOT _line MATCHES "([0-9]+)$")
        message(FATAL_ERROR "ithaca-lib: v ${_ithaca_version_header} chybi '#define ITHACA_LIB_VERSION_${_part} <cislo>'.")
    endif()
    set(_ithaca_version_${_part} "${CMAKE_MATCH_1}")
endforeach()

project(ithaca_lib
    VERSION "${_ithaca_version_MAJOR}.${_ithaca_version_MINOR}.${_ithaca_version_PATCH}"
    DESCRIPTION "Sdilena vrstvena knihovna projektu Ithaca"
    LANGUAGES C CXX)

# Koren knihovny pro pomocne funkce volane i z ciziho projektu (promenna v cache je videt vsude).
set(ITHACA_LIB_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}" CACHE INTERNAL "Koren zdrojoveho stromu ithaca-lib")

include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/IthacaLibOptions.cmake")
include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/IthacaLib.cmake")
include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/ThirdParty.cmake")

# --- Vrstvy knihovny -------------------------------------------------------------------------
# Kazda vrstva ma vlastni src/<vrstva>/CMakeLists.txt. Vrstva se sem prida, az kdyz skutecne
# vznikne (prazdne vrstvy se nezakladaji jako falesne knihovny).
add_subdirectory(src/core)
add_subdirectory(src/io)
add_subdirectory(src/artifact)
add_subdirectory(src/hooks)
add_subdirectory(src/view)
add_subdirectory(src/testkit)
add_subdirectory(src/audio)
add_subdirectory(src/midi)
add_subdirectory(src/tasks)
add_subdirectory(src/process)
add_subdirectory(src/workflow)
add_subdirectory(src/render)
add_subdirectory(src/gui)
add_subdirectory(src/view3d)
add_subdirectory(src/net)
add_subdirectory(src/crypto)
add_subdirectory(src/osauth)
add_subdirectory(src/apssh)

# --- Nastroje prikazove radky a ukazky --------------------------------------------------------
add_subdirectory(examples/ithaca-artifact)
add_subdirectory(examples/hello-steps)
add_subdirectory(examples/hello-gui)
add_subdirectory(examples/hello-3d)
add_subdirectory(examples/apssh-probe)
add_subdirectory(examples/apssh)

# --- Testy -----------------------------------------------------------------------------------
# Spolecny main() pro doctest je k dispozici vzdy (stavi se jen na vyzadani), aby funkci
# ithaca_add_tests() mohly pouzivat i aplikace s vypnutymi testy knihovny.
add_subdirectory(tests/support)
if(ITHACA_LIB_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()

message(STATUS "ithaca-lib ${PROJECT_VERSION}: GUI=${ITHACA_LIB_WITH_GUI} AUDIO=${ITHACA_LIB_WITH_AUDIO} "
               "MIDI=${ITHACA_LIB_WITH_MIDI} VIEW3D=${ITHACA_LIB_WITH_VIEW3D} APSSH=${ITHACA_LIB_WITH_APSSH} "
               "APSSH_SSH=${ITHACA_LIB_WITH_APSSH_SSH} "
               "TESTS=${ITHACA_LIB_BUILD_TESTS}")
