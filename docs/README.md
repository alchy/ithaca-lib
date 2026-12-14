# Dokumentace `ithaca-lib`

`ithaca-lib` je sdílená vrstvená knihovna projektu Ithaca (C++20, nejnižší vrstvy C11) pro macOS,
Windows a Linux. Tato stránka je rozcestník: co kde najdete a jak knihovnu přeložit. Krátký úvod
je v kořenovém [`../README.md`](../README.md).

## Co kde je

| Dokument | Obsah |
|---|---|
| [architecture.md](architecture.md) | závazný návrh: vrstvy, směr závislostí, vlákna, pravidla, pořadí stavby (milníky M0–M9) |
| [layers.json](layers.json) | strojová podoba povolených závislostí mezi komponentami; hlídá ji test `test_layers` |
| [api/third_party.md](api/third_party.md) | cizí knihovny: cíle CMake, kde se smí vkládat, známé obezličky |
| [api/core.md](api/core.md), [api/log.md](api/log.md), [api/util.md](api/util.md) | `ithaca::core`: chyby a verze (`Result<T>`, `Status`), logger (kanály, úrovně, soubor s rotací, odběratelé, real-time fronta, cesta bez ořezu `logFull`), nástroje (adresář konfigurace, zpráva o pádu, i18n) |
| [api/io.md](api/io.md) | `ithaca::io`: `Vfs` a nativní adaptér, soubory, JSON, předvolby, obrázek v paměti, otisky |
| [api/artifact.md](api/artifact.md) | `ithaca::artifact`: normalizovaný soubor mezi moduly (hlavička + přílohy, atomický zápis, sledování změn) |
| [api/audio.md](api/audio.md), [api/midi.md](api/midi.md) | `ithaca::audio_port`, `ithaca::audio`, `ithaca::midi_port`, `ithaca::midi`: porty, falešné adaptéry a adaptéry nad miniaudio a RtMidi |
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
| [api/net.md](api/net.md) | `ithaca::net` (jen s `ITHACA_LIB_WITH_APSSH`): sokety TCP nad Winsock a BSD sokety – spojení podle jména s mezí, neblokující čtení a zápis, čekání s budíkem, naslouchání |
| [api/apssh_codec.md](api/apssh_codec.md) | `ithaca::apssh_codec` (jen s `ITHACA_LIB_WITH_APSSH`): přísné deterministické CBOR, hex, UTF-8 |
| [api/apssh_events.md](api/apssh_events.md) | `ithaca::apssh_events`: deterministický log protokolu apssh – katalog 93 událostí generovaný z `log-events.json`, kodér zprávy, zápis do `ithaca::log` |
| [api/apssh_secure.md](api/apssh_secure.md) | `ithaca::apssh_secure` (vrstva L2, bez I/O): obal relay (Noise NK) a apssh obal (Noise NN) jako stavové automaty, rámce a výměna klíče, ověřovací rámec, otisky a párovací kód, obalení tajemství |
| [api/apssh_identity.md](api/apssh_identity.md) | `ithaca::apssh_identity` (vrstva L4, bez I/O): seznam zařízení podepsaný uživatelským klíčem, pravidla přijetí, nová verze seznamu, `DeviceListKeeper` |
| [api/apssh_control.md](api/apssh_control.md) | `ithaca::apssh_control` (vrstva L5, bez I/O): typované řídicí zprávy s přísným kodekem, automat zařízení `ControlClient`, automat relay `ControlServer`, který vydává příkazy a čeká na výsledky; relace mezi zařízeními `DeviceSession` (token nohy, apssh obal, šifrovaný proud, řádné zavření) |
| [api/apssh_transport.md](api/apssh_transport.md) | `ithaca::apssh_transport` (vrstva L1): port `Link`, vlastní klient WebSocketu přes TLS, trubka v paměti, HTTP GET, vlákno spojení `LinkRunner` s opakováním pokusů; místo pro proxy (spike S7) |
| [api/apssh_connection.md](api/apssh_connection.md) | `ithaca::apssh_connection`: spojení nad skutečnou sítí – `fetchCompat`, `ControlConnection` (řídicí spojení s vláknem, frontou událostí a obnovou po výpadku), `SessionConnection` (relace nad datovou nohou); zkouška živého relay `apssh-probe` |
| [api/apssh_profile.md](api/apssh_profile.md) | `ithaca::apssh_profile`: profil zařízení na disku – soubory a jejich práva, identita, nastavení, účet se seznamem zařízení, připnutý klíč služby, zámek proti druhému procesu, chování k poškozeným souborům |
| [api/osauth.md](api/osauth.md) | `ithaca::osauth` (jen s `ITHACA_LIB_WITH_APSSH`): ověření hesla účtu operačního systému – port `PasswordVerifier`, adaptéry Windows `LogonUserW` a PAM, testovací ověřovač; co funguje na kterém systému bez práv správce |
| [api/apssh_ssh.md](api/apssh_ssh.md) | `ithaca::apssh_ssh` (jen s `ITHACA_LIB_WITH_APSSH_SSH`): SSH nad relací mezi zařízeními (L3) – server a klient nad libssh, klíč hostitele bez „důvěřuj při prvním použití“, heslo jen poprvé a pak povolení, limity pokusů, `exec` |
| [api/apssh_access.md](api/apssh_access.md) | `ithaca::apssh_access` (jen s `ITHACA_LIB_WITH_APSSH_SSH`): vzdálený přístup nad fasádou – služba cíle `AccessService`, příkaz na jiném zařízení (`exec`), soubory v profilu |
| [api/apssh_chat.md](api/apssh_chat.md) | `ithaca::apssh_chat`: chat mezi zařízeními účtu – `ChatService`, šifrovaná historie v profilu, přítomnost, příkazy `apssh chat` |
| [api/apssh_device.md](api/apssh_device.md) | `ithaca::apssh_device` (**fasáda L6**): třída `Device` – zařízení s profilem, řídicím spojením a relacemi; registrace, přidání zařízení, seznam, přejmenování a odvolání, události; řádkový program `apssh` (příkazy, návratové kódy) |
| [api/apssh_local_ui.md](api/apssh_local_ui.md) | `ithaca::apssh_local_ui`: webové rozhraní `apssh gui` – server HTTP jen na `127.0.0.1`, služba nad fasádou (`LocalService`: snímek, akce, kódy chyb), ochrana a token sezení (`LocalUi`), stránka vložená v programu, jazyk en/cs |
| [api/apssh_c.md](api/apssh_c.md) | ploché C API `apssh_c.h` a sdílená knihovna `apssh` (cíl `ithaca::apssh_shared`): pravidla rozhraní, seznam funkcí (`apssh_client_*`, `apssh_server_*`, `apssh_session_*`), tvary JSON, čas záznamů logu, sestavení a instalace |
| [api/apssh_python.md](api/apssh_python.md) | balíček Pythonu `apssh` (cffi nad C API): `apssh.core` (včetně `DeviceSession` a příkladu od `connect` k datům), `apssh.server` – rozhraní pro relay (příkazy a výsledky), kde se hledá sdílená knihovna |
| [apssh/design.md](apssh/design.md) | `ithaca::apssh`: zadání protokolu apssh – vrstvy L0–L6 (síť, kryptografie, identita, služba, API pro C++ i Python), řezy R1–R8; zdroj pravdy pro projekt apssh |
| [protocols/apssh-protocol.md](protocols/apssh-protocol.md) | bajty protokolu apssh na drátě (závazně): otisky, obal relay, apssh obal, rámce, podpisy, obalení tajemství |
| [protocols/apssh-registry.md](protocols/apssh-registry.md) | seznam zařízení (závazně): formát, podpis, pravidla přijetí, nová verze |
| [protocols/apssh-messages.md](protocols/apssh-messages.md) | katalog řídicích zpráv apssh (zařízení ↔ `apssh-relay`), chybové kódy; schéma [`apssh-messages.cddl`](protocols/apssh-messages.cddl) |
| [protocols/apssh-ssh.md](protocols/apssh-ssh.md) | SSH uvnitř relace (závazně): úvodní výměna s klíčem hostitele, přihlášení heslem a povolením, `exec`, `access-end@apssh` |
| [protocols/apssh-chat.md](protocols/apssh-chat.md) | chat v relaci `chat` (závazně): rámce CBOR, synchronizace proudů, chyby a meze, formát úložiště historie |
| [protocols/apssh-log-events.md](protocols/apssh-log-events.md) | katalog událostí logu apssh (závazně): jména, úrovně, kanály, pole, pravidla zápisu |
| [protocols/artifact-header.md](protocols/artifact-header.md) | hlavička normalizovaného souboru (závazně) |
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

