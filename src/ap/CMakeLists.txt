# Protokol ap (jen s ITHACA_LIB_WITH_AP): pet komponent jadra bez I/O, transport (L1) a beh
# automatu nad siti; kazda komponenta ma vlastni cil.
# Zavislosti vedou jen dolu (docs/layers.json, docs/ap/design.md A1 a A11):
#
#   ithaca::ap_codec     prisne deterministicke CBOR, hex, UTF-8          <- core
#   ithaca::ap_events    katalog a koder udalosti logu                    <- core (log), ap_codec
#   ithaca::ap_secure    L2: Noise NK / NN, ramce, obaly, otisky, obaleni <- crypto, ap_codec, ap_events
#   ithaca::ap_identity  L4: seznam zarizeni, pravidla prijeti            <- ap_secure a vse pod nim
#   ithaca::ap_control   L5: ridici zpravy, automaty zarizeni a relay     <- ap_identity a vse pod nim
#   ithaca::ap_transport L1: Link, WebSocket pres TLS, HTTP, vlakno spojeni <- core, net, crypto
#   ithaca::ap_connection  ridici spojeni a relace nad siti                <- ap_control, ap_transport
#   ithaca::ap_profile   L6: profil zarizeni na disku                     <- io, ap_control, ap_transport
#   ithaca::ap_device    L6: fasada Device (profil + spojeni + relace)    <- ap_connection, ap_profile
#
# Prvnich pet komponent nema sokety, vlakna ani hodiny; sit a vlakno spojeni ma jen ap_transport
# (a nad nim ap_connection a ap_device), disk jen ap_profile. Stranky: docs/api/ap_*.md.
if(ITHACA_LIB_WITH_AP)
    # --- ap_codec ---------------------------------------------------------------------------
    add_library(ithaca_ap_codec STATIC
        codec/cbor.cpp
        codec/text.cpp)
    add_library(ithaca::ap_codec ALIAS ithaca_ap_codec)
    ithaca_target_defaults(ithaca_ap_codec)
    target_compile_features(ithaca_ap_codec PUBLIC cxx_std_20)
    target_link_libraries(ithaca_ap_codec PUBLIC ithaca::core)

    # --- ap_events --------------------------------------------------------------------------
    # event_catalog_table.inc a include/ithaca/ap/events/event_id.h generuje
    # tools/ap/generate_event_catalog.py z tests/fixtures/ap/log-events.json.
    add_library(ithaca_ap_events STATIC
        events/event.cpp)
    add_library(ithaca::ap_events ALIAS ithaca_ap_events)
    ithaca_target_defaults(ithaca_ap_events)
    target_compile_features(ithaca_ap_events PUBLIC cxx_std_20)
    target_link_libraries(ithaca_ap_events
        PUBLIC  ithaca::core
        PRIVATE ithaca::ap_codec)

    # --- ap_secure (L2) ---------------------------------------------------------------------
    add_library(ithaca_ap_secure STATIC
        secure/auth_frame.cpp
        secure/device_channel.cpp
        secure/fingerprint.cpp
        secure/frame.cpp
        secure/noise.cpp
        secure/pairing.cpp
        secure/random_source.cpp
        secure/relay_channel.cpp
        secure/seal.cpp
        secure/secret_wrap.cpp
        secure/signatures.cpp
        secure/types.cpp)
    add_library(ithaca::ap_secure ALIAS ithaca_ap_secure)
    ithaca_target_defaults(ithaca_ap_secure)
    target_compile_features(ithaca_ap_secure PUBLIC cxx_std_20)
    target_link_libraries(ithaca_ap_secure
        PUBLIC  ithaca::core ithaca::crypto
        PRIVATE ithaca::ap_codec ithaca::ap_events)

    # --- ap_identity (L4) -------------------------------------------------------------------
    add_library(ithaca_ap_identity STATIC
        identity/device_list.cpp
        identity/device_list_keeper.cpp)
    add_library(ithaca::ap_identity ALIAS ithaca_ap_identity)
    ithaca_target_defaults(ithaca_ap_identity)
    target_compile_features(ithaca_ap_identity PUBLIC cxx_std_20)
    target_link_libraries(ithaca_ap_identity
        PUBLIC  ithaca::core ithaca::crypto ithaca::ap_secure
        PRIVATE ithaca::ap_codec ithaca::ap_events)

    # --- ap_control (L5, ridici spojeni bez I/O) ---------------------------------------------
    add_library(ithaca_ap_control STATIC
        control/common.cpp
        control/control_client.cpp
        control/control_server.cpp
        control/device_session.cpp
        control/messages.cpp)
    add_library(ithaca::ap_control ALIAS ithaca_ap_control)
    ithaca_target_defaults(ithaca_ap_control)
    target_compile_features(ithaca_ap_control PUBLIC cxx_std_20)
    target_link_libraries(ithaca_ap_control
        PUBLIC  ithaca::core ithaca::crypto ithaca::ap_codec ithaca::ap_events ithaca::ap_secure
                ithaca::ap_identity)

    # --- ap_transport (L1): prvni sitovy kod protokolu ---------------------------------------
    # Port Link, klient WebSocketu pres TLS (vlastni, nad ithaca::net a TLS z ithaca::crypto), maly
    # klient HTTP, trubka v pameti a vlakno spojeni LinkRunner. Na vrstvach L2 - L5 nezavisi.
    add_library(ithaca_ap_transport STATIC
        transport/http_client.cpp
        transport/link_runner.cpp
        transport/memory_link.cpp
        transport/noise_datagram_link.cpp
        transport/proxy_auth.cpp
        transport/proxy_tunnel.cpp
        transport/relay_address.cpp
        transport/udp_link.cpp
        transport/secure_socket.cpp
        transport/websocket_codec.cpp
        transport/websocket_link.cpp)
    add_library(ithaca::ap_transport ALIAS ithaca_ap_transport)
    ithaca_target_defaults(ithaca_ap_transport)
    target_compile_features(ithaca_ap_transport PUBLIC cxx_std_20)
    target_link_libraries(ithaca_ap_transport
        PUBLIC  ithaca::core ithaca::crypto
        PRIVATE ithaca::net)
    target_include_directories(ithaca_ap_transport PRIVATE "${ITHACA_LIB_SOURCE_DIR}/3rd-party/kcp")
    # Cizi kod (KCP) jako vlastni objektovy cil bez nasich varovani: jako vlastnost zdroje by se /w potkalo
    # s /W4 cile (MSVC D9025 "overriding /W4 with /w"). Objekty se prilinkuji do ithaca_ap_transport.
    add_library(ithaca_3p_kcp OBJECT "${ITHACA_LIB_SOURCE_DIR}/3rd-party/kcp/ikcp.c")
    ithaca_3p_silence(ithaca_3p_kcp)
    set_target_properties(ithaca_3p_kcp PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON)
    target_link_libraries(ithaca_ap_transport PRIVATE ithaca_3p_kcp)
    if(WIN32)
        target_link_libraries(ithaca_ap_transport PRIVATE secur32)
    endif()

    # --- ap_connection: beh automatu L5 nad linkou L1 ----------------------------------------
    # Ridici spojeni (ControlConnection), relace nad datovou nohou (SessionConnection) a dotaz
    # `compat` - automaty bez I/O z ap_control obsluhovane vlaknem spojeni z ap_transport.
    add_library(ithaca_ap_connection STATIC
        connection/compat.cpp
        connection/control_connection.cpp
        connection/dns_pin.cpp
        connection/session_connection.cpp)
    add_library(ithaca::ap_connection ALIAS ithaca_ap_connection)
    ithaca_target_defaults(ithaca_ap_connection)
    target_compile_features(ithaca_ap_connection PUBLIC cxx_std_20)
    target_link_libraries(ithaca_ap_connection
        PUBLIC  ithaca::core ithaca::crypto ithaca::ap_control ithaca::ap_transport
        PRIVATE ithaca::ap_events ithaca::ap_codec ithaca::json)

    # --- ap_profile: profil zarizeni na disku -------------------------------------------------
    # Klice zarizeni (softwarove uloziste), nastaveni, ucet, seznam zarizeni a pripnuty klic sluzby
    # ve slozce profilu; atomicke zapisy, zamek proti druhemu procesu.
    add_library(ithaca_ap_profile STATIC
        profile/profile.cpp
        profile/system_info.cpp)
    add_library(ithaca::ap_profile ALIAS ithaca_ap_profile)
    ithaca_target_defaults(ithaca_ap_profile)
    target_compile_features(ithaca_ap_profile PUBLIC cxx_std_20)
    target_link_libraries(ithaca_ap_profile
        PUBLIC  ithaca::core ithaca::crypto ithaca::ap_secure ithaca::ap_identity ithaca::ap_control
                ithaca::ap_transport
        PRIVATE ithaca::io ithaca::ap_codec ithaca::json)
    if(WIN32)
        target_link_libraries(ithaca_ap_profile PRIVATE advapi32)   # GetUserNameW (system_info.cpp)
    endif()

    # --- ap_device (L6): fasada ---------------------------------------------------------------
    # Device: profil + ridici spojeni + relace za jednim objektem; vse se samo uklada do profilu.
    add_library(ithaca_ap_device STATIC
        device/device.cpp
        device/direct.cpp
        device/punch.cpp
        device/route_share.cpp)
    add_library(ithaca::ap_device ALIAS ithaca_ap_device)
    ithaca_target_defaults(ithaca_ap_device)
    target_compile_features(ithaca_ap_device PUBLIC cxx_std_20)
    target_link_libraries(ithaca_ap_device
        PUBLIC  ithaca::core ithaca::crypto ithaca::ap_secure ithaca::ap_identity ithaca::ap_control
                ithaca::ap_transport ithaca::ap_connection ithaca::ap_profile ithaca::net
        PRIVATE ithaca::ap_codec ithaca::crypto)

    # --- ap_testkit: pomucky testu nad ap_device (testkit/session_pair.h) ------------------------
    # Dvojice relaci v pameti (sessionPair) pro testy protokolu aplikace nad device::Session;
    # bez relay a bez site. Jen pro testy.
    add_library(ithaca_ap_testkit STATIC
        testkit/session_pair.cpp)
    add_library(ithaca::ap_testkit ALIAS ithaca_ap_testkit)
    ithaca_target_defaults(ithaca_ap_testkit)
    target_compile_features(ithaca_ap_testkit PUBLIC cxx_std_20)
    target_link_libraries(ithaca_ap_testkit
        PUBLIC  ithaca::core ithaca::ap_device ithaca::ap_connection ithaca::ap_control
        PRIVATE ithaca::crypto ithaca::ap_secure ithaca::ap_identity ithaca::ap_transport)

    # --- ap_local_web (L6): mistni webove rozhrani bez protokolu a bez SSH --------------------------
    # Server HTTP jen na 127.0.0.1, ochrana pozadavku (token, Host, Origin, Sec-Fetch-Site, CSP, heslo),
    # proud udalosti; sluzbu (UiBackend) a stranku dava aplikace.
    add_library(ithaca_ap_local_web STATIC
        local_ui/http_server.cpp
        local_ui/local_ui.cpp)
    add_library(ithaca::ap_local_web ALIAS ithaca_ap_local_web)
    ithaca_target_defaults(ithaca_ap_local_web)
    target_compile_features(ithaca_ap_local_web PUBLIC cxx_std_20)
    target_link_libraries(ithaca_ap_local_web
        PUBLIC  ithaca::core
        PRIVATE ithaca::net ithaca::crypto ithaca::io ithaca::json)

    # --- ap_c: ploche C API a sdilena knihovna `ap` ---------------------------------------
    # Jediny sdileny cil knihovny (ap.dll / libap.so / libap.dylib); nad nim stoji balicek
    # Pythonu python/ithaca/ap (cffi). Exportuji se jen funkce z include/ithaca/ap/ap_c.h:
    #   Windows  - __declspec(dllexport) z makra AP_API (zadny soubor .def),
    #   Linux    - skryta viditelnost, --exclude-libs,ALL a seznam exportu linkeru (jen ap_*),
    #   macOS    - skryta viditelnost + seznam exportu "_ap_*".
    # Staticke cile jsou prelozene jako kod nezavisly na umisteni (ITHACA_LIB_POSITION_INDEPENDENT_CODE).
    # Zdroje C API jsou objektova knihovna `ithaca_ap_c`: aplikace nad knihovnou si z ni muze
    # postavit vlastni sdilenou knihovnu s dalsimi funkcemi (ap_c_extension.h).
    add_library(ithaca_ap_c OBJECT
        c_api/ap_c.cpp
        c_api/ap_c_connection.cpp
        c_api/ap_c_device.cpp
        c_api/ap_c_primitives.cpp
        c_api/json_values.cpp)
    add_library(ithaca::ap_c ALIAS ithaca_ap_c)
    ithaca_target_defaults(ithaca_ap_c)
    target_compile_features(ithaca_ap_c PUBLIC cxx_std_20)
    target_compile_definitions(ithaca_ap_c PUBLIC AP_BUILDING_SHARED)
    target_include_directories(ithaca_ap_c PUBLIC "${ITHACA_LIB_SOURCE_DIR}/include")
    set_target_properties(ithaca_ap_c PROPERTIES
        C_VISIBILITY_PRESET hidden
        CXX_VISIBILITY_PRESET hidden
        VISIBILITY_INLINES_HIDDEN ON)
    target_link_libraries(ithaca_ap_c
        PUBLIC ithaca::ap_device ithaca::ap_profile ithaca::ap_connection ithaca::ap_transport
               ithaca::ap_control ithaca::ap_identity
               ithaca::ap_secure ithaca::ap_events ithaca::ap_codec ithaca::crypto ithaca::io ithaca::core ithaca::json)

    # Doplnky S19 body 17-20: uloziste OS, soukroma slozka, pin z DNS TXT (src/crypto/platform).
    target_sources(ithaca_ap_c PRIVATE c_api/ap_c_platform.cpp)
    target_link_libraries(ithaca_ap_c PUBLIC ithaca::crypto_platform ithaca::io)

    add_library(ithaca_ap_shared SHARED)
    add_library(ithaca::ap_shared ALIAS ithaca_ap_shared)
    ithaca_target_defaults(ithaca_ap_shared)
    target_include_directories(ithaca_ap_shared PUBLIC "${ITHACA_LIB_SOURCE_DIR}/include")
    set_target_properties(ithaca_ap_shared PROPERTIES
        OUTPUT_NAME ap
        # Jedno misto pro vsechny generatory: testy Pythonu knihovnu hledaji tady.
        RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/ap"
        LIBRARY_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/ap"
        ARCHIVE_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/ap")
    # Objekty primo pripojenych objektovych knihoven jdou do knihovny prave jednou (CMake >= 3.12).
    target_link_libraries(ithaca_ap_shared PRIVATE ithaca_ap_c)
    if(APPLE)
        target_link_options(ithaca_ap_shared PRIVATE "LINKER:-exported_symbol,_ap_*")
    elseif(UNIX)
        # Seznam exportu pro linker: ven jdou jen ap_* (i slabe symboly sablon std zustanou uvnitr).
        set(_ap_exports "${CMAKE_CURRENT_BINARY_DIR}/ap_exports.map")
        file(WRITE "${_ap_exports}" "{ global: ap_*; local: *; };\n")
        target_link_options(ithaca_ap_shared PRIVATE
            "LINKER:--exclude-libs,ALL" "LINKER:--version-script=${_ap_exports}")
        set_property(TARGET ithaca_ap_shared APPEND PROPERTY LINK_DEPENDS "${_ap_exports}")
    endif()

    # Instalace sdilene knihovny a hlavicky C API: cmake --install <build> --component ap
    # (mimo vychozi instalaci, aby se nepridavala do instalace aplikace nad knihovnou).
    include(GNUInstallDirs)
    install(TARGETS ithaca_ap_shared EXCLUDE_FROM_ALL COMPONENT ap
        RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}"
        LIBRARY DESTINATION "${CMAKE_INSTALL_LIBDIR}"
        ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}")
    install(FILES "${ITHACA_LIB_SOURCE_DIR}/include/ithaca/ap/ap_c.h" EXCLUDE_FROM_ALL COMPONENT ap
        DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}/ithaca/ap")
    install(FILES "${ITHACA_LIB_SOURCE_DIR}/include/ithaca/core/c_buffer.h" EXCLUDE_FROM_ALL COMPONENT ap
        DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}/ithaca/core")
endif()
