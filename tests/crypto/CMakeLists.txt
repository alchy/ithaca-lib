# Testy komponenty crypto (cil ithaca::crypto): kazdy test_*.cpp -> ctest test_crypto_<x>.
# Zname vektory z RFC a NIST, negativni pripady; na disk pise jen test_crypto_system_trust (docasna
# slozka v TMPDIR, na Linuxu a Androidu).
if(ITHACA_LIB_WITH_AP)
    ithaca_add_tests(crypto "${CMAKE_CURRENT_SOURCE_DIR}" ithaca::crypto)

    # Prekladany priklad ze stranky docs/api/crypto.md.
    ithaca_add_test(test_crypto_example "${CMAKE_CURRENT_SOURCE_DIR}/example_crypto.cpp" ithaca::crypto)
endif()
