# Modularni neuro-symbolicke jadro CB11 (docs/cb11/design.md).
# Stavi se jen s volbou ITHACA_LIB_WITH_CB11=ON (vychozi OFF).
#
# Rozdeleno na nezavisle linkovatelne fragmenty (zadny monolit):
#   ithaca::cb11_ports   - hlavickove porty (BlasPort, WeightStorePort, IndexStoragePort, ExecutorPort)
#   ithaca::cb11_blas    - L1: Accelerate / RefC11Blas, LayerNorm, presne GELU, softmax, L2 norm, CRC32
#   ithaca::cb11_weights - L1: zero-I/O .cb11bin 64B parser + SHA-256
#   ithaca::cb11_conllu  - L1: zero-copy CoNLL-U parser
#   ithaca::cb11_graph   - L2: SentGraph, CSR deti, O(N^2) rel(), extractSpan(), renderSpan()
#   ithaca::cb11_net_kg2 - L3: cista C++20 inference Kg2Net (bez PyTorch, bez I/O)
#   ithaca::cb11_net_sv  - L3: cista C++20 inference SearchViewNet (bez PyTorch, bez I/O)
#   ithaca::cb11_runtime - L4/L5: MmapWeightStore, MemoryWeightStore, MemoryIndexStorage, Executors
#   ithaca::cb11_shared  - L6: plocha sdilena knihovna libithaca_cb11.{dylib,so,dll} (cb11_c.h)

