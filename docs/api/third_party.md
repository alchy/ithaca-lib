# Cizí knihovny (`3rd-party/`)

## Účel

Cizí zdrojové kódy leží ve složce `3rd-party/` beze změn a jsou součástí Gitu; překlad nic
nestahuje. Verze, původ a licence jsou v [`3rd-party/VERSIONS.md`](../../3rd-party/VERSIONS.md).
Cíle CMake pro ně definuje soubor `cmake/ThirdParty.cmake` (mimo `3rd-party/`).

## Cíle CMake

Skutečná jména cílů mají předponu `ithaca_3p_`, aby se nesrazila se jmény v aplikacích; používají
se aliasy z tabulky.

| Alias | Druh | Knihovna | Staví se | Kdo ho smí linkovat |
|---|---|---|---|---|
| `ithaca::json` | INTERFACE | nlohmann/json | vždy | knihovna i aplikace |
| `ithaca::pocketfft` | INTERFACE | pocketfft (jednovláknově, `POCKETFFT_NO_MULTITHREADING`) | vždy | aplikace (legacy); knihovna ho nepoužívá |
| `ithaca::eigen` | INTERFACE | Eigen (`EIGEN_MPL2_ONLY`) | vždy | aplikace (legacy); knihovna ho nepoužívá |
| `ithaca::3p_doctest` | INTERFACE | doctest | vždy | testy (přes `ithaca::test_main`) |
| `ithaca::3p_stb` | INTERFACE | stb_image, stb_image_write | vždy | jen adaptér obrázků ve vrstvě `io` |
| `ithaca::3p_miniaudio` | INTERFACE | miniaudio | `ITHACA_LIB_WITH_AUDIO` | jen adaptér ve vrstvě `audio` |
| `ithaca::3p_rtmidi` | STATIC | RtMidi (CoreMIDI na macOS, WinMM na Windows) | `ITHACA_LIB_WITH_MIDI` | jen adaptér ve vrstvě `midi` |
| `ithaca::3p_glad` | STATIC | glad, OpenGL 3.3 core | `ITHACA_LIB_WITH_GUI` | jen vrstva `render` |
| `SDL3::SDL3-static` | STATIC | SDL3 (vlastní `CMakeLists.txt`) | `ITHACA_LIB_WITH_GUI` | jen vrstva `gui` |
| `ithaca::3p_imgui` | STATIC | Dear ImGui + backendy `sdl3` a `opengl3` | `ITHACA_LIB_WITH_GUI` | jen vrstva `gui` |
| `ithaca::3p_mbedtls` | STATIC | Mbed TLS 3.6 (PSA Crypto a klient TLS) | `ITHACA_LIB_WITH_APSSH` | jen komponenta `crypto` |
| `ithaca::3p_libssh` | **SHARED** (`apssh-libssh.dll` / `libapssh-libssh.so` / `.dylib`) | libssh 0.12 (LGPL-2.1) s vlastní soukromou kopií Mbed TLS | `ITHACA_LIB_WITH_APSSH_SSH` | jen komponenta `apssh_ssh` |

Cíle s `3p_` v názvu jsou vnitřní detail knihovny: vrstvy je linkují jako `PRIVATE` a žádná veřejná
hlavička z `include/ithaca/` cizí hlavičku nevkládá (architecture.md, kap. 0.2 bod 3).

## Pravidla

- Do `3rd-party/` se nezapisuje. Přizpůsobení se dělá definicemi a volbami v `cmake/ThirdParty.cmake`.
- Hlavičky cizích knihoven se přidávají jako `SYSTEM`, překládané cizí cíle mají varování vypnutá
  (`-w`, MSVC `/w`). Vlastní kód se překládá s `-Wall -Wextra` (MSVC `/W4`).
- Hlavičkové knihovny s implementací v makru (`STB_IMAGE_IMPLEMENTATION`,
  `STB_IMAGE_WRITE_IMPLEMENTATION`, `MINIAUDIO_IMPLEMENTATION`) smí implementaci vložit právě jeden
  `.cpp` – adaptér příslušné vrstvy. Do vzniku adaptérů to dělají jen smoke testy.

## Mbed TLS

- Cíl je definovaný v `cmake/ThirdParty.cmake` ze všech souborů `3rd-party/mbedtls/library/*.c`
  (vlastní CMake knihovny se nepoužívá). Soubory vypnutých modulů se přeloží jako prázdné.
- **Konfigurace** je v `src/crypto/mbedtls/ithaca_mbedtls_config.h` a knihovně se předává definicí
  `MBEDTLS_CONFIG_FILE`. Zapnuto jen to, co potřebuje komponenta [`crypto`](crypto.md): PSA Crypto
  (bez úložiště klíčů), SHA-256, HMAC, HKDF, ChaCha20-Poly1305, AES-256-GCM (s AES-NI / ARMv8 CE),
  křivky secp256r1 a Curve25519, ECDSA včetně deterministického (RFC 6979), ECDH, CTR-DRBG nad
  entropií systému.
- **Klient TLS** (`crypto::TlsClient`, transport apssh): TLS 1.3 a 1.2 jen jako klient
  (`MBEDTLS_SSL_CLI_C`), výměna klíče jen ECDHE (X25519, P-256, P-384) s AEAD, SNI, čtení
  certifikátů X.509 (RSA včetně PSS, ECDSA, SHA-256/384/512, PEM), zpětné volání pro důvěru
  (`MBEDTLS_X509_TRUSTED_CERTIFICATE_CALLBACK` – na Windows a macOS řetěz posuzuje systém),
  `MBEDTLS_USE_PSA_CRYPTO` (vyžaduje ho TLS 1.3), čas systému pro platnost certifikátů, čtení
  souborů (`MBEDTLS_FS_IO`, svazek CA na Linuxu).
