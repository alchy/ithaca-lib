# Cile CMake pro cizi knihovny ze slozky 3rd-party/.
#
# Do 3rd-party/ se nic nezapisuje - cile jsou definovane tady a jen ukazuji na tamni zdroje.
# Nic se nestahuje; kdyz zdroj chybi, konfigurace skonci chybou s vysvetlenim.
#
# Skutecna jmena cilu maji predponu ithaca_3p_, aby se nesrazila se jmeny v aplikaci
# (stare projekty maji vlastni cile "imgui", "rtmidi", "doctest", ...). Pouzivaji se aliasy:
#
#   ithaca::json          INTERFACE  nlohmann/json            (verejny, kap. 1.2)
#   ithaca::pocketfft     INTERFACE  pocketfft (jednovlaknove) (verejny, kap. 1.2)
#   ithaca::eigen         INTERFACE  Eigen, jen MPL2           (verejny, kap. 1.2)
#   ithaca::3p_doctest    INTERFACE  doctest                   (testy)
#   ithaca::3p_stb        INTERFACE  stb_image, stb_image_write (implementaci vklada jeden .cpp)
#   ithaca::3p_miniaudio  INTERFACE  miniaudio (implementaci vklada jeden .cpp)   [WITH_AUDIO]
#   ithaca::3p_rtmidi     STATIC     RtMidi: CoreMIDI (macOS), WinMM (Windows)    [WITH_MIDI]
#   ithaca::3p_glad           STATIC  zavadec OpenGL 3.3 core                         [WITH_GUI]
#   SDL3::SDL3-static         STATIC  SDL3 (vlastni CMakeLists v 3rd-party/sdl3)      [WITH_GUI]
#   ithaca::3p_imgui_core     STATIC  Dear ImGui jadro bez SDL3 a bez OpenGL          [WITH_GUI]
#   ithaca::3p_imgui_metal    STATIC  Dear ImGui Metal backend (macOS)                [WITH_GUI]
#   ithaca::3p_imgui_win32_dx11 STATIC Dear ImGui Win32 + DX11 backendy (Windows)     [WITH_GUI]
#   ithaca::3p_imgui          STATIC  Dear ImGui + backendy sdl3 a opengl3            [WITH_GUI]
#   ithaca::3p_mbedtls    STATIC     mbedTLS 3.6 (PSA Crypto, bez TLS)            [WITH_AP]
#   ithaca::3p_argon2     STATIC     Argon2 reference (Argon2id, BLAKE2b), bez vlaken [WITH_AP]
#
# Varovani z ciziho kodu: hlavicky se pridavaji jako SYSTEM (prekladac v nich nevaruje ani
# pri prekladu naseho kodu) a prekladane cizi cile maji varovani vypnuta (-w, MSVC /w).

set(ITHACA_LIB_3RD_PARTY_DIR "${ITHACA_LIB_SOURCE_DIR}/3rd-party")

# Overi, ze soubor ciziho kodu existuje; jinak srozumitelna chyba.
function(ithaca_3p_require relative_path)
    if(NOT EXISTS "${ITHACA_LIB_3RD_PARTY_DIR}/${relative_path}")
        message(FATAL_ERROR
            "ithaca-lib: chybi 3rd-party/${relative_path}.\n"
            "Cizi kod je soucasti repozitare (viz 3rd-party/VERSIONS.md); obnov ho: git checkout -- 3rd-party")
    endif()
endfunction()

# Hlavickova knihovna: cil INTERFACE se SYSTEM vkladaci cestou a aliasem.
function(ithaca_3p_header_only target alias include_subdir)
    add_library(${target} INTERFACE)
    target_include_directories(${target} SYSTEM INTERFACE "${ITHACA_LIB_3RD_PARTY_DIR}/${include_subdir}")
    add_library(${alias} ALIAS ${target})
endfunction()

# Vypne varovani prekladaneho ciziho cile.
function(ithaca_3p_silence target)
    if(MSVC)
        target_compile_options(${target} PRIVATE /w)
        target_compile_definitions(${target} PRIVATE _CRT_SECURE_NO_WARNINGS)
    else()
        target_compile_options(${target} PRIVATE -w)
    endif()
