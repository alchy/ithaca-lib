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
| [api/core.md](api/core.md), [api/log.md](api/log.md), [api/util.md](api/util.md) | `ithaca::core`: chyby a verze (`Result<T>`, `Status`), logger (kanály, úrovně, soubor s rotací, odběratelé, real-time fronta, cesta bez ořezu `logFull`), nástroje (adresář konfigurace, zpráva o pádu, i18n, CRC-32, pořadí bajtů `endian.h`, UTF-8 validace + deterministické NFC `utf8.h`, bezpečná sanitizace názvů souborů `safe_filename.h`), kódování textu Base32 / Crockford (včetně bitového proudu a `StrictCaseInsensitive`) / Base45, pomocníci vlastního C ABI (`c_buffer.h`, `c_abi_guard.h`) a podmíněné `jni_raii.h` |
| [api/io.md](api/io.md) | `ithaca::io`: `Vfs` a nativní adaptér, soubory, JSON, předvolby, obrázek v paměti, otisky, soukromý soubor (zápis, fail-closed čtení, skartace) |
| [api/artifact.md](api/artifact.md) | `ithaca::artifact`: normalizovaný soubor mezi moduly (hlavička + přílohy, atomický zápis, sledování změn) |
| [api/audio.md](api/audio.md), [api/midi.md](api/midi.md) | `ithaca::audio_port`, `ithaca::audio`, `ithaca::midi_port`, `ithaca::midi`: porty, falešné adaptéry a adaptéry nad miniaudio a RtMidi |
| [api/hooks.md](api/hooks.md) | `ithaca::hooks`: kontrakty hook vrstvy (snímek stavu, parametry, příkazy, služby, úlohy a zámky) |
| [api/view.md](api/view.md) | `ithaca::view`: kontrakt kreslení a ovládání bez ImGui (`Ui`, `Canvas`, mřížka, vstup), ISO QR kodér (`qr_code.h`), sdílené widgety (`DiagnosticBanner`, `StepHeader`) a inventura ImGui → `view` |
| [api/testkit.md](api/testkit.md) | `ithaca::testkit`: testy stránek bez okna (`RecordingUi`, `ProbeCanvas`, falešné hooky, golden soubory); `ithaca::ap_testkit`: dvojice relací v paměti `sessionPair()` |
| [api/render.md](api/render.md) | `ithaca::render_api`, `ithaca::render`: rozhraní rendereru bez typů OpenGL (textury, sítě, body a úsečky ve 3D, cíle mimo obrazovku), renderer v paměti, implementace nad OpenGL 3.3 |
| [api/gui.md](api/gui.md) | `ithaca::gui`: okno a smyčka aplikace (`runApp`, `AppHost`), 16 motivů (včetně 10 klidných produkčních tmavých/světlých), písma, obrázky, dialogy, bezpečnost okna (citlivá schránka, ochrana proti snímání obrazovky), systémová integrace (ikona v oznamovací oblasti, notifikace, události okna a zamčení relace OS, nečinnost), ploché C ABI `gui_c.h` (`libithaca_gui`) |
| [api/gui_python.md](api/gui_python.md) | balíček Pythonu `ithaca.gui` (cffi nad `libithaca_gui`): rychlý start, rozvržení a widgety, motivy, ISO QR kódy, bezpečnost okna, úlohy na pozadí a bezokenní UI testy s `gui.AppHost(..., headless=True)` |
| [api/view3d.md](api/view3d.md) | `ithaca::view3d_core`, `ithaca::view3d`: kamera, výběr a omezení tahu bodů, stereo dvojice (matematika bez okna) a 3D pohled `Viewport` se split-screen mockupem stereoskopie |
| [api/tasks.md](api/tasks.md) | `ithaca::tasks`: správce úloh (strop vláken, fronta, zámky dat, doručení v `pump()`) a služby (příkazy za běhu, snímky s verzí) |
| [api/process.md](api/process.md) | `ithaca::process`: podproces (včetně POSIX `fork+chdir+execve` zálohy pro Android API < 34), JSON Lines, jednorázová úloha v Pythonu, trvalý pracovní proces |
| [api/workflow.md](api/workflow.md) | `ithaca::workflow`: modul kroku, registr kroků, stav z hlaviček artefaktů, relace, příkazová řádka kroku |
| [api/crypto.md](api/crypto.md) | `ithaca::crypto` (jen s `ITHACA_LIB_WITH_AP`): obálka nad mbedTLS – SHA-256 (i po částech), HMAC-SHA1/256/512, HKDF, PBKDF2-HMAC-SHA256/512, AEAD a sans-I/O stránkové/chunkované AEAD (`aead_pages.h`), X25519, P-256 (deterministický ECDSA, ECDH), náhoda, tajné bajty; Argon2id a BLAKE2b (referenční kód Argon2); port identity zařízení `DeviceKeys` a C11 callback továrna `c_device_keys.h` |
| [api/crypto_platform.md](api/crypto_platform.md) | `ithaca::crypto_platform` (jen s `ITHACA_LIB_WITH_AP`): klíče zařízení (`PlatformDeviceKeys`: Secure Enclave / klíčenka, TPM / CNG, Linux Secret Service) a tajemství (`PlatformSecretStore`) v úložišti OS; Linux bez trezoru softwarová záloha v souboru profilu (`linux_file`) |
| [api/net.md](api/net.md) | `ithaca::net` (jen s `ITHACA_LIB_WITH_AP`): sokety TCP nad Winsock a BSD sokety – spojení podle jména s mezí, neblokující čtení a zápis, čekání s budíkem, naslouchání |
| [api/ap_codec.md](api/ap_codec.md) | `ithaca::ap_codec` (jen s `ITHACA_LIB_WITH_AP`): přísné deterministické CBOR, hex, UTF-8 |
| [api/ap_events.md](api/ap_events.md) | `ithaca::ap_events`: deterministický log protokolu ap – katalog 93 událostí generovaný z `log-events.json`, kodér zprávy, zápis do `ithaca::log` |
| [api/ap_secure.md](api/ap_secure.md) | `ithaca::ap_secure` (vrstva L2, bez I/O): obal relay (Noise NK) a ap obal (Noise NN) jako stavové automaty, rámce a výměna klíče, ověřovací rámec, otisky a párovací kód, obalení tajemství, zapečetění pro zařízení (`sealToDevice` / `openFromDevice`) |
| [api/ap_identity.md](api/ap_identity.md) | `ithaca::ap_identity` (vrstva L4, bez I/O): seznam zařízení podepsaný uživatelským klíčem, pravidla přijetí, nová verze seznamu, `DeviceListKeeper` |
| [api/ap_control.md](api/ap_control.md) | `ithaca::ap_control` (vrstva L5, bez I/O): typované řídicí zprávy s přísným kodekem, automat zařízení `ControlClient`, automat relay `ControlServer`, který vydává příkazy a čeká na výsledky; relace mezi zařízeními `DeviceSession` (token nohy, ap obal, šifrovaný proud, řádné zavření) |
| [api/ap_transport.md](api/ap_transport.md) | `ithaca::ap_transport` (vrstva L1): port `Link`, vlastní klient WebSocketu přes TLS, trubka v paměti, HTTP GET, vlákno spojení `LinkRunner` s opakováním pokusů; místo pro proxy (spike S7) |
| [api/ap_connection.md](api/ap_connection.md) | `ithaca::ap_connection`: spojení nad skutečnou sítí – `fetchCompat`, `ControlConnection` (řídicí spojení s vláknem, frontou událostí a obnovou po výpadku), `SessionConnection` (relace nad datovou nohou); zkouška živého relay `ap-probe` |
| [api/ap_profile.md](api/ap_profile.md) | `ithaca::ap_profile`: profil zařízení na disku – soubory a jejich práva, identita, nastavení, účet se seznamem zařízení, připnutý klíč služby, zámek proti druhému procesu, chování k poškozeným souborům |
| [api/ap_device.md](api/ap_device.md) | `ithaca::ap_device` (**fasáda L6**): třída `Device` – zařízení s profilem, řídicím spojením a relacemi; registrace, přidání zařízení, seznam, přejmenování a odvolání, události; relace `Session` (samostatná hlavička `session.h`, probuzení `wake()`) |
| [api/ap_local_ui.md](api/ap_local_ui.md) | `ithaca::ap_local_web`: místní webové rozhraní pro libovolnou aplikaci – server HTTP jen na `127.0.0.1`, `UiBackend`, ochrana a token sezení (`LocalUi`), stránka vložená v programu; bez protokolu a bez SSH |
| [api/ap_c.md](api/ap_c.md) | ploché C API `ap_c.h` (`AP_API_VERSION 11500`) a sdílená knihovna `ap` (cíl `ithaca::ap_shared`): pravidla rozhraní, výchozí protokol v4, seznam funkcí (`ap_client_*`, `ap_server_*`, `ap_session_*`, `ap_device_*`), tvary JSON a kompletní primitiva (Base32 / Crockford včetně bitového proudu / Base45, SHA-256, HMAC-SHA1/256/512, BLAKE2b, Argon2id, PBKDF2, stránkové/chunkované AEAD `ap_aead_*`, UTF-8/NFC, `ap_sanitize_filename`, zapečetění, soukromý soubor) |
| [api/ap_python.md](api/ap_python.md) | Python knihovna `ithaca` (`pip install -e python`, `py.typed`, bez `numpy`): fasáda `ithaca.ap` (`Device`/`Session` s výchozím protokolem v4, `core`, `server`, `platform`, `primitives`), samostatný modul `ithaca.crypto` a sdílený načítač `ithaca._cffi_loader` |
| [ap/design.md](ap/design.md) | `ithaca::ap`: zadání protokolu ap – vrstvy L0–L6 (síť, kryptografie, identita, služba, API pro C++ i Python), řezy R1–R8; zdroj pravdy pro projekt ap |
| [ap/pairing.md](ap/pairing.md) | párování se závazkem (verze 2 zpráv): QR jako hlavní cesta, krátký kód (6 číslic) jako záloha, kryptografie, API po vrstvách s příklady v C++ i Pythonu, rozbor hrozeb |
| [ap/mailbox.md](ap/mailbox.md) | offline schránka a push (verze 2 zpráv): zapečetěné boxy pro offline zařízení, meze, `peer_offline`, API s příklady, povinnosti relay |
| [ap/invite-notices.md](ap/invite-notices.md) | řídicí zprávy verze 3: box výsledku pozvánky (`invite_done` → `invite_result` / `invite_status`) a oznámení `contact_account_reset`; vyjednání, rozhraní po vrstvách, povinnosti relay |
| [protocols/ap-protocol.md](protocols/ap-protocol.md) | bajty protokolu ap na drátě (závazně): otisky, obal relay, ap obal, rámce, podpisy, obalení tajemství |
| [protocols/ap-registry.md](protocols/ap-registry.md) | seznam zařízení (závazně): formát, podpis, pravidla přijetí, nová verze |
| [protocols/ap-messages.md](protocols/ap-messages.md) | katalog řídicích zpráv ap (zařízení ↔ `ap-relay`), chybové kódy; schéma [`ap-messages.cddl`](protocols/ap-messages.cddl) |
| [protocols/ap-log-events.md](protocols/ap-log-events.md) | katalog událostí logu ap (závazně): jména, úrovně, kanály, pole, pravidla zápisu |
| [protocols/artifact-header.md](protocols/artifact-header.md) | hlavička normalizovaného souboru (závazně) |
| [protocols/job-events.md](protocols/job-events.md) | protokol `ithaca-job-events/1` mezi aplikací a podprocesem (závazně) |
| [guides/writing-a-page.md](guides/writing-a-page.md) | jak napsat stránku GUI proti `view::Ui` a hook vrstvě a otestovat ji bez okna |
| [guides/m3b-trial-port.md](guides/m3b-trial-port.md) | brána M3b: zkušební přepis stránky legacy a panelu editoru, kritéria zmrazení kontraktu |
| [guides/cmake-helpers.md](guides/cmake-helpers.md) | funkce CMake pro aplikace: `ithaca_add_executable` (manifest UTF-8), `ithaca_lib_require`, `ithaca_generate_registry`, per-target `ithaca_enable_release_hardening`, `ithaca_apply_shared_c_abi_exports` a `ithaca_assert_no_forbidden_links` |
| [guides/file-header.md](guides/file-header.md) | povinná hlavička zdrojového souboru (`@component`, `@purpose`, `@depends`) a lint |
| [code-map/](code-map/README.md) | mapa kódu generovaná nástrojem `orchestrator/codemap.py` |
| [../orchestrator/README.md](../orchestrator/README.md) | orchestrátor: projektový portál pro vývoj s AI agenty (samostatný nástroj, není součástí knihovny); příručka [REST API](../orchestrator/docs/api.md) a [webového rozhraní](../orchestrator/docs/web.md) |
| [`../3rd-party/VERSIONS.md`](../3rd-party/VERSIONS.md) | verze, původ a licence zkopírovaných cizích knihoven |

