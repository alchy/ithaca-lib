# `ithaca::gui`, `ithaca::gui_embedded` a `ithaca::gui_core` – okno, vložený pohled a widgety nad Dear ImGui

Cíle CMake `ithaca::gui_core`, `ithaca::gui` a `ithaca::gui_embedded` (STATIC, jen s
`ITHACA_LIB_WITH_GUI`). Stav: **milník M7 + vložený pohled `EmbeddedView`** – samostatné okno,
vložený pohled do cizího nativního okna pro DAW pluginy (AUv3 / AU / VST3), smyčka, motivy, písma,
měřítko rozhraní, izolace více instancí v jednom procesu, obrázky, dialogy, vstup, běh bez okna a
**úplná implementace `view::Ui` (115 funkcí) a `view::Canvas` (40 funkcí)**.
Návrh: [`architecture.md`](../architecture.md), kap. 5.

## Účel

Aplikace ani pluginy **nevolají ImGui, SDL, OpenGL, Metal ani Direct3D**. Napíšou třídu podle
`view::IApp` ([view.md](view.md)), stránky proti `view::Ui`, a knihovně předají továrnu:

- **`runApp`** (`ithaca::gui`) – samostatné okno, kontext grafiky, motiv a písma, smyčka snímků,
  vstup, uložení polohy okna, čistý konec;
- **`EmbeddedView`** (`ithaca::gui_embedded`) – tatáž aplikace `view::IApp` vložená dovnitř cizího
  nativního okna hostitele (`NSView*` na macOS nad Metalem, `HWND` na Windows nad Win32 +
  Direct3D 11), bez SDL3 a bez OpenGL;
- **`AppServices`** – co aplikace smí chtít po okně nebo hostiteli místo přímého volání OS/SDL
  (titulek, schránka, dialogy, obrázky, odložená funkce, snímek okna);
- **`Images`** – obrázky pro `Ui::image` a `Canvas::image`, měnitelné za běhu i z jiného vlákna;
- **`runHeadless`** a **`AppHost`** – tatáž aplikace bez okna nebo se skrytým oknem, krokovaná po
  snímcích, se vstřikováním vstupu (testy).

Základní pravidlo: **běžící úloha nezamkne okno.** Smyčka nikdy nečeká na výpočet; výsledky úloh
doručí `JobManager::pump()` v `IApp::onFrameBegin` a zamykají se jen ovladače podle `hooks::LockInfo`
(`Ui::beginLocked`).

## Závislosti

Grafická vrstva se dělí na tři statické cíle CMake (všechny pod `ITHACA_LIB_WITH_GUI`):

| Cíl CMake | Účel | Grafický / okenní backend (soukromě) | Veřejné závislosti |
|---|---|---|---|
| `ithaca::gui_core` | sdílené multiplatformní jádro widgetů (`view::Ui`, `view::Canvas`), zabudovaných písem, motivů a obrázků s izolovaným stavem na každou instanci | jádro Dear ImGui (bez SDL3, bez OpenGL) | `view`, `hooks`, `core`, `io`, `render_api` |
| `ithaca::gui` | samostatné okno aplikace (`runApp`, `runHeadless`, `AppHost`, systémové dialogy a integrace OS) | nad `ithaca::gui_core` přidává SDL3 (`SDL3::SDL3-static`), Dear ImGui backendy `sdl3` + `opengl3` a `ithaca::render` (OpenGL 3.3) | `gui_core`, `render` (tranzitivně `view`, `hooks`, `core`, `io`, `render_api`) |
| `ithaca::gui_embedded` | vložený pohled `EmbeddedView` do cizího nativního okna pro DAW pluginy (AUv3 / AU / VST3) **bez SDL3 a bez OpenGL** | nad `ithaca::gui_core` používá na macOS **Metal** (`NSView*`, `CAMetalLayer`, `imgui_impl_metal`, překlad s `-fapplication-extension` bezpečný pro App Sandbox / `.appex`) a na Windows **Win32 + Direct3D 11** (`HWND`, `imgui_impl_win32`, `imgui_impl_dx11`, `d3d11` + `dxgi` s WARP fallbackem) | `gui_core` (tranzitivně `view`, `hooks`, `core`, `io`, `render_api` – **ne** `render`) |

- Aplikace ani pluginy nemají Dear ImGui, SDL3, OpenGL, Metal ani Direct3D na vkládací cestě.
  Veřejné hlavičky `gui` nevkládají `imgui.h`, `<SDL3/…>`, OpenGL, Metal ani `<windows.h>` /
  `<d3d11.h>` (hlídá `test_view_public_headers`).
- `gui` **nezná** `tasks`, `process`, `audio` ani `midi`: seznam úloh kreslí z dat `hooks::JobInfo`,
  `pump()` volá aplikace.
- Připojení: samostatná aplikace linkuje `target_link_libraries(moje-aplikace PRIVATE ithaca::gui)`,
  DAW plugin (AUv3 / AU / VST3) linkuje `target_link_libraries(muj-plugin PRIVATE ithaca::gui_embedded)`;
  stránky samy stačí linkovat proti `ithaca::view`.

## Vlákna a real-time

Vše patří **vláknu GUI** (vlákno, které zavolalo `runApp` / `AppHost::open`). Výjimky:

| Volání | Vlákno |
|---|---|
| `Images::postUpdate`, `Images::postRegion` | libovolné, neblokuje (krátký zámek fronty) |
| výsledek systémového dialogu | SDL ho uloží z libovolného vlákna; stránka ho vyzvedne `take()` na vlákně GUI |
| systémové události (klik na notifikaci, výběr v menu ikony, zamčení relace) | OS je hlásí z libovolného vlákna do fronty portu; obsluha `setSystemEventHandler` je dostane vždy na vlákně GUI na začátku snímku |

Pořadí v jednom snímku: události okna → odložené funkce (`defer`) → nahrání čekajících obrázků v
rámci rozpočtu → `IApp::onFrameBegin` → `IApp::draw(ui)` → vykreslení → (snímek okna na žádost) →
prezentace. Nic z toho nečeká na jiné vlákno. Nic není `RT-SAFE`.

Naměřeno na vývojovém stroji (Apple M4 Pro, skryté okno 1280 × 760 bodů, bez čekání na obnovu
obrazovky, `examples/hello-gui`): čas snímku v klidu průměr 0,12 ms (nejdelší 0,9 ms), při běžící
úloze průměr 0,15 ms (nejdelší 0,6 ms).

## Hlavičky