endfunction()

# --- Hlavickove knihovny (vzdy) --------------------------------------------------------------

ithaca_3p_require(doctest/doctest.h)
ithaca_3p_header_only(ithaca_3p_doctest ithaca::3p_doctest doctest)

ithaca_3p_require(nlohmann_json/nlohmann/json.hpp)
ithaca_3p_header_only(ithaca_3p_json ithaca::json nlohmann_json)

# pocketfft bez vlaken: FFT se vola jednovlaknove (nthreads = 1) a odpada linkovani pthread.
ithaca_3p_require(pocketfft/pocketfft_hdronly.h)
ithaca_3p_header_only(ithaca_3p_pocketfft ithaca::pocketfft pocketfft)
target_compile_definitions(ithaca_3p_pocketfft INTERFACE POCKETFFT_NO_MULTITHREADING)

# Eigen jen s castmi pod licenci MPL2 (viz 3rd-party/VERSIONS.md).
ithaca_3p_require(eigen/Eigen/Dense)
ithaca_3p_header_only(ithaca_3p_eigen ithaca::eigen eigen)
target_compile_definitions(ithaca_3p_eigen INTERFACE EIGEN_MPL2_ONLY)
# Eigen 3.4.0 se v C++20 preklada bez obezlicek.

# stb: implementaci (STB_IMAGE_IMPLEMENTATION, STB_IMAGE_WRITE_IMPLEMENTATION) vklada prave
# jeden .cpp - v knihovne to bude adapter obrazku ve vrstve io, zatim jen test.
ithaca_3p_require(stb/stb_image.h)
ithaca_3p_require(stb/stb_image_write.h)
ithaca_3p_header_only(ithaca_3p_stb ithaca::3p_stb stb)

# --- miniaudio (zvuk) ------------------------------------------------------------------------
# Hlavickova knihovna; implementaci (MINIAUDIO_IMPLEMENTATION) vklada prave jeden .cpp -
# v knihovne to bude adapter zvuku (vrstva audio), zatim jen test.
if(ITHACA_LIB_WITH_AUDIO)
    ithaca_3p_require(miniaudio/miniaudio.h)
    ithaca_3p_header_only(ithaca_3p_miniaudio ithaca::3p_miniaudio miniaudio)
    if(APPLE)
        target_link_libraries(ithaca_3p_miniaudio INTERFACE
            "-framework CoreAudio" "-framework AudioToolbox" "-framework CoreFoundation")
    elseif(UNIX)
        target_link_libraries(ithaca_3p_miniaudio INTERFACE ${CMAKE_DL_LIBS} pthread m)
    endif()
    # Windows: miniaudio si WASAPI nacita za behu, zadna knihovna navic neni potreba.
endif()

# --- RtMidi (MIDI) ---------------------------------------------------------------------------
if(ITHACA_LIB_WITH_MIDI)
    ithaca_3p_require(rtmidi/RtMidi.cpp)
    add_library(ithaca_3p_rtmidi STATIC "${ITHACA_LIB_3RD_PARTY_DIR}/rtmidi/RtMidi.cpp")
    add_library(ithaca::3p_rtmidi ALIAS ithaca_3p_rtmidi)
    target_include_directories(ithaca_3p_rtmidi SYSTEM PUBLIC "${ITHACA_LIB_3RD_PARTY_DIR}/rtmidi")
    target_compile_features(ithaca_3p_rtmidi PRIVATE cxx_std_11)
    ithaca_3p_silence(ithaca_3p_rtmidi)
    # Jmena portu presne tak, jak je hlasi system. RtMidi jinak pripojuje poradove cislo
    # (WinMM), takze se "loopMIDI Port" na indexu 1 jmenoval "loopMIDI Port 1" = jmeno jineho
    # portu (zkusenost z ithaca-legacy). Jedinecnost jmen resi az vrstva midi.
    target_compile_definitions(ithaca_3p_rtmidi PRIVATE RTMIDI_DO_NOT_ENSURE_UNIQUE_PORTNAMES)
    if(APPLE)
        target_compile_definitions(ithaca_3p_rtmidi PRIVATE __MACOSX_CORE__)
        target_link_libraries(ithaca_3p_rtmidi PRIVATE
            "-framework CoreMIDI" "-framework CoreFoundation" "-framework CoreAudio")
    elseif(WIN32)
        target_compile_definitions(ithaca_3p_rtmidi PRIVATE __WINDOWS_MM__)
        target_link_libraries(ithaca_3p_rtmidi PRIVATE winmm)
    else()
        # Jine systemy nejsou cilem projektu: prelozi se s prazdnym backendem (zadne porty).
        message(STATUS "ithaca-lib: RtMidi na tomto systemu bez backendu (__RTMIDI_DUMMY__).")
        target_compile_definitions(ithaca_3p_rtmidi PRIVATE __RTMIDI_DUMMY__)
    endif()