Postavené jsou všechny komponenty z tabulky výše; každá má testy v CTestu a stránku v `api/`.
Naposledy přibylo jádro protokolu apssh bez I/O (volba `ITHACA_LIB_WITH_APSSH`): `crypto`,
`apssh_codec`, `apssh_events`, `apssh_secure` (L2), `apssh_identity` (L4) a `apssh_control` (L5,
řídicí spojení pro zařízení i relay a relace mezi zařízeními nad datovou nohou), ověřené proti zlatým vektorům v `tests/fixtures/apssh/` bajt
po bajtu; nad nimi ploché C API ve sdílené knihovně `apssh` a balíček Pythonu `apssh`.
Naposledy přibyla **síť** (první síťový kód knihovny): sokety `net`, klient TLS v `crypto`
s ověřením certifikátu úložištěm systému, transport `apssh_transport` (L1: vlastní WebSocket,
vlákno spojení) a `apssh_connection` (řídicí spojení a relace nad datovou nohou, které se na relay
připojí samy), vše i v C API 1.2.0 a v balíčku Pythonu. Naposledy přibyla **fasáda L6**:
profil zařízení na disku (`apssh_profile`), třída `Device` (`apssh_device`, C API 1.3.0
`apssh_device_*`, Python `apssh.Device`) a řádkový program `apssh` (`examples/apssh`), který proti
skutečnému relay provede celý průběh od registrace po relaci. Naposledy přibyl **první krok
vzdáleného přístupu** (volba `ITHACA_LIB_WITH_APSSH_SSH`, výchozí vypnuto): ověření hesla účtu
operačního systému (`osauth`), SSH nad relací (`apssh_ssh`, libssh pod LGPL-2.1 přilinkovaná
staticky), služba cíle a příkaz na jiném zařízení (`apssh_access`, C API 1.4.0
`apssh_device_exec` a `apssh_access_service_*`, Python `Device.exec` a `apssh.AccessService`)
a příkazy `apssh exec` a `apssh listen --allow-exec`. Naposledy přibylo **webové rozhraní**
`apssh gui` (`apssh_local_ui`: server HTTP jen na `127.0.0.1`, služba nad fasádou, stránka
vložená v programu) a jazyk programu i rozhraní (anglicky, česky volbou). Cesta přes proxy, přímá cesta, shell
s terminálem, přenos souborů a služba na pozadí zatím nejsou.

