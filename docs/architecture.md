# Návrh vrstev a veřejného API knihovny `ithaca-lib`

Stav: **návrh k odsouhlasení** (žádná implementace). Autor: architekt úseku `lib`.
Podklady: průzkumy úseků `legacy` a `avatar` (požadavky `req-*`, rizika `risk-*`, mapy `doc-map`,
`summary-player-loader`, `doc_bridge`) a čtení starých zdrojů v `2refactor/`.

Úryvky kódu v tomto dokumentu jsou **ukázky tvaru API pro fázi návrhu**, ne hotové hlavičky. Jména se při
stavbě mohou drobně změnit; tvar vrstev, směr závislostí a pravidla jsou závazná část návrhu.
Podle rozhodnutí D1 jsou **referenční pravdou hlavičky**: jakmile vrstva vznikne, její úryvky se z tohoto
dokumentu odstraní a nahradí odkazem na hlavičku a na stránku `docs/api/<vrstva>.md` (kap. 1.6). V
`architecture.md` pak zůstanou jen vrstvy, závislosti, vlákna a pravidla.

## 0. Výchozí rozhodnutí

### 0.1 Rozhodnutí uživatele, která mají přednost před doporučeními průzkumů

| Téma | Průzkum doporučoval | Platí (rozhodnutí uživatele) | Důsledek pro návrh |
|---|---|---|---|
| ImGui | nechat veřejné, schovat jen SDL a GL | **ImGui, SDL i OpenGL jsou vnitřní detail** | aplikace kreslí jen přes `view::Ui` a `view::Canvas`; obě GUI se přepisují; sada widgetů musí být úplná (kap. 5.4) |
| Profil `compact` 800×480 | ponechat jako „malé okno“ | **nepřenáší se** | `Canvas::compact()` z kontraktu mizí; v legacy se upraví `ProbeCanvas`, testy shody a golden otisky |
| Raspberry Pi, KMSDRM, GLES | – | nepřenáší se | žádné `kPanelOnly`, `ITHACA_GLES`, `video_driver` |
| Šifrování | – | nepřenáší se | `io/file_handle` bez `DecryptingFileHandle`; `ithaca_crypto`, `sha256` se nepřebírají |
| Video | – | v knihovně jen port | adaptér Python + cv2 žije v editoru |
| Grafika | – | teď OpenGL 3, později SDL3 GPU | rozhraní `render::IRenderer` bez typů OpenGL (kap. 6.4) |
| Vkládání | – | předpona `ithaca/…` | `#include <ithaca/log/log.h>` |
| Běhový log | – | přes wrapper do `./logs/`, jinak uživatelská složka | `log::openAppLog` s pořadím zdrojů cesty (kap. 3.4) |
| Úlohy v GUI (api-items č. 34) | jedna úloha naráz | **běžící úloha nezamkne okno, úlohy jdou souběžně** | správce úloh `tasks::JobManager`, zámky jen nad kolidujícími daty, widget seznamu úloh (kap. 7.1, 7.2) |
| Objekty jako služby (č. 35) | – | **dlouho žijící objekty běží jako služby** | `tasks::Service`: životní cyklus, příkazy dovnitř, stavy ven, verze dat (kap. 7.3, 7.4) |
| Samostatné moduly (D4) | – | **krok workflow = modul spojený s ostatními jen normalizovanými soubory** | vrstvy `artifact` (hlavička souboru: formát, verze, původ, otisky) a `workflow` (rozhraní kroku, registr, CLI), kap. 9 |
| Průběžná aktualizace UV (č. 36) | ruční obnovení | **plátno i textura na modelu se obnovují samy** | aktualizace textur z jiného vlákna, celé i po oblastech (kap. 5.5, 6.3, 6.4) |

### 0.2 Zásady

1. **Jeden směr závislostí.** Vrstva smí vkládat jen vrstvy pod sebou podle tabulky v kap. 1.3. Hlídá to lint `tools/codemap.py` nad `docs/layers.json` (kap. 1.4).
2. **Kontrakt odděleně od implementace.** Vše, co potřebuje modul nebo stránka aplikace k překladu
   (plátno, widgety, hooky, porty), jsou čisté hlavičky bez třetích stran. Okno, zvuková karta a
   podprocesy jsou implementace, které linkuje až spustitelný program.
3. **Cizí knihovnu vkládá jen její adaptér** (`.cpp` uvnitř knihovny). Žádná veřejná hlavička
   nevkládá `imgui.h`, `SDL3/…`, OpenGL, `miniaudio.h`, `RtMidi.h`.
4. **RT cesta**: žádná alokace, zámek, I/O ani výjimka. Funkce volané z audio vlákna jsou `noexcept`
   a v dokumentaci hlavičky nesou značku `RT-SAFE`.
5. **Chyby se vracejí hodnotou.** Výjimky knihovna nevyhazuje (kap. 2.1).
6. **Jazyk**: C++20 (oba staré projekty mají `CMAKE_CXX_STANDARD 20`, bez rozšíření), nejnižší
   hardwarová vrstva zvuku a MIDI má rozhraní v C (C11). Identifikátory anglicky, komentáře v kódu
   česky bez diakritiky, dokumentace česky s diakritikou.
7. Knihovna nenastavuje globální volby překladače (`add_compile_options`), cizí kód překládá s `-w`.

---

## 1. Adresářová struktura a CMake

### 1.1 Adresáře

```
ithaca-lib/
  CMakeLists.txt                 koren: volby, 3rd-party cile, vrstvy, testy
  cmake/
    IthacaLib.cmake              ithaca_add_executable, ithaca_add_tests, ithaca_embed_fonts
    IthacaLibOptions.cmake       volby ITHACA_LIB_WITH_*
    ThirdParty.cmake             cile cizich knihoven (imgui, SDL3, rtmidi, ...), vse s -w
    check-public-headers.cmake   doplnkova kontrola: cizi hlavicky jen v adapterech (ctest test_public_headers)
    check-app-includes.cmake     kontrola pro aplikace: zadne imgui/SDL/GL v jejich kodu
    win/utf8.manifest            manifest UTF-8 pro kazdou spustitelnou na Windows
  include/ithaca/                VEREJNE hlavicky, jedina vkladaci cesta
    core/  log/  util/           -> cil ithaca::core
    io/                          -> ithaca::io
    hooks/                       -> ithaca::hooks      (hlavickovy)
    view/                        -> ithaca::view       (hlavickovy: geometrie, mrizka, platno, Ui, vstup)
    audio/  midi/  video/        -> ithaca::audio_port, ithaca::midi_port, ithaca::video_port (hlavickove)
                                    + ithaca::audio, ithaca::midi (adaptery)
    tasks/                       -> ithaca::tasks      (spravce uloh, sluzby)
    artifact/                    -> ithaca::artifact   (hlavicka normalizovaneho souboru)
    workflow/                    -> ithaca::workflow   (modul kroku, registr kroku, CLI)
    process/                     -> ithaca::process    (podproces, JSON Lines)
    render/                      -> ithaca::render
    gui/                         -> ithaca::gui
    view3d/                      -> ithaca::view3d_core (matematika), ithaca::view3d (viewport)
    testkit/                     -> ithaca::testkit
  src/<vrstva>/                  implementace + vlastni CMakeLists.txt kazde vrstvy
  tests/<vrstva>/test_*.cpp      doctest, jeden soubor = jeden test v ctest
  examples/                      hello-cli, hello-gui, hello-viewport, hello-audio, hello-process
  3rd-party/                     cizi kod beze zmen (jen cteni)
  docs/                          README.md (rozcestnik), architecture.md, layers.json, api/<vrstva>.md, protocols/, guides/, code-map/
  tools/                         codemap.py (lint hlavicek a vrstev + mapa kodu; pise koordinator), check-docs.cmake
  orchestrator/ ...              orchestrator (mimo knihovnu, nelinkuje se)
```

Vnitřní hlavičky (např. obal ImGui) leží v `src/<vrstva>/` a nejsou na vkládací cestě aplikací.

### 1.2 Cíle CMake a volby

| Cíl | Druh | Obsah | Staví se |
|---|---|---|---|
| `ithaca::core` | STATIC | `Result`, logger, util, adresář konfigurace, zpráva o pádu, RT priorita, i18n | vždy |
| `ithaca::hooks` | INTERFACE | kontrakty hook vrstvy (snímek stavu, parametry, příkazy, úlohy, služby) | vždy |
| `ithaca::view` | INTERFACE | geometrie, mřížka, `Canvas`, `Ui`, vstup, role barev a písem | vždy |
| `ithaca::io` | STATIC | `Vfs`, soubory, nativní adaptér, plochý JSON, předvolby, obrázek v paměti, sha1/crc32 | vždy |
| `ithaca::json` | INTERFACE | nlohmann/json z `3rd-party` | vždy |
| `ithaca::pocketfft`, `ithaca::eigen` | INTERFACE | volitelné hlavičkové cíle cizích knihoven pro legacy (rozhodnutí L3); knihovna sama je nepoužívá | vždy |
| `ithaca::audio_port`, `ithaca::midi_port`, `ithaca::video_port` | INTERFACE | porty; MIDI navíc `Event`, `parse`, `Queue`, jména portů | vždy |
| `ithaca::tasks` | STATIC | správce úloh na pozadí, zámky dat, služby (schránka příkazů, publikovaný stav, verze dat) | vždy |
| `ithaca::artifact` | STATIC | normalizovaný soubor: obálka (formát, verze, původ, otisky vstupů), čtení, zápis, validace, zastaralost | vždy |
| `ithaca::workflow` | STATIC | rozhraní modulu kroku, registr kroků, stav kroku, vstupní bod pro CLI | vždy |
| `ithaca::process` | STATIC | podproces, JSON Lines, úloha nad podprocesem, trvalý pracovní proces | vždy |
| `ithaca::audio` | STATIC | C vrstva + adaptér miniaudio (výstup, nahrávání) | `ITHACA_LIB_WITH_AUDIO` |
| `ithaca::midi` | STATIC | C vrstva + adaptér RtMidi | `ITHACA_LIB_WITH_MIDI` |
| `ithaca::render` | STATIC | `IRenderer` + implementace OpenGL 3.3 | `ITHACA_LIB_WITH_GUI` |
| `ithaca::gui` | STATIC | aplikace, okno, téma, písma, widgety, plátno, dialogy, headless | `ITHACA_LIB_WITH_GUI` |
| `ithaca::view3d_core` | INTERFACE | kamera, stereo, paprsek, picking (čistá matematika) | vždy |
| `ithaca::view3d` | STATIC | viewport do textury, vrstvy scény, tah bodů | `ITHACA_LIB_WITH_VIEW3D` (vyžaduje GUI) |
| `ithaca::render_api` | INTERFACE | jen hlavička rozhraní `render/renderer.h` (bez grafiky) | vždy |
| `ithaca::testkit` | INTERFACE | `MemVfs`, `ProbeCanvas`, `RecordingUi`, `FakeRenderer`, doctest | `ITHACA_LIB_BUILD_TESTS` nebo na žádost; funguje i s vypnutým GUI |

Volby (výchozí `ON`, kromě testů): `ITHACA_LIB_WITH_GUI`, `ITHACA_LIB_WITH_AUDIO`, `ITHACA_LIB_WITH_MIDI`,
`ITHACA_LIB_WITH_VIEW3D`, `ITHACA_LIB_BUILD_TESTS` (výchozí `ON` jen když je knihovna kořenový projekt),
`ITHACA_LIB_BUILD_EXAMPLES`. S `GUI=OFF AUDIO=OFF MIDI=OFF` se nepřekládá SDL, ImGui, miniaudio ani
RtMidi – to je sestavení pro CLI a testy (cíl: desítky sekund místo minut).

Pomocné funkce pro aplikace (`cmake/IthacaLib.cmake`):

```cmake
ithaca_add_executable(<name> [GUI] SOURCES ... DEPS ...)   # manifest UTF-8 (Windows), frameworky (macOS), vystup do build/
ithaca_add_tests(<prefix> <dir> <libs...>)                 # kazdy <dir>/test_<x>.cpp -> ctest test_<prefix>_<x>
ithaca_check_app_includes(<target>)                        # ctest: zdroje cile nevkladaji imgui/SDL/OpenGL/miniaudio/RtMidi
```

### 1.3 Povolené závislosti

Řádek smí vkládat sloupce označené `x` (a sám sebe). Cizí knihovny jsou vždy `PRIVATE`. Tabulka je po
cílech CMake pro čtení; strojová podoba po komponentách je `docs/layers.json` v kap. 1.4.

| vrstva ↓ smí vkládat → | core | hooks | view | json | io | *_port | tasks | process | render | gui | view3d_core | cizí kód (jen `.cpp`) |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| `core` | | | | | | | | | | | | systém (`avrt`, `dbghelp`) |
| `hooks` | x | | | | | | | | | | | – |
| `view` | | x | | | | | | | | | | – |
| `io` | x | | | x | | | | | | | | `stb_image` |
| `audio_port`, `midi_port` | | | | | | | | | | | | – |
| `video_port` | x | | | | x | | | | | | | – |
| `tasks` | x | x | | | | | | | | | | – |
| `process` | x | x | | x | | | x | | | | | systém |
| `audio` | x | | | | | x | | | | | | `miniaudio` |
| `midi` | x | | | | | x | | | | | | `RtMidi` |
| `render` | x | | | | x | | | | | | | OpenGL (+ loader na Windows) |
| `view3d_core` | | | x | | | | | | | | | – |
| `gui` | x | x | x | | x | | | | x | | | `imgui`, `SDL3` |
| `view3d` | x | | x | | | | | | x | x | x | – |
| `testkit` | x | x | x | | x | | | | x | | | `doctest` |

Dva řádky mimo tabulku (přibyly s rozhodnutím D4): `artifact` smí `core`, `io`, `json`; `workflow` smí `core`,
`hooks`, `view`, `io`, `json`, `tasks`, `artifact` – ne `gui` (stránka kroku kreslí přes `view::Ui`, takže modul
jde přeložit a testovat bez okna). `testkit` navíc smí `artifact`, `tasks` a `workflow` (test shody kroku).

(`hooks` vkládá z `core` jen `core/result.h`. `testkit` vkládá z `render` jen hlavičku rozhraní – samostatný
hlavičkový cíl `ithaca::render_api`, který se staví vždy, takže `testkit` jde přeložit i s vypnutým GUI.)

Záměrné mezery: `gui` nezná `tasks`, `process`, `audio` ani `midi` – widget seznamu úloh bere jen data
z `hooks` (`JobInfo`, `LockInfo`), seznam portů dodá hook vrstva aplikace; `tasks` a `process` neznají
`gui`; `tasks` nezná podprocesy; `view` a `hooks` neznají žádnou implementaci.

### 1.4 Komponenty, `docs/layers.json` a hlídání vrstev

Vrstvy hlídá **společný nástroj** `tools/codemap.py --lint --layers docs/layers.json` (popis v
`docs/guides/file-header.md`), spouštěný z CTestu jako `test_layers`. Vlastní `check-layers.cmake` knihovna
nemá. Každý zdrojový soubor knihovny proto začíná hlavičkou:

```cpp
// @component tasks
// @purpose   Spravce uloh na pozadi: fronta, soubeh, zamky dat, doruceni vysledku.
// @depends   core, hooks
// @thread    any
```

**Jména komponent** (přesně takto se píší do `@component`; komponenta = adresář pod `include/ithaca/` a
`src/`, s výjimkou portů, které sdílejí adresář se svým adaptérem a liší se hlavičkou souboru):

| `@component` | Cíl CMake | Soubory |
|---|---|---|
| `core` | `ithaca::core` | `core/` (`result.h`, `version.h`) |
| `log` | `ithaca::core` | `log/` |
| `util` | `ithaca::core` | `util/` |
| `io` | `ithaca::io` | `io/` |
| `hooks` | `ithaca::hooks` | `hooks/` |
| `view` | `ithaca::view` | `view/` |
| `tasks` | `ithaca::tasks` | `tasks/` (správce úloh i služby; samostatnou komponentu `services` nenavrhuji – služba bez správce nedává smysl) |
| `process` | `ithaca::process` | `process/` |
| `artifact` | `ithaca::artifact` | `artifact/` |
| `workflow` | `ithaca::workflow` | `workflow/` |
| `audio_port` | `ithaca::audio_port` | `audio/audio_backend.h`, `audio/audio_capture.h` |
| `audio` | `ithaca::audio` | `audio/hw_audio.h`, `audio/audio_factory.h`, `src/audio/` |
| `midi_port` | `ithaca::midi_port` | `midi/midi_*.h`, `midi/port_names.h` |
| `midi` | `ithaca::midi` | `midi/hw_midi.h`, `midi/midi_factory.h`, `src/midi/` |
| `video` | `ithaca::video_port` | `video/` |
| `render_api` | `ithaca::render_api` | `render/renderer.h` |
| `render` | `ithaca::render` | `src/render/` |
| `gui` | `ithaca::gui` | `gui/`, `src/gui/` |
| `view3d_core` | `ithaca::view3d_core` | `view3d/camera.h`, `stereo.h`, `picking.h` |
| `view3d` | `ithaca::view3d` | `view3d/viewport.h`, `src/view3d/` |
| `testkit` | `ithaca::testkit` | `testkit/` |
| `<komponenta>-tests` | testy | `tests/<komponenta>/` (stejná konvence jako `orchestrator-tests`) |
| `examples` | ukázky | `examples/` |

**`docs/layers.json`** – tabulka 1.3 ve tvaru pro lint (komponenta → povolené závislosti; komponenta
sama na sebe se neuvádí). Tento blok se při M0 uloží beze změny jako soubor a tabulka 1.3 se z něj generuje:

```json
{
  "core":        [],
  "log":         ["core", "util"],
  "util":        ["core"],
  "hooks":       ["core"],
  "view":        ["hooks"],
  "io":          ["core", "log", "util"],
  "tasks":       ["core", "log", "util", "hooks"],
  "process":     ["core", "log", "util", "hooks", "tasks"],
  "artifact":    ["core", "log", "util", "io"],
  "workflow":    ["core", "log", "util", "io", "hooks", "view", "tasks", "artifact"],
  "audio_port":  [],
  "midi_port":   [],
  "video":       ["core", "io"],
  "audio":       ["core", "log", "util", "audio_port"],
  "midi":        ["core", "log", "util", "midi_port"],
  "render_api":  ["core", "io"],
  "render":      ["core", "log", "util", "io", "render_api"],
  "view3d_core": ["view"],
  "gui":         ["core", "log", "util", "io", "hooks", "view", "render_api", "render"],
  "view3d":      ["core", "log", "util", "view", "render_api", "gui", "view3d_core"],
  "testkit":     ["core", "log", "util", "io", "hooks", "view", "render_api", "tasks", "artifact", "workflow"],
  "examples":    ["core", "log", "util", "io", "hooks", "view", "tasks", "process", "artifact", "workflow", "audio_port", "audio",
                  "midi_port", "midi", "video", "gui", "view3d_core", "view3d"]
}
```

