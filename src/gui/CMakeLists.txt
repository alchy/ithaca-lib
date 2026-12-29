# Cile graficke vrstvy (jen s ITHACA_LIB_WITH_GUI):
#   ithaca::gui_core      STATIC  jadro GUI (kontext, pisma, obrazky, motivy, view::Ui / view::Canvas
#                                 nad Dear ImGui core; bez SDL3 a bez OpenGL),
#   ithaca::gui_embedded  STATIC  vlozeny pohled EmbeddedView pro DAW pluginy (Metal na macOS s
#                                 -fapplication-extension, Direct3D 11 na Windows, stub jinde;
#                                 bez SDL3 a bez OpenGL),
#   ithaca::gui           STATIC  samostatne okno AppHost / runApp / runHeadless (SDL3 + OpenGL 3.3
#                                 + systemova integrace OS),
#   ithaca::gui_shared    SHARED  ploche C11 ABI libithaca_gui (gui_c.h).
if(NOT ITHACA_LIB_WITH_GUI)
    return()
endif()

# --- Pisma zabudovana do binarky --------------------------------------------------------------
# Kazde TTF z 3rd-party/fonts se pri prekladu prevede nastrojem ImGui binary_to_compressed_c na
# komprimovane pole C (soubor .inl ve slozce sestaveni). Za behu neni potreba zadny soubor pisma.
# Pri krizovem prekladu bezi nastroj nativne na hostitelskem stroji (ITHACA_FONT_EMBED_EXECUTABLE
# nebo automaticky prelozeny ithaca_font_embed_host hostitelskym prekladacem C++).
set(_font_embed_src "${ITHACA_LIB_3RD_PARTY_DIR}/imgui/misc/fonts/binary_to_compressed_c.cpp")
ithaca_3p_require(imgui/misc/fonts/binary_to_compressed_c.cpp)

if(NOT CMAKE_CROSSCOMPILING)
    add_executable(ithaca_font_embed "${_font_embed_src}")
    ithaca_3p_silence(ithaca_font_embed)
    set(_font_embed_cmd "$<TARGET_FILE:ithaca_font_embed>")
    set(_font_embed_depends ithaca_font_embed)
else()
    if(ITHACA_FONT_EMBED_EXECUTABLE)
        set(_font_embed_cmd "${ITHACA_FONT_EMBED_EXECUTABLE}")
        set(_font_embed_depends "${ITHACA_FONT_EMBED_EXECUTABLE}")
    else()
        set(_host_cxx "${ITHACA_HOST_CXX}")
        if(NOT _host_cxx)
            find_program(_ithaca_host_cxx
                NAMES clang++ g++ c++
                NO_CMAKE_FIND_ROOT_PATH)
            set(_host_cxx "${_ithaca_host_cxx}")
        endif()
        if(NOT _host_cxx)
            message(FATAL_ERROR
                "ithaca-lib: pri krizovem prekladu nebyl nalezen hostitelsky prekladac C++ pro nastroj pisma.\n"
                "Reseni: nastav -DITHACA_HOST_CXX=<cesta> nebo -DITHACA_FONT_EMBED_EXECUTABLE=<cesta>.")
        endif()
        set(_font_embed_host "${CMAKE_CURRENT_BINARY_DIR}/ithaca_font_embed_host")
        if(CMAKE_HOST_WIN32)
            string(APPEND _font_embed_host ".exe")
        endif()
        add_custom_command(
            OUTPUT "${_font_embed_host}"
            COMMAND "${_host_cxx}" -O2 "${_font_embed_src}" -o "${_font_embed_host}"
            DEPENDS "${_font_embed_src}"
            COMMENT "Hostitelsky nastroj ithaca_font_embed_host")
        set(_font_embed_cmd "${_font_embed_host}")
        set(_font_embed_depends "${_font_embed_host}")
    endif()
endif()

