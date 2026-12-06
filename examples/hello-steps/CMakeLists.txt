# Ukazka hello-steps: dva moduly kroku workflow spojene jen artefaktem. Sluzba prvniho kroku pocita
# na pozadi a prubezne zapisuje vystup, druhy krok zmenu sleduje a prepocitava. Spousti se z
# prikazove radky, vypisuje do konzole; program vznikne v build/examples/hello-steps/.
add_executable(hello-steps main.cpp count_step.cpp report_step.cpp)
ithaca_target_defaults(hello-steps)
target_link_libraries(hello-steps PRIVATE ithaca::workflow)

# Ukazka je zaroven test (zivy beh a krok z prikazove radky): viz tests/workflow/CMakeLists.txt.