| Hlavička | K čemu je |
|---|---|
| `ithaca/gui/app.h` | `AppSpec`, `AppServices` (včetně čtení a citlivé schránky, ochrany okna proti snímání obrazovky a systémové integrace), `FramePacing`, `AppFactory`, `runApp`, `runHeadless`, `AppHost` (krokování, vstřikování vstupu a systémových událostí, `lastBox`, `captureFrame`, `close`) |
| `ithaca/gui/embedded_view.h` | `NativeViewHandle`, `EmbeddedViewSpec`, `EmbeddedView` – vložený pohled do cizího nativního okna pro DAW pluginy (`ithaca::gui_embedded`: Metal na macOS, Win32 + Direct3D 11 na Windows, bez SDL3 a OpenGL) |
| `ithaca/gui/system.h` | typy systémové integrace (`TrayIcon`, `TrayMenuItem`, `Notification`, `NotificationPrivacy`, `SystemEvent`, `SystemEventKind`, `SystemState`) a port `SystemPort` pro adaptéry OS |
| `ithaca/gui/fake_system_port.h` | `FakeSystemPort` pro testy: zaznamená, co by viděl OS, a vydá podstrčené události, nečinnost a zamčení |
| `ithaca/gui/images.h` | `Images` (rozhraní), `ImageStore` (implementace nad rendererem), `PixelRect`, `UploadReport` |
| `ithaca/gui/theme.h` | `ThemeId` (6 uměleckých palet `N1..M4` + 10 klidných produkčních motivů), `kCalmThemeCount`, `kCalmThemes`, `isCalmTheme`, `calmThemeIndex`, `themeDisplayName`, `setTheme`, `currentTheme`, `isDarkTheme`, `themeKey`, `themeLabel`, `themeFromKey`, `setUiScale`, `uiScale` |
| `ithaca/gui/gui_c.h` | ploché C11 ABI sdílené knihovny `libithaca_gui` (cíl `ithaca::gui_shared`) pro C a Python balíček [`ithaca.gui`](gui_python.md) |

Rozhraní dialogů je ve `view` (`ithaca/view/dialogs.h`), hooky aplikace také (`ithaca/view/app.h`).
Referenční pravdou jsou komentáře v hlavičkách; tato stránka signatury neopisuje.

## Klíčové typy

### Aplikace a okno

`AppSpec` popisuje aplikaci: `app_id` (povinný identifikátor podle `util::isValidAppId` – jméno
souboru konfigurace okna a logu), titulek, velikost, `hidden` (okno existuje, ale není vidět),
`headless` (žádné okno ani grafika), `remember_window`, `config_dir` (přesměrování složky
konfigurace – testy), `theme`.

Aplikace je `view::IApp`; `AppServices&` dostane **továrna** (`AppFactory`) a aplikace si odkaz
uloží. Druhé rozhraní `gui::IApp` se nezavádí.

`runApp` navíc rozumí parametrům pro běh bez obsluhy – platí pro každou aplikaci nad knihovnou:

| Parametr / proměnná | Co dělá |
|---|---|
| `--frames N`, `ITHACA_QUIT_FRAME` | vykreslí N snímků a skončí |
| `--screenshot cesta.png`, `ITHACA_SCREENSHOT` (+ `ITHACA_SCREENSHOT_FRAME`) | uloží snímek okna jako PNG a skončí |
| `--hidden` | okno není vidět (na macOS bez ikony v Docku) |

V těchto režimech se neukládá poloha okna a neotvírá soubor logu.

**Poloha a velikost okna** se ukládá při zavření do společné složky konfigurace jako
`<app_id>.window.json` (`util::configFile`); při startu se použije, jen pokud okno aspoň 100 × 100
bodů leží na některém připojeném displeji. Rozvržení ImGui (`imgui.ini`) se neukládá.

**Zavírání:** křížek okna se zeptá `IApp::allowClose()`; `false` nechá okno otevřené.
`AppServices::requestQuit()` a `IApp::quitRequested()` končí bez dotazu. **Přetažení souborů** na
okno doručí `IApp::onDrop(paths)` na začátku dalšího snímku.

**DPI a měřítko:** rozměry jsou v logických bodech; `AppServices::pixelScale()` je poměr pixelů k
bodům (Retina 2) a písma se rasterizují ve fyzickém rozlišení. **Uživatelské měřítko rozhraní** nastaví
`gui::setUiScale(scale)` (0,5 až 3): násobí velikosti písem rolí, rámečků, mezer a widgetů knihovny;
`Ui::scale()` a `Canvas::scale()` ho vracejí. Souřadnice stránky (`Box`) se nemění – stránka si vlastní
rozměry násobí sama (`padFor(radius, ui.scale())`). Každé nové okno začíná od měřítka 1. Při měřítku
nad 1 se písmo zvětšuje z rastru (mírně měkčí hrany); nový rastr písem je námět na později.

**Další služby okna** (`AppServices`): `setWindowSize(w, h)` (neklesne pod minimum z `AppSpec`),
`setFramePacing({swap_interval, max_fps})` (čekání na obnovu obrazovky a strop snímků za sekundu –
úspora při nečinnosti; smyčka přitom na výpočet nečeká nikdy) a `revealInFileManager(path)` (otevře
složku, ve které položka leží; položku v ní neoznačuje). `renderer()` (od M8) vrací renderer okna
(`render::IRenderer`, při běhu bez okna `MemoryRenderer`) – potřebuje ho `view3d::Viewport`; stránky
aplikací ho nepoužívají.

**Bezpečnostní služby okna** (`AppServices`):
- `clipboardText()` – přečte text ze systémové schránky přes SDL3 (při běhu bez okna z paměťové
  schránky hostitele `AppHost`, takže testy neničí systémovou schránku uživatele).
- `setSensitiveClipboardText(text, clear_after_ms = 30000)` – vloží citlivý text do schránky, na
  macOS a Windows jej označí příznaky proti uložení do správců schránky (`ConcealedType` /
  `TransientType`, `ExcludeClipboardContentFromMonitorProcessing`) a naplánuje v `AppHost` časovač,
  který po uplynutí `clear_after_ms` v rámci `frame()` schránku automaticky vymaže, pokud v ní stále
  leží tentýž text.
- `setScreenCaptureProtected(enabled)` / `isScreenCaptureProtected()` – nativní ochrana okna proti
  snímání obrazovky, screenshotům a screen-recorderům: na Windows volá `SetWindowDisplayAffinity`
  (`WDA_EXCLUDEFROMCAPTURE` / `WDA_NONE`), na macOS nastavuje `NSWindowSharingNone` /
  `NSWindowSharingReadOnly`. V běhu bez okna nebo na X11/Waylandu bez podpory nikdy nespadne, stav
  si zapamatuje a bezpečně vrátí `false`.

### `AppHost` – krokování a testy

