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
#   ithaca::3p_glad       STATIC     zavadec OpenGL 3.3 core                      [WITH_GUI]
#   SDL3::SDL3-static     STATIC     SDL3 (vlastni CMakeLists v 3rd-party/sdl3)   [WITH_GUI]
#   ithaca::3p_imgui      STATIC     Dear ImGui + backendy sdl3 a opengl3         [WITH_GUI]
#   ithaca::3p_mbedtls    STATIC     mbedTLS 3.6 (PSA Crypto, bez TLS)            [WITH_APSSH]
#   ithaca::3p_libssh     SHARED     libssh 0.12 se soukromou kopii mbedTLS (LGPL) [WITH_APSSH_SSH]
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

    # Dear ImGui: jadro + backendy SDL3 a OpenGL3. Cil je definovany tady, ne v 3rd-party/.
    ithaca_3p_require(imgui/imgui.cpp)
    set(_imgui_dir "${ITHACA_LIB_3RD_PARTY_DIR}/imgui")
    add_library(ithaca_3p_imgui STATIC
        "${_imgui_dir}/imgui.cpp"
        "${_imgui_dir}/imgui_draw.cpp"
        "${_imgui_dir}/imgui_tables.cpp"
        "${_imgui_dir}/imgui_widgets.cpp"
        "${_imgui_dir}/imgui_demo.cpp"
        "${_imgui_dir}/backends/imgui_impl_sdl3.cpp"
        "${_imgui_dir}/backends/imgui_impl_opengl3.cpp")
    add_library(ithaca::3p_imgui ALIAS ithaca_3p_imgui)
    target_include_directories(ithaca_3p_imgui SYSTEM PUBLIC "${_imgui_dir}" "${_imgui_dir}/backends")
    target_link_libraries(ithaca_3p_imgui PUBLIC SDL3::SDL3-static)
    target_compile_features(ithaca_3p_imgui PRIVATE cxx_std_17)
    ithaca_3p_silence(ithaca_3p_imgui)
    if(APPLE)
        # OpenGL je na macOS oznacene jako zastarale; backend opengl3 ho pouziva.
        target_compile_definitions(ithaca_3p_imgui PRIVATE GL_SILENCE_DEPRECATION)
    endif()
endif()

# --- mbedTLS (kryptografie protokolu apssh) --------------------------------------------------
# Jedna staticka knihovna ze vsech souboru library/*.c; co se preklada, urcuje konfiguracni
# soubor src/crypto/mbedtls/ithaca_mbedtls_config.h (soubory vypnutych modulu jsou prazdne).
# Vlastni CMakeLists mbedTLS se nepouziva (neni zkopirovan) - cil je definovany tady.
if(ITHACA_LIB_WITH_APSSH)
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
endif()

