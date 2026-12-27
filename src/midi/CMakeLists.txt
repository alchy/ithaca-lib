# MIDI: port (ithaca::midi_port, hlavickovy, vzdy) a adapter nad RtMidi (ithaca::midi,
# jen s ITHACA_LIB_WITH_MIDI). Viz docs/architecture.md kap. 4 a docs/api/midi.md.

# --- Port: ciste hlavicky bez ciziho kodu (udalost, rozbor, fronta, jmena portu, rozhrani) ---
add_library(ithaca_midi_port INTERFACE)
add_library(ithaca::midi_port ALIAS ithaca_midi_port)
target_include_directories(ithaca_midi_port INTERFACE "${ITHACA_LIB_SOURCE_DIR}/include")
target_compile_features(ithaca_midi_port INTERFACE cxx_std_20)

# --- Adapter: C vrstva hw_midi.h + C++ obal a tovarna ---------------------------------------
if(ITHACA_LIB_WITH_MIDI)
    add_library(ithaca_midi STATIC
        hw_midi_rtmidi.cpp         # jediny soubor, ktery vklada RtMidi.h
        hw_midi_input.cpp)
    add_library(ithaca::midi ALIAS ithaca_midi)
    target_link_libraries(ithaca_midi
        PUBLIC  ithaca::midi_port
        PRIVATE ithaca::3p_rtmidi)
    if(APPLE)
        find_package(Threads REQUIRED)
        target_link_libraries(ithaca_midi PRIVATE "-framework CoreFoundation" Threads::Threads)
    endif()
    ithaca_target_defaults(ithaca_midi)
endif()
