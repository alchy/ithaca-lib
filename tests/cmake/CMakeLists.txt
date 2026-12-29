# Testy pomocnych funkci CMake (cmake/IthacaLib.cmake): ithaca_generate_registry,
# ithaca_add_executable a ithaca_lib_require.
#   test_cmake_helpers            maly priklad postaveny PRIMO temito funkcemi (registr se dvema
#                                 polozkami ve vlastnich knihovnach, tabulka, prazdny registr)
#   test_cmake_consumer           cizi projekt, ktery knihovnu pripoji pres add_subdirectory se vsemi
#                                 volbami vypnutymi - jen KONFIGURACE (nic se neprekleda podruhe)
#   test_cmake_consumer_bad_item  tentyz projekt s neexistujici polozkou registru: konfigurace musi selhat
#   test_cmake_require_*          ithaca_lib_require odmitne novejsi a nekompatibilni verzi

# --- polozky registru: kazda ve vlastni knihovne <predpona><polozka> ---
add_library(cmake_test_item_alpha STATIC item_alpha.cpp)
add_library(cmake_test_item_beta-two STATIC item_beta_two.cpp)
foreach(_item cmake_test_item_alpha cmake_test_item_beta-two)
    ithaca_target_defaults(${_item})
    target_include_directories(${_item} PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
endforeach()

# --- registr s tabulkou: poradi ITEMS = poradi volani; pomlcka ve jmene -> podtrzitko v C++ ---
ithaca_generate_registry(
    NAME cmake_test_registry
    ITEMS beta-two alpha
    AVAILABLE alpha beta-two gamma
    SIGNATURE "demo::Log&"
    NAMESPACE demo
    INSTALL_ALL demo::installAll
    ENTRIES demo::entries
    ENTRY_TYPE demo::Entry
    HEADER registry_demo.h
    LINK_PREFIX cmake_test_item_)
# Volajici smi cili registru doplnit vkladaci cesty a vlastni volby.
target_include_directories(cmake_test_registry PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")

# --- prazdny registr (aplikace bez modulu se musi prelozit) ---
ithaca_generate_registry(
    NAME cmake_test_registry_empty
    SIGNATURE "demo::Log&"
    NAMESPACE demo
    INSTALL_ALL demo::installNone
    HEADER registry_demo.h)
target_include_directories(cmake_test_registry_empty PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")

# --- kontrola verze: aktualni verze knihovny vyhovuje pozadavku 0.1 ---
ithaca_lib_require(VERSION 0.1)

ithaca_add_executable(test_cmake_helpers
    SOURCES test_cmake_helpers.cpp
    DEPS cmake_test_registry cmake_test_registry_empty ithaca::core)
ithaca_enable_release_hardening(test_cmake_helpers)
ithaca_assert_no_forbidden_links(test_cmake_helpers ithaca::io ithaca_io ithaca::ap_device nonexistent_forbidden_target)
target_compile_definitions(test_cmake_helpers PRIVATE ITHACA_TEST_FOUND_VERSION="${ITHACA_LIB_FOUND_VERSION}")
add_test(NAME test_cmake_helpers COMMAND test_cmake_helpers)
set_tests_properties(test_cmake_helpers PROPERTIES TIMEOUT 60)

# --- cizi projekt: jen konfigurace (overi rozsahy promennych a cesty uvnitr funkci) ---
set(_consumer_build "${CMAKE_CURRENT_BINARY_DIR}/consumer-build")
add_test(NAME test_cmake_consumer
    COMMAND "${CMAKE_COMMAND}" -S "${CMAKE_CURRENT_SOURCE_DIR}/consumer" -B "${_consumer_build}" -G "${CMAKE_GENERATOR}"
            "-DITHACA_LIB_DIR=${ITHACA_LIB_SOURCE_DIR}")
add_test(NAME test_cmake_consumer_bad_item
    COMMAND "${CMAKE_COMMAND}" -S "${CMAKE_CURRENT_SOURCE_DIR}/consumer" -B "${_consumer_build}-bad" -G "${CMAKE_GENERATOR}"
            "-DITHACA_LIB_DIR=${ITHACA_LIB_SOURCE_DIR}" -DCONSUMER_BAD_ITEM=ON)
add_test(NAME test_cmake_consumer_forbidden_link
    COMMAND "${CMAKE_COMMAND}" -S "${CMAKE_CURRENT_SOURCE_DIR}/consumer" -B "${_consumer_build}-forbid" -G "${CMAKE_GENERATOR}"
            "-DITHACA_LIB_DIR=${ITHACA_LIB_SOURCE_DIR}" -DCONSUMER_FORBIDDEN_LINK=ON)
set_tests_properties(test_cmake_consumer test_cmake_consumer_bad_item test_cmake_consumer_forbidden_link PROPERTIES TIMEOUT 180)
set_tests_properties(test_cmake_consumer_bad_item test_cmake_consumer_forbidden_link PROPERTIES WILL_FAIL TRUE)

# --- ithaca_lib_require: odmitnuti (skript CMake, bez prekladu) ---
foreach(_case newer major malformed)
    add_test(NAME test_cmake_require_${_case}
        COMMAND "${CMAKE_COMMAND}" "-DITHACA_LIB_SOURCE_DIR=${ITHACA_LIB_SOURCE_DIR}" -DCASE=${_case}
                -P "${CMAKE_CURRENT_SOURCE_DIR}/require_case.cmake")
    set_tests_properties(test_cmake_require_${_case} PROPERTIES WILL_FAIL TRUE TIMEOUT 60)
endforeach()
add_test(NAME test_cmake_require_ok
    COMMAND "${CMAKE_COMMAND}" "-DITHACA_LIB_SOURCE_DIR=${ITHACA_LIB_SOURCE_DIR}" -DCASE=ok
            -P "${CMAKE_CURRENT_SOURCE_DIR}/require_case.cmake")
set_tests_properties(test_cmake_require_ok PROPERTIES TIMEOUT 60)

# ithaca_add_executable(... GUI) s knihovnou aplikace, ktera sama linkuje ithaca::gui (jako okno
# editoru): program se musi slinkovat bez varovani "ignoring duplicate libraries". Test jen spusti
# program; varovani hlida kontrola logu prekladu (viz docs/api/core.md, ithaca_add_executable).
if(ITHACA_LIB_WITH_GUI)
    add_library(cmake_test_gui_app_lib STATIC gui_app_lib.cpp)
    ithaca_target_defaults(cmake_test_gui_app_lib)
    target_include_directories(cmake_test_gui_app_lib PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
    target_link_libraries(cmake_test_gui_app_lib PUBLIC ithaca::gui ithaca::tasks)
    if(TARGET ithaca::view3d)
        target_link_libraries(cmake_test_gui_app_lib PUBLIC ithaca::view3d)
    endif()
    ithaca_add_executable(test_cmake_gui_app GUI
        SOURCES test_cmake_gui_app.cpp
        DEPS cmake_test_gui_app_lib ithaca::core)
    add_test(NAME test_cmake_gui_app COMMAND test_cmake_gui_app)
    set_tests_properties(test_cmake_gui_app PROPERTIES TIMEOUT 60)
endif()
