# Ukazka apssh-probe: zkouska ziveho relay z prikazove radky (compat, ridici spojeni noveho
# zarizeni, handshake a hello) - cely zasobnik knihovny: sokety, TLS s overenim certifikatu
# ulozistem systemu, WebSocket, obal relay. Adresa relay se zadava na radce; do repozitare nepatri.
# Program vznikne v build/examples/apssh-probe/. Jen s ITHACA_LIB_WITH_APSSH.
if(ITHACA_LIB_WITH_APSSH)
    ithaca_add_executable(apssh-probe SOURCES main.cpp DEPS ithaca::apssh_connection)
endif()
