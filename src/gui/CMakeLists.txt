# Cil ithaca::gui (STATIC, jen s GUI): okno a smycka aplikace, motivy, pisma, obrazky, dialogy a
# implementace view::Ui / view::Canvas nad Dear ImGui. ImGui a SDL jsou PRIVATE - aplikace je na
# vkladaci ceste nemaji a kresli jen pres ithaca::view.
if(NOT ITHACA_LIB_WITH_GUI)
    return()
endif()

# --- Pisma zabudovana do binarky --------------------------------------------------------------
# Kazde TTF z 3rd-party/fonts se pri prekladu prevede nastrojem ImGui binary_to_compressed_c na
# komprimovane pole C (soubor .inl ve slozce sestaveni). Za behu neni potreba zadny soubor pisma.
# Pri krizovem prekladu by nastroj musel bezet na stroji, kde se preklada (zatim se nepouziva).
add_executable(ithaca_font_embed "${ITHACA_LIB_3RD_PARTY_DIR}/imgui/misc/fonts/binary_to_compressed_c.cpp")
ithaca_3p_silence(ithaca_font_embed)

set(_font_dir "${ITHACA_LIB_3RD_PARTY_DIR}/fonts")
set(_font_out "${CMAKE_CURRENT_BINARY_DIR}/fonts")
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
        COMMAND ithaca_font_embed "${_font_dir}/${_ttf}" ${_symbol} > "${_font_out}/${_symbol}.inl"
        DEPENDS ithaca_font_embed "${_font_dir}/${_ttf}"
        COMMENT "Pismo ${_ttf} -> ${_symbol}.inl")
    list(APPEND _font_files "${_font_out}/${_symbol}.inl")
endforeach()

add_library(ithaca_gui STATIC
    app_host.cpp
    fonts.cpp
    images.cpp
    imgui_canvas.cpp
    imgui_ui.cpp
    imgui_ui_more.cpp
    texts.cpp
    theme.cpp
    ${_font_files})
add_library(ithaca::gui ALIAS ithaca_gui)

ithaca_target_defaults(ithaca_gui)
target_compile_features(ithaca_gui PUBLIC cxx_std_20)
target_include_directories(ithaca_gui PRIVATE "${_font_out}")
target_link_libraries(ithaca_gui
    PUBLIC ithaca::view ithaca::hooks ithaca::core ithaca::io ithaca::render_api ithaca::render
    PRIVATE ithaca::3p_imgui SDL3::SDL3-static)