Pro testy se do souboru doplní řádky `"<komponenta>-tests"` = komponenta + její závislosti + `testkit`.
Jemnější dělení `core` / `log` / `util` uvnitř jednoho cíle CMake je záměrné: `util` nesmí záviset na
loggeru naopak než je uvedeno (`log` potřebuje `util/config_dir` pro soubor logu; `util/crash_handler`
čte černou skříňku přes ukazatel na funkci, ne přes vložení `log`).

Co lint neumí a hlídá se jinak:

1. **Cizí kód.** Pravidlo „veřejná hlavička nevkládá `imgui`, `SDL`, OpenGL, `glad`, `miniaudio`, `RtMidi`,
   `stb_`“ a „cizí hlavičku smí vložit jen soubor ze seznamu adaptérů“ (`nlohmann/json.hpp` jen
   `process/json_lines.h` a `io/layered_config.h`) hlídá malý skript `cmake/check-public-headers.cmake`
   (ctest `test_public_headers`). Návrh pro koordinátora: přidat do `codemap.py` cizí knihovny jako
   komponenty (`3p-imgui`, `3p-sdl` …) – pak by stačil jen `layers.json` a skript by odpadl.
2. **Vynucení překladačem**: vkládací cesty ImGui, SDL a miniaudio jsou u cílů `PRIVATE`, aplikace je na
   cestě vůbec nemá.
3. **`test_headers`**: každá veřejná hlavička se přeloží sama (odhalí chybějící `#include`).
4. **`test_minimal_build`**: konfigurace s vypnutým GUI, zvukem a MIDI se musí přeložit a projít testy.
5. **Pro aplikace** `ithaca_check_app_includes(target)`; oba cílové repozitáře mají vlastní `docs/layers.json`
   se svými komponentami a komponenty knihovny v něm uvádějí jako povolené závislosti (stránky GUI jen
   `view`, `hooks`; jádra modulů nic).

### 1.5 Připojení v cílových projektech

Návrh: **`add_subdirectory`**, ne instalovaný balíček. Důvody: oba průzkumy to žádají, knihovna se
vyvíjí souběžně s aplikacemi, statické sestavení s LTO a sanitizéry aplikace musí vidět zdroje, a
`find_package` by přidal krok instalace bez užitku.

```cmake
# v cilovem projektu: cmake/FindIthacaLibDir.cmake (asi 30 radku, kopie v obou repozitarich)
#   poradi: -DITHACA_LIB_DIR  ->  $ENV{ITHACA_LIB_DIR}  ->  ~/Projects/ithaca-lib  ->  <repo>/.ithaca-lib-cache/ithaca-lib
#   nenalezeno = chyba s presnym prikazem, jak knihovnu ziskat (wrapper nebo git clone)
set(ITHACA_LIB_WITH_AUDIO OFF)                      # editor zvuk nechce
add_subdirectory(${ITHACA_LIB_DIR} ${CMAKE_BINARY_DIR}/ithaca-lib EXCLUDE_FROM_ALL)
ithaca_lib_require(VERSION 0.1)                     # kontrola verze API knihovny
target_link_libraries(my-app PRIVATE ithaca::gui ithaca::view3d ithaca::process)
```

Pre-build synchronizaci dělá **wrapper** (`ithaca-*-run.sh/.ps1`), ne CMake: existuje-li
`~/Projects/ithaca-lib`, použije ji tak, jak je; jinak `git clone` / `git pull` do
`.ithaca-lib-cache/` (v `.gitignore`). CMake za překladu nic nestahuje. Wrapper zapíše do logu
použitou cestu a `git rev-parse HEAD` knihovny.

### 1.6 Dokumentace (rozhodnutí D1 a D2)

Stejná struktura jako v obou cílových repozitářích:

```
docs/
  README.md            rozcestnik: co kde je, jak knihovnu pripojit, odkazy na stranky vrstev
  architecture.md      tento dokument: vrstvy, zavislosti, vlakna, pravidla
  api/<vrstva>.md      jedna stranka na cil CMake
  protocols/           formaty na drate a na disku, kazdy s cislem verze
  guides/              postupy (novy widget, nova sluzba, pripojeni knihovny, golden testy)
  code-map/            mapa kodu generovana nastrojem tools/codemap.py (Mermaid; pise koordinator)
  orchestrator-api.md  REST API orchestratoru (uz existuje)
```

**Hlavičky jsou referenční pravda.** Nad každou veřejnou funkcí je krátký komentář (česky bez diakritiky):
co dělá, z jakého vlákna se smí volat (`GUI`, `RT-SAFE`, `libovolne`, `NE Z GUI VLAKNA`) a jak hlásí chybu.
Signatury se do `.md` neopisují; stránka vrstvy na hlavičky jen odkazuje.

**Osnova každé stránky `docs/api/<vrstva>.md`** (pevné nadpisy, hlídá je test): Účel · Závislosti ·
Vlákna a real-time · Hlavičky (tabulka: hlavička, k čemu je) · Klíčové typy · Chyby · Příklad (překládá se
jako test) · Hooky.

**Stránky, které knihovna bude mít** (jedna na cíl z kap. 1.2):

| Stránka | Cíl | Vzniká v milníku |
|---|---|---|
| `api/core.md` | `ithaca::core` (chyby, logger, util, konfigurace, zpráva o pádu, i18n) | M1 |
| `api/io.md` | `ithaca::io` | M2 |
| `api/third_party.md` | `ithaca::json`, `ithaca::pocketfft`, `ithaca::eigen` (verze, licence, pravidlo, kde se smí vkládat) | M0 |
| `api/hooks.md` | `ithaca::hooks` | M3 |
| `api/view.md` | `ithaca::view` (geometrie, mřížka, plátno, `Ui`, vstup) | M3 |
| `api/tasks.md` | `ithaca::tasks` (správce úloh, zámky dat, služby) | M4 |
| `api/process.md` | `ithaca::process` | M4 |
| `api/artifact.md` | `ithaca::artifact` | M2 |
| `api/workflow.md` | `ithaca::workflow` (rozhraní kroku, registr, CLI, test shody) | M4 |
| `api/audio_port.md`, `api/audio.md` | `ithaca::audio_port`, `ithaca::audio` | M5 |
| `api/midi_port.md`, `api/midi.md` | `ithaca::midi_port`, `ithaca::midi` | M5 |
| `api/video_port.md` | `ithaca::video_port` | M9 |
| `api/render.md` | `ithaca::render` | M6 |
| `api/gui.md` | `ithaca::gui` (aplikace, okno, témata, obrázky, dialogy, headless) | M6, M7 |
| `api/view3d_core.md`, `api/view3d.md` | `ithaca::view3d_core`, `ithaca::view3d` | M8 |
| `api/testkit.md` | `ithaca::testkit` | M3 |

`docs/protocols/`: `artifact-header.md` (obálka normalizovaného souboru, kap. 9.1), `job-events.md` (`ithaca-job-events/1`, kap. 7.6), `log-format.md` (řádek logu a zpráva
o pádu), `prefs.md` (plochý JSON předvoleb a `NamedLayout`), `screenshot-env.md` (proměnné `ITHACA_*` pro
běh bez obsluhy). `docs/guides/`: `connect-library.md`, `new-widget.md`, `new-service.md`, `golden-tests.md`,
`rt-rules.md`.

**Testy, které hlídají shodu dokumentace s kódem** (`tools/check-docs.cmake`, v `ctest`):

| Test | Co hlídá |
|---|---|
| `test_docs_pages` | každý vlastní cíl `ithaca::*` má stránku `docs/api/<vrstva>.md` a ta má všech osm nadpisů osnovy; cíle, které jen zpřístupňují cizí kód (`json`, `pocketfft`, `eigen`), sdílejí jednu stránku `api/third_party.md` (verze, licence, kde se smí vkládat) |
| `test_docs_headers` | každá veřejná hlavička z `include/ithaca/<vrstva>/` je v tabulce Hlavičky své stránky, a tabulka neuvádí hlavičku, která neexistuje |
| `test_docs_examples` | příklad stránky je skutečný soubor `tests/docs/example_<vrstva>.cpp` (přeloží se a spustí jako test); blok kódu ve stránce se musí shodovat se souborem mezi značkami, jinak test selže |
| `test_docs_comments` | nad každou veřejnou deklarací funkce v hlavičce je komentář a obsahuje značku vlákna (jednoduchá kontrola skriptem, ne úplný rozbor C++) |
| `test_docs_protocols` | číslo verze protokolu ve stránce `docs/protocols/*.md` se shoduje s konstantou v kódu (např. `kJobEventsProtocol`) |
| `test_docs_codemap` | `tools/codemap.py --check`: mapa v `docs/code-map/` odpovídá aktuálním souborům (jinak „spusť generátor“) |
| `test_layers`, `test_public_headers`, `test_headers` | hlavičky souborů (`@component`, `@purpose`, `@depends`), vrstvy podle `docs/layers.json`, cizí kód jen v adaptérech, samostatnost hlaviček (kap. 1.4) |

Stránka vrstvy vzniká **ve stejném milníku jako vrstva** (ne na konci) a je podmínkou „hotovo“. Orchestrátor
zůstává místem jednání o API a odkazuje na `docs/` v Gitu.

### 1.7 Vlákna – kdo co smí

| Vlákno | Kdo ho vlastní | Co na něm běží | Smí | Nesmí |
|---|---|---|---|---|
| **GUI** (hlavní) | `gui::runApp` | `IApp::onFrameBegin`, `draw`, `JobManager::pump` + `on_done`, nahrávání textur, `take` dialogů | krátké zámky; `submit`, `cancel`, `post`, `latest`, `snapshot`, `list` | čekat na výpočet, podproces, zařízení nebo audio vlákno; `Process::wait`, `Job::wait` |
| **audio výstup** | adaptér zvuku | `IAudioCallback::render` | atomiky, bezzámkové fronty, `LOG_RT_*`, `midi::Queue::pop` | zámek, alokace, I/O, výjimka, cokoli z `tasks`, `io`, `gui` |
| **audio vstup** | adaptér zvuku | `ICaptureSink::captured` | totéž co výstup | totéž co výstup |
| **MIDI adaptér** | adaptér MIDI | `IMidiSink::onMidi` | `midi::parse`, `Queue::push`, atomiky | blokovat |
| **flush RT logu** | `log::Logger` | `flushRtNow` po 10 ms, zápis do souboru, odběratelé | zámek loggeru, I/O | logovat z odběratele (potlačí se) |
| **pracovní vlákna úloh** | `tasks::JobManager` (nejvýš `max_parallel`) | `JobFn`, `process::runProcessJob` | cokoli ne-RT, blokovat, I/O; hlásit průběh přes `JobContext` | volat `Ui`, `Images` kromě `postUpdate/postRegion`, renderer |
| **vlákno služby** | `tasks::Service` (jedno na službu) | `onStart`, `onCommand`, `step`, `onStop`, `WorkerProcess::poll/send` | totéž co úloha; `publish` | totéž co úloha |
| **čtení podprocesu** | vlákno, které volá `Process::wait` (úloha nebo služba) | `ILineSink` | totéž co úloha | – |
| **dekódování obrázků** | `gui::ImageCache` (1 vlákno) | `io::loadImage` | I/O, pak `postUpdate` | renderer |
| **systémové dialogy** | SDL (libovolné vlákno) | uložení výsledku pod krátkým zámkem | nic dalšího | volat aplikaci (výsledek se vyzvedne přes `take` na vlákně GUI) |
| **zpráva o pádu** | obsluha signálu / SEH | `dumpBlackBox`, zápis souboru | jen funkce bezpečné v obsluze signálu | alokace, zámky |

Přechody mezi vlákny jsou jen čtyř druhů a každý má jednu třídu: bezzámková fronta (`midi::Queue`, RT log),
schránka příkazů (`tasks::Mailbox`), publikovaný neměnný snímek s verzí (`tasks::Published`) a výsledky
doručené při `pump()`. Sdílený měnitelný stav mezi vlákny mimo tyto čtyři cesty je chyba návrhu.

---

## 2. Vrstvy jednotlivě

### 2.1 `ithaca::core` – chyby, logger, util

**Účel:** základ bez třetích stran, který smí linkovat vše včetně hudebních modulů a CLI.

**Odkud:** `sdk/util/{log,crc32,parallel,denormals,utf8_path}.*`, `lib/util/{rt_priority,audio_thread,config_dir,crash_handler}.*`,
`lib/util/sysinfo.h`, `lib/ui/log_subscriber.h` (kruhový buffer logu bez GUI), mechanismus z `lib/ui/i18n.h`
(bez tabulky `kTable` – ta zůstává v legacy). Nepřebírá se `ithaca_crypto`, `sha256`, `note_name.h`,
`app_config`, `version.h`.

**Hlavičky:** `core/result.h`, `core/version.h`, `log/log.h`, `log/log_ring.h`, `util/utf8_path.h`,
`util/crc32.h`, `util/parallel.h`, `util/denormals.h`, `util/rt_priority.h`, `util/audio_thread.h`,
`util/config_dir.h`, `util/crash_handler.h`, `util/sysinfo.h`, `util/time.h` (`nowIso`), `util/i18n.h`.

**Hlášení chyb** – jedna konvence pro nový kód:

```cpp
// ithaca/core/result.h
namespace ithaca {

enum class ErrorCode : uint16_t { Ok = 0, InvalidArgument, NotFound, Io, Format, Unsupported, Busy, Cancelled, Timeout, Device, Internal };

struct Error {
    ErrorCode   code = ErrorCode::Ok;
    std::string message;                 // anglicky, pro log; GUI si text prelozi
    bool ok() const { return code == ErrorCode::Ok; }
};

template <class T>
class Result {                           // bud hodnota, nebo chyba; zadne vyjimky
public:
    Result(T value);
    Result(Error error);
    bool        ok() const;
    const T&    value() const;           // jen kdyz ok()
    T&&         take();
    const Error& error() const;
};
using Status = Error;                    // funkce bez navratove hodnoty vraci Status

} // namespace ithaca
```

Pravidla:
- Nové API (proces, obrázek, video, dialogy, konfigurace) vrací `Result<T>` / `Status`.
- **Převzaté porty** (`io::Vfs`, `IFileHandle`, `IAudioBackend`, `IMidiBackend`) si ponechají dnešní
  tvar `bool` + `std::string* err`. Důvod: v legacy je na nich několik set volání a změna podpisu by
  migraci zdražila bez užitku. Je to vědomá dvojkolejnost (viz otevřená otázka O3).
- RT funkce vracejí `bool` nebo celočíselný kód, nikdy `std::string`.
- Výjimky: knihovna žádné nevyhazuje; na hranici vlákna úlohy (`process::Job`) je jedna pojistka
  `try/catch`, která výjimku z cizího kódu převede na `Error{Internal}`.

**RT-bezpečné:** `LOG_RT_*`, `util/denormals.h`, `setupAudioThreadOnce` (alokuje nejvýš při prvním volání
– dnešní chování, zdokumentovat), `crc32`. Ostatní ne.

Logger má vlastní kapitolu 3.

`util/config_dir.h` – parametrizace jménem aplikace (dnes natvrdo `ithaca-legacy`):

```cpp
namespace ithaca::util {
struct AppDirs {
    std::string app;                     // "ithaca-legacy", "ithaca-editor"
    std::string config_dir;              // macOS ~/Library/Application Support/<app>, Windows %APPDATA%\<app>
};
AppDirs     appDirs(const std::string& app, const std::string& override_dir = {});
std::string configFile(const AppDirs& dirs, const std::string& name);
}
```

Jméno složky se mění z `.ithaca-config` na jméno aplikace – nová aplikace tak nepřevezme starý stav
(cesty k neexistujícím bankám, klíče panelu Pi; riziko z `risk-logger-rt` bod 5).

### 2.2 `ithaca::io` – soubory a formáty

**Účel:** port souborového systému, bezpečný zápis, drobné obecné formáty.

**Odkud:** `sdk/ports/io/vfs.*`, `sdk/io/file_handle.*` (bez řádků s `DecryptingFileHandle`),
`sdk/io/file_writer.*`, `lib/adapters/io_native/native_vfs.*`, `lib/app/flat_json.*`, `lib/app/prefs.*`
(jen jazyk, motiv, `RecentList`), `lib/tooling/work_dir.h`; z avatara `ia/io.h` jen obecné části
(`sha1Hex`, `sha1File`, `readText/writeText`) a `gui_image` jako vzor pro dekódování.
Nepřebírá se: `wav_reader`, `wav_writer`, `resample` (zůstávají v legacy).

**Hlavičky:** `io/vfs.h`, `io/file_handle.h`, `io/file_writer.h`, `io/native_vfs.h`, `io/flat_json.h`,
`io/prefs.h`, `io/layered_config.h`, `io/image.h`, `io/hash.h`, `io/work_dir.h`.

```cpp
// ithaca/io/vfs.h - beze zmeny tvaru proti sdk/ports/io/vfs.h
namespace ithaca::io {
class Vfs {
public:
    virtual ~Vfs() = default;
    virtual bool stat(const std::string& path, Stat& out) = 0;
    virtual bool list(const std::string& dir, std::vector<DirEntry>& out, std::string* err) = 0;
    virtual std::unique_ptr<IFileHandle> openRead(const std::string& path, std::string* err) = 0;
    virtual std::unique_ptr<IFileWriter> openWrite(const std::string& path, std::string* err) = 0;  // zapis do <path>.tmp + commit
    // parent, filename, join, normalize, isUnder, cwd, makeDirs, remove ...
};
Vfs& nativeVfs();
}

// ithaca/io/image.h - obrazek v pameti (hranice video portu, textur a exportu)
namespace ithaca::io {
enum class PixelFormat : uint8_t { Gray8, Rgb8, Rgba8, Rgba16 };
struct Image {
    int width = 0, height = 0, stride = 0;
    PixelFormat format = PixelFormat::Rgba8;
    std::vector<uint8_t> pixels;
};
Result<Image> loadImage(Vfs& vfs, const std::string& path);              // png, jpg (bez HEIC)
Status        savePng(Vfs& vfs, const std::string& path, const Image& image);
}

// ithaca/io/layered_config.h - vychozi JSON v repu + uzivatelska vrstva + promenna prostredi <PREFIX>_<KEY>
namespace ithaca::io {
class LayeredConfig {
public:
    Status      load(Vfs& vfs, const std::string& default_file, const std::string& user_file, const std::string& env_prefix);
    std::string getString(const std::string& key, const std::string& fallback = {}) const;
    Status      setUser(const std::string& key, const std::string& value);  // zapis jen do uzivatelske vrstvy
};
}
```