Stránky jednotlivých vrstev (`api/<vrstva>.md`) vznikají vždy ve stejném milníku jako vrstva.
Referenční pravdou API jsou veřejné hlavičky v `include/ithaca/`.

## Stav

Postavené jsou všechny komponenty z tabulky výše; každá má testy v CTestu a stránku v `api/`.
Naposledy přibylo jádro protokolu ap bez I/O (volba `ITHACA_LIB_WITH_AP`): `crypto`,
`ap_codec`, `ap_events`, `ap_secure` (L2), `ap_identity` (L4) a `ap_control` (L5,
řídicí spojení pro zařízení i relay a relace mezi zařízeními nad datovou nohou), ověřené proti zlatým vektorům v `tests/fixtures/ap/` bajt
po bajtu; nad nimi ploché C API ve sdílené knihovně `ap` a balíček Pythonu `ithaca.ap`.
Naposledy přibyla **síť** (první síťový kód knihovny): sokety `net`, klient TLS v `crypto`
s ověřením certifikátu úložištěm systému, transport `ap_transport` (L1: vlastní WebSocket,
vlákno spojení) a `ap_connection` (řídicí spojení a relace nad datovou nohou, které se na relay
připojí samy), vše i v C API 1.2.0 a v balíčku Pythonu. Naposledy přibyla **fasáda L6**:
profil zařízení na disku (`ap_profile`), třída `Device` (`ap_device`, C API 1.3.0
`ap_device_*`, Python `ap.Device`) a místní webové rozhraní `ap_local_web` pro aplikace.
Konkrétní koncové aplikace (např. vzdálený terminál, správa serverů nebo komunikace) stojí nad
knihovnou ve samostatných projektech.

