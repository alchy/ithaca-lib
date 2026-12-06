# Jak napsat stránku GUI a otestovat ji bez okna

Stránka je jedna obrazovka aplikace nebo krok workflow. Tento průvodce ukazuje, jak ji napsat **jen
proti `view::Ui` a hook vrstvě** a jak ji otestovat bez okna, bez ImGui a bez SDL.

Úplný vzor je v repozitáři knihovny: stránka `tests/view/sample_page.h` (panel parametrů, plátno s
grafem, seznam úloh) a její test `tests/view/test_sample_page.cpp`. Odkazy na kontrakty:
[api/view.md](../api/view.md), [api/hooks.md](../api/hooks.md), [api/testkit.md](../api/testkit.md).

## Pravidla

1. Stránka vkládá jen `<ithaca/view/…>`, `<ithaca/hooks/…>` a hlavičky hook vrstvy své aplikace.
   **Žádné** `imgui.h`, `SDL3/…`, OpenGL, žádné hlavičky enginu.
2. Stránka **čte snímky stavu a posílá příkazy**. Nedrží ukazatel dovnitř enginu a na nic nečeká.
3. Co uživatel udělal, pozná z návratové hodnoty widgetu (`Response`), a zareaguje **hned**
   (nastavení parametru, nota, příkaz službě). Jen změny struktury odkládá fasáda na další snímek.
4. Běžící úloha **nezamyká okno**. Zamkne se jen skupina ovladačů nad daty, která úloha drží.
5. `id` widgetu je stálé a anglické; popisek je anglický klíč, který GUI přeloží.
6. `end*` se volá jen tehdy, když `begin*` vrátil `true`.
7. Chybí-li widget, stránka knihovnu **neobchází** – zapíše se požadavek do orchestrátoru.

## Krok 1 – fasáda (hook vrstva aplikace)

Fasáda je jediné, co stránka z aplikace vidí. Skládá se z rozhraní knihovny a z typovaných metod:

```cpp
// hooks/sample_hooks.h (v aplikaci)
struct SampleState { float level[32]; int voices; float peak_db; };   // stav pro GUI: prostá data

class SampleHooks {
public:
    virtual ~SampleHooks() = default;
    virtual const ithaca::hooks::ISnapshotSource<SampleState>& state() const = 0;   // stav na požádání
    virtual ithaca::hooks::IParamSet& params() = 0;                                 // parametry podle id
    virtual void listJobs(std::vector<ithaca::hooks::JobInfo>& out) const = 0;      // snímek úloh
    virtual void noteOn(int key, int velocity) = 0;                                 // okamžitá cesta
    virtual void startExport() = 0;                                                 // spustí úlohu
    virtual void cancelJob(ithaca::hooks::JobId id) = 0;
};
```

Skutečná implementace fasády drží engine a správce úloh. Stránka ji nezná.

## Krok 2 – stránka

```cpp
class SamplePage final : public ithaca::view::IPage {
public:
    explicit SamplePage(SampleHooks& hooks) : hooks_(hooks) {}
    const char* id() const override { return "sample"; }
    const char* title() const override { return "SAMPLE"; }

    void draw(ithaca::view::Ui& ui, ithaca::view::Box box) override {
        using namespace ithaca::view;

        // 1. Jednou za snímek: stav a seznam úloh.
        hooks_.state().snapshot(state_);
        hooks_.listJobs(jobs_);
        const int job_count = static_cast<int>(jobs_.size());

        // 2. Rozvržení z mřížky: 12 sloupců, obsah + stavový řádek.
        const grid::Layout page(box, grid::Layout::equal(12), {grid::fr(1.f), grid::px(28.f)}, 12.f);

        ui.pushId(id());                                   // všechna id stránky začínají "sample/"
        drawParams(ui, page.cell(0, 0, 4), job_count);
        drawGraph(ui, page.cell(4, 0, 5));
        drawJobs(ui, page.cell(9, 0, 3), job_count);
        ui.popId();
    }
    // ...
};
```

### Ovladače a okamžitá cesta

```cpp
float gain = params.get(gain_index);
if (ui.paramSlider("gain", "GAIN", gain, spec).changed) params.set(gain_index, gain);   // platí hned
if (ui.button("export", "Export").clicked) hooks_.startExport();
```

Pro celou sadu parametrů je hotový celek – vykreslí ovladače podle druhu parametru, vypínač skupiny,
jména hodnot a dvojklik = výchozí hodnota, a změnu zapíše sám:

```cpp
ParamPanelOptions options;
options.extra_width = 48.f;                                // volné místo vedle ovladačů
const ParamPanelEvent event = ui.paramPanel("params", hooks_.params(), inner, options);
if (event.secondary_clicked_index >= 0) hooks_.learnController(event.secondary_clicked_index);
```

### Zamykání jen kolidujících ovladačů

```cpp
ui.beginLocked(ithaca::hooks::lockFromJobs(jobs_.data(), job_count, "sample.params"));
ui.paramPanel("params", hooks_.params(), inner, options);  // šedé, jen když export běží
ui.endLocked();
// graf, seznam úloh a ostatní panely zůstávají živé
```

Se správcem úloh (M4) se místo `lockFromJobs` zeptáte přímo: `jobs.lockOf("sample.params")`.

### Vlastní kreslení

```cpp
Canvas& canvas = ui.canvas("level", inner);                // platí do konce snímku
const Box plot = canvas.plotFrame(inner, 4, 4);            // zahloubená plocha s mřížkou
canvas.plotCurve(plot, state_.level, 32, Ink::Aqua, Ink::Lavender, true);
canvas.disc(plot.at(1.f, 1.f - last), 4.f, Paint::data({last, 1.f - last, 0.2f, 1.f}));   // barva z dat
canvas.text({plot.right(), plot.y}, format("%d voices", state_.voices).c_str(), Ink::Text, Font::Body, Align::Right);

const Pointer pointer = canvas.pointer(inner, "keys");     // levé i pravé tlačítko, tah, kolečko
if (pointer.clicked) hooks_.noteOn(keyAt(pointer.pos), 100);
```

Barvy jsou role z motivu (`Ink`); barva s významem dat se zadá přes `Paint::data`. Tisíce úseček nebo
trojúhelníků kreslete jedním voláním `canvas.lines(…)` / `canvas.mesh(…)`.

### Úlohy

```cpp
const JobListAction action = ui.jobList("jobs", jobs_.data(), job_count, box);
if (action.cancel_id) hooks_.cancelJob(action.cancel_id);
```

Seznam úloh je widget: bere data, vrací přání uživatele. Správce úloh nezná.

## Krok 3 – test bez okna

Stránce se místo skutečné fasády dosadí falešná, složená z `testkit::Fake*`:

```cpp
class FakeSampleHooks final : public sample::SampleHooks {
public:
    ithaca::testkit::FakeSnapshotSource<sample::SampleState> source;
    ithaca::testkit::FakeParamSet param_set;
    std::vector<ithaca::hooks::JobInfo> jobs;
    std::vector<int> notes;                                // co stránka poslala
    // ... metody jen vracejí data a zapisují příkazy
};
```

### Golden přepis

```cpp
TEST_CASE("sample page: idle") {
    FakeSampleHooks hooks;
    sample::SamplePage page(hooks);
    ithaca::testkit::RecordingUi ui({0.f, 0.f, 1280.f, 720.f});

    ui.beginFrame();
    page.draw(ui, ui.area());
    ui.endFrame();

    const auto result = ithaca::testkit::compareGolden(ITHACA_TEST_GOLDEN_DIR "/sample_page_idle.txt", ui.transcript());
    CHECK_MESSAGE(result.ok, result.message);
}
```

Přepis je text – co widget, to řádek (`tests/view/golden/sample_page_idle.txt`). Při záměrné změně
stránky ho přegenerujte a zkontrolujte rozdíl:

```
ITHACA_GOLDEN_UPDATE=1 ctest --test-dir build -R sample_page
git diff tests/view/golden/
```

V `CMakeLists.txt` testu: `target_compile_definitions(test_x PRIVATE ITHACA_TEST_GOLDEN_DIR="${CMAKE_CURRENT_SOURCE_DIR}/golden")`.

### Klik pošle příkaz

```cpp
ui.setFloat("amp.gain", 6.f);            // skript platí pro příští snímek
ui.click("export");
ui.tap("level/keys");                    // klepnutí do oblasti plátna "level", oblast "keys"
ui.beginFrame();
page.draw(ui, ui.area());
ui.endFrame();

CHECK(ui.unusedActions().empty());       // každý skript trefil widget
CHECK(hooks.param_set.get(0) == 6.f);    // zapsáno v TOMTO snímku
CHECK(hooks.exports == 1);
CHECK(hooks.notes.size() == 1);
```

Id ve skriptu je celá cesta (`sample/params/list/amp.gain`) nebo její konec od lomítka (`amp.gain`).