**RT:** `IFileHandle::read` (poziční čtení) smí volat pracovní vlákno streamování, ne audio vlákno.
Nic z `io` není RT-bezpečné.

Čtení `.npy/.npz` a `.obj` do knihovny **nenavrhuji** v první verzi – používá ho jen editor a je
svázané s jeho typem sítě; zůstane ve vrstvě Loadery/Savery editoru (viz O5).

### 2.3 `ithaca::hooks` – kontrakty hook vrstvy

Popsáno v kap. 5.7 (snímek stavu, parametry, příkazy) a 7.1–7.3 (úlohy, zámky, služby). Čisté hlavičky;
z knihovny vkládají jen `core/result.h`, aby je mohl vložit engine, modul i stránka GUI.

### 2.4 `ithaca::view` – kontrakt kreslení a ovládání

Čisté hlavičky bez ImGui a SDL: `view/geometry.h`, `view/grid.h`, `view/spacing.h`, `view/style.h`
(role barev a písem), `view/input.h`, `view/canvas.h`, `view/ui.h`. Popsáno v kap. 5.
Odkud: `sdk/view/{canvas,spacing}.h`, `lib/ui/grid/grid.h`, role z `lib/ui/theme.h`.

### 2.5 Porty a adaptéry zvuku, MIDI, videa – kap. 4 a 8
### 2.6 `ithaca::tasks` a `ithaca::process` – kap. 7
### 2.7 `ithaca::render`, `ithaca::gui` – kap. 5 a 6.4
### 2.8 `ithaca::view3d` – kap. 6

### 2.9 `ithaca::testkit`

**Odkud:** `sdk/testkit/{mem_vfs,probe_canvas}.h` (`conformance.h` zůstává v legacy).
`testkit/mem_vfs.h` (`MemVfs::addFile`), `testkit/probe_canvas.h` (plátno, které zapisuje volání),
`testkit/recording_ui.h` (totéž pro `view::Ui`, se skriptovatelným vstupem: „klikni na widget `id`“),
`testkit/fake_renderer.h` (zapisuje nahrání textur a kreslení – testy průběžné aktualizace bez grafiky),
`testkit/doctest_main.h`. Díky tomu jdou stránky aplikací testovat **bez SDL a ImGui**.

---

## 3. Logger

**Odkud:** `sdk/util/log.{h,cpp}` (583 řádků), `lib/ui/log_subscriber.h`, `openAppLog` z `lib/util/config_dir.*`,
trojí kopie flush vlákna (`app/gui/main.cpp`, `app/cli/main.cpp`, `lib/tooling/ui/tool_app.cpp`).

### 3.1 Co se zachovává beze změny chování

Úrovně `Debug, Info, Warning, Error, Fatal, Off`; kanály s tečkovou hierarchií a pevnou tabulkou 32
kanálů čtenou bez zámku; formát řádku `[HH:MM:SS.mmm] [component] [SEVERITY]: message`; makra
`LOG_DEBUG/INFO/WARN/ERROR/FATAL`, `LOG_RT_DEBUG/INFO/WARN/ERROR`, `ITHACA_LOG_CHANNEL`; černá skříňka
posledních 512 záznamů pro zprávu o pádu; počítadlo zahozených RT zpráv.

### 3.2 Co se mění

```cpp
// ithaca/log/log.h
namespace ithaca::log {

enum class Severity : uint8_t { Debug, Info, Warning, Error, Fatal, Off };

struct LogEntry {                        // mena pro odberatele
    uint64_t    timestamp_us;
    const char* component;               // plati jen po dobu volani odberatele
    Severity    severity;
    const char* message;
};

class Logger {
public:
    static Logger& instance();           // jeden logger na proces (drive default_())

    // -- nastaveni (ne-RT) --
    void setMinSeverity(Severity s);
    void setChannelLevels(const std::string& spec);        // "sampler=debug,gui=off"
    void setConsole(bool enabled);
    Status openFile(const std::string& path, uint64_t rotate_bytes = 5u << 20);   // rotace na .1
    void closeFile();

    // -- zapis z beznych vlaken: mutex, printf styl --
    void log(const char* component, Severity s, const char* format, ...);

    // -- zapis z RT vlaken: RT-SAFE, bez alokace a zamku, VICE zapisovatelu --
    void logRT(const char* component, Severity s, const char* format, ...) noexcept;
    uint64_t rtDroppedCount() const noexcept;

    // -- vyprazdnovani RT fronty: jedno vlakno knihovny (drive 3x zkopirovane v aplikacich) --
    void startRtFlush(int period_ms = 10);
    void stopRtFlush();
    int  flushRtNow();                   // pro testy a CLI bez vlakna

    // -- odberatele --
    using Subscriber   = std::function<void(const LogEntry&)>;
    using SubscriberId = uint32_t;
    SubscriberId addSubscriber(Subscriber fn);
    void         removeSubscriber(SubscriberId id);

    // -- cerna skrinka pro zpravu o padu: bez zamku a alokace --
    using BlackBoxSink = void (*)(const char* text, size_t len, void* user);
    void dumpBlackBox(BlackBoxSink sink, void* user) const noexcept;
};

} // namespace ithaca::log
```

**Více RT zapisovatelů místo SPSC.** Dnešní RT ring počítá s jediným zapisujícím vláknem. Ve sdílené
knihovně jich bude víc (výstup zvuku, nahrávání, druhá vrstva běhu v nástroji). Návrh: **ohraničená
bezzámková fronta MPSC se sekvenčním číslem ve slotu** (stejný Vyukovův vzor jako `midi::Queue`,
který už v legacy je a má test). 1024 slotů, zpráva 256 B, komponenta 32 B. Plná fronta = zpráva se
zahodí a započítá. Čte jediné flush vlákno. Zvažovanou alternativu „ring na vlákno“ nenavrhuji –
vyžaduje registraci vláken a slučování podle času, což je víc kódu i víc míst pro chybu.
Formátování (`vsnprintf` do slotu) zůstává na RT vlákně jako dnes; je bez alokace, ale není
formálně „wait-free“ – přijatelný a dnes ověřený kompromis.

**Odběratelé.** Dnes se volají pod zámkem a odběratel, který sám loguje, způsobí deadlock. Nově:
vláknově lokální příznak „jsem v odběrateli“ – vnořené logování se nedoručí odběratelům (jen do
souboru a konzole) a započítá se. `addSubscriber` vrací id pro odhlášení (dnes jen `clearSubscribers`).

**Stránka logu v GUI.** `log/log_ring.h` (dnes `gui::LogRingBuffer`) je obyčejný kruhový buffer
s mutexem bez závislosti na GUI: `LogRing ring(256); ring.attach(Logger::instance());` a widget
`ui.logView(ring)` ho jen čte (`snapshot()`).

**Výstup podprocesu** se do loggeru posílá po řádcích přes `process` (kanál `proc.<label>`), viz kap. 7.

**Přejmenování proti legacy** (jen tato; vše ostatní z `sdk/util/log.h` zůstává včetně `vlog`, `vlogRT`,
`setChannelLevel`, `clearChannelLevels`, `channelLevelsSpec`, `effectiveSeverity`, `channels`, `getMinSeverity`):

| Legacy | Knihovna | Proč |
|---|---|---|
| `Logger::default_()` | `Logger::instance()` | čitelnější jméno; makra se nemění, takže se to dotkne jen pár míst |
| `setOutputMode(console, file)` + `setLogFile` + `closeLogFile` | `setConsole`, `openFile` (s rotací), `closeFile` | rotace přechází z `openAppLog` do loggeru |
| `flushRTBuffer()` | `flushRtNow()` + `startRtFlush/stopRtFlush` | flush vlákno je nově v knihovně |
| `clearSubscribers()` | `removeSubscriber(id)` (+ `clearSubscribers()` zůstává pro testy) | odhlášení jednoho odběratele |
| `LogEntry { timestamp_us, topic, sev, message }` (`std::string`) | `LogEntry { timestamp_us, component, severity, message }` (`const char*`) | doručení bez alokace; odběratel si text zkopíruje, pokud ho potřebuje déle |

### 3.3 Makra

`LOG_INFO(channel, "fmt", ...)`, `LOG_RT_WARN(channel, "fmt", ...)` zůstávají (stovky použití v legacy).
Hák sampleru `EngineHooks::log(level, rt, component, text)` se napojí na `log("%s")` beze změny.

### 3.4 Soubor logu

```cpp
namespace ithaca::log {
struct AppLogOptions {
    std::string app;                     // "ithaca-legacy" -> ithaca-legacy.log
    std::string log_dir;                 // prazdne = rozhodni podle poradi nize
};
// Poradi: options.log_dir -> parametr --log-dir (aplikace ho preda) -> promenna ITHACA_LOG_DIR
//         -> <config_dir>/logs. Wrapper nastavuje ITHACA_LOG_DIR=./logs.
Result<std::string> openAppLog(const AppLogOptions& options);    // vraci skutecnou cestu
}
```

Zpráva o pádu (`crash::install`) se zapisuje do téhož adresáře. Jeden log, žádné zdvojení.

---

## 4. Zvuk a MIDI

**Odkud:** porty `sdk/ports/audio/{audio_backend,audio_capture}.h`, `sdk/ports/midi/{midi_backend,midi_event,midi_parse,midi_queue}.h`;
adaptéry `lib/adapters/audio_miniaudio/*`, `lib/adapters/midi_rtmidi/*`.

### 4.1 Tři patra

```
  aplikace / Player (legacy)
        |  C++ port:  audio::IAudioBackend, audio::IAudioCapture, midi::IMidiBackend      (ithaca::*_port)
        v
  C++ obal adapteru:  audio::makeOutput(), audio::makeCapture(), midi::makeInput()         (ithaca::audio, ithaca::midi)
        |  jednoduche C rozhrani:  ithaca_audio_*, ithaca_midi_*                           (hw_audio.h, hw_midi.h)
        v
  miniaudio.h / RtMidi.cpp   (3rd-party, vklada jen jeden .cpp)
```

Spodní patro je záměrně ploché C: neprůhledný ukazatel, prosté struktury, funkce vracejí kód chyby,
žádné třídy, šablony ani `std::string`. Horní patro je malé C++ s RAII a porty, které `Player` už zná.

### 4.2 C rozhraní (dole)

```c
/* ithaca/audio/hw_audio.h - C11, zadne C++ */
typedef struct ithaca_audio_stream ithaca_audio_stream;      /* nepruhledne */

typedef struct ithaca_audio_spec {
    int  device_index;        /* -1 = vychozi zarizeni systemu */
    int  sample_rate;         /* 48000 */
    int  block_size;          /* 256 */
    int  channels;            /* vystup: 2 */
    int  exclusive;           /* WASAPI exclusive */
    int  variable_block;      /* predat blok, jaky da zarizeni */
    int  periods;             /* 0 = vychozi adapteru */
} ithaca_audio_spec;

typedef struct ithaca_audio_device_info {
    int  index;  int is_default;  int sample_rate;  int period_frames;  int periods;  int exclusive;
    char name[128];  char backend[32];
} ithaca_audio_device_info;

/* RT-SAFE na strane volaneho: bezi na audio vlakne, nesmi blokovat */
typedef void (*ithaca_audio_render_fn)(void* user, float* interleaved, uint32_t frames);
typedef void (*ithaca_audio_capture_fn)(void* user, const float* interleaved, uint32_t frames, int channels);

int  ithaca_audio_list_outputs(ithaca_audio_device_info* out, int capacity, int* count);
int  ithaca_audio_list_inputs (ithaca_audio_device_info* out, int capacity, int* count);
int  ithaca_audio_open_output (const ithaca_audio_spec* spec, ithaca_audio_render_fn fn, void* user, ithaca_audio_stream** out);
int  ithaca_audio_open_input  (const ithaca_audio_spec* spec, ithaca_audio_capture_fn fn, void* user, ithaca_audio_stream** out);
int  ithaca_audio_start(ithaca_audio_stream* s);
int  ithaca_audio_stop (ithaca_audio_stream* s);              /* vraci az po dobehu posledniho callbacku */
void ithaca_audio_close(ithaca_audio_stream* s);
int  ithaca_audio_info (const ithaca_audio_stream* s, ithaca_audio_device_info* out);
const char* ithaca_audio_error_text(int code);                /* staticky anglicky text */
```

```c
/* ithaca/midi/hw_midi.h */
typedef struct ithaca_midi_in ithaca_midi_in;
/* vlakno adapteru, nesmi blokovat; delta_s = cas od predchozi zpravy */
typedef void (*ithaca_midi_in_fn)(void* user, const uint8_t* bytes, size_t count, double delta_s);

int  ithaca_midi_in_count(int* count);
int  ithaca_midi_in_name (int index, char* name, size_t capacity);      /* surove jmeno ovladace */
int  ithaca_midi_in_open (int index, ithaca_midi_in_fn fn, void* user, ithaca_midi_in** out);
int  ithaca_midi_in_open_virtual(const char* name, ithaca_midi_in_fn fn, void* user, ithaca_midi_in** out);  /* jen macOS */
void ithaca_midi_in_close(ithaca_midi_in* m);                           /* BLOKUJE, ovladac muze zdrzet o sekundy */
```

### 4.3 C++ porty a obal (nahoře)

```cpp
// ithaca/audio/audio_backend.h - port, beze zmeny smyslu proti legacy
namespace ithaca::audio {

struct AudioSpec { int device = -1; int sample_rate = 48000; int block_size = 256;
                   bool exclusive = false; bool variable_block = false; int periods = 0; };
struct DeviceInfo { int index = -1; bool is_default = false; std::string name, backend;
                    int sample_rate = 0, period_frames = 0, periods = 0; bool exclusive = false; float bufferMs() const; };

struct IAudioCallback {                  // RT-SAFE: zadne zamky, alokace ani I/O
    virtual ~IAudioCallback() = default;
    virtual void render(float* interleaved_stereo, uint32_t frames) noexcept = 0;
};

struct IAudioBackend {
    virtual ~IAudioBackend() = default;
    virtual bool listDevices(std::vector<DeviceInfo>& out, std::string* err) = 0;   // NOVE: vycet vystupu
    virtual bool start(const AudioSpec& spec, IAudioCallback& source) = 0;
    virtual void stop() = 0;             // vraci az po dobehu posledniho render()
    virtual bool running() const = 0;
    virtual DeviceInfo info() const = 0;
};

std::unique_ptr<IAudioBackend> makeOutput();     // ithaca/audio/audio_factory.h, cil ithaca::audio
std::unique_ptr<IAudioCapture> makeCapture();    // nahrada primeho vkladani adapteru ve vpiano-extractoru
}
```

```cpp
// ithaca/midi/* - port a obecne MIDI (hlavickove, bez RtMidi)
namespace ithaca::midi {
struct Event { uint8_t type, data1, data2, channel; uint32_t frame; uint64_t t_us; };
bool parse(const uint8_t* bytes, size_t n, Event& out) noexcept;        // RT-SAFE
class Queue { bool push(const Event&) noexcept; bool pop(Event&) noexcept; };   // MPSC, 1024, RT-SAFE

// Jmena portu: presunuto z adapteru, aby test nemusel linkovat RtMidi.
std::vector<std::string> uniqueNames(const std::vector<std::string>& raw);     // duplicity " #2"
int findPort(const std::vector<std::string>& ports, const std::string& name);  // PRESNA shoda

struct IMidiSink   { virtual void onMidi(const uint8_t* bytes, size_t n, double delta_s) = 0; };
struct IMidiBackend { ports(), open(name, sink), openVirtual(name, sink), close(), isOpen(), portName() };
std::unique_ptr<IMidiBackend> makeInput();       // cil ithaca::midi
}
```

### 4.4 Životní cyklus a záruky

`Closed → open → Stopped → start → Running → stop → Stopped → close → Closed`. Záruky, na kterých
stojí `player::Player` a které musí adaptér i jeho test držet:

1. `stop()` vrací **až po doběhu** posledního `render` (`setAudioBlockSize`, `shutdown`, `waitBlocks`).
2. `variable_block` a `periods` zůstávají (měření latence).
3. `IMidiBackend::close()` je blokující; knihovna neslibuje rychlost (přepnutí portu si aplikace dá na vlastní vlákno).
4. Shoda jména MIDI portu je přesná, žádný podřetězec.
5. Callbacky běží na vlákně adaptéru; knihovna v nich nealokuje a neloguje jinak než `LOG_RT_*`.

Testy bez zařízení: seznam zařízení nespadne, otevření neexistujícího portu vrátí chybu, `stop()` na
nespuštěném proudu je bezpečný, `Queue` a `parse` (přenesené `test_midi_queue`, `test_midi_channel`).
MIDI výstup dnes není a nenavrhuje se.

---

## 5. GUI

**Odkud:** `lib/ui/{window,theme,embedded_fonts,brush,motion,pace,frame_stats,canvas_imgui,widgets,layout,icons}.*`,
`lib/ui/grid/grid.h`, `lib/tooling/ui/{tool_app,tool_controls,tool_widgets}.*` (bez `midiBar`),
`sdk/view/*`; z avatara obecné kusy `gui_projekt.cpp` (`FolderBrowser`, `segRow`, `pagerRow`, `dim`, modální
dialogy) a `gui_image.*`. V legacy zůstává: tabulka textů, logo, `key_plot`, `keyStrip`, `dynamicsBar`,
`layerColor`, ikony Piano/Sample, úvodní obrazovka.

### 5.1 Model

- **Okamžitý režim** (immediate mode) jako dnes, ale za abstraktním rozhraním `view::Ui`. Stránka dostane
  `Ui&`, každý snímek popíše, co má být vidět, a z návratových hodnot pozná, co uživatel udělal.
- Tři implementace `Ui`: nad ImGui (`ithaca::gui`), zapisující (`testkit::RecordingUi`) a headless nad
  ImGui bez okna (kap. 5.9).