if(ITHACA_LIB_WITH_CB11)
    # --- L0: Ports (header-only) -------------------------------------------------------------
    add_library(ithaca_cb11_ports INTERFACE)
    add_library(ithaca::cb11_ports ALIAS ithaca_cb11_ports)
    target_include_directories(ithaca_cb11_ports INTERFACE "${ITHACA_LIB_SOURCE_DIR}/include")
    target_link_libraries(ithaca_cb11_ports INTERFACE ithaca::core)

    # --- L1: cb11_blas -----------------------------------------------------------------------
    add_library(ithaca_cb11_blas STATIC blas/blas.cpp)
    add_library(ithaca::cb11_blas ALIAS ithaca_cb11_blas)
    ithaca_target_defaults(ithaca_cb11_blas)
    target_compile_features(ithaca_cb11_blas PUBLIC cxx_std_20)
    target_include_directories(ithaca_cb11_blas PUBLIC "${ITHACA_LIB_SOURCE_DIR}/include")
    target_link_libraries(ithaca_cb11_blas PUBLIC ithaca::cb11_ports ithaca::core)
    if(APPLE)
        find_library(ITHACA_CB11_ACCELERATE Accelerate)
        if(ITHACA_CB11_ACCELERATE)
            target_compile_definitions(ithaca_cb11_blas PRIVATE ITHACA_CB11_HAS_ACCELERATE=1)
            target_link_libraries(ithaca_cb11_blas PRIVATE "${ITHACA_CB11_ACCELERATE}")
        endif()
    endif()

    # --- L1: cb11_weights --------------------------------------------------------------------
    add_library(ithaca_cb11_weights STATIC weights/weights.cpp)
    add_library(ithaca::cb11_weights ALIAS ithaca_cb11_weights)
    ithaca_target_defaults(ithaca_cb11_weights)
    target_compile_features(ithaca_cb11_weights PUBLIC cxx_std_20)
    target_include_directories(ithaca_cb11_weights PUBLIC "${ITHACA_LIB_SOURCE_DIR}/include")
    target_link_libraries(ithaca_cb11_weights PUBLIC ithaca::cb11_ports ithaca::core PRIVATE ithaca::json)

    # --- L1: cb11_conllu ---------------------------------------------------------------------
    add_library(ithaca_cb11_conllu STATIC conllu/conllu.cpp)
    add_library(ithaca::cb11_conllu ALIAS ithaca_cb11_conllu)
    ithaca_target_defaults(ithaca_cb11_conllu)
    target_compile_features(ithaca_cb11_conllu PUBLIC cxx_std_20)
    target_include_directories(ithaca_cb11_conllu PUBLIC "${ITHACA_LIB_SOURCE_DIR}/include")
    target_link_libraries(ithaca_cb11_conllu PUBLIC ithaca::core)

    # --- L2: cb11_graph ----------------------------------------------------------------------
    add_library(ithaca_cb11_graph STATIC graph/graph.cpp)
    add_library(ithaca::cb11_graph ALIAS ithaca_cb11_graph)
    ithaca_target_defaults(ithaca_cb11_graph)
    target_compile_features(ithaca_cb11_graph PUBLIC cxx_std_20)
    target_include_directories(ithaca_cb11_graph PUBLIC "${ITHACA_LIB_SOURCE_DIR}/include")
    target_link_libraries(ithaca_cb11_graph PUBLIC ithaca::cb11_conllu ithaca::core)

    # --- L3: cb11_net_kg2 --------------------------------------------------------------------
    add_library(ithaca_cb11_net_kg2 STATIC net_kg2/net_kg2.cpp)
    add_library(ithaca::cb11_net_kg2 ALIAS ithaca_cb11_net_kg2)
    ithaca_target_defaults(ithaca_cb11_net_kg2)
    target_compile_features(ithaca_cb11_net_kg2 PUBLIC cxx_std_20)
    target_include_directories(ithaca_cb11_net_kg2 PUBLIC "${ITHACA_LIB_SOURCE_DIR}/include")
    target_link_libraries(ithaca_cb11_net_kg2
        PUBLIC ithaca::cb11_weights ithaca::cb11_blas ithaca::cb11_ports ithaca::core
        PRIVATE ithaca::json)

    # --- L3: cb11_net_sv ---------------------------------------------------------------------
    add_library(ithaca_cb11_net_sv STATIC net_sv/net_sv.cpp)
    add_library(ithaca::cb11_net_sv ALIAS ithaca_cb11_net_sv)
    ithaca_target_defaults(ithaca_cb11_net_sv)
    target_compile_features(ithaca_cb11_net_sv PUBLIC cxx_std_20)
    target_include_directories(ithaca_cb11_net_sv PUBLIC "${ITHACA_LIB_SOURCE_DIR}/include")
    target_link_libraries(ithaca_cb11_net_sv
        PUBLIC ithaca::cb11_weights ithaca::cb11_blas ithaca::cb11_ports ithaca::core
        PRIVATE ithaca::json)

    # --- L4/L5: cb11_runtime -----------------------------------------------------------------
    add_library(ithaca_cb11_runtime STATIC runtime/runtime.cpp)
    add_library(ithaca::cb11_runtime ALIAS ithaca_cb11_runtime)
    ithaca_target_defaults(ithaca_cb11_runtime)
    target_compile_features(ithaca_cb11_runtime PUBLIC cxx_std_20)
    target_include_directories(ithaca_cb11_runtime PUBLIC "${ITHACA_LIB_SOURCE_DIR}/include")
    target_link_libraries(ithaca_cb11_runtime
        PUBLIC ithaca::cb11_net_kg2 ithaca::cb11_net_sv ithaca::cb11_graph ithaca::cb11_conllu
               ithaca::cb11_weights ithaca::cb11_blas ithaca::cb11_ports ithaca::core)

    # --- L6: ploche C11 API (objektova knihovna + sdilena knihovna ithaca_cb11) --------------
    add_library(ithaca_cb11_c OBJECT c_api/cb11_c.cpp)
    add_library(ithaca::cb11_c ALIAS ithaca_cb11_c)
    ithaca_target_defaults(ithaca_cb11_c)
    target_compile_features(ithaca_cb11_c PUBLIC cxx_std_20)
    target_compile_definitions(ithaca_cb11_c PUBLIC CB11_BUILDING_SHARED)
    target_include_directories(ithaca_cb11_c PUBLIC "${ITHACA_LIB_SOURCE_DIR}/include")
    set_target_properties(ithaca_cb11_c PROPERTIES
        C_VISIBILITY_PRESET hidden
        CXX_VISIBILITY_PRESET hidden
        VISIBILITY_INLINES_HIDDEN ON)
    target_link_libraries(ithaca_cb11_c PUBLIC ithaca::cb11_runtime ithaca::core)

    add_library(ithaca_cb11_shared SHARED)
    add_library(ithaca::cb11_shared ALIAS ithaca_cb11_shared)
    ithaca_target_defaults(ithaca_cb11_shared)
    target_include_directories(ithaca_cb11_shared PUBLIC "${ITHACA_LIB_SOURCE_DIR}/include")
    set_target_properties(ithaca_cb11_shared PROPERTIES
        OUTPUT_NAME ithaca_cb11
        RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/cb11"
        LIBRARY_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/cb11"
        ARCHIVE_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/cb11")
    target_link_libraries(ithaca_cb11_shared PRIVATE ithaca_cb11_c)
    if(APPLE)
        target_link_options(ithaca_cb11_shared PRIVATE "LINKER:-exported_symbol,_cb11_*")
    elseif(UNIX)
        set(_cb11_exports "${CMAKE_CURRENT_BINARY_DIR}/cb11_exports.map")
        file(WRITE "${_cb11_exports}" "{ global: cb11_*; local: *; };\n")
        target_link_options(ithaca_cb11_shared PRIVATE
            "LINKER:--exclude-libs,ALL" "LINKER:--version-script=${_cb11_exports}")
        set_property(TARGET ithaca_cb11_shared APPEND PROPERTY LINK_DEPENDS "${_cb11_exports}")
    endif()

    include(GNUInstallDirs)
    install(TARGETS ithaca_cb11_shared EXCLUDE_FROM_ALL COMPONENT cb11
        RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}"
        LIBRARY DESTINATION "${CMAKE_INSTALL_LIBDIR}"
        ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}")
    install(FILES "${ITHACA_LIB_SOURCE_DIR}/include/ithaca/cb11/cb11_c.h" EXCLUDE_FROM_ALL COMPONENT cb11
        DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}/ithaca/cb11")
endif()
