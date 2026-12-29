# ithaca-lib

Sdílená vrstvená knihovna projektu Ithaca: C++20 (nejnižší vrstvy C11), CMake, pro macOS, Windows
a Linux. Aplikace si ji připojí přes `add_subdirectory` a linkují jen ty vrstvy, které potřebují.
Cizí kód je zkopírovaný v `3rd-party/` – **překlad nic nestahuje**.

Podrobná dokumentace je v [`docs/`](docs/README.md); tato stránka je jen úvod.

## Zásady

- **Vrstvy a závislost jen směrem dolů.** Každý soubor má hlavičku (`@component`, `@purpose`,
  `@depends`); povolené závislosti jsou v [`docs/layers.json`](docs/layers.json) a hlídá je test
  `test_layers`.
- **Port + adaptér.** Systém a cizí knihovny jsou schované za rozhraním; testy dosazují paměť
  nebo falešnou implementaci.
- **Chyby jako hodnoty** (`Result<T>`, `Status`), žádné výjimky přes hranici knihovny.
- **Každá komponenta má testy a stránku** v [`docs/api/`](docs/api); referenční pravdou API jsou
  veřejné hlavičky v `include/ithaca/`.
- Závazný návrh: [`docs/architecture.md`](docs/architecture.md).

## Komponenty

