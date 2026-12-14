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
# Vrstva L3 protokolu apssh: SSH nad relaci mezi zarizenimi (exec, pozdeji shell a sftp). Potrebuje
# libssh (LGPL-2.1), ktera se linkuje staticky do programu apssh a do sdilene knihovny apssh
# a sdili s komponentou crypto jednu kopii mbedTLS (co z licence plyne: docs/api/third_party.md).
# Vychozi OFF - relay ani aplikace bez vzdaleneho pristupu libssh nepotrebuji a nestavi ji.
option(ITHACA_LIB_WITH_APSSH_SSH "Vrstva L3 apssh: SSH nad relaci (libssh jako sdilena knihovna, LGPL-2.1)" OFF)
if(ITHACA_LIB_WITH_APSSH_SSH AND NOT ITHACA_LIB_WITH_APSSH)
    message(STATUS "ithaca-lib: ITHACA_LIB_WITH_APSSH_SSH vyzaduje ITHACA_LIB_WITH_APSSH; SSH se vypina.")
    set(ITHACA_LIB_WITH_APSSH_SSH OFF)
endif()

# Kod nezavisly na umisteni (-fPIC) pro vsechny cile knihovny vcetne cizich: staticke knihovny pak
# jdou prilinkovat do sdilene knihovny (.so / .dylib; napr. modul pro Python pres cffi). Na Windows
# volba nic nemeni. Plati jen pro adresar knihovny a nize (promenna CMake ma platnost adresare),
# aplikaci nad knihovnou neovlivni; kdo si CMAKE_POSITION_INDEPENDENT_CODE nastavil sam, toho
# hodnota zustava.
option(ITHACA_LIB_POSITION_INDEPENDENT_CODE "Prekladat cile knihovny jako kod nezavisly na umisteni (-fPIC)" ON)
if(ITHACA_LIB_POSITION_INDEPENDENT_CODE AND NOT DEFINED CMAKE_POSITION_INDEPENDENT_CODE)
    set(CMAKE_POSITION_INDEPENDENT_CODE ON)
endif()

# Testy knihovny se ve vychozim stavu stavi jen kdyz je knihovna korenovy projekt.
option(ITHACA_LIB_BUILD_TESTS "Stavet testy knihovny (doctest, CTest)" ${PROJECT_IS_TOP_LEVEL})

# 3D viewport kresli do okna, bez GUI nema smysl. Volbu jen vypneme (ne chyba), aby
# aplikaci bez okna stacilo nastavit ITHACA_LIB_WITH_GUI=OFF.
if(ITHACA_LIB_WITH_VIEW3D AND NOT ITHACA_LIB_WITH_GUI)
    message(STATUS "ithaca-lib: ITHACA_LIB_WITH_VIEW3D vyzaduje ITHACA_LIB_WITH_GUI; 3D se vypina.")
    set(ITHACA_LIB_WITH_VIEW3D OFF)
endif()
