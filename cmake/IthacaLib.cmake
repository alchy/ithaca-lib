# Pomocne funkce CMake knihovny ithaca-lib. Smi je volat i aplikace, ktere knihovnu pripojily
# pres add_subdirectory().
#
#   ithaca_target_defaults(<cil>)                  standard jazyka a varovani pro VLASTNI kod
#   ithaca_add_test(<jmeno> <zdroj> [knihovny...]) jeden doctest program = jeden test v CTestu
#   ithaca_add_tests(<predpona> <slozka> [knihovny...])
#                                                  kazdy <slozka>/test_<x>.cpp -> test_<predpona>_<x>

# Nastavi cili C++20 / C11 bez rozsireni prekladace a zapne varovani.
# Vola se jen pro vlastni kod; cizi knihovny maji varovani vypnuta (cmake/ThirdParty.cmake).
function(ithaca_target_defaults target)
    target_compile_features(${target} PRIVATE cxx_std_20)
    # C11 se nastavuje vlastnostmi (ne pres c_std_11), aby funkce fungovala i v aplikaci,
    # ktera ma zapnuty jen jazyk C++ (project(... LANGUAGES CXX)).
    set_target_properties(${target} PROPERTIES
        CXX_EXTENSIONS OFF
        C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
    if(MSVC)
        # /utf-8: zdrojaky i retezce jsou v UTF-8; /permissive-: prisny standard.
        target_compile_options(${target} PRIVATE /W4 /utf-8 /permissive-)
        target_compile_definitions(${target} PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN _CRT_SECURE_NO_WARNINGS)
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra)
    endif()
endfunction()

# Prida jeden testovaci program. main() dodava spolecny cil ithaca::test_main (doctest),
# zdrojovy soubor obsahuje jen TEST_CASE.
function(ithaca_add_test name source)
    add_executable(${name} "${source}")
    ithaca_target_defaults(${name})
    target_link_libraries(${name} PRIVATE ithaca::test_main ${ARGN})
    add_test(NAME ${name} COMMAND ${name})
    set_tests_properties(${name} PROPERTIES TIMEOUT 60)
endfunction()

# Prida vsechny testy ze slozky: <slozka>/test_<x>.cpp -> program a test "test_<predpona>_<x>".
function(ithaca_add_tests prefix dir)
    file(GLOB _sources CONFIGURE_DEPENDS "${dir}/test_*.cpp")
    if(NOT _sources)
        message(WARNING "ithaca_add_tests(${prefix}): ve slozce ${dir} neni zadny soubor test_*.cpp")
    endif()
    foreach(_source IN LISTS _sources)
        get_filename_component(_stem "${_source}" NAME_WE)      # test_version
        string(REGEX REPLACE "^test_" "" _short "${_stem}")     # version
        ithaca_add_test("test_${prefix}_${_short}" "${_source}" ${ARGN})
    endforeach()
endfunction()
