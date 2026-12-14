# Radkovy program apssh: cely prubeh zarizeni proti skutecnemu relay nad fasadou ithaca::apssh_device
# (profil na disku, registrace, pridani zarizeni, seznam, spojeni s merenim, naslouchani).
# Program vznikne v build/examples/apssh/. Jen s ITHACA_LIB_WITH_APSSH. Pouziti: main.cpp, docs/api/apssh_device.md.
if(ITHACA_LIB_WITH_APSSH)
    # apssh_local_ui = prikaz `apssh gui` (stranka je vlozena v programu, zadny soubor vedle nej).
    ithaca_add_executable(apssh SOURCES main.cpp console.cpp DEPS ithaca::apssh_chat ithaca::apssh_device ithaca::apssh_local_ui ithaca::apssh_transport ithaca::net)
    if(WIN32)
        target_link_libraries(apssh PRIVATE shell32)   # ShellExecuteW (otevreni prohlizece)
    endif()
    if(ITHACA_LIB_WITH_APSSH_SSH)
        # Prikazy exec a listen --allow-exec (SSH nad relaci). libssh je staticky uvnitr programu
        # (jeden soubor, zadna dalsi knihovna vedle nej).
        target_compile_definitions(apssh PRIVATE ITHACA_APSSH_WITH_SSH)
        target_link_libraries(apssh PRIVATE ithaca::apssh_access ithaca::apssh_ssh)
        # Text licence libssh (LGPL-2.1) vedle programu - siri se spolu s nim (docs/api/third_party.md).
        add_custom_command(TARGET apssh POST_BUILD
            COMMAND "${CMAKE_COMMAND}" -E copy_if_different
                    "${ITHACA_LIB_SOURCE_DIR}/3rd-party/libssh/COPYING" "$<TARGET_FILE_DIR:apssh>/LICENSE-libssh.txt"
            VERBATIM)
    endif()
endif()
