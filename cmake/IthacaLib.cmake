# Pomocne funkce CMake knihovny ithaca-lib. Smi je volat i aplikace, ktere knihovnu pripojily
# pres add_subdirectory().
#
#   ithaca_target_defaults(<cil>)                  standard jazyka a varovani pro VLASTNI kod
#   ithaca_add_test(<jmeno> <zdroj> [knihovny...]) jeden doctest program = jeden test v CTestu
#   ithaca_find_python(<promenna>)                 interpret Pythonu 3 pro testy (overeny spustenim)
#   ithaca_add_tests(<predpona> <slozka> [knihovny...])
#                                                  kazdy <slozka>/test_<x>.cpp -> test_<predpona>_<x>
#   ithaca_add_executable(<jmeno> [GUI] [NO_DEFAULTS] SOURCES ... [DEPS ...] [OUTPUT_DIR <slozka>])
#                                                  spustitelny program; na Windows manifest UTF-8
#   ithaca_lib_require(VERSION <x.y[.z]>)          kontrola verze knihovny v aplikaci
#   ithaca_generate_registry(NAME ... ITEMS ... SIGNATURE ... NAMESPACE ... INSTALL_ALL ... [...])
#                                                  generovany registr modulu / efektu / kroku
#   ithaca_enable_release_hardening(<cil>)         per-target bezpecnostni volby prekladu a linkovani (+ ITHACA_LIB_SANITIZERS)
#   ithaca_apply_shared_c_abi_exports(<cil> [MAP_FILE <p>] PATTERNS <vzor>...)
#                                                  skryta viditelnost + whitelist exportu sdilene C ABI knihovny
#   ithaca_assert_no_forbidden_links(<cil> <zakazany>...)
#                                                  rekurzivni overeni, ze cil nelinkuje zakazane cile
# Podrobny popis: docs/guides/cmake-helpers.md.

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

# Vnitrni: add_executable bez varovani linkeru o zdvojenych knihovnach. Knihovna aplikace, ktera
# sama linkuje ithaca::gui, a volba GUI (nebo DEPS ithaca::core vedle knihovny nad ithaca::core)
# daji statickou knihovnu na radek linkeru dvakrat a novy linker Apple (Xcode 15+) varuje
# "ignoring duplicate libraries". CMake 3.29+ umi radek podle schopnosti linkeru prorezat
# (politika CMP0156); zapne se jen pro tento program, politiky aplikace se nemeni. Starsi CMake
# politiku nezna - pak se na macOS potlaci jen hlaska (linker duplicitu stejne ignoruje).
function(ithaca_internal_add_executable name)
    if(POLICY CMP0156)
        cmake_policy(PUSH)
        cmake_policy(SET CMP0156 NEW)
        add_executable(${name} ${ARGN})
        cmake_policy(POP)
    else()
        add_executable(${name} ${ARGN})
        if(APPLE AND CMAKE_CXX_COMPILER_ID MATCHES "Clang")
            include(CheckLinkerFlag)
            check_linker_flag(CXX "LINKER:-no_warn_duplicate_libraries" ITHACA_LINKER_NO_WARN_DUPLICATES)
            if(ITHACA_LINKER_NO_WARN_DUPLICATES)
                target_link_options(${name} PRIVATE "LINKER:-no_warn_duplicate_libraries")
            endif()
        endif()
    endif()
endfunction()