Kde je sestavení ověřené:

| Systém | Překladač | Sestavení | Stav |
|---|---|---|---|
| macOS | Apple clang | vše zapnuté (okno, zvuk, MIDI, 3D) | původní vývojová platforma; komponenty apssh na macOS zatím nikdo nepřekládal |
| Windows 11 | MSVC 19.44 (Visual Studio 2022), Ninja | bez okna, zvuku, MIDI a 3D, s `ITHACA_LIB_WITH_APSSH=ON` | ověřeno: 148 testů projde (včetně sítě: `net`, TLS, WebSocket, spojení, fasáda s profilem a program `apssh`); s `ITHACA_LIB_WITH_APSSH_SSH=ON` 151 testů (navíc SSH nad relací a `apssh exec`) |
| Linux (Rocky Linux 10) | GCC 14.4.1, CMake 3.31, Makefiles | bez okna, zvuku, MIDI a 3D, s `ITHACA_LIB_WITH_APSSH=ON` | ověřeno před přidáním relace mezi zařízeními (`DeviceSession`): 134 testů ze 134 včetně `apssh_control`, C API, sdílené knihovny `libapssh.so` a balíčku Pythonu `apssh` (s balíčky z `python/requirements.txt` a `python/apssh/requirements.txt`; bez nich se 4 testy přeskočí). **Síťové komponenty (`net`, TLS, `apssh_transport`, `apssh_connection`), `osauth` (PAM) ani SSH (`ITHACA_LIB_WITH_APSSH_SSH`, libssh) na Linuxu ani macOS zatím nikdo nepřekládal** – pustit `ctest -R "test_net_|test_apssh_transport|test_apssh_network"` |

