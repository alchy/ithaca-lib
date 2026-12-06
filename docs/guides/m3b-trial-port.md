# Brána M3b – zkušební přepis stránky legacy a panelu editoru

Milník M3 dodal kontrakty `view::Ui` a `view::Canvas` odvozené z **inventury** volání
([api/view.md](../api/view.md), část Inventura). Inventura říká, čím se která funkce nahradí; neříká,
jestli se podle toho dá skutečná stránka pohodlně napsat. To ověří M3b: dvě skutečné stránky se
zkušebně přepíšou proti `testkit::RecordingUi`. **Dokud M3b neprojde, kontrakt se nezmrazí a nezačne
M7 ani práce na GUI aplikací** (architecture.md, kap. 10 a O1).

Tento dokument říká, co přesně se přepisuje, které funkce kontraktu to prověří a podle čeho se pozná,
že kontrakt stačí. Samotný přepis dělají úseky `legacy` a `avatar` spolu s agentem B.

## Co se přepisuje

### A. Legacy: stránka PLAY – `app/gui/page_play.cpp` (389 řádků)

Zdroj: `2refactor/ithaca-legacy/app/gui/page_play.cpp`, funkce `playLayout`, `hitCard`, `pagePlay`.
Proč právě tato: je to nejhustší vlastní kreslení přehrávače (52 z 88 volání draw listu přehrávače je
`AddText`) a má netriviální vstup – výtah bank s tahem, dojezdem a klávesnicí.

| Část stránky | Dnes | Co prověří v kontraktu |
|---|---|---|
| rozvržení karet BANKS / LAST HIT / STATUS / pás kláves | `Rect`, `L::Dims`, `gridSpan` | `view::grid` (`Layout`, `takeBottom`), jediný `Box`; bez profilu `compact` |
| karty | `wdg::card(dl, rect, title, dot, subtitle)` | `Ui::card` + `CardStyle` (tečka, podtitul) |
| výtah bank – vstup | `InvisibleButton`, `IsItemActive`, `GetMouseDragDelta(…, drag_slop)`, `IsItemDeactivated`, `io.MousePos` | `Ui::pointer(id, box, drag_threshold)`: `down`, `dragging`, `drag_delta`, `released`, `clicked`, `pos` |
| výtah bank – klávesy | `IsKeyPressed` (šipky, `Enter`, `KeypadEnter`) | `Input::keyPressed(key, repeat)`, `Key::KeypadEnter` |
| výtah bank – dojezd | `motion::Settle::step(io.DeltaTime)` | `Ui::frame().delta` (pohyb sám zůstává v legacy) |
| výtah bank – kreslení | `PushClipRect`, `AddText(font, px, …)` ve třech velikostech, `Brush::chip`, `selectionGlow`, šipka z `AddLine` | `Canvas::pushClip`, `Canvas::text` s `FontSpec` (role × násobek), `Canvas::rect`, `Canvas::glow`, `Canvas::line`; zkrácení `Canvas::textFit` |
| čísla STATUS | `statNum` (`AddText` × 2), držení maxima za okno | `Canvas::text`, `Canvas::textWidth`, `Ui::time()` |
| SUSTAIN, zátěž DSP | `wdg::softBar`, `wdg::sparkline` | `Ui::meter`, `Ui::sparkline` |
| LAST HIT | `wdg::dynamicsBar` (zůstává v legacy) | hudební widget napsaný jako funkce nad `Canvas&` (`gradient`, `rect`, `glow`) |
| pás kláves | `wdg::keyStrip` s barvou vrstvy na klávesu | funkce nad `Canvas&`; **barva z dat** `Paint::data` s průhledností |
| data | `ctx.host`, `ctx.panels.snap`, `ctx.requestBankReload` | fasáda `PlayerHooks`: `ISnapshotSource<PlayerState>` + `requestInstrument(location)` |

Rozsah přepisu: celá `pagePlay` včetně `keyStrip` a `dynamicsBar` jako funkcí nad `Canvas`. Vlna na
pozadí (`screen.cpp`) součástí není – patří do `Ui::backgroundCanvas()` + `Canvas::mesh` a ověří se
samostatným malým pokusem, protože na ní stojí O9.

