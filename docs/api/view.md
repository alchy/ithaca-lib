# `ithaca::view` – kontrakt kreslení a ovládání

Cíl CMake `ithaca::view` (hlavičkový, staví se vždy – i s `ITHACA_LIB_WITH_GUI=OFF`). Stav: **milník
M3, kontrakt je pracovní.** Zmrazí se až po bráně M3b (zkušební přepis skutečné stránky legacy a
panelu editoru, [guides/m3b-trial-port.md](../guides/m3b-trial-port.md)).

## Účel

Aplikace **nesmějí volat ImGui, SDL ani OpenGL**. Stránky kreslí jen přes dvě rozhraní:

- **`view::Ui`** – ovládací prvky v okamžitém režimu (tlačítka, posuvníky, tabulky, panely, dialogy),
- **`view::Canvas`** – vlastní kreslení (grafy, časová osa, překryvy přes fotku, pás kláves).

Vrstva `view` jsou čisté hlavičky bez třetích stran: stránka i modul se proti nim přeloží a otestují
**bez okna** (`testkit::RecordingUi`, `ProbeCanvas`). Skutečnou implementaci nad ImGui dodá vrstva
`gui` (milníky M6–M7). Úniková cesta k ImGui záměrně není: chybí-li widget, zapíše se požadavek do
orchestrátoru (`api-items`, úsek `lib`) a doplní se do kontraktu.

Jak napsat stránku a otestovat ji bez okna: [guides/writing-a-page.md](../guides/writing-a-page.md).

## Závislosti

- Jen `hooks` (`IParamSet`, `JobInfo`, `LockInfo`, `ServiceStatus` pro hotové celky) a `core/result.h`
  (čistě hodnotový `Result<QrMatrix>` / `Status` pro kodér QR kódů v `view/qr_code.h`). Žádné `io`,
  `log` ani `util` – hlavní rozhraní `Ui` a `Canvas` chybové kódy nevracejí.
- Žádné třetí strany. Test `test_view_public_headers` hlídá, že hlavičky `view`, `hooks` a `testkit`
  nevkládají `imgui`, `SDL`, OpenGL ani jiný cizí kód.
- Připojení: `target_link_libraries(moje-stranky PRIVATE ithaca::view)`, vkládání
  `#include <ithaca/view/ui.h>`.

## Vlákna a real-time

Vše ve `view` patří **vláknu GUI** a volá se jednou za snímek. Nic není `RT-SAFE` kromě čisté
geometrie (`Vec`, `Box`, `padFor`). Stránka nesmí v `draw` blokovat ani čekat na jiné vlákno: čte
poslední stav z hook vrstvy a posílá příkazy ([hooks.md](hooks.md)). Odkaz na `Canvas` z `Ui::canvas`
platí do konce snímku.

## Hlavičky

| Hlavička | K čemu je |
|---|---|
| `ithaca/view/geometry.h` | `Vec`, `Box { x, y, w, h }` (jediný typ obdélníku), `ImageId` |
| `ithaca/view/spacing.h` | typografická rezerva `padFor(radius, scale)` |
| `ithaca/view/style.h` | role barev `Ink`, barva z dat `Rgba` / `Paint::data`, role písem `Font`, `FontSpec` (velikost, řez), `Align`, `Corners`, `Direction`, `CursorShape`, `Icon` |
| `ithaca/view/input.h` | `Key` (včetně `KeypadEnter`), `Mod`, `Shortcut`, `Input`, `Pointer`, `FrameInfo` |
| `ithaca/view/grid.h` | mřížka: `px`, `fr`, `resolve`, `Layout`, `takeTop/Bottom/Left/Right`, `Flow`, `NamedLayout` |
| `ithaca/view/format.h` | `format` (printf do `std::string`), `fitText`, `utf8DropLast` |
| `ithaca/view/canvas.h` | `Canvas`, `CanvasLayer` |
| `ithaca/view/ui.h` | `Ui`, `Response`, `Metrics` a struktury voleb widgetů |
| `ithaca/view/qr_code.h` | bez-závislostní ISO/IEC 18004 QR kodér (`encodeQrCode`, verze 1..20, ECC M/L, masky 0..7) a vykreslení (`drawQrCode`, `qrCodeWidget`) |
| `ithaca/view/qr_decode.h` | dekodér QR z matice (`decodeQrModules`, `decodeQrMatrix`) a z obrazu (`decodeQrImageRgba`, `decodeQrImageGrayscale`) |
| `ithaca/view/widgets_ext.h` | sdílené vysokoúrovňové widgety `diagnosticBanner` (včetně nezavíratelného `DangerLocked`) a `stepHeader` |
| `ithaca/view/dialogs.h` | `Dialogs` – asynchronní systémové dialogy (rozhraní), `FileFilter`, `DialogId` |
| `ithaca/view/app.h` | `IPage` (stránka), `IApp` (hooky aplikace) v rozsahu bez okna |

Referenční pravdou jsou komentáře v hlavičkách; tato stránka signatury neopisuje.

## Klíčové typy

### Model

- **Okamžitý režim.** Stránka dostane `Ui&`, každý snímek popíše, co má být vidět, a z návratové
  hodnoty (`Response`) pozná, co uživatel udělal. Žádné dotazy na „poslední prvek“ – jen
  `Ui::lastBox()` a `Ui::lastHovered()` pro texty.
- **Řetězcová id.** Identita widgetu je `id` (stálé, anglicky, nepřekládá se); popisek `label` je
  zvlášť a implementace ho přeloží (`util/i18n.h`). Úplné id je cesta `panel/skupina/id` složená z
  panelů a `pushId`. Text s čísly se překládá **před** dosazením: `format(ui.translate("%d running"),
  n)` – hotový řetězec „3 running“ už v tabulce překladů není (tak to dělá i `jobBadge`).
- **`statusBar`** respektuje `place(box)`: tečka a text leží v obdélníku, výška řádku je `box.h` a
  dlouhý text se zkrátí třemi tečkami na šířku obdélníku; bez `place` leží v toku jako dřív.
- **Rozmístění.** Buď přesný obdélník z mřížky (`ui.place(box)` před widgetem), nebo tok shora dolů
  (`sameLine()` dá další widget na stejný řádek). `cursorPos()` / `setCursorPos()` dovolují obojí míchat.
- **`begin*` / `end*`.** `end*` se volá **jen když `begin*` vrátil `true`** – jedno pravidlo pro panel,
  rolování, popup, modal i tabulku.
- **Role místo hodnot.** Barvy a písma jsou role z motivu (`Ink`, `Font`). Barva, která nese význam
  dat (vrstva, chyba bodu, segment), se zadá přímo: `Paint::data(rgba8(40, 210, 90))`. Platí pro
  všechny tvary, text i značky.
- **Zamykání.** `ui.beginLocked(lock)` zamkne jen skupinu ovladačů nad daty, která drží běžící úloha
  (tooltip řekne která). Celé okno se nezamyká nikdy; `beginModal` se pro běžící úlohu nepoužívá.

### `view::Ui` – 115 funkcí v 10 skupinách