endif()

# --- GUI: glad, SDL3, Dear ImGui -------------------------------------------------------------
if(ITHACA_LIB_WITH_GUI)
    # glad: zavadec funkci OpenGL 3.3 core (na Windows nutny, na macOS pouzity pro jednotnost).
    ithaca_3p_require(glad/src/gl.c)
    add_library(ithaca_3p_glad STATIC "${ITHACA_LIB_3RD_PARTY_DIR}/glad/src/gl.c")
    add_library(ithaca::3p_glad ALIAS ithaca_3p_glad)
    target_include_directories(ithaca_3p_glad SYSTEM PUBLIC "${ITHACA_LIB_3RD_PARTY_DIR}/glad/include")
    set_target_properties(ithaca_3p_glad PROPERTIES POSITION_INDEPENDENT_CODE ON)
    ithaca_3p_silence(ithaca_3p_glad)

    # SDL3 ma vlastni CMakeLists.txt; pripoji se staticky, bez testu, prikladu a instalace.
    # Kdyz uz cil existuje (aplikace si pripojila vlastni SDL3), pouzije se ten.
    if(NOT TARGET SDL3::SDL3-static)
        ithaca_3p_require(sdl3/CMakeLists.txt)
        set(SDL_SHARED       OFF CACHE BOOL "" FORCE)
        set(SDL_STATIC       ON  CACHE BOOL "" FORCE)
        set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
        set(SDL_TESTS        OFF CACHE BOOL "" FORCE)
        set(SDL_EXAMPLES     OFF CACHE BOOL "" FORCE)
        set(SDL_INSTALL      OFF CACHE BOOL "" FORCE)
        # Podsystemy, ktere knihovna nepouziva (kratsi preklad, mensi binarka).
        # Joystick/gamepad se NEVYPINA: backend imgui_impl_sdl3 vola SDL_GetGamepads().
        set(SDL_CAMERA       OFF CACHE BOOL "" FORCE)
        set(SDL_SENSOR       OFF CACHE BOOL "" FORCE)
        set(SDL_HAPTIC       OFF CACHE BOOL "" FORCE)
        # Zvuk a MIDI jdou pres miniaudio a RtMidi; SDL audio by otevrelo druhou cestu k zarizeni.
        set(SDL_AUDIO        OFF CACHE BOOL "" FORCE)
        # Systemove dialogy (vyber souboru a slozky) knihovna pouziva.
        set(SDL_DIALOG       ON  CACHE BOOL "" FORCE)
        add_subdirectory("${ITHACA_LIB_3RD_PARTY_DIR}/sdl3" "${CMAKE_CURRENT_BINARY_DIR}/3rd-party/sdl3" EXCLUDE_FROM_ALL)
        if(NOT MSVC)
            ithaca_3p_silence(SDL3-static)
        endif()
    endif()

    # Dear ImGui: ciste jadro bez SDL3 a bez OpenGL (sdilene mezi ithaca::gui_core,
    # ithaca::gui_embedded a ithaca::gui). Cile jsou definovane tady, ne v 3rd-party/.
    ithaca_3p_require(imgui/imgui.cpp)
    set(_imgui_dir "${ITHACA_LIB_3RD_PARTY_DIR}/imgui")
    add_library(ithaca_3p_imgui_core STATIC
        "${_imgui_dir}/imgui.cpp"
        "${_imgui_dir}/imgui_draw.cpp"
        "${_imgui_dir}/imgui_tables.cpp"
        "${_imgui_dir}/imgui_widgets.cpp"
        "${_imgui_dir}/imgui_demo.cpp")
    add_library(ithaca::3p_imgui_core ALIAS ithaca_3p_imgui_core)
    target_include_directories(ithaca_3p_imgui_core SYSTEM PUBLIC "${_imgui_dir}")
    target_compile_features(ithaca_3p_imgui_core PRIVATE cxx_std_17)
    set_target_properties(ithaca_3p_imgui_core PROPERTIES POSITION_INDEPENDENT_CODE ON)
    ithaca_3p_silence(ithaca_3p_imgui_core)
    if(APPLE)
        target_compile_options(ithaca_3p_imgui_core PRIVATE -fapplication-extension)
    endif()

    # Nativni backendy Dear ImGui pro vlozeny pohled (ithaca::gui_embedded): bez SDL3 a bez OpenGL.
    if(APPLE)
        ithaca_3p_require(imgui/backends/imgui_impl_metal.mm)
        add_library(ithaca_3p_imgui_metal STATIC
            "${_imgui_dir}/backends/imgui_impl_metal.mm")
        add_library(ithaca::3p_imgui_metal ALIAS ithaca_3p_imgui_metal)
        set_source_files_properties("${_imgui_dir}/backends/imgui_impl_metal.mm" PROPERTIES
            LANGUAGE CXX
            COMPILE_OPTIONS "-xobjective-c++;-fobjc-arc;-fapplication-extension")
        target_include_directories(ithaca_3p_imgui_metal SYSTEM PUBLIC "${_imgui_dir}" "${_imgui_dir}/backends")
        target_link_libraries(ithaca_3p_imgui_metal
            PUBLIC ithaca::3p_imgui_core
            PRIVATE "-framework Metal" "-framework QuartzCore" "-framework Foundation")
        target_compile_features(ithaca_3p_imgui_metal PRIVATE cxx_std_17)
        set_target_properties(ithaca_3p_imgui_metal PROPERTIES POSITION_INDEPENDENT_CODE ON)
        ithaca_3p_silence(ithaca_3p_imgui_metal)
    elseif(WIN32)
        ithaca_3p_require(imgui/backends/imgui_impl_win32.cpp)
        ithaca_3p_require(imgui/backends/imgui_impl_dx11.cpp)
        add_library(ithaca_3p_imgui_win32_dx11 STATIC
            "${_imgui_dir}/backends/imgui_impl_win32.cpp"
            "${_imgui_dir}/backends/imgui_impl_dx11.cpp")
        add_library(ithaca::3p_imgui_win32_dx11 ALIAS ithaca_3p_imgui_win32_dx11)
        target_include_directories(ithaca_3p_imgui_win32_dx11 SYSTEM PUBLIC "${_imgui_dir}" "${_imgui_dir}/backends")
        target_link_libraries(ithaca_3p_imgui_win32_dx11
            PUBLIC ithaca::3p_imgui_core
            PRIVATE d3d11 dxgi d3dcompiler dwmapi imm32 gdi32 user32)
        target_compile_features(ithaca_3p_imgui_win32_dx11 PRIVATE cxx_std_17)
        set_target_properties(ithaca_3p_imgui_win32_dx11 PROPERTIES POSITION_INDEPENDENT_CODE ON)
        ithaca_3p_silence(ithaca_3p_imgui_win32_dx11)
    endif()

    # Dear ImGui + backendy SDL3 a OpenGL3 (zpetne kompatibilni cil pro standalone ithaca::gui).
    add_library(ithaca_3p_imgui STATIC
        "${_imgui_dir}/backends/imgui_impl_sdl3.cpp"
        "${_imgui_dir}/backends/imgui_impl_opengl3.cpp")
    add_library(ithaca::3p_imgui ALIAS ithaca_3p_imgui)
    target_include_directories(ithaca_3p_imgui SYSTEM PUBLIC "${_imgui_dir}" "${_imgui_dir}/backends")
    target_link_libraries(ithaca_3p_imgui PUBLIC ithaca::3p_imgui_core SDL3::SDL3-static)
    target_compile_features(ithaca_3p_imgui PRIVATE cxx_std_17)
    set_target_properties(ithaca_3p_imgui PROPERTIES POSITION_INDEPENDENT_CODE ON)
    ithaca_3p_silence(ithaca_3p_imgui)
    if(APPLE)
        # OpenGL je na macOS oznacene jako zastarale; backend opengl3 ho pouziva.
        target_compile_definitions(ithaca_3p_imgui PRIVATE GL_SILENCE_DEPRECATION)
    endif()
