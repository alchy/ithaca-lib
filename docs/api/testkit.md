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
| `FakeDialogs` (implementuje `view::Dialogs`, předává se stránce místo `AppServices::dialogs()`) | `finish(view::DialogId id, std::vector<std::string> paths)` = „uživatel dialog zavřel“ (prázdné = zrušil); `finishFiles(view::DialogId id, std::vector<view::PickedFileInfo> files)` = totéž pro `takeFiles` s hotovým typem a velikostí (bez souborů na disku). `id` je číslo, které vrátilo `openFile*`; čísla jdou od 1 a nikdy nejsou 0. Bez `finishFiles` vydá `takeFiles` výsledek z `finish` doplněný jako ve `view::Dialogs` (typ podle přípony, velikost ze skutečného souboru, neexistující = 0). `FakeDialogs` dialog vždy otevře; selhání otevření (`0`) vyzkoušejte vlastním dvojníkem `view::Dialogs` (čistě virtuální jsou `openFile`, `openFolder`, `saveFile`, `take`) | `requests` (druh včetně `openFileTyped`, výchozí cesta, filtry, `category`) |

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
// CMake: target_link_libraries(moje-testy PRIVATE ithaca::ap_testkit ithaca::3p_doctest)
// main: v jinem souboru '#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN' + '#include <doctest.h>'
#include <doctest.h>
#include <cstdint>
#include <ithaca/testkit/session_pair.h>
#include <vector>

TEST_CASE("muj protokol nad relaci") {
    ithaca::testkit::SessionPairOptions options;          // agregat: jde i {.application = "echo"}
    options.application = "echo";
    ithaca::Result<ithaca::testkit::SessionPair> pair = ithaca::testkit::sessionPair(options);
    REQUIRE_MESSAGE(pair.ok(), ithaca::errorText(pair.error()));
    ithaca::ap::device::Session& client = *pair.value().caller;   // pair zije do konce testu
    ithaca::ap::device::Session& server = *pair.value().target;

    const std::vector<uint8_t> hello = {'h', 'i', '!'};
    REQUIRE(client.send(hello).ok());                     // send vraci Status
    std::vector<uint8_t> got;                             // data mohou prijit po castech
    for (int round = 0; round < 50 && got.size() < hello.size(); ++round) {
        ithaca::ap::device::Session::Received part = server.receive(200);   // mez v ms
        got.insert(got.end(), part.data.begin(), part.data.end());
    }
    CHECK(got == hello);

    client.close();                                       // void, opakovane volani nic nedela
    ithaca::ap::device::Session::Received last;
    for (int round = 0; round < 50 && !last.closed; ++round) last = server.receive(200);
    CHECK(last.closed);                                   // closed az po precteni vsech dat
    CHECK(last.clean);                                    // radne zavreni zaviracim ramcem
}
```

- `session_pair.h` sama vkládá `ithaca/ap/device/session.h` (třída `ithaca::ap::device::Session`)
  a `ithaca/core/result.h` (`Result`, `Status` s `ok()`, `errorText(error)` = text chyby pro log).
- `main()` pro doctest: uvnitř stromu knihovny ho dodává `ithaca_add_test(...)` (cíl
  `ithaca::test_main`, neinstaluje se). Projekt, který knihovnu vkládá přes `add_subdirectory`,
  si `main` dodá sám jedním souborem `#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN` +
  `#include <doctest.h>`; hlavičku doctestu dává cíl `ithaca::3p_doctest` (`3rd-party/doctest`).
- `Result<T>::value()` vrací referenci na hodnotu uvnitř `pair`; reference `*pair.value().caller`
  platí, dokud žije proměnná `pair`. `ok()`, `error()` (reference na `Error`) a
  `std::string errorText(const Error&)` popisuje [core](core.md); `Status` je alias `Error`
  (`ok()` = bez chyby). Prázdná `data` z `receive(ms)` jen znamenají, že v té chvíli nic nepřišlo.