| Skupina | Počet | Funkce |
|---|---:|---|
| **Prostředí** | 7 | `area`, `scale`, `frame` (časy snímku), `time`, `input`, `metrics`, `setMouseCursor` |
| **Rozvržení** | 28 | `place`, `cursorPos`, `setCursorPos`, `sameLine`, `sameLineAt`, `newLine`, `spacing`, `indent`, `unindent`, `setNextWidth`, `available`, `textWidth`, `lineHeight`, `alignTextToFrame`, `beginGroup`, `endGroup`, `pushId` (2×), `popId`, `pushTextScope`, `popTextScope`, `focusNext`, `beginDisabled`, `endDisabled`, `beginLocked`, `endLocked`, `lastBox`, `lastHovered` |
| **Kontejnery** | 17 | `beginPanel`, `endPanel`, `card`, `beginScroll`, `endScroll`, `scrollY`, `setScrollY`, `scrollMaxY`, `setContentHeight`, `openPopup`, `beginPopup`, `endPopup`, `closePopup`, `beginModal`, `endModal`, `menuItem`, `splitter` |
| **Text** | 14 | `text`, `textStyled`, `textInk`, `textFont`, `textWrapped`, `textFit`, `eyebrow`, `hint`, `bullet`, `separator`, `separatorText`, `hairline`, `tooltip`, `brand` |
| **Tlačítka a volby** | 13 | `button`, `smallButton`, `arrowButton`, `iconButton`, `toggle`, `checkbox`, `radio`, `chipRow`, `chipRowMask`, `tabBar`, `segmented`, `stepTabs`, `pager` |
| **Hodnoty** | 12 | `sliderFloat`, `sliderInt`, `paramSlider`, `inputText`, `inputTextMultiline`, `inputInt`, `inputFloat`, `combo`, `progressBar`, `lamp`, `meter`, `valueField` |
| **Seznamy a tabulky** | 10 | `beginTable`, `tableColumn`, `tableHeader`, `tableNextRow`, `tableNextColumn`, `endTable`, `selectable`, `itemRow`, `listClip`, `logView` (+ nevirtuální `tableCellText`) |
| **Plátno a ukazatel** | 4 | `canvas`, `backgroundCanvas`, `pointer`, `sparkline` |
| **Obrázky** | 3 | `image`, `imageStyled` (průhlednost, výřez zdroje, zaoblení – `ImageStyle`), `imageButton` |
| **Hotové celky** | 7 | `prefsSwitch`, `folderBrowser`, `statusBar`, `paramPanel`, `jobList`, `jobBadge`, `serviceControls` |

Hudební widgety (nevirtuální, složené z `canvas` – každá implementace `Ui` je má zadarmo):
`keyboard(id, box, KeyboardState&, KeyboardOptions)` – klaviatura (rozsah `first..last`, svítící noty
`levels[128]`, pedál, popisky oktáv); vrací `KeyboardEvent` (`note_on` se silou 1–127 podle místa
stisku, `note_off`, glissando tahem, `hovered`), oblast myši na plátně se jmenuje `keys` (v testu
`setPointer("<id>/keys", …)`), geometrie `keyBox` / `keyAt` je v `view/keyboard.h`.
`levelMeter(id, box, LevelMeterState&, peak_l, peak_r, LevelMeterOptions)` – stereo měřič se stupnicí
dB (`floor_db`, `top_db`), pádem, držením špičky a značkou přebuzení, vodorovně i svisle
(`view/level_meter.h`). Stav drží stránka (jako `FolderBrowserState`), ne `Ui`. Převzato z okna
přehrávače `ithaca-legacy-wlib` (`app/gui/widgets/`, větev `window`). Ukázka: `examples/hello-gui`
(klaviatura a měřič dole), test `test_view_music_widgets`.

Sloupce tabulky (`TableColumn`): `width > 0` = **pevná šířka v logických bodech** (váha se pak
nepoužije), `width = 0` = sloupec dostane podíl zbylé šířky podle `weight`; obojí lze v jedné tabulce
míchat (i s `scroll_y` a `frozen_rows`; ověřuje `test_gui_table`). Dlouhý text v buňce:
`tableCellText(text)` ho zkrátí na šířku buňky třemi tečkami a celé znění ukáže v nápovědě při najetí
(zkratka za `textFit(text, available().x)`).

Generické sdílené komponenty nad `Ui` a `Canvas` (`view/qr_code.h`, `view/widgets_ext.h`, test
`test_view_qr_and_widgets`):
- **ISO/IEC 18004 QR kód** (`encodeQrCode(payload, ecc)` → `Result<QrMatrix>`, `drawQrCode`,
  `qrCodeWidget`): čistý deterministický generátor v režimu Byte s automatickou volbou nejmenší verze
  1..20 (až 666 B v `QrEcc::Medium`, až 858 B v `QrEcc::Low` / `QrEcc::Auto`), Reed-Solomon opravou
  chyb a výběrem optimální masky 0..7. Kreslení na plátno vykreslí vždy klidné světlé pozadí `#EEEEEE`
  se 4modulovou quiet zónou a ostré tmavé moduly `#121316` zarovnané na celé body, takže je kód
  čitelný fotoaparátem v tmavém i světlém motivu.
- **Čtení QR kódu** (`view/qr_decode.h`; doplněk S19 bod 21 – seznam doplňků ithaca-lib v kanonu,
  audit LIB-1; test `test_view_qr_decode`): desktop tak přečte párovací nebo TOTP QR z obrázku či
  snímku kamery bez cizí knihovny.

  <!-- doc-check: skip - vypis podpisu -->
  ```cpp
  namespace ithaca::view {
  inline constexpr int kQrMaxImageSide = 4096;
  Result<std::string> decodeQrModules(const uint8_t* modules, int size);   // size*size bajtů, 0 = světlý
  Result<std::string> decodeQrMatrix(const QrMatrix& matrix);              // např. z encodeQrCode
  Result<std::string> decodeQrImageRgba(const uint8_t* rgba, int width, int height, int stride_bytes = 0);
  Result<std::string> decodeQrImageGrayscale(const uint8_t* luma, int width, int height, int stride = 0);
  }
  ```

  Umí verze 1..20, všechny úrovně opravy chyb (ECC – kolik poškozených modulů kód snese: L, M, Q, H),
  režimy Numeric, Alphanumeric, Byte a značku ECI (přeskočí ji). Vrací **bajty obsahu** v `std::string`
  (u textu UTF-8). Obraz: RGBA8 (4 bajty na pixel) nebo šedotónový (1 bajt), `stride` = bajtů na řádek
  (0 = bez výplně), strana 21..`kQrMaxImageSide` (4096) px – paměť asi 10 B na pixel, u 4096 × 4096 kolem 170 MiB; buffer musí mít aspoň `stride*(height-1)` + řádek –
  délku funkce nezná (C API a Python ji kontrolují). Najde kód i natočený a mírně šikmý (perspektiva)
  při nerovnoměrném osvětlení. Chyby: `InvalidArgument` (rozměry, ukazatel), `NotFound` (v obraze QR
  není), `Format` (poškozená data), `VerificationFailed` (oprava chyb nestačí), `Unsupported` (režim
  Kanji, spojované kódy). Text chyby nikdy neobsahuje obsah kódu – může to být tajemství TOTP; obsah nelogovat.
  Vlákno: libovolné, čistá funkce bez stavu; čas roste s velikostí obrazu, proto snímky kamery
  dekódujte v pracovní úloze, ne v GUI vlákně. Python: `gui.decode_qr(rgba, w, h)` a
  `gui.decode_qr_matrix(matice)` ([gui_python](gui_python.md)).

  `Result` a `ErrorCode` jsou z `<ithaca/core/result.h>` (jmenný prostor `ithaca`, viz [core](core.md)):
  hodnota `text.value()`, chyba `text.error().code` a `.message`, vlastní chyba `makeError(ErrorCode::InvalidArgument, "text")`.
  `QrMatrix` (z `qr_code.h`) má `size` (strana v modulech) a `modules` (`size*size` bajtů, 0 = světlý).

  ```cpp
  #include <ithaca/core/result.h>
  #include <ithaca/view/qr_decode.h>

  ithaca::Result<std::string> readQr(const std::vector<uint8_t>& rgba, int width, int height) {
      if (rgba.size() < static_cast<size_t>(width) * static_cast<size_t>(height) * 4u)
          return ithaca::makeError(ithaca::ErrorCode::InvalidArgument, "image buffer too short");
      ithaca::Result<std::string> text = ithaca::view::decodeQrImageRgba(rgba.data(), width, height);
      if (!text.ok()) return text.error();        // NotFound: uživatel ať kód přiblíží
      return text;                                // text.value() = obsah, nelogovat
  }
  ```
- **`diagnosticBanner`** (`DiagnosticKind::Info`, `Success`, `Warning`, `DangerLocked`): stavový pruh
  s volitelným nadpisem, akčním tlačítkem (`<id>/action`) a zavíracím tlačítkem (`<id>/close`). Varianta
  `DangerLocked` je určena pro kritická bezpečnostní varování a **nikdy** nevykresluje zavírací
  tlačítko (ani při `closable = true`).