### B. Legacy doplněk: stránka parametrů – `app/gui/page_params.cpp`, funkce `pageParams`

Jen pokud A projde bez mezer. Prověří to, co PLAY neobsahuje: `Ui::paramPanel` nad adaptérem
`IParamPage` → `hooks::IParamSet` (vypínač, volič, jména hodnot, výchozí hodnota od banky), vlastní
posuvník rolování (`scrollY` / `setScrollY` / `scrollMaxY`), pravý klik a dlouhý stisk pro učení CC
(`ParamPanelEvent::secondary_clicked_index`, `row_extra` pro značku „CC 74“) a grafy stránky
(`PlotView` → `Canvas::plotFrame`, `plotCurve`, `gradient`, `triangle`).

### C. Editor: panel fitu – `nastroje/fitlab/app/gui_tabs.cpp` a `gui_rysy.cpp`

Zdroj: `2refactor/ithaca-avatar3/nastroje/fitlab/app/`. Samotné `gui_rysy.cpp` má jen 11 volání ImGui
(téměř vše je kreslení překryvu), proto se přepisují dva kusy téhož panelu:

| Kus | Dnes | Co prověří v kontraktu |
|---|---|---|
| `RysyPanel::drawFitTab` (`gui_tabs.cpp:300`) | `ctl::Eyebrow`, `TextToggle`, `SmallButton`, `SameLine`, `fittedText`, `ctl::Button(label, emphasised, enabled)` | tok: `eyebrow`, `toggle`, `smallButton`, `sameLine`, `textFit`, `button` + `beginDisabled`; dvojjazyčné `T(en, cz)` → jeden anglický klíč |
| `RysyPanel::drawJob` (`gui_tabs.cpp:332`) | vlastní běžící pruh z `AddRectFilled` + tlačítko ZRUŠIT, `kill(-pid)` | **zmizí ze stránky**: `Ui::jobList` / `progressBar(-1)` nad `hooks::JobInfo`; zrušení je příkaz fasády. Tlačítko FIT se nezamyká modálně – `beginLocked(lock)` jen nad daty fitu |
| `RysyPanel::drawFramesCard`, `drawErrorsCard` (`gui_tabs.cpp:363`, `383`) | `pagerRow`, `Selectable`, dva sloupce přes `SameLine(x)` / `SetCursorPosX`, barva podle zlepšení chyby | `pager`, `selectable`, `sameLineAt` nebo `beginTable`; `textInk` s rolí i s barvou z dat; `lineHeight` |
| `segRow`, `pagerRow` (`gui_tabs.cpp:30`, `65`) | ručně kreslené widgety | `Ui::segmented`, `Ui::pager` – ověřit, že stačí bez úprav |
| `RysyPanel::drawViewport` (`gui_rysy.cpp:549`) – jen 2D překryv | `AddImage` s výřezem UV, model jako textura s průhledností a převráceným UV, `AddCircle` / `AddCircleFilled` / `AddLine` v barvách z dat, popisek v rámečku | `Canvas::image(id, dst, src_uv, alpha)`, `circle`, `disc`, `line` s `Paint::data`, `rect` + `text`; 3D model se zatím nahradí obrázkem (`ImageId`) – viewport je M8 |
| data | `job_`, `r_`, `evals_`, podproces spouštěný z panelu | fasáda kroku: `IStateStream<FitState>`, `ICommandQueue<FitCommand>` nebo typované metody, `listJobs` |

## Jak se přepisuje

1. Přepis žije v cílovém repozitáři (`ithaca-legacy-wlib`, `ithaca-avatar-editor-wlib`) ve větvi
   zkušebního přepisu, ve složce stránek GUI. Starý kód v `2refactor/` se nemění.
2. Stránka vkládá jen `ithaca/view/*`, `ithaca/hooks/*` a svou fasádu. Fasáda se pro pokus napíše
   jako rozhraní + falešná implementace (`testkit::Fake*`); skutečný engine se nepřipojuje.
