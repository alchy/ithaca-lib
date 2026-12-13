# Radkovy program apssh: cely prubeh zarizeni proti skutecnemu relay nad fasadou ithaca::apssh_device
# (profil na disku, registrace, pridani zarizeni, seznam, spojeni s merenim, naslouchani).
# Program vznikne v build/examples/apssh/. Jen s ITHACA_LIB_WITH_APSSH. Pouziti: main.cpp, docs/api/apssh_device.md.
if(ITHACA_LIB_WITH_APSSH)
    ithaca_add_executable(apssh SOURCES main.cpp DEPS ithaca::apssh_device)
    if(ITHACA_LIB_WITH_APSSH_SSH)
        # Prikazy exec a listen --allow-exec (SSH nad relaci). Sdilena knihovna libssh lezi vedle
        # programu: Windows ji tam hleda sam, jinde ji najde RPATH.
        target_compile_definitions(apssh PRIVATE ITHACA_APSSH_WITH_SSH)
        target_link_libraries(apssh PRIVATE ithaca::apssh_access ithaca::apssh_ssh)
        if(WIN32)
            add_custom_command(TARGET apssh POST_BUILD
                COMMAND "${CMAKE_COMMAND}" -E copy_if_different $<TARGET_FILE:ithaca_3p_libssh> $<TARGET_FILE_DIR:apssh>
                VERBATIM)
        endif()
    endif()
endif()