- **Kreslení vlastního obsahu jen přes `view::Canvas`.** Žádný `ImDrawList`.
- Identita widgetu je řetězec `id` (stabilní, anglicky); popisek je zvlášť a překládá se.
- Rozmístění: buď **explicitní obdélník** z mřížky (`ui.place(box)`), nebo **tok** uvnitř panelu
  (řádky shora dolů, `sameLine()`).

Aplikace vkládá: stránky `<ithaca/view/ui.h>`, `main.cpp` navíc `<ithaca/gui/app.h>`.

### 5.2 Aplikace, okno, smyčka

```cpp
// ithaca/gui/app.h
namespace ithaca::gui {

struct AppSpec {
    std::string program;                 // "vpiano-studio" (log, zprava o padu, slozka konfigurace)
    std::string title;
    int  width = 1680, height = 980, min_width = 1024, min_height = 640;
    bool resizable = true, fullscreen = false;
    int  swap_interval = 1;
    bool headless = false;               // bez okna (testy)
};

class IApp {                             // hooky aplikace: jedine misto, kde knihovna vola aplikaci
public:
    virtual ~IApp() = default;
    virtual Status onStart(AppServices& services) { return {}; }
    virtual void   onFrameBegin(FrameInfo& frame) {}       // "jednou za snimek": jobs.pump(), nove verze stavu sluzeb, odlozene upravy
    virtual void   draw(view::Ui& ui) = 0;                  // cely snimek
    virtual void   onDrop(const std::vector<std::string>& paths) {}   // soubory pretazene na okno (UTF-8)
    virtual bool   allowClose() { return true; }           // "smim zavrit okno?" (neulozena prace, bezici uloha)
    virtual bool   quitRequested() const { return false; }
    virtual void   onShutdown() {}
};

// Udela: log do souboru, zprava o padu, okno, tema a pisma, flush RT logu, smycka snimku, cisty konec.
int runApp(const AppSpec& spec, const std::function<std::unique_ptr<IApp>()>& make, int argc, char** argv);

class AppServices {                      // co aplikace smi chtit po okne (misto SDL_* volani)
public:
    virtual void setTitle(const std::string& title) = 0;
    virtual void requestQuit() = 0;
    virtual Status openUrl(const std::string& url) = 0;
    virtual Status revealInFileManager(const std::string& path) = 0;     // Finder / Explorer, bez shellu
    virtual void setClipboardText(const std::string& text) = 0;
    virtual Dialogs& dialogs() = 0;                                       // kap. 5.6
    virtual Images&  images() = 0;                                        // kap. 5.5
    virtual void defer(std::function<void()> fn) = 0;                    // provede se na zacatku dalsiho snimku
    virtual void setFramePacing(const FramePacing& pacing) = 0;          // tempo snimku (drive PaceControl)
    virtual FrameStats frameStats() const = 0;
    virtual Status saveScreenshot(const std::string& path) = 0;          // PNG
};

} // namespace ithaca::gui
```

- Vstupní bod: `ITHACA_APP_MAIN(spec, MyApp)` schová `SDL_main` / `SDL_SetMainReady` (dnes v každém `main.cpp`).
- Zachovává se snímek okna z prostředí (`ITHACA_SCREENSHOT`, `ITHACA_SCREENSHOT_FRAME`) – editor i legacy
  na něm staví ověřování; výstup nově PNG. Přibývá `ITHACA_QUIT_FRAME` (náhrada roztroušených `FITLAB_QUIT_FRAME`).
- Umístění okna včetně ořezu mimo odpojené monitory se přebírá z `window.cpp`.
- Jedno okno na proces. Více oken nenavrhuji (nikdo je nepotřebuje).

### 5.3 Témata, písma, texty

```cpp
// ithaca/view/style.h - ROLE, ne hodnoty (stranka se sama prizpusobi motivu)
namespace ithaca::view {
enum class Ink  : uint8_t { Text, TextDim, Label, Hint, Line, LineSoft, Trough, Fill, Panel, Empty, Selected,
                            Aqua, Cerulean, Apricot, Lavender, Sage, Butter, Rose, Sunset, Warn, Error };
enum class Font : uint8_t { Label, Small, Body, Number, Mono, Title };
struct Paint { Ink ink = Ink::Text; float alpha = 1.f; };
struct Rgba  { float r, g, b, a; };      // jen pro data (barva vrstvy, heatmapa), ne pro vzhled ovladacu
}

// ithaca/gui/theme.h
namespace ithaca::gui {
enum class ThemeId : uint8_t { N1, M1, S1, M2, M3, M4 };
void        setTheme(ThemeId id);
ThemeId     currentTheme();
bool        isDarkTheme();
const char* themeKey(ThemeId id);  ThemeId themeFromKey(const std::string& key);
void        setUiScale(float scale);     // meritko rozhrani (drive S(px)); vychozi podle DPI
}
```

- Písma (Inter, Barlow Condensed, JetBrains Mono) se zabudují do binárky funkcí CMake `ithaca_embed_fonts`
  (nástroj `binary_to_compressed_c` z ImGui). Aplikace volí jen roli `Font`.
- Texty: `util/i18n.h` (`Lang { En, Cz }`, `setLang`, `tr(en)`, `addTable(rows, count)`, `addScoped(scope, en, cz)`).
  Klíč je anglický text. Tabulky dodává aplikace; knihovna nese jen texty vlastních widgetů (dialogy, předvolby).
- Štětec (`brush.h`: měkké plochy, svit, zrno) zůstává vnitřní součástí implementace témat a efektů plátna (kap. 5.5).

### 5.4 Sada widgetů (`view::Ui`)

Seznam vychází z inventury dnešních volání (legacy + editor: 136 různých funkcí `ImGui::` a asi 15 druhů
kreslení přes `ImDrawList`, nejčastěji `SameLine`, `Text*`, `Button`, tabulky, `InvisibleButton` + vlastní kreslení) a
z vlastních widgetů v `widgets.h`, `tool_controls.h`, `tool_widgets.h`. **Celkem asi 80 funkcí v 9 skupinách.**

| Skupina | Funkce `Ui` | Náhrada za |
|---|---|---|
| **Rozvržení** | `area()`, `place(box)`, `sameLine(gap)`, `spacing(h)`, `indent()/unindent()`, `setNextWidth(w)`, `available()`, `beginGroup()/endGroup()`, `pushId()/popId()`, `beginDisabled()/endDisabled()`, `beginLocked(lock, kind)/endLocked()` (zámek skupiny ovladačů s důvodem v tooltipu, kap. 7.2) | `SameLine`, `Dummy`, `SetCursor*`, `GetContentRegionAvail`, `BeginGroup`, `PushID`, `BeginDisabled` |
| **Kontejnery** | `beginPanel(id, box, PanelStyle)`/`endPanel()`, `beginCard(id, box, title)`/`endCard()`, `beginScroll(id, box)`/`endScroll()`, `scrollY()/setScrollY()`, `beginPopup(id)`/`endPopup()`, `openPopup(id)`, `closePopup()`, `beginModal(id, title, ModalOptions)`/`endModal()` (Esc/Enter, ztmavení pozadí), `menuItem()` | `Begin/BeginChild`, `panelBegin`, `card`, `BeginPopup*`, `dim()` |
| **Text** | `text()`, `textInk(ink, …)`, `textFont(font, …)`, `textWrapped()`, `textFit(text, max_w)` (tři tečky + tooltip), `eyebrow()` (nadpis skupiny), `hint()`, `bullet()`, `separator()`, `separatorText()`, `hairline()`, `tooltip()`, `brand()` | `Text*`, `TextColored`, `Eyebrow`, `fittedText`, `HairlineH`, `SetTooltip` |
| **Tlačítka a volby** | `button()`, `smallButton()`, `arrowButton(dir)`, `iconButton(icon)`, `toggle()` (`TextToggle`), `checkbox()`, `radio()`, `chipRow()` (jedna z N), `chipRowMask()` (více z N), `tabBar()`, `segmented()` (`segRow`), `stepTabs()` (kroky workflow), `pager()` | `Button`, `SmallButton`, `ArrowButton`, `toggle`, `Checkbox`, `RadioButton`, `chipRow*`, `tabBar`, `BeginTabBar` |
| **Hodnoty** | `sliderFloat()`, `sliderInt()`, `paramSlider(spec, value)` (jemný krok se Shift, dvojklik = výchozí; `ToneSlider`), `inputText(…, hint)`, `inputTextMultiline()`, `inputInt()`, `inputFloat()`, `combo()`, `progressBar()`, `lamp()`, `meter()` (`softBar`), `valueField()` (`invField`, `cell`) | `Slider*`, `Input*`, `Combo`, `ProgressBar`, `lamp`, `softBar`, `invField` |
| **Seznamy a tabulky** | `beginTable(id, columns, TableOptions)`, `tableColumn(label, width)`, `tableHeader()`, `tableNextRow()`, `tableNextColumn()`, `endTable()` (zamrzlá hlavička, rolování), `selectable()`, `itemRow()`, `listClip(count, row_h)` (kreslí jen viditelné řádky), `logView(ring)` | `BeginTable…`, `Selectable`, `itemRow`, `Columns` |
| **Plátno a grafy** | `canvas(id, box) → Canvas&`, `sparkline()`, grafy přes `Canvas::plotFrame/plotCurve/plotLabel` | `wdg::canvas`, `ImDrawList`, `sparkline`, `plot*` |
| **Obrázky** | `image(handle, box, ImageFit)`, `imageButton()` | `ImGui::Image`, `AddImage` |
| **Hotové celky** | `prefsSwitch()` (jazyk, motiv), `folderBrowser(state, box)` (prohlížeč složek v okně), `statusBar(text, kind)`, `jobList(jobs, count, box)` (seznam běžících a čekajících úloh: průběh, Zrušit, log), `jobBadge()` (počet úloh do stavového řádku), `serviceControls(status)` (Start / Pauza / Pokračovat / Stop + stav a `stale`) | `prefsSwitch`, `FolderBrowser`, stavový řádek |

Stav widgetu vrací hodnota, ne dotazy na „poslední prvek“:

```cpp
// ithaca/view/ui.h
namespace ithaca::view {

struct Response {                        // co se s widgetem v tomto snimku stalo
    bool clicked = false, changed = false, hovered = false, active = false;
    bool activated = false, deactivated = false, double_clicked = false;
    explicit operator bool() const { return clicked || changed; }
};

struct SliderSpec { float min = 0, max = 1, def = 0; const char* format = "%.2f"; bool logarithmic = false; };

class Ui {
public:
    virtual ~Ui() = default;
    // -- prostredi --
    virtual Box    area() const = 0;                         // cela plocha okna v logickych bodech
    virtual float  scale() const = 0;
    virtual double time() const = 0;
    virtual const Input& input() const = 0;                  // kap. 5.8
    // -- rozvrzeni --
    virtual void place(Box box) = 0;                          // dalsi widget pujde presne sem
    virtual void sameLine(float gap = -1.f) = 0;
    // -- ukazka widgetu --
    virtual Response button(const char* id, const char* label, ButtonStyle style = {}) = 0;
    virtual Response toggle(const char* id, const char* label, bool& value) = 0;
    virtual Response sliderFloat(const char* id, const char* label, float& value, const SliderSpec& spec) = 0;
    virtual Response inputText(const char* id, std::string& value, const char* hint = nullptr) = 0;
    virtual Response combo(const char* id, int& index, const char* const* items, int count) = 0;
    virtual bool     beginPanel(const char* id, Box box, PanelStyle style = {}) = 0;
    virtual void     endPanel() = 0;
    virtual Canvas&  canvas(const char* id, Box box) = 0;     // plati do konce snimku
    virtual void     image(ImageId image, Box box, ImageFit fit = ImageFit::Contain) = 0;
    // ... dalsi podle tabulky vyse
};

} // namespace ithaca::view
```

Postup při chybějícím widgetu: aplikace **neobchází** knihovnu, ale zapíše požadavek do orchestrátoru
(`api-items`, úsek `lib`) a widget se doplní do `Ui`. Úniková cesta k ImGui záměrně není.

### 5.5 Mřížka, plátno, obrázky

**Geometrie** – dnes existují tři typy obdélníku (`view::Box` x/y/w/h, `ui::grid::Box` x0/y0/x1/y1,
`gui::Rect`). Návrh: **jeden** `view::Box { x, y, w, h }` a `view::Vec { x, y }` v `view/geometry.h`.

**Mřížka** (`view/grid.h`, převzato z `lib/ui/grid/grid.h` včetně testu `test_ui_grid`): čistá geometrie.

```cpp
using namespace ithaca::view::grid;
Layout page(ui.area(), Layout::equal(12), {px(40), fr(1), px(120), px(28)}, 12.f);   // 12 sloupcu, 4 radky
Box header   = page.cell(0, 0, 12);
Box left     = page.cell(0, 1, 3);
Box center   = page.cell(3, 1, 6);
Box right    = page.cell(9, 1, 3);
Box timeline = page.cell(3, 2, 6);
```

Pojmenované oblasti a úprava rozvržení uživatelem (požadavek editoru): `view::grid::NamedLayout` –
popis oblastí a stop jako data (`{"columns":[…],"rows":[…],"areas":{"left":[0,1,3,1],…}}`), načítaný
a ukládaný přes `io` do předvoleb; táhla mezi panely mění váhy stop. `Dims` dotykového panelu legacy
se nepřenáší (profil `compact` odpadl); hodnoty stop dodává aplikace.

**Plátno** – rozšíření `sdk/view/canvas.h`. Protože aplikace už nemají `ImDrawList`, musí plátno pokrýt
vše, co dnes kreslí přímo (`AddText` 96×, `AddRectFilled` 80×, `AddLine` 63×, `AddCircle*`, `AddPolyline`,
`AddImage`, `PushClipRect`, `AddTriangleFilled`, `AddBezierQuadratic`, `PathArcTo`, `AddRectFilledMultiColor`):

```cpp
// ithaca/view/canvas.h
namespace ithaca::view {

struct Pointer {                         // stav ukazatele vuci JEDNE oblasti platna
    bool hovered = false, pressed = false, released = false, clicked = false, double_clicked = false;
    bool dragging = false, drag_started = false, drag_ended = false;
    Vec  pos, drag_start, drag_delta;    // v pixelech platna
    float wheel = 0.f;
    int  button = 0;                     // 0 leve, 1 prave, 2 prostredni
};

class Canvas {
public:
    virtual ~Canvas() = default;
    // -- plocha a prostredi --
    virtual Box    area() const = 0;
    virtual double time() const = 0;
    virtual float  scale() const = 0;
    // -- tvary (beze zmeny): line, polyline, fill (konvexni), rect, frame, disc --
    virtual void line(Vec a, Vec b, Paint p, float width = 1.f) = 0;
    virtual void rect(Box b, Paint p, float radius = 0.f) = 0;
    // -- NOVE tvary --
    virtual void circle(Vec center, float radius, Paint p, float width = 1.f) = 0;
    virtual void triangle(Vec a, Vec b, Vec c, Paint p) = 0;
    virtual void bezier(Vec a, Vec control, Vec b, Paint p, float width = 1.f) = 0;
    virtual void arc(Vec center, float radius, float a0, float a1, Paint p, float width = 1.f) = 0;
    virtual void gradient(Box b, Paint top, Paint bottom) = 0;
    virtual void rectColor(Box b, Rgba color) = 0;            // barva z dat (heatmapa, vrstva), ne z motivu
    virtual void image(ImageId image, Box dst, Box src_uv = {0, 0, 1, 1}, float alpha = 1.f) = 0;
    virtual void pushClip(Box b) = 0;
    virtual void popClip() = 0;
    // -- efekty motivu (drive wdg::Brush) --
    virtual void glow(Box b, Paint p, float radius) = 0;
    virtual void shadow(Box b, float radius) = 0;
    // -- text (beze zmeny): text, textWidth, lineHeight, label, textFit --
    // -- hotove prvky: plotFrame, plotRadius, inner, panel --
    // -- vstup --
    virtual Pointer pointer(Box b, const char* id) = 0;       // NOVE: plny stav ukazatele v oblasti
    virtual bool tapped(Box b, const char* id) = 0;           // zachovano (moduly ho pouzivaji)
    virtual bool dragged(Box b, const char* id, Vec& pos) = 0;
};

} // namespace ithaca::view
```

`compact()` z kontraktu mizí. Moduly (`vpiano_views`, `vepiano_views`, `voiki_views`) dál vkládají jen
`<ithaca/view/canvas.h>` a přeloží se bez GUI.

**Obrázky a textury.** Aplikace nikdy nevidí id textury OpenGL:

```cpp
// ithaca/view/geometry.h
struct ImageId { uint32_t value = 0; bool valid() const { return value != 0; } };

// ithaca/gui/images.h
class Images {
public:
    virtual Result<ImageId> load(const std::string& path) = 0;            // png, jpg -> textura
    virtual Result<ImageId> create(const io::Image& image) = 0;
    virtual Status          update(ImageId id, const io::Image& image) = 0;   // snimek videa, zivy nahled
    virtual void            release(ImageId id) = 0;
    virtual Vec             size(ImageId id) const = 0;
};
```

Pro časovou osu editoru (1 372 náhledů) přibude `ImageCache` s omezením paměti a líným načítáním
(dekódování na pracovním vlákně, nahrání textury na vlákně GUI).

**Průběžná aktualizace z jiného vlákna** (požadavek č. 36: plátno UV i textura na modelu se obnovují
samy). Grafický kontext patří vláknu GUI, proto služba texturu nikdy nenahrává sama – jen **odevzdá data**:

```cpp
// ithaca/gui/images.h - pokracovani
struct PixelRect { int x = 0, y = 0, width = 0, height = 0; };

class Images {
public:
    // ... load, create, update, release, size (jen vlakno GUI)

    // LIBOVOLNE VLAKNO, neblokuje: zaradi aktualizaci; data se nekopiruji (sdileny ukazatel).
    virtual void postUpdate(ImageId id, std::shared_ptr<const io::Image> full_image) = 0;
    virtual void postRegion(ImageId id, PixelRect region, std::shared_ptr<const io::Image> part) = 0;
    virtual uint64_t version(ImageId id) const = 0;          // roste s kazdym provedenym nahranim

    virtual void setUploadBudget(int max_megabytes_per_frame, float max_ms_per_frame) = 0;   // vychozi 8 MB / 4 ms
};
```

Jak to pracuje (uvnitř `gui`, na začátku každého snímku):
1. vybere frontu čekajících aktualizací; pro jeden obrázek **novější celá aktualizace ruší starší čekající**
   (služba smí publikovat rychleji, než se kreslí), oblasti se řadí za sebou a překrývající se slučují;