- **`stepHeader`**: čistý horizontální ukazatel kroků průvodce `1..N` s rozlišením dokončených
  (vektorová fajfka), aktivního a čekajících kroků.

Čistě virtuálních je 107. `paramPanel`, `jobList`, `jobBadge` a `serviceControls` mají **výchozí
implementaci složenou z ostatních widgetů** (na konci `ui.h`): každá implementace `Ui` je má zadarmo,
testy v nich umějí klikat na jednotlivé ovladače podle id (`jobs/list/7/cancel`) a zároveň ukazují,
že základní sada stačí. `imageStyled` (přidáno v M7) má výchozí tělo, které kreslí jako `image` –
zapisující `RecordingUi` a golden přepisy se proto nezměnily. `textInk`, `textFont` a `time` jsou zkratky bez vlastní implementace.
`ParamPanelEvent` vrací pro každý vykreslený řádek index parametru (`row_index`), obdélník ovladače
(`row_box` – posuvník, přepínač, výběr) a volné místo vedle něj (`row_extra`).

**`Response`** nese `clicked`, `changed`, `hovered`, `active`, `activated`, `deactivated`,
`double_clicked`, `secondary_clicked` (pravý klik), `edited` (úprava dokončena a hodnota se změnila)
a `box` (kde widget leží). `if (ui.button(…))` je totéž co `.clicked || .changed`.

### `view::Canvas` – 40 funkcí

| Skupina | Funkce |
|---|---|
| Plocha | `area`, `time`, `scale` |
| Tvary | `line`, `polyline`, `fill`, `rect`, `frame`, `disc`, `circle`, `triangle`, `bezier`, `bezierCubic`, `arc`, `gradient` |
| Dávkové kreslení | `lines` (N úseček jedním voláním), `mesh` (síť s barvou ve vrcholu) |
| Obrázky | `image` (výřez `src_uv`, průhlednost, zaoblení), `imageTiled` |
| Ořez a vrstvy | `pushClip`, `popClip`, `setLayer` |
| Efekty motivu | `glow`, `shadow`, `grain`, `paper` |
| Text | `text`, `textWidth`, `lineHeight`, `textFit` |
| Prvky grafu | `label`, `plotFrame`, `plotRadius`, `plotCurve` |
| Typografická rezerva | `inner`, `panel` |
| Vstup | `pointer` (plný stav: levé / pravé / prostřední tlačítko, tah s prahem, kolečko, modifikátory), `tapped`, `dragged` |

Moduly `ithaca-legacy` (`vpiano_views`, `vepiano_views`, `voiki_views`) se proti novému plátnu přeloží
se dvěma úpravami: změnou cesty vkládání a **odstraněním 8 větví `compact()`** (`vpiano_views.cpp` 4×,
`vepiano_views.cpp` 1×, `voiki_views.cpp` 3×) – profil malého okna 800×480 se nepřenáší, takže zůstane
vždy „velká“ větev. Všechny ostatní původní metody zůstaly a `Paint(Ink, alpha)` i `Font` jako
argument fungují dál; hlídá to `test_view_canvas` pohledem napsaným původním zápisem.

### Ostatní

- **Mřížka** (`view::grid`): `Layout page(ui.area(), Layout::equal(12), {px(40), fr(1), px(28)}, 12.f)`
  a `page.cell(col, row, colspan)`. `NamedLayout` drží stopy a pojmenované oblasti jako data
  (`area(box, "left")`) a `dragColumn` / `dragRow` přesouvá místo mezi sousedními stopami (táhlo
  `Ui::splitter`). Načtení a uložení do předvoleb přidá vrstva `gui`.
- **`Input`**: `mouse_pos`, `mouse_delta`, `wheel`, `mouse_down/clicked/released/double_clicked[3]`,
  `mods`, `text_input_active`, `keyPressed(key, repeat)`, `keyDown`, `keyReleased`,
  `shortcut({key, mods})` (při psaní do pole mlčí), `primary()`. Modifikátory `ModShift`, `ModCtrl`,
  `ModAlt` a `ModSuper` jsou **fyzické klávesy** (`ModSuper` = Cmd na macOS, klávesa Windows jinde);
  `ModPrimary` je logický hlavní modifikátor zkratek – Cmd na macOS, Ctrl jinde. Při stisku hlavní
  klávesy má `mods` oba bity (na macOS `ModSuper | ModPrimary`) a `shortcut` porovnává masky po
  sjednocení `normalizeMods`, takže `{Key::S, ModPrimary}` je na macOS Cmd+S a na Windows Ctrl+S.
  (Do 2026-12 hlásila vrstva `gui` Cmd na macOS chybně jako `ModCtrl`, protože ImGui s
  `ConfigMacOSXBehaviors` prohazuje Super a Ctrl – opraveno v `gui/input_map.h`.)
- **`Pointer`**: stav ukazatele vůči jedné oblasti; stejný typ použije `view3d::Viewport` pro orbit a
  tah bodů. Párové kotvy, omezení tahu a picking do `view` nepatří – řeší je `view3d`.
- **`FrameInfo`**: pořadí snímku, čas GUI, délka minulého snímku, změřený čas CPU a prezentace.
- **`ImageId`**: číslo obrázku vydané knihovnou; totéž číslo se použije ve 2D i ve 3D. Načítání a
  aktualizace obrázků (`Images`) patří vrstvě `gui`, protože potřebuje `io::Image` a `Result`.
- **`Dialogs`**: `openFile`, `openFolder`, `saveFile` vracejí číslo dialogu, `take(id, paths)` vydá
  výsledek právě jednou. Dialogy uvnitř okna jsou widgety `beginModal` a `folderBrowser`.
  Stránka dostane `Dialogs&` od aplikace (ve vrstvě `gui` je to `AppServices::dialogs()`, v testech
  `testkit::FakeDialogs`). Výsledek se vyzvedává v každém snímku, dokud nepřijde. Když platforma
  dialog po otevření nedokončí (chyba systému), hlásí se to stejně jako zrušení: prázdný seznam.
  Volající to od zrušení rozlišit nemůže, chybu zapíše do logu vrstva `gui`.

  **Výběr souboru s typem a velikostí:**
  - `DialogId openFileTyped(const FileDialogRequest& request)` – `0` = dialog nejde otevřít;
  - `bool takeFiles(DialogId id, std::vector<PickedFileInfo>& files)` – `true` = vydáno (právě
    jednou), prázdné `files` = zrušeno; `false` = výsledek ještě není, číslo je neznámé, nebo už byl
    vydán. Tyto tři případy se nerozlišují, proto si volající po `true` číslo dialogu vynuluje.
    Na číslo z `openFile*` výsledek vždy přijde (i chyba platformy se hlásí jako zrušení), takže
    stránka nečeká donekonečna, dokud se sama nezeptá na číslo, které nevydal dialog.

  | Typ | Pole |
  |---|---|
  | `FileFilter` | `name` (text pro uživatele), `pattern` (přípony malými písmeny bez teček oddělené středníkem, např. `"png;jpg"`; zda systém porovnává i velká písmena, určuje platforma) |
  | `FileDialogRequest` | `filters` (`std::vector<FileFilter>`), `start_dir` (výchozí složka, UTF-8, prázdné = výchozí systému), `many` (`bool`, víc souborů najednou, výchozí `false`), `category` (`FileCategory::Any` / `Image` / `Audio`, výchozí `Any`) |
  | `PickedFileInfo` | `path` (`std::string`, UTF-8), `mime_type` (`std::string`), `size_bytes` (`uint64_t`) |

  Druh je jen nápověda pro platformu (např. výběr fotek); přípony určují výhradně filtry od
  volajícího. Výchozí implementace volá `openFile` a `take` a typ a velikost doplní
  `describePickedFiles`. Typ MIME (internetový typ obsahu, např. `image/png`) určí
  `mimeTypeForPath` podle přípony, ne podle obsahu souboru: png `image/png`, jpg/jpeg `image/jpeg`,
  gif, webp, heic, bmp `image/<přípona>`, mp3 `audio/mpeg`, m4a `audio/mp4`, aac `audio/aac`,
  wav `audio/wav`, ogg a opus `audio/ogg`, flac `audio/flac`, pdf `application/pdf`, txt
  `text/plain`, zip `application/zip`, jinak `application/octet-stream`. Přípona se porovnává bez
  ohledu na velikost písmen (`FOTO.JPG` = `image/jpeg`). Je to tedy jen odhad a
  obsah musí ověřit ten, kdo soubor čte. Velikost se čte ze souborového systému v okamžiku
  vyzvednutí. Hodnota `0` znamená prázdný soubor, nebo soubor, který nejde přečíst; nerozlišují se.
  Soubor se navíc mezi vyzvednutím a čtením může změnit nebo zmizet. Volající proto soubor otevře
  (např. `io::openFileHandle` nebo `io::loadImage`, viz [io.md](io.md)), chybu otevření ošetří a
  velikost ověří znovu při čtení. Pořadí kontrol (typ, velikost) u více souborů volí volající.
  Dialogy v Pythonu (`ithaca.gui`) vystavené nejsou.
