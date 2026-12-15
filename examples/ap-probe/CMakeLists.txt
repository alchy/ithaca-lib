# Ukazka ap-probe: zkouska ziveho relay z prikazove radky (compat, ridici spojeni noveho
# zarizeni, handshake a hello) - cely zasobnik knihovny: sokety, TLS s overenim certifikatu
# ulozistem systemu, WebSocket, obal relay. Adresa relay se zadava na radce; do repozitare nepatri.
# Program vznikne v build/examples/ap-probe/. Jen s ITHACA_LIB_WITH_AP.
if(ITHACA_LIB_WITH_AP)
    ithaca_add_executable(ap-probe SOURCES main.cpp DEPS ithaca::ap_connection)
endif()
