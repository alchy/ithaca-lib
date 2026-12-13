# Dokumentace `ithaca-lib`

`ithaca-lib` je sdílená vrstvená knihovna projektu Ithaca (C++20, nejnižší vrstvy C11) pro macOS
a Windows. Tato stránka je rozcestník: co kde najdete a jak knihovnu přeložit.

## Co kde je

| Dokument | Obsah |
|---|---|
| [architecture.md](architecture.md) | závazný návrh: vrstvy, směr závislostí, vlákna, pravidla, pořadí stavby (milníky M0–M9) |
| [layers.json](layers.json) | strojová podoba povolených závislostí mezi komponentami; hlídá ji test `test_layers` |
| [api/third_party.md](api/third_party.md) | cizí knihovny: cíle CMake, kde se smí vkládat, známé obezličky |
| [api/hooks.md](api/hooks.md) | `ithaca::hooks`: kontrakty hook vrstvy (snímek stavu, parametry, příkazy, služby, úlohy a zámky) |
| [api/view.md](api/view.md) | `ithaca::view`: kontrakt kreslení a ovládání bez ImGui (`Ui`, `Canvas`, mřížka, vstup) a inventura ImGui → `view` |
| [api/testkit.md](api/testkit.md) | `ithaca::testkit`: testy stránek bez okna (`RecordingUi`, `ProbeCanvas`, falešné hooky, golden soubory) |
| [api/render.md](api/render.md) | `ithaca::render_api`, `ithaca::render`: rozhraní rendereru bez typů OpenGL (textury, sítě, body a úsečky ve 3D, cíle mimo obrazovku), renderer v paměti, implementace nad OpenGL 3.3 |
| [api/gui.md](api/gui.md) | `ithaca::gui`: okno a smyčka aplikace (`runApp`, `AppHost`), motivy, písma, obrázky s aktualizací z jiného vlákna, dialogy, běh bez okna, rozsah `view::Ui` nad ImGui |
| [api/view3d.md](api/view3d.md) | `ithaca::view3d_core`, `ithaca::view3d`: kamera, výběr a omezení tahu bodů, stereo dvojice (matematika bez okna) a 3D pohled `Viewport` se split-screen mockupem stereoskopie |
| [api/tasks.md](api/tasks.md) | `ithaca::tasks`: správce úloh (strop vláken, fronta, zámky dat, doručení v `pump()`) a služby (příkazy za běhu, snímky s verzí) |
| [api/process.md](api/process.md) | `ithaca::process`: podproces, JSON Lines, jednorázová úloha v Pythonu, trvalý pracovní proces |
| [api/workflow.md](api/workflow.md) | `ithaca::workflow`: modul kroku, registr kroků, stav z hlaviček artefaktů, relace, příkazová řádka kroku |
| [api/crypto.md](api/crypto.md) | `ithaca::crypto` (jen s `ITHACA_LIB_WITH_APSSH`): obálka nad mbedTLS – SHA-256, HMAC, HKDF, AEAD, X25519, P-256 (deterministický ECDSA, ECDH), náhoda, tajné bajty; port identity zařízení `DeviceKeys` |
| [apssh/design.md](apssh/design.md) | `ithaca::apssh`: zadání protokolu apssh – vrstvy L0–L6 (síť, kryptografie, identita, služba, API pro C++ i Python), řezy R1–R8; zdroj pravdy pro projekt apssh |
| [protocols/apssh-messages.md](protocols/apssh-messages.md) | katalog řídicích zpráv apssh (zařízení ↔ `apssh-relay`), chybové kódy |
| [protocols/job-events.md](protocols/job-events.md) | protokol `ithaca-job-events/1` mezi aplikací a podprocesem (závazně) |
| [guides/writing-a-page.md](guides/writing-a-page.md) | jak napsat stránku GUI proti `view::Ui` a hook vrstvě a otestovat ji bez okna |
| [guides/m3b-trial-port.md](guides/m3b-trial-port.md) | brána M3b: zkušební přepis stránky legacy a panelu editoru, kritéria zmrazení kontraktu |
| [guides/cmake-helpers.md](guides/cmake-helpers.md) | funkce CMake pro aplikace: `ithaca_add_executable` (manifest UTF-8), `ithaca_lib_require`, `ithaca_generate_registry` |
| [guides/file-header.md](guides/file-header.md) | povinná hlavička zdrojového souboru (`@component`, `@purpose`, `@depends`) a lint |
| [code-map/](code-map/README.md) | mapa kódu generovaná nástrojem `tools/codemap.py` |
| [orchestrator-api.md](orchestrator-api.md) | REST API orchestrátoru (není součástí knihovny) |
| [`../3rd-party/VERSIONS.md`](../3rd-party/VERSIONS.md) | verze, původ a licence zkopírovaných cizích knihoven |

Stránky jednotlivých vrstev (`api/<vrstva>.md`) vznikají vždy ve stejném milníku jako vrstva.
Referenční pravdou API jsou veřejné hlavičky v `include/ithaca/`.