`runApp` i `runHeadless` jsou jen smyčka nad `AppHost`: `open(spec, make)` → `frame()` → `close()`.
Signatury: `static Result<std::unique_ptr<AppHost>> AppHost::open(const AppSpec&, const AppFactory&)`
(`AppFactory` = `std::function<std::unique_ptr<view::IApp>(AppServices&)>`), `bool frame()` (`false` =
aplikace končí), `render::RendererStats close()`, `AppServices& services()`.
Test si snímky krokuje sám a vstup vstřikuje (`injectMouseMove`, `injectMouseButton`, `injectKey`,
`injectModifiers`, `injectText`, `injectMouseWheel`, `injectCloseRequest`, `injectDrop`). ImGui zpracuje nejvýš jednu
událost tlačítka za snímek, proto má klik čtyři kroky: pohyb, stisk, puštění, snímek navíc.
`captureFrame()` vrací obrázek naposledy vykresleného snímku kreslený mimo obrazovku (funguje u
skrytého okna); `close()` vrací počítadla rendereru po úklidu – test úniku čeká `textures == 0`.

**Kam kliknout:** `lastBox(id)` vrací obdélník prvku z naposledy dokončeného snímku podle **úplného
id** – stejná cesta jako v `testkit::RecordingUi`: `pushId`, kontejnery (panel, rolování, tabulka,
popup, modal) a id widgetu, např. `"project/table/3/open"`. Stačí i konec cesty (`"open"`), když je
jednoznačný; jinak `nullopt`. Části widgetů mají index: záložky `tabBar` a `stepTabs` `"tabs/2"`,
chipy `"chips/0"`. `Ui::canvas` a `Ui::pointer` se zapisují pod svým id (klávesa klaviatury =
`view::keyBox(*lastBox("keyboard"), 60)`). Stránky si tak obdélníky pro testy nemusí držet samy.
Test `test_gui_last_box`.

Tři úrovně testů stránky, od nejlevnější: `testkit::RecordingUi` (přepis volání, [testkit.md](testkit.md)),
**běh bez okna** nad skutečnými widgety (`AppSpec::headless`, bez SDL a OpenGL, i na stroji bez
displeje) a **skryté okno** se snímkem (`test_gui_window`).

### Vložený pohled (`EmbeddedView`) a izolace více instancí

Rozdělení na `ithaca::gui_core`, `ithaca::gui` a `ithaca::gui_embedded` odděluje sdílené jádro
widgetů od hostitele okna:

- **`ithaca::gui_core`** drží multiplatformní implementaci `view::Ui`, `view::Canvas`, zabudovaných
  písem, motivů a obrázků (`ImageStore`). Každá grafická instance (`AppHost` i `EmbeddedView`)
  vlastní vlastní izolovaný stav kontextu (vlastní `ImGuiContext*`, tabulku písem, motiv, měřítko
  rozhraní a renderer), takže v jednom procesu může souběžně běžet více otevřených oken nebo
  editorů pluginů, aniž by si navzájem přepisovaly motiv, písma či vstup.
- **`ithaca::gui`** nad tím staví samostatné okno aplikace (SDL3 + OpenGL 3.3).
- **`ithaca::gui_embedded`** (`ithaca/gui/embedded_view.h`) hostí tutéž třídu `view::IApp` uvnitř
  nativního okna vlastněného cizí aplikací (typicky DAW hostitel pro AUv3 / AU / VST3) **bez SDL3
  a bez OpenGL**:
  - **macOS:** připojuje nativní podřízený pohled s `CAMetalLayer` do rodičovského `NSView*` a
    kreslí přes **Metal** (`imgui_impl_metal`); překládá se s `-fapplication-extension`, takže je
    bezpečný pro App Sandbox a rozšíření `.appex` (AUv3).
  - **Windows:** vytváří dceřiné okno **`HWND`** uvnitř rodičovského `HWND` a kreslí přes
    **Win32 + Direct3D 11** (`imgui_impl_win32`, `imgui_impl_dx11`, `d3d11` + `dxgi` s automatickým
    WARP fallbackem, když není k dispozici hardwarový adaptér).

Klíčové typy v `ithaca/gui/embedded_view.h`:

- **`NativeViewHandle`** – neprůhledný obal na ukazatel rodičovského nativního pohledu (`void* ptr`,
  metoda `valid()`): na macOS `NSView*` (např. `AUViewController.view` nebo rodičovský pohled VST3),
  na Windows `HWND` (např. `IPlugView::attached`).
- **`EmbeddedViewSpec`** – konfigurace instance: `app_id`, počáteční a minimální logické rozměry
  (`width`, `height`, `min_width`, `min_height`), výchozí `theme` a `ui_scale`, `target_fps` (`> 0`
  automatický časovač / display-link, `<= 0` jen ruční `renderFrame()`), `capture_keyboard_when_idle`
  (`false` propouští klávesy mimo aktivní textové pole zpět do DAW) a volitelný callback
  `on_resize_request(width, height)` pro požadavky z `AppServices::setWindowSize`.
- **`EmbeddedView`** – životní cyklus vložené instance:
  `EmbeddedView::attach(NativeViewHandle, EmbeddedViewSpec, AppFactory)` → `setSize` / `setPixelScale`
  / `setPaused` / `renderFrame` → `detach()` (vrací konečná počítadla `render::RendererStats` pro
  test úniku zdrojů: `textures == 0 && targets == 0`; opakované volání je bezpečné a destruktor
  provede `detach()` automaticky). Pro diagnostiku a testy nabízí také `services()`, `renderer()`,
  `lastFrame()`, `framePixelSize()`, `captureFrame()`, `lastBox(id)` a vstřikování vstupu
  (`injectMouseMove`, `injectMouseButton`, `injectMouseWheel`, `injectKey`, `injectModifiers`,
  `injectText`, `injectDrop`, `injectSystemEvent`).

Ukázka připojení editoru pluginu k rodičovskému nativnímu pohledu (stejná hlavička pro macOS i
Windows, bez závislosti na Metal, Direct3D, SDL3 nebo ImGui):

```cpp
#include <ithaca/gui/embedded_view.h>
#include <ithaca/view/app.h>
#include <ithaca/view/ui.h>

#include <memory>

// Stejna trida view::IApp bezi v samostatnem okne (ithaca::gui) i jako vlozeny editor v DAW
// (ithaca::gui_embedded) bez zavislosti na Metal, Direct3D, SDL3 nebo ImGui.
class PluginEditorApp final : public ithaca::view::IApp {
public:
    explicit PluginEditorApp(ithaca::gui::AppServices& services) : services_(services) {}

    void draw(ithaca::view::Ui& ui) override {
        const ithaca::view::Box card = ui.card("plugin", ui.area().inset(12.f), "PLUGIN");
        ui.place({card.x, card.y, 180.f, 28.f});
        ui.sliderFloat("gain", "Gain", gain_, {0.f, 1.f, 0.5f, "%.2f", false});
        (void)services_;
    }

private:
    ithaca::gui::AppServices& services_;
    float                     gain_ = 0.5f;
};

// Pripojeni k rodicovskemu nativnimu pohledu z hostitele (macOS NSView*, Windows HWND).
static ithaca::Result<std::unique_ptr<ithaca::gui::EmbeddedView>>
attachPluginEditor(void* parent_view, int width, int height) {
    ithaca::gui::EmbeddedViewSpec spec;
    spec.app_id = "ithaca-plugin";
    spec.width = width;
    spec.height = height;
    spec.theme = ithaca::gui::ThemeId::SlateDark;
    spec.target_fps = 60.f;
    spec.capture_keyboard_when_idle = false;  // klavesy mimo textove pole nechat DAW
    return ithaca::gui::EmbeddedView::attach(
        ithaca::gui::NativeViewHandle{parent_view}, spec,
        [](ithaca::gui::AppServices& services) { return std::make_unique<PluginEditorApp>(services); });
}

// Zmena rozmeru, DPI a ciste odpojeni pri zavreni editoru v DAW.
static ithaca::render::RendererStats
resizeAndDetachPluginEditor(std::unique_ptr<ithaca::gui::EmbeddedView>& view,
                            int width, int height, float pixel_scale) {
    view->setPixelScale(pixel_scale);
    view->setSize(width, height);
    view->renderFrame();
    const ithaca::render::RendererStats stats = view->detach();
    view.reset();
    return stats;
}
```

