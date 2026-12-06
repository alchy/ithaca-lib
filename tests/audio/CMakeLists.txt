# Testy zvuku. Vsechna jmena zacinaji "test_audio_", takze jdou spustit najednou: ctest -R audio
#
#   bez zarizeni (i s ITHACA_LIB_WITH_AUDIO=OFF): port a falesne adaptery, priklad
#   s adapterem:  chovani bez zarizeni, hlavicka v cistem C, vychozi vystup (jen ticho)

find_package(Threads REQUIRED)

# --- Port (hlavickovy, bez ciziho kodu) ------------------------------------------------------
ithaca_add_test(test_audio_port test_port.cpp ithaca::audio_port)

# Priklad ze stranky docs/api/audio.md - preklada se a bezi jako test.
ithaca_add_test(test_audio_docs_example "${CMAKE_CURRENT_SOURCE_DIR}/../docs/example_audio.cpp" ithaca::audio_port)

# --- Adapter nad miniaudio -------------------------------------------------------------------
if(ITHACA_LIB_WITH_AUDIO)
    ithaca_add_test(test_audio_adapter test_adapter.cpp ithaca::audio)

    # Hlavicka C vrstvy se musi prelozit prekladacem C (C11).
    add_executable(test_audio_hw_c test_hw_audio_c.c)
    ithaca_target_defaults(test_audio_hw_c)
    target_link_libraries(test_audio_hw_c PRIVATE ithaca::audio)
    add_test(NAME test_audio_hw_c COMMAND test_audio_hw_c)
    set_tests_properties(test_audio_hw_c PROPERTIES TIMEOUT 60)

    # Test se skutecnym vystupem ma vlastni main(): bez zvukoveho zarizeni skonci kodem 77
    # a CTest ho oznaci jako preskoceny. Prehrava jen ticho.
    add_executable(test_audio_device test_device.cpp)
    ithaca_target_defaults(test_audio_device)
    target_link_libraries(test_audio_device PRIVATE ithaca::audio ithaca::3p_doctest Threads::Threads)
    add_test(NAME test_audio_device COMMAND test_audio_device)
    # Test otevira skutecne zarizeni: nepoustet soubezne s jinym testem, ktery dela totez.
    set_tests_properties(test_audio_device PROPERTIES TIMEOUT 120 SKIP_RETURN_CODE 77 RUN_SERIAL TRUE)
endif()