# Najde interpret Pythonu 3 pro testy a ulozi ho do promenne <out_var> v cache (prazdne = nenalezen).
# Na Windows se zkousi nejdriv "python": "python3.exe" tam byva jen zastupce obchodu (slozka
# WindowsApps), ktery nic nespusti. Nalezeny program se proto overi spustenim.
function(ithaca_find_python out_var)
    if(WIN32)
        find_program(${out_var} NAMES python python3)
    else()
        find_program(${out_var} NAMES python3 python)
    endif()
    if(${out_var})
        execute_process(COMMAND "${${out_var}}" -c "import sys; sys.exit(0 if sys.version_info[0] == 3 else 1)"
            RESULT_VARIABLE _result OUTPUT_QUIET ERROR_QUIET)
        if(NOT _result EQUAL 0)
            message(STATUS "ithaca-lib: ${${out_var}} neni pouzitelny Python 3, testy s Pythonem se vynechaji.")
            set(${out_var} "" CACHE FILEPATH "Interpret Pythonu 3 pro testy" FORCE)
        endif()
    endif()
endfunction()

# Prida jeden testovaci program. main() dodava spolecny cil ithaca::test_main (doctest),
# zdrojovy soubor obsahuje jen TEST_CASE.
function(ithaca_add_test name source)
    ithaca_internal_add_executable(${name} "${source}")
    ithaca_target_defaults(${name})
    target_link_libraries(${name} PRIVATE ithaca::test_main ${ARGN})
    if(WIN32)
        # Stejny manifest jako ithaca_add_executable: testy pracuji s cestami a texty v UTF-8.
        target_sources(${name} PRIVATE "${ITHACA_LIB_SOURCE_DIR}/cmake/win/utf8.manifest")
    endif()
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

