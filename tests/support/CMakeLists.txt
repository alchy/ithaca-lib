# Spolecny main() pro testy v doctestu: cil ithaca::test_main (STATIC).
# Implementace doctestu se tak preklada jednou, ne v kazdem testu znovu.
add_library(ithaca_test_main STATIC EXCLUDE_FROM_ALL doctest_main.cpp)
add_library(ithaca::test_main ALIAS ithaca_test_main)
target_link_libraries(ithaca_test_main PUBLIC ithaca::3p_doctest)
ithaca_target_defaults(ithaca_test_main)