Kde je sestavení ověřené:

| Systém | Překladač | Sestavení | Stav |
|---|---|---|---|
| macOS | Apple clang | vše zapnuté (okno, zvuk, MIDI, 3D) | původní vývojová platforma; komponenty ap na macOS zatím nikdo nepřekládal |
| Windows 11 | MSVC 19.44 (Visual Studio 2022), Ninja | bez okna, zvuku, MIDI a 3D, s `ITHACA_LIB_WITH_AP=ON` | ověřeno: 155 testů projde (včetně sítě: `net`, TLS, WebSocket, spojení, fasáda s profilem); stav před doplňkem `crypto_platform` – jeho testy na Windows zatím neběžely |
| Linux (Rocky Linux 10) | GCC 14.4.1, CMake 3.31, Makefiles | bez okna, zvuku, MIDI a 3D, s `ITHACA_LIB_WITH_AP=ON` | ověřeno před přidáním relace mezi zařízeními (`DeviceSession`): 134 testů ze 134 včetně `ap_control`, C API, sdílené knihovny `libap.so` a balíčku Pythonu `ap` (s balíčky z `python/requirements.txt` a `python/ithaca/ap/requirements.txt`; bez nich se 4 testy přeskočí). **Síťové komponenty (`net`, TLS, `ap_transport`, `ap_connection`) na Linuxu ani macOS zatím nikdo nepřekládal** – pustit `ctest -R "test_net_|test_ap_transport|test_ap_network"` |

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
./ithaca-lib-run.sh clean -DITHACA_LIB_WITH_AP=ON   # volby CMake se předají konfiguraci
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
./ithaca-lib-run.sh clean -DITHACA_LIB_WITH_AP=ON    # sestavení pro ap a relay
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
- Sdílená knihovna protokolu vzniká v `build-linux/ap/libap.so` a exportuje jen funkce
  z `ap_c.h` (skrytá viditelnost, `--exclude-libs,ALL`, seznam exportů linkeru).