## Stav

Hotový je milník **M0 – kostra**: kořenový CMake s volbami, cíle cizích knihoven, první kus
`ithaca::core` (verze knihovny, `#include <ithaca/core/version.h>`), testy v CTestu a wrapper.

## Jak přeložit a otestovat

Potřebujete `cmake` (3.22+), překladač C++20 a `ninja` (nebo `make`). Překlad nic nestahuje.

```
./ithaca-lib-run.sh          # zkontroluje nástroje, přeloží, co je potřeba, a pustí testy
./ithaca-lib-run.sh build    # jen překlad
./ithaca-lib-run.sh test     # překlad a testy
./ithaca-lib-run.sh clean    # smaže build/ a vše přeloží a otestuje znovu
./ithaca-lib-run.sh help
```

Na Windows (MSVC, Visual Studio 2022 nebo Build Tools; prostředí překladače si skript najde sám):

```
.\ithaca-lib-run.ps1                                  # přeloží a pustí testy (bez okna, zvuku, MIDI a 3D)
.\ithaca-lib-run.ps1 build
.\ithaca-lib-run.ps1 test
.\ithaca-lib-run.ps1 clean -DITHACA_LIB_WITH_APSSH=ON  # volby CMake se předají konfiguraci
```

Na Windows je ověřené jen sestavení bez okna, zvuku, MIDI a 3D (výchozí volby skriptu); složka
sestavení je `build-win/`.

Sestavení leží v `build/`, logy v `logs/ithaca-lib-build.log` a `logs/ithaca-lib-test.log`.
Počet vláken překladu určuje `ITHACA_LIB_JOBS` (výchozí 8).

Ručně bez wrapperu:

```
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build -j 8
ctest --test-dir build --output-on-failure
```

Volby CMake (výchozí `ON`): `ITHACA_LIB_WITH_GUI`, `ITHACA_LIB_WITH_AUDIO`, `ITHACA_LIB_WITH_MIDI`,
`ITHACA_LIB_WITH_VIEW3D` a `ITHACA_LIB_BUILD_TESTS` (zapnuté jen když je knihovna kořenový projekt).
Volba `ITHACA_LIB_WITH_APSSH` (výchozí `OFF`) zapíná komponenty protokolu apssh a jejich cizí knihovny
(zatím `ithaca::crypto` nad mbedTLS). Sestavení pro terminálový režim a relay na Linuxu:

```
cmake -S . -B build-apssh -G Ninja -DITHACA_LIB_WITH_APSSH=ON \
      -DITHACA_LIB_WITH_GUI=OFF -DITHACA_LIB_WITH_AUDIO=OFF -DITHACA_LIB_WITH_MIDI=OFF -DITHACA_LIB_WITH_VIEW3D=OFF
cmake --build build-apssh -j 8 && ctest --test-dir build-apssh
```

Rychlé sestavení bez okna, zvuku a MIDI (nepřekládá SDL3, ImGui, miniaudio ani RtMidi):

```
cmake -S . -B build-min -G Ninja -DITHACA_LIB_WITH_GUI=OFF -DITHACA_LIB_WITH_AUDIO=OFF -DITHACA_LIB_WITH_MIDI=OFF
cmake --build build-min -j 8 && ctest --test-dir build-min
```

### Testy

| Test | Co ověřuje |
|---|---|
| `test_core_version` | verze knihovny (`ithaca::core::versionString`) |
| `test_third_party_json`, `_pocketfft`, `_eigen`, `_stb` | hlavičkové cizí knihovny se přeloží a počítají správně |
| `test_third_party_miniaudio` | kontext zvuku a výčet zařízení (bez přehrávání; bez zařízení projde s poznámkou) |
| `test_third_party_rtmidi` | výčet MIDI portů (CoreMIDI / WinMM) |
| `test_third_party_gui_window` | SDL3 + OpenGL 3.3 core (glad) + ImGui: skryté okno, písmo Inter, tři snímky; bez displeje se **přeskočí** (návratový kód 77) |
| `test_crypto_*` | jen s `ITHACA_LIB_WITH_APSSH`: známé vektory (RFC, NIST) a negativní případy komponenty `crypto`, viz [api/crypto.md](api/crypto.md) |
| `test_layers` | hlavičky souborů a pravidla vrstev (`tools/codemap.py --lint --layers docs/layers.json`) |

## Jak knihovnu připojit z aplikace

```cmake
set(ITHACA_LIB_WITH_AUDIO OFF)   # volby se nastaví před připojením
add_subdirectory(${ITHACA_LIB_DIR} ${CMAKE_BINARY_DIR}/ithaca-lib EXCLUDE_FROM_ALL)
target_link_libraries(my-app PRIVATE ithaca::core)
```

Podrobnosti (hledání složky knihovny, pre-build synchronizace ve wrapperu) jsou v
[architecture.md](architecture.md), kap. 1.5.
