# Cil ithaca::io (STATIC): port souboroveho systemu, soubory, JSON (text, binarni, plochy),
# ciselna pole, obrazky (docs/architecture.md, kap. 2.2; stranka docs/api/io.md).
add_library(ithaca_io STATIC
    file_handle.cpp
    file_writer.cpp
    flat_json.cpp
    hash.cpp
    image_stb.cpp
    json_file.cpp
    layered_config.cpp
    msgpack_reader.cpp
    native_vfs.cpp
    ndarray.cpp
    prefs.cpp
    private_file.cpp
    vfs.cpp
    work_dir.cpp)
add_library(ithaca::io ALIAS ithaca_io)

ithaca_target_defaults(ithaca_io)
target_compile_features(ithaca_io PUBLIC cxx_std_20)

# ithaca::json je verejny: io/json_file.h vklada <nlohmann/json.hpp>. stb je vnitrni detail
# (implementaci vklada jen image_stb.cpp).
target_link_libraries(ithaca_io
    PUBLIC  ithaca::core ithaca::json
    PRIVATE ithaca::3p_stb)

# Windows: ACL a tokeny (private_file.cpp) z advapi32; API od Windows 10 (FileIdExtdDirectoryInfo,
# POSIX semantika mazani) - stejna minimalni verze jako manifest UTF-8.
if(WIN32)
    target_link_libraries(ithaca_io PRIVATE advapi32)
    target_compile_definitions(ithaca_io PRIVATE _WIN32_WINNT=0x0A00)
endif()

# Banka je jeden soubor o nekolika GB: 64bitove pozice v souboru i na 32bitovem Unixu.
if(UNIX)
    target_compile_definitions(ithaca_io PRIVATE _FILE_OFFSET_BITS=64)
endif()