### Testy s Pythonem

Čtyři testy potřebují balíčky Pythonu. Bez nich se **přeskočí** – CTest je ukáže jako `Skipped`
a ve výpisu testu (`ctest --output-on-failure -R <jméno> -V`, log `logs/ithaca-lib-test.log`)
je, který balíček chybí a jak ho doinstalovat; na chybějící `cffi` upozorní CMake už při
konfiguraci.

| Test | Balíčky | Instalace |
|---|---|---|
| `test_artifact_python`, `test_artifact_cross_python_writer`, `test_artifact_cross_cpp_writer` | `msgpack`, `numpy` | `python3 -m pip install -r python/requirements.txt` |
| `test_ap_python` (jen s `ITHACA_LIB_WITH_AP`) | `cffi` | `python3 -m pip install -r python/ithaca/ap/requirements.txt` |

Na Rocky Linuxu, kde systémový Python nemá `pip`: `sudo dnf install python3-pip`, nebo vlastní
prostředí `python3 -m venv .venv && .venv/bin/pip install -r python/requirements.txt -r python/ithaca/ap/requirements.txt`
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
.\ithaca-lib-run.ps1 clean -DITHACA_LIB_WITH_AP=ON  # volby CMake se předají konfiguraci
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
| `ITHACA_LIB_WITH_AP` | `OFF` | protokol ap: `ithaca::crypto` nad mbedTLS, sokety `ithaca::net`, jádro protokolu `ithaca::ap_codec`, `ap_events`, `ap_secure`, `ap_identity`, `ap_control`, síť `ap_transport` a `ap_connection` a sdílená knihovna `ap` (`ithaca::ap_shared`) |
| `ITHACA_LIB_POSITION_INDEPENDENT_CODE` | `ON` | překlad cílů knihovny s `-fPIC` (na Windows bez účinku) |
| `ITHACA_LIB_SANITIZERS` | `OFF` | per-target ASan + UBSan pro cíle volající `ithaca_enable_release_hardening` |
| `ITHACA_LIB_BUILD_TESTS` | `ON` jen když je knihovna kořenový projekt | testy knihovny |