- **`IPage`**: `id`, `title`, `draw(Ui&, Box)`, `onShow`, `onHide`, `onDrop`. **`IApp`**:
  `onFrameBegin(FrameInfo)`, `draw(Ui&)`, `onDrop`, `allowClose`, `quitRequested`, `onShutdown`.
  Spuštění s oknem (`runApp`, `AppServices`: titulek, schránka, obrázky, dialogy) přidá vrstva `gui`.

## Chyby

- Rozhraní `view` chyby nevracejí a výjimky nevyhazují. Neplatný vstup se kreslí „bezpečně“:
  `nullptr` text se nekreslí, neplatné `ImageId` nekreslí nic, hodnota mimo rozsah se ořízne.
- Chyby volajícího (index sítě mimo rozsah, `popClip` bez `pushClip`, `end*` bez `begin*`) jsou
  nedefinované ve skutečném okně a **viditelné v testech**: `ProbeCanvas::bad`, řádek
  `!! unbalanced end of …` v přepisu `RecordingUi`.
- `Dialogs::open*` vrací `0`, když dialog nejde otevřít; `take` a `takeFiles` vracejí při zrušení
  `true` a prázdný výstupní seznam.
- Chybu operace ukazuje stránka sama z dat hook vrstvy (`JobInfo::error`, `ServiceStatus::error`) –
  typicky `ui.statusBar(text, StatusKind::Error)`.

## Příklad

Stejný kód se překládá a spouští jako test `test_view_example` (`tests/view/example_view.cpp`).
Větší vzor (panel parametrů, plátno s grafem, seznam úloh, zamykání) je ukázková stránka
`tests/view/sample_page.h` s golden testem `test_view_sample_page`.

```cpp
#include <ithaca/hooks/params.h>
#include <ithaca/view/canvas.h>
#include <ithaca/view/format.h>
#include <ithaca/view/grid.h>
#include <ithaca/view/ui.h>

// Stranka MASTER: vlevo posuvnik zisku a tlacitko RESET, vpravo meric spicky na platne.
// Zna jen view::Ui a hooks::IParamSet - zadne ImGui, zadny engine.
void drawMasterPage(ithaca::view::Ui& ui, ithaca::hooks::IParamSet& master, float peak) {
    using namespace ithaca::view;

    // Rozvrzeni z mrizky: dva sloupce pres celou plochu okna.
    const grid::Layout page(ui.area(), {grid::px(320.f), grid::fr(1.f)}, {grid::fr(1.f)}, 12.f);

    // Levy sloupec: panel s tokem shora dolu.
    if (ui.beginPanel("controls", page.cell(0, 0))) {
        ui.eyebrow("MASTER");
        static const int gain_index = master.indexOf("master.gain");   // index se hleda jednou
        float gain = master.get(gain_index);
        const SliderSpec spec{0.f, 2.f, master.defaultOf(gain_index), "%.2f", false};
        if (ui.paramSlider("gain", "GAIN", gain, spec).changed) master.set(gain_index, gain);   // plati hned

        if (ui.button("reset", "RESET").clicked) ithaca::hooks::resetToDefaults(master);
        ui.tooltip("Return all parameters to defaults");
        ui.endPanel();
    }

    // Pravy sloupec: vlastni kresleni na platne.
    const Box meter_box = page.cell(1, 0);
    Canvas& canvas = ui.canvas("meter", meter_box);
    const Box plot = canvas.plotFrame(meter_box, 4, 1);
    const Paint bar = peak > 0.9f ? Paint(Ink::Error) : Paint(Ink::Aqua);
    canvas.rect({plot.x, plot.y, plot.w * peak, plot.h}, bar, 4.f);
    canvas.text({plot.right(), plot.y}, format("%.0f %%", peak * 100.f).c_str(), Ink::Text, Font::Number, Align::Right);
}
```

Výběr obrázku s typem a velikostí (stejný postup ověřuje test `test_testkit_fake_dialogs`):

```cpp
#include <ithaca/view/dialogs.h>

// Stranka si pamatuje cislo dialogu a v kazdem snimku se pta, zda uz uzivatel vybral.
struct AvatarPicker {
    ithaca::view::DialogId pending = 0;

    // Vraci false, kdyz dialog nejde otevrit (stranka ukaze chybu).
    bool open(ithaca::view::Dialogs& dialogs) {
        ithaca::view::FileDialogRequest request;
        request.filters = {{"Obrazky", "png;jpg;jpeg"}};
        request.category = ithaca::view::FileCategory::Image;   // napoveda pro platformu
        pending = dialogs.openFileTyped(request);                // 0 = dialog nejde otevrit
        return pending != 0;
    }

    // Vola se kazdy snimek. Vraci true, kdyz je vybrany soubor do 5 MiB. Zruseni, prazdny nebo
    // necitelny soubor a soubor nad 5 MiB vraci false; skutecna stranka je rozlisi pro uzivatele.
    bool poll(ithaca::view::Dialogs& dialogs, ithaca::view::PickedFileInfo& out) {
        std::vector<ithaca::view::PickedFileInfo> files;
        if (pending == 0 || !dialogs.takeFiles(pending, files)) return false;
        pending = 0;
        if (files.empty()) return false;                         // uzivatel zrusil
        if (files[0].size_bytes == 0 || files[0].size_bytes > 5u * 1024u * 1024u) return false;
        out = files[0];                                          // path, mime_type ("image/png"), size_bytes
        return true;
    }
};
```

## Hooky

- Stránka mluví s aplikací jen přes hook vrstvu ([hooks.md](hooks.md)): `Ui::paramPanel` bere
  `hooks::IParamSet`, `Ui::jobList` a `Ui::jobBadge` berou `hooks::JobInfo`, `Ui::beginLocked` bere
  `hooks::LockInfo`, `Ui::serviceControls` bere `hooks::ServiceStatus`. Widgety správce úloh ani
  službu neznají – dostanou data a vrátí, co uživatel chce (`JobListAction`, `ServiceAction`).
- `IApp` jsou hooky aplikace: jediné místo, kde knihovna volá aplikaci (`onFrameBegin`, `draw`,
  `onDrop`, `allowClose`, `quitRequested`, `onShutdown`).
- `Ui::folderBrowser` má zpětné volání `FolderDescribeFn`: aplikace jím k položce dodá odznak,
  podtitul, zákaz s důvodem a náhled.
- Modul s vlastním pohledem dostane `Canvas&` od rámce (v legacy `params::IParamPage::draw`).

---

## Inventura: ImGui → `view`

**Proč.** Starý kód volá ImGui přímo. Tato tabulka říká pro každou skutečně použitou funkci, čím se
nahradí – podle ní se pozná, zda jde šest oken legacy a editor přepsat.

**Jak se měřilo.** Regulárním výrazem nad zdroji po odstranění řádkových komentářů:
`ImGui::Jméno(` a volání draw listu `->AddX(`, `->PathX(`, `->PushClipRect(`, `->Prim*(`,
`->Channels*(`. Zdroje:

| Sloupec | Složky | Volání `ImGui::` (různých) | Volání draw listu (různých) |
|---|---|---:|---:|
| přehrávač | `ithaca-legacy/app/gui` | 143 (41) | 88 (10) |
| nástroje | `ithaca-legacy/plugins/*/{extractor,studio}/app` (3 extraktory + 2 studia) | 1 416 (118) | 189 (15) |
| fitlab | `ithaca-avatar3/nastroje/fitlab/app` | 585 (69) | 83 (8) |
| **kód aplikací celkem** | | **2 144 (136)** | **360 (19)** |
| stará knihovna | `ithaca-legacy/lib/ui`, `lib/tooling` – přepíše ji vrstva `gui`, ne aplikace | 170 (52) | 130 (24) |

Dohromady 2 314 volání `ImGui::` (142 různých funkcí) a 490 volání draw listu (28 různých).

**Výsledek pro kód aplikací:**

| Třída | Co znamená | `ImGui::` funkcí | volání | draw list funkcí | volání |
|---|---|---:|---:|---:|---:|
| **přímo** | jedna funkce kontraktu se stejnou rolí | 79 | 1 552 | 15 | 351 |
| **jinak** | nahrazeno jiným mechanismem: argument, návratová hodnota `Response`, struktura stylu, mřížka | 54 | 589 | 4 | 9 |
| **vnitřek knihovny** | aplikace to dělat nemá (smyčka snímku, kontext, písma) | 1 | 1 | 0 | 0 |
| **nepokryto** | kontrakt nemá náhradu | 2 | 2 | 0 | 0 |

### Co kontrakt nepokrývá a proč

| Co | Výskyt | Proč a co s tím |
|---|---|---|
| `IsWindowFocused` (fokus panelu) | 1× (`vpiano-extractor`, hlídá klávesové zkratky záložky) | okno má jednu stránku; zkratky hlídá `Input::shortcut`, který při psaní do pole mlčí. Doplní se, až budou dvě stránky s vlastními klávesami vidět současně |
| `GetItemID` (číselné id ImGui) | 1× (`voiki-studio`) | identita widgetu je řetězec; „který widget je aktivní“ říká `Response::active` |
| obecný zásobník stylu (`PushStyleColor`, `PushStyleVar` s libovolnou položkou) | 14× v aplikacích | záměrně: vzhled jsou role (`ButtonStyle::ink`, `TextStyle`, `PanelStyle`). Co role neumí, je požadavek na knihovnu, ne obchvat |
| záložka na konci lišty (`ImGuiTabItemFlags_Trailing`, tlačítko „+“) | 1× | `tabBar` ji nemá; nahradí se tlačítkem vedle lišty |
| řazení tabulky, slučování buněk | 0× | starý kód je nepoužívá |
| vlastní obsah rozbalovacího seznamu (`BeginCombo` … `EndCombo`) | 2× v aplikacích | jde přes `beginPopup` + `selectable`, ale popup se neukotví pod polem sám – ověří M3b |
| otočený nebo svislý text, čárkované čáry, výplň nekonvexního mnohoúhelníku | 0× | starý kód je nepoužívá |
| věrnost vzhledu (stejné pixely jako dnes) | – | kontrakt popisuje **co**, ne **jak přesně**; vzhled dodá implementace `gui` a posoudí se na snímcích okna |

### Pole `ImGuiIO`, klávesy a příznaky

| Staré | Výskyt | Náhrada |
|---|---:|---|
| `io.MousePos`, `io.MouseDelta`, `io.MouseWheel` | 15, 13, 4 | `Input::mouse_pos`, `mouse_delta`, `wheel`; v oblasti `Pointer::pos`, `drag_delta`, `wheel` |
| `io.DeltaTime` | 10 | `Ui::frame().delta` |
| `io.KeyShift` | 6 | `Input::shift()`, `Input::mods` |
| `io.WantTextInput` | 4 | `Input::text_input_active` (a `Input::shortcut` ho respektuje sám) |
| `io.DisplayFramebufferScale` | 3 | `Ui::scale()`; rozlišení textury viewportu řeší `view3d` |
| `ImGuiKey_*` (32 různých kláves, 70 výskytů; šipky, `Enter`, `KeypadEnter`, `Space`, `Escape`, písmena, `0`, `Keypad0`) | 70 | `view::Key` |
| `ImGuiMod_Ctrl` + `IsKeyChordPressed` | 1 | `Input::shortcut({Key::Z, ModPrimary})` |
| `ImGuiMouseButton_Right`, `ImGuiButtonFlags_MouseButtonRight` | 3 | `Response::secondary_clicked`, `Pointer::button == MouseRight` |
| `ImGuiWindowFlags_*` (`NoScrollbar`, `NoMove`, `NoDecoration`, `NoBackground`, `NoInputs` … 13 různých) | 75 | `PanelStyle` (`background`, `scrollbar`, `accepts_input`, `scroll_y`); panel je vždy bez titulku a nehýbe se |
| `ImGuiTableFlags_*`, `ImGuiTableColumnFlags_*` | 37 | `TableOptions` (`row_background`, `borders_inner_h/v`, `scroll_y`, `frozen_rows`), `TableColumn` (`width`, `weight`) |
| `ImGuiSelectableFlags_SpanAllColumns` | 6 | `SelectableOptions::span_columns` |
| `ImGuiHoveredFlags_AllowWhenDisabled` | 6 | `Response::hovered` a `tooltip` fungují i nad zakázaným widgetem |
| `ImGuiTabItemFlags_SetSelected` | 4 | `tabBar(…, selected)` – výběr je proměnná stránky |
| `ImGuiInputTextFlags_EnterReturnsTrue` | 3 | `InputTextOptions::commit_on_enter` + `Response::edited` |
| `ImGuiSliderFlags_Logarithmic` | 3 | `SliderSpec::logarithmic` |
| `ImDrawFlags_RoundCorners*` | 8 | argument `corners` u `Canvas::rect` a `Canvas::frame` |
| `ImGuiMouseCursor_ResizeEW`, `_Hand` | 2 | `Ui::setMouseCursor(CursorShape)` |
| `ImGuiDir_*` | 3 | `view::Direction` |
| `GetStyle().WindowPadding`, `FramePadding`, `ItemSpacing` | 13 | `Ui::metrics()` |

### Vlastní widgety staré knihovny volané z aplikací

Aplikace volají i obaly ze staré knihovny (`wdg::` 238×, `ctl::` 238×). Ty berou `ImDrawList*` nebo
`ImVec2`, takže se přepisují také:

| Staré | Výskyt | Náhrada |
|---|---:|---|
| `wdg::fontPx`, `wdg::textW` | 50, 31 | `FontSpec` (velikost je součást písma), `Canvas::textWidth` / `Ui::textWidth` |
| `wdg::pal()`, `ctl::cInk/cMuted/cHint/cBad/cEmpty/cHair…` | 40, 119 | role `Ink` (`Text`, `TextDim`, `Hint`, `Error`, `Empty`, `Line`, `LineSoft`, akcenty) |
| `wdg::plotLabel`, `plotFrame`, `plotCurve` | 19, 2, 3 | `Canvas::label`, `plotFrame`, `plotCurve` |
| `wdg::card` | 12 | `Ui::card` |
| `wdg::button`, `ctl::Button` | 10, 34 | `Ui::button` (`ButtonStyle::primary`) |
| `wdg::canvas` (plátno motivu na pozadí) | 10 | `Ui::backgroundCanvas()` + `Canvas::paper` |
| `ctl::fmt` | 30 | `view::format` |
| `ctl::Eyebrow`, `HairlineH`, `Brand` | 25, 4, 2 | `Ui::eyebrow`, `hairline`, `brand` |
| `ctl::TextToggle`, `wdg::toggle` | 8, 2 | `Ui::toggle` |
| `ctl::ToneSlider`, `wdg::paramSlider` | 4, 2 | `Ui::paramSlider` |
| `ctl::fitText`, `wdg::fitTextTail` | 6, 1 | `Ui::textFit`, `Canvas::textFit`, `view::fitText` |
| `wdg::chipRow`, `chipRowMask`, `tabBar`, `cell`, `invField`, `lamp`, `softBar`, `sparkline` | 4, 1, 2, 3, 3, 1, 3, 1 | `Ui::chipRow`, `chipRowMask`, `tabBar`, `valueField`, `lamp`, `meter`, `sparkline` |
| `wdg::aura`, `softShadow`, `selectionGlow`, `wash`, `waveBuild` + `waveGlow` | 1, 1, 2, 4, 2 | `Canvas::glow`, `shadow`, `Paint` s `alpha`, `Canvas::mesh` |
| `wdg::keyStrip`, `dynamicsBar`, `layerColor`, `keyPlot*`, `drawLogoAp`, `drawIcon` (Piano, Sample) | 2, 2, 2, 5, 4, 2 | **zůstávají v legacy** jako funkce nad `Canvas` (hudební obsah do knihovny nepatří) |