endif()

# --- mbedTLS (kryptografie protokolu ap) --------------------------------------------------
# Jedna staticka knihovna ze vsech souboru library/*.c; co se preklada, urcuje konfiguracni
# soubor src/crypto/mbedtls/ithaca_mbedtls_config.h (soubory vypnutych modulu jsou prazdne).
# Vlastni CMakeLists mbedTLS se nepouziva (neni zkopirovan) - cil je definovany tady.
if(ITHACA_LIB_WITH_AP)
    ithaca_3p_require(mbedtls/library/psa_crypto.c)
    set(_mbedtls_dir "${ITHACA_LIB_3RD_PARTY_DIR}/mbedtls")
    file(GLOB _mbedtls_sources CONFIGURE_DEPENDS "${_mbedtls_dir}/library/*.c")
    add_library(ithaca_3p_mbedtls STATIC ${_mbedtls_sources})
    add_library(ithaca::3p_mbedtls ALIAS ithaca_3p_mbedtls)
    target_include_directories(ithaca_3p_mbedtls SYSTEM PUBLIC
        "${_mbedtls_dir}/include"
        "${ITHACA_LIB_SOURCE_DIR}/src/crypto/mbedtls")
    target_include_directories(ithaca_3p_mbedtls PRIVATE "${_mbedtls_dir}/library")
    # PUBLIC: stejnou konfiguraci musi videt i kod, ktery hlavicky mbedTLS vklada.
    target_compile_definitions(ithaca_3p_mbedtls PUBLIC MBEDTLS_CONFIG_FILE="ithaca_mbedtls_config.h")
    set_target_properties(ithaca_3p_mbedtls PROPERTIES C_STANDARD 99 C_STANDARD_REQUIRED ON)
    ithaca_3p_silence(ithaca_3p_mbedtls)
    if(WIN32)
        # Entropie systemu: BCryptGenRandom.
        target_link_libraries(ithaca_3p_mbedtls PUBLIC bcrypt)
    endif()
    if(ITHACA_LIB_MBEDTLS_USER_CONFIG)
        # Doplnek konfigurace od aplikace (cmake/IthacaLibOptions.cmake): aplikace linkuje dalsi cizi
        # knihovnu nad touto kopii mbedTLS a potrebuje moduly navic (napr. zamky vlaken). Bez doplnku
        # se preklad nemeni.
        if(NOT EXISTS "${ITHACA_LIB_MBEDTLS_USER_CONFIG}")
            message(FATAL_ERROR "ithaca-lib: ITHACA_LIB_MBEDTLS_USER_CONFIG neukazuje na soubor: ${ITHACA_LIB_MBEDTLS_USER_CONFIG}")
        endif()
        get_filename_component(_mbedtls_user_dir "${ITHACA_LIB_MBEDTLS_USER_CONFIG}" DIRECTORY)
        get_filename_component(_mbedtls_user_name "${ITHACA_LIB_MBEDTLS_USER_CONFIG}" NAME)
        target_include_directories(ithaca_3p_mbedtls SYSTEM PUBLIC "${_mbedtls_user_dir}")
        target_compile_definitions(ithaca_3p_mbedtls PUBLIC
            MBEDTLS_USER_CONFIG_FILE="${_mbedtls_user_name}")
        target_sources(ithaca_3p_mbedtls PRIVATE
            "${ITHACA_LIB_SOURCE_DIR}/src/crypto/mbedtls/ithaca_mbedtls_threading.c")
        if(NOT WIN32)
            set(THREADS_PREFER_PTHREAD_FLAG ON)
            find_package(Threads REQUIRED)
            target_link_libraries(ithaca_3p_mbedtls PUBLIC Threads::Threads)
        endif()
    endif()
