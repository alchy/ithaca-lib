# Jadro protokolu apssh bez I/O (jen s ITHACA_LIB_WITH_APSSH): ctyri komponenty, kazda vlastni cil.
# Zavislosti vedou jen dolu (docs/layers.json, docs/apssh/design.md A1 a A11):
#
#   ithaca::apssh_codec     prisne deterministicke CBOR, hex, UTF-8          <- core
#   ithaca::apssh_events    katalog a koder udalosti logu                    <- core (log), apssh_codec
#   ithaca::apssh_secure    L2: Noise NK / NN, ramce, obaly, otisky, obaleni <- crypto, apssh_codec, apssh_events
#   ithaca::apssh_identity  L4: seznam zarizeni, pravidla prijeti            <- apssh_secure a vse pod nim
#
# Zadna z komponent nema sokety, vlakna ani hodiny. Stranky: docs/api/apssh_*.md.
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
endif()