### Funkce `ImGui::`

| funkce `ImGui::` | přehrávač | nástroje | fitlab | **celkem** | stará knihovna | náhrada ve `view` | třída |
|---|---:|---:|---:|---:|---:|---|---|
| `SameLine` | 0 | 160 | 50 | **210** | 12 | `Ui::sameLine(gap)`; tvar s pevnou pozicí `SameLine(x)` (asi 25×) `Ui::sameLineAt(offset)` | přímo |
| `Dummy` | 1 | 72 | 25 | **98** | 3 | `Ui::spacing`, `Ui::place(box)` z mřížky, `Ui::setContentHeight` | jinak |
| `SetCursorScreenPos` | 24 | 39 | 27 | **90** | 8 | `Ui::setCursorPos`; přesné umístění widgetu `Ui::place(box)` | přímo |
| `GetCursorScreenPos` | 0 | 69 | 19 | **88** | 9 | `Ui::cursorPos` | přímo |
| `TextColored` | 0 | 18 | 66 | **84** | 1 | `Ui::textInk`, `Ui::textStyled` (`Paint`: role nebo barva z dat) | přímo |
| `PopFont` | 0 | 20 | 58 | **78** | 5 | viz `PushFont` | jinak |
| `PushFont` | 0 | 20 | 57 | **77** | 5 | písmo je argument: `Ui::textFont`, `TextStyle::font`, `ButtonStyle::font`, `Canvas::text(…, FontSpec)` | jinak |
| `GetWindowDrawList` | 12 | 42 | 14 | **68** | 8 | `Ui::canvas(id, box)` → `Canvas&` | přímo |
| `TableNextColumn` | 0 | 64 | 0 | **64** | 0 | `Ui::tableNextColumn` | přímo |
| `Text` | 0 | 58 | 1 | **59** | 0 | `Ui::text` + `view::format` (formátování mimo widget) | přímo |
| `TableSetupColumn` | 0 | 58 | 0 | **58** | 0 | `Ui::tableColumn(label, TableColumn)` | přímo |
| `GetContentRegionAvail` | 0 | 44 | 10 | **54** | 8 | `Ui::available` | přímo |
| `IsKeyPressed` | 19 | 27 | 4 | **50** | 0 | `Input::keyPressed(key, repeat)` | přímo |
| `CalcTextSize` | 0 | 41 | 7 | **48** | 11 | `Ui::textWidth`, `Ui::lineHeight` (na plátně `Canvas::textWidth`, `lineHeight`) | přímo |
| `GetIO` | 14 | 23 | 8 | **45** | 10 | `Ui::input()` a `Ui::frame()` – viz tabulka polí níže | jinak |
| `PopID` | 1 | 24 | 15 | **40** | 1 | `Ui::popId` | přímo |
| `PushID` | 1 | 24 | 14 | **39** | 1 | `Ui::pushId` | přímo |
| `SetNextItemWidth` | 1 | 35 | 1 | **37** | 3 | `Ui::setNextWidth` | přímo |
| `IsItemHovered` | 2 | 17 | 15 | **34** | 3 | `Response::hovered`; u textu `Ui::lastHovered` | jinak |
| `AlignTextToFramePadding` | 0 | 24 | 9 | **33** | 1 | `Ui::alignTextToFrame` | přímo |
| `TextDisabled` | 0 | 31 | 0 | **31** | 2 | `Ui::hint` | přímo |
| `Button` | 0 | 29 | 0 | **29** | 3 | `Ui::button` | přímo |
| `InvisibleButton` | 6 | 15 | 7 | **28** | 8 | `Ui::pointer(id, box)` → `Pointer` (na plátně `Canvas::pointer`) | přímo |
| `EndChild` | 4 | 10 | 10 | **24** | 1 | `Ui::endPanel` / `Ui::endScroll` | přímo |
| `EndGroup` | 0 | 18 | 5 | **23** | 0 | `Ui::endGroup` (vrací obdélník skupiny) | přímo |
| `SetTooltip` | 0 | 11 | 12 | **23** | 1 | `Ui::tooltip` (k poslednímu prvku) | přímo |
| `BeginGroup` | 0 | 18 | 4 | **22** | 0 | `Ui::beginGroup` | přímo |
| `GetTime` | 7 | 8 | 7 | **22** | 5 | `Ui::time()` (= `Ui::frame().time`), `Canvas::time` | přímo |
| `SmallButton` | 0 | 4 | 16 | **20** | 0 | `Ui::smallButton` | přímo |
| `TextUnformatted` | 0 | 20 | 0 | **20** | 5 | `Ui::text` | přímo |
| `IsItemActive` | 4 | 8 | 4 | **16** | 4 | `Response::active`; při tahu `Pointer::down` | jinak |
| `Selectable` | 0 | 14 | 2 | **16** | 4 | `Ui::selectable`, `Ui::itemRow` | přímo |
| `SliderFloat` | 0 | 15 | 0 | **15** | 0 | `Ui::sliderFloat`, `Ui::paramSlider` | přímo |
| `BeginDisabled` | 2 | 4 | 8 | **14** | 2 | `Ui::beginDisabled(bool)`; nad daty úlohy `Ui::beginLocked(LockInfo)` | přímo |
| `End` | 2 | 6 | 6 | **14** | 0 | `Ui::endPanel` (modal `Ui::endModal`) | přímo |
| `EndDisabled` | 2 | 4 | 8 | **14** | 2 | `Ui::endDisabled` | přímo |
| `SetCursorPos` | 0 | 11 | 3 | **14** | 0 | `Ui::setCursorPos` – jedna soustava souřadnic (okno), ne dvě (okno / panel) | jinak |
| `GetStyle` | 0 | 6 | 7 | **13** | 5 | `Ui::metrics()` | přímo |
| `SetNextWindowSize` | 2 | 6 | 5 | **13** | 0 | obdélník je argument `beginPanel(id, box)`; u modalu `ModalOptions::width/height` | jinak |
| `Begin` | 2 | 5 | 5 | **12** | 0 | `Ui::beginPanel(id, box, PanelStyle)`; dialog `Ui::beginModal` | přímo |
| `SetNextWindowPos` | 2 | 5 | 5 | **12** | 0 | viz `SetNextWindowSize` | jinak |
| `EndTable` | 0 | 11 | 0 | **11** | 0 | `Ui::endTable` | přímo |
| `GetCursorPosX` | 0 | 5 | 6 | **11** | 1 | `Ui::cursorPos().x` | jinak |
| `GetCursorPosY` | 0 | 9 | 2 | **11** | 0 | `Ui::cursorPos().y` | jinak |
| `TableHeadersRow` | 0 | 11 | 0 | **11** | 0 | `Ui::tableHeader` | přímo |
| `TableNextRow` | 0 | 11 | 0 | **11** | 0 | `Ui::tableNextRow` | přímo |
| `BeginTable` | 0 | 10 | 0 | **10** | 0 | `Ui::beginTable(id, columns, TableOptions, box)` | přímo |
| `InputText` | 1 | 8 | 1 | **10** | 0 | `Ui::inputText` | přímo |
| `SeparatorText` | 0 | 10 | 0 | **10** | 0 | `Ui::separatorText` | přímo |
| `SetItemTooltip` | 0 | 10 | 0 | **10** | 1 | `Ui::tooltip` | přímo |
| `BeginChild` | 4 | 2 | 3 | **9** | 1 | `Ui::beginPanel(id, box, PanelStyle)` / `Ui::beginScroll` | přímo |
| `GetWindowPos` | 0 | 6 | 3 | **9** | 0 | obdélník panelu zná stránka z mřížky; jinak `Ui::lastBox` | jinak |
| `PopStyleColor` | 2 | 6 | 1 | **9** | 5 | viz `PushStyleColor` | jinak |
| `PushStyleColor` | 2 | 6 | 1 | **9** | 5 | role barvy v argumentu: `ButtonStyle::ink`, `TextStyle::paint`, `PanelStyle`; obecný zásobník stylu není | jinak |
| `GetFrameHeight` | 1 | 5 | 2 | **8** | 0 | `Metrics::frame_height` | jinak |
| `InputTextWithHint` | 0 | 8 | 0 | **8** | 0 | `Ui::inputText` + `InputTextOptions::hint` | přímo |
| `IsItemActivated` | 0 | 6 | 2 | **8** | 0 | `Response::activated` | jinak |
| `PopTextWrapPos` | 0 | 2 | 6 | **8** | 1 | viz `PushTextWrapPos` | jinak |
| `PushTextWrapPos` | 0 | 2 | 6 | **8** | 1 | `Ui::textWrapped(text, width)`, `TextStyle::wrap_width` | jinak |
| `TableSetupScrollFreeze` | 0 | 8 | 0 | **8** | 0 | `TableOptions::frozen_rows` | jinak |
| `GetBackgroundDrawList` | 0 | 5 | 2 | **7** | 0 | `Ui::backgroundCanvas()` | přímo |
| `IsMouseDown` | 0 | 6 | 1 | **7** | 0 | `Input::mouse_down[]` | přímo |
| `PopItemWidth` | 2 | 5 | 0 | **7** | 0 | viz `PushItemWidth` | jinak |
| `PushItemWidth` | 2 | 5 | 0 | **7** | 0 | `Ui::setNextWidth` před každým widgetem | jinak |
| `IsMouseClicked` | 1 | 5 | 0 | **6** | 0 | `Input::mouse_clicked[]` | přímo |
| `NewLine` | 0 | 5 | 1 | **6** | 2 | `Ui::newLine` | přímo |
| `SetCursorPosY` | 0 | 4 | 2 | **6** | 0 | `Ui::setCursorPos`, `Ui::spacing` | jinak |
| `GetCursorPos` | 0 | 4 | 1 | **5** | 0 | `Ui::cursorPos` | jinak |
| `GetFontSize` | 0 | 4 | 1 | **5** | 0 | `Ui::lineHeight(FontSpec)` | jinak |
| `GetItemRectMax` | 0 | 2 | 3 | **5** | 0 | `Response::box`, `Ui::lastBox`, `Ui::endGroup` | jinak |
| `GetMousePos` | 0 | 5 | 0 | **5** | 0 | `Input::mouse_pos` | přímo |
| `GetWindowHeight` | 0 | 4 | 1 | **5** | 0 | obdélník panelu z mřížky (`Box::h`) | jinak |
| `IsItemClicked` | 0 | 4 | 1 | **5** | 1 | `Response::clicked`, `Response::secondary_clicked` | jinak |
| `IsItemDeactivated` | 2 | 3 | 0 | **5** | 0 | `Response::deactivated` | jinak |
| `OpenPopup` | 0 | 5 | 0 | **5** | 0 | `Ui::openPopup` | přímo |
| `PopStyleVar` | 1 | 3 | 1 | **5** | 1 | viz `PushStyleVar` | jinak |
| `PushStyleVar` | 1 | 3 | 1 | **5** | 1 | `PanelStyle::padding`, `ButtonStyle::width/height` | jinak |
| `BeginTabBar` | 0 | 4 | 0 | **4** | 0 | viz `EndTabItem` | jinak |
| `BeginTabItem` | 0 | 4 | 0 | **4** | 0 | viz `EndTabItem` | jinak |
| `Checkbox` | 0 | 4 | 0 | **4** | 0 | `Ui::checkbox` | přímo |
| `EndTabBar` | 0 | 4 | 0 | **4** | 0 | viz `EndTabItem` | jinak |
| `EndTabItem` | 0 | 4 | 0 | **4** | 0 | `Ui::tabBar(labels, count, selected)` – obsah záložky kreslí stránka podle `selected` | jinak |
| `IsMouseDoubleClicked` | 0 | 2 | 2 | **4** | 1 | `Input::mouse_double_clicked[]`; na widgetu `Response::double_clicked` | přímo |
| `SetCursorPosX` | 0 | 2 | 2 | **4** | 0 | `Ui::setCursorPos`, `Ui::indent` | jinak |
| `SliderInt` | 0 | 4 | 0 | **4** | 0 | `Ui::sliderInt` | přímo |
| `Spacing` | 0 | 4 | 0 | **4** | 0 | `Ui::spacing` | přímo |
| `TextWrapped` | 0 | 4 | 0 | **4** | 0 | `Ui::textWrapped` | přímo |
| `ArrowButton` | 0 | 0 | 3 | **3** | 0 | `Ui::arrowButton` | přímo |
| `EndPopup` | 0 | 3 | 0 | **3** | 0 | `Ui::endPopup` | přímo |
| `GetMouseDragDelta` | 3 | 0 | 0 | **3** | 1 | `Pointer::drag_delta`; práh tahu je argument `pointer(…, drag_threshold)` | jinak |
| `GetScrollY` | 3 | 0 | 0 | **3** | 0 | `Ui::scrollY` | přímo |
| `Image` | 0 | 0 | 3 | **3** | 0 | `Ui::image(ImageId, box, ImageFit)` | přímo |
| `ProgressBar` | 0 | 3 | 0 | **3** | 0 | `Ui::progressBar` | přímo |
| `RadioButton` | 0 | 2 | 1 | **3** | 0 | `Ui::radio` | přímo |
| `SetNextWindowFocus` | 1 | 0 | 2 | **3** | 0 | `PanelStyle::focus_on_appear`; modal bere fokus sám | jinak |
| `BeginCombo` | 0 | 2 | 0 | **2** | 3 | viz `EndCombo` | jinak |
| `BeginPopup` | 0 | 2 | 0 | **2** | 0 | `Ui::beginPopup` | přímo |
| `BulletText` | 0 | 2 | 0 | **2** | 0 | `Ui::bullet` | přímo |
| `CloseCurrentPopup` | 0 | 2 | 0 | **2** | 0 | `Ui::closePopup` | přímo |
| `Columns` | 0 | 2 | 0 | **2** | 0 | `Ui::beginTable` nebo `grid::Layout` | jinak |
| `Combo` | 0 | 2 | 0 | **2** | 0 | `Ui::combo` | přímo |
| `EndCombo` | 0 | 2 | 0 | **2** | 3 | `Ui::combo(items)`; vlastní obsah seznamu = `beginPopup` + `selectable` | jinak |
| `GetCursorStartPos` | 0 | 0 | 2 | **2** | 0 | počátek panelu = jeho obdélník z mřížky | jinak |
| `GetFrameHeightWithSpacing` | 0 | 0 | 2 | **2** | 0 | `Metrics::frame_height` + `Metrics::item_spacing_y` | jinak |
| `GetTextLineHeight` | 0 | 2 | 0 | **2** | 0 | `Ui::lineHeight` | jinak |
| `GetTextLineHeightWithSpacing` | 0 | 0 | 2 | **2** | 0 | `Ui::lineHeight` + `Metrics::item_spacing_y` | jinak |
| `GetWindowWidth` | 0 | 2 | 0 | **2** | 0 | obdélník panelu z mřížky (`Box::w`) | jinak |
| `IsKeyDown` | 2 | 0 | 0 | **2** | 0 | `Input::keyDown` | přímo |
| `IsMouseDragging` | 1 | 1 | 0 | **2** | 1 | `Pointer::dragging` | jinak |
| `SetNextWindowBgAlpha` | 0 | 0 | 2 | **2** | 0 | `PanelStyle::background_alpha` | jinak |
| `BeginPopupModal` | 0 | 1 | 0 | **1** | 0 | `Ui::beginModal(id, title, ModalOptions)` | přímo |
| `GetColorU32` | 0 | 1 | 0 | **1** | 0 | role `Ink` místo hodnoty barvy | jinak |
| `GetColumnWidth` | 0 | 1 | 0 | **1** | 0 | šířka buňky = `Ui::available().x` uvnitř tabulky | jinak |
| `GetDrawData` | 1 | 0 | 0 | **1** | 1 | snímek okna dělá knihovna (`ITHACA_SCREENSHOT`), aplikace draw data nečte | vnitřek knihovny |
| `GetItemID` | 0 | 1 | 0 | **1** | 0 | číselné id ImGui neexistuje (identita je řetězec); „který widget je aktivní“ říká `Response::active` | nepokryto |
| `GetStyleColorVec4` | 0 | 1 | 0 | **1** | 3 | aplikace hodnoty barev motivu nečte; jmenuje roli (`Ink`) | jinak |
| `Indent` | 0 | 0 | 1 | **1** | 0 | `Ui::indent` | přímo |
| `InputFloat` | 0 | 1 | 0 | **1** | 0 | `Ui::inputFloat` | přímo |
| `InputTextMultiline` | 0 | 1 | 0 | **1** | 0 | `Ui::inputTextMultiline` | přímo |
| `IsAnyItemActive` | 0 | 1 | 0 | **1** | 0 | `Input::any_item_active` | přímo |
| `IsAnyItemHovered` | 0 | 1 | 0 | **1** | 0 | `Input::any_item_hovered` | přímo |
| `IsAnyMouseDown` | 1 | 0 | 0 | **1** | 0 | `Input::mouse_down[]` | jinak |
| `IsItemDeactivatedAfterEdit` | 0 | 1 | 0 | **1** | 0 | `Response::edited` | jinak |
| `IsKeyChordPressed` | 0 | 1 | 0 | **1** | 0 | `Input::shortcut({key, mods})` | přímo |
| `IsKeyReleased` | 0 | 1 | 0 | **1** | 0 | `Input::keyReleased` | přímo |
| `IsMouseHoveringRect` | 0 | 1 | 0 | **1** | 0 | `Box::contains(ui.input().mouse_pos)` | jinak |
| `IsWindowFocused` | 0 | 1 | 0 | **1** | 0 | fokus panelu se nesleduje; zkratky hlídá `Input::shortcut` (mlčí při psaní textu). Doplní se, až budou dvě stránky s klávesami vidět současně | nepokryto |
| `MenuItem` | 0 | 1 | 0 | **1** | 0 | `Ui::menuItem` | přímo |
| `NextColumn` | 0 | 1 | 0 | **1** | 0 | viz `Columns` | jinak |
| `PopClipRect` | 1 | 0 | 0 | **1** | 0 | `Canvas::popClip` | přímo |
| `PushClipRect` | 1 | 0 | 0 | **1** | 0 | `Canvas::pushClip` | přímo |
| `Separator` | 0 | 1 | 0 | **1** | 0 | `Ui::separator`, `Ui::hairline` | přímo |
| `SetKeyboardFocusHere` | 1 | 0 | 0 | **1** | 0 | `Ui::focusNext` | přímo |
| `SetMouseCursor` | 0 | 1 | 0 | **1** | 0 | `Ui::setMouseCursor(CursorShape)` | přímo |
| `SetScrollY` | 1 | 0 | 0 | **1** | 0 | `Ui::setScrollY` | přímo |
| `Unindent` | 0 | 0 | 1 | **1** | 0 | `Ui::unindent` | přímo |
| `CreateContext` | 0 | 0 | 0 | **0** | 1 | kontext ImGui vlastní knihovna | vnitřek knihovny |
| `DestroyContext` | 0 | 0 | 0 | **0** | 1 | kontext ImGui vlastní knihovna | vnitřek knihovny |
| `GetCurrentContext` | 0 | 0 | 0 | **0** | 1 | kontext ImGui vlastní knihovna | vnitřek knihovny |
| `GetFontTexUvWhitePixel` | 0 | 0 | 0 | **0** | 1 | vnitřek štětce (stará knihovna) | vnitřek knihovny |
| `NewFrame` | 0 | 0 | 0 | **0** | 1 | smyčka snímku je v knihovně | vnitřek knihovny |
| `Render` | 0 | 0 | 0 | **0** | 1 | smyčka snímku je v knihovně (`gui::runApp`) | vnitřek knihovny |