Skripty `ithaca-lib-run.ps1` (Windows) a `ithaca-lib-run.sh` na Linuxu vypínají `GUI`, `AUDIO`,
`MIDI` a `VIEW3D`, pokud je volbou nezapnete. Sestavení pro terminálový režim a relay na Linuxu
ručně:

```
cmake -S . -B build-ap -DITHACA_LIB_WITH_AP=ON \
      -DITHACA_LIB_WITH_GUI=OFF -DITHACA_LIB_WITH_AUDIO=OFF -DITHACA_LIB_WITH_MIDI=OFF -DITHACA_LIB_WITH_VIEW3D=OFF
cmake --build build-ap -j 8 && ctest --test-dir build-ap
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
| `test_crypto_*` | jen s `ITHACA_LIB_WITH_AP`: známé vektory (RFC, NIST) a negativní případy komponenty `crypto`, viz [api/crypto.md](api/crypto.md) |
| `test_crypto_platform_*` | jen s `ITHACA_LIB_WITH_AP`: klíče a tajemství v úložišti OS (macOS klíčenka, Windows DPAPI / CNG; Linux přes falešný trezor a soubor, `test_crypto_platform_linux_*`), viz [api/crypto_platform.md](api/crypto_platform.md). Testy se skutečným úložištěm OS (`test_crypto_platform_os_*`, `test_crypto_platform_example`, štítek `os_keystore`) běží **jen na vyžádání** (`ITHACA_TEST_OS_KEYSTORE=1`), jinak Skipped |
| `test_ap_codec_*`, `test_ap_events_*`, `test_ap_secure_*`, `test_ap_identity_*` | jen s `ITHACA_LIB_WITH_AP`: jádro protokolu ap proti zlatým vektorům `tests/fixtures/ap/` bajt po bajtu (CBOR, 93 událostí logu, Noise NK a NN, rámce, ověřovací rámec, otisky, obalení tajemství, seznam zařízení a 24 případů pravidel přijetí), viz stránky `api/ap_*.md` |
| `test_ap_control_*` | řídicí spojení: kodek zpráv proti `messages.json`, 11 toků `ControlClient` × `ControlServer` proti `control-flows.json` (bajty zpráv a posloupnost logu), oprávnění, časové meze, nepoctivý relay; relace mezi zařízeními přes hloupou rouru (1 MiB oběma směry, odvolané zařízení, změněný a přehraný bajt, utnutí), viz [api/ap_control.md](api/ap_control.md) |
| `test_net_*` | jen s `ITHACA_LIB_WITH_AP`: sokety TCP na `127.0.0.1`, viz [api/net.md](api/net.md) |
| `test_ap_transport_*` | transport bez sítě: kodek WebSocketu (RFC 6455), adresa relay, trubka v paměti, vlákno spojení a opakování pokusů |
| `test_ap_network_*` | **skutečné TLS a WebSocket na `127.0.0.1`** proti testovacímu serveru `tests/ap/transport/tls_test_server.py` (jen standardní knihovna Pythonu; bez `python3` testy **selžou**, nepřeskakují se): ověření certifikátu, kódy zavření, meze, řídicí spojení s výpadkem a obnovou, relace dvou zařízení přes datovou nohu; viz [api/ap_transport.md](api/ap_transport.md), [api/ap_connection.md](api/ap_connection.md) |
| `test_ap_connection_*` | spojení nad trubkou v paměti: záruka „stav dřív než událost“ u `ControlConnection` a `SessionConnection` |
| `test_ap_profile_*`, `test_ap_device_*` | profil zařízení (soubory, práva, zámek, poškození, pravidla přijetí seznamu, připnutí klíče služby) a fasáda bez sítě; píší jen do dočasných složek. `test_ap_device_session`: `session.h`, `sessionPair`, `Session::wake` (i souběh; ověřeno pod TSan). Celý průběh dvou zařízení zkouší `test_ap_python` (`test_device.py`) |
| `test_ap_local_ui_*` | místní webové rozhraní: rozbor HTTP a meze, pomalý klient, mez spojení, proud událostí, ochrana (token, Origin) nad vlastní službou, výjimka služby, spouštěč prohlížeče |
| `test_ap_c_api` | ploché C API proti sdílené knihovně `ap`: hlavička v čistém C, chyby místo výjimek, NULL, paměť, viz [api/ap_c.md](api/ap_c.md) |
| `test_ap_python` | balíček Pythonu `ithaca.ap` (potřebuje `cffi`, jinak se přeskočí): toky registrace, přidání zařízení a spojení přes API Pythonu proti vektorům, shoda seznamu funkcí C API a Pythonu, události logu, viz [api/ap_python.md](api/ap_python.md) |
| `test_codemap` | generátor mapy kódu a lint (`orchestrator/tests/test_codemap.py`): stejné pořadí a oddělovače cest na všech systémech, kontrola `--check` nezávislá na koncích řádků a jménu složky |
| `test_ap_events_catalog_generated` | generovaný katalog událostí v knihovně odpovídá `log-events.json` (`tools/ap/generate_event_catalog.py --check`) |
| `test_layers` | hlavičky souborů a pravidla vrstev (`orchestrator/codemap.py --lint --layers docs/layers.json`) |
| `test_doc_examples` | příklady kódu v `docs/api` a `docs/ap` (`tools/doc_examples.py`, jen Clang/GCC): bloky ` ```cpp ` / ` ```c ` se přeloží `-fsyntax-only` proti `include/`, ` ```python ` projde rozborem syntaxe. Úryvek se zkusí jako celý soubor i jako tělo funkce. Deklarace, které úryvek předpokládá (dodává je aplikace), stojí v komentáři `<!-- doc-check … -->` těsně před blokem; výpis podpisů nebo kostru s `...` vyřadí `<!-- doc-check: skip - důvod -->`. `test_doc_examples_tool` testuje samotný nástroj |

## Jak knihovnu připojit z aplikace

```cmake
set(ITHACA_LIB_WITH_AUDIO OFF)   # volby se nastaví před připojením
add_subdirectory(${ITHACA_LIB_DIR} ${CMAKE_BINARY_DIR}/ithaca-lib EXCLUDE_FROM_ALL)
target_link_libraries(my-app PRIVATE ithaca::core)
```

Podrobnosti (hledání složky knihovny, pre-build synchronizace ve wrapperu) jsou v
[architecture.md](architecture.md), kap. 1.5.