2. nahraje, co se vejde do rozpočtu snímku (velikost a čas); zbytek počká na další snímek – kreslení se
   nezadrhne ani u plátna 4096×4096 (64 MB RGBA se rozloží do několika snímků po pruzích);
3. do nahrání se kreslí předchozí obsah (žádné bliknutí, žádný prázdný snímek); změna rozměru vytvoří
   novou texturu pod stejným `ImageId`.

Protože 2D plátno (`ui.image`, `Canvas::image`) i 3D viewport (`MeshStyle::texture`) drží **totéž
`ImageId`**, jedna aktualizace se projeví na obou místech bez dalšího kódu a bez tlačítka Obnovit.
Stejná cesta slouží snímkům videa a živým náhledům. Bez okna se logika fronty, slučování a rozpočtu
testuje proti `testkit::FakeRenderer`.

### 5.6 Dialogy

```cpp
// ithaca/gui/dialogs.h - asynchronni systemove dialogy; vysledek si stranka vyzvedne jednou
struct FileFilter { std::string name, pattern; };            // "WAV recordings", "wav;wave"
using DialogId = uint32_t;
class Dialogs {
public:
    virtual DialogId openFile(const std::vector<FileFilter>& filters, const std::string& start_dir, bool many) = 0;
    virtual DialogId openFolder(const std::string& start_dir) = 0;
    virtual DialogId saveFile(const std::vector<FileFilter>& filters, const std::string& start_path) = 0;
    // true prave jednou; prazdny seznam = uzivatel zrusil
    virtual bool take(DialogId id, std::vector<std::string>& paths) = 0;
};
```

Nahrazuje `FolderPicker`, `FilePicker` (dnes berou `SDL_Window*`). Dialogy uvnitř okna (potvrzení,
zpráva, prohlížeč složek) jsou widgety `beginModal` a `folderBrowser`.

### 5.7 Hook layer – jak se GUI potkává s enginem

Dnešní stav v legacy je dotazovací a funguje (GUI se ptá jednou za snímek, audio vlákno GUI nikdy
nevolá), ale GUI dostává **holé ukazatele dovnitř běžícího enginu** (`activeEngine()->paramPage(i)->set()`,
`master().chain()`, `extension("sampler.engine")`). V editoru je to horší: panel sám spouští podprocesy.

Návrh: knihovna dodá **obecný mechanismus** (žádné hudební ani avataří typy), konkrétní fasády
(`PlayerHooks`, `EditorHooks`) napíše každá aplikace ve své vrstvě „Hook layer API“. Sběrnici událostí
nenavrhuji – dotazování stačí a je čitelnější.

Šest stavebních kamenů (`ithaca/hooks/*.h`, čisté hlavičky; 1–4 níže, 5 úlohy a zámky `JobInfo`/`LockInfo`
v kap. 7.1–7.2, 6 služby pod úryvkem):

```cpp
namespace ithaca::hooks {

// 1) SNIMEK STAVU: GUI si jednou za snimek zkopiruje stav; engine plni z atomik. Zadne ukazatele ven.
template <class State>
class ISnapshotSource {
public:
    virtual ~ISnapshotSource() = default;
    virtual void snapshot(State& out) const = 0;             // kratke, bez cekani na jine vlakno
};

// 2) PARAMETRY PODLE STALEHO ID misto ukazatele na stranku parametru.
enum class ParamKind : uint8_t { Float, Int, Toggle, Choice };
struct ParamInfo {
    const char* id;                      // staly klic ("master.gain"): konfigurace, presety, automatizace
    const char* label;                   // anglicky, GUI prelozi
    ParamKind   kind;
    float       min, max, def;
    const char* format;
    uint32_t    flags;                   // readonly, log, hidden ...
    const char* group;
};
class IParamSet {
public:
    virtual ~IParamSet() = default;
    virtual int       count() const = 0;
    virtual ParamInfo info(int index) const = 0;
    virtual float     get(const char* id) const = 0;         // cteni atomiky
    virtual bool      set(const char* id, float value) = 0;  // false = nezname id nebo jen pro cteni
};

// 3) PRIKAZY: GUI nevola engine primo, posle prikaz; fasada ho vykona na spravnem vlakne.
struct Command {
    uint32_t type;                       // vycet si definuje aplikace (LoadInstrument, NoteOn, StartJob ...)
    uint32_t target;                     // id objektu (slot efektu, kotva), ne ukazatel
    double   value;
    std::string text;                    // cesta, jmeno
};
class ICommandSink {
public:
    virtual ~ICommandSink() = default;
    virtual Status post(const Command& command) = 0;         // vlakno GUI; nikdy neblokuje na audio
};

// 4) UDALOSTI ULOH a nacitani: prubeh a vysledek jako data, ktera si GUI vyzvedne.
struct Progress { int done = 0, total = 0; std::string phase, message; bool running = false; };
template <class Result>
class IResultSource {
public:
    virtual ~IResultSource() = default;
    virtual Progress progress() const = 0;
    virtual bool     take(Result& out) = 0;                  // true prave jednou po dokonceni
};

} // namespace ithaca::hooks
```

Služby (kap. 7.3) se GUI ukazují přes tři malá rozhraní – stránka nikdy nedrží třídu služby:

```cpp
namespace ithaca::hooks {

enum class ServicePhase : uint8_t { Stopped, Starting, Running, Idle, Paused, Stopping, Failed };
struct ServiceStatus {
    ServicePhase phase = ServicePhase::Stopped;
    uint64_t     iteration = 0;          // kolik kroku sluzba udelala
    uint64_t     version = 0;            // verze posledniho publikovaneho stavu
    bool         stale = false;          // nektery vstup ma novejsi verzi, nez z jake sluzba pocitala
    std::string  error;                  // vyplneno pri Failed
};

class IServiceControl {                  // zivotni cyklus; vsechna volani jsou zadosti a neblokuji
public:
    virtual ~IServiceControl() = default;
    virtual Status start() = 0;
    virtual void   pause() = 0;
    virtual void   resume() = 0;
    virtual void   stop() = 0;
    virtual ServiceStatus status() const = 0;
};

template <class State>
class IStateStream {                     // proud stavu VEN: posledni mezivysledek + jeho verze
public:
    virtual ~IStateStream() = default;
    virtual std::shared_ptr<const State> latest() const = 0;   // nemenny snimek; cteni z GUI vlakna je bezpecne
    virtual uint64_t version() const = 0;                       // "zmenilo se neco od minuleho snimku?"
};

template <class Command>
class ICommandQueue {                    // prikazy DOVNITR za behu (zmena parametru, posun kotvy)
public:
    virtual ~ICommandQueue() = default;
    virtual void post(Command command) = 0;
};

} // namespace ithaca::hooks
```

Dvě cesty pro příkazy, pravidlo výběru: **`ICommandQueue<Command>`** (typovaný příkaz jedné služby,
doporučená cesta pro nový kód) a **`ICommandSink`** s obecnou strukturou `Command` (jedna fasáda nad
existujícím objektem, který má mnoho různých příkazů a není službou – typicky `PlayerHooks`). Pokud se při
přepisu legacy ukáže, že stačí typovaná fronta, `ICommandSink` se z knihovny vypustí.

`ISnapshotSource<State>` (kopie stavu do připravené struktury, bez alokace) zůstává pro zdroje, které
plní stav z atomik na požádání – typicky real-time engine. `IStateStream<State>` (sdílený neměnný snímek
s verzí) je pro služby, které stav samy publikují po každé iteraci. Rozdíl a důvod je v kap. 7.4.

Jak to vypadá v aplikaci (ukázka; kód patří do legacy, ne do knihovny):

```cpp
// ithaca-legacy-wlib/hooks/player_hooks.h
struct PlayerState { float peak_l, peak_r, cpu_load; int voices; /* ... */ };
class PlayerHooks : public hooks::ISnapshotSource<PlayerState>, public hooks::ICommandSink {
public:
    hooks::IParamSet& params(const char* scope);     // "engine", "master.fx.2"
    // uvnitr drzi player::Player&; stranky GUI ho nevidi
};

// stranka GUI zna jen hooky a view::Ui
void drawMasterPage(view::Ui& ui, PlayerHooks& hooks, const PlayerState& state) {
    float gain = hooks.params("master").get("master.gain");
    if (ui.sliderFloat("gain", "GAIN", gain, {0.f, 2.f, 1.f}).changed) hooks.params("master").set("master.gain", gain);
}
```

Pravidla hook vrstvy:
- Stránky GUI vkládají jen `ithaca/view/*`, `ithaca/hooks/*` a hlavičky hook vrstvy své aplikace. Hlídá
  to pravidlo vrstev v cílovém repozitáři.
- Změny struktury (složení FX řetězu, přidání kotvy) jdou jako příkaz a provedou se na začátku dalšího
  snímku (`AppServices::defer`, dnešní `PanelState::fx_edit`) – nikdy uprostřed kreslení.
- Knihovna umí z `IParamSet` vykreslit obecný panel parametrů: `ui.paramPanel(params, box)`.
- GUI vlákno na engine, úlohu ani službu **nikdy nečeká**: čte poslední publikovaný stav a posílá příkazy.
- Zamyká se jen skupina ovladačů nad daty, která právě zapisuje cizí úloha (`ui.beginLocked`, kap. 7.2), nikdy celé okno.
- `extension()` (typovaná zadní vrátka do enginu) knihovna nenabízí.

### 5.8 Vstup myši a kláves

```cpp
// ithaca/view/input.h
namespace ithaca::view {
enum class Key : uint16_t { None, A, /* ... */ Z, Num0, /* ... */ F1, /* ... */ Space, Enter, Escape, Tab, Backspace, Delete,
                            Left, Right, Up, Down, Home, End, PageUp, PageDown };
enum Mod : uint8_t { ModNone = 0, ModShift = 1, ModCtrl = 2, ModAlt = 4, ModPrimary = 8 };   // Primary = Cmd (macOS) / Ctrl (Windows)
struct Shortcut { Key key; uint8_t mods; };

struct Input {
    Vec  mouse_pos, mouse_delta;  float wheel = 0.f;
    bool mouse_down[3]{}, mouse_clicked[3]{}, mouse_released[3]{}, mouse_double_clicked[3]{};
    uint8_t mods = ModNone;
    bool text_input_active = false;      // pise se do pole: zkratky nechat byt
    bool keyPressed(Key key, bool repeat = false) const;
    bool keyDown(Key key) const;
    bool shortcut(Shortcut s) const;     // respektuje text_input_active
};
}
```

Tah myší: na plátně `Canvas::pointer(box, id)` (časová osa, křivky, 2D kotvy přes fotku), ve 3D
`view3d::Viewport` (kap. 6.3). Kurzor myši: `ui.setCursor(CursorShape)`.

### 5.9 Headless režim a golden testy

Tři úrovně, od nejlevnější:

1. **Zapisující `Ui` a `Canvas`** (`testkit::RecordingUi`, `ProbeCanvas`) – bez ImGui, bez SDL.
   Test stránky: nakrm hooky pevným stavem, vykresli, porovnej **textový výpis volání** (widget, id,
   obdélník, text) s uloženým souborem `tests/golden/<page>.txt`; skriptovaný vstup ověří, že klik
   pošle správný příkaz. Výpis je čitelný v diffu a nezávisí na verzi ImGui ani na písmu.
2. **ImGui bez okna** (`AppSpec::headless`) – skutečná implementace widgetů kreslí do draw listu
   naprázdno; test hlídá, že nic nespadne a že rozvržení nepřeteče (obdoba dnešního
   `test_gui_render_golden`, jehož baseline dnes v repozitáři chybí).
3. **Snímek skutečného okna** (`ITHACA_SCREENSHOT`) – ruční a vizuální ověření, náhledy pro uživatele.

Golden soubory jsou v repozitáři (dnes nejsou – `risk-tests-banks`), aktualizace `ITHACA_GOLDEN_UPDATE=1`.

---

## 6. 3D

**Odkud:** `nastroje/fitlab/app/gui_viewport.{h,cpp}` (302 ř., jen macOS, `#error` jinde). Legacy 3D nemá
a `ithaca::view3d` nelinkuje.

### 6.1 Matematika bez grafiky (`ithaca::view3d_core`, hlavičkové, testovatelné bez okna)

```cpp
// ithaca/view3d/camera.h
namespace ithaca::view3d {
struct Vec3 { float x, y, z; };
struct Mat4 { float m[16]; };            // sloupcove
struct Ray  { Vec3 origin, direction; };

struct OrbitCamera {
    float yaw = 0.35f, pitch = 0.12f, distance = 3.f;   // rad; vzdalenost v nasobcich polomeru obalu
    Vec3  target{0, 0, 0};  float radius = 1.f;  float fov_y_deg = 35.f;
    void  fit(const Vec3* points, size_t count);
    void  orbit(float d_yaw, float d_pitch);  void pan(float dx, float dy);  void zoom(float factor);
};
struct CameraMatrices { Mat4 view, proj; Vec3 eye; };
CameraMatrices matrices(const OrbitCamera& camera, float aspect);
bool project(const CameraMatrices& m, Vec3 p, float& x01, float& y01, float& depth);   // [0,1]^2, y dolu
Ray  unproject(const CameraMatrices& m, float x01, float y01);
}
```

### 6.2 Stereo split-screen mockup

```cpp
// ithaca/view3d/stereo.h
namespace ithaca::view3d {
enum class StereoMode : uint8_t { Mono, SideBySide };

struct StereoParams {
    StereoMode mode = StereoMode::Mono;
    float eye_separation = 0.064f;       // ocni rozestup v jednotkach sceny (64 mm)
    float convergence    = 1.0f;         // vzdalenost roviny nulove paralaxy
    float fov_y_deg      = 35.f;
    bool  swap_eyes      = false;        // prohozeni leve/prave poloviny
    float near_plane = 0.01f, far_plane = 100.f;
};

struct EyeView { Mat4 view, proj; view::Box viewport01; };   // viewport v [0,1]^2 ciloveho obrazu

// Dva pohledy pro split-screen. Posun oci po ose X kamery, NESOUMERNY frustum (off-axis),
// ne natoceni oci (toe-in) - bez svisle paralaxy. Cista funkce: testuje se bez grafiky.
void stereoEyes(const CameraMatrices& center, float aspect, const StereoParams& params, EyeView out[2]);
}
```

Mockup = tatáž scéna vykreslená dvakrát do levé a pravé poloviny jedné textury. Parametry jdou
nastavit za běhu (hotový panel `view3d::stereoPanel(ui, params)`) a uložit do předvoleb. Ověření na
skutečném 3D hardwaru je mimo rozsah; rozhraní `EyeView` je připravené i na jiné uspořádání (nad sebou,
dva výstupy).

### 6.3 Viewport

```cpp
// ithaca/view3d/viewport.h
namespace ithaca::view3d {

struct MeshView {                        // knihovna nevlastni typ site aplikace: jen pohled na pole
    const float*    positions = nullptr;  size_t vertex_count = 0;      // xyz
    const uint32_t* triangles = nullptr;  size_t triangle_count = 0;
    const float*    uv = nullptr;                                         // volitelne, 2 na vrchol
};
struct MeshStyle { bool wireframe = false, transparent_background = false; float opacity = 1.f;
                   view::ImageId texture; view::Rgba accent{0.5f, 0.8f, 0.8f, 1.f}; };

struct PointMarker { uint32_t id; Vec3 position; view::Ink ink; float size_px; bool locked, selected; };
struct Polyline3   { const Vec3* points; size_t count; view::Ink ink; float width_px; bool closed; };

enum class DragMode : uint8_t { ScreenPlane, Axis, Surface };          // v rovine obrazovky / po ose / po povrchu site

struct ViewportEvents {
    bool     hovered = false;
    uint32_t hovered_point = 0, clicked_point = 0;                       // 0 = zadny
    bool     dragging = false, drag_started = false, drag_ended = false;
    uint32_t drag_point = 0;
    Vec3     drag_position;              // nova poloha bodu podle DragMode
    bool     surface_hit = false;        // klik na sit
    uint32_t hit_triangle = 0;  float hit_bary[3]{};  Vec3 hit_position;
};

class Viewport {
public:
    explicit Viewport(gui::AppServices& services);
    void setMesh(const MeshView& mesh);                      // topologie (pri zmene site)
    void updatePositions(const float* positions, size_t vertex_count);   // pri kazde deformaci
    void setVertexScalar(const float* values, size_t count); // zvyrazneni 0..1 (utlum, posun)
    void setStyle(const MeshStyle& style);
    void setPoints(const PointMarker* points, size_t count); // kotevni body
    void setPolylines(const Polyline3* lines, size_t count); // spliny vetknute do site
    void setBackground(view::ImageId image);                 // fotka nebo snimek videa pod modelem
    void setStereo(const StereoParams& params);
    void setDragMode(DragMode mode, Vec3 axis = {0, 0, 1});

    // Vykresli do textury a ukaze ji v boxu; vraci, co uzivatel udelal. Orbit/pan/zoom mysi resi sam.
    ViewportEvents show(view::Ui& ui, const char* id, view::Box box, OrbitCamera& camera);
    // Totez s maticemi zvenku (kamera z fotky / z OpenCV); orbit je vypnuty.
    ViewportEvents show(view::Ui& ui, const char* id, view::Box box, const CameraMatrices& matrices);
};

} // namespace ithaca::view3d
```

- **Picking bodů**: promítnutí značek do obrazovky a nejbližší v poloměru (CPU, `view3d_core`).
- **Picking povrchu a tah po povrchu**: paprsek × trojúhelníky na CPU s jednoduchým BVH (síť hlavy má
  28 068 trojúhelníků – bez potíží). Barevný ID buffer nenavrhuji (závislost na backendu).
- **Průběžná aktualizace**: polohy vrcholů (`updatePositions`) i texturu lze měnit každý snímek. Textura se
  aktualizuje sama přes sdílené `ImageId` (kap. 5.5); polohy si stránka převezme, když se změní verze stavu
  služby (kap. 7.3). Viewport se překresluje každý snímek, žádné „Obnovit“. Nahrání poloh 14 062 vrcholů
  je asi 170 kB – bez rozpočtu; normály se přepočítají při nahrání.
- Viewport **nemění data aplikace**: vrátí novou polohu a editor rozhodne (zámek kotvy, poloměr vlivu,
  kontrola převrácených trojúhelníků). Deformace, spliny a `AnchorPoint` patří do editoru, ne do knihovny.
- Ve stereo režimu se picking počítá v levém oku.

### 6.4 Rozhraní rendereru nezávislé na OpenGL