- **Vypnuto zůstává:** server TLS, DTLS, obnova relace (tickets), renegociace, sady s CBC, PSK,
  zápis certifikátů, sokety mbedTLS (`MBEDTLS_NET_C` – síť dělá komponenta `net`), úložiště klíčů
  PSA, vlákna mbedTLS.
- mbedTLS se překládá **bez vlastních zámků** (`MBEDTLS_THREADING_C` je vypnuté); souběh řeší
  komponenta `crypto` jedním zámkem. Kdo by mbedTLS volal mimo `crypto`, musí to respektovat.
- Na Windows se linkují systémové knihovny `bcrypt` (zdroj entropie) a `crypt32` (úložiště
  důvěry), na macOS `Security.framework` a `CoreFoundation`.

## libssh

- **Proč sdílená knihovna:** libssh je pod LGPL-2.1, zbytek knihovny ne. LGPL chce, aby šla
  knihovna nahradit jinou verzí; nejjednodušší cesta je nelinkovat ji staticky. Cíl
  `ithaca::3p_libssh` je proto jediná cizí knihovna stavěná jako `SHARED` a vzniká vedle `apssh`
  v `<build>/apssh/`. Volba `ITHACA_LIB_WITH_APSSH_SSH` je **výchozí `OFF`** – sestavení pro relay
  a všechna ostatní sestavení libssh vůbec nepřekládají. Při šíření programu se přikládá
  `3rd-party/libssh/COPYING` a odkaz na zdrojové kódy (tento repozitář).
- Cíl je definovaný v `cmake/ThirdParty.cmake` ze souborů `3rd-party/libssh/src/*.c` (vlastní CMake
  libssh se nepoužívá, zdrojáky jsou beze změny). Ručně psaná konfigurace je v
  `src/apssh/ssh/libssh/config.h` (Windows, Linux, macOS), verze v `libssh/libssh_version.h`.
- **Kryptografie:** backend Mbed TLS (`HAVE_LIBMBEDCRYPTO`). Aby libssh neměnila konfiguraci
  komponenty `crypto`, překládá se pro ni **druhá, soukromá kopie Mbed TLS** (cíl
  `ithaca_3p_mbedtls_ssh`, konfigurace `ithaca_libssh_mbedtls_config.h`: navíc zámky
  `MBEDTLS_THREADING_C`, SHA-1, MD5, CTR/CBC, P-521, zápis klíčů) a linkuje se staticky dovnitř
  sdílené knihovny se skrytými symboly. Ven jdou jen funkce libssh (`LIBSSH_API`).
- Z libssh se nepřekládá `src/threads/mbedtls.c` (ve verzi 0.12.2 jeho větev pro
  `MBEDTLS_THREADING_ALT` nevrací hodnotu a inicializace knihovny na Windows selže); nahrazuje ho
  `src/apssh/ssh/libssh/threads_mbedtls.c`.
- libssh nečte žádné soubory uživatele: konfigurace `ssh_config`, `known_hosts` ani klíče z `~/.ssh`
  (zpracování konfigurace je vypnuté volbami relace, cesty v `config.h` míří na neexistující složku).
- Velikost: `apssh-libssh.dll` má na Windows (MSVC, Release) asi 0,8 MB včetně Mbed TLS.

## Známé obezličky

| Knihovna | Problém | Řešení (mimo `3rd-party/`) |
|---|---|---|
| Eigen 3.3.7 | používá `std::result_of`, které C++20 odstranilo; s novým libc++ se nepřeloží | definice `EIGEN_HAS_STD_RESULT_OF=0` na cíli `ithaca::eigen` (Eigen použije vlastní náhradu) |
| RtMidi | na Windows přidává ke jménu portu pořadové číslo | definice `RTMIDI_DO_NOT_ENSURE_UNIQUE_PORTNAMES`; jedinečnost jmen řeší vrstva `midi` |
| SDL3 | podsystémy, které knihovna nepoužívá | vypnuto `SDL_AUDIO`, `SDL_CAMERA`, `SDL_SENSOR`, `SDL_HAPTIC`, testy, příklady a instalace; joystick zůstává (potřebuje ho backend ImGui) |
| libssh 0.12.2 | `src/threads/mbedtls.c`: větev `MBEDTLS_THREADING_ALT` nevrací hodnotu → `ssh_init` na Windows selže | soubor se nepřekládá, nahrazuje ho `src/apssh/ssh/libssh/threads_mbedtls.c` |
| libssh 0.12.2 | volba `SSH_OPTIONS_FD` bere jen dolních 16 bitů popisovače a soket při `ssh_disconnect` nezavírá | klient popisovač nad 65535 odmítne; soket zavírá most komponenty `apssh_ssh` (`src/apssh/ssh/bridge.h`) |
| ImGui / OpenGL na macOS | OpenGL je označené jako zastaralé | definice `GL_SILENCE_DEPRECATION` na cíli ImGui |

## Testy

Smoke testy v `tests/third_party/` (`test_third_party_*`) ověřují, že se každá knihovna přeloží,
slinkuje a základní volání funguje. Popis je v [README.md](../README.md).
