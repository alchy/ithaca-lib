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
| `ithaca::core` | chyby jako hodnoty, verze, logger, nástroje (adresář konfigurace, zpráva o pádu, i18n) | [core](docs/api/core.md), [log](docs/api/log.md), [util](docs/api/util.md) |
| `ithaca::io` | soubory za rozhraním `Vfs`, JSON, předvolby, obrázek v paměti | [io](docs/api/io.md) |
| `ithaca::artifact` | normalizovaný soubor mezi moduly (hlavička + přílohy, atomický zápis) | [artifact](docs/api/artifact.md) |
| `ithaca::hooks`, `ithaca::view` | kontrakty mezi logikou a GUI; kreslení a ovládání bez ImGui | [hooks](docs/api/hooks.md), [view](docs/api/view.md) |
| `ithaca::tasks`, `ithaca::process`, `ithaca::workflow` | úlohy na pozadí a služby, podprocesy, kroky workflow | [tasks](docs/api/tasks.md), [process](docs/api/process.md), [workflow](docs/api/workflow.md) |
| `ithaca::audio_port`, `ithaca::audio`, `ithaca::midi_port`, `ithaca::midi` | zvuk (miniaudio) a MIDI (RtMidi) za porty | [audio](docs/api/audio.md), [midi](docs/api/midi.md) |
| `ithaca::render_api`, `ithaca::render`, `ithaca::gui` | renderer (OpenGL 3.3), okno, widgety nad ImGui a SDL3 | [render](docs/api/render.md), [gui](docs/api/gui.md) |
| `ithaca::view3d_core`, `ithaca::view3d` | matematika 3D pohledu a viewport | [view3d](docs/api/view3d.md) |
| `ithaca::testkit` | testy stránek bez okna, soubory v paměti, falešný renderer | [testkit](docs/api/testkit.md) |
| `ithaca::crypto` | obálka nad mbedTLS (SHA-256, HKDF, AEAD, X25519, P-256), port identity zařízení `DeviceKeys`, klient TLS s ověřením certifikátu úložištěm systému | [crypto](docs/api/crypto.md) |
| `ithaca::net` | sokety TCP (Winsock, BSD sokety): spojení podle jména, neblokující čtení a zápis, čekání s budíkem | [net](docs/api/net.md) |
| `ithaca::apssh_codec` | přísné deterministické CBOR, hex, UTF-8 | [apssh_codec](docs/api/apssh_codec.md) |
| `ithaca::apssh_events` | deterministický log protokolu apssh (katalog událostí, kodér) | [apssh_events](docs/api/apssh_events.md) |
| `ithaca::apssh_secure` | bezpečný kanál apssh bez I/O: Noise NK a NN, rámce, otisky, obalení tajemství | [apssh_secure](docs/api/apssh_secure.md) |
| `ithaca::apssh_identity` | seznam zařízení účtu bez I/O: formát, podpis, pravidla přijetí | [apssh_identity](docs/api/apssh_identity.md) |
| `ithaca::apssh_control` | řídicí spojení bez I/O: typované zprávy, automat zařízení `ControlClient`, automat relay `ControlServer` (příkazy a výsledky); relace mezi zařízeními nad datovou nohou `DeviceSession` | [apssh_control](docs/api/apssh_control.md) |
| `ithaca::apssh_transport` | transport k relay (L1): port `Link`, vlastní klient WebSocketu přes TLS, HTTP GET, vlákno spojení s opakováním pokusů | [apssh_transport](docs/api/apssh_transport.md) |
| `ithaca::apssh_connection` | spojení nad skutečnou sítí: `fetchCompat`, řídicí spojení `ControlConnection`, relace nad datovou nohou `SessionConnection` | [apssh_connection](docs/api/apssh_connection.md) |
| `ithaca::apssh_profile` | profil zařízení na disku: identita, nastavení, účet, připnutý klíč služby, zámek | [apssh_profile](docs/api/apssh_profile.md) |
| `ithaca::apssh_device` | **fasáda L6**: `Device` – zařízení s profilem, spojením a relacemi; registrace, přidání zařízení, seznam, odvolání; nad ní program `apssh` | [apssh_device](docs/api/apssh_device.md) |
| `ithaca::osauth` | ověření hesla účtu operačního systému (Windows `LogonUserW`, Linux a macOS PAM) za jedním portem | [osauth](docs/api/osauth.md) |
| `ithaca::apssh_ssh` | **SSH nad relací** (L3, jen s `ITHACA_LIB_WITH_APSSH_SSH`): server a klient nad libssh, klíč hostitele z ověřené relace, heslo jen poprvé a pak povolení, `exec` | [apssh_ssh](docs/api/apssh_ssh.md) |
| `ithaca::apssh_access` | vzdálený přístup nad fasádou (jen s `ITHACA_LIB_WITH_APSSH_SSH`): služba cíle a příkaz na jiném zařízení účtu; nad ní `apssh exec` | [apssh_access](docs/api/apssh_access.md) |
| `ithaca::apssh_local_ui` | **webové rozhraní** `apssh gui` (L6): server HTTP jen na `127.0.0.1`, služba nad fasádou (snímek, akce, zkouška spojení, příkazy), stránka vložená v programu, token sezení a ochrana požadavků | [apssh_local_ui](docs/api/apssh_local_ui.md) |
| `ithaca::apssh_shared` | sdílená knihovna `apssh` s plochým C API (`apssh_c.h`); nad ní balíček Pythonu `apssh` | [apssh_c](docs/api/apssh_c.md), [apssh_python](docs/api/apssh_python.md) |