```cpp
// ithaca/render/renderer.h - aplikace ho bezne nepotrebuji; pouziva ho gui a view3d
namespace ithaca::render {

enum class Backend : uint8_t { OpenGL3, SdlGpu };
struct TextureId { uint32_t value = 0; };  struct MeshId { uint32_t value = 0; };  struct TargetId { uint32_t value = 0; };

enum class Material : uint8_t { LitHemisphere, Unlit, Textured, Wireframe, VertexScalar };   // PEVNA sada, zadny zdroj shaderu v API

struct DrawMesh { MeshId mesh; Material material; float view[16], proj[16], model[16];
                  float color[4]; float accent[4]; TextureId texture; float opacity; };

class IRenderer {
public:
    virtual ~IRenderer() = default;
    virtual Backend backend() const = 0;
    // textury
    virtual Result<TextureId> createTexture(const io::Image& image) = 0;
    virtual Status updateTexture(TextureId id, const io::Image& image) = 0;
    virtual Status updateTextureRegion(TextureId id, int x, int y, const io::Image& part) = 0;   // castecne nahrani (prubezna textura)
    virtual void   destroyTexture(TextureId id) = 0;
    // site
    virtual Result<MeshId> createMesh(const float* positions, size_t vertex_count, const uint32_t* indices, size_t index_count) = 0;
    virtual Status updateMeshPositions(MeshId id, const float* positions, size_t vertex_count) = 0;
    virtual Status updateMeshScalars(MeshId id, const float* values, size_t count) = 0;
    virtual void   destroyMesh(MeshId id) = 0;
    // cil kresleni (mimo obrazovku)
    virtual Result<TargetId> createTarget(int width, int height, bool depth) = 0;
    virtual Status    resizeTarget(TargetId id, int width, int height) = 0;
    virtual void      beginTarget(TargetId id, const float clear_rgba[4]) = 0;
    virtual void      setViewport(int x, int y, int width, int height) = 0;       // polovina cile = jedno oko
    virtual void      drawMesh(const DrawMesh& draw) = 0;
    virtual void      drawPoints(const float* xyz, const float* rgba, const float* size_px, size_t count, const float view[16], const float proj[16]) = 0;
    virtual void      drawLines(const float* xyz, size_t count, const float rgba[4], float width_px, const float view[16], const float proj[16]) = 0;
    virtual void      endTarget() = 0;
    virtual TextureId targetTexture(TargetId id) const = 0;
    virtual Result<io::Image> readTarget(TargetId id) = 0;                        // testy a nahledy bez okna
};

} // namespace ithaca::render
```

Co dělá rozhraní přenositelným: neprůhledná id místo `GLuint`; pevná sada materiálů (druhá implementace
si napíše vlastní shadery); explicitní `beginTarget/endTarget` (odpovídá render passu SDL3 GPU); žádný
globální stav. Na Windows potřebuje implementace OpenGL **loader funkcí** (glad) – v `3rd-party` dnes
není (viz O2). Uvnitř `gui` zůstává napojení ImGui na backend (`imgui_impl_opengl3`); pro SDL3 GPU by
se doplnil `imgui_impl_sdlgpu3` (v `3rd-party/imgui/backends` zatím není zkopírovaný).

---

## 7. Úlohy, služby a most do Pythonu

**Odkud:** `lib/tooling/job.{h,cpp}` (jedna úloha na pozadí), `gui_rysy.cpp:48–96` (`runProc`, jen POSIX),
`gui_rysy.cpp:434–464` (`runJob`, jedna úloha naráz) a vzor načítání v `player::Player` (pracovní vlákno,
„poslední vyhrává“, `pollLoad`). Knihovna neví nic o Pythonu, avataru ani hudbě.

Tři patra nad sebou, každé použitelné samo:

```
  hooks (rozhrani pro GUI):   JobInfo, LockInfo, IServiceControl, IStateStream<State>, ICommandSink
        ^                                   ^
  ithaca::tasks      JobManager (vice uloh, fronta, zamky dat)  <--  Service (smycka, prikazy dovnitr, stavy ven)
        ^
  ithaca::process    Process (podproces), JSON Lines, runProcessJob, WorkerProcess (trvaly podproces)
```

**Základní pravidlo: vlákno GUI nikdy nečeká na výpočet ani na podproces.** Vše, co GUI volá
(`submit`, `cancel`, `post`, `latest`, `list`, `pump`), drží nejvýš krátký zámek nad malou strukturou.
Blokující volání (`Process::wait`, `Job::wait`, `Service::join`) mají v hlavičce značku `NE Z GUI VLAKNA`;
v ladicím sestavení je hlídá `assert` (vlákno GUI se při startu aplikace zaregistruje).

### 7.1 Správce úloh (`ithaca/tasks/job_manager.h`)

```cpp
// ithaca/hooks/jobs.h - data, ktera vidi GUI (ciste hlavicky)
namespace ithaca::hooks {
using JobId = uint32_t;
enum class JobState : uint8_t { Queued, Running, Cancelling, Succeeded, Failed, Cancelled };
struct JobInfo {
    JobId       id = 0;
    std::string label;                   // "Fit head", GUI prelozi
    std::string kind;                    // "fit", "track", "export" - pro filtr a limity
    JobState    state = JobState::Queued;
    Progress    progress;                // done, total, phase, message
    std::string error;                   // vyplneno pri Failed
    std::string log_path;                // kde je uplny vystup
    std::vector<std::string> writes, reads;   // klice dat (kap. 7.2)
    std::string waiting_for;             // u Queued: proc ceka ("head.shape locked by job 7")
};
}

// ithaca/tasks/job_manager.h
namespace ithaca::tasks {

class JobContext {                       // dostane funkce ulohy; smi se volat z vlakna ulohy
public:
    void setTotal(int total);  void setDone(int done);  void step(int n = 1);
    void setPhase(const std::string& phase);  void setMessage(const std::string& message);
    bool cancelled() const;              // uloha se MUSI ptat pravidelne (kooperativni zruseni)
};

struct JobResult { Error error; std::string result_path; std::string data_json; };   // error.ok() = uspech

struct JobSpec {
    std::string label, kind;
    std::vector<std::string> writes;     // data, ktera uloha meni
    std::vector<std::string> reads;      // data, ktera jen cte
    bool reject_if_busy = false;         // false = pockej ve fronte; true = hned vrat chybu Busy
    bool dedicated_thread = false;       // dlouho zijici sluzba: nepocita se do max_parallel
};

using JobFn  = std::function<JobResult(JobContext&)>;
using DoneFn = std::function<void(const hooks::JobInfo&, const JobResult&)>;    // vola se na vlakne, ktere vola pump()

class JobManager {
public:
    explicit JobManager(int max_parallel = 3);
    ~JobManager();                                   // zrusi vse a pocka (ne z GUI vlakna uprostred prace - viz shutdown)

    void setKindLimit(const std::string& kind, int max_running);   // napr. "nn" = 1 (jeden model v pameti)

    // -- vlakno GUI; nic z toho neblokuje --
    Result<hooks::JobId> submit(const JobSpec& spec, JobFn fn, DoneFn on_done = {});
    void cancel(hooks::JobId id);
    void cancelAll();
    void list(std::vector<hooks::JobInfo>& out) const;             // snimek pro widget seznamu uloh
    hooks::LockInfo lockOf(const std::string& data_key) const;     // kap. 7.2
    int  pump();                                     // jednou za snimek: doruci hotove vysledky (zavola on_done), vraci pocet

    // -- konec aplikace --
    bool idle() const;
    void requestShutdown();                          // zrusi vse, neceka
    bool waitShutdown(int timeout_ms);               // NE Z GUI VLAKNA behem prace; jen pri ukoncovani
};

} // namespace ithaca::tasks
```

Chování:
- **Více úloh souběžně**: až `max_parallel` pracovních vláken (výchozí 3; výpočty v Pythonu si samy berou
  2 vlákna, proto nízké číslo), navíc limity podle druhu. Ostatní čekají ve frontě v pořadí podání.
- **Výsledek do vlákna GUI**: úloha skončí na pracovním vlákně, výsledek se uloží; `pump()` volaný aplikací
  v `IApp::onFrameBegin` zavolá `on_done` na vlákně GUI. Stránka tak mění svůj stav bez zámků.
- **Zrušení** je kooperativní (`cancelled()`); u podprocesu ho `runProcessJob` převede na ukončení stromu procesů.
- **Chyba**: `JobResult::error` (nebo zachycená výjimka → `Internal`) → stav `Failed`, text v `JobInfo::error`,
  úloha zůstane v seznamu, dokud ji uživatel neodklidí.
- **Řetěz kroků** („automaticky vše“: náhledy → sledování → fit) není zvláštní třída: `on_done` prvního kroku
  podá další. Jednoduchá pomůcka `submitChain(steps)` to udělá za aplikaci a při chybě řetěz zastaví.
- Zavírání okna: `IApp::allowClose()` se zeptá `jobs.idle()`; při potvrzení `requestShutdown()` a okno se
  zavře, až úlohy doběhnou (smyčka běží dál, nic nezamrzne).

### 7.2 Zamykání jen kolidujících ovladačů

Úloha deklaruje **klíče dat**, se kterými pracuje – řetězce s tečkovou hierarchií, které definuje aplikace
(`"head.shape"`, `"head.anchors"`, `"video.011.tracking"`, `"texture.canvas"`). Klíč koliduje se sebou, se
svým předkem i potomkem (`"head"` × `"head.shape"`).

| Běží | Chce se spustit | Výsledek |
|---|---|---|
| čte `K` | čte `K` | běží souběžně |
| čte `K` | píše `K` | čeká ve frontě (nebo `Busy`) |
| píše `K` | čte nebo píše `K` | čeká ve frontě (nebo `Busy`) |
| cokoli nad `K` | cokoli nad nesouvisejícím `L` | běží souběžně |

```cpp
// ithaca/hooks/jobs.h
enum class LockKind : uint8_t { Free, ReadLocked, WriteLocked };
struct LockInfo { LockKind kind = LockKind::Free; JobId job = 0; std::string job_label; };

// stranka GUI: zamkne se JEN skupina ovladacu nad stejnymi daty
hooks::LockInfo lock = jobs.lockOf("head.anchors");
ui.beginLocked(lock, LockKind::WriteLocked);     // sede ovladace + tooltip "Fit head is running"
ui.sliderFloat("chin_height", "CHIN HEIGHT", value, spec);
ui.endLocked();
// prepinani kroku, nahledy videa, 3D kamera a ostatni panely zustavaji zive
```

**Služby zámky dat nedrží.** Zámky jsou jen pro jednorázové úlohy. Služba (kap. 7.3) svůj výstup
nepřepisuje na místě: každá iterace publikuje **nový neměnný snímek s verzí**, takže čtenář (jiná služba,
export, GUI) si kdykoli vezme poslední hotovou verzi a nemusí čekat. Proto má úloha služby `writes` i
`reads` prázdné a vztahy mezi službami se popisují jen přes `produces()` / `dependsOn()` a tabuli verzí.
Běžící fit hlavy tak neblokuje službu plátna ani textury – ty průběžně navazují na jeho poslední verzi.
Jednorázová úloha, která potřebuje stabilní vstup (export), si na začátku vezme snímek `latest()` a jeho
verzi zapíše do výsledku. Jediný případ, kdy služba a úloha kolidují, je zápis téhož souboru na disk:
to řeší klíč dat nad souborem (`"file.head_torso_obj"`), který si bere úloha i ukládací krok služby
jako krátkou jednorázovou úlohu.

Pravidla: (1) knihovna **nikdy** nezamyká celé okno – `beginModal` se pro běžící úlohu nepoužívá;
(2) ovladač, který jen čte (náhled, kamera viewportu), se nezamyká ani při `WriteLocked` – kreslí
poslední publikovaný stav; (3) ovladač, který mění data, se zamyká, jen když jeho klíč drží cizí úloha
pro zápis. Výjimka je služba (kap. 7.3): ta změny za běhu přijímá, takže její ovladače se nezamykají vůbec.

Widget seznamu úloh: `ui.jobList(jobs_snapshot, count, box) → JobListAction { cancel_id, dismiss_id, open_log_id }`
(řádek = popisek, fáze, průběh, stav, tlačítko Zrušit; čekající úloha ukazuje `waiting_for`) a kompaktní
`ui.jobBadge(…)` do stavového řádku („3 úlohy běží“). Widget bere jen data z `hooks`, správce nezná.

### 7.3 Služby (`ithaca/tasks/service.h`)

Služba = dlouho žijící objekt s **vlastním stavem a vlastní smyčkou**, který průběžně publikuje
mezivýsledky a za běhu přijímá příkazy. Příklad: fit hlavy, který po každé iteraci vydá aktuální tvar
a na posun kotvy naváže bez restartu. Služba je postavená nad správcem úloh: její smyčka běží jako
úloha s `dedicated_thread = true` a bez zámků dat (kap. 7.2), takže je vidět v seznamu úloh, má průběh
a jde zastavit stejně, ale nikoho neblokuje.

Čtyři stavební kameny, každý malý a samostatně testovatelný:

```cpp
namespace ithaca::tasks {

// 1) Postovni schranka: prikazy DOVNITR. Kratky zamek, z GUI vlakna neblokuje.
template <class Command>
class Mailbox {
public:
    void post(Command command);                              // libovolne vlakno
    bool take(std::vector<Command>& out);                    // vlakno sluzby: vybere vse, co prislo
    bool waitFor(int timeout_ms);                            // vlakno sluzby: spi, dokud neco neprijde
};

// 2) Publikovany stav: stavy VEN. Sluzba vymeni ukazatel, ctenar si ho jen zkopiruje (zadne kopirovani dat pod zamkem).
template <class State>
class Published {
public:
    void publish(std::shared_ptr<const State> state);        // vlakno sluzby; zvysi verzi
    std::shared_ptr<const State> latest() const;             // libovolne vlakno; nikdy neceka na vypocet
    uint64_t version() const;                                // atomicke cteni: "zmenilo se neco od minuleho snimku?"
};

// 3) Tabule verzi dat: kdo co vyrobil. Navazujici sluzby podle ni poznaji, ze jsou zastarale.
class VersionBoard {
public:
    uint64_t bump(const std::string& data_key);              // "head.shape" ma novou verzi
    uint64_t version(const std::string& data_key) const;
};

// 4) Zakladni trida sluzby: zivotni cyklus + smycka.
enum class StepResult : uint8_t { Continue, Idle, Finished, Failed };

template <class State, class Command>
class Service : public hooks::IServiceControl, public hooks::IStateStream<State>, public hooks::ICommandQueue<Command> {
public:
    Service(JobManager& jobs, VersionBoard& board, JobSpec spec);

    // -- hooks::IServiceControl: zadosti, zadna neblokuje --
    Status start() override;    void pause() override;    void resume() override;    void stop() override;
    hooks::ServiceStatus status() const override;            // faze, iterace, verze, zastaralost, chyba
    // -- hooks::ICommandQueue<Command> --
    void post(Command command) override;                     // zmena parametru nebo kotvy ZA BEHU
    // -- hooks::IStateStream<State> --
    std::shared_ptr<const State> latest() const override;
    uint64_t version() const override;

protected:                                                   // pise autor sluzby; vse bezi na vlakne sluzby
    virtual Status     onStart(JobContext& context) = 0;     // nacti vstupy, zapamatuj si jejich verze
    virtual void       onCommand(const Command& command) = 0;// uprav vnitrni stav (napr. cil kotvy)
    virtual StepResult step(JobContext& context) = 0;        // JEDNA iterace; na konci publish(...)
    virtual void       onInputsChanged() {}                  // vstup ma novou verzi: navaz nebo zacni znovu
    virtual void       onStop() {}

    void publish(std::shared_ptr<const State> state);        // + board.bump(output_key)
    void dependsOn(const std::string& data_key);             // vstup, jehoz verzi sluzba sleduje (NENI to zamek)
    void produces(const std::string& data_key);              // vystup, jehoz verzi sluzba zvysuje (NENI to zamek)
};

} // namespace ithaca::tasks
```

Smyčka služby (celá, aby bylo vidět, že v ní nic skrytého není):

```
onStart()
opakuj, dokud neprisel stop():
    prikazy = mailbox.take()            -> pro kazdy onCommand(prikaz)      (vice zmen teze veci se smi sloucit)
    kdyz je pauza a nic neprislo        -> spi (waitFor), pokracuj
    kdyz se zmenila verze nektereho vstupu -> onInputsChanged()
    vysledek = step()
        Continue -> dal
        Idle     -> hotovo pro ted; spi, dokud neprijde prikaz nebo nova verze vstupu
        Finished / Failed -> konec smycky
onStop()
```

Životní cyklus: `Stopped → Starting → Running ⇄ Paused → Stopping → Stopped`, vedle toho `Idle`
(běží, ale nemá co počítat) a `Failed` (s textem chyby). `hooks::ServiceStatus` nese stav, číslo iterace,
verzi posledního publikovaného stavu, příznak `stale` a chybu.

**Verze dat a zastaralost.** Každý publikovaný stav si nese verze vstupů, ze kterých vznikl. Služba je
`stale`, když má některý její vstup na tabuli vyšší verzi, než z jaké počítala. Služby se navzájem
**nevolají**: služba hlavy jen zvýší `"head.shape"`; služba plátna a textury to pozná ve své smyčce
(`onInputsChanged`) a sama naváže – tak vzniká průběžná aktualizace UV plátna a textury bez tlačítka
Obnovit. Aby se navazující služby nezahltily, mají nastavitelný nejkratší odstup reakcí
(`setMinReactionInterval(ms)`); mezi tím se verze jen sčítají a zpracuje se vždy ta poslední.

**Hooky = rozhraní služba ↔ GUI.** Stránka zná jen `hooks::IServiceControl`, `hooks::IStateStream<State>`
a `hooks::ICommandQueue<Command>` (kap. 5.7), ne třídu služby:

```cpp
// editor, hook vrstva: typy stavu a prikazu jedne sluzby (ukazka, kod patri do editoru)
struct HeadFitState   { std::vector<float> positions; std::vector<float> amplitudes; float error_pct; int iteration; };
struct HeadFitCommand { enum Type { SetAnchorTarget, LockAnchor, SetParam } type; uint32_t anchor; float x, y, z, value; };

// editor, stranka GUI: jednou za snimek, zadne cekani
void HeadFitPage::onFrameBegin() {
    if (fit_.version() != seen_version_) {                   // sluzba vydala novy mezivysledek
        auto state = fit_.latest();
        viewport_.updatePositions(state->positions.data(), state->positions.size() / 3);
        seen_version_ = fit_.version();
    }
}
void HeadFitPage::draw(view::Ui& ui) {
    view3d::ViewportEvents ev = viewport_.show(ui, "head", box_, camera_);
    if (ev.dragging) fit_commands_.post({HeadFitCommand::SetAnchorTarget, ev.drag_point,
                                         ev.drag_position.x, ev.drag_position.y, ev.drag_position.z, 0.f});
}
```

