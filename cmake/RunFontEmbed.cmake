# Prenosne generovani zabudovaneho pisma (.inl) nastrojem ImGui binary_to_compressed_c.
# Spousti se pri prekladu jako skript CMake (-P):
#   cmake -DCMD=<nastroj> -DTTF=<soubor.ttf> -DSYMBOL=<jmeno> -DOUT=<vystup.inl> -P RunFontEmbed.cmake
# Misto presmerovani shellu ">" pouziva execute_process(... OUTPUT_FILE), takze funguje spolehlive
# na macOS, Linuxu i Windows (cmd.exe, MSBuild, Ninja) i pri krizovem prekladu.

foreach(_var CMD TTF SYMBOL OUT)
    if(NOT DEFINED ${_var} OR "${${_var}}" STREQUAL "")
        message(FATAL_ERROR "RunFontEmbed.cmake: chybi povinna promenna ${_var}")
    endif()
endforeach()

get_filename_component(_out_dir "${OUT}" DIRECTORY)
if(_out_dir)
    file(MAKE_DIRECTORY "${_out_dir}")
endif()

execute_process(
    COMMAND "${CMD}" "${TTF}" "${SYMBOL}"
    RESULT_VARIABLE _rc
    OUTPUT_FILE "${OUT}"
    ERROR_VARIABLE _err)

if(NOT _rc EQUAL 0)
    file(REMOVE "${OUT}")
    message(FATAL_ERROR "RunFontEmbed.cmake: '${CMD}' selhal (kod ${_rc}) pro '${TTF}' -> '${OUT}'.\n${_err}")
endif()
