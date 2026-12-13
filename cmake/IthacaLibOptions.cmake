# Volby prekladu knihovny ithaca-lib (docs/architecture.md, kap. 1.2).
#
# Aplikace je nastavi pred add_subdirectory(), napr.  set(ITHACA_LIB_WITH_AUDIO OFF)
# S GUI=OFF AUDIO=OFF MIDI=OFF se neprekladaji SDL3, ImGui, glad, miniaudio ani RtMidi
# (rychle sestaveni pro CLI a testy).

option(ITHACA_LIB_WITH_GUI    "Okno, widgety a render (SDL3, ImGui, OpenGL 3.3)" ON)
option(ITHACA_LIB_WITH_AUDIO  "Zvukovy adapter (miniaudio)" ON)
option(ITHACA_LIB_WITH_MIDI   "MIDI adapter (RtMidi)" ON)
option(ITHACA_LIB_WITH_VIEW3D "3D viewport a stereo mockup (vyzaduje GUI)" ON)
# Protokol apssh (docs/apssh/design.md): komponenta crypto a jeji cizi knihovna mbedTLS; dalsi
# vrstvy protokolu pribudou pod stejnou volbou. Vychozi OFF - kdo protokol nepouziva, nic nepreklada.
# Sestaveni pro relay (Linux): WITH_APSSH=ON a GUI, AUDIO, MIDI, VIEW3D na OFF.
option(ITHACA_LIB_WITH_APSSH  "Protokol apssh: kryptografie (mbedTLS) a vrstvy protokolu" OFF)

# Testy knihovny se ve vychozim stavu stavi jen kdyz je knihovna korenovy projekt.
option(ITHACA_LIB_BUILD_TESTS "Stavet testy knihovny (doctest, CTest)" ${PROJECT_IS_TOP_LEVEL})

# 3D viewport kresli do okna, bez GUI nema smysl. Volbu jen vypneme (ne chyba), aby
# aplikaci bez okna stacilo nastavit ITHACA_LIB_WITH_GUI=OFF.
if(ITHACA_LIB_WITH_VIEW3D AND NOT ITHACA_LIB_WITH_GUI)
    message(STATUS "ithaca-lib: ITHACA_LIB_WITH_VIEW3D vyzaduje ITHACA_LIB_WITH_GUI; 3D se vypina.")
    set(ITHACA_LIB_WITH_VIEW3D OFF)
endif()