### Texty knihovny a překlad

Knihovna nemá vlastní tabulku překladů – tu registruje aplikace (`util::i18n::add`). Texty, které
vypisuje sama knihovna (seznam a odznak úloh, stavy úloh a služby, ovládání služby, prohlížeč složek,
vypínač panelu parametrů a názvy všech deseti klidných produkčních motivů), mají v `gui/texts.h`
výchozí české překlady: `AppHost::open` je zaregistruje přes `i18n::addDefault`, takže **překlad
aplikace má vždy přednost** (i když ho zaregistrovala dřív). `gui::libraryTextKeys()` vrací seznam
klíčů. Formátovací řetězce se překládají přes `Ui::translate` před dosazením čísel („%d running“ →
„běží %d“). Test `test_gui_status_texts`.

### Motivy a písma

Šest uměleckých motivů převzatých z `ithaca-legacy` beze změny barev (`N1` Nocturno – tmavý, výchozí,
`M1` Lekníny, `S1` Port-Marly, `M2` Východ slunce, `M3` Vlčí máky, `M4` Stoh obilí) na indexech `0..5`
doplňuje **deset klidných produkčních motivů** (5 tmavých a 5 světlých):

- `NocturnoDark` (`"nocturno_dark"`) a `NocturnoLight` (`"nocturno_light"`),
- `TerracottaDark` (`"terracotta_dark"`) a `TerracottaLight` (`"terracotta_light"`),
- `NiceDayDark` (`"niceday_dark"`) a `NiceDayLight` (`"niceday_light"`),
- `SlateDark` (`"slate_dark"`) a `SlateLight` (`"slate_light"`),
- `AutumnDark` (`"autumn_dark"`) a `AutumnLight` (`"autumn_light"`) – indexy 14 a 15, přidané na konec.

Pro přepínače motivů v aplikacích nabízí `ithaca/gui/theme.h` přímo kanonický seznam a lokalizaci:

- `kCalmThemeCount` (`10`) a `kCalmThemes` (`std::array<ThemeId, 10>`) – deset klidných motivů v
  kanonickém pořadí pro přepínač rozhraní,
- `constexpr bool isCalmTheme(ThemeId id) noexcept` – `true`, pokud motiv patří do `kCalmThemes`,
- `constexpr int calmThemeIndex(ThemeId id) noexcept` – index `0..9` v `kCalmThemes`, nebo `-1` pro
  umělecké motivy `N1..M4`,
- `const char* themeDisplayName(ThemeId id)` – lokalizovaný název přes `util::i18n::tr` (anglický
  klíč + výchozí český překlad z `gui::addLibraryTranslations()`, např. `"Nocturno Dark"` →
  `"Nocturno tmavý"`, `"Autumn Light"` → `"Podzim světlý"`; pro `N1..M4` vrací `themeLabel(id)`).

```cpp
#include <ithaca/gui/texts.h>
#include <ithaca/gui/theme.h>
#include <ithaca/util/i18n.h>

static void listCalmThemes() {
    ithaca::gui::addLibraryTranslations();
    ithaca::util::i18n::setLang(ithaca::util::i18n::Lang::Cz);
    for (const ithaca::gui::ThemeId id : ithaca::gui::kCalmThemes) {
        const char* name = ithaca::gui::themeDisplayName(id);
        const int index = ithaca::gui::calmThemeIndex(id);
        (void)name;
        (void)index;
    }
}
```

**Závazný invariant produkčních světlých motivů (`*Light`):** žádný kanál R, G, B povrchu, pozadí ani
žádné role barvy nesmí překročit `0xEE` (**0 výskytů čisté `#FFFFFF`**, strop jasu `#EEEEEE` proti
oslnění očí; hlídá `test_gui_dialogs_theme`). Stránka motiv nezná – jmenuje role (`view::Ink`,
`view::Font`). Písma Inter, JetBrains Mono a Barlow Condensed jsou zabudovaná v binárce (při překladu
je převádí nástroj ImGui `binary_to_compressed_c`); za běhu není potřeba žádný soubor.

| Role `view::Font` | Písmo | Velikost [body] |
|---|---|---|
| `Label` | Inter Medium, prostrkané | 11 |
| `Small` | Inter Medium | 12 |
| `Body` | Inter Regular (řez `Medium` / `Bold` = Inter Medium) | 15 |
| `Mono` | JetBrains Mono | 13 |
| `Title` | Inter Medium | 16 |
| `Number` / `Big` | Inter Light | 28 / 34 |
| `Brand` | Barlow Condensed Bold, prostrkané | 40 |

`FontSpec::scale` a `size_px` mění velikost libovolně (text se kreslí přímo, ne přes styl ImGui).

### Obrázky – `Images`

`load(path)` (PNG, JPG přes `io`), `create(image)`, `update(id, image)`, `release(id)`, `size(id)`,
`version(id)`. Aplikace drží jen `view::ImageId`; totéž číslo půjde do 2D (`Ui::image`,
`Canvas::image`) i do 3D viewportu, takže jedna aktualizace se projeví všude.

**Aktualizace z jiného vlákna:** `postUpdate(id, shared_ptr<const io::Image>)` a
`postRegion(id, rect, part)` data jen odevzdají (bez kopie). Vlákno GUI je nahraje na začátku snímku
v rámci rozpočtu (`setUploadBudget`, výchozí 8 MB a 4 ms na snímek):

- novější celá aktualizace ruší všechny starší čekající pro tentýž obrázek;
- oblasti se nahrávají v pořadí, bez slučování;
- velká celá aktualizace stejného rozměru jde **po vodorovných pruzích přes více snímků** (4096 ×
  4096 RGBA = 64 MB se při 8 MB na snímek rozloží do osmi snímků) a `version` vzroste až po posledním;
- změna rozměru nebo formátu se nahraje najednou;
- každý snímek se nahraje aspoň jeden pruh; do nahrání se kreslí předchozí obsah.

