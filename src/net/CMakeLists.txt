# Cil ithaca::net (STATIC, jen s ITHACA_LIB_WITH_AP): sokety TCP nad Winsock a BSD sokety -
# spojeni podle jmena, neblokujici cteni a zapis, cekani s budikem, naslouchani, mereni cesty. Viz docs/api/net.md.
if(ITHACA_LIB_WITH_AP)
    add_library(ithaca_net STATIC
        punch.cpp
        route.cpp
        socket.cpp
        system_proxy.cpp)
    add_library(ithaca::net ALIAS ithaca_net)

    ithaca_target_defaults(ithaca_net)
    target_compile_features(ithaca_net PUBLIC cxx_std_20)
    target_link_libraries(ithaca_net PUBLIC ithaca::core)
    if(WIN32)
        target_link_libraries(ithaca_net PUBLIC ws2_32 iphlpapi winhttp bcrypt)
    endif()
endif()
