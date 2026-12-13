# Radkovy program apssh: cely prubeh zarizeni proti skutecnemu relay nad fasadou ithaca::apssh_device
# (profil na disku, registrace, pridani zarizeni, seznam, spojeni s merenim, naslouchani).
# Program vznikne v build/examples/apssh/. Jen s ITHACA_LIB_WITH_APSSH. Pouziti: main.cpp, docs/api/apssh_device.md.
if(ITHACA_LIB_WITH_APSSH)
    ithaca_add_executable(apssh SOURCES main.cpp DEPS ithaca::apssh_device)
endif()