Logiku fronty testuje `test_gui_images` bez okna proti `testkit::FakeRenderer`.

**Pro vrstvy nad rendererem** (od M8, používá `view3d`): `wrapTexture(texture)` zpřístupní cizí texturu
rendereru (např. texturu cíle kreslení) jako `view::ImageId` – obrázek ji nevlastní (`release` ji
nezruší, `update` / `postUpdate` ji nemění a hlásí `NotFound`), `size` čte rozměr vždy znovu z rendereru;
`textureOf(id)` vrátí `render::TextureId` za obrázkem (textura sítě ve 3D).

### Dialogy

`AppServices::dialogs()` vrací `view::Dialogs`: `openFile`, `openFolder`, `saveFile` vrátí číslo a
neblokují; `take(id, paths)` vrátí `true` právě jednou, až uživatel dialog zavře.

**Zvolená cesta: systémové dialogy přes SDL3** (`SDL_ShowOpenFileDialog` …), ne vlastní prohlížeč nad
`view::Ui`. Důvody: uživatel dostane dialog, který zná (oblíbené složky, hledání, síťové disky),
knihovna nenese vlastní procházení disku ani oprávnění, a SDL už dialogy obsahuje (`SDL_DIALOG=ON`).
Vlastní prohlížeč složek uvnitř okna (`Ui::folderBrowser`, pro projekty s odznaky a náhledy) je jiný
widget (viz níže). Bez okna (`headless`) dialog otevřít nejde a vrací se `0`.

### Systémová integrace – ikona, notifikace, události okna a relace OS, nečinnost

Aplikace nevolá SDL ani API OS. Vše jde přes `AppServices` (hlavička `ithaca/gui/app.h`, typy
v `ithaca/gui/system.h`); každá metoda má výchozí implementaci „nepodporováno“, takže cizí
implementace `AppServices` se nerozbije.

**Pojmy.**
- *Oznamovací oblast*: místo pro ikony běžících aplikací. Na macOS je to pravá část lišty nabídek,
  na Windows oblast oznámení na hlavním panelu (u hodin).
- *Relace OS*: přihlášení uživatele do systému. *Zamčení relace* je stav, kdy uživatel zamkl
  obrazovku (Ctrl+Cmd+Q, Win+L) a systém čeká na heslo.
- *Nečinnost*: doba od posledního pohybu myši nebo stisku klávesy v celém systému, ne jen v okně.
- *Port*: rozhraní `SystemPort`, za kterým stojí adaptér OS. Testy za něj dosadí `FakeSystemPort`.

| Metoda `AppServices` | Co dělá | Chyba |
|---|---|---|
| `Status setTrayIcon(const TrayIcon&)` | ukáže nebo změní ikonu s popiskem a menu. Kliknutí na ikonu menu otevře, výběr položky přijde jako událost `TrayItemSelected` s `TrayMenuItem::id` | `InvalidArgument` (obrázek není RGBA8 16–256 bodů na stranu, popisek nad 127 bajtů, víc než 32 položek, položka, která není oddělovač, bez `id` nebo `label`, zdvojené `id`), `Unsupported`, `Device` |
| `void removeTrayIcon()` | odebere ikonu; bez ikony nic nedělá | – |
| `Status showNotification(const Notification&)` | ukáže lokální notifikaci. Text nejdřív skryje podle `privacy` (tabulka níže), teprve potom ho předá OS. Klik na notifikaci okno ukáže, obnoví z minimalizace, vyzvedne a pošle `NotificationClicked` s `Notification::id` | `InvalidArgument` (`id` nad 128 B, titulek nad 256 B nebo text nad 2048 B po skrytí, prázdný titulek i po náhradě), `Unsupported`, `Device` |
| `void setSystemEventHandler(SystemEventHandler)` | nastaví obsluhu `void(const SystemEvent&)`. Nová obsluha nahradí starou, prázdná funkce ji zruší. Bez obsluhy se události zahodí, stav (`systemState`) se ale promítne dál | – |
| `SystemState systemState() const` | okamžitý stav: `window_focused`, `window_minimized`, `window_visible`, `session_locked` (`std::optional<bool>`) | – |
| `std::optional<uint64_t> userIdleMilliseconds() const` | nečinnost v milisekundách; `nullopt` = systém ji nehlásí | – |
| `void setWindowVisible(bool)` | skryje okno (např. zavření do oznamovací oblasti) nebo ho ukáže, obnoví a vyzvedne. Smyčka snímků běží dál i se skrytým oknem | – |

Typy (`ithaca/gui/system.h`, jmenný prostor `ithaca::gui`):

| Typ | Pole (v pořadí deklarace) |
|---|---|
| `TrayMenuItem` | `std::string id`, `std::string label`, `bool enabled = true`, `bool checked = false`, `bool separator = false`. Oddělovač je položka se `separator = true`; `id` a `label` se u něj ignorují (např. `{"", "", true, false, true}`) |
| `TrayIcon` | `io::Image icon` (RGBA8), `std::string tooltip`, `std::vector<TrayMenuItem> menu` |
| `Notification` | `std::string id`, `title`, `body`, `NotificationPrivacy privacy = Full`, `std::string generic_title`, `generic_body` |
| `SystemNotification` | `std::string id`, `title`, `body` – to, co po skrytí dostane port (a `FakeSystemPort::notifications`) |
| `SystemEvent` | `SystemEventKind kind`, `std::string id` |
| `SystemState` | `bool window_focused`, `bool window_minimized`, `bool window_visible`, `std::optional<bool> session_locked` |

`SystemEventKind`: `WindowFocusGained`, `WindowFocusLost`, `WindowMinimized`, `WindowRestored` (jen
návrat z minimalizace, ne zmenšení z maximalizace), `SessionLocked`, `SessionUnlocked`,
`TrayItemSelected`, `NotificationClicked`. Pole `SystemEvent::id` je vyplněné jen u posledních
dvou. Pořadí v jednom snímku: nejdřív události okna (SDL) a vstřiknuté události, pak události portu.

**Úroveň soukromí notifikace** (`NotificationPrivacy`) nastavuje volající u každé notifikace. Knihovna
ji uplatní nad portem, takže skrytý text se k OS (ani k `FakeSystemPort`) vůbec nedostane:

| Úroveň | Titulek, který vidí OS | Text, který vidí OS |
|---|---|---|
| `Full` (výchozí) | `title` | `body` |
| `TitleOnly` | `title` | `generic_body` (prázdné = bez textu) |
| `Generic` | `generic_title` (prázdné = `AppSpec::title`) | `generic_body` |
| neznámá hodnota | jako `Generic` | jako `Generic` |

Prázdný titulek se vždy nahradí `AppSpec::title`. Do logu jde jen číslo úrovně a výsledek, nikdy
titulek, text ani `id`. Notifikace se stejným `id` nahradí starší (macOS; Windows ukazuje vždy jen
jednu bublinu).