| Cíl CMake | Co dává | Stránka |
|---|---|---|
| `ithaca::core` | chyby jako hodnoty (s volným upřesněním `subcode`), verze, logger, nástroje (adresář konfigurace, zpráva o pádu, i18n, UTF-8 validace + deterministické NFC bez ICU, sanitizace názvů souborů `safe_filename.h`), kódování textu Base32 / Crockford (včetně bitového proudu a `StrictCaseInsensitive`) / Base45; `core/c_buffer.h`, `core/c_abi_guard.h` a podmíněné `core/jni_raii.h` pro vlastní C ABI / JNI | [core](docs/api/core.md), [log](docs/api/log.md), [util](docs/api/util.md) |
| `ithaca::io` | soubory za rozhraním `Vfs`, JSON, předvolby, obrázek v paměti, soukromý soubor (zápis, fail-closed čtení, skartace) | [io](docs/api/io.md) |
| `ithaca::artifact` | normalizovaný soubor mezi moduly (hlavička + přílohy, atomický zápis) | [artifact](docs/api/artifact.md) |
| `ithaca::hooks`, `ithaca::view` | kontrakty mezi logikou a GUI; kreslení a ovládání bez ImGui | [hooks](docs/api/hooks.md), [view](docs/api/view.md) |
| `ithaca::tasks`, `ithaca::process`, `ithaca::workflow` | úlohy na pozadí a služby, podprocesy, kroky workflow | [tasks](docs/api/tasks.md), [process](docs/api/process.md), [workflow](docs/api/workflow.md) |
| `ithaca::audio_port`, `ithaca::audio`, `ithaca::midi_port`, `ithaca::midi` | zvuk (miniaudio) a MIDI (RtMidi) za porty | [audio](docs/api/audio.md), [midi](docs/api/midi.md) |
| `ithaca::render_api`, `ithaca::render` | rozhraní rendereru bez typů grafického API (včetně `nativeTextureHandle`) a implementace OpenGL 3.3 | [render](docs/api/render.md) |
| `ithaca::gui_core`, `ithaca::gui`, `ithaca::gui_embedded` | sdílené jádro widgetů/písem/motivů s izolací instancí, samostatné okno (SDL3 + OpenGL 3.3) a vložený pohled `EmbeddedView` pro DAW pluginy (Metal na macOS, Win32 + Direct3D 11 na Windows, bez SDL3 a OpenGL) | [gui](docs/api/gui.md) |
| `ithaca::view3d_core`, `ithaca::view3d` | matematika 3D pohledu a viewport | [view3d](docs/api/view3d.md) |
| `ithaca::testkit` | testy stránek bez okna, soubory v paměti, falešný renderer | [testkit](docs/api/testkit.md) |
| `ithaca::ap_testkit` | testy kódu nad relací ap: `sessionPair()` – dvě propojené relace v paměti (jen s ap) | [testkit](docs/api/testkit.md#relace-v-paměti-ap_testkit) |
| `ithaca::crypto` | obálka nad mbedTLS (SHA-256 i po částech, HMAC-SHA1/256/512, HKDF, PBKDF2-HMAC-SHA256/512, AEAD včetně sans-I/O stránkového/chunkovaného kodeku `aead_pages.h`, X25519, P-256) a referenčním Argon2 (Argon2id, BLAKE2b), port identity zařízení `DeviceKeys` a C11 callback továrna `c_device_keys.h`, klient TLS s ověřením certifikátu úložištěm systému | [crypto](docs/api/crypto.md) |
| `ithaca::net` | sokety TCP (Winsock, BSD sokety): spojení podle jména, neblokující čtení a zápis, čekání s budíkem | [net](docs/api/net.md) |
| `ithaca::ap_codec` | přísné deterministické CBOR, hex, UTF-8 | [ap_codec](docs/api/ap_codec.md) |
| `ithaca::ap_events` | deterministický log protokolu ap (katalog událostí, kodér) | [ap_events](docs/api/ap_events.md) |
| `ithaca::ap_secure` | bezpečný kanál ap bez I/O: Noise NK a NN, rámce, otisky, obalení tajemství, zapečetění pro zařízení (`sealToDevice`) | [ap_secure](docs/api/ap_secure.md) |
| `ithaca::ap_identity` | seznam zařízení účtu bez I/O: formát, podpis, pravidla přijetí | [ap_identity](docs/api/ap_identity.md) |
| `ithaca::ap_control` | řídicí spojení bez I/O: typované zprávy, automat zařízení `ControlClient`, automat relay `ControlServer` (příkazy a výsledky); relace mezi zařízeními nad datovou nohou `DeviceSession` | [ap_control](docs/api/ap_control.md) |
| `ithaca::ap_transport` | transport k relay (L1): port `Link`, vlastní klient WebSocketu přes TLS, HTTP GET, vlákno spojení s opakováním pokusů | [ap_transport](docs/api/ap_transport.md) |
| `ithaca::ap_connection` | spojení nad skutečnou sítí: `fetchCompat`, řídicí spojení `ControlConnection`, relace nad datovou nohou `SessionConnection` | [ap_connection](docs/api/ap_connection.md) |
| `ithaca::ap_profile` | profil zařízení na disku: identita, nastavení, účet, připnutý klíč služby, zámek | [ap_profile](docs/api/ap_profile.md) |
| `ithaca::ap_device` | **fasáda L6**: `Device` – zařízení s profilem, spojením a relacemi; registrace, přidání zařízení, seznam, odvolání; rozhraní pro klientské i serverové aplikace; relace `Session` v samostatné hlavičce `session.h` s probuzením `wake()` | [ap_device](docs/api/ap_device.md) |
| `ithaca::ap_shared` | sdílená knihovna `ap` s plochým C API (`ap_c.h`, `AP_API_VERSION 11500`, výchozí protokol v4); nad ní Python knihovna `ithaca` (`pip install -e python`, `ithaca.ap`, samostatný modul `ithaca.crypto`, `py.typed`, bez `numpy`) | [ap_c](docs/api/ap_c.md), [ap_python](docs/api/ap_python.md) |

Poslední skupina (`crypto`, `net` a `ap_*`) je **protokol ap** – staví se jen s volbou
`ITHACA_LIB_WITH_AP=ON`. Zadání protokolu je v [`docs/ap/design.md`](docs/ap/design.md),
závazné formáty v [`docs/protocols/`](docs/protocols), zlaté vektory v `tests/fixtures/ap/`.
Jádro (L2–L5) je bez soketů, vláken a hodin a je ověřené proti vektorům bajt po bajtu. Síť je
až nad ním: `net`, klient TLS v `crypto`, `ap_transport` (WebSocket) a `ap_connection` –
zařízení se na relay připojí samo, bez cizí knihovny, a certifikát relay ověřuje úložiště důvěry
systému. Z jiných jazyků se vše používá přes ploché C API ve sdílené knihovně `ap`; balíček
Pythonu `ap` (`python/ithaca/ap`, cffi) nad ním dává `ap.core` (automat zařízení, relace mezi
zařízeními, spojení nad sítí `Connection`) a `ap.server` (jádro protokolu pro relay).
**Aplikace používá fasádu** `ap_device` (`device::Device`, v Pythonu `ap.Device`): zařízení
s profilem na disku, které se samo připojí, uloží účet a seznam zařízení a otevírá relace. Místní
webové rozhraní aplikace dává `ap_local_web` (server HTTP jen na `127.0.0.1`, token sezení,
ochrana požadavků; službu a stránku dodá aplikace). Zkouška živého relay bez profilu je ukázka
`examples/ap-probe`. Konkrétní koncové aplikace (např. vzdálená správa, terminál nebo komunikace)
stojí nad fasádou ve vlastních projektech mimo tuto knihovnu.

## Sestavení a testy

Potřebujete CMake 3.22 nebo novější, překladač C++20, Ninja nebo make a pro část testů Python 3.

### macOS a Linux

```
./ithaca-lib-run.sh            # přeloží, co je potřeba, a pustí testy
./ithaca-lib-run.sh build      # jen překlad
./ithaca-lib-run.sh test       # překlad a testy
./ithaca-lib-run.sh clean -DITHACA_LIB_WITH_AP=ON   # od nuly, s volbami CMake
./ithaca-lib-run.sh cross-windows                   # křížový překlad pro Windows x86_64 z macOS (MinGW-w64)
```

Na macOS skript staví vše. **Na Linuxu staví bez okna, zvuku, MIDI a 3D** (server bez grafiky);
použije Ninja, když je nainstalovaná, jinak make.

Balíčky pro Linux:

```
sudo dnf install gcc-c++ make cmake python3 git        # Rocky Linux, RHEL, AlmaLinux, Fedora
sudo apt-get install g++ make cmake python3 git        # Debian, Ubuntu
```

Ninja je volitelná (`ninja-build`; na Rocky Linuxu a RHEL v repozitáři CRB).

### Windows

Visual Studio 2022 nebo Build Tools s C++, CMake a Ninja. Prostředí MSVC si skript načte sám:

```
.\ithaca-lib-run.ps1                                   # přeloží a pustí testy (bez okna, zvuku, MIDI a 3D)
.\ithaca-lib-run.ps1 clean -DITHACA_LIB_WITH_AP=ON
```

Z macOS lze přeložitelnost Windows cílů (včetně `ithaca::gui_embedded` nad Win32 + Direct3D 11)
ověřit křížovým překladem přes `./ithaca-lib-run.sh cross-windows`, který používá toolchain
`cmake/toolchains/mingw-w64-x86_64.cmake`.

### Ručně

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DITHACA_LIB_WITH_AP=ON \
      -DITHACA_LIB_WITH_GUI=OFF -DITHACA_LIB_WITH_AUDIO=OFF -DITHACA_LIB_WITH_MIDI=OFF -DITHACA_LIB_WITH_VIEW3D=OFF
cmake --build build -j 8
ctest --test-dir build --output-on-failure
```

### Volby

| Volba CMake | Výchozí | Co zapíná |
|---|---|---|
| `ITHACA_LIB_WITH_GUI` | `ON` | okno (`ithaca::gui`), vložený pohled (`ithaca::gui_embedded`), jádro widgetů (`ithaca::gui_core`) a render (SDL3 + OpenGL 3.3, Metal, Win32 + D3D11) |
| `ITHACA_LIB_WITH_AUDIO` | `ON` | zvukový adaptér (miniaudio) |
| `ITHACA_LIB_WITH_MIDI` | `ON` | MIDI adaptér (RtMidi) |
| `ITHACA_LIB_WITH_VIEW3D` | `ON` | 3D pohled (vyžaduje GUI) |
| `ITHACA_LIB_WITH_AP` | `OFF` | protokol ap: `crypto` nad mbedTLS, komponenty `ap_*` a sdílená knihovna `ap` |
| `ITHACA_LIB_POSITION_INDEPENDENT_CODE` | `ON` | překlad s `-fPIC`, aby šly knihovny přilinkovat do sdílené knihovny |
| `ITHACA_LIB_SANITIZERS` | `OFF` | per-target ASan + UBSan pro cíle volající `ithaca_enable_release_hardening` |
| `ITHACA_LIB_BUILD_TESTS` | `ON`, když je knihovna kořenový projekt | testy knihovny |

Proměnné prostředí skriptů: `ITHACA_JOBS` (počet vláken, výchozí polovina jader),
`ITHACA_LIB_BUILD_TYPE` (výchozí `Release`), `ITHACA_LIB_BUILD_DIR` (složka sestavení).

### Kde je sestavení ověřené

| Systém | Sestavení | Stav |
|---|---|---|
| macOS (Apple clang) | vše zapnuté | původní vývojová platforma; komponenty ap na macOS zatím nikdo nepřekládal |
| Windows 11 (MSVC 19.44, Ninja) | bez okna, zvuku, MIDI a 3D, s ap | ověřeno: 155 testů projde (včetně sítě: `net`, TLS, WebSocket, spojení, fasáda s profilem) |
| Linux (Rocky Linux 10, GCC 14.4.1, Makefiles) | bez okna, zvuku, MIDI a 3D, s ap | ověřeno před přidáním relace mezi zařízeními (`DeviceSession`): 134 testů ze 134 včetně `ap_control`, C API, sdílené knihovny `libap.so` a balíčku Pythonu `ap` (s balíčky z `python/requirements.txt` a `python/ithaca/ap/requirements.txt`; bez nich se 4 testy přeskočí). **Síťové komponenty (`net`, TLS, `ap_transport`, `ap_connection`) na Linuxu ani macOS zatím nikdo nepřekládal** – pustit `ctest -R "test_net_|test_ap_transport|test_ap_network"` |

**Testy s Pythonem.** Čtyři testy potřebují balíčky Pythonu; bez nich se **přeskočí** (CTest je
ukáže jako `Skipped`, důvod a příkaz k doinstalování jsou ve výpisu testu a CMake na chybějící
`cffi` upozorní už při konfiguraci):

| Test | Balíčky | Instalace |
|---|---|---|
| `test_artifact_python`, `test_artifact_cross_python_writer`, `test_artifact_cross_cpp_writer` | `msgpack`, `numpy` | `python3 -m pip install -r python/requirements.txt` |
| `test_ap_python` (jen s ap) | `cffi` | `python3 -m pip install -r python/ithaca/ap/requirements.txt` |

Balíčky jdou dát i do vlastního prostředí (`python3 -m venv .venv` v kořeni repozitáře, nebo
jinam a nastavit `ITHACA_PYTHON=<cesta k interpretu>`). S `ITHACA_PYTHON_STRICT=1` je chybějící
balíček chyba, ne přeskočení.

Podrobnosti, sestavení na Linuxu krok za krokem a přehled testů: [`docs/README.md`](docs/README.md).

## Připojení z aplikace

```cmake
set(ITHACA_LIB_WITH_AUDIO OFF)   # volby se nastaví před připojením
add_subdirectory(${ITHACA_LIB_DIR} ${CMAKE_BINARY_DIR}/ithaca-lib EXCLUDE_FROM_ALL)
target_link_libraries(my-app PRIVATE ithaca::core)
```

Pomocné funkce CMake pro aplikace popisuje
[`docs/guides/cmake-helpers.md`](docs/guides/cmake-helpers.md).

## Struktura repozitáře

| Složka | Obsah |
|---|---|
| `include/ithaca/` | veřejné hlavičky podle komponent |
| `src/` | implementace; každá vrstva má vlastní `CMakeLists.txt` |
| `tests/` | testy (doctest, CTest); `tests/fixtures/` společné soubory a zlaté vektory |
| `3rd-party/` | zkopírované cizí knihovny; verze a licence ve [`3rd-party/VERSIONS.md`](3rd-party/VERSIONS.md) |
| `cmake/` | volby, cíle cizích knihoven, pomocné funkce |
| `docs/` | návrh, stránky API, závazné formáty a protokoly, mapa kódu |
| `tools/` | kontrola příkladů v dokumentaci (`doc_examples.py`), referenční generátor formátů ap (`tools/ap/`) |
| `python/`, `orchestrator/`, `examples/` | Python balíček `ithaca` (`pyproject.toml`, `py.typed`, bez `numpy` pro `ithaca.ap`, `ithaca.crypto`, `ithaca.gui` a `ithaca._cffi_loader`; volitelná extras `cb11`, `artifact`, `test`), orchestrátor – samostatný nástroj: pasivní projektový portál pro vývoj s AI agenty, jeden vstupní bod `orchestrator/orchestrator.py`, k němu mapa kódu a lint hlaviček a vrstev `orchestrator/codemap.py` (není součástí knihovny, potřebuje jen Python 3.9+; zprovoznění v jiném repozitáři: [orchestrator/README.md](orchestrator/README.md)), ukázky |

## Pro toho, kdo knihovnu mění

- Změna jde vždy spolu s testem a dokumentací (stránka v `docs/api/`, `docs/architecture.md`,
  `docs/layers.json`, tento soubor).
- Před odevzdáním: `./ithaca-lib-run.sh test` (nebo `.\ithaca-lib-run.ps1 test`) a
  `python3 orchestrator/codemap.py --root . --lint --layers docs/layers.json` bez chyb.
- Mapa kódu v `docs/code-map/` se generuje: `python3 orchestrator/codemap.py --root .`
  (kontrola `--check`).
- Formáty ap: `tools/ap/generate.py --check` (zlaté vektory) a
  `tools/ap/generate_event_catalog.py --check` (katalog událostí v C++).