endif()

# --- Argon2 reference (Argon2id a BLAKE2b pro komponentu crypto) ------------------------------
# Referencni implementace PHC (RFC 9106) - mbedTLS 3.6 Argon2 ani BLAKE2b nema. Preklada se
# prenosna varianta ref.c (ne opt.c s SSE) a bez vlaken (ARGON2_NO_THREADS: drahy se pocitaji
# po sobe, vysledek je stejny). Verejne symboly ciziho kodu maji obecna jmena (initialize,
# finalize, blake2b ...), proto se makry prejmenuji na ithaca_3p_argon2_* - nesrazi se s jinou
# kopii Argon2 nebo BLAKE2 v aplikaci. Soubory v 3rd-party/argon2 se nemeni.
if(ITHACA_LIB_WITH_AP)
    ithaca_3p_require(argon2/src/argon2.c)
    set(_argon2_dir "${ITHACA_LIB_3RD_PARTY_DIR}/argon2")
    add_library(ithaca_3p_argon2 STATIC
        "${_argon2_dir}/src/argon2.c"
        "${_argon2_dir}/src/core.c"
        "${_argon2_dir}/src/encoding.c"
        "${_argon2_dir}/src/ref.c"
        "${_argon2_dir}/src/thread.c"
        "${_argon2_dir}/src/blake2/blake2b.c")
    add_library(ithaca::3p_argon2 ALIAS ithaca_3p_argon2)
    target_include_directories(ithaca_3p_argon2 SYSTEM PUBLIC "${_argon2_dir}/include" "${_argon2_dir}/src")
    target_compile_definitions(ithaca_3p_argon2 PUBLIC ARGON2_NO_THREADS)
    # Jmena z verejnych hlavicek argon2.h a blake2/blake2.h (vidi je i obalka v src/crypto).
    set(_argon2_public_symbols
        FLAG_clear_internal_memory argon2_ctx argon2_encodedlen argon2_error_message argon2_hash
        argon2_type2string argon2_verify argon2_verify_ctx
        argon2d_ctx argon2d_hash_encoded argon2d_hash_raw argon2d_verify argon2d_verify_ctx
        argon2i_ctx argon2i_hash_encoded argon2i_hash_raw argon2i_verify argon2i_verify_ctx
        argon2id_ctx argon2id_hash_encoded argon2id_hash_raw argon2id_verify argon2id_verify_ctx
        blake2b blake2b_final blake2b_init blake2b_init_key blake2b_init_param blake2b_long blake2b_update)
    # Vnitrni jmena (core.h, encoding.h): jen pri prekladu ciziho kodu, jinak by makra jako
    # "initialize" prepsala identifikatory v hlavickach C++.
    set(_argon2_private_symbols
        allocate_memory b64len clear_internal_memory copy_block decode_string encode_string
        fill_first_blocks fill_memory_blocks fill_segment finalize free_memory index_alpha
        init_block_value initial_hash initialize numlen secure_wipe_memory validate_inputs xor_block)
    foreach(_symbol IN LISTS _argon2_public_symbols)
        target_compile_definitions(ithaca_3p_argon2 PUBLIC "${_symbol}=ithaca_3p_argon2_${_symbol}")
    endforeach()
    foreach(_symbol IN LISTS _argon2_private_symbols)
        target_compile_definitions(ithaca_3p_argon2 PRIVATE "${_symbol}=ithaca_3p_argon2_${_symbol}")
    endforeach()
    set_target_properties(ithaca_3p_argon2 PROPERTIES C_STANDARD 99 C_STANDARD_REQUIRED ON)
    ithaca_3p_silence(ithaca_3p_argon2)
endif()