- `Status send(control::ByteView data)` – `ByteView` je `std::span<const uint8_t>`, takže jde předat
  `std::vector<uint8_t>` přímo. Chyby: `InvalidArgument` (relace ještě není otevřená), `Io` (skončila).
- S výchozím `open_timeout_ms` (10 s) jsou obě strany po návratu už otevřené a `send` jde hned.
  S `open_timeout_ms = 0` je nutné před prvním `send` zavolat `waitOpen(ms)` (jinak `InvalidArgument`).
- Po `closed = true` vrací další `receive` totéž (prázdná data, `closed = true`); objekt relace
  zůstává platný, dokud ho nezrušíte.

`Session::Received` (pole `data`, `closed`, `clean`, `reason`, `failure`, `woken`), `send`,
`receive` a `close` popisuje [ap_device](ap_device.md#session-sessionh). `receive(ms)` po vypršení
meze vrátí prázdná data a `closed = false`; `closed = true` přijde až po přečtení všech dat;
`clean = false` znamená konec bez zavíracího rámce (spadlá linka).

| Prvek | Význam |
|---|---|
| `Result<SessionPair> sessionPair(const SessionPairOptions& options = {})` | dvě propojené relace; chyby `InvalidArgument` (prázdná `application`, záporné `open_timeout_ms`, stejné `caller_keys` a `target_keys`), `Internal` (klíče, seznam), `Timeout` / `Io` / `VerificationFailed` (relace se v `open_timeout_ms` neotevřela) |
| `SessionPairOptions::application` | jen jmenovka aplikace svázaná do ap obalu (výchozí `"test"`; `Session::application()`); žádná aplikace se neregistruje ani nespouští |
| `SessionPairOptions::open_timeout_ms` | jak dlouho čekat na otevření obou stran (výchozí 10000); `0` = nečekat, první `waitOpen` / `receive` na to počká |
| `SessionPairOptions::send_limit`, `receive_limit` | meze zpětného tlaku obou stran (výchozí 4 MiB) |
| `SessionPairOptions::caller_keys`, `target_keys` | `std::shared_ptr<crypto::DeviceKeys>`, klíče zařízení strany; `nullptr` (výchozí) = vygenerovat náhodné. Zadané klíče určí `DeviceId` strany (`secure::deviceIdOf(signingPublicKey())`), takže `peerDeviceId()` druhé strany je identita zařízení testovaného kódu – použijte, když testovaný kód protějšek ověřuje (adresář zařízení, podpisy obálek). Relace drží sdíleného vlastníka: volající smí svůj `shared_ptr` pustit dřív. Obě strany musí mít různé klíče (`InvalidArgument`) |
| `SessionPair::caller` | `std::unique_ptr<device::Session>`, volající strana (`incoming() == false`) |
| `SessionPair::target` | volaná strana (`incoming() == true`); `peerDeviceId()` stran se navzájem shodují s `state().device_id` druhé |

- Každá relace drží své klíče sama: smí přežít druhou stranu i objekt `SessionPair`. Zavření nebo
  zánik jedné strany dá druhé konec (`Received::closed`; po `close()` i `clean`).
- Relace vzniká přes `Session::adopt`: není v žádném `Device::sessions()`, `path()` vrací `"relay"`.
- Klíče testovaného kódu (např. dvě instance aplikace, každá se svým `DeviceKeys`). Potřebné API mimo
  testkit: `crypto::SoftwareDeviceKeys::generate()` (`ithaca/crypto/software_device_keys.h`) vrací
  `Result<std::unique_ptr<SoftwareDeviceKeys>>`; `ap::secure::deviceIdOf(const crypto::P256PublicKey&)`
  (`ithaca/ap/secure/fingerprint.h`) vrací `Result<ap::control::DeviceId>` (16 B, `==` / `!=`), stejný typ
  vrací `Session::peerDeviceId()`. „Stejné klíče" = stejné `DeviceId` (stejný veřejný podpisový klíč), ne
  identita objektu. `SessionPairOptions` drží kopii `shared_ptr`, dokud ho nezrušíte; vrácené relace
  drží vlastní.

```cpp
#include <ithaca/ap/secure/fingerprint.h>
#include <ithaca/crypto/software_device_keys.h>
#include <ithaca/testkit/session_pair.h>

#include <memory>

// Vrati dvojici relaci s klici "alice" (caller) a "bob" (target); chyby hodnotou.
ithaca::Result<ithaca::testkit::SessionPair> pairForAliceAndBob(std::shared_ptr<ithaca::crypto::DeviceKeys>& bob_out) {
    auto alice_gen = ithaca::crypto::SoftwareDeviceKeys::generate();
    if (!alice_gen.ok()) return alice_gen.error();
    auto bob_gen = ithaca::crypto::SoftwareDeviceKeys::generate();
    if (!bob_gen.ok()) return bob_gen.error();
    std::shared_ptr<ithaca::crypto::DeviceKeys> alice(alice_gen.take());   // unique_ptr -> shared_ptr
    bob_out = std::shared_ptr<ithaca::crypto::DeviceKeys>(bob_gen.take());

    ithaca::Result<ithaca::ap::control::DeviceId> bob_id = ithaca::ap::secure::deviceIdOf(bob_out->signingPublicKey());
    if (!bob_id.ok()) return bob_id.error();

    ithaca::testkit::SessionPairOptions options;
    options.application = "chat";
    options.caller_keys = alice;   // nullptr = vygenerovat
    options.target_keys = bob_out;
    ithaca::Result<ithaca::testkit::SessionPair> pair = ithaca::testkit::sessionPair(options);
    if (!pair.ok()) return pair.error();   // pair.error().code == ithaca::ErrorCode::InvalidArgument pri stejnych klicich
    if (pair.value().caller->peerDeviceId() != bob_id.value()) {
        return ithaca::makeError(ithaca::ErrorCode::Internal, "unexpected peer");
    }
    // pair.value().target predejte kodu boba (napr. jeho SessionHandler::onIncoming), caller kodu alice.
    return pair;
}
```
- **Vlákna:** `sessionPair` smí volat libovolné vlákno; vrácené relace mají pravidla `device::Session`
  (`receive` jedno vlákno, `send` a `wake` libovolné). Žádnou z funkcí nevolejte z real-time
  vlákna (audio): alokují a čekají.
- **Log:** relace testkitu nepíšou do logu (nemají logger); chyby vrací hodnotou.
- Připojení: `target_link_libraries(moje-testy PRIVATE ithaca::ap_testkit)` (s `ITHACA_LIB_WITH_AP=ON`); `main` viz výše.
- **Python:** `sessionPair` v Pythonu není a nebude. Je to pomůcka pro testy C++ kódu nad
  `device::Session`, který z Pythonu nejde volat; testy v Pythonu mají pro relace skutečný relay na
  `127.0.0.1`: vzor je `python/tests/ap_api/test_device.py`, `DeviceFlow.test_whole_flow_of_two_devices`
  (malý relay `device_relay.py` nad automatem `ithaca.ap.server`, dvě `ap.Device`, `connect_to` /
  `accept_incoming`, pak `ap.Session` se stejnými metodami a `wake()`; viz [ap_python](ap_python.md)).
  Python ekvivalent sessionPair proto záměrně nedokumentujeme – v Pythonu se testuje proti relay.
- Test: `test_ap_device_session` ([ap_device](ap_device.md#testy)).

## Hooky

`testkit` hooky nedefinuje – dává jejich **falešné implementace** pro testy ([hooks.md](hooks.md)).
Aplikace si podle stejného vzoru napíše falešnou fasádu své hook vrstvy (viz `FakeSampleHooks` v
`tests/view/test_sample_page.cpp`) a testuje stránky proti ní.