# --- libssh (SSH pro vrstvu L3 protokolu apssh) ---------------------------------------------------
# LGPL-2.1: stavi se jako SAMOSTATNA SDILENA knihovna apssh-libssh (apssh-libssh.dll /
# libapssh-libssh.so / .dylib) a ostatni cile se na ni jen dynamicky odkazuji - uzivatel ji muze
# nahradit vlastnim prekladem. Kryptografii si nese s sebou: soukromy preklad zdroju mbedTLS s
# konfiguraci src/apssh/ssh/libssh/ithaca_libssh_mbedtls_config.h (symboly zustavaji uvnitr knihovny,
# s kopii v ithaca::3p_mbedtls se nepotkaji). Vlastni CMake libssh se nepouziva (neni zkopirovan):
# seznam zdroju odpovida jeho src/CMakeLists.txt pro WITH_MBEDTLS, WITH_SERVER, WITH_SFTP a bez
# zlib, GSSAPI, GEX a NaCl; config.h je rucne psany v src/apssh/ssh/libssh/.
if(ITHACA_LIB_WITH_APSSH_SSH)
    ithaca_3p_require(libssh/src/session.c)
    set(_libssh_dir "${ITHACA_LIB_3RD_PARTY_DIR}/libssh")
    set(_libssh_glue "${ITHACA_LIB_SOURCE_DIR}/src/apssh/ssh/libssh")

    add_library(ithaca_3p_mbedtls_ssh STATIC ${_mbedtls_sources})
    target_include_directories(ithaca_3p_mbedtls_ssh SYSTEM PUBLIC "${_mbedtls_dir}/include" "${_libssh_glue}")
    target_include_directories(ithaca_3p_mbedtls_ssh PRIVATE "${_mbedtls_dir}/library")
    target_compile_definitions(ithaca_3p_mbedtls_ssh PUBLIC MBEDTLS_CONFIG_FILE="ithaca_libssh_mbedtls_config.h")
    set_target_properties(ithaca_3p_mbedtls_ssh PROPERTIES
        C_STANDARD 99 C_STANDARD_REQUIRED ON POSITION_INDEPENDENT_CODE ON C_VISIBILITY_PRESET hidden)
    ithaca_3p_silence(ithaca_3p_mbedtls_ssh)
    if(WIN32)
        target_link_libraries(ithaca_3p_mbedtls_ssh PUBLIC bcrypt)
    endif()

    set(_libssh_names
        agent auth base64 bignum buffer callbacks channels client config connect connector crypto_common
        curve25519 sntrup761 dh ecdh error getpass gzip hybrid_mlkem init kdf kex known_hosts knownhosts legacy
        log match messages misc mlkem options packet packet_cb packet_crypt pcap pki pki_context
        pki_container_openssh poll session scp socket string threads ttyopts wrapper config_parser token
        pki_ed25519_common external/bcrypt_pbkdf external/blowfish
        # backend mbedTLS (threads/mbedtls.c nahrazuje src/apssh/ssh/libssh/threads_mbedtls.c)
        threads/noop libmbedcrypto mbedcrypto_missing pki_mbedcrypto ecdh_mbedcrypto getrandom_mbedcrypto
        md_mbedcrypto dh_key pki_ed25519 curve25519_mbedcrypto external/ed25519 external/fe25519
        external/ge25519 external/sc25519 external/sntrup761 mlkem_native external/libcrux_mlkem768_sha3
        # sftp a server
        sftp sftp_common sftp_aio sftpserver server bind bind_config)
    if(WIN32)
        list(APPEND _libssh_names threads/winlocks)
    else()
        list(APPEND _libssh_names threads/pthread)
    endif()
    set(_libssh_sources "${_libssh_glue}/threads_mbedtls.c")
    foreach(_name IN LISTS _libssh_names)
        list(APPEND _libssh_sources "${_libssh_dir}/src/${_name}.c")
    endforeach()

    add_library(ithaca_3p_libssh SHARED ${_libssh_sources})
    add_library(ithaca::3p_libssh ALIAS ithaca_3p_libssh)
    # config.h a libssh/libssh_version.h jsou v _libssh_glue; verejne hlavicky v include/.
    target_include_directories(ithaca_3p_libssh SYSTEM PUBLIC "${_libssh_dir}/include" "${_libssh_glue}")
    target_link_libraries(ithaca_3p_libssh PRIVATE ithaca_3p_mbedtls_ssh)
    set_target_properties(ithaca_3p_libssh PROPERTIES
        OUTPUT_NAME apssh-libssh
        DEFINE_SYMBOL LIBSSH_EXPORTS
        C_STANDARD 99 C_STANDARD_REQUIRED ON
        C_VISIBILITY_PRESET hidden
        # Vedle sdilene knihovny apssh: jedna slozka pro vse, co se nacita za behu.
        RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/apssh"
        LIBRARY_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/apssh"
        ARCHIVE_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/apssh")
    ithaca_3p_silence(ithaca_3p_libssh)
    if(WIN32)
        target_compile_definitions(ithaca_3p_libssh PRIVATE _CRT_NONSTDC_NO_WARNINGS)
        target_link_libraries(ithaca_3p_libssh PRIVATE iphlpapi ws2_32)
    else()
        target_compile_definitions(ithaca_3p_libssh PRIVATE _GNU_SOURCE)
        set(THREADS_PREFER_PTHREAD_FLAG ON)
        find_package(Threads REQUIRED)
        target_link_libraries(ithaca_3p_libssh PRIVATE Threads::Threads)
        if(NOT APPLE)
            # Symboly soukrome kopie mbedTLS nesmi ven (ani se nesmi vazat na jinou kopii v procesu).
            target_link_options(ithaca_3p_libssh PRIVATE "LINKER:--exclude-libs,ALL")
        endif()
    endif()
    include(GNUInstallDirs)
    install(TARGETS ithaca_3p_libssh EXCLUDE_FROM_ALL COMPONENT apssh
        RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}"
        LIBRARY DESTINATION "${CMAKE_INSTALL_LIBDIR}"
        ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}")
endif()
