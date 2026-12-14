# Testy ithaca::osauth (jen s ITHACA_LIB_WITH_APSSH). Skutecne heslo uctu se v testech NIKDY
# nepouziva a adapter systemu se s heslem nevola (kazdy pokus by se pocital do zamykani uctu):
# zkousi se jen ucet procesu, prazdne heslo (odmita se driv, nez se systemu zepta) a testovaci overovac.
if(ITHACA_LIB_WITH_APSSH)
    ithaca_add_tests(osauth "${CMAKE_CURRENT_SOURCE_DIR}" ithaca::osauth)
    ithaca_add_test(test_osauth_example "${CMAKE_CURRENT_SOURCE_DIR}/example_osauth.cpp" ithaca::osauth)
endif()