Tah kotvy tedy neblokuje: příkaz jde do schránky, služba ho zapracuje v další iteraci a nový tvar přijde
jako další verze stavu. Pro okamžitou odezvu pod myší smí stránka kreslit vlastní rychlý náhled (lokální
deformace) a po příchodu stavu ze služby ho nahradit.

### 7.4 Sedí stejný vzor na legacy? `Player` jako služba

**Navenek ano, uvnitř ne – a je to tak správně.**

- *Navenek* `Player` už služba je: příkazy dovnitř (`noteOn`, `requestInstrument`, `set` parametru), stav ven
  jako snímek (`snapshot()`), životní cyklus (`startAudio`/`stop`), načítání na pracovním vlákně s výsledkem
  vyzvednutým z GUI (`pollLoad`). Fasáda `PlayerHooks` proto má nabídnout **stejná rozhraní z `hooks`**
  (`IStateStream<PlayerState>`, `ICommandSink`, `IParamSet`), takže stránky obou aplikací vypadají stejně.
- *Uvnitř* se `tasks::Service` na audio cestu použít **nesmí**: `Mailbox` zamyká a alokuje, `Published`
  mění `shared_ptr` (zámek a možné uvolnění paměti na audio vlákně), pauza spí na podmínkové proměnné a
  smyčku audio vlákna neřídí služba, ale zvuková karta. Audio cesta si ponechá, co má: bezzámkovou frontu
  `midi::Queue`, parametry v atomikách, snímek kopií atomik, čítač bloků. Je to stejný vzor s jinou,
  real-time bezpečnou implementací.
- Co z legacy naopak na `tasks` sedí dobře (ne-RT): načítání nástroje (úloha s „poslední vyhrává“),
  přepnutí MIDI portu (úloha, zavření portu může trvat sekundy), analýzy a exporty extraktorů (dnes
  `tooling::Job`, jedna naráz), a průběžný přepočet banky ve studiích při změně parametru (služba:
  příkaz dovnitř, nová banka ven, poslech ji odebírá).

Pravidlo do hlaviček: `ithaca/tasks/*` nese značku `NENI RT-SAFE`; test vrstev v legacy má zakázat
vkládání `ithaca/tasks/` z adresářů `engine/` a z kódu volaného z `render()`.

### 7.5 Podproces (`ithaca/process/process.h`)

```cpp
namespace ithaca::process {

struct ProcessSpec {
    std::vector<std::string> args;       // args[0] = program; BEZ shellu
    std::string working_dir;
    std::vector<std::pair<std::string, std::string>> env;   // prida/prepise promenne
    bool merge_stderr = false;           // false: stdout = protokol, stderr = volny text do logu
    bool open_stdin = false;             // true: lze posilat radky dovnitr (trvaly pracovni proces)
    int  timeout_s = 0;                  // 0 = bez limitu
    std::string log_file;                // kam zapsat cely vystup (prazdne = nikam)
};

struct ProcessExit { int code = 0; bool signaled = false, timed_out = false, cancelled = false; };

class ILineSink {                        // vola se na vlakne, ktere proces obsluhuje
public:
    virtual ~ILineSink() = default;
    virtual void onStdoutLine(std::string_view line) = 0;
    virtual void onStderrLine(std::string_view line) = 0;
};

class Process {
public:
    Status start(const ProcessSpec& spec);
    // NE Z GUI VLAKNA: cte po radcich do konce procesu; cancel se kontroluje nejpozdeji po 200 ms.
    Result<ProcessExit> wait(ILineSink& sink, const std::atomic<bool>* cancel = nullptr);
    Status writeLine(std::string_view line);     // jen s open_stdin
    void   terminate();                          // ukonci CELY strom procesu (Python si pousti Blender)
    bool   running() const;
};

Result<std::string> venvPython(const std::string& venv_dir);       // .venv/bin/python | .venv\Scripts\python.exe
std::string joinPathList(const std::vector<std::string>& paths);   // ':' na POSIX, ';' na Windows (PYTHONPATH)

} // namespace ithaca::process
```

Implementace: POSIX `posix_spawn` s vlastní skupinou procesů, roury, `poll`, zrušení `kill(-pgid, SIGTERM)`
a po 3 s `SIGKILL`; Windows `CreateProcessW` (UTF-16 příkazová řádka se správným uvozováním), anonymní
roury, **Job Object** s `KILL_ON_JOB_CLOSE` pro celý strom. Dva soubory `process_posix.cpp`,
`process_win.cpp` za jednou hlavičkou.

### 7.6 Protokol: JSON Lines místo českých řetězců

Dnes C++ pozná průběh podle textu `"průběh:"` a `"snímek "` a výsledek podle nejnovějšího souboru ve
složce. Návrh protokolu `ithaca-job-events/1` – **jeden JSON objekt na řádek**.

Podproces → aplikace (stdout):

```
{"event":"hello","protocol":"ithaca-job-events/1","job":"fit_head","pid":4711}
{"event":"progress","phase":"tracking","done":120,"total":1370,"message":"frame 120"}
{"event":"log","level":"info","message":"model loaded"}
{"event":"state","iteration":12,"version":12,"path":"/abs/out/state_000012.npz","data":{"error_pct_iod":2.4}}
{"event":"result","path":"/abs/out/result.json","data":{"error_pct_iod":2.1}}
{"event":"error","code":"input_missing","message":"video not found","detail":"..."}
```

Aplikace → trvalý pracovní proces (stdin, jen služby):

```
{"cmd":"set","id":41,"key":"anchor.chin_height.target","value":[0.0,-1.2,0.4]}
{"cmd":"pause"}   {"cmd":"resume"}   {"cmd":"stop"}
```

Pravidla: `stdout` nese **jen** události; `stderr` je volný text do logu (kanál `proc.<job>`). Řádek,
který není platný JSON, není chyba – zapíše se do logu jako text (cizí knihovny občas tisknou na stdout).
Návratové kódy: `0` úspěch, `1` chyba vstupu, `2` chyba výpočtu, `130` zrušeno. Jednorázová úloha je
úspěšná jen když přišla událost `result` **a** kód je `0`. Vstup jednorázové úlohy je soubor `job.json`
(ne JSON v argumentu), výstup pevně `result.json` – schémata definuje editor. Událost `state` je
mezivýsledek: malá data přímo v `data`, pole (síť, plátno) jako cesta k souboru; služba v C++ ji převede
na `publish()`.

```cpp
// ithaca/process/json_lines.h
namespace ithaca::process {
enum class JobEventType : uint8_t { Hello, Progress, Log, State, Result, Error, Text };   // Text = radek mimo protokol
struct JobEvent { JobEventType type; std::string phase, message, path, code; int done = 0, total = 0;
                  uint64_t version = 0; nlohmann::json data; };
JobEvent parseEventLine(std::string_view line);            // nikdy nevyhodi vyjimku

// JEDNORAZOVA uloha: spust proces, prekladej radky na udalosti, plni JobContext, vrat JobResult.
// Pouziti: jobs.submit(spec, [=](tasks::JobContext& c) { return process::runProcessJob(process_spec, c); });
tasks::JobResult runProcessJob(const ProcessSpec& spec, tasks::JobContext& context,
                               const std::function<void(const JobEvent&)>& on_event = {});

// TRVALY pracovni proces pro sluzbu: drzi nahrane modely, prijima prikazy, vydava stavy.
class WorkerProcess {
public:
    Status start(const ProcessSpec& spec);                  // nastavi open_stdin
    Status send(const nlohmann::json& command);             // vlakno sluzby
    bool   poll(JobEvent& out, int timeout_ms);             // vlakno sluzby: dalsi udalost, nebo false
    void   stop();                                          // posle {"cmd":"stop"}, po limitu ukonci strom
    bool   alive() const;
};
}
```

**Jak se most pojí se správcem a službami:**

| Potřeba | Stavebnice |
|---|---|
| jednorázový výpočet v Pythonu (náhledy, sledování, export) | `JobManager::submit` + `runProcessJob` – úloha v seznamu, průběh z událostí `progress`, zrušení ukončí strom procesů |
| průběžný výpočet (fit hlavy, trénink textury) | `Service`, jejíž `step()` čte `WorkerProcess::poll` a `onCommand()` volá `WorkerProcess::send` |
| výpočet v C++ (deformace, kontrola sítě) | `Service` nebo `JobManager::submit` s obyčejnou funkcí, bez podprocesu |

Trvalý pracovní proces tím přestává být „volitelný druhý krok“ z průzkumu: požadavek na průběžný fit ho
vyžaduje. Zůstává bez socketů a bez HTTP (jen stdin/stdout + soubory).

### 7.7 Jak se to testuje bez okna

`ithaca::tasks` a `ithaca::process` nezávisejí na GUI, testy běží v `ctest` bez displeje (a pod TSan):

1. **Správce úloh** – úlohy v testu jsou funkce řízené závorami (test rozhoduje, kdy která doběhne):
   dvě nezávislé úlohy běží současně; druhá zapisující stejný klíč čeká a po doběhu první se spustí;
   `reject_if_busy` vrátí `Busy`; zrušení čekající i běžící úlohy; výjimka v úloze → `Failed`;
   `on_done` se volá **na vlákně, které volá `pump()`**, a právě jednou; `pump()` s rozběhnutou
   „zaseknutou“ úlohou se vrátí do 1 ms (důkaz, že GUI nečeká).
2. **Služba** – falešná služba s počítadlem: start → N iterací → pauza (verze neroste) → příkaz během pauzy
   se uplatní po `resume` → stop; `latest()` z jiného vlákna za běhu (TSan); zvýšení verze vstupu na tabuli
   nastaví `stale` a zavolá `onInputsChanged`; odstup reakcí sloučí deset změn do jedné.
3. **Most** – malý testovací skript (Python ze standardní knihovny, nebo `sh`): řádky po částech, neplatný
   JSON, zrušení stromu procesů (potomek spustí vnuka), limit času, kód chyby, obousměrný rozhovor s
   `WorkerProcess`.
4. **Pravidlo zamykání v GUI** – přes `testkit::RecordingUi`: stránka s běžící úlohou nad `"head.anchors"` →
   výpis volání ukáže posuvníky kotev jako zamčené, kdežto záložky kroků, časová osa a viewport jsou
   aktivní a klik na ně projde; po `pump()` s dokončenou úlohou se zámek uvolní.
5. **Celá stránka bez okna** – `AppSpec::headless` + skutečný `JobManager`: test pustí 100 snímků smyčky
   s běžící úlohou a ověří, že žádný snímek netrval déle než limit (hlídač zamrznutí GUI).

## 8. Video port

```cpp
// ithaca/video/video_port.h - jen rozhrani; adapter (Python + cv2) zije v editoru
namespace ithaca::video {

struct VideoInfo { int width = 0, height = 0, frame_count = 0; double fps = 0.0; std::string sha1; };
struct FrameRange { int first = 0, last = 0, step = 1; };

class IVideoSource {
public:
    virtual ~IVideoSource() = default;
    virtual Result<VideoInfo> open(const std::string& path) = 0;
    // Jeden snimek synchronne ("skok"); max_height 0 = puvodni rozliseni.
    virtual Result<io::Image> frame(int index, int max_height) = 0;
    // Davka nahledu na pozadi; beh a prubeh ridi volajici (process::JobContext si adapter obali sam).
    virtual Status exportProxies(const FrameRange& range, int max_height, const std::string& out_dir,
                                 const std::function<bool(int done, int total)>& on_progress) = 0;   // false = zrusit
    virtual void close() = 0;
};

} // namespace ithaca::video
```

Kontrakt (bude v hlavičce a v kontraktním testu, který si adaptér spustí proti referenčnímu videu):
**index snímku = číslování cv2 `CAP_PROP_POS_FRAMES`**; každý adaptér musí dát stejné snímky pro stejné
indexy, jinak nesedí detekce a fit. Mezipaměť náhledů patří adaptéru. Port nezná `process` ani `gui`.

---

## 9. Moduly kroků workflow a normalizované soubory (rozhodnutí D4)

Zásada uživatele: každá část práce je **samostatný modul**, který se s ostatními potkává jen přes
normalizované soubory. Modul má vstupní kontrakt (soubory s formátem a verzí), vlastní vnitřní workflow,
služby a záložku, a výstupní kontrakt pro další část. Jde spustit a testovat sám nad uloženým vstupem.
Knihovna k tomu dává dvě malé obecné vrstvy; o avataru ani o hudbě nevědí nic.

```
  aplikace:  StepRegistry -> zalozky kroku, stav hotovo / zastarale
                 ^ install_<modul>(workflow::Registrar&)
  modul kroku (IWorkflowStep):   vstupy --> [vlastni sluzby, ulohy, stranka GUI] --> vystupy
                 ^                                                                   |
  ithaca::artifact:   hlavicka normalizovaneho souboru (format, verze, puvod, otisky vstupu)
```

### 9.1 Vrstva `artifact` – hlavička normalizovaného souboru

Artefakt = soubor JSON s pevnou obálkou; velká binární data (sítě, obrázky, pole) leží vedle něj a obálka
na ně odkazuje s otiskem. Obálka je stejná pro všechny formáty, obsah (`data`) patří modulu.

```json
{
  "format": "ithaca-eye-fit",
  "version": 2,
  "revision": 5,
  "created": "2026-12-06T10:21:44Z",
  "producer": { "module": "eye", "module_version": "0.3.0", "app": "ithaca-editor", "lib": "0.1" },
  "inputs": [
    { "role": "tracking", "format": "ithaca-head-tracking", "version": 1, "revision": 17,
      "path": "../tracking/tracking.json", "sha1": "9f2c..." }
  ],
  "files": [ { "name": "lid_curves", "path": "lid_curves.npz", "bytes": 48213, "sha1": "c01a..." } ],
  "data": { }
}
```

```cpp
// ithaca/artifact/artifact.h
namespace ithaca::artifact {

struct ArtifactType {                    // co modul umi cist nebo co vydava
    std::string format;                  // "ithaca-eye-fit"; dokumentovano v docs/protocols/<format>.md
    int version_min = 1, version_max = 1;
    bool accepts(const std::string& format, int version) const;
};

struct InputRef   { std::string role, format, path, sha1; int version = 0; uint64_t revision = 0; };
struct FileRef    { std::string name, path, sha1; uint64_t bytes = 0; };
struct Producer   { std::string module, module_version, app, lib; };

struct Header {
    std::string format;  int version = 0;
    uint64_t    revision = 0;            // roste s kazdym zapisem tehoz artefaktu
    std::string created;                 // ISO 8601 UTC
    Producer    producer;
    std::vector<InputRef> inputs;        // PUVOD: z ceho vznikl (otisky vstupu)
    std::vector<FileRef>  files;         // doprovodne binarni soubory
};

// Cteni: nejdriv jen hlavicka (levne, pro stav kroku), obsah az na zadost.
Result<Header>         readHeader(io::Vfs& vfs, const std::string& path);
Result<nlohmann::json> readData(io::Vfs& vfs, const std::string& path, const ArtifactType& expected);

// Zapis: atomicky (docasny soubor + zamena), doplni created, revision a otisky doprovodnych souboru.
Status write(io::Vfs& vfs, const std::string& path, Header header, const nlohmann::json& data);

// Validace: format a verze v rozsahu, povinna pole obalky, doprovodne soubory existuji a sedi otisk.
Status validate(io::Vfs& vfs, const std::string& path, const ArtifactType& expected, bool check_files = true);

// Otisk artefaktu (sha1 souboru JSON; doprovodne soubory jsou v nem zahrnute pres sve otisky).
Result<std::string> fingerprint(io::Vfs& vfs, const std::string& path);

enum class Freshness : uint8_t { Missing, Fresh, Stale, Invalid };
// Zastaraly = nektery vstup zapsany v hlavicce ma dnes jiny otisk (nebo chybi).
Freshness freshness(io::Vfs& vfs, const std::string& path, const ArtifactType& expected);

} // namespace ithaca::artifact
```

Pravidla formátů: jméno formátu anglicky, jedna stránka `docs/protocols/<format>.md` v repozitáři, který
formát vlastní; změna významu pole = nová verze; čtenář starší verzi buď převede, nebo odmítne s chybou
`Format` (nikdy „tiše nějak načte“). Otisk velkých vstupů (video) smí formát definovat jako částečný
(dnes sha1 prvních a posledních 64 MiB + velikost) – obálka nese jen výsledný řetězec.

Dvě cesty zjištění zastaralosti se doplňují: **na disku** otisky v hlavičce (přežije restart, funguje
i z příkazové řádky), **za běhu** tabule verzí `tasks::VersionBoard` (okamžitá reakce služeb, kap. 7.3).
Zápis artefaktu zvýší verzi klíče `"artifact.<format>"` na tabuli, takže navazující kroky se dozvědí
o změně bez čtení disku.

### 9.2 Vrstva `workflow` – modul kroku a registr

