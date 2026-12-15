# Protokol apssh (jen s ITHACA_LIB_WITH_APSSH): pet komponent jadra bez I/O, transport (L1) a beh
# automatu nad siti; kazda komponenta ma vlastni cil.
# Zavislosti vedou jen dolu (docs/layers.json, docs/apssh/design.md A1 a A11):
#
#   ithaca::apssh_codec     prisne deterministicke CBOR, hex, UTF-8          <- core
#   ithaca::apssh_events    katalog a koder udalosti logu                    <- core (log), apssh_codec
#   ithaca::apssh_secure    L2: Noise NK / NN, ramce, obaly, otisky, obaleni <- crypto, apssh_codec, apssh_events
#   ithaca::apssh_identity  L4: seznam zarizeni, pravidla prijeti            <- apssh_secure a vse pod nim
#   ithaca::apssh_control   L5: ridici zpravy, automaty zarizeni a relay     <- apssh_identity a vse pod nim
#   ithaca::apssh_transport L1: Link, WebSocket pres TLS, HTTP, vlakno spojeni <- core, net, crypto
#   ithaca::apssh_connection  ridici spojeni a relace nad siti                <- apssh_control, apssh_transport
#   ithaca::apssh_profile   L6: profil zarizeni na disku                     <- io, apssh_control, apssh_transport
#   ithaca::apssh_device    L6: fasada Device (profil + spojeni + relace)    <- apssh_connection, apssh_profile
#
# Prvnich pet komponent nema sokety, vlakna ani hodiny; sit a vlakno spojeni ma jen apssh_transport
# (a nad nim apssh_connection a apssh_device), disk jen apssh_profile. Stranky: docs/api/apssh_*.md.
if(ITHACA_LIB_WITH_APSSH)
    # --- apssh_codec ---------------------------------------------------------------------------
    add_library(ithaca_apssh_codec STATIC
        codec/cbor.cpp
        codec/text.cpp)
    add_library(ithaca::apssh_codec ALIAS ithaca_apssh_codec)
    ithaca_target_defaults(ithaca_apssh_codec)
    target_compile_features(ithaca_apssh_codec PUBLIC cxx_std_20)
    target_link_libraries(ithaca_apssh_codec PUBLIC ithaca::core)

    # --- apssh_events --------------------------------------------------------------------------
    # event_catalog_table.inc a include/ithaca/apssh/events/event_id.h generuje
    # tools/apssh/generate_event_catalog.py z tests/fixtures/apssh/log-events.json.
    add_library(ithaca_apssh_events STATIC
        events/event.cpp)
    add_library(ithaca::apssh_events ALIAS ithaca_apssh_events)
    ithaca_target_defaults(ithaca_apssh_events)
    target_compile_features(ithaca_apssh_events PUBLIC cxx_std_20)
    target_link_libraries(ithaca_apssh_events
        PUBLIC  ithaca::core
        PRIVATE ithaca::apssh_codec)

    # --- apssh_secure (L2) ---------------------------------------------------------------------
    add_library(ithaca_apssh_secure STATIC
        secure/auth_frame.cpp
        secure/device_channel.cpp
        secure/fingerprint.cpp
        secure/frame.cpp
        secure/noise.cpp
        secure/random_source.cpp
        secure/relay_channel.cpp
        secure/secret_wrap.cpp
        secure/signatures.cpp
        secure/types.cpp)
    add_library(ithaca::apssh_secure ALIAS ithaca_apssh_secure)
    ithaca_target_defaults(ithaca_apssh_secure)
    target_compile_features(ithaca_apssh_secure PUBLIC cxx_std_20)
    target_link_libraries(ithaca_apssh_secure
        PUBLIC  ithaca::core ithaca::crypto
        PRIVATE ithaca::apssh_codec ithaca::apssh_events)

    # --- apssh_identity (L4) -------------------------------------------------------------------
    add_library(ithaca_apssh_identity STATIC
        identity/device_list.cpp
        identity/device_list_keeper.cpp)
    add_library(ithaca::apssh_identity ALIAS ithaca_apssh_identity)
    ithaca_target_defaults(ithaca_apssh_identity)
    target_compile_features(ithaca_apssh_identity PUBLIC cxx_std_20)
    target_link_libraries(ithaca_apssh_identity
        PUBLIC  ithaca::core ithaca::crypto ithaca::apssh_secure
        PRIVATE ithaca::apssh_codec ithaca::apssh_events)

    # --- apssh_control (L5, ridici spojeni bez I/O) ---------------------------------------------
    add_library(ithaca_apssh_control STATIC
        control/common.cpp
        control/control_client.cpp
        control/control_server.cpp
        control/device_session.cpp
        control/messages.cpp)
    add_library(ithaca::apssh_control ALIAS ithaca_apssh_control)
    ithaca_target_defaults(ithaca_apssh_control)
    target_compile_features(ithaca_apssh_control PUBLIC cxx_std_20)
    target_link_libraries(ithaca_apssh_control
        PUBLIC  ithaca::core ithaca::crypto ithaca::apssh_codec ithaca::apssh_events ithaca::apssh_secure
                ithaca::apssh_identity)

    # --- apssh_transport (L1): prvni sitovy kod protokolu ---------------------------------------
    # Port Link, klient WebSocketu pres TLS (vlastni, nad ithaca::net a TLS z ithaca::crypto), maly
    # klient HTTP, trubka v pameti a vlakno spojeni LinkRunner. Na vrstvach L2 - L5 nezavisi.
    add_library(ithaca_apssh_transport STATIC
        transport/http_client.cpp
        transport/link_runner.cpp
        transport/memory_link.cpp
        transport/proxy_auth.cpp
        transport/proxy_tunnel.cpp
        transport/relay_address.cpp
        transport/udp_link.cpp
        ${ITHACA_LIB_SOURCE_DIR}/3rd-party/kcp/ikcp.c
        transport/secure_socket.cpp
        transport/websocket_codec.cpp
        transport/websocket_link.cpp)
    add_library(ithaca::apssh_transport ALIAS ithaca_apssh_transport)
    ithaca_target_defaults(ithaca_apssh_transport)
    target_compile_features(ithaca_apssh_transport PUBLIC cxx_std_20)
    target_link_libraries(ithaca_apssh_transport
        PUBLIC  ithaca::core ithaca::crypto
        PRIVATE ithaca::net)
    target_include_directories(ithaca_apssh_transport PRIVATE "${ITHACA_LIB_SOURCE_DIR}/3rd-party/kcp")
    # Cizi kod se preklada bez nasich varovani.
    set_source_files_properties("${ITHACA_LIB_SOURCE_DIR}/3rd-party/kcp/ikcp.c" PROPERTIES COMPILE_OPTIONS "$<IF:$<C_COMPILER_ID:MSVC>,/w,-w>")
    if(WIN32)
        target_link_libraries(ithaca_apssh_transport PRIVATE secur32)
    endif()

    # --- apssh_connection: beh automatu L5 nad linkou L1 ----------------------------------------
    # Ridici spojeni (ControlConnection), relace nad datovou nohou (SessionConnection) a dotaz
    # `compat` - automaty bez I/O z apssh_control obsluhovane vlaknem spojeni z apssh_transport.
    add_library(ithaca_apssh_connection STATIC
        connection/compat.cpp
        connection/control_connection.cpp
        connection/session_connection.cpp)
    add_library(ithaca::apssh_connection ALIAS ithaca_apssh_connection)
    ithaca_target_defaults(ithaca_apssh_connection)
    target_compile_features(ithaca_apssh_connection PUBLIC cxx_std_20)
    target_link_libraries(ithaca_apssh_connection
        PUBLIC  ithaca::core ithaca::crypto ithaca::apssh_control ithaca::apssh_transport
        PRIVATE ithaca::apssh_events ithaca::apssh_codec ithaca::json)

    # --- apssh_profile: profil zarizeni na disku -------------------------------------------------
    # Klice zarizeni (softwarove uloziste), nastaveni, ucet, seznam zarizeni a pripnuty klic sluzby
    # ve slozce profilu; atomicke zapisy, zamek proti druhemu procesu.
    add_library(ithaca_apssh_profile STATIC
        profile/profile.cpp
        profile/system_info.cpp)
    add_library(ithaca::apssh_profile ALIAS ithaca_apssh_profile)
    ithaca_target_defaults(ithaca_apssh_profile)
    target_compile_features(ithaca_apssh_profile PUBLIC cxx_std_20)
    target_link_libraries(ithaca_apssh_profile
        PUBLIC  ithaca::core ithaca::crypto ithaca::apssh_secure ithaca::apssh_identity ithaca::apssh_control
                ithaca::apssh_transport
        PRIVATE ithaca::io ithaca::apssh_codec ithaca::json)

    # --- apssh_device (L6): fasada ---------------------------------------------------------------
    # Device: profil + ridici spojeni + relace za jednim objektem; vse se samo uklada do profilu.
    add_library(ithaca_apssh_device STATIC
        device/device.cpp
        device/direct.cpp
        device/punch.cpp
        device/route_share.cpp)
    add_library(ithaca::apssh_device ALIAS ithaca_apssh_device)
    ithaca_target_defaults(ithaca_apssh_device)
    target_compile_features(ithaca_apssh_device PUBLIC cxx_std_20)
    target_link_libraries(ithaca_apssh_device
        PUBLIC  ithaca::core ithaca::crypto ithaca::apssh_secure ithaca::apssh_identity ithaca::apssh_control
                ithaca::apssh_transport ithaca::apssh_connection ithaca::apssh_profile ithaca::net
        PRIVATE ithaca::apssh_codec ithaca::crypto)

    # --- apssh_ssh (L3): SSH nad relaci mezi zarizenimi -----------------------------------------
    # Jen s ITHACA_LIB_WITH_APSSH_SSH. Klient a server SSH (libssh) nad portem ByteStream, klic
    # hostitele z uvodni vymeny, povoleni a pocitani pokusu, `exec` pres komponentu process.
    # libssh se linkuje staticky (LGPL, cmake/ThirdParty.cmake, docs/api/third_party.md) - zadna
    # verejna hlavicka komponenty ji nevklada.
    if(ITHACA_LIB_WITH_APSSH_SSH)
        add_library(ithaca_apssh_ssh STATIC
            ssh/access_control.cpp
            ssh/bridge.cpp
            ssh/byte_stream.cpp
            ssh/command_runner.cpp
            ssh/host_key.cpp
            ssh/ssh_client.cpp
            ssh/ssh_server.cpp)
        add_library(ithaca::apssh_ssh ALIAS ithaca_apssh_ssh)
        ithaca_target_defaults(ithaca_apssh_ssh)
        target_compile_features(ithaca_apssh_ssh PUBLIC cxx_std_20)
        target_link_libraries(ithaca_apssh_ssh
            PUBLIC  ithaca::core ithaca::crypto ithaca::osauth ithaca::process ithaca::apssh_secure
            PRIVATE ithaca::net ithaca::apssh_events ithaca::apssh_codec ithaca::json ithaca::3p_libssh)

        # --- apssh_access (L6): vzdaleny pristup nad fasadou zarizeni ------------------------------
        # Sluzba cile (klic hostitele a pokusy v profilu, vlakno na prichozi relaci) a spojeni
        # volajiciho: relace "apssh" fasady + SSH nad ni.
        add_library(ithaca_apssh_access STATIC
            access/remote_access.cpp)
        add_library(ithaca::apssh_access ALIAS ithaca_apssh_access)
        ithaca_target_defaults(ithaca_apssh_access)
        target_compile_features(ithaca_apssh_access PUBLIC cxx_std_20)
        target_link_libraries(ithaca_apssh_access
            PUBLIC  ithaca::apssh_device ithaca::apssh_ssh ithaca::osauth ithaca::core
            PRIVATE ithaca::apssh_events ithaca::io)
    endif()

    # --- apssh_local_web (L6): mistni webove rozhrani bez protokolu a bez SSH --------------------------
    # Server HTTP jen na 127.0.0.1, ochrana pozadavku (token, Host, Origin, Sec-Fetch-Site, CSP, heslo),
    # proud udalosti; sluzbu (UiBackend) a stranku dava aplikace - apssh gui i apchat.
    add_library(ithaca_apssh_local_web STATIC
        local_ui/http_server.cpp
        local_ui/local_ui.cpp)
    add_library(ithaca::apssh_local_web ALIAS ithaca_apssh_local_web)
    ithaca_target_defaults(ithaca_apssh_local_web)
    target_compile_features(ithaca_apssh_local_web PUBLIC cxx_std_20)
    target_link_libraries(ithaca_apssh_local_web
        PUBLIC  ithaca::core
        PRIVATE ithaca::net ithaca::crypto ithaca::json)

    # --- apssh_local_ui (L6): webove rozhrani `apssh gui` ---------------------------------------
    # Maly server HTTP jen na 127.0.0.1, sluzba nad fasadou Device (snimek stavu, akce, zkouska
    # spojeni) a stranka vlozena do programu: index.html, app.css a app.js ze slozky local_ui/static
    # prevadi pri prekladu cmake/ApsshLocalUiAssets.cmake na zdroj C++ (zadny soubor vedle programu).
    # S ITHACA_LIB_WITH_APSSH_SSH umi i prikazy na jinem zarizeni (apssh_access); bez nej je hlasi
    # jako nedostupne.
    set(_local_ui_static "${CMAKE_CURRENT_SOURCE_DIR}/local_ui/static")
    set(_local_ui_assets "${CMAKE_CURRENT_BINARY_DIR}/local_ui_assets.cpp")
    add_custom_command(
        OUTPUT "${_local_ui_assets}"
        COMMAND "${CMAKE_COMMAND}" "-DASSET_DIR=${_local_ui_static}" "-DOUTPUT=${_local_ui_assets}"
                -P "${ITHACA_LIB_SOURCE_DIR}/cmake/ApsshLocalUiAssets.cmake"
        DEPENDS "${_local_ui_static}/index.html" "${_local_ui_static}/app.css" "${_local_ui_static}/app.js"
                "${ITHACA_LIB_SOURCE_DIR}/cmake/ApsshLocalUiAssets.cmake"
        COMMENT "apssh_local_ui: vlozeni stranky (index.html, app.css, app.js)"
        VERBATIM)
    add_library(ithaca_apssh_local_ui STATIC
        local_ui/apssh_page.cpp
        local_ui/local_service.cpp
        "${_local_ui_assets}")
    add_library(ithaca::apssh_local_ui ALIAS ithaca_apssh_local_ui)
    ithaca_target_defaults(ithaca_apssh_local_ui)
    target_compile_features(ithaca_apssh_local_ui PUBLIC cxx_std_20)
    target_link_libraries(ithaca_apssh_local_ui
        PUBLIC  ithaca::core ithaca::apssh_device ithaca::apssh_local_web
        PRIVATE ithaca::net ithaca::crypto ithaca::apssh_codec ithaca::apssh_identity ithaca::apssh_control ithaca::json)
    if(ITHACA_LIB_WITH_APSSH_SSH)
        target_compile_definitions(ithaca_apssh_local_ui PRIVATE ITHACA_APSSH_WITH_SSH)
        target_link_libraries(ithaca_apssh_local_ui PRIVATE ithaca::apssh_access ithaca::apssh_ssh ithaca::osauth)
    endif()

    # --- apssh_c: ploche C API a sdilena knihovna `apssh` ---------------------------------------
    # Jediny sdileny cil knihovny (apssh.dll / libapssh.so / libapssh.dylib); nad nim stoji balicek
    # Pythonu python/apssh (cffi). Exportuji se jen funkce z include/ithaca/apssh/apssh_c.h:
    #   Windows  - __declspec(dllexport) z makra APSSH_API (zadny soubor .def),
    #   Linux    - skryta viditelnost, --exclude-libs,ALL a seznam exportu linkeru (jen apssh_*),
    #   macOS    - skryta viditelnost + seznam exportu "_apssh_*".
    # Staticke cile jsou prelozene jako kod nezavisly na umisteni (ITHACA_LIB_POSITION_INDEPENDENT_CODE).
    # Zdroje C API jsou objektova knihovna `ithaca_apssh_c`: aplikace nad knihovnou si z ni muze
    # postavit vlastni sdilenou knihovnu s dalsimi funkcemi (apssh_c_extension.h), napr. apchat.
    add_library(ithaca_apssh_c OBJECT
        c_api/apssh_c.cpp
        c_api/apssh_c_connection.cpp
        c_api/apssh_c_device.cpp
        c_api/json_values.cpp)
    add_library(ithaca::apssh_c ALIAS ithaca_apssh_c)
    ithaca_target_defaults(ithaca_apssh_c)
    target_compile_features(ithaca_apssh_c PUBLIC cxx_std_20)
    target_compile_definitions(ithaca_apssh_c PUBLIC APSSH_BUILDING_SHARED)
    target_include_directories(ithaca_apssh_c PUBLIC "${ITHACA_LIB_SOURCE_DIR}/include")
    set_target_properties(ithaca_apssh_c PROPERTIES
        C_VISIBILITY_PRESET hidden
        CXX_VISIBILITY_PRESET hidden
        VISIBILITY_INLINES_HIDDEN ON)
    target_link_libraries(ithaca_apssh_c
        PUBLIC ithaca::apssh_device ithaca::apssh_profile ithaca::apssh_connection ithaca::apssh_transport
               ithaca::apssh_control ithaca::apssh_identity
               ithaca::apssh_secure ithaca::apssh_events ithaca::apssh_codec ithaca::crypto ithaca::core ithaca::json)
    # Funkce vzdaleneho pristupu apssh_access_* zvlast: sdilena knihovna `apssh` je ma s SSH (je-li
    # ITHACA_LIB_WITH_APSSH_SSH), jina aplikace (apchat) vezme `ithaca_apssh_c_no_access` - tytez funkce
    # vraceji APSSH_UNSUPPORTED a nic z SSH se neprilinkuje.
    foreach(_variant IN ITEMS access no_access)
        add_library(ithaca_apssh_c_${_variant} OBJECT c_api/apssh_c_access.cpp)
        ithaca_target_defaults(ithaca_apssh_c_${_variant})
        set_target_properties(ithaca_apssh_c_${_variant} PROPERTIES
            C_VISIBILITY_PRESET hidden
            CXX_VISIBILITY_PRESET hidden
            VISIBILITY_INLINES_HIDDEN ON)
        target_link_libraries(ithaca_apssh_c_${_variant} PUBLIC ithaca_apssh_c)
    endforeach()
    if(ITHACA_LIB_WITH_APSSH_SSH)
        # Vzdaleny pristup (C API 1.4.0). libssh je staticky uvnitr knihovny `apssh`; jeji symboly
        # (ani symboly mbedTLS) se neexportuji - plati stejny seznam exportu jako bez SSH.
        target_compile_definitions(ithaca_apssh_c_access PRIVATE ITHACA_APSSH_WITH_SSH)
        target_link_libraries(ithaca_apssh_c_access PUBLIC ithaca::apssh_access ithaca::apssh_ssh ithaca::osauth)
    endif()

    add_library(ithaca_apssh_shared SHARED)
    add_library(ithaca::apssh_shared ALIAS ithaca_apssh_shared)
    ithaca_target_defaults(ithaca_apssh_shared)
    target_include_directories(ithaca_apssh_shared PUBLIC "${ITHACA_LIB_SOURCE_DIR}/include")
    set_target_properties(ithaca_apssh_shared PROPERTIES
        OUTPUT_NAME apssh
        # Jedno misto pro vsechny generatory: testy Pythonu knihovnu hledaji tady.
        RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/apssh"
        LIBRARY_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/apssh"
        ARCHIVE_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/apssh")
    # Objekty primo pripojenych objektovych knihoven jdou do knihovny prave jednou (CMake >= 3.12).
    target_link_libraries(ithaca_apssh_shared PRIVATE ithaca_apssh_c ithaca_apssh_c_access)
    if(APPLE)
        target_link_options(ithaca_apssh_shared PRIVATE "LINKER:-exported_symbol,_apssh_*")
    elseif(UNIX)
        # Seznam exportu pro linker: ven jdou jen apssh_* (i slabe symboly sablon std zustanou uvnitr).
        set(_apssh_exports "${CMAKE_CURRENT_BINARY_DIR}/apssh_exports.map")
        file(WRITE "${_apssh_exports}" "{ global: apssh_*; local: *; };\n")
        target_link_options(ithaca_apssh_shared PRIVATE
            "LINKER:--exclude-libs,ALL" "LINKER:--version-script=${_apssh_exports}")
        set_property(TARGET ithaca_apssh_shared APPEND PROPERTY LINK_DEPENDS "${_apssh_exports}")
    endif()

    # Instalace sdilene knihovny a hlavicky C API: cmake --install <build> --component apssh
    # (mimo vychozi instalaci, aby se nepridavala do instalace aplikace nad knihovnou).
    include(GNUInstallDirs)
    install(TARGETS ithaca_apssh_shared EXCLUDE_FROM_ALL COMPONENT apssh
        RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}"
        LIBRARY DESTINATION "${CMAKE_INSTALL_LIBDIR}"
        ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}")
    install(FILES "${ITHACA_LIB_SOURCE_DIR}/include/ithaca/apssh/apssh_c.h" EXCLUDE_FROM_ALL COMPONENT apssh
        DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}/ithaca/apssh")
endif()
