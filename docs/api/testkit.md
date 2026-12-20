# `ithaca::testkit` – testování bez okna

Cíl CMake `ithaca::testkit` (hlavičkový). Funguje i s `ITHACA_LIB_WITH_GUI=OFF`: nevkládá SDL, ImGui
ani OpenGL. Stav: **milník M3**; `MemVfs` přibývá s vrstvou `io` (M2), `FakeRenderer` s rozhraním
rendereru (M6).

## Účel

Stránky aplikací a pohledy modulů se testují **bez okna, bez ImGui a bez SDL**:

- `RecordingUi` implementuje celé `view::Ui`. Volání zapisuje do **textového přepisu** (widget, úplné
  id, obdélník, text) a umí přehrát **skriptovaný vstup** („klikni na tlačítko s id X“).
- `ProbeCanvas` implementuje celé `view::Canvas`. Nic nekreslí; počítá volání, hlídá konečná čísla a
  plochu a zapisuje přepis.
- Falešné zdroje hooků dosadí místo enginu a služeb pevný stav a zaznamenají, co po nich stránka chtěla.
- `compareGolden` porovná přepis s uloženým souborem a umí ho přegenerovat.

Test stránky pak říká tři věci: stránka kreslí to, co má (golden přepis); klik pošle správný příkaz;
zamčený ovladač nereaguje a zbytek okna ano.

## Závislosti

- `view`, `hooks`, `core`. (Podle `docs/layers.json` smí `testkit` i `io`, `tasks`, `artifact`,
  `workflow`, `render_api` – ty přibudou se svými vrstvami.)
- Žádné třetí strany; ani doctest – pomocníci vracejí hodnoty (`GoldenResult`, seznam nepoužitých
  skriptů) a `CHECK` napíše test sám. `main()` pro doctest dává cíl `ithaca::test_main`.
- Připojení: `ithaca_add_tests(moje-stranky "${CMAKE_CURRENT_SOURCE_DIR}" moje-stranky ithaca::testkit)`.

## Vlákna a real-time

Vše je určeno pro **jedno vlákno testu** (hraje roli vlákna GUI). Nic není real-time ani vláknově
bezpečné. Falešné zdroje nespouštějí vlákna – „služba“ změní stav hned při zavolání.

## Hlavičky

| Hlavička | K čemu je |
|---|---|
| `ithaca/testkit/recording_ui.h` | `RecordingUi` – zapisující `view::Ui` se skriptovaným vstupem |
| `ithaca/testkit/probe_canvas.h` | `ProbeCanvas` – plátno pro testy: počítadla `calls`, `bad`, `outside`, přepis `ops`, skriptovaný ukazatel |
| `ithaca/testkit/fake_hooks.h` | `FakeParamSet`, `FakeSnapshotSource<State>`, `FakeStateStream<State>`, `FakeCommandQueue<Command>`, `FakeServiceControl`, `FakeDialogs`, `makeJob` |
| `ithaca/testkit/fake_renderer.h` | `FakeRenderer` – `render::MemoryRenderer` se záznamem volání (`calls`, `count("updateTextureRegion")`), pixely textur přes `pixelsOf`, polohy sítí přes `meshPositions`; od M8 zaznamenává i `createMesh`, `updateMeshPositions`, `destroyMesh`, `drawMesh`, `drawPoints`, `drawLines` a `setViewport` (např. dvě oka split-screen = dvě volání `setViewport`); testy fronty obrázků a úniku zdrojů bez okna |
| `ithaca/testkit/golden.h` | `compareGolden`, `GoldenResult`, `goldenUpdateRequested`, `splitLines` |
| `ithaca/testkit/step_conformance.h` | `checkStepConformance`, `StepFixture` – test shody modulu kroku workflow (kdo hlavičku vkládá, připojí si `ithaca::workflow`) |
| `ithaca/testkit/transcript.h` | jednotný zápis čísel, obdélníků, barev a písem do přepisu; pevné metriky písma (`fakeTextWidth`, `fakeLineHeight`) |

Referenční pravdou jsou komentáře v hlavičkách; tato stránka signatury neopisuje.