```cpp
// ithaca/workflow/step.h
namespace ithaca::workflow {

struct StepInfo {
    std::string id;                      // "eye" = adresar = jmenny prostor = jmeno v CLI
    std::string title;                   // anglicky, GUI prelozi
    std::string version;                 // verze modulu (jde do Producer)
};

struct Slot {                            // jeden vstup nebo vystup kroku
    std::string role;                    // "tracking", "head_model"
    artifact::ArtifactType type;
    bool optional = false;
};

enum class StepState : uint8_t { Blocked, Ready, Running, Done, Stale, Failed };
// Blocked = chybi povinny vstup; Ready = vstupy jsou, vystup jeste ne; Done = vystupy cerstve;
// Stale = vystupy existuji, ale vstupy se zmenily; Running = bezi uloha nebo sluzba kroku.

struct StepContext {                     // vse, co krok od okoli dostane - zadny jiny modul v tom neni
    io::Vfs&             vfs;
    std::string          work_dir;       // slozka kroku v projektu (jeho vnitrni soubory)
    std::map<std::string, std::string> inputs;    // role -> cesta k artefaktu
    std::map<std::string, std::string> outputs;   // role -> cesta, kam ma krok zapsat
    tasks::JobManager&   jobs;
    tasks::VersionBoard& versions;
};

class IWorkflowStep {
public:
    virtual ~IWorkflowStep() = default;
    // -- identita a kontrakty --
    virtual StepInfo          info() const = 0;
    virtual std::vector<Slot> inputs() const = 0;
    virtual std::vector<Slot> outputs() const = 0;
    // -- zivot kroku --
    virtual Status open(StepContext& context) = 0;          // nacti vstupy, pripadne rozpracovany stav z work_dir
    virtual void   close() = 0;                             // zastav vlastni sluzby
    virtual StepState state() const = 0;                    // vychozi vypocet: workflow::defaultState(...)
    // -- vystupni kontrakt: "zapec" vysledek do normalizovaneho souboru pro dalsi krok --
    virtual Status bake() = 0;                              // typicky poda ulohu; zapis pres artifact::write
    // -- vlastni stranka (zalozka); krok bez GUI vraci false --
    virtual bool hasPage() const { return false; }
    virtual void onFrameBegin() {}
    virtual void draw(view::Ui& ui, view::Box area) {}
    // -- vstupni bod bez okna: stejna prace z prikazove radky a v testech --
    virtual int runHeadless(const std::vector<std::string>& args) = 0;   // 0 = uspech
};

class Registrar {                        // modul se prihlasi JEDNOU funkci, zadna samoregistrace statickymi objekty
public:
    using Factory = std::function<std::unique_ptr<IWorkflowStep>()>;
    void addStep(std::string id, Factory factory);
    void addTexts(const std::string& step_id, std::initializer_list<util::i18n::Text> texts);
};
// void install_eye(ithaca::workflow::Registrar& r);      // pise modul

struct Link { std::string from_step, from_role, to_step, to_role; };   // vystup jednoho kroku = vstup druheho

class StepRegistry {                     // naplni se pri startu a pak se nemeni
public:
    void install(void (*install_fn)(Registrar&));
    std::vector<StepInfo> steps() const;                    // v poradi podle zavislosti artefaktu
    std::unique_ptr<IWorkflowStep> create(const std::string& id) const;
    // Propojeni: ktery vystup ktereho kroku plni ktery vstup (podle formatu a verze); chyby = nepropojene povinne vstupy.
    Result<std::vector<Link>> resolve() const;
};

// Jeden radek stavu pro zalozky: stav kroku + duvod ("input tracking changed").
struct StepStatus { std::string id; StepState state; std::string reason; };
StepState defaultState(const IWorkflowStep& step, const StepContext& context, bool running);

// Hotovy vstupni bod: "<program> step <id> --in role=path --out role=path [--work dir] [-- args kroku]".
int runStepCli(const StepRegistry& registry, int argc, char** argv);

} // namespace ithaca::workflow
```

Jak z toho aplikace skládá okno: `StepRegistry::steps()` → `ui.stepTabs(...)` se stavem každého kroku
(hotovo, zastaralé, běží, chybí vstup) → vybraný krok dostane plochu a kreslí si svou stránku. Aplikace
sama o krocích neví nic kromě registru; přidání kroku = nový adresář modulu + řádek v seznamu CMake.

Pravidla modulu (hlídá lint a test shody):
- modul vkládá jen knihovnu a sebe; **nikdy jiný modul** (v `layers.json` cílového repozitáře nemá žádný
  modul jiný modul mezi povolenými závislostmi);
- o sousedech ví jen přes formáty artefaktů z `docs/protocols/`;
- vnitřní soubory si drží ve svém `work_dir` a nikdo jiný je nečte;
- stránka modulu vkládá jen `view`, `hooks` a hook vrstvu svého modulu (služby a úlohy jsou za ní);
- všechno, co jde z okna, jde i přes `runHeadless` (stejný kód, ne druhá implementace).

**Test shody kroku** (`testkit/step_conformance.h`, obdoba `ITHACA_CONFORMANCE_MAIN` z legacy): nad uloženou
sadou vstupů (`tests/fixtures/<krok>/`) ověří, že krok ohlásí `Ready`, `runHeadless` skončí nulou, vzniknou
právě deklarované výstupy, každý projde `artifact::validate` a nese v `inputs` otisky skutečných vstupů;
po změně vstupu je stav `Stale`; bez povinného vstupu `Blocked`; stránka se vykreslí do `RecordingUi`
bez pádu. Linkuje jen modul, knihovnu a `testkit`.

### 9.3 Jeden vzor i pro legacy

Kontrakt modulů v legacy (`sdk/registrar.h`, `instrument::Registry`, `cmake/IthacaModule.cmake`) je tentýž
vzor, jen starší a hudební. Shody a rozdíly:

| Vlastnost | Legacy dnes | Workflow v knihovně |
|---|---|---|
| přihlášení modulu | `install_<m>(sdk::Registrar&)` | `install_<m>(workflow::Registrar&)` |
| kdo je v sestavení | seznam `ITHACA_PLUGINS` v CMake → generovaný `builtin_plugins.cpp` | stejný generátor, seznam kroků |
| registr | plní se při startu, pak neměnný | totéž |
| modul nezná jiné moduly | hlídá `check-layers` | hlídá `layers.json` |
| normalizovaný soubor mezi částmi | banka `.ithaca`: `format`, `interpreter`, `version` v indexu, výběr modulu podle metadat, ne podle jména | artefakt: `format`, `version`, výběr vstupu podle formátu |
| atomický zápis, ověření | `bank::Builder::finish`, `Bank::check` | `artifact::write`, `artifact::validate` |
| test shody | `ITHACA_CONFORMANCE_MAIN` | `step_conformance.h` |
| původ a otisky vstupů | chybí | `Header::inputs` |

Návrh sjednocení (aby byl vzor jeden a nic se nepřepisovalo zbytečně):

1. **Společný mechanismus registrace jde do knihovny**: funkce CMake `ithaca_generate_registry(NAME … ITEMS …
   PREFIX install_)` (dnešní `ithaca_generate_plugin_registry`) a konvence „jedna funkce `install_<modul>`,
   žádné statické objekty“. Používá ji registr kroků i hudební registr.
2. **Hudební kontrakty zůstávají v legacy.** `IPlayEngine`, `IInstrumentLoader`, `fx` nejsou kroky workflow:
   engine je real-time objekt hraný z audio vlákna, ne krok „vstup → výstup“. `sdk::Registrar` proto zůstává
   a `workflow` nenahrazuje.
3. **Řetěz nástrojů legacy už D4 splňuje**: extraktor / studio → banka `.ithaca` → přehrávač. Banka je
   normalizovaný soubor s verzí a moduly se potkávají jen přes ni. Okna nástrojů (extractor, studio) lze
   při přepisu GUI postavit jako kroky workflow (analýza → úprava → export banky) se záložkami z registru –
   doporučuji, ale není to podmínka.
4. **Banka zůstává binární kontejner**, obálku artefaktu do ní nenutím. Stačí, aby index banky nesl stejně
   pojmenovaná pole (`format`, `version`, nově volitelně `producer` a `inputs`), a aby `artifact::readHeader`
   uměl přečíst hlavičku i z indexu kontejneru přes malý adaptér dodaný z legacy (`artifact::IHeaderReader`).
   Mezivýsledky nástrojů (analýzy nahrávek, projekty studií) se na obálku artefaktu převedou přímo.

## 10. Pořadí stavby

Každý milník se sám přeloží, má testy v `ctest`, stránku `docs/api/<vrstva>.md` s překládaným příkladem (kap. 1.6) a nerozbije předchozí. Rozsah je **odhad** (řádky
včetně testů; „převzato“ = přenos s úpravou jmen a vkládání, „nové“ = psané znovu).

| Milník | Obsah | Hotovo, když | Odhad |
|---|---|---|---|
| **M0 Kostra** | kořenový CMake, volby, cíle `3rd-party` (`-w`), `ithaca_add_tests`, `ithaca_add_executable`, prázdné `CMakeLists.txt` všech vrstev, `docs/layers.json` + lint `codemap.py` v CTestu (`test_layers`), `test_public_headers`, `test_headers`, `check-docs` (testy dokumentace), kostra `docs/`, `examples/hello-cli` | čistý build s vypnutým GUI i se zapnutým (SDL3 + ImGui se přeloží), `ctest` zelený | 600 ř. CMake, nové |
| **M1 Core** | `Result`, logger s MPSC frontou a flush vláknem, util, `config_dir`, `crash_handler`, `rt_priority`, i18n | přenesené testy `test_log`, `test_log_subscriber`, `test_config_dir`, `test_crash_handler` + nový test dvou RT zapisovatelů (TSan) | 2 600 ř., z toho asi 1 800 převzato |
| **M2 IO a artefakty** | `Vfs`, soubory, nativní adaptér, `MemVfs`, plochý JSON, předvolby, `LayeredConfig`, `Image`, hash; `artifact` (obálka, čtení, zápis, validace, zastaralost) | `test_file_handle`, `test_vfs`, `test_flat_json`, obrázek PNG tam a zpět; artefakt tam a zpět, poškozený a zastaralý artefakt | 2 400 ř., asi 1 000 převzato |
| **M3 Kontrakty GUI** | `view/*` (geometrie, mřížka, styl, vstup, `Canvas`, `Ui`), `hooks/*` (včetně úloh a služeb), `ProbeCanvas`, `RecordingUi`, `FakeRenderer` | `test_ui_grid`, test zapisujícího Ui; **zmrazení kontraktu** po připomínkách úseků legacy a avatar | 2 000 ř., asi 500 převzato |
| **M4 Úlohy, služby, proces** | `JobManager` se zámky dat, `Mailbox`, `Published`, `VersionBoard`, `Service`; `Process` (POSIX, Windows jen přeložitelný kód), JSON Lines, `runProcessJob`, `WorkerProcess`; `workflow` (krok, registr, `runStepCli`, test shody, `ithaca_generate_registry`) | testy z kap. 7.7 bodů 1–3 (souběh, kolize, zrušení, doručení přes `pump()`, služba, most) zelené i pod TSan; ukázkový krok `examples/hello-step` projde testem shody a běží z příkazové řádky | 4 000 ř., nové (vzor `tooling::Job`, `IthacaModule.cmake`) |
| **M5 Zvuk a MIDI** | porty, `Queue`, `parse`, jména portů, C vrstva, adaptéry, továrny, `examples/hello-audio` | `test_midi_queue`, `test_midi_channel`, testy bez zařízení; tón na výchozím výstupu ručně | 1 500 ř., asi 900 převzato |
| **M6 Render a okno** | `IRenderer` + OpenGL 3.3, `runApp`, okno, téma, písma, `AppServices`, snímek okna, implementace `Canvas`, `examples/hello-gui` | okno s plátnem a textem ve všech motivech, PNG snímek, headless běh v testu | 3 000 ř., asi 1 500 převzato |
| **M7 Widgety** | celá sada z kap. 5.4, dialogy, obrázky, `ImageCache`, fronta aktualizací textur s rozpočtem, `logView`, `paramPanel`, `jobList`, `beginLocked`, `folderBrowser`, `NamedLayout` | ukázková galerie `examples/widget-gallery` (včetně souběžných úloh a živé textury) + golden výpisy všech widgetů + test zamykání a hlídač zamrznutí (kap. 7.7 body 4–5) | 5 000 ř., asi 2 000 převzato |
| **M8 3D** | `view3d_core` (kamera, stereo, paprsek, BVH), `Viewport`, tah bodů, stereo panel, `examples/hello-viewport` | testy matematiky stereo a pickingu; ukázka: síť + body, tah bodu myší, split-screen; náhled uživateli | 2 200 ř., asi 300 převzato |
| **M9 Dokončení** | video port, `check-app-includes`, `docs/README.md`, `guides/`, mapa kódu, odstranění úryvků z `architecture.md`, kontrola Windows větví čtením, verze API `0.1` | oba cílové projekty knihovnu připojí přes `add_subdirectory` | 500 ř. |

Celkem asi **23 500 řádků**, z toho zhruba 8 000 převzatých. Největší nejistota je M7 (viz O1).

**Co lze dělat souběžně** (po M0, který dělá jeden agent a založí všechny adresáře a `CMakeLists.txt`,
takže se agenti nepotkají v souborech; kořenový `CMakeLists.txt` a tabulku vrstev mění jen koordinátor):

| Agent | Pořadí | Adresáře (výhradně jeho) |
|---|---|---|
| A – základ | M1 → M2 → M4 | `{include/ithaca,src,tests}/{core,log,util,io,artifact,tasks,process,workflow}` |
| B – GUI | M3 → (čeká na M1, M2) → M6 → M7 | `…/{view,hooks,gui,render,testkit}` kromě `testkit/mem_vfs.h` (ten patří A, vzniká s `io` v M2) |
| C – zařízení a 3D | M5 → `view3d_core` (část M8) → po M6 `Viewport` → M9 video port | `…/{audio,midi,video,view3d}` |

Závislosti mezi agenty: B potřebuje od A `Result`, `log`, `io::Image` (hotové po M2; do té doby pracuje na
čistých hlavičkách M3). A potřebuje od B hlavičky `hooks/jobs.h` a `hooks/service.h` (malé; vzniknou jako první krok M3,
aby M4 nečekal). C potřebuje od B `IRenderer` a `Ui` (M6) až pro `Viewport`. Migrace legacy může
začít po M1 + M2 + M3 + M5 (M4 potřebuje až pro nástroje); přepis editoru na moduly kroků potřebuje M2 + M3 + M4 (jádra, moduly, CLI, testy bez GUI); GUI obou aplikací až po M7.

---

## 11. Otevřené otázky a rizika

**O1 – Rozsah přepisu GUI a věrnost vzhledu (největší riziko).** Schované ImGui znamená přepsat 28
souborů legacy a asi 5 000 řádků editoru nad `view::Ui`. Sada asi 80 widgetů je odvozená z inventury volání,
ne z přepisu jediné stránky; první skutečná stránka téměř jistě odhalí mezery (zejména efekty štětce
přehrávače a hustě kreslené stránky nástrojů). Doporučení: v M3 přepsat **na zkoušku** jednu stránku
legacy a jeden panel editoru proti `RecordingUi`, teprve pak kontrakt zmrazit.

**O2 – Chybějící cizí kód v `3rd-party`** (nesmím ho přidat sám): dekodér obrázků **stb_image** (+
`stb_image_write` pro PNG; kopie uvnitř SDL je interní a okleštěná), **glad** (loader OpenGL 3.3 pro
Windows), backend `imgui_impl_sdlgpu3` (až pro druhý renderer). HEIC knihovna nepodporuje (dnes jen přes
macOS ImageIO) – fotky HEIC by převáděl Python.

**O3 – Dvojí konvence chyb.** Nové API `Result<T>`, převzaté porty `bool + std::string* err`. Je to
čitelnostní dluh; sjednocení na `Result` by znamenalo úpravu několika set volání v legacy. Navrhuji
nechat a rozhodnout po migraci legacy.

**O4 – Kde žije kontrakt parametrů.** `hooks::ParamInfo` / `IParamSet` se překrývá s `params::Param` /
`IParamPage` v hudebním SDK legacy (včetně `hasView()/draw(Canvas&)`). Buď legacy `IParamPage` přizpůsobí
na `IParamSet` adaptérem, nebo se obecná část `params` přesune do knihovny. Potřebuji názor úseku legacy.

**O5 – `.npy/.npz`, `.obj`, SHA-1 videa.** Navrhuji nechat v editoru (jen `sha1` obecně do `io/hash.h`).
Pokud by `.npz` chtěl i jiný projekt, přesune se později. SHA-256 se nepřebírá (používalo ho jen šifrování).

**O6 – Odstranění `compact()` z plátna** mění kontrakt, který používají moduly, `ProbeCanvas`, testy shody
a golden otisky v legacy. Je to důsledek rozhodnutí uživatele; práce na straně legacy není zanedbatelná.

**O7 – Windows.** Vše pro Windows (procesy, GL loader, dialogy, manifest, MMCSS) se zde jen píše a čte,
neověřuje. Největší neznámé: uvozování příkazové řádky a Job Object v `process_win.cpp`.

**O8 – RT logger.** MPSC fronta zachovává pořadí jen v rámci jednoho vlákna; mezi vlákny rozhoduje časová
značka. `vsnprintf` na RT vlákně zůstává (dnešní stav). Pokud by to vadilo, nabízí se varianta „RT zápis
jen pevného textu a čísel“ – zatím nenavrhuji.

**O9 – Tempo snímků přehrávače.** `PaceControl`, `FrameStats` a regulátor záře jsou dnes zapletené do
smyčky v `app/gui/main.cpp`. Návrh je schovává za `AppServices::setFramePacing`; zda to pokryje vše, co
přehrávač dělá, ukáže až přepis.

**O10 – Stereo.** Mockup vykresluje scénu dvakrát (dvojnásobná cena) a používá off-axis projekci; skutečný
3D hardware může chtít jiné rozložení obrazu nebo zkreslení čoček. Parametry a `EyeView` jsou na to
připravené jen částečně – je to odhad bez zařízení.

**O11 – Služby: přenos mezivýsledků a cena jednoduchosti.** Mezivýsledky z Pythonu jdou jako soubory
(`.npz`, obrázek) s cestou v události `state`. Pro síť hlavy (1,3 MB) po každé iteraci to stačí; pro plátno
4096×4096 několikrát za sekundu to může být pomalé (zápis a čtení disku). Sdílenou paměť zatím nenavrhuji –
nejdřív změřit. Druhá nejistota: `Published` drží celý stav jako neměnný snímek, tedy kopii na každou
iteraci; u velkých stavů bude potřeba publikovat jen změněné části. Obojí je odhad bez měření.

**O12 – Hranice služeb.** Výklad požadavků č. 34–36 uživatel potvrdil (rozhodnutí A4). Návrh počítá s tím,
že služba žije a končí s aplikací; služby jako samostatné procesy přežívající zavření okna nepokrývá.

**O13 – Obálka artefaktu a legacy.** Sjednocení vzoru s legacy (kap. 9.3) je návrh z četby `sdk/registrar.h` a
shrnutí přehrávače, ne z rozboru všech míst, kde se banka čte. Zda index banky snese pole `producer` a
`inputs` bez zásahu do kodeku a zda se okna nástrojů vyplatí stavět jako kroky workflow, musí potvrdit úsek
legacy. Druhá nejistota: otisky velkých vstupů (video, banka o několika GB) – úplný sha1 při každém zjištění
stavu je drahý, proto návrh dovoluje částečný otisk a mezipaměť podle velikosti a času změny; přesná pravidla
patří do `docs/protocols/artifact-header.md`.