**Zamčení relace a nečinnost** slouží zámku aplikace: při `SessionLocked` aplikaci zamknout, při
nečinnosti delší než limit také. `session_locked == nullopt` a `userIdleMilliseconds() == nullopt`
znamenají „systém to nehlásí“, ne „odemčeno“ nebo „aktivní“. Zámek pak musí počítat nečinnost sám
z vlastního vstupu (např. čas posledního snímku, ve kterém `view::Input` hlásil myš nebo klávesu),
nebo selhat bezpečně (zamknout). Doporučené pravidlo knihovny je zamknout (ukázka níže to tak dělá). Na začátku běhu adaptéry hlásí relaci jako odemčenou, protože
aplikaci spustil přihlášený uživatel. Odemčení aplikace (PIN, heslo) knihovna neřeší; je to věc
aplikace a na stavu relace OS nezávisí.

**Platformy.** Výběr portu při `AppHost::open`: je-li vyplněné `AppSpec::system_port`
(`std::shared_ptr<SystemPort>`), použije se vždy, i při běhu bez okna (`headless = true`). Jinak
dostane adaptér OS jen viditelné okno; skryté okno (`AppSpec::hidden`) a běh bez okna dostanou
prázdný port, aby testy nic neukazovaly ani se neptaly na oprávnění.

| | macOS | Windows | Linux a ostatní, skryté okno, běh bez okna |
|---|---|---|---|
| ikona | `NSStatusItem` v liště nabídek | `Shell_NotifyIcon` | `Unsupported` |
| notifikace | `UNUserNotificationCenter`; jen v balíčku `.app` s identifikátorem, jinak `Unsupported`. Při první notifikaci se systém zeptá na oprávnění; zamítnutí jde jen do logu (OS notifikace zahodí, volání vrátí `Ok`) | bublina `NIF_INFO`, Windows 10+ ji ukáže jako toast. Bez ikony aplikace si ji knihovna na dobu bubliny přidá. Klik v Centru akcí po zmizení bubliny se nehlásí | `Unsupported` |
| zamčení relace | `com.apple.screenIsLocked` / `screenIsUnlocked` | `WTS_SESSION_LOCK` / `UNLOCK` (bez registrace WTS `nullopt`) | `nullopt` |
| nečinnost | `CGEventSourceSecondsSinceLastEventType` | `GetLastInputInfo` | `nullopt` |
| fokus, minimalizace | události okna SDL | události okna SDL | bez okna jen vstřiknuté |

Testy: `FakeSystemPort` (`ithaca/gui/fake_system_port.h`, výchozí konstruktor, vytváří se
`std::make_shared`) zaznamená `std::optional<TrayIcon> tray`, `int tray_shows` a
`std::vector<SystemNotification> notifications` (to, co by viděl OS). Vrátí podstrčené
`Status tray_result`, `Status notification_result`, `std::optional<uint64_t> idle_ms` (výchozí
`nullopt`) a `std::optional<bool> locked` (výchozí `false`) a `std::vector<SystemEvent> pending` (události, které vydá
další snímek: `port->pending.push_back({SystemEventKind::TrayItemSelected, "open"})`). `setLocked(bool)` změní zamčení a přidá událost, `pending` vydá další
události. `AppHost::injectSystemEvent(event)` doručí událost v dalším snímku i bez portu.

Ukázka (stejný kód přeloží a spustí test `test_gui_system`; hostitele otevírá `AppHost::open`
z oddílu výše, logovací makra `LOG_WARN` a funkce `errorText` jsou z `ithaca/log/log.h` a
`ithaca/core/result.h`, viz [log.md](log.md) a [core.md](core.md); ikonu `io::Image` dodá např.
`io::loadImage(vfs, cesta)` nebo `io::decodeImage(data, size)` z [io.md](io.md)):

```cpp
#include <ithaca/gui/app.h>
#include <ithaca/log/log.h>
#include <ithaca/view/app.h>
#include <ithaca/view/ui.h>

// Aplikace s ikonou v oznamovaci oblasti, zavrenim do ikony a zamkem pri zamceni relace OS nebo
// po minute necinnosti.
class TrayApp final : public ithaca::view::IApp {
public:
    explicit TrayApp(ithaca::gui::AppServices& services, ithaca::io::Image icon) : services_(services) {
        ithaca::gui::TrayIcon tray;
        tray.icon = std::move(icon);                   // RGBA8, 16..256 bodu
        tray.tooltip = "Ukazka";
        tray.menu = {{"show", "Otevrit"}, {"", "", true, false, true}, {"quit", "Konec"}};
        const ithaca::Status shown = services_.setTrayIcon(tray);
        // Bez ikony (Linux, beh bez okna) se okno pri zavreni neskryva, ale zavre.
        tray_available_ = shown.ok();
        if (!shown.ok()) LOG_WARN("app", "no tray icon: %s", ithaca::errorText(shown).c_str());
        services_.setSystemEventHandler([this](const ithaca::gui::SystemEvent& event) { onSystemEvent(event); });
    }

    bool allowClose() override {
        if (!tray_available_) return true;
        services_.setWindowVisible(false);             // zavreni = jen skryti do ikony
        return false;
    }
    bool quitRequested() const override { return quit_; }
    bool locked() const { return locked_; }

    void onFrameBegin(const ithaca::view::FrameInfo&) override {
        const std::optional<uint64_t> idle = services_.userIdleMilliseconds();
        // nullopt = system necinnost nehlasi: zamknout bezpecne (fail-closed).
        if (!idle || *idle >= 60000) locked_ = true;
    }
    void draw(ithaca::view::Ui& ui) override { ui.text(locked_ ? "Zamceno" : "Odemceno"); }

    // Notifikace bez obsahu zpravy: OS uvidi jen obecny titulek a text.
    void notifyNewMessage(const std::string& sender, const std::string& text) {
        ithaca::gui::Notification n;
        n.id = "message";
        n.title = sender;
        n.body = text;
        n.privacy = ithaca::gui::NotificationPrivacy::Generic;
        n.generic_title = "Nova zprava";
        n.generic_body = "Otevrete aplikaci";
        const ithaca::Status shown = services_.showNotification(n);
        if (!shown.ok()) LOG_WARN("app", "notification not shown: %s", ithaca::errorText(shown).c_str());
    }

private:
    void onSystemEvent(const ithaca::gui::SystemEvent& event) {
        using Kind = ithaca::gui::SystemEventKind;
        if (event.kind == Kind::SessionLocked) locked_ = true;
        if (event.kind == Kind::TrayItemSelected && event.id == "show") services_.setWindowVisible(true);
        if (event.kind == Kind::TrayItemSelected && event.id == "quit") quit_ = true;
        // NotificationClicked: okno uz ukazala knihovna; tady by se otevrela konverzace event.id.
    }

    ithaca::gui::AppServices& services_;
    bool tray_available_ = false;
    bool locked_ = false;
    bool quit_ = false;
};
```

