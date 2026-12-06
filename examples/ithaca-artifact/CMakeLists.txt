# Nastroj prikazove radky ithaca-artifact (dump / header / verify normalizovaneho souboru).
# Tenky obal nad ithaca::artifact::runCli; program vznikne v build/examples/ithaca-artifact/.
add_executable(ithaca-artifact main.cpp)
ithaca_target_defaults(ithaca-artifact)
target_link_libraries(ithaca-artifact PRIVATE ithaca::artifact)