Okno, zvuk, MIDI a 3D na Windows a na Linuxu ověřené nejsou.

## Jak přeložit a otestovat

Potřebujete `cmake` (3.22+), překladač C++20, `ninja` nebo `make` a pro část testů `python3`.
Překlad nic nestahuje – cizí kód je v `3rd-party/`.

### macOS a Linux

```
./ithaca-lib-run.sh          # zkontroluje nástroje, přeloží, co je potřeba, a pustí testy
./ithaca-lib-run.sh build    # jen překlad
./ithaca-lib-run.sh test     # překlad a testy
./ithaca-lib-run.sh clean    # smaže build/ a vše přeloží a otestuje znovu
./ithaca-lib-run.sh clean -DITHACA_LIB_WITH_APSSH=ON   # volby CMake se předají konfiguraci
./ithaca-lib-run.sh help
```

Skript pozná systém. Na macOS staví vše (výchozí volby CMake). **Na Linuxu staví bez okna, zvuku,
MIDI a 3D** (server bez grafiky); zapnout je lze volbou, např. `-DITHACA_LIB_WITH_GUI=ON`.
Generátor je Ninja, když je nainstalovaný, jinak „Unix Makefiles“. Volby `-D…` se použijí jen při
první konfiguraci složky – změna se projeví po `clean`.

### Sestavení na Linuxu

Potřebné balíčky:

| Distribuce | Příkaz |
|---|---|
| Rocky Linux, RHEL, AlmaLinux, Fedora | `sudo dnf install gcc-c++ make cmake python3 git` |
| Debian, Ubuntu | `sudo apt-get install g++ make cmake python3 git` |

Ninja je volitelná (rychlejší překlad): na Debianu a Ubuntu balíček `ninja-build`, na Rocky Linuxu
a RHEL je `ninja-build` v repozitáři CRB (`sudo dnf config-manager --set-enabled crb`). Bez ní
skript použije `make`.

Překladač musí umět C++20. Starší verze než GCC 14 nikdo nezkoušel. Ověřuje se GCC 14 na Rocky
Linuxu 10 (CMake 3.31).

```
./ithaca-lib-run.sh clean -DITHACA_LIB_WITH_APSSH=ON    # sestavení pro apssh a relay
ITHACA_JOBS=4 ./ithaca-lib-run.sh test                  # počet vláken ručně (např. v kontejneru)
```

Co je na Linuxu jinak:

- Výchozí sestavení skriptu je bez `GUI`, `AUDIO`, `MIDI` a `VIEW3D`. Se zapnutým oknem nebo
  zvukem jsou potřeba vývojové balíčky systému (X11 nebo Wayland, OpenGL, ALSA); tato sestavení
  na Linuxu **nejsou ověřená**.
- Všechny cíle knihovny se překládají jako kód nezávislý na umístění (`-fPIC`, volba
  `ITHACA_LIB_POSITION_INDEPENDENT_CODE`, výchozí `ON`), aby šly statické knihovny přilinkovat do
  sdílené knihovny (modul pro Python přes cffi).
- Vlákna se linkují přes `Threads::Threads` (cíl `ithaca::core`); nic dalšího (`dl`, `rt`)
  sestavení bez zvuku nepotřebuje. Nic není svázané s konkrétní distribucí.