### Vstup

`view::Input` (stav celého okna) se plní jednou za snímek: myš, kolečko, modifikátory (fyzické
`ModShift/ModCtrl/ModAlt/ModSuper` a logický `ModPrimary` = Cmd na macOS, Ctrl jinde; prohození
Cmd/Ctrl, které ImGui na macOS dělá, `gui` vrací zpět – viz `view.md`), klávesy (`keyPressed`, `keyDown`, `keyReleased`, `shortcut`),
`text_input_active`. `view::Pointer` (`Ui::pointer`, `Canvas::pointer`) dává stav vůči jedné
oblasti: levé, pravé i prostřední tlačítko, tah s prahem, `clicked` jen bez tahu, kolečko. Oblast
ukazatele smí být překryta později kreslenými widgety (tlačítko přes viewport) – ty pak mají přednost;
`hovered` přitom platí už v prvním snímku po příjezdu myši.

### Jak se chovají widgety doplněné v M7

Implementováno je všech 115 funkcí `Ui` a 40 funkcí `Canvas`; každá má test přes vstřiknutý vstup
(`test_gui_widgets`) nebo kontrolu pixelů snímku okna (`test_gui_window`).

| Widget | Na co si dát pozor |
|---|---|
| `openPopup` / `beginPopup` / `menuItem` | `openPopup(id)` a `beginPopup(id)` se volají na stejné úrovni `pushId`. Popup se otevře u myši; bez myši v okně (otevření z kódu) pod widgetem, který ho otevřel |
| `beginModal` / `endModal` | stejné `id` otevírá `openPopup`; nadpis se překládá a identitu nemění. Modal se sám nezavírá: `closePopup()` uvnitř, nebo **hned po `endModal()`** (reakce na Enter / Esc jedním voláním). Ve víceřádkovém poli Enter nepotvrzuje |
| `splitter` | vrací posun myši v tomto snímku; váhu stop si mění stránka |
| `stepTabs` | kroužek s číslem nebo ikonou stavu (hotovo, chyba, zámek), běžící krok pulzuje; `Blocked` nejde vybrat a tooltip řekne proč |
| `sliderFloat`, `sliderInt`, `paramSlider` | jedno vlastní jádro: výplň po hodnotu, číslo uprostřed (jezdec ho nepřekrývá); se **Shift jemný krok** (desetina posunu myši), dvojklik = výchozí (`paramSlider`), pravý klik `secondary_clicked`, `edited` po puštění |
| `listClip` | zabere místo pro všechny řádky, vrátí viditelné a další widgety začínající nový řádek staví přesně po `row_height`. Seznam má být posledním obsahem své rolovací oblasti (kontrakt nemá „konec seznamu“) |
| `logView` | kreslí jen viditelné řádky; drží se konce, dokud uživatel neodroluje |
| `folderBrowser` | výpis složky se čte z disku při změně složky a pak nejvýš jednou za 2 s (ne každý snímek), `describe` se volá při čtení. Dvojklik na obyčejnou složku do ní vstoupí; dvojklik na položku s odznakem, Enter nebo tlačítko Choose potvrdí. Skryté položky (tečka) se neukazují |
| `imageStyled` | nová funkce kontraktu: průhlednost, výřez zdroje (`src_uv`) a zaoblení; `image` zůstává |
| `iconButton`, `ButtonStyle::icon` | 12 ikon knihovny kreslených čarami (bez textury) |
| `Canvas` | kreslení se **ořezává na `area()`** a na `pushClip`; ořez platí jen po dobu jednoho kreslicího volání, takže nezasáhne widgety kreslené později. `imageTiled` kreslí dlaždice jednotlivě, `grain` a `paper` používají textury štětce vytvořené při prvním použití |

### Windows a křížový překlad

Windows větev `gui` (samostatné okno `ithaca::gui`, sdílené jádro `ithaca::gui_core` i vložený
pohled `ithaca::gui_embedded` nad Win32 + Direct3D 11) podporuje tři cesty sestavení a ověření:

- **Křížový překlad z macOS (MinGW-w64):** `./ithaca-lib-run.sh cross-windows` konfiguruje a
  překládá `x86_64` cíle Windows pomocí toolchainu `cmake/toolchains/mingw-w64-x86_64.cmake`, takže
  lze lokálně na macOS průběžně ověřovat přeložitelnost Windows backendů (`gui_core`,
  `gui_embedded` nad Win32 + D3D11, `gui` nad SDL3 + OpenGL/glad i systémové integrace).
- **Přenosné generování písem (`cmake/RunFontEmbed.cmake`):** převod TTF písem nástrojem
  `binary_to_compressed_c` neprobíhá přes shellové přesměrování `>`, ale přes přenosný CMake skript
  `cmake/RunFontEmbed.cmake`, který funguje konzistentně na macOS, Windows (MSVC/MinGW) i při
  `CMAKE_CROSSCOMPILING` (použití hostitelského nástroje při křížovém překladu).
- **Automatický MSVC GUI build v CI:** GitHub Actions na runneru `windows-latest` průběžně
  překládá GUI cíle v MSVC (včetně `ithaca::gui_core`, `ithaca::gui` a `ithaca::gui_embedded` s
  Direct3D 11 WARP fallbackem) a spouští testy, které nevyžadují fyzický monitor.

Co nadále vyžaduje ověření na reálném desktopu Windows s fyzickým displejem a ovladači GPU:

- kontext OpenGL 3.3 core přes SDL (WGL) na reálných ovladačích Intel/AMD/NVIDIA ([render.md](render.md));
- měřítko HighDPI u samostatného okna: na Windows jsou souřadnice okna v pixelech, takže při
  měřítku displeje 150 % může být potřeba sladit `setUiScale` s `SDL_GetWindowDisplayScale` (u
  `EmbeddedView` předává poměr DPI přímo hostitel přes `setPixelScale`);
- interaktivní systémové dialogy a přetažení souborů s cestami mimo ASCII;
- interaktivní chování adaptéru systémové integrace (`src/gui/system_windows.cpp`): ikona a menu v
  oznamovací oblasti, bublina a klik na ni, `WTS_SESSION_LOCK` a obnova ikony po restartu
  Průzkumníka (`TaskbarCreated`).

## Chyby

