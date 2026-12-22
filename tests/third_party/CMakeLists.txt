# Smoke testy cizich knihoven: dukaz, ze se kopie v 3rd-party/ na tomto stroji prelozi,
# slinkuji a zakladni volani funguji. Netestuji knihovny do hloubky.

ithaca_add_test(test_third_party_json      test_json.cpp      ithaca::json)
ithaca_add_test(test_third_party_pocketfft test_pocketfft.cpp ithaca::pocketfft)
ithaca_add_test(test_third_party_eigen     test_eigen.cpp     ithaca::eigen)
ithaca_add_test(test_third_party_stb       test_stb.cpp       ithaca::3p_stb)

if(ITHACA_LIB_WITH_AP)
    # Konfigurace mbedTLS (src/crypto/mbedtls/ithaca_mbedtls_config.h): uloziste klicu PSA bez pevneho stropu.
    ithaca_add_test(test_third_party_mbedtls_key_store test_mbedtls_key_store.cpp ithaca::3p_mbedtls)
endif()

if(ITHACA_LIB_WITH_AUDIO)
    ithaca_add_test(test_third_party_miniaudio test_miniaudio.cpp ithaca::3p_miniaudio)
endif()

if(ITHACA_LIB_WITH_MIDI)
    ithaca_add_test(test_third_party_rtmidi test_rtmidi.cpp ithaca::3p_rtmidi)
endif()

if(ITHACA_LIB_WITH_GUI)
    # Test s oknem ma vlastni main(): bez displeje skonci kodem 77 a CTest ho oznaci
    # jako preskoceny (Skipped), ne jako chybu.
    add_executable(test_third_party_gui_window test_gui_window.cpp)
    ithaca_target_defaults(test_third_party_gui_window)
    target_link_libraries(test_third_party_gui_window PRIVATE
        ithaca::3p_doctest ithaca::3p_imgui ithaca::3p_glad SDL3::SDL3-static)
    target_compile_definitions(test_third_party_gui_window PRIVATE
        ITHACA_TEST_FONTS_DIR="${ITHACA_LIB_3RD_PARTY_DIR}/fonts")
    add_test(NAME test_third_party_gui_window COMMAND test_third_party_gui_window)
    set_tests_properties(test_third_party_gui_window PROPERTIES TIMEOUT 60 SKIP_RETURN_CODE 77)
endif()