- V kontejneru s omezeným CPU hlásí systém jádra hostitele – nastavte `ITHACA_JOBS`.
- Sdílená knihovna protokolu vzniká v `build-linux/apssh/libapssh.so` a exportuje jen funkce
  z `apssh_c.h` (skrytá viditelnost, `--exclude-libs,ALL`, seznam exportů linkeru).

### Testy s Pythonem

Čtyři testy potřebují balíčky Pythonu. Bez nich se **přeskočí** – CTest je ukáže jako `Skipped`
a ve výpisu testu (`ctest --output-on-failure -R <jméno> -V`, log `logs/ithaca-lib-test.log`)
je, který balíček chybí a jak ho doinstalovat; na chybějící `cffi` upozorní CMake už při
konfiguraci.

| Test | Balíčky | Instalace |
|---|---|---|
| `test_artifact_python`, `test_artifact_cross_python_writer`, `test_artifact_cross_cpp_writer` | `msgpack`, `numpy` | `python3 -m pip install -r python/requirements.txt` |
| `test_apssh_python` (jen s `ITHACA_LIB_WITH_APSSH`) | `cffi` | `python3 -m pip install -r python/apssh/requirements.txt` |

Na Rocky Linuxu, kde systémový Python nemá `pip`: `sudo dnf install python3-pip`, nebo vlastní
prostředí `python3 -m venv .venv && .venv/bin/pip install -r python/requirements.txt -r python/apssh/requirements.txt`
v kořeni repozitáře (spouštěč testů ho najde sám), případně jinde s proměnnou
`ITHACA_PYTHON=<cesta k interpretu>`. S `ITHACA_PYTHON_STRICT=1` je chybějící balíček chyba testu,
ne přeskočení. Proměnná `ITHACA_PYTHON_REQUIRES` říká spouštěči, které balíčky test potřebuje.

### Windows

MSVC (Visual Studio 2022 nebo Build Tools s C++), CMake a Ninja; prostředí překladače si skript
najde sám, není třeba „Developer PowerShell“:

```
.\ithaca-lib-run.ps1                                  # přeloží a pustí testy (bez okna, zvuku, MIDI a 3D)
.\ithaca-lib-run.ps1 build
.\ithaca-lib-run.ps1 test
.\ithaca-lib-run.ps1 clean -DITHACA_LIB_WITH_APSSH=ON  # volby CMake se předají konfiguraci
```

Na Windows je ověřené jen sestavení bez okna, zvuku, MIDI a 3D (výchozí volby skriptu); složka
sestavení je `build-win/`.

### Společné

Sestavení leží v `build/` (Windows `build-win/`; jinou složku určí `ITHACA_LIB_BUILD_DIR`), logy
v `logs/ithaca-lib-build.log` a `logs/ithaca-lib-test.log`. Počet vláken překladu a testů určuje
proměnná `ITHACA_JOBS` (výchozí: polovina jader stroje), typ sestavení `ITHACA_LIB_BUILD_TYPE`
(výchozí `Release`).

Ručně bez wrapperu:

```
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release      # bez Ninja: -G "Unix Makefiles"
cmake --build build -j 8
ctest --test-dir build --output-on-failure
```

Volby CMake:

| Volba | Výchozí | Co zapíná |
|---|---|---|
| `ITHACA_LIB_WITH_GUI` | `ON` | okno, widgety a render (SDL3, ImGui, OpenGL 3.3) |
| `ITHACA_LIB_WITH_AUDIO` | `ON` | zvukový adaptér (miniaudio) |
| `ITHACA_LIB_WITH_MIDI` | `ON` | MIDI adaptér (RtMidi) |
| `ITHACA_LIB_WITH_VIEW3D` | `ON` | 3D pohled (vyžaduje GUI) |
| `ITHACA_LIB_WITH_APSSH` | `OFF` | protokol apssh: `ithaca::crypto` nad mbedTLS, sokety `ithaca::net`, jádro protokolu `ithaca::apssh_codec`, `apssh_events`, `apssh_secure`, `apssh_identity`, `apssh_control`, síť `apssh_transport` a `apssh_connection` a sdílená knihovna `apssh` (`ithaca::apssh_shared`) |
| `ITHACA_LIB_WITH_APSSH_SSH` | `OFF` | SSH nad relací (vyžaduje `ITHACA_LIB_WITH_APSSH`): `ithaca::apssh_ssh`, `ithaca::apssh_access`, vzdálený přístup v C API a v programu `apssh`. Staticky přilinkuje libssh (**LGPL-2.1**, [api/third_party.md](api/third_party.md#libssh)) a přidá do konfigurace mbedTLS moduly, které libssh potřebuje; bez volby má C API funkce vzdáleného přístupu také, jen vracejí `APSSH_UNSUPPORTED` |
| `ITHACA_LIB_POSITION_INDEPENDENT_CODE` | `ON` | překlad cílů knihovny s `-fPIC` (na Windows bez účinku) |
| `ITHACA_LIB_BUILD_TESTS` | `ON` jen když je knihovna kořenový projekt | testy knihovny |

Skripty `ithaca-lib-run.ps1` (Windows) a `ithaca-lib-run.sh` na Linuxu vypínají `GUI`, `AUDIO`,
`MIDI` a `VIEW3D`, pokud je volbou nezapnete. Sestavení pro terminálový režim a relay na Linuxu
ručně:

```
cmake -S . -B build-apssh -DITHACA_LIB_WITH_APSSH=ON \
      -DITHACA_LIB_WITH_GUI=OFF -DITHACA_LIB_WITH_AUDIO=OFF -DITHACA_LIB_WITH_MIDI=OFF -DITHACA_LIB_WITH_VIEW3D=OFF
cmake --build build-apssh -j 8 && ctest --test-dir build-apssh
```

Rychlé sestavení bez okna, zvuku a MIDI (nepřekládá SDL3, ImGui, miniaudio ani RtMidi):

```
cmake -S . -B build-min -G Ninja -DITHACA_LIB_WITH_GUI=OFF -DITHACA_LIB_WITH_AUDIO=OFF -DITHACA_LIB_WITH_MIDI=OFF
cmake --build build-min -j 8 && ctest --test-dir build-min
```

### Testy

Každý soubor `tests/<komponenta>/test_<x>.cpp` je jeden program a jeden test `test_<komponenta>_<x>`;
co který ověřuje, říká stránka komponenty v `api/`. Výběr:

| Test | Co ověřuje |
|---|---|
| `test_core_version` | verze knihovny (`ithaca::core::versionString`) |
| `test_third_party_json`, `_pocketfft`, `_eigen`, `_stb` | hlavičkové cizí knihovny se přeloží a počítají správně |
| `test_third_party_miniaudio` | kontext zvuku a výčet zařízení (bez přehrávání; bez zařízení projde s poznámkou) |
| `test_third_party_rtmidi` | výčet MIDI portů (CoreMIDI / WinMM) |
| `test_third_party_gui_window` | SDL3 + OpenGL 3.3 core (glad) + ImGui: skryté okno, písmo Inter, tři snímky; bez displeje se **přeskočí** (návratový kód 77) |
| `test_crypto_*` | jen s `ITHACA_LIB_WITH_APSSH`: známé vektory (RFC, NIST) a negativní případy komponenty `crypto`, viz [api/crypto.md](api/crypto.md) |
| `test_apssh_codec_*`, `test_apssh_events_*`, `test_apssh_secure_*`, `test_apssh_identity_*` | jen s `ITHACA_LIB_WITH_APSSH`: jádro protokolu apssh proti zlatým vektorům `tests/fixtures/apssh/` bajt po bajtu (CBOR, 93 událostí logu, Noise NK a NN, rámce, ověřovací rámec, otisky, obalení tajemství, seznam zařízení a 24 případů pravidel přijetí), viz stránky `api/apssh_*.md` |
| `test_apssh_control_*` | řídicí spojení: kodek zpráv proti `messages.json`, 11 toků `ControlClient` × `ControlServer` proti `control-flows.json` (bajty zpráv a posloupnost logu), oprávnění, časové meze, nepoctivý relay; relace mezi zařízeními přes hloupou rouru (1 MiB oběma směry, odvolané zařízení, změněný a přehraný bajt, utnutí), viz [api/apssh_control.md](api/apssh_control.md) |
| `test_net_*` | jen s `ITHACA_LIB_WITH_APSSH`: sokety TCP na `127.0.0.1`, viz [api/net.md](api/net.md) |
| `test_apssh_transport_*` | transport bez sítě: kodek WebSocketu (RFC 6455), adresa relay, trubka v paměti, vlákno spojení a opakování pokusů |
| `test_apssh_network_*` | **skutečné TLS a WebSocket na `127.0.0.1`** proti testovacímu serveru `tests/apssh/transport/tls_test_server.py` (jen standardní knihovna Pythonu; bez `python3` testy **selžou**, nepřeskakují se): ověření certifikátu, kódy zavření, meze, řídicí spojení s výpadkem a obnovou, relace dvou zařízení přes datovou nohu; viz [api/apssh_transport.md](api/apssh_transport.md), [api/apssh_connection.md](api/apssh_connection.md) |
| `test_apssh_connection_*` | spojení nad trubkou v paměti: záruka „stav dřív než událost“ u `ControlConnection` a `SessionConnection` |
| `test_apssh_profile_*`, `test_apssh_device_*` | profil zařízení (soubory, práva, zámek, poškození, pravidla přijetí seznamu, připnutí klíče služby) a fasáda bez sítě; píší jen do dočasných složek. Celý průběh dvou zařízení a program `apssh` zkouší `test_apssh_python` (`test_device.py`) |
| `test_apssh_local_ui_*` | webové rozhraní bez relay: rozbor HTTP a meze, pomalý klient, mez spojení, proud událostí, ochrana (token, Host, Origin, Sec-Fetch-Site, metody, typ obsahu), vložená stránka, kontrola vstupu akcí. Dva programy `apssh gui` proti relay zkouší `test_apssh_python` (`test_gui.py`) |
| `test_osauth_*` | jen s `ITHACA_LIB_WITH_APSSH`: účet procesu a ověřovače hesla; skutečné heslo se nepoužívá a proti systému se žádné nezkouší, viz [api/osauth.md](api/osauth.md) |
| `test_apssh_ssh_*` | jen s `ITHACA_LIB_WITH_APSSH_SSH`: SSH nad proudem v paměti – klíč hostitele, heslo a povolení, blokace, `exec`, podvržený klíč, viz [api/apssh_ssh.md](api/apssh_ssh.md) |
| `test_apssh_c_api` | ploché C API proti sdílené knihovně `apssh`: hlavička v čistém C, chyby místo výjimek, NULL, paměť, viz [api/apssh_c.md](api/apssh_c.md) |
| `test_apssh_python` | balíček Pythonu `apssh` (potřebuje `cffi`, jinak se přeskočí): toky registrace, přidání zařízení a spojení přes API Pythonu proti vektorům, shoda seznamu funkcí C API a Pythonu, události logu, viz [api/apssh_python.md](api/apssh_python.md) |
| `test_codemap` | generátor mapy kódu a lint (`tools/tests/test_codemap.py`): stejné pořadí a oddělovače cest na všech systémech, kontrola `--check` nezávislá na koncích řádků a jménu složky |
| `test_apssh_events_catalog_generated` | generovaný katalog událostí v knihovně odpovídá `log-events.json` (`tools/apssh/generate_event_catalog.py --check`) |
| `test_layers` | hlavičky souborů a pravidla vrstev (`tools/codemap.py --lint --layers docs/layers.json`) |

## Jak knihovnu připojit z aplikace

```cmake
set(ITHACA_LIB_WITH_AUDIO OFF)   # volby se nastaví před připojením
add_subdirectory(${ITHACA_LIB_DIR} ${CMAKE_BINARY_DIR}/ithaca-lib EXCLUDE_FROM_ALL)
target_link_libraries(my-app PRIVATE ithaca::core)
```

Podrobnosti (hledání složky knihovny, pre-build synchronizace ve wrapperu) jsou v
[architecture.md](architecture.md), kap. 1.5.