set(_font_dir "${ITHACA_LIB_3RD_PARTY_DIR}/fonts")
set(_font_out "${CMAKE_CURRENT_BINARY_DIR}/fonts")
set(_run_font_embed "${ITHACA_LIB_SOURCE_DIR}/cmake/RunFontEmbed.cmake")
file(MAKE_DIRECTORY "${_font_out}")
set(_font_files "")
# Dvojice: soubor TTF | jmeno symbolu (a souboru .inl).
foreach(_pair
        "Inter-Regular.ttf|InterRegular"
        "Inter-Medium.ttf|InterMedium"
        "Inter-Light.ttf|InterLight"
        "JetBrainsMono-Regular.ttf|JetBrainsMono"
        "BarlowCondensed-Bold.ttf|BarlowCondensedBold")
    string(REPLACE "|" ";" _parts "${_pair}")
    list(GET _parts 0 _ttf)
    list(GET _parts 1 _symbol)
    ithaca_3p_require("fonts/${_ttf}")
    add_custom_command(
        OUTPUT "${_font_out}/${_symbol}.inl"
        COMMAND "${CMAKE_COMMAND}"
            "-DCMD=${_font_embed_cmd}"
            "-DTTF=${_font_dir}/${_ttf}"
            "-DSYMBOL=${_symbol}"
            "-DOUT=${_font_out}/${_symbol}.inl"
            -P "${_run_font_embed}"
        DEPENDS ${_font_embed_depends} "${_font_dir}/${_ttf}" "${_run_font_embed}"
        COMMENT "Pismo ${_ttf} -> ${_symbol}.inl")
    list(APPEND _font_files "${_font_out}/${_symbol}.inl")
endforeach()

# --- ithaca::gui_core (bez SDL3 a bez OpenGL) -------------------------------------------------
add_library(ithaca_gui_core STATIC
    gui_context.cpp
    fonts.cpp
    images.cpp
    imgui_canvas.cpp
    imgui_ui.cpp
    imgui_ui_more.cpp
    texts.cpp
    theme.cpp
    ${_font_files})