| Situace | Kód / chování |
|---|---|
| neplatné `app_id`, nekladná velikost okna, prázdná továrna | `InvalidArgument` z `AppHost::open` nebo `EmbeddedView::attach` (u `attach` také neplatný `NativeViewHandle`) |
| okno nejde otevřít (stroj bez displeje) nebo platforma nemá embedded backend | `Unsupported`; `runApp` vrátí kód 2 |
| kontext grafiky nebo backend se nespustil (OpenGL, Metal, Direct3D 11) | `Device`; `runApp` vrátí kód 1 |
| továrna vrátila `nullptr` | `Internal` |
| `captureFrame` / `openUrl` bez okna nebo nepodporováno | `Unsupported` |
| `captureFrame` před prvním snímkem nebo po `detach()` | `InvalidArgument` |
| `Images::update` s neznámým číslem | `NotFound` |
| vadná aktualizace ve frontě (neznámý obrázek, neplatná data, oblast mimo obrázek) | zahodí se, varování v logu |
| snímek okna nejde uložit | chyba v logu (`requestScreenshot` je žádost, výsledek nevrací) |
| poloha okna nejde načíst nebo uložit | varování v logu, okno se otevře ve výchozí poloze |
| `revealInFileManager`: cesta neexistuje / běh bez okna | `NotFound` / `Unsupported` |
| `setTrayIcon`, `showNotification`: neplatný vstup / systém nebo port to neumí / OS odmítl | `InvalidArgument` / `Unsupported` / `Device`; varování v logu bez textu notifikace |
| `userIdleMilliseconds`, `SystemState::session_locked`: systém nehlásí | `nullopt` |

## Příklad

Stejný kód se překládá a spouští jako test `test_gui_example` (`tests/gui/example_gui.cpp`).

```cpp
#include <ithaca/gui/app.h>
#include <ithaca/io/image.h>
#include <ithaca/view/app.h>
#include <ithaca/view/ui.h>

#include <memory>
#include <string>

using namespace ithaca;

// Aplikace = hooky view::IApp. Nevola ImGui, SDL ani OpenGL; okno a smycku dodava knihovna.
class CounterApp final : public view::IApp {
public:
    explicit CounterApp(gui::AppServices& services) : services_(services) {
        // Obrazek pro Ui::image; za behu ho smi menit i jine vlakno (Images::postUpdate).
        const Result<view::ImageId> created = services_.images().create(io::makeImage(64, 64, io::PixelFormat::Rgba8));
        if (created.ok()) preview_ = created.value();
    }

    // Jednou za snimek pred kreslenim: sem patri JobManager::pump() a prevzeti stavu sluzeb.
    void onFrameBegin(const view::FrameInfo& frame) override { frames_ = frame.index; }

    void draw(view::Ui& ui) override {
        using namespace ithaca::view;
        const Box card = ui.card("counter", ui.area().inset(16.f), "COUNTER");
        ui.place({card.x, card.y, 160.f, 32.f});
        if (ui.button("add", "Add").clicked) ++count_;                 // reakce hned, v tomto snimku
        ui.place({card.x, card.y + 44.f, 160.f, 32.f});
        if (ui.button("quit", "Quit").clicked) services_.requestQuit();
        ui.place({card.x + 180.f, card.y + 6.f, 200.f, 20.f});
        ui.text(format("%d clicks, frame %llu", count_, static_cast<unsigned long long>(frames_)).c_str());
        ui.image(preview_, {card.x, card.y + 96.f, 64.f, 64.f});
    }

    bool allowClose() override { return count_ == 0; }                // neulozena prace = okno se nezavre
    int count() const { return count_; }

private:
    gui::AppServices& services_;
    view::ImageId     preview_;
    int               count_ = 0;
    uint64_t          frames_ = 0;
};

// Skutecny program:
//   int main(int argc, char** argv) {
//       gui::AppSpec spec;
//       spec.app_id = "counter";                 // jmeno souboru konfigurace okna a logu
//       spec.title = "Counter";
//       return gui::runApp(spec, [](gui::AppServices& services) { return std::make_unique<CounterApp>(services); }, argc, argv);
//   }
//
// Tataz aplikace bez okna (test): 3 snimky nad skutecnymi widgety, bez SDL a OpenGL.
static Status runCounterHeadless(const gui::AppSpec& spec) {
    return gui::runHeadless(spec, [](gui::AppServices& services) { return std::make_unique<CounterApp>(services); }, 3);
}
```

Úplná ukázka s úlohou na pozadí a obrázkem měněným z pracovního vlákna: `examples/hello-gui`
(`hello-gui --hidden --frames 60 --autostart 2 --open-menu 40 --screenshot logs/hello-gui-m7.png`) –
ukazuje i záložky kroků, log, dlouhý seznam a nabídku v popupu.

## Hooky

Jediné místo, kde knihovna volá aplikaci, je `view::IApp`:

| Hook | Kdy | Co sem patří |
|---|---|---|
| továrna `AppFactory(AppServices&)` | jednou, když je okno připravené | vytvoření aplikace, načtení obrázků, uložení odkazu na služby |
| `onFrameBegin(frame)` | každý snímek před kreslením | `JobManager::pump()`, převzetí nových verzí stavu služeb |
| `draw(ui)` | každý snímek | celý snímek přes `view::Ui`; nesmí blokovat |
| `onDrop(paths)` | po přetažení souborů na okno | převzetí cest (UTF-8) |
| `allowClose()` | uživatel zavírá okno | `false` = neuložená práce, okno zůstane |
| `quitRequested()` | každý snímek | `true` = aplikace chce skončit |
| `onShutdown()` | jednou před úklidem | zastavení úloh a služeb (zde smí aplikace čekat) |

Opačným směrem: `AppServices` (titulek, konec, URL, správce souborů, schránka, dialogy, obrázky,
`defer`, snímek okna, velikost okna, tempo snímků a měřítko). Stránky mluví s aplikací přes hook vrstvu ([hooks.md](hooks.md)),
ne přes `gui`.

Testy: `test_gui_images`, `test_gui_dialogs_theme`, `test_gui_headless`, `test_gui_widgets`,
`test_gui_example`, `test_gui_c_api`, `test_gui_python` (bez okna), `test_gui_window` (skryté okno; bez displeje se přeskočí kódem 77), `test_gui_hello_app`
(ukázka se skrytým oknem a úlohou na pozadí).

### Ploché C11 ABI (`libithaca_gui`) a Python balíček `ithaca.gui`

Cíl CMake `ithaca::gui_shared` (`ithaca_gui_shared`, stavěný při `ITHACA_LIB_WITH_GUI=ON`) vytváří v
`<build>/gui/` sdílenou knihovnu `libithaca_gui.dylib` / `libithaca_gui.so` / `ithaca_gui.dll`, která
exportuje výhradně funkce `ithaca_gui_*` z čisté C11 hlavičky `include/ithaca/gui/gui_c.h`
(`/* ITHACA-GUI-CDEF-BEGIN */` .. `/* ITHACA-GUI-CDEF-END */`).

Nad ní stojí jednoduchý Python balíček `python/ithaca/gui` (`from ithaca import gui`): spuštění okna
`gui.run_app(draw, ...)`, bezokenní i okenní krokování `gui.AppHost(draw, headless=True)` s metodami
`host.click(...)` a `host.type_text(...)`, i přímý generátor QR matic `gui.encode_qr(text)`. Úplná
příručka: [`gui_python.md`](gui_python.md).