Poslední skupina (`crypto`, `net` a `apssh_*`) je **protokol apssh** – staví se jen s volbou
`ITHACA_LIB_WITH_APSSH=ON`. Zadání protokolu je v [`docs/apssh/design.md`](docs/apssh/design.md),
závazné formáty v [`docs/protocols/`](docs/protocols), zlaté vektory v `tests/fixtures/apssh/`.
Jádro (L2–L5) je bez soketů, vláken a hodin a je ověřené proti vektorům bajt po bajtu. Síť je
až nad ním: `net`, klient TLS v `crypto`, `apssh_transport` (WebSocket) a `apssh_connection` –
zařízení se na relay připojí samo, bez cizí knihovny, a certifikát relay ověřuje úložiště důvěry
systému. Z jiných jazyků se vše používá přes ploché C API ve sdílené knihovně `apssh`; balíček
Pythonu `apssh` (`python/apssh`, cffi) nad ním dává `apssh.core` (automat zařízení, relace mezi
zařízeními, spojení nad sítí `Connection`) a `apssh.server` (jádro protokolu pro relay).
**Aplikace používá fasádu** `apssh_device` (`device::Device`, v Pythonu `apssh.Device`): zařízení
s profilem na disku, které se samo připojí, uloží účet a seznam zařízení a otevírá relace. Nad ní
je řádkový program `apssh` (`examples/apssh`) – registrace, přidání zařízení, seznam, odvolání
a relace s měřením proti skutečnému relay – a **webové rozhraní** `apssh gui` (stránka vložená
v programu, služba jen na `127.0.0.1`, odkaz s tokenem sezení). Texty programu i rozhraní jsou
anglicky, česky volbou `--lang cs` / `APSSH_LANGUAGE` / nastavením profilu. Zkouška živého relay bez profilu je ukázka
`examples/apssh-probe`. S volbou `ITHACA_LIB_WITH_APSSH_SSH=ON` umí navíc **příkaz na jiném
zařízení účtu** (`apssh exec <zařízení> -- <příkaz>` proti `apssh listen --allow-exec`): SSH uvnitř
relace, heslo účtu operačního systému jen poprvé. SSH dělá libssh (LGPL-2.1), staticky přilinkovaná
do programu – co z licence plyne pro šíření, je v [third_party](docs/api/third_party.md#libssh). Cesta přes proxy, přímá cesta,
shell s terminálem, přenos souborů a služba na pozadí zatím nejsou.

## Sestavení a testy

Potřebujete CMake 3.22 nebo novější, překladač C++20, Ninja nebo make a pro část testů Python 3.

### macOS a Linux

```
./ithaca-lib-run.sh            # přeloží, co je potřeba, a pustí testy
./ithaca-lib-run.sh build      # jen překlad
./ithaca-lib-run.sh test       # překlad a testy
./ithaca-lib-run.sh clean -DITHACA_LIB_WITH_APSSH=ON   # od nuly, s volbami CMake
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
.\ithaca-lib-run.ps1 clean -DITHACA_LIB_WITH_APSSH=ON
```

### Ručně

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DITHACA_LIB_WITH_APSSH=ON \
      -DITHACA_LIB_WITH_GUI=OFF -DITHACA_LIB_WITH_AUDIO=OFF -DITHACA_LIB_WITH_MIDI=OFF -DITHACA_LIB_WITH_VIEW3D=OFF
cmake --build build -j 8
ctest --test-dir build --output-on-failure
```

### Volby

| Volba CMake | Výchozí | Co zapíná |
|---|---|---|
| `ITHACA_LIB_WITH_GUI` | `ON` | okno, widgety a render (SDL3, ImGui, OpenGL 3.3) |
| `ITHACA_LIB_WITH_AUDIO` | `ON` | zvukový adaptér (miniaudio) |
| `ITHACA_LIB_WITH_MIDI` | `ON` | MIDI adaptér (RtMidi) |
| `ITHACA_LIB_WITH_VIEW3D` | `ON` | 3D pohled (vyžaduje GUI) |
| `ITHACA_LIB_WITH_APSSH` | `OFF` | protokol apssh: `crypto` nad mbedTLS, komponenty `apssh_*` a sdílená knihovna `apssh` |
| `ITHACA_LIB_WITH_APSSH_SSH` | `OFF` | SSH nad relací (vyžaduje `ITHACA_LIB_WITH_APSSH`): `apssh_ssh`, `apssh_access`, příkaz `apssh exec`; staticky přilinkuje libssh (**LGPL-2.1**) |
| `ITHACA_LIB_POSITION_INDEPENDENT_CODE` | `ON` | překlad s `-fPIC`, aby šly knihovny přilinkovat do sdílené knihovny |
| `ITHACA_LIB_BUILD_TESTS` | `ON`, když je knihovna kořenový projekt | testy knihovny |

Proměnné prostředí skriptů: `ITHACA_JOBS` (počet vláken, výchozí polovina jader),
`ITHACA_LIB_BUILD_TYPE` (výchozí `Release`), `ITHACA_LIB_BUILD_DIR` (složka sestavení).

### Kde je sestavení ověřené

| Systém | Sestavení | Stav |
|---|---|---|
| macOS (Apple clang) | vše zapnuté | původní vývojová platforma; komponenty apssh na macOS zatím nikdo nepřekládal |
| Windows 11 (MSVC 19.44, Ninja) | bez okna, zvuku, MIDI a 3D, s apssh | ověřeno: 146 testů projde (včetně sítě: `net`, TLS, WebSocket, spojení, fasáda s profilem a program `apssh`) |
| Linux (Rocky Linux 10, GCC 14.4.1, Makefiles) | bez okna, zvuku, MIDI a 3D, s apssh | ověřeno před přidáním relace mezi zařízeními (`DeviceSession`): 134 testů ze 134 včetně `apssh_control`, C API, sdílené knihovny `libapssh.so` a balíčku Pythonu `apssh` (s balíčky z `python/requirements.txt` a `python/apssh/requirements.txt`; bez nich se 4 testy přeskočí). **Síťové komponenty (`net`, TLS, `apssh_transport`, `apssh_connection`) na Linuxu ani macOS zatím nikdo nepřekládal** – pustit `ctest -R "test_net_|test_apssh_transport|test_apssh_network"` |

**Testy s Pythonem.** Čtyři testy potřebují balíčky Pythonu; bez nich se **přeskočí** (CTest je
ukáže jako `Skipped`, důvod a příkaz k doinstalování jsou ve výpisu testu a CMake na chybějící
`cffi` upozorní už při konfiguraci):

| Test | Balíčky | Instalace |
|---|---|---|
| `test_artifact_python`, `test_artifact_cross_python_writer`, `test_artifact_cross_cpp_writer` | `msgpack`, `numpy` | `python3 -m pip install -r python/requirements.txt` |
| `test_apssh_python` (jen s apssh) | `cffi` | `python3 -m pip install -r python/apssh/requirements.txt` |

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
| `tools/` | mapa kódu a lint vrstev (`codemap.py`), referenční generátor formátů apssh (`tools/apssh/`) |
| `python/`, `orchestrator/`, `examples/` | moduly Pythonu (`ithaca_artifact` pro artefakty, `apssh` nad C API protokolu), orchestrátor agentů (není součástí knihovny), ukázky |

## Pro toho, kdo knihovnu mění

- Změna jde vždy spolu s testem a dokumentací (stránka v `docs/api/`, `docs/architecture.md`,
  `docs/layers.json`, tento soubor).
- Před odevzdáním: `./ithaca-lib-run.sh test` (nebo `.\ithaca-lib-run.ps1 test`) a
  `python tools/codemap.py --root . --lint --layers docs/layers.json` bez chyb.
- Mapa kódu v `docs/code-map/` se generuje: `python tools/codemap.py --root .`
  (kontrola `--check`).
- Formáty apssh: `tools/apssh/generate.py --check` (zlaté vektory) a
  `tools/apssh/generate_event_catalog.py --check` (katalog událostí v C++).