add_library(ithaca::gui_core ALIAS ithaca_gui_core)
ithaca_target_defaults(ithaca_gui_core)
target_compile_features(ithaca_gui_core PUBLIC cxx_std_20)
set_target_properties(ithaca_gui_core PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_include_directories(ithaca_gui_core PRIVATE "${_font_out}")
target_link_libraries(ithaca_gui_core
    PUBLIC ithaca::view ithaca::hooks ithaca::core ithaca::io ithaca::render_api
    PRIVATE ithaca::3p_imgui_core)
if(APPLE)
    target_compile_options(ithaca_gui_core PRIVATE -fapplication-extension)
endif()

# --- ithaca::gui_embedded (Metal / Direct3D 11 / stub; bez SDL3 a bez OpenGL) -----------------
if(APPLE)
    add_library(ithaca_gui_embedded STATIC
        metal_renderer.mm
        embedded_view_macos.mm)
    set_source_files_properties(metal_renderer.mm embedded_view_macos.mm PROPERTIES
        LANGUAGE CXX
        COMPILE_OPTIONS "-xobjective-c++;-fobjc-arc;-fapplication-extension")
    target_link_libraries(ithaca_gui_embedded
        PUBLIC ithaca::gui_core
        PRIVATE ithaca::3p_imgui_metal
            "-framework Metal" "-framework QuartzCore" "-framework AppKit"
            "-framework Foundation" "-framework UniformTypeIdentifiers")
elseif(WIN32)
    add_library(ithaca_gui_embedded STATIC
        d3d11_renderer.cpp
        embedded_view_windows.cpp)
    target_link_libraries(ithaca_gui_embedded
        PUBLIC ithaca::gui_core
        PRIVATE ithaca::3p_imgui_win32_dx11
            d3d11 dxgi d3dcompiler ole32 uuid shell32 user32 gdi32 imm32 dwmapi)
else()
    add_library(ithaca_gui_embedded STATIC
        embedded_view_stub.cpp)
    target_link_libraries(ithaca_gui_embedded
        PUBLIC ithaca::gui_core)
endif()
add_library(ithaca::gui_embedded ALIAS ithaca_gui_embedded)
ithaca_target_defaults(ithaca_gui_embedded)
target_compile_features(ithaca_gui_embedded PUBLIC cxx_std_20)
set_target_properties(ithaca_gui_embedded PROPERTIES POSITION_INDEPENDENT_CODE ON)

# --- ithaca::gui (samostatne okno: SDL3 + OpenGL 3.3 + systemove porty) -----------------------
add_library(ithaca_gui STATIC
    app_host.cpp
    system_ports.cpp)
add_library(ithaca::gui ALIAS ithaca_gui)

# Adaptery systemove integrace (gui/system.h): ikona v oznamovaci oblasti, notifikace, zamceni
# relace, necinnost. Jinde nez na macOS a Windows plati prazdny port ze system_ports.cpp.
if(APPLE)
    # Objective-C++ se preklada prekladacem C++ (-x objective-c++), bez enable_language(OBJCXX):
    # ten by musel byt v korenovem CMakeLists kazdeho projektu, ktery knihovnu pripoji.
    target_sources(ithaca_gui PRIVATE system_macos.mm)
    set_source_files_properties(system_macos.mm PROPERTIES LANGUAGE CXX COMPILE_OPTIONS "-xobjective-c++;-fobjc-arc")
    target_link_libraries(ithaca_gui PRIVATE
        "-framework AppKit" "-framework CoreGraphics" "-framework Foundation" "-framework UserNotifications")
elseif(WIN32)
    target_sources(ithaca_gui PRIVATE system_windows.cpp)
    target_link_libraries(ithaca_gui PRIVATE shell32 user32 gdi32 wtsapi32)
endif()

ithaca_target_defaults(ithaca_gui)
target_compile_features(ithaca_gui PUBLIC cxx_std_20)
set_target_properties(ithaca_gui PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_link_libraries(ithaca_gui
    PUBLIC ithaca::gui_core ithaca::view ithaca::hooks ithaca::core ithaca::io ithaca::render_api ithaca::render
    PRIVATE ithaca::3p_imgui SDL3::SDL3-static)

# --- gui_c: ploche C11 ABI a sdilena knihovna libithaca_gui -----------------------------------
# Jediny sdileny cil graficke vrstvy (ithaca_gui.dll / libithaca_gui.so / libithaca_gui.dylib);
# nad nim stoji Python balicek python/ithaca/gui (cffi). Exportuji se vyhradne symboly
# ithaca_gui_* z include/ithaca/gui/gui_c.h.
add_library(ithaca_gui_c OBJECT
    c_api/gui_c.cpp)
add_library(ithaca::gui_c ALIAS ithaca_gui_c)
ithaca_target_defaults(ithaca_gui_c)
target_compile_features(ithaca_gui_c PUBLIC cxx_std_20)
target_compile_definitions(ithaca_gui_c PUBLIC ITHACA_GUI_BUILDING_SHARED)
target_include_directories(ithaca_gui_c PUBLIC "${ITHACA_LIB_SOURCE_DIR}/include")
set_target_properties(ithaca_gui_c PROPERTIES
    C_VISIBILITY_PRESET hidden
    CXX_VISIBILITY_PRESET hidden
    VISIBILITY_INLINES_HIDDEN ON)
target_link_libraries(ithaca_gui_c
    PUBLIC ithaca::gui ithaca::view ithaca::io ithaca::core)

add_library(ithaca_gui_shared SHARED)
add_library(ithaca::gui_shared ALIAS ithaca_gui_shared)
ithaca_target_defaults(ithaca_gui_shared)
target_include_directories(ithaca_gui_shared PUBLIC "${ITHACA_LIB_SOURCE_DIR}/include")
set_target_properties(ithaca_gui_shared PROPERTIES
    OUTPUT_NAME ithaca_gui
    RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/gui"
    LIBRARY_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/gui"
    ARCHIVE_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/gui")
target_link_libraries(ithaca_gui_shared PRIVATE ithaca_gui_c)
if(WIN32)
    # Na Windows (MSVC i MinGW) ma knihovna vzdy jmeno ithaca_gui.dll (bez predpony "lib"),
    # stejne jako ocekava python/ithaca/gui/_native.py.
    set_target_properties(ithaca_gui_shared PROPERTIES PREFIX "")
elseif(APPLE)
    target_link_options(ithaca_gui_shared PRIVATE "LINKER:-exported_symbol,_ithaca_gui_*")
elseif(UNIX)
    set(_gui_exports "${CMAKE_CURRENT_BINARY_DIR}/gui_exports.map")
    file(WRITE "${_gui_exports}" "{ global: ithaca_gui_*; local: *; };\n")
    target_link_options(ithaca_gui_shared PRIVATE
        "LINKER:--exclude-libs,ALL" "LINKER:--version-script=${_gui_exports}")
    set_property(TARGET ithaca_gui_shared APPEND PROPERTY LINK_DEPENDS "${_gui_exports}")
endif()

include(GNUInstallDirs)
install(TARGETS ithaca_gui_shared EXCLUDE_FROM_ALL COMPONENT gui
    RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}"
    LIBRARY DESTINATION "${CMAKE_INSTALL_LIBDIR}"
    ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}")
install(FILES "${ITHACA_LIB_SOURCE_DIR}/include/ithaca/gui/gui_c.h" EXCLUDE_FROM_ALL COMPONENT gui
    DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}/ithaca/gui")