3. Test: `RecordingUi` → golden přepis aspoň dvou stavů (klidový a „s daty“: načtená banka a znějící
   klávesy; načtený fit a běžící úloha) + skripty vstupu (tah výtahu a dojezd, `Enter`, klik na
   snímek, zrušení úlohy).
4. Vedle přepisu se vede **seznam mezer** (soubor `m3b-gaps.md` v cílovém repozitáři a položka
   `api-items` úseku `lib` v orchestrátoru). Každá mezera má: řádek starého kódu, co nejde zapsat,
   navržená funkce nebo pole. Agent B mezery doplní do `view`, `RecordingUi` a `ProbeCanvas` a
   stránka se dopíše.
5. Po vzniku vrstvy `gui` (M6) se tytéž stránky pustí i v okně a porovnají se snímkem starého okna
   (`ITHACA_SCREENSHOT`) – to už je kontrola vzhledu, ne kontraktu.

## Podle čeho se pozná, že kontrakt stačí

Brána je splněna, když platí vše:

- [ ] obě stránky (A a C) se přeloží **bez ImGui, SDL a OpenGL** – s `ITHACA_LIB_WITH_GUI=OFF`;
- [ ] ve zdrojích stránek není žádné `#include` mimo `ithaca/view`, `ithaca/hooks` a vlastní fasádu
      (hlídá `layers.json` cílového repozitáře);
- [ ] golden přepisy odpovídají a jsou v repozitáři; přepis je stabilní mezi dvěma běhy;
- [ ] každý vstup staré stránky má skript a test: tah výtahu nenačte banku dřív než po ustálení,
      klepnutí načte hned, `Enter` i `KeypadEnter` načtou výběr; zrušení úlohy pošle příkaz;
- [ ] žádný kus staré stránky nezůstal „dočasně vynechaný“ – co se nepřepsalo, je v seznamu mezer;
- [ ] **seznam mezer je prázdný** (každá položka je buď doplněná v knihovně, nebo vědomě odmítnutá s
      důvodem zapsaným v orchestrátoru);
- [ ] stránka není delší než dnes o víc než třetinu (PLAY má 389 řádků) – výrazně delší přepis
      znamená, že v kontraktu chybí hotový celek;
- [ ] pohledy modulů (`vpiano_views.cpp`, `vepiano_views.cpp`, `voiki_views.cpp`) se proti novému
      `canvas.h` přeloží po změně cesty vkládání a odstranění 8 větví `compact()` a projdou testem
      shody s `ProbeCanvas`.

Po splnění: zmrazení `view::Ui` a `view::Canvas` (od té chvíle se funkce jen přidávají), zápis do
orchestrátoru a start M7.

## Kde čekám mezery (odhad před přepisem)

1. **Text na plátně.** `AddText(font, px, …)` s libovolnou velikostí v pixelech je nejčastější volání
   draw listu (93× v aplikacích). `FontSpec` má roli × násobek a `size_px`; ukáže se, zda stránky potřebují i svislé
   zarovnání na účaří nebo měření výšky jinak než `lineHeight`.
2. **Míchání toku a přesného umístění** (`SetCursorScreenPos` 90×, `Dummy` 98×). Fitlab skládá řádky
   ručně; přepis na mřížku je čistší, ale je to přepis, ne převod.
3. **Tah s dojezdem** (výtah bank): `Pointer` hlásí `released` a `clicked` – ověřit, že „klepnutí bez
   tahu“ a „puštění po tahu“ jdou spolehlivě rozlišit i při prahu tahu.
4. **Hotové celky.** `paramPanel` proti skutečné stránce parametrů legacy (měřič, volič, graf vedle
   ovladačů) a `jobList` proti úlohám editoru (log, řetěz kroků).
5. **Vzhled.** `RecordingUi` má jen jednoduché rozvržení; že přepsaná stránka vypadá jako dnes, ukáže
   až okno (M6). Kontrakt popisuje co, ne jak přesně.
