# Testy MIDI. Vsechna jmena zacinaji "test_midi_", takze jdou spustit najednou: ctest -R midi
#
#   bez ovladace (i s ITHACA_LIB_WITH_MIDI=OFF): fronta, rozbor a maska, falesny adapter, priklad
#   s adapterem:  chovani bez zarizeni, hlavicka v cistem C, smycka pres virtualni port

find_package(Threads REQUIRED)

# --- Port (hlavickovy, bez ciziho kodu) ------------------------------------------------------
ithaca_add_test(test_midi_queue   test_queue.cpp   ithaca::midi_port Threads::Threads)
ithaca_add_test(test_midi_channel test_channel.cpp ithaca::midi_port)
ithaca_add_test(test_midi_fake    test_fake.cpp    ithaca::midi_port Threads::Threads)

# Priklad ze stranky docs/api/midi.md - preklada se a bezi jako test.
ithaca_add_test(test_midi_docs_example "${CMAKE_CURRENT_SOURCE_DIR}/../docs/example_midi.cpp" ithaca::midi_port)

# --- Adapter nad RtMidi ----------------------------------------------------------------------
if(ITHACA_LIB_WITH_MIDI)
    ithaca_add_test(test_midi_adapter test_adapter.cpp ithaca::midi)

    # Hlavicka C vrstvy se musi prelozit prekladacem C (C11).
    add_executable(test_midi_hw_c test_hw_midi_c.c)
    ithaca_target_defaults(test_midi_hw_c)
    target_link_libraries(test_midi_hw_c PRIVATE ithaca::midi)
    add_test(NAME test_midi_hw_c COMMAND test_midi_hw_c)
    set_tests_properties(test_midi_hw_c PROPERTIES TIMEOUT 60)

    # Test se skutecnym ovladacem ma vlastni main(): bez ovladace nebo bez virtualnich portu
    # skonci kodem 77 a CTest ho oznaci jako preskoceny. RtMidi se linkuje primo jen kvuli
    # odesilani zprav z testu (knihovna MIDI vystup nema).
    add_executable(test_midi_device test_device.cpp)
    ithaca_target_defaults(test_midi_device)
    target_link_libraries(test_midi_device PRIVATE
        ithaca::midi ithaca::3p_doctest ithaca::3p_rtmidi Threads::Threads)
    add_test(NAME test_midi_device COMMAND test_midi_device)
    # Test vytvari a rusi porty viditelne v celem systemu: nepoustet soubezne s testy, ktere
    # porty vycitaji (jinak by se jim seznam menil pod rukama).
    set_tests_properties(test_midi_device PROPERTIES TIMEOUT 60 SKIP_RETURN_CODE 77 RUN_SERIAL TRUE)
endif()