## Klíčové typy

### `RecordingUi`

Jeden snímek:

```
ui.click("jobs/list/7/cancel");     // skript platí pro PŘÍŠTÍ snímek
ui.beginFrame();
page.draw(ui, ui.area());
ui.endFrame();
CHECK(ui.unusedActions().empty());  // skript, který netrefil žádný widget, je chyba testu
```

- **Přepis** (`lines()`, `transcript()`): jeden řádek na volání, obsah kontejneru odsazený o dvě mezery.
  `statusBar` od 2026-12 respektuje `place()` a do přepisu píše i obdélník; `translate()` volá
  `util::i18n::tr` (formátovací řetězce jako `jobBadge` se překládají jako v okně, popisky widgetů v
  přepisu zůstávají anglické). Úplná id jsou tatáž jako u `gui::AppHost::lastBox` (skutečné okno).

  ```
  panel sample/status [0,692 1280x28]
    smallButton sample/status/badge [12,702 141x18] "1 running, 1 queued"
  scroll sample/params/list [16,42 338.67x626]
    paramSlider sample/params/list/amp.gain [16,91 240x24] "GAIN" value=0 range=-24..12 def=0 [locked by "Export"]
  canvas sample/level [446.67,42 494.33x626]
    plotCurve [456.67,49 474.33x612] n=32 Aqua fill=Lavender
  ```

  Přepis je **deterministický**: pevné metriky písma (7 bodů na znak, výška řádku podle role), čísla
  nejvýš na dvě desetinná místa, žádný čas ani adresy, texty **nepřeložené** (anglické klíče). Nezávisí
  na verzi ImGui ani na písmu; rozdíl je čitelný v `git diff`.
- **Úplné id** je cesta z panelů, `pushId` a vlastního id: `sample/params/list/amp.gain`. Skript smí
  uvést celou cestu nebo její konec od lomítka (`list/amp.gain`, `amp.gain`) – ne kus slova.
- **Skriptovaný vstup**: `click`, `rightClick`, `doubleClick`, `hover`, `setFloat`, `setInt` / `select`,
  `setText`, `setPointer`, `tap`, `modal`, `chooseFolder`, `pressKey`, `nextInput()` (myš, kolečko),
  `setFrameTimes`. Skript platí pro jeden snímek.
- **Kontrola skriptu**: `unusedActions()` – skripty, které netrefily žádný widget (překlep v id, widget
  se nevykreslil). `blockedActions()` – kolik skriptů trefilo zakázaný nebo zamčený widget (nic se
  nestalo, a to je správně).
- **Dotazy**: `has(id)`, `boxOf(id)`, `canvasOf(id)` (vrací `ProbeCanvas*`), `popupOpen(id)`,
  `mouseCursor()`.
- **Rozvržení** je záměrně jednoduché: tok shora dolů, `sameLine`, `place(box)`, panely, rolování,
  tabulky, skupiny. Není to vzhled skutečného okna, jen stabilní obdélníky pro přepis. Přesný vzhled
  ověřuje až headless ImGui a snímek okna (vrstva `gui`).

### `ProbeCanvas`

- `calls` – kolik prvků pohled nakreslil; `bad` – nekonečná čísla, chybějící text, index sítě mimo
  rozsah, `popClip` bez `pushClip`; `outside` – body dál než 24 bodů mimo plochu; `clip_depth` – na
  konci má být 0.
- `ops` – přepis volání (dávková volání jen počtem prvků: `lines segments=5000`).
- Skriptovaný vstup: `setPointer(id, pointer)`, `tap(id)`; `wasQueried(id)` ověří, že se pohled na
  oblast zeptal. `reset()` začne nový snímek.
- `time()` vrací pevných 1,25 s (lze změnit `setTime`), aby animované pohledy dávaly stabilní přepis.

### Falešné zdroje hooků

