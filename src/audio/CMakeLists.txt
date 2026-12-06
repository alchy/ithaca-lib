# Zvuk: port (ithaca::audio_port, hlavickovy, vzdy) a adapter nad miniaudio (ithaca::audio,
# jen s ITHACA_LIB_WITH_AUDIO). Viz docs/architecture.md kap. 4 a docs/api/audio.md.

# --- Port: ciste hlavicky bez ciziho kodu (audio_backend.h, audio_capture.h, fake_audio.h) ---
add_library(ithaca_audio_port INTERFACE)
add_library(ithaca::audio_port ALIAS ithaca_audio_port)
target_include_directories(ithaca_audio_port INTERFACE "${ITHACA_LIB_SOURCE_DIR}/include")
target_compile_features(ithaca_audio_port INTERFACE cxx_std_20)

# --- Adapter: C vrstva hw_audio.h + C++ obal a tovarny --------------------------------------
if(ITHACA_LIB_WITH_AUDIO)
    add_library(ithaca_audio STATIC
        hw_audio_miniaudio.c       # jediny soubor, ktery vklada miniaudio.h (i s implementaci)
        hw_audio_output.cpp
        hw_audio_capture.cpp)
    add_library(ithaca::audio ALIAS ithaca_audio)
    target_link_libraries(ithaca_audio
        PUBLIC  ithaca::audio_port
        PRIVATE ithaca::3p_miniaudio)
    ithaca_target_defaults(ithaca_audio)
endif()
