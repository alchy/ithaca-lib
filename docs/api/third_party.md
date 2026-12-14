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
| `ithaca::3p_libssh` | STATIC | libssh 0.12 (LGPL-2.1) nad `ithaca::3p_mbedtls` | `ITHACA_LIB_WITH_APSSH_SSH` | jen komponenta `apssh_ssh` |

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

- **Statická knihovna:** cíl `ithaca::3p_libssh` je `STATIC` – libssh je celá uvnitř programu
  `apssh` a uvnitř sdílené knihovny `apssh` (C API, Python); vedle nich neleží žádný další soubor.
  Sdílená varianta (`apssh-libssh`) už není: znamenala by druhou kopii Mbed TLS a dvě cesty
  sestavení. Volba `ITHACA_LIB_WITH_APSSH_SSH` je **výchozí `OFF`** – sestavení pro relay a všechna
  ostatní sestavení libssh vůbec nepřekládají a jejich Mbed TLS se nemění.
- **Symboly ven nejdou:** libssh se překládá s `LIBSSH_STATIC` a skrytou viditelností. Sdílená
  knihovna `apssh` exportuje dál jen `apssh_*` (Windows: jen funkce s `APSSH_API`; Linux: seznam
  exportů a `--exclude-libs,ALL`; macOS: seznam exportů) – hlídá to `test_apssh_python`
  (Linux a macOS přes `nm`).
- Cíl je definovaný v `cmake/ThirdParty.cmake` ze souborů `3rd-party/libssh/src/*.c` (vlastní CMake
  libssh se nepoužívá, zdrojáky jsou beze změny). Ručně psaná konfigurace je v
  `src/apssh/ssh/libssh/config.h` (Windows, Linux, macOS), verze v `libssh/libssh_version.h`.
- **Kryptografie – jedna kopie Mbed TLS:** backend Mbed TLS (`HAVE_LIBMBEDCRYPTO`) nad cílem
  `ithaca::3p_mbedtls`, tedy nad stejnou kopií, jakou používá `crypto` (dvě kopie by se při
  statickém linkování střetly). Sestavení s SSH k jeho konfiguraci přidá doplněk
  `src/crypto/mbedtls/ithaca_mbedtls_ssh_config.h` (`MBEDTLS_USER_CONFIG_FILE`): zámky vláken
  `MBEDTLS_THREADING_C`, SHA-1, MD5, SHA-224, režim CTR, generování prvočísel, zápis klíčů, texty
  chyb. **Komponentě `crypto` nic neubírá a nabídku klienta TLS nemění** – proto v doplňku záměrně
  není režim CBC ani křivka P-521 (TLS by je začal nabízet); SSH je nepotřebuje, komponenta
  `apssh_ssh` nabízí výslovný seznam algoritmů ([apssh-ssh](../protocols/apssh-ssh.md)).
- **Zámky Mbed TLS:** libssh má jeden generátor náhodných čísel pro všechna spojení, proto Mbed TLS
  potřebuje vlastní zámky. Na Windows je dává `src/crypto/mbedtls/ithaca_mbedtls_threading.c`
  (`MBEDTLS_THREADING_ALT` nad `SRWLOCK`), jinde pthread. Zapíná je jedno volání
  `ithaca_mbedtls_threading_setup()` – volá ho `crypto` (před `psa_crypto_init`) i napojení libssh;
  provede se jednou za proces a zámky se už neruší. `crypto` si dál zamyká i sama.
- Z libssh se nepřekládá `src/threads/mbedtls.c` (ve verzi 0.12.2 jeho větev pro
  `MBEDTLS_THREADING_ALT` nevrací hodnotu a inicializace knihovny na Windows selže; navíc by zámky
  společné Mbed TLS při `ssh_finalize` zrušil); nahrazuje ho
  `src/apssh/ssh/libssh/threads_mbedtls.c`, který také inicializuje PSA Crypto (se
  `MBEDTLS_USE_PSA_CRYPTO` přes ni počítá vrstva PK).
- libssh nečte žádné soubory uživatele: konfigurace `ssh_config`, `known_hosts` ani klíče z `~/.ssh`
  (zpracování konfigurace je vypnuté volbami relace, cesty v `config.h` míří na neexistující složku).

### Licence libssh při statickém připojení (LGPL-2.1, §6)

Rozhodnutí uživatele (2026-12-13): libssh se linkuje staticky; program se neprodává a zdroje jsou
veřejné. LGPL-2.1 to dovoluje (§6), pokud **každý, kdo dostane soubor obsahující libssh** – program
`apssh`, sdílenou knihovnu `apssh` nebo balíček Pythonu s ní – dostane i toto:

| Co | Kde to je / kam to patří |
|---|---|
| **Text licence** LGPL-2.1 | `3rd-party/libssh/COPYING`. Sestavení ho kopíruje vedle programu jako `LICENSE-libssh.txt` (`<build>/examples/apssh/`), `cmake --install … --component apssh` do `licenses/LICENSE-libssh.txt`. Šíří se **spolu se souborem** (v archivu ke stažení, vedle programu) |
| **Upozornění**, že program obsahuje libssh a že se na ni vztahuje LGPL-2.1 | soubor „čti mě“ nebo stránka, ze které se program stahuje: „Program obsahuje knihovnu libssh 0.12.2 (© autoři libssh, viz `AUTHORS`), licence GNU LGPL 2.1 – text v `LICENSE-libssh.txt`.“ Kdyby program při běhu vypisoval autorská práva, patří tam i toto (dnes nic takového nevypisuje) |
| **Zdroje libssh** v použité podobě | `3rd-party/libssh/` (beze změny proti vydání 0.12.2, viz `3rd-party/VERSIONS.md`) a naše soubory v `src/apssh/ssh/libssh/` |
| **Možnost libssh upravit a program slinkovat znovu** (§6a) | zdroje **celého programu** veřejně na **přesném commitu**, ze kterého soubor vznikl (repozitář aplikace i `ithaca-lib` jako jeho součást), a **postup sestavení** – přesné volby jsou níže. U stahovaného souboru proto vždy uvést odkaz na repozitář a commit (čti mě, stránka stahování; nejlépe i výpis `apssh` o verzi) |
| Podmínky zbytku programu | nesmějí zakazovat úpravu pro vlastní potřebu ani zpětný rozbor kvůli ladění takových úprav (§6). Repozitář zatím nemá vlastní soubor licence – až vznikne, musí s tím počítat |

Zdroje musí zůstat dostupné stejnou cestou jako soubor (stahují-li se ze stejného místa, stačí
odkaz vedle něj). Kdo libssh upraví, nahradí obsah `3rd-party/libssh/` a sestaví znovu:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release \
      -DITHACA_LIB_WITH_APSSH=ON -DITHACA_LIB_WITH_APSSH_SSH=ON \
      -DITHACA_LIB_WITH_GUI=OFF -DITHACA_LIB_WITH_AUDIO=OFF -DITHACA_LIB_WITH_MIDI=OFF -DITHACA_LIB_WITH_VIEW3D=OFF \
      -DITHACA_LIB_BUILD_TESTS=OFF
cmake --build build --target apssh          # program: build/examples/apssh/apssh[.exe]
```

Na Windows se pro stahovaný program přidává `-DCMAKE_MSVC_RUNTIME_LIBRARY=MultiThreaded` (běhová
knihovna C uvnitř programu). Mbed TLS je pod Apache-2.0 (`3rd-party/mbedtls/LICENSE`) – text
licence se přikládá také.

## Známé obezličky

| Knihovna | Problém | Řešení (mimo `3rd-party/`) |
|---|---|---|
| Eigen 3.3.7 | používá `std::result_of`, které C++20 odstranilo; s novým libc++ se nepřeloží | definice `EIGEN_HAS_STD_RESULT_OF=0` na cíli `ithaca::eigen` (Eigen použije vlastní náhradu) |
| RtMidi | na Windows přidává ke jménu portu pořadové číslo | definice `RTMIDI_DO_NOT_ENSURE_UNIQUE_PORTNAMES`; jedinečnost jmen řeší vrstva `midi` |
| SDL3 | podsystémy, které knihovna nepoužívá | vypnuto `SDL_AUDIO`, `SDL_CAMERA`, `SDL_SENSOR`, `SDL_HAPTIC`, testy, příklady a instalace; joystick zůstává (potřebuje ho backend ImGui) |
| libssh 0.12.2 | `src/threads/mbedtls.c`: větev `MBEDTLS_THREADING_ALT` nevrací hodnotu → `ssh_init` na Windows selže | soubor se nepřekládá, nahrazuje ho `src/apssh/ssh/libssh/threads_mbedtls.c` |
| libssh 0.12.2 | kód šifer CBC volá `mbedtls_cipher_set_padding_mode`, kterou Mbed TLS bez režimu CBC nemá | `src/apssh/ssh/libssh/mbedtls_missing.c` ji dodává jako funkci vracející chybu; šifry CBC se nenabízejí |
| libssh 0.12.2 | volba `SSH_OPTIONS_FD` bere jen dolních 16 bitů popisovače a soket při `ssh_disconnect` nezavírá | klient popisovač nad 65535 odmítne; soket zavírá most komponenty `apssh_ssh` (`src/apssh/ssh/bridge.h`) |
| ImGui / OpenGL na macOS | OpenGL je označené jako zastaralé | definice `GL_SILENCE_DEPRECATION` na cíli ImGui |

## Testy

Smoke testy v `tests/third_party/` (`test_third_party_*`) ověřují, že se každá knihovna přeloží,
slinkuje a základní volání funguje. Popis je v [README.md](../README.md).