| Typ | Co drží | Co zaznamenává |
|---|---|---|
| `FakeParamSet` | parametry přidané přes `add(info, default)`; `setValueNames`, `setDefault`, `setHasEnable` | `set_calls` (index, hodnota), `enable_calls` |
| `FakeSnapshotSource<State>` | veřejné `state` | `snapshot_calls` (má být jednou za snímek) |
| `FakeStateStream<State>` | `publish(state)` zvýší verzi | – |
| `FakeCommandQueue<Command>` | – | `posted` (všechny příkazy v pořadí) |
| `FakeServiceControl` | veřejné `state`, `start_result` | `start_calls`, `pause_calls`, `resume_calls`, `stop_calls` |
| `FakeDialogs` | `finish(id, paths)` = „uživatel dialog zavřel“ | `requests` (druh, výchozí cesta, filtry) |

### Golden testy

`compareGolden(path, actual)` vrátí `GoldenResult { ok, updated, message }`. Při neshodě je ve zprávě
číslo prvního rozdílného řádku, očekávaný a skutečný řádek a návod. Konce řádků `\r\n` se nepočítají
jako rozdíl.

- Golden soubory leží v repozitáři vedle testu: `tests/<vrstva>/golden/<jméno>.txt` (přípona `.txt`,
  protože `*.log` a `out/` jsou v `.gitignore`). Cestu dostane test definicí překladu
  (`ITHACA_TEST_GOLDEN_DIR`).
- **Přegenerování**: `ITHACA_GOLDEN_UPDATE=1 ctest --test-dir build -R sample_page`, potom zkontrolovat
  `git diff` a změnu commitnout spolu s kódem. Bez proměnné se nikdy nic nezapisuje.

## Chyby

- Pomocníci nevyhazují výjimky a nevolají `CHECK`: vracejí hodnotu, kterou test zkontroluje.
- `compareGolden`: chybějící soubor, neshoda i nezapsatelná cesta jsou `ok == false` se zprávou.
- `RecordingUi`: `end*` bez `begin*` zapíše do přepisu řádek `!! unbalanced end of <druh>`, takže ho
  golden test ukáže. Skript mimo rozsah (`select` s neplatným indexem) widget spotřebuje, ale hodnotu
  nezmění.
- `ProbeCanvas`: chyby pohledu jsou počítadla `bad` a `outside`, ne pád testu.

## Příklad

Stejný kód se překládá a spouští jako test `test_testkit_example` (`tests/testkit/example_testkit.cpp`).

```cpp
#include <ithaca/hooks/command.h>
#include <ithaca/testkit/fake_hooks.h>
#include <ithaca/testkit/recording_ui.h>
#include <ithaca/view/ui.h>

#include <string>

// Prikaz, ktery stranka posila sluzbe (typ patri aplikaci).
struct RenameProject {
    std::string name;
};

// Testovana stranka: pole se jmenem a tlacitko, ktere posle prikaz.
void drawRenamePage(ithaca::view::Ui& ui, std::string& name, ithaca::hooks::ICommandQueue<RenameProject>& commands) {
    if (!ui.beginPanel("rename", {0.f, 0.f, 400.f, 120.f})) return;
    ui.inputText("name", name);
    ui.beginDisabled(name.empty());                   // prazdne jmeno nejde ulozit
    if (ui.button("save", "Save").clicked) commands.post({name});
    ui.endDisabled();
    ui.endPanel();
}

// Test bez okna: naskriptuj vstup, vykresli snimek, zkontroluj prikaz a prepis.
std::string runRenameTest(ithaca::testkit::FakeCommandQueue<RenameProject>& commands) {
    ithaca::testkit::RecordingUi ui;
    std::string name = "head-01";

    ui.setText("name", "head-02");                    // plati pro pristi snimek
    ui.beginFrame();
    drawRenamePage(ui, name, commands);
    ui.endFrame();

    ui.click("save");
    ui.beginFrame();
    drawRenamePage(ui, name, commands);
    ui.endFrame();
    if (!ui.unusedActions().empty()) return "script missed: " + ui.unusedActions()[0];
    return ui.transcript();
}
```

## Relace v paměti (`ap_testkit`)