### Zamčený ovladač nereaguje, zbytek ano

```cpp
hooks.jobs.push_back(ithaca::testkit::makeJob(7, "Export", ithaca::hooks::JobState::Running, 30, 120));
hooks.jobs.back().locks = {"sample.params"};

ui.setFloat("amp.gain", 6.f);            // zamčený panel
ui.click("jobs/list/7/cancel");          // živý seznam úloh
// ... snímek ...
CHECK(ui.blockedActions() == 1);         // skript trefil zamčený widget
CHECK(hooks.param_set.set_calls.empty());
CHECK(hooks.cancelled.size() == 1);
```

## Krok 4 – stránka ve skutečném okně

Tatáž stránka běží beze změny v okně: vrstva [`gui`](../api/gui.md) dodá skutečnou implementaci
`view::Ui` nad ImGui. Stránku hostí aplikace podle `view::IApp`; `main.cpp` je jediné místo, které
vkládá `<ithaca/gui/app.h>`.

```cpp
class MyApp final : public ithaca::view::IApp {
public:
    explicit MyApp(ithaca::gui::AppServices& services) : services_(services), jobs_(2), hooks_(jobs_), page_(hooks_) {}

    void onFrameBegin(const ithaca::view::FrameInfo&) override { jobs_.pump(); }   // výsledky úloh; nikdy nečeká
    void draw(ithaca::view::Ui& ui) override { page_.draw(ui, ui.area().inset(12.f)); }
    void onShutdown() override { jobs_.requestShutdown(); jobs_.waitShutdown(3000); }

private:
    ithaca::gui::AppServices& services_;
    ithaca::tasks::JobManager jobs_;       // skutečný správce úloh za fasádou
    MySampleHooks             hooks_;      // skutečná fasáda (místo falešné z testu)
    sample::SamplePage        page_;
};

int main(int argc, char** argv) {
    ithaca::gui::AppSpec spec;
    spec.app_id = "my-app";                // jméno souboru konfigurace okna a logu
    spec.title = "My App";
    return ithaca::gui::runApp(spec, [](ithaca::gui::AppServices& services) { return std::make_unique<MyApp>(services); }, argc, argv);
}
```

V `CMakeLists.txt`: `target_link_libraries(my-app PRIVATE ithaca::gui ithaca::tasks)`. Úplný vzor je
`examples/hello-gui` – ukázková stránka z tohoto průvodce v okně, úloha na pozadí a obrázek měněný
z pracovního vlákna.

Náhled a kontrola bez obsluhy (okno není vidět, nic se neukládá do konfigurace):

```
build/examples/hello-gui/hello-gui --hidden --frames 60 --autostart 2 --open-menu 40 --screenshot logs/hello-gui-m7.png
```

Parametry `--frames`, `--screenshot` a `--hidden` zpracuje `runApp` pro každou aplikaci. Test nad
skutečnými widgety bez okna i se skrytým oknem (krokování snímků, vstřiknutý klik, snímek okna)
popisuje [api/gui.md](../api/gui.md), část `AppHost`.

Na co si dát pozor při přechodu z `RecordingUi` do okna:

- obrázky stránka nedostává jako soubory, ale jako `view::ImageId` z fasády (aplikace je vytvoří
  přes `AppServices::images()`);
- plátno ořezává kreslení na svou plochu (`area()`) – záře a stíny kreslete na plátno, které je
  dost velké;
- dlouhý seznam (`listClip`) má být posledním obsahem své rolovací oblasti;
- vlastní rozměry násobte `ui.scale()`, aby stránka držela krok s měřítkem rozhraní.

## Kontrolní seznam před odevzdáním stránky

- [ ] žádné `#include` ImGui, SDL, OpenGL ani enginu;
- [ ] stav se čte jednou za snímek (`FakeSnapshotSource::snapshot_calls == 1`);
- [ ] samo kreslení nic nenastavuje (`set_calls` je po klidovém snímku prázdné);
- [ ] každý ovladač má stálé anglické `id`; widgety v cyklu jsou pod `pushId(index)`;
- [ ] golden přepis klidového stavu a aspoň jednoho stavu s daty (úlohy, chyba);
- [ ] test každého příkazu, který stránka posílá, včetně `unusedActions().empty()`;
- [ ] test zamčení, pokud stránka mění data, nad kterými běží úlohy;
- [ ] plátna: `canvasOf(id)->bad == 0` a `outside == 0`.
