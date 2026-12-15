# Vlozeni stranky mistniho weboveho rozhrani do programu: z index.html, app.css a app.js udela zdroj
# C++ s poli bajtu (vychozi detail::kAssets, include/ithaca/apssh/local_ui/local_ui.h). Spousti se pri prekladu:
#   cmake -DASSET_DIR=<slozka static> -DOUTPUT=<soubor .cpp> -P ApsshLocalUiAssets.cmake
# Zadna zavislost navic (ne Python, ne xxd) - jen CMake. Pole konci bajtem 0, ktery se do velikosti
# nepocita (prazdny soubor by jinak byl prazdne pole, ktere C++ nedovoli).
# Aplikace nad knihovnou (vlastni stranka pro LocalUi::Options::assets) zada
# -DNAMESPACE=<jmenny prostor>; pole jsou pak <NAMESPACE>::kAssets a <NAMESPACE>::kAssetCount.
if(NOT ASSET_DIR OR NOT OUTPUT)
    message(FATAL_ERROR "ApsshLocalUiAssets.cmake: chybi ASSET_DIR nebo OUTPUT")
endif()
if(NOT NAMESPACE)
    set(NAMESPACE "ithaca::apssh::local_ui::detail")
endif()

set(_assets
    "/|index.html|text/html"
    "/app.css|app.css|text/css"
    "/app.js|app.js|text/javascript")

string(REPEAT "0x[0-9a-f][0-9a-f]," 24 _row)
set(_arrays "")
set(_table "")
set(_index 0)
foreach(_entry IN LISTS _assets)
    string(REPLACE "|" ";" _parts "${_entry}")
    list(GET _parts 0 _path)
    list(GET _parts 1 _file)
    list(GET _parts 2 _type)
    file(READ "${ASSET_DIR}/${_file}" _hex HEX)
    string(LENGTH "${_hex}" _hex_length)
    math(EXPR _size "${_hex_length} / 2")
    string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," _bytes "${_hex}")
    string(REGEX REPLACE "(${_row})" "\\1\n    " _bytes "${_bytes}")
    string(APPEND _arrays "// ${_file}\nconst unsigned char kData${_index}[] = {\n    ${_bytes}0x00};\n\n")
    string(APPEND _table "    {\"${_path}\", \"${_type}; charset=utf-8\", kData${_index}, ${_size}},\n")
    math(EXPR _index "${_index} + 1")
endforeach()

set(_text "// Generovano souborem cmake/ApsshLocalUiAssets.cmake ze src/apssh/local_ui/static/ - neupravovat.\n")
string(APPEND _text "#include <ithaca/apssh/local_ui/local_ui.h>\n\n#include <cstddef>\n\n")
string(APPEND _text "namespace ${NAMESPACE} {\n\nusing ithaca::apssh::local_ui::Asset;\n\nnamespace {\n\n${_arrays}}  // namespace\n\n")
string(APPEND _text "extern const Asset kAssets[] = {\n${_table}};\nextern const size_t kAssetCount = ${_index};\n\n")
string(APPEND _text "}  // namespace ${NAMESPACE}\n")

# Prepsat jen pri zmene (cas souboru = zbytecny novy preklad).
if(EXISTS "${OUTPUT}")
    file(READ "${OUTPUT}" _old)
    if(_old STREQUAL _text)
        return()
    endif()
endif()
file(WRITE "${OUTPUT}" "${_text}")