Cíl CMake `ithaca::ap_testkit` (statický, jen s `ITHACA_LIB_WITH_AP=ON`), hlavička
`ithaca/testkit/session_pair.h`, jmenný prostor `ithaca::testkit`. Komponenta v `layers.json` se
jmenuje `ap_testkit` (smí `core`, `crypto`, `ap_secure`, `ap_identity`, `ap_control`,
`ap_transport`, `ap_connection`, `ap_device`); hlavičkový `testkit` na protokolu ap nezávisí
a dál jde přeložit bez něj.

**Účel.** Testy kódu, který mluví nad [`device::Session`](ap_device.md) (protokol aplikace nad
relací), bez relay a bez sítě. `sessionPair()` založí dočasný účet se dvěma náhodnými softwarovými
zařízeními v jednom podepsaném seznamu a propojí je skutečnou relací (ap obal, handshake, šifrování,
rámce, zpětný tlak, vlákno spojení); jen datová noha je trubka v paměti. Nic se neukládá na disk.

```cpp
#include <ithaca/testkit/session_pair.h>

ithaca::Result<ithaca::testkit::SessionPair> pair = ithaca::testkit::sessionPair();   // obe strany otevrene
REQUIRE(pair.ok());
ithaca::ap::device::Session& client = *pair.value().caller;
ithaca::ap::device::Session& server = *pair.value().target;
const std::vector<uint8_t> hello = {'h', 'i'};
REQUIRE(client.send(hello).ok());
ithaca::ap::device::Session::Received got = server.receive(1000);   // got.data == hello (muze prijit po castech)
client.close();                                                      // server: Received::closed, clean
```

| Prvek | Význam |
|---|---|
| `Result<SessionPair> sessionPair(const SessionPairOptions& options = {})` | dvě propojené relace; chyby `InvalidArgument` (prázdná `application`, záporné `open_timeout_ms`), `Internal` (klíče, seznam), `Timeout` / `Io` / `VerificationFailed` (relace se v `open_timeout_ms` neotevřela) |
| `SessionPairOptions::application` | jméno aplikace svázané do ap obalu (výchozí `"test"`; `Session::application()`) |
| `SessionPairOptions::open_timeout_ms` | jak dlouho čekat na otevření obou stran (výchozí 10000); `0` = nečekat, první `waitOpen` / `receive` na to počká |
| `SessionPairOptions::send_limit`, `receive_limit` | meze zpětného tlaku obou stran (výchozí 4 MiB) |
| `SessionPair::caller` | `std::unique_ptr<device::Session>`, volající strana (`incoming() == false`) |
| `SessionPair::target` | volaná strana (`incoming() == true`); `peerDeviceId()` stran se navzájem shodují s `state().device_id` druhé |

- Každá relace drží své klíče sama: smí přežít druhou stranu i objekt `SessionPair`. Zavření nebo
  zánik jedné strany dá druhé konec (`Received::closed`; po `close()` i `clean`).
- Relace vzniká přes `Session::adopt`: není v žádném `Device::sessions()`, `path()` vrací `"relay"`.
- **Vlákna:** `sessionPair` smí volat libovolné vlákno; vrácené relace mají pravidla `device::Session`
  (`receive` jedno vlákno, `send` a `wake` libovolné). Nic není RT-SAFE.
- **Log:** relace testkitu nepíšou do logu (nemají logger); chyby vrací hodnotou.
- Připojení: `target_link_libraries(moje-testy PRIVATE ithaca::ap_testkit)`.
- **Python:** `sessionPair` v Pythonu není a nebude. Je to pomůcka pro testy C++ kódu nad
  `device::Session`, který z Pythonu nejde volat; testy v Pythonu mají pro relace skutečný relay na
  `127.0.0.1` (`python/tests/ap_api`, [ap_python](ap_python.md)), kde se zkouší i `Session.wake()`.
- Test: `test_ap_device_session` ([ap_device](ap_device.md#testy)).

## Hooky

`testkit` hooky nedefinuje – dává jejich **falešné implementace** pro testy ([hooks.md](hooks.md)).
Aplikace si podle stejného vzoru napíše falešnou fasádu své hook vrstvy (viz `FakeSampleHooks` v
`tests/view/test_sample_page.cpp`) a testuje stránky proti ní.