### Funkce draw listu

| funkce draw listu | přehrávač | nástroje | fitlab | **celkem** | stará knihovna | náhrada ve `view` | třída |
|---|---:|---:|---:|---:|---:|---|---|
| `AddText` | 52 | 24 | 17 | **93** | 19 | `Canvas::text(at, s, Paint, FontSpec, Align)`, `Canvas::textFit`, `Canvas::label` | přímo |
| `AddRectFilled` | 8 | 51 | 28 | **87** | 25 | `Canvas::rect(box, Paint, radius, corners)` | přímo |
| `AddLine` | 8 | 42 | 10 | **60** | 16 | `Canvas::line` | přímo |
| `AddCircleFilled` | 3 | 19 | 7 | **29** | 15 | `Canvas::disc` | přímo |
| `AddRect` | 2 | 15 | 8 | **25** | 10 | `Canvas::frame` | přímo |
| `AddPolyline` | 0 | 18 | 0 | **18** | 3 | `Canvas::polyline`; tisíce úseček `Canvas::lines` | přímo |
| `AddCircle` | 0 | 1 | 8 | **9** | 1 | `Canvas::circle` | přímo |
| `AddConvexPolyFilled` | 0 | 7 | 0 | **7** | 1 | `Canvas::fill` | přímo |
| `PopClipRect` | 6 | 0 | 0 | **6** | 4 | `Canvas::popClip` | přímo |
| `PushClipRect` | 6 | 0 | 0 | **6** | 4 | `Canvas::pushClip` | přímo |
| `AddImage` | 1 | 0 | 4 | **5** | 2 | `Canvas::image(ImageId, dst, src_uv, alpha)`; svislé převrácení = `src_uv` se zápornou výškou | přímo |
| `ChannelsSetCurrent` | 0 | 4 | 0 | **4** | 0 | `Canvas::setLayer`; karta kolem obsahu v toku `PanelStyle::auto_height` | jinak |
| `AddTriangleFilled` | 1 | 1 | 1 | **3** | 1 | `Canvas::triangle` | přímo |
| `ChannelsMerge` | 0 | 2 | 0 | **2** | 0 | viz `ChannelsSetCurrent` | jinak |
| `ChannelsSplit` | 0 | 2 | 0 | **2** | 0 | viz `ChannelsSetCurrent` | jinak |
| `AddBezierQuadratic` | 0 | 1 | 0 | **1** | 0 | `Canvas::bezier` | přímo |
| `AddRectFilledMultiColor` | 1 | 0 | 0 | **1** | 6 | `Canvas::gradient` | přímo |
| `PathArcTo` | 0 | 1 | 0 | **1** | 1 | `Canvas::arc` | přímo |
| `PathStroke` | 0 | 1 | 0 | **1** | 1 | `Canvas::polyline`, `Canvas::arc` | jinak |
| `AddFontDefault` | 0 | 0 | 0 | **0** | 1 | písma zabudovává knihovna | vnitřek knihovny |
| `AddFontFromMemoryCompressedTTF` | 0 | 0 | 0 | **0** | 3 | písma zabudovává knihovna; aplikace volí roli `Font` | vnitřek knihovny |
| `AddImageRounded` | 0 | 0 | 0 | **0** | 1 | `Canvas::image(…, radius)` | přímo |
| `PathBezierCubicCurveTo` | 0 | 0 | 0 | **0** | 1 | `Canvas::bezierCubic` | přímo |
| `PathClear` | 0 | 0 | 0 | **0** | 1 | `Canvas::polyline` | jinak |
| `PathLineTo` | 0 | 0 | 0 | **0** | 6 | `Canvas::polyline` | jinak |
| `PrimReserve` | 0 | 0 | 0 | **0** | 1 | `Canvas::mesh` | jinak |
| `PrimWriteIdx` | 0 | 0 | 0 | **0** | 6 | `Canvas::mesh` (síť s barvou ve vrcholu jedním voláním) | jinak |
| `PrimWriteVtx` | 0 | 0 | 0 | **0** | 1 | `Canvas::mesh` | jinak |