# Spustitelny program aplikace nebo nastroje.
#   GUI          prilinkuje ithaca::gui (okno, widgety); vyzaduje ITHACA_LIB_WITH_GUI
#   NO_DEFAULTS  nenastavuje standard jazyka a varovani knihovny (aplikace ma vlastni volby prekladu)
#   SOURCES      zdrojove soubory (povinne)
#   DEPS         knihovny k prilinkovani (PRIVATE)
#   OUTPUT_DIR   kam program ulozit (napr. "${PROJECT_BINARY_DIR}", kde ho hleda wrapper)
# Na Windows prida manifest, ktery prepne kodovou stranku procesu na UTF-8 (cesty a texty s
# diakritikou v argv, fopen, std::filesystem). Podsystem okna (WIN32) se nenastavuje - program ma
# obycejny main(). S MSVC overeno testem test_util_utf8_path (stejny manifest dostavaji i testy).
function(ithaca_add_executable name)
    cmake_parse_arguments(ARG "GUI;NO_DEFAULTS" "OUTPUT_DIR" "SOURCES;DEPS" ${ARGN})
    if(ARG_UNPARSED_ARGUMENTS)
        message(FATAL_ERROR "ithaca_add_executable(${name}): nezname argumenty: ${ARG_UNPARSED_ARGUMENTS} (zdroje patri za SOURCES)")
    endif()
    if(NOT ARG_SOURCES)
        message(FATAL_ERROR "ithaca_add_executable(${name}): chybi SOURCES")
    endif()
    ithaca_internal_add_executable(${name} ${ARG_SOURCES})
    if(NOT ARG_NO_DEFAULTS)
        ithaca_target_defaults(${name})
    endif()
    if(ARG_DEPS)
        target_link_libraries(${name} PRIVATE ${ARG_DEPS})
    endif()
    if(ARG_GUI)
        if(NOT TARGET ithaca::gui)
            message(FATAL_ERROR "ithaca_add_executable(${name} GUI): cil ithaca::gui neexistuje - zapni ITHACA_LIB_WITH_GUI")
        endif()
        target_link_libraries(${name} PRIVATE ithaca::gui)
    endif()
    if(WIN32)
        # MSVC: soubor .manifest mezi zdroji se slouci do manifestu programu. (MinGW by potreboval
        # soubor .rc - zatim se nepodporuje.)
        target_sources(${name} PRIVATE "${ITHACA_LIB_SOURCE_DIR}/cmake/win/utf8.manifest")
    endif()
    if(ARG_OUTPUT_DIR)
        set_target_properties(${name} PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${ARG_OUTPUT_DIR}")
    endif()
endfunction()

# Precte verzi knihovny z include/ithaca/core/version.h (jediny zdroj pravdy) do promenne
# <out_var> ve tvaru "x.y.z".
function(ithaca_lib_read_version out_var)
    set(_header "${ITHACA_LIB_SOURCE_DIR}/include/ithaca/core/version.h")
    if(NOT EXISTS "${_header}")
        message(FATAL_ERROR "ithaca-lib: nenalezena hlavicka s verzi ${_header} (ITHACA_LIB_SOURCE_DIR='${ITHACA_LIB_SOURCE_DIR}')")
    endif()
    set(_version "")
    foreach(_part MAJOR MINOR PATCH)
        file(STRINGS "${_header}" _line REGEX "^#define ITHACA_LIB_VERSION_${_part} [0-9]+$")
        if(NOT _line MATCHES "([0-9]+)$")
            message(FATAL_ERROR "ithaca-lib: v ${_header} chybi '#define ITHACA_LIB_VERSION_${_part} <cislo>'")
        endif()
        list(APPEND _version "${CMAKE_MATCH_1}")
    endforeach()
    list(JOIN _version "." _version)
    set(${out_var} "${_version}" PARENT_SCOPE)
endfunction()

# Kontrola verze knihovny v aplikaci:  ithaca_lib_require(VERSION 0.1)
# Projde, kdyz ma knihovna STEJNOU hlavni verzi a je stejna nebo novejsi nez pozadovana (hlavni
# verze se meni pri nekompatibilni zmene API). Jinak konfigurace skonci chybou s navodem.
# Nastavi ITHACA_LIB_FOUND_VERSION ve volajicim rozsahu (pro vypis do logu wrapperu).
function(ithaca_lib_require)
    cmake_parse_arguments(ARG "" "VERSION" "" ${ARGN})
    if(NOT ARG_VERSION MATCHES "^[0-9]+\\.[0-9]+(\\.[0-9]+)?$")
        message(FATAL_ERROR "ithaca_lib_require: pouziti ithaca_lib_require(VERSION <x.y[.z]>), dostal jsem '${ARG_VERSION}'")
    endif()
    ithaca_lib_read_version(_found)
    string(REGEX MATCH "^[0-9]+" _found_major "${_found}")
    string(REGEX MATCH "^[0-9]+" _wanted_major "${ARG_VERSION}")
    if(NOT _found_major EQUAL _wanted_major)
        message(FATAL_ERROR
            "ithaca-lib ma verzi ${_found}, aplikace vyzaduje ${ARG_VERSION}: jina hlavni verze = nekompatibilni API.\n"
            "Reseni: pouzij knihovnu verze ${_wanted_major}.x v ${ITHACA_LIB_SOURCE_DIR}, nebo uprav aplikaci pro verzi ${_found_major}.x.")
    endif()
    if(_found VERSION_LESS ARG_VERSION)
        message(FATAL_ERROR
            "ithaca-lib ma verzi ${_found}, aplikace vyzaduje aspon ${ARG_VERSION}.\n"
            "Reseni: aktualizuj knihovnu v ${ITHACA_LIB_SOURCE_DIR} (wrapper aplikace ji aktualizuje sam).")
    endif()
    set(ITHACA_LIB_FOUND_VERSION "${_found}" PARENT_SCOPE)
endfunction()

# Rozdeli plne jmeno funkce "a::b::fn" na jmenny prostor ("a::b") a jmeno ("fn").
function(_ithaca_split_qualified qualified out_namespace out_name)
    string(FIND "${qualified}" "::" _last REVERSE)
    if(_last EQUAL -1)
        set(${out_namespace} "" PARENT_SCOPE)
        set(${out_name} "${qualified}" PARENT_SCOPE)
    else()
        string(SUBSTRING "${qualified}" 0 ${_last} _namespace)
        math(EXPR _start "${_last} + 2")
        string(SUBSTRING "${qualified}" ${_start} -1 _name)
        set(${out_namespace} "${_namespace}" PARENT_SCOPE)
        set(${out_name} "${_name}" PARENT_SCOPE)
    endif()
endfunction()

# Generovany registr: z vyctu polozek (moduly, efekty, kroky workflow) vznikne staticka knihovna s
# funkci, ktera v danem poradi zavola prihlasovaci funkci kazde polozky. Zadna samoregistrace
# statickymi objekty (linker by je ze staticke knihovny zahodil) - seznam je videt v CMake.
#
#   NAME <cil>               jmeno vytvorene knihovny (STATIC)
#   ITEMS <a> <b> ...        polozky v poradi volani; smi byt prazdne
#   SIGNATURE <typ>          typ parametru prihlasovaci funkce, napr. "ithaca::sdk::Registrar&"
#   NAMESPACE <ns>           jmenny prostor funkci polozek:  void <ns>::install_<polozka>(<SIGNATURE>)
#   INSTALL_ALL <fn>         plne jmeno generovane funkce:   void <fn>(<SIGNATURE>)
#   ENTRIES <fn>             (volitelne) plne jmeno generovane funkce: const std::vector<ENTRY_TYPE>& <fn>()
#   ENTRY_TYPE <typ>         typ radku tabulky { "jmeno", &<ns>::install_<polozka> } (povinne s ENTRIES)
#   HEADER <soubory...>      hlavicky vlozene do generovaneho zdroje (typy ze SIGNATURE a ENTRY_TYPE,
#                            deklarace generovanych funkci); cesty jako v #include <...>
#   FUNCTION_PREFIX <text>   predpona funkci polozek (vychozi "install_")
#   AVAILABLE <a> <b> ...    (volitelne) vsechny existujici polozky; polozka mimo seznam = chyba
#   LINK_PREFIX <predpona>   kazda polozka ma vlastni knihovnu <predpona><polozka>; prilinkuje se
#   LINK <cile...>           dalsi knihovny registru (napr. jedna knihovna se vsemi polozkami)
#   ALIAS <ns::jmeno>        (volitelne) alias knihovny
# Jmeno polozky se prevede na identifikator C++ (pomlcka -> podtrzitko). Knihovna nema vnucene
# volby prekladu: volajici ji smi doplnit vkladaci cesty i vlastni volby
# (target_include_directories(<NAME> PUBLIC ...)).
function(ithaca_generate_registry)
    cmake_parse_arguments(ARG "" "NAME;SIGNATURE;NAMESPACE;INSTALL_ALL;ENTRIES;ENTRY_TYPE;FUNCTION_PREFIX;LINK_PREFIX;ALIAS"
                          "ITEMS;HEADER;AVAILABLE;LINK" ${ARGN})
    foreach(_required NAME SIGNATURE NAMESPACE INSTALL_ALL)
        if(NOT ARG_${_required})
            message(FATAL_ERROR "ithaca_generate_registry: chybi ${_required}")
        endif()
    endforeach()
    if(ARG_ENTRIES AND NOT ARG_ENTRY_TYPE)
        message(FATAL_ERROR "ithaca_generate_registry(${ARG_NAME}): ENTRIES vyzaduje ENTRY_TYPE")
    endif()
    if(NOT DEFINED ARG_FUNCTION_PREFIX)
        set(ARG_FUNCTION_PREFIX "install_")
    endif()

    set(_declarations "")
    set(_calls "")
    set(_rows "")
    set(_libraries "")
    foreach(_item IN LISTS ARG_ITEMS)
        if(DEFINED ARG_AVAILABLE AND NOT _item IN_LIST ARG_AVAILABLE)
            message(FATAL_ERROR "ithaca_generate_registry(${ARG_NAME}): polozka '${_item}' neexistuje. Dostupne: ${ARG_AVAILABLE}")
        endif()
        if(ARG_LINK_PREFIX)
            if(NOT TARGET ${ARG_LINK_PREFIX}${_item})
                message(FATAL_ERROR
                    "ithaca_generate_registry(${ARG_NAME}): polozka '${_item}' nema knihovnu '${ARG_LINK_PREFIX}${_item}' "
                    "(registr se generuje az po pridani vsech polozek)")
            endif()
            list(APPEND _libraries ${ARG_LINK_PREFIX}${_item})
        endif()
        string(MAKE_C_IDENTIFIER "${_item}" _id)
        string(APPEND _declarations "void ${ARG_FUNCTION_PREFIX}${_id}(${ARG_SIGNATURE});\n")
        string(APPEND _calls "    ::${ARG_NAMESPACE}::${ARG_FUNCTION_PREFIX}${_id}(target);\n")
        string(APPEND _rows "        {\"${_item}\", &::${ARG_NAMESPACE}::${ARG_FUNCTION_PREFIX}${_id}},\n")
    endforeach()

    set(_includes "")
    foreach(_header IN LISTS ARG_HEADER)
        string(APPEND _includes "#include <${_header}>\n")
    endforeach()

    _ithaca_split_qualified("${ARG_INSTALL_ALL}" _all_namespace _all_name)
    set(_all_open "")
    set(_all_close "")
    if(_all_namespace)
        set(_all_open "namespace ${_all_namespace} {\n")
        set(_all_close "}  // namespace ${_all_namespace}\n")
    endif()
    set(_entries_code "")
    if(ARG_ENTRIES)
        _ithaca_split_qualified("${ARG_ENTRIES}" _entries_namespace _entries_name)
        set(_entries_open "")
        set(_entries_close "")
        if(_entries_namespace)
            set(_entries_open "namespace ${_entries_namespace} {\n")
            set(_entries_close "}  // namespace ${_entries_namespace}\n")
        endif()
        set(_entries_code
"\n${_entries_open}const std::vector<${ARG_ENTRY_TYPE}>& ${_entries_name}() {
    static const std::vector<${ARG_ENTRY_TYPE}> entries = {
${_rows}    };
    return entries;
}
${_entries_close}")
    endif()

    set(_output "${CMAKE_CURRENT_BINARY_DIR}/generated/${ARG_NAME}.cpp")
    file(CONFIGURE OUTPUT "${_output}" @ONLY CONTENT
"// GENEROVANO funkci ithaca_generate_registry (ithaca-lib, cmake/IthacaLib.cmake) - needitovat.
// Polozky: @ARG_ITEMS@
#include <vector>
@_includes@
namespace @ARG_NAMESPACE@ {
@_declarations@}  // namespace @ARG_NAMESPACE@

@_all_open@void @_all_name@(@ARG_SIGNATURE@ target) {
    (void)target;
@_calls@}
@_all_close@@_entries_code@")

    add_library(${ARG_NAME} STATIC "${_output}")
    if(ARG_ALIAS)
        add_library(${ARG_ALIAS} ALIAS ${ARG_NAME})
    endif()
    target_compile_features(${ARG_NAME} PUBLIC cxx_std_20)
    target_link_libraries(${ARG_NAME} PUBLIC ${_libraries} ${ARG_LINK})
endfunction()

# Per-target bezpecnostni volby prekladu a linkovani (zadne globalni add_compile_options ani
# add_link_options). Volitelne zapina ASan + UBSan, kdyz je ITHACA_LIB_SANITIZERS=ON.
function(ithaca_enable_release_hardening target)
    if(NOT TARGET "${target}")
        message(FATAL_ERROR "ithaca_enable_release_hardening: cil '${target}' neexistuje")
    endif()
    if(MSVC)
        # /guard:cf se v Debug konfiguraci bezne bije s /RTC1; zapina se v ne-Debug konfiguracich.
        target_compile_options(${target} PRIVATE /GS $<$<NOT:$<CONFIG:Debug>>:/guard:cf>)
        target_link_options(${target} PRIVATE
            /DYNAMICBASE /NXCOMPAT
            $<$<EQUAL:${CMAKE_SIZEOF_VOID_P},8>:/HIGHENTROPYVA>
            $<$<NOT:$<CONFIG:Debug>>:/guard:cf>)
        if(ITHACA_LIB_SANITIZERS)
            target_compile_options(${target} PRIVATE /fsanitize=address)
        endif()
    else()
        target_compile_options(${target} PRIVATE -fstack-protector-strong)
        if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
            target_compile_options(${target} PRIVATE $<$<NOT:$<CONFIG:Debug>>:-D_FORTIFY_SOURCE=2>)
            target_link_options(${target} PRIVATE
                "LINKER:-z,relro" "LINKER:-z,now" "LINKER:-z,noexecstack")
        endif()
        if(ITHACA_LIB_SANITIZERS)
            target_compile_options(${target} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
            target_link_options(${target} PRIVATE -fsanitize=address,undefined)
        endif()
    endif()
endfunction()

# Skryta vychozi viditelnost + seznam povolenych exportovanych symbolu sdilene C ABI knihovny.
#   MAP_FILE <cesta>    soubor version-scriptu pro ELF/Linux (vychozi: <build>/<target>_exports.map)
#   PATTERNS <vzor>...  vzory exportovanych symbolu bez uvodniho podtrzitka na macOS (napr. "ap_*")
# Na Windows se exporty ridi pomoci __declspec(dllexport) v hlavicce; viditelnost vlastnosti
# zustane nastavena jednotne na vsech platformach.
function(ithaca_apply_shared_c_abi_exports target)
    if(NOT TARGET "${target}")
        message(FATAL_ERROR "ithaca_apply_shared_c_abi_exports: cil '${target}' neexistuje")
    endif()
    cmake_parse_arguments(ARG "" "MAP_FILE" "PATTERNS" ${ARGN})
    if(ARG_UNPARSED_ARGUMENTS)
        message(FATAL_ERROR "ithaca_apply_shared_c_abi_exports(${target}): nezname argumenty: ${ARG_UNPARSED_ARGUMENTS}")
    endif()
    if(NOT ARG_PATTERNS)
        message(FATAL_ERROR "ithaca_apply_shared_c_abi_exports(${target}): chybi PATTERNS")
    endif()

    set_target_properties(${target} PROPERTIES
        C_VISIBILITY_PRESET hidden
        CXX_VISIBILITY_PRESET hidden
        VISIBILITY_INLINES_HIDDEN ON)

    if(APPLE)
        foreach(_pattern IN LISTS ARG_PATTERNS)
            target_link_options(${target} PRIVATE "LINKER:-exported_symbol,_${_pattern}")
        endforeach()
    elseif(UNIX)
        set(_map_file "${ARG_MAP_FILE}")
        if(NOT _map_file)
            set(_map_file "${CMAKE_CURRENT_BINARY_DIR}/${target}_exports.map")
        endif()
        set(_global_entries "")
        foreach(_pattern IN LISTS ARG_PATTERNS)
            string(APPEND _global_entries "${_pattern}; ")
        endforeach()
        set(_map_content "{ global: ${_global_entries}local: *; };\n")
        set(_needs_write TRUE)
        if(EXISTS "${_map_file}")
            file(READ "${_map_file}" _existing_content)
            if(_existing_content STREQUAL _map_content)
                set(_needs_write FALSE)
            endif()
        endif()
        if(_needs_write)
            file(WRITE "${_map_file}" "${_map_content}")
        endif()
        target_link_options(${target} PRIVATE
            "LINKER:--exclude-libs,ALL"
            "LINKER:--version-script=${_map_file}")
        set_property(TARGET ${target} APPEND PROPERTY LINK_DEPENDS "${_map_file}")
    endif()
endfunction()

# Vnitrni: prevede alias cil na jeho kanonicke jmeno (jinak ponecha beze zmeny).
function(_ithaca_canonical_target_name item out_var)
    set(_name "${item}")
    if(TARGET "${_name}")
        get_target_property(_aliased "${_name}" ALIASED_TARGET)
        if(_aliased)
            set(_name "${_aliased}")
        endif()
    endif()
    set(${out_var} "${_name}" PARENT_SCOPE)
endfunction()

# Overi rekurzivne (BFS pres LINK_LIBRARIES a INTERFACE_LINK_LIBRARIES), ze cil `${target}`
# primo ani tranzitivne nelinkuje zadny ze zakazanych cilu v seznamu (vcetne aliasu a
# generator expressionu typu $<LINK_ONLY:...>). Pri nalezu ukonci konfiguraci chybou FATAL_ERROR.
function(ithaca_assert_no_forbidden_links target)
    if(NOT TARGET "${target}")
        message(FATAL_ERROR "ithaca_assert_no_forbidden_links: cil '${target}' neexistuje")
    endif()
    set(_forbidden_args ${ARGN})
    if(NOT _forbidden_args)
        message(FATAL_ERROR "ithaca_assert_no_forbidden_links(${target}): chybi seznam zakazanych cilu")
    endif()

    set(_forbidden "")
    foreach(_f IN LISTS _forbidden_args)
        list(APPEND _forbidden "${_f}")
        _ithaca_canonical_target_name("${_f}" _f_canon)
        if(NOT _f_canon STREQUAL _f)
            list(APPEND _forbidden "${_f_canon}")
        endif()
    endforeach()

    _ithaca_canonical_target_name("${target}" _root)
    set(_queue "${_root}")
    set(_visited "${_root}")

    while(_queue)
        list(POP_FRONT _queue _curr)
        get_target_property(_type "${_curr}" TYPE)
        set(_props INTERFACE_LINK_LIBRARIES)
        if(NOT _type STREQUAL "INTERFACE_LIBRARY")
            list(APPEND _props LINK_LIBRARIES)
        endif()
        foreach(_prop IN LISTS _props)
            get_target_property(_deps "${_curr}" ${_prop})
            if(NOT _deps)
                continue()
            endif()
            foreach(_entry IN LISTS _deps)
                # Rozlozit pripadne generator expressions bez rozbiti '::' v aliasovych nazvech.
                set(_tokens "${_entry}")
                if(_entry MATCHES "\\$<")
                    string(REPLACE "::" "__ITHACA_DC__" _tokens "${_entry}")
                    string(REPLACE "$<" ";" _tokens "${_tokens}")
                    string(REPLACE ">" ";" _tokens "${_tokens}")
                    string(REPLACE "," ";" _tokens "${_tokens}")
                    string(REPLACE ":" ";" _tokens "${_tokens}")
                endif()
                foreach(_raw_tok IN LISTS _tokens)
                    string(REPLACE "__ITHACA_DC__" "::" _tok "${_raw_tok}")
                    string(STRIP "${_tok}" _tok)
                    if(NOT _tok)
                        continue()
                    endif()
                    _ithaca_canonical_target_name("${_tok}" _tok_canon)
                    if(_tok IN_LIST _forbidden OR _tok_canon IN_LIST _forbidden)
                        message(FATAL_ERROR
                            "ithaca_assert_no_forbidden_links(${target}): cil '${target}' tranzitivne linkuje "
                            "zakazany cil '${_tok}' (pres '${_curr}', vlastnost ${_prop})")
                    endif()
                    if(TARGET "${_tok_canon}" AND NOT _tok_canon IN_LIST _visited)
                        list(APPEND _visited "${_tok_canon}")
                        list(APPEND _queue "${_tok_canon}")
                    endif()
                endforeach()
            endforeach()
        endforeach()
    endwhile()
endfunction()
