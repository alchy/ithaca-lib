# CMake toolchain pro krizovy preklad macOS / Linux -> Windows x86_64 pres MinGW-w64.
# Pouziti:
#   cmake -S . -B build-win64 -G Ninja \
#         -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/mingw-w64-x86_64.cmake \
#         -DITHACA_LIB_WITH_GUI=ON
# Na macOS nainstaluj nastroje: brew install mingw-w64.

set(CMAKE_SYSTEM_NAME Windows)
set(CMAKE_SYSTEM_PROCESSOR x86_64)

set(_ithaca_mingw_prefix "x86_64-w64-mingw32")
set(_ithaca_mingw_hints /opt/homebrew/bin /usr/local/bin /usr/bin)

find_program(CMAKE_C_COMPILER
    NAMES "${_ithaca_mingw_prefix}-gcc"
    HINTS ${_ithaca_mingw_hints}
    REQUIRED)
find_program(CMAKE_CXX_COMPILER
    NAMES "${_ithaca_mingw_prefix}-g++"
    HINTS ${_ithaca_mingw_hints}
    REQUIRED)
find_program(CMAKE_RC_COMPILER
    NAMES "${_ithaca_mingw_prefix}-windres"
    HINTS ${_ithaca_mingw_hints}
    REQUIRED)
find_program(CMAKE_AR
    NAMES "${_ithaca_mingw_prefix}-ar"
    HINTS ${_ithaca_mingw_hints}
    REQUIRED)
find_program(CMAKE_RANLIB
    NAMES "${_ithaca_mingw_prefix}-ranlib"
    HINTS ${_ithaca_mingw_hints})

# Sysroot ciloveho prostredi MinGW-w64 (aby find_library/find_path nehledaly hostitelske knihovny).
execute_process(
    COMMAND "${CMAKE_C_COMPILER}" -print-sysroot
    OUTPUT_VARIABLE _ithaca_mingw_sysroot
    OUTPUT_STRIP_TRAILING_WHITESPACE
    ERROR_QUIET)
if(_ithaca_mingw_sysroot AND EXISTS "${_ithaca_mingw_sysroot}")
    list(APPEND CMAKE_FIND_ROOT_PATH "${_ithaca_mingw_sysroot}")
    if(EXISTS "${_ithaca_mingw_sysroot}/${_ithaca_mingw_prefix}")
        list(APPEND CMAKE_FIND_ROOT_PATH "${_ithaca_mingw_sysroot}/${_ithaca_mingw_prefix}")
    endif()
elseif(EXISTS "/usr/${_ithaca_mingw_prefix}")
    list(APPEND CMAKE_FIND_ROOT_PATH "/usr/${_ithaca_mingw_prefix}")
endif()

set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)
