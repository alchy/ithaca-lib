# HANDOVER – projekt Ithaca (stav 2026-12-06, odpoledne)

Předávací zpráva hlavního koordinátora. Zadání projektu je v `CLAUDE.md` v tomto adresáři; rozhodnutí
uživatele jsou v orchestrátoru (`http://127.0.0.1:7277`, záložka Rozhodnutí) a v paměti
`~/.claude/projects/-Users-j-Projects-ithaca-lib/memory/` (čti `MEMORY.md` jako první).

Soubor je na žádost uživatele v Gitu (`ithaca-lib`, `main`). Poslední aktualizace: 2026-12-06 15:45. **Aktuální stav
je v oddílech 9.1 a 9.2 na konci**; oddíly 2, 3 a 7 popisují stav v okamžiku prvního předání (dopoledne) a jsou
místy překonané – při rozporu platí oddíl 9.

## 1. Pravidla, která platí pořád

- Komunikace česky; otázky po jedné; shrnutí a otázky číst nahlas: `say -v Zuzana "…"` jako samostatné
  volání na pozadí.
- Nejvýš 7 ze 14 jader pro všechny procesy projektu dohromady (každému agentovi dát strop vláken).
- Priorita (kvůli kreditům): **avatar editor, části bez GUI**. Migrace legacy a okna jsou pozastavené.
  Okna, až na ně dojde, zadávat levnějšímu modelu (Opus).
- Zpětná kompatibilita se starými vlastními formáty se nedrží, žádné převodníky. Výjimka: banky třetích
  stran (E-MU, Nord) – čtení zůstává.
- Chyby opravovat rovnou, bez dotazu; jen ohlásit.
- Před stavbou nové metody projít sousední projekty (`~/Projects/ithaca-avatar4`, `proposal-eye`, VOIKI,
  `2refactor/…`) – jen číst.
- První prohlídka každého náhledu je na koordinátorovi; do galerie orchestrátoru jdou jen prohlédnuté
  náhledy s popisem vad. Agenti do galerie nic nedávají.
- Nikdy neměnit `2refactor/`, `3rd-party/`, `proposal-eye/`, `proposal-asset-models/`; nespouštět ani
  nezastavovat služby na portech 7288 a 8775. V repozitáři editoru pracovat ve worktree, stage jen
  jmenované soubory.
- Identifikátory anglicky; komentáře v kódu česky bez diakritiky; dokumentace česky s diakritikou;
  hlavička souboru `@component`, `@purpose`, `@depends`; lint `python3 orchestrator/codemap.py --root . --lint`.
- Orchestrátor: `python3 orchestrator/orchestrator.py --project <project.json> start|status` (testy nástroje
  `python3 orchestrator/orchestrator.py test`); klient `… --project <project.json> client post …`.
  Pozor: `api-items` nemá pole `stream`; `journal.status` přijímá `done`, `blocked` (ne `paused`);
  u `previews` dávat absolutní cestu a `stream`.

## 2. Stav repozitářů

### ithaca-lib (`main` pushnut, poslední `ab344eb`)
- Hotové a ověřené: jádro, logger, util, io, artefakty (+ Python `ithaca_artifact`), háčky, úlohy, procesy,
  workflow, porty a adaptéry zvuku a MIDI, renderer OpenGL 3.3, hostitel okna, celé `view::Ui` (114) a
  `Canvas` (40), pomocné funkce CMake, orchestrátor. 111/111 testů, lint 0.
- Chybí: 3D pohled a stereoskopický split-screen (čtvrtý pilíř), hotové widgety, port videa.
- Neověřeno: Windows, viditelné okno (běželo jen skryté), zvuk a MIDI na skutečném zařízení, stažení
  knihovny z GitHubu při chybějící lokální složce.
- Drobnosti z `hello-gui`: zarovnání čísla u posuvníku `VOICES`, stavový řádek nesahá přes celou šířku.
- Známá chyba: `io::workDirPath` odmítá jména s mezerou (legacy má obejití `tooling::workDir`).

### ithaca-legacy-wlib (`main` pushnut, poslední `ccd0faa`) – POZASTAVENO
- Hotové: `sdk/`, `host/`, pět efektů, moduly `sampler`, `vpiano`, `vepiano`, `voiki`, `testtone`, analýza,
  nástroje, zvuk a MIDI ve vrstvě běhu, modulové wrappery. 73/73 testů.
- Zvuk: EP1 bit po bitu shodný se starým repozitářem; sampler má po opravě offline renderu nový otisk
  `9460f912d9a7224e63b471a114a8135c` (`docs/reference-renders.md`).
- Zbývá (orchestrátor, deník id 86): čas na audio vlákně, dělení `sampler/loader/`, `PlayerHooks` a
  `tooling::Job`, soupis vrstev starých vlastních formátů k odstranění, dohledání čtečky E-MU, okna, `.ps1`,
  referenční fráze sampleru, ve které znějí všechny noty (dnes zní jen C).

### ithaca-avatar-editor-wlib (`main` pushnut, poslední `dc68417`)
- Na `main`: kontrakty `docs/protocols/`, plán úst `docs/modules/mouth-plan.md`, zuby `3rd-party/assets/teeth_v1`,
  `modules/extract/` (video → nový projekt; 43 testů), `modules/deform/` (dosednutí dvou okrajů; 47 testů).
- Větve ve worktree (nezačleněné):
  - `.worktrees/mouth`, větev `mouth` – sledování rtů (3a), model tvarů (3b), rozpracovaný fit na obraz (3c).
  - `.worktrees/canvas`, větev `canvas` – plátno UV a geometrický základ textury (rozpracováno).
  - `.worktrees/deform`, větev `deform2` – oprava skluzu, švu a rychlosti dosednutí (rozpracováno).
  - `.worktrees/convert`, větev `extract` – začleněno; `.worktrees/contracts` slouží ke slučování do `main`
    (postup: v `contracts` `git merge --ff-only main`, `git merge --no-ff <větev>`, pak v hlavním checkoutu
    `git merge --ff-only contracts` a `git push`).
- Výstupy v bance (staré projekty nedotčené): `/Users/j/AvatarBanks/113-richie.extract` (extrakce),
  `/Users/j/AvatarBanks/113-richie.v2` (zapsal do ní dočasný adaptér agenta plátna – sjednotit názvy).

## 3. Rty – kde přesně jsme (nejživější část)

Rozhodnutí M17–M25 (orchestrátor): obrys z masky a* jako vodítko; kodér řídí spliny; póza hlavy z bodů
obličeje, tvar v čelní soustavě hlavy; fit jako plynulá dráha v čase s mezí úhlové rychlosti; amplituda a*
rozlišuje rty / jazyk / zuby / dutinu; dosednutí se předpočítá a nahradí tabulkou nebo sítí.

- 3a (sledování hran, celý klip `113-richie`, 15 027 snímků): čelní snímky sedí (34 ze 40 kontrolních).
  Příčina čelních selhání (8880, 5040; 147 snímků): ujetý koutek otočí celou soustavu; soustava úst se
  v čase nefiltruje.
- 3b (lineární model, 9 os; kodér 16 765 parametrů): kodér na skutečných selháních nepomohl (nevidí obraz).
  Osa 5 je póza, ne tvar.
- 3c (fit os na obraz, rozpracováno): vnější obrys lepší, jistota konečně odděluje (0,01 × 0,70). Známé vady
  mezistavu: zplošťuje otevření úst (~0,5), na dobrých snímcích volnější než 3a, vnitřní dolní okraj jde
  přes jazyk, na natočených snímcích zářez v horním rtu.
- Póza hlavy (`out/mouth/113-richie/head_pose.113-richie.artifact.json`): na čelních snímcích sedí na pár px;
  při natočení podhodnocuje yaw (−26° × odhad −34°), při rychlém náklonu se opožďuje (klouzavý průměr 0,3 s,
  vzorky po 3 snímcích).
- Zkušební obrázky koordinátora: `orchestrator_data/keep/lipvideo/` (`pose_projection.png`,
  `red_amplitude.png`, `example_11922.png`, `fit_tongue_11916_11924.png`, `f8880.png`).

## 4. Co je složité a nezvládnuté (na silnější model)

1. **Fit rtů na obraz jako dráha v čase** (M20–M23): společný fit pózy, soustavy úst a os tvaru; robustní
   dráha s mezí rychlosti; tvar v čelní soustavě; zakryté úseky (jazyk); zachování rychlých pohybů
   (sevření rtů 1–2 snímky). Zatím nepřekonal 3a na dobrých snímcích.
2. **Přesnost pózy hlavy při natočení nad ~20°** a při rychlém pohybu.
3. **Dosednutí rtů: skluz** – horní ret přejede dolní místo aby se zastavil; šev ve středové ose; skoky
   pojistky. Na válcích funguje, na ústech ne.
4. **Nosné spliny na celé hlavě** (jádro etapy 1: kotvy jako řídicí body splin, dvouvrstvé kotvy
   lebka/tkáň, hlídač sítě) – nezačato; prototyp jen na rtech.
5. **Chybí pravda pro měření**: žádné ručně opravené křivky; „špatně“ se posuzuje na stejném kanálu, který
   se sleduje.
6. **3D pohled v knihovně + první obrazovka editoru „Fit a kotvy“** – nezačato.
7. **Vlastní síť pro texturu** (okluze, světlo) nad geometrickým základem – nezačato.
8. **Tabulka / síť pro dosednutí** (M24, M25) – až po opravě bodu 3.
9. Vnitřní strana rtů, zuby a jazyk ve 3D, usazení lebky – nezačato.

## 5. Co může dělat levnější model (jednoduché, ohraničené)

Každý úkol: vlastní worktree nebo větev, nejvýš 1–2 vlákna, nepushovat, výsledek ohlásit; náhledy jen na disk.

1. **Kontrakty**: zapracovat sepsané návrhy do `docs/protocols/` (zdroje: `.worktrees/mouth/out/mouth/113-richie/report/contract_changes.md`,
   `.worktrees/convert/out/extract/contract_changes.md`, `.worktrees/canvas/out/canvas/contract_changes.md`,
   sedm návrhů k `mesh-integrity.md` z předávací zprávy modulu deform – viz `docs/api/deform.md`);
   přegenerovat ukázky ve `fixtures/` přes `ithaca_artifact`.
2. **Extrakce**: doplnit důvod vyřazení `bad_fit` do kontraktu a kódu, jistoty oříznout na 0–1, pustit
   `track` na `011-model-intro` celý a uložit kontaktní listy.
3. **Sjednotit názvy výstupních složek v bance** (`.extract` × `.v2`) podle `project-layout.md` a opravit
   cesty v dokumentaci (staré projekty neměnit, nic nemazat bez dotazu).
4. **hello-gui**: dvě drobnosti (zarovnání čísla u `VOICES`, šířka stavového řádku) + nový snímek.
5. **Knihovna**: `io::workDirPath` přijme jména s mezerou (test), pak odstranit obejití v legacy.
6. **Legacy** (jen když uživatel uvolní prioritu): soupis vrstev starých vlastních formátů; dohledat čtečku
   E-MU a její test; referenční fráze sampleru se všemi notami; `.ps1` protějšky wrapperů (bez ověření).
7. **Dokumentace**: mapa kódu a stránky modulů editoru (`docs/modules/`), README repozitáře editoru
   s přehledem modulů a příkazy.
8. **Rty – nástroje**: skript, který pro zadané snímky vyrobí řadu sousedních snímků s amplitudou a* a třídami
   (podle `orchestrator_data/keep/lipvideo/` a mého postupu), a skript pro ruční označení pravdy na 40
   kontrolních snímcích (klikání bodů v matplotlib, uložení JSON) – připraví bod 5 z oddílu 4.
9. **Testy** tam, kde chybí: `modules/deform` pomalé případy označit a popsat; `modules/extract` syntetický
   test pro `lost`.

Levnějšímu modelu NEDÁVAT: body z oddílu 4, změny architektury, slučování do `main` bez vlastního čistého
buildu a testů.

## 6. Jak navázat

1. `python3 orchestrator/orchestrator.py --project <project.json> status` (případně `start`); přečíst poslední záznamy deníku (proud 20 = avatar,
   10 = legacy) a rozhodnutí M17–M25.
2. Zkontrolovat větve `mouth`, `canvas`, `deform2`: `git log --oneline -5`, `git status --short`, pustit testy
   (příkazy v doplňku níže), prohlédnout náhledy, teprve pak slučovat.
3. Pokračovat bodem 1 z oddílu 4 (fit rtů), souběžně bod 3 (skluz) a bod 4 (spliny na hlavě).

## 7. Doplněk po doběhnutí agentů

### 7.1 Agenti na Opusu spuštění při předání (běží samostatně, zprávy píší do `orchestrator_data/handover/`)

| Práce | Kde | Zpráva |
|---|---|---|
| Kontrakty: zapracovat návrhy změn, nové stránky formátů, ukázky | editor, `.worktrees/contracts`, větev `contracts` | `orchestrator_data/handover/contracts.md` |
| Rty: nástroj pro ruční pravdu (`label`, `score`) a diagnostické řady (`strip`) | editor, `.worktrees/liptools`, větev `liptools` (z `mouth`) | `orchestrator_data/handover/liptools.md` |
| Knihovna M8: 3D pohled, stereoskopický split-screen, `hello-3d`, drobnosti `hello-gui`, `io::workDirPath` s mezerou | ithaca-lib, vlastní worktree pod `.claude/worktrees/` | `orchestrator_data/handover/lib-m8.md` |

Nic z toho není ověřené koordinátorem. Před začleněním: čistý build, testy, lint, prohlídka snímků.
Uživatel má pro Opus dost prostoru – další body z oddílu 5 lze zadávat stejným způsobem.

### 7.2 Plátno a textura (větev `canvas`, nezačleněno)

- Commity `900bc34`, `57b3d98`, `5a65505`, `7532a29`, `aeb9c8d`; 39 testů (19 canvas, 20 texture), lint 0 – podle agenta,
  koordinátor testy nepouštěl.
- Rozbalení (Head1919): 0 převrácených, žádný šev přes obličej, úhly p95 22°, pokrytí plátna 0,71, 7–15 s.
- Textura 4096², 48 snímků: pokrytí 0,50 (113; obličej 0,66) a 0,76 (011; obličej 0,94); ~4–5 minut, 3,7–4,1 GB paměti.
- Export PNG + JSON a zpětné načtení (test jen synteticky).
- Prohlédnuto koordinátorem (galerie, `orchestrator_data/keep/canvas/`): 113 zepředu sedí; z boku švy u uší a na krku
  (vlasy a pozadí, chybí maska). 011: tónová hranice přes tvář, rozmazané oči.
- **Textura je promítnutá na STARÝ fit hlavy**: `head.obj` starého projektu (fit starého editoru z jednoho snímku)
  a pózy ze starého `kamera.json`, přes dočasný adaptér. Uživatel potvrdil pohledem: tvar lebky neodpovídá videu.
  Krok není hotov – po novém fitu hlavy (oddíl 4, bod 4) se textura přepočítá; obrys hlavy proti videu ověřit
  ztrátou obrysu z avatar4.
- **Škoda v bance**: adaptér agenta přepsal v `/Users/j/AvatarBanks/113-richie.v2` soubory `project.json` a
  `sources/113-richie.source.artifact.json` (patřily extrakci). Čistý výstup extrakce je v `113-richie.extract`.
  Vstupy plátna jsou v `<projekt>.canvas/` (dočasné). Staré projekty nedotčené. K úklidu: rozhodnout o `.v2`
  (nic nemazat bez dotazu uživatele).
- Spuštění: `.venv/bin/python -m modules.canvas.cli …`, `-m modules.texture.cli …`, `-m pytest modules`
  (viz `docs/modules/canvas.md`, `texture.md`). Rozpory s kontraktem: `out/canvas/contract_changes.md` (25 bodů).
- Pro levnější model: časový rozestup ve výběru snímků; `polygon_uv` do přílohy; test adaptéru; `holdout_lab_error`;
  anatomičtější hranice oblastí; maska vlasů a pozadí pro uši a krk.

### 7.3 Dosednutí (větev `deform2`, nezačleněno)

- Jediný commit `84f6cf1` – jen dokumentace (`docs/api/deform.md`, oddíl „Rozpracováno na větvi deform2“). **Kód jádra
  se nezměnil.**
- Změřeno: 5 mm = 36,5 s, 424 iterací, detekce 88 %. Šev: řešič je souměrný (souměrný vstup → souměrný výstup);
  výřez Head1919 je sám nesouměrný o 0,049 mm a řešič to zesílí na 0,13–0,15 mm (prahové chování detekce).
- Návrhy (neověřené): tření – zkrácení pohybu ≥ tření × využitá poddajnost × tečný podíl; pojistka má krátit
  přírůstek stlačení, ne strop.
- Pro levnější model: test souměrnosti, výstup `delta` + příznak kontaktu, měření chyby interpolace 0–9 mm, obnova
  náhledů. Tření, pojistka a zrychlení detekce chtějí silnější model.

### 7.4 Rty 3c (větev `mouth`)

**OPRAVA (měření celých úseků doběhlo až po předání): 3c zatím NENÍ lepší než 3a.** Tabulka z 4800–5100 níže byla
příznivější než celé úseky. Celý klip nepouštět. Zdroj: `report/3c/table.md`, `metrics.json`, commit `97dc0e2`.

| úsek | varianta | pohyb obrazu medián / p90 px | skoky nad prahem | nesmyslné tvary | vrcholy otevření |
|---|---|---|---|---|---|
| 4800–6600 | 3a uložený tvar | 0,32 / 1,52 | 136 | 158 | 1,000 |
| 4800–6600 | 3c bez pózy | 0,37 / 1,89 | 197 | 0 | 0,978 |
| 4800–6600 | 3c s pózou | 0,37 / 1,94 | 241 | 0 | 0,978 |
| 12450–12840 (natočeno) | 3a uložený tvar | 0,43 / 2,12 | 37 | 74 | 0,997 |
| 12450–12840 | 3c bez pózy | 0,59 / 3,26 | 286 | 0 | 0,975 |
| 12450–12840 | 3c s pózou | 0,64 / 3,93 | 466 | 0 | 0,968 |

- Horší než 3a: skoky, pohyb obrazu p90, horní vnější okraj (1,5 × 1,0 px). Lepší: nesmyslné tvary (0), vnitřní horní
  okraj, podezřelé koutky (6 → 2 a 26 → 3 snímky). Póza na natočeném úseku škodí (víc skoků než bez ní).
- Pravděpodobné příčiny (neověřené): tvar se po snímcích nehladí (chybí dráha os tvaru), póza jen na každém třetím
  snímku a podhodnocuje natočení, maska na natočených snímcích přetéká.
- Rychlost 137 ms/snímek (natočený úsek 227 ms).
- Agent `mouth-runs` (Opus) dostal místo běhu celého klipu diagnostiku skoků (podle křivky, polohy, vzorku pózy,
  natočení, parametru) – výsledek v `orchestrator_data/handover/mouth-runs.md`.

**Rozbor skoků (agent `mouth-runs`, větev `mouth-runs`, commity `4378da6`, `bd3df8e`, `7e5f2fd`; neověřeno koordinátorem):**
- Nejpravděpodobnější příčina: dráha vylučuje snímky PO JEDNOTLIVÝCH PARAMETRECH. Když fit na snímku selže, vyloučí se
  jen náklon; chybný střed a šířka ze stejného selhání projdou a dráha je kopíruje (odchylka středu y od mediánu
  sousedů 0,039 × 0,003 jinde). Dvojice s nahrazenou polohou nesou 144 z 241 a 393 z 466 skoků. Vede poloha úst
  (střed y, pak x) a osy tvaru 1–2.
- Další vlivy: natočení hlavy ≥ 15°, start ze středního tvaru ve 2. průchodu; vzorky pózy po 3 snímcích jen málo.
- Míra skoků ve výřezu 3a zvýhodňuje 3a (jeho koutky v něm stojí); ve výřezu pózy hlavy 362 × 431 a 141 × 305.
- Na 3 snímcích je dráha náklonu NaN. U 5444→5445 a 5530→5531 obraz náhle mění měřítko (střih/zoom?) – neověřeno.
- Oprava pro silnější model: selhání snímku vylučovat jako celek (všechny parametry soustavy úst najednou),
  start 2. průchodu z dráhy/souseda, ošetřit NaN, střihy ve videu detekovat a dráhu na nich přerušit.
- Výstupy: `.worktrees/mouth-runs/out/mouth/113-richie/report/3c-runs/` (videa, listy, `jumps/`).

Starší údaje z okamžiku předání:

- Commity `fb5e102`, `97dc0e2` (nepushnuto, nezačleněno); 94 testů a lint 0 – podle agenta, koordinátor nepouštěl.
- Měřeno jen na úseku 4800–5100 (301 snímků), před posledními třemi úpravami kódu:

  | | skoky nad prahem | vrcholy otevření | hrany px (horní, dolní, vn. horní, vn. dolní) | nesmyslné tvary |
  |---|---|---|---|---|
  | 3a uložený tvar | 15 | 0,997 | 1,0 / 1,0 / 2,5 / 2,0 | 26 |
  | 3c bez pózy | 31 | 0,990 | 1,0 / 1,0 / 2,0 / 1,5 | 0 |
  | 3c s pózou | 11 | 0,985 | 1,0 / 0,5 / 2,0 / 1,5 | 0 |

  Zploštění otevření úst z první zkoušky je tedy pryč. Běh 4800–6600 a 12450–12840 při ukončení ještě běžel;
  pokud doběhl, je v `report/3c/table.md` a `metrics.json`.
- Hotové: póza hlavy z 9 bodů (medián chyby 2,76 px); dráha polohy, šířky a náklonu úst s testem skoku tam a zpět
  a vazbou na hlavu (M21 část 1, M22); schod amplitudy a* a podíly ploch jazyka, zubů a dutiny (M23).
- Nepotvrdilo se: po přepočtu modelu do čelní soustavy nesouměrná osa nezmizela (podíl 1,37 % → 1,11 %, korelace
  s natočením 0,50). Jistota 3c na 301 snímcích neodděluje líp než 3a.
- Prohlédnuto koordinátorem (`report/3c/contact_sheet_1.png`): 4297 opraven; 12594, 13026, 13830 mají lepší vnitřní
  okraje, ale dolní vnější okraj vlevo přetéká mimo ret; 11922 vnitřní dolní okraj už nejde přes jazyk. Listy 2 a 3
  a video `fit_4800_5100.mp4` koordinátor neprohlížel.
- Neudělané: dráha os tvaru, celý klip a artefakt `lip_fit`, počet zlomů po fitu (ve 3a 147), 16 namátkových
  vyloučených snímků, pojistka ve 3a, označení zakrytého úseku, klidový tvar ze sítě jako prior, perspektivní póza
  a další body (yaw nejspíš podhodnocen: 13026 −27,8° × −34°), rychlá póza (12120).
- Spuštění: `docs/modules/mouth-image-fit.md`, kap. 1. Testy: `.venv/bin/python -m unittest discover -s modules/mouth/tests -t .`
- Pro levnější model: spustit úseky a celý klip (`--write`), doplnit tabulky do dokumentace, podpříkaz pro video,
  přeměřit meze dráhy na delším úseku, list 16 vyloučených snímků.

## 8. Přesné zadání pro agenty na Opusu (co, kde, v jaké větvi)

Tento oddíl má přednost před obecným seznamem v oddílu 5. Agent na Opusu si vezme **jeden** úkol z tabulky 8.3,
založí si přesně uvedenou větev a worktree a nesahá na nic mimo sloupec „Smí měnit“.

### 8.1 Společná pravidla pro každého agenta na Opusu

- Nejdřív přečíst `~/Projects/ithaca-lib/CLAUDE.md` a oddíly 1, 2 a 8 tohoto souboru.
- Pracovat **jen ve vlastním worktree na vlastní větvi** z tabulky. Nikdy v hlavním checkoutu, nikdy přímo na
  `main`, `mouth`, `canvas`, `deform2`, `contracts`, `liptools`, `extract`.
- **Nepushovat a nic nezačleňovat** (žádný merge do `main` ani do cizí větve). Začlenění dělá koordinátor po
  vlastním čistém buildu, testech, lintu a prohlídce náhledů.
- Stage jen jmenované soubory (nikdy `git add -A`). **Průběžně commitovat** (pokyn uživatele): po každém logickém
  kroku, i rozdělaném (`WIP` + co chybí), nejpozději po půlhodině práce. Před odevzdáním zprávy musí být
  `git status --short` čistý (kromě ignorovaných výstupů `out/`, `.venv/`, modelů a dat); do zprávy patří
  `git log --oneline <základ>..HEAD` a výpis `git status --short`.
- Nikdy neměnit `2refactor/`, `3rd-party/`, `proposal-eye/`, `proposal-asset-models/`; nespouštět ani nezastavovat
  služby na portech 7288 a 8775.
- V `/Users/j/AvatarBanks/` jen číst; zapisovat pouze do **vlastní nové složky** `<projekt>.<jméno úkolu>/`
  (např. `113-richie.extract2/`). Do `*.v2`, `*.extract`, `*.canvas` ani do starých projektů nezapisovat a
  nic nemazat.
- Kontrakty v `docs/protocols/` nemění nikdo kromě úkolu „kontrakty“ (už běží). Ostatní píší návrhy do
  `out/<modul>/contract_changes.md` ve svém worktree.
- Nejvýš **1 vlákno** procesoru na agenta (`OMP_NUM_THREADS=1`, `cv2.setNumThreads(1)`; build `ITHACA_JOBS=2` jen
  tam, kde je to v tabulce). GPU nepoužívat.
- Náhledy jen na disk do `out/…` ve vlastním worktree; do galerie orchestrátoru nic.
- Identifikátory anglicky; komentáře česky bez diakritiky; dokumentace česky s diakritikou; hlavička souboru
  `@component`, `@purpose`, `@depends`; lint `python3 ~/Projects/ithaca-lib/orchestrator/codemap.py --root . --lint` = 0 chyb.
- Chyby ve vlastním rozsahu opravit rovnou; chyby mimo rozsah jen popsat ve zprávě.
- Na konci zapsat zprávu (česky, do 300 slov) do `~/Projects/ithaca-lib/orchestrator_data/handover/<jméno úkolu>.md`:
  větev a commity, co je hotové a ověřené (skutečné počty testů), co je rozdělané, příkazy ke spuštění, cesty
  k výstupům, co je neověřené.

### 8.2 Už běží – NEBRAT a nesahat na jejich větve

Spuštěno koordinátorem 2026-12-06 při předání (zprávy v `orchestrator_data/handover/`): `extract2`, `deform-tools`,
`canvas-mask`, `mouth-runs` – v tabulce 8.3 jsou tedy OBSAZENÉ; volné zůstávají `docs-editor` a `legacy-l4`.
Doběhly (commitnuto, nezačleněno): `extract2`, `deform-tools`, `mouth-runs`. Navíc spuštěn `deform-precision`
(větev `deform-precision` z `deform-tools`, worktree `.worktrees/deform-precision`): zpřesnění rovnováhy řešiče
dosednutí (šum pod 0,01 mm) a nové měření interpolace; smí měnit `core/contact.py`, ale ne tření ani detekci.
Slučuje se: `deform-tools` → `deform2`, pak `deform-precision` → `deform2`.

| Úkol | Repozitář | Větev | Worktree |
|---|---|---|---|
| kontrakty – DOBĚHLO, commity `295f558`, `5fc5ba5`, stav čistý; nezačleněno a neověřeno koordinátorem. Kontrakty jsou teď ve verzi 2, ale všechny zapisovače v modulech píšou verzi 1 (rozpor k dořešení při slučování). 12 otevřených otázek pro uživatele je v `orchestrator_data/handover/contracts.md` | avatar editor | `contracts` | `.worktrees/contracts` |
| liptools (ruční pravda rtů, diagnostické řady) – DOBĚHLO, commit `8aa9783`, 106 testů podle agenta; koordinátor prohlédl jen pás `strip_11922.png` (výřez sleduje ústa, třídy odpovídají); okno pro označování nikdo nespustil na obrazovce; `matplotlib` chybí v `requirements.txt`; zpráva `orchestrator_data/handover/liptools.md` | avatar editor | `liptools` (z `mouth`) | `.worktrees/liptools` |
| lib-m8 (3D pohled, stereo, `hello-3d`, drobnosti `hello-gui`, `io::workDirPath`) | ithaca-lib | `worktree-agent-a3f48b775843d9758` | `.claude/worktrees/agent-a3f48b775843d9758` |

Vyhrazeno pro silnější model (Fable) – na Opusu NEDĚLAT: logika fitu rtů (`modules/mouth/core/image_fit.py`,
`head_pose.py`, `shape_pose.py`, `image_evidence.py`, dráha v čase), odezva dosednutí (`modules/deform/core/contact.py`:
tření/skluz, pojistka, zrychlení detekce), nosné spliny na celé hlavě a fit hlavy podle videa, vlastní síť pro
texturu, změny architektury knihovny, úklid nebo mazání čehokoli v `/Users/j/AvatarBanks/`.

### 8.3 Volné úkoly pro Opus

Repozitář avatar editoru = `~/Projects/ithaca-avatar-editor-wlib` (zkráceně `E`). Worktree se zakládá příkazem
`git -C <repozitář> worktree add <worktree> -b <větev> <základ>`.

| Jméno úkolu | Základ → nová větev | Worktree | Smí měnit | Nesmí | Hotovo, když |
|---|---|---|---|---|---|
| `extract2` | `main` → `extract2` | `E/.worktrees/extract2` | `modules/extract/**`, `docs/modules/extract-plan.md` | `docs/protocols/**`, ostatní moduly | důvod vyřazení `bad_fit` v kódu a testu; jistoty oříznuté na 0–1 (test); syntetický test pro `lost`; `track` na celém `011-model-intro` do `/Users/j/AvatarBanks/011-model-intro_hlava.extract2/` + kontaktní listy přijatých a vyřazených v `out/extract/`; testy a lint prochází |
| `deform-tools` | `deform2` → `deform-tools` | `E/.worktrees/deform-tools` | `modules/deform/tests/**`, `modules/deform/cli/**`, v `core/contact.py` JEN přidání výstupních polí (posun vrcholů proti řízenému tvaru `delta`, příznak `had_contact`), `docs/api/deform.md` | měnit výpočet odezvy, detekci, pojistku, parametry kontaktu | test souměrnosti (zrcadlený vstup → zrcadlený výstup do 0,01 mm; podklady `/private/tmp/claude-501/s/225955776011/scratchpad/symrun.py`, může chybět); výstup `delta` + `had_contact` s testem; měření chyby lineární interpolace pro řízený pohyb 0–9 mm po 0,5 mm (tabulka + graf v `out/deform/`); obnovené náhledy 5 mm; 47 původních testů dál prochází |
| `canvas-mask` | `canvas` → `canvas-mask` | `E/.worktrees/canvas-mask` | `modules/texture/**`, `modules/canvas/**` (jen úkoly vpravo), `docs/modules/texture.md`, `canvas.md` | dočasný adaptér spouštět proti cizím složkám v bance; měnit rozbalení ostrova obličeje | maska vlasů a pozadí pro uši a krk (bez nových modelů; barva + obrys hlavy), časový rozestup ve výběru snímků, `polygon_uv` do přílohy (hlavička < 64 kB), test adaptéru, míra `holdout_lab_error`; nové rendery 113 a 011 ze tří úhlů v `out/texture/` před/po; testy a lint prochází. Pozn.: textura se promítá na STARÝ fit hlavy – tvar lebky neřešit |
| `mouth-runs` | `mouth` → `mouth-runs` | `E/.worktrees/mouth-runs` | `modules/mouth/cli/**` (nový podpříkaz pro video, zprávy), `docs/modules/mouth-image-fit.md`, výstupy v `out/` | `modules/mouth/core/**` a `io/**` (logika fitu, póza, formáty) | běh `image-fit` na úsecích 4800–6600 a 12450–12840 a na celém klipu (`--write`) se stavem kódu z `mouth`; tabulky 3a × 3c do dokumentace; podpříkaz pro video křivek přes obraz; kontaktní list 16 snímků vyloučených dráhou; počet zlomů po fitu (ve 3a 147). Jen měřit a hlásit, nic neladit |
| `docs-editor` | `main` → `docs-editor` | `E/.worktrees/docs-editor` | `README.md`, `docs/modules/README.md`, `docs/README.md`, mapa kódu `docs/code-map/**` | `docs/protocols/**`, kód modulů | README repozitáře s přehledem modulů (`extract`, `deform`, na větvích `mouth`, `canvas`), příkazy pro testy každého modulu ověřené spuštěním, vygenerovaná mapa kódu (`orchestrator/codemap.py` z ithaca-lib), lint 0 |
| `legacy-l4` – JEN když uživatel výslovně uvolní prioritu legacy | `main` → `l4` v `~/Projects/ithaca-legacy-wlib` | `~/Projects/ithaca-legacy-wlib/.worktrees/l4` | `docs/**`, `tests/**`, `tools/**`, nové `*.ps1` | enginy (`plugins/**`, `host/**`, `sdk/**`, `effects/**`) kromě testů | soupis vrstev starých vlastních formátů (soubor, co čte, kdo volá, návrh odstranění) v `docs/`; dohledaná čtečka E-MU a ověření, že `test_sampler_emu_e5b0` ji kryje; referenční fráze sampleru, ve které znějí všechny noty (nový test vedle stávajícího, stávající otisk neměnit); `.ps1` protějšky wrapperů (neověřené, označit); build `ITHACA_JOBS=2 ./ithaca-legacy-run.sh clean`, 73 testů dál prochází |

Souběh: nejvýš tolik agentů, aby součet vláken všech běžících prací nepřekročil 7 (běžící `lib-m8` má 2,
`contracts` a `liptools` po 1). Dva agenti nikdy nesdílejí worktree ani větev.

### 8.4 Co s výsledky

Koordinátor (silnější model) po návratu u každé větve: `git log --oneline main..<větev>`, čistý build nebo testy
podle zprávy, lint, prohlídka náhledů; pak sloučení přes `.worktrees/contracts` (postup v oddílu 2) a push.
Větve založené na `mouth`, `canvas` a `deform2` se slučují nejdřív zpět do své základní větve.

## 9. Vyhodnocení 19:30

Naplánováno v relaci koordinátora na 2026-12-06 19:30 (jednorázová úloha; platí jen dokud relace běží): ověřit
větve agentů na Opusu, začlenit a pushnout do `main`, co projde, a výsledek dopsat sem. Pokud tento oddíl zůstal
prázdný, vyhodnocení neproběhlo (relace skončila nebo došel kredit) – postupuj podle oddílu 8.4.

### 9.1 Průběžné vyhodnocení (2026-12-06 odpoledne, před naplánovaným během v 19:30)

Ověřeno koordinátorem (vlastní testy, lint, kontrola zakázaných dat, prohlídka náhledů) a **pushnuto do `main`**:

- **ithaca-lib** `9b43b1a`: M8 – 3D pohled, stereoskopický split-screen mockup, sítě v rendereru, `hello-3d`, opravy
  `hello-gui` a `io::workDirPath`. Čistý build 118/118, lint 0. Build bez GUI koordinátor znovu nepouštěl.
- **ithaca-avatar-editor-wlib** `1b6db6b`: `extract2`; `mouth` (+ `liptools`, `mouth-runs`); `canvas` (+ `canvas-mask`);
  `deform2` (+ `deform-tools`); `contracts` (verze 2, s poznámkou, že zapisovače píšou verzi 1); `docs-editor`.
  Testy na sloučeném stromu: extract 47 + 1 přeskočen, canvas/texture/tools 48, mouth 118, deform 51 (3 přeskočeny),
  ukázky 4; lint 0 chyb. `docs/status.md` a README popisují stav PŘED sloučením – obnovit.

Rozhodnutí M26 (uživatel): rty fitovat jen na čelních a mírně natočených úsecích; natočené vynechat (v klipu 113
čelní okno 89,8 % snímků, 67 úseků > 1 s = 85,5 %).

Běží na Opusu (zprávy v `orchestrator_data/handover/`), NEZAČLENĚNO:

| Úkol | Repozitář / větev / worktree | Obsah |
|---|---|---|
| `deform-precision` | editor / `deform-precision` (z `deform-tools`) / `.worktrees/deform-precision` | zpřesnění rovnováhy řešiče dosednutí, nové měření interpolace |
| `mouth-gate` | editor / `mouth-gate` (z `main`) / `.worktrees/mouth-gate` | brána čelních úseků (M26), střihy, vyloučení selhaného snímku jako celku, nové měření 3a × 3c |
| `head-outline` | editor / `head-outline` (z `main`) / `.worktrees/head-outline` | nový modul `modules/headfit`: měření, jak starý tvar hlavy nesedí na obrys ve videu (mapa nesouladu) |
| `legacy-l4` | legacy / `l4` / `.worktrees/l4` | soupis vrstev starých formátů, E-MU a Nord, referenční fráze, `.ps1` |
| `legacy-l3b` | legacy / `l3b` / `.worktrees/l3b` | dělení loaderu sampleru, `PlayerHooks`, `tooling::Job`, čas na audio vlákně |

Další kroky po jejich doběhnutí (plán): (1) podle výsledku `mouth-gate` pustit fit na celý klip a připravit ruční
pravdu (uživatel označí 57 snímků nástrojem `label`); (2) podle mapy z `head-outline` navrhnout fit hlavy podle
videa (etapa 1: nosné spliny na celé hlavě, kotvy) – silnější model; (3) po `deform-precision` rozhodnout krok
tabulky dosednutí a řešit skluz – silnější model; (4) první obrazovka editoru „Fit a kotvy“ nad `view3d` – Opus;
(5) legacy: okno přehrávače nad `PlayerHooks` – Opus; (6) obnovit `docs/status.md` po sloučení.

### 9.2 Stav v 15:40 (2026-12-06)

Dále ověřeno koordinátorem a pushnuto do `main`:
- **legacy** `b961fa4`: `l4` (soupis formátů, E-MU test, fráze se třemi notami, `.ps1` neověřené) a `l3b` (dělení loaderu
  sampleru, `PlayerHooks`, `tooling::Job`, návod pro okna); čistý build 80/80, lint 0.
- **editor** `caaca16`: `mouth-gate` (brána čelních úseků, 28 střihů, 136 testů) a `head-outline` (nový modul
  `modules/headfit`, 15 testů).

Čísla: fit rtů po bráně má na 15 čelních úsecích ve výřezu pózy 667 skoků × 875 u sledování, nesmyslné tvary 0 × 356;
horní vnější okraj ale leží 1,69 px od hrany × 0,86 px. Starý tvar hlavy 113: ztráta obrysu 5,7 mm, po doladění pózy
3,5 mm; síť je o 2–4 mm větší než hlava ve videu, chybí úhel čelisti (−4,1 a −2,1 mm), uši přesahují.

Připomínky uživatele ke kódu `modules/deform` (limitní cyklus z celočíselného indexu, filtr normál, stav zastavení,
výkon, hlídač po trojúhelnících, návod pro víčka, sémantika delta): `orchestrator_data/handover/deform-review.md`,
předány agentovi `deform-precision`. Dnešní `deform` na `main` NENÍ vhodný pro víčka (falešný průnik na tenké
skořepině, pád na sdílených koutcích) – počkat na `deform-precision`.

Běží na Opusu, NEZAČLENĚNO:

| Úkol | Repozitář / větev / worktree | Obsah |
|---|---|---|
| `deform-precision` | editor / `deform-precision` / `.worktrees/deform-precision` | zpřesnění řešiče + připomínky uživatele (priority A–D) |
| `mouth-calib` | editor / `mouth-calib` / `.worktrees/mouth-calib` | horní vnější okraj, vnitřní dolní okraj přes zuby a jazyk; když vyjde, fit celého klipu |
| `editor-shell` | editor / `editor-shell` / `.worktrees/editor-shell` | kostra okna editoru (C++ nad knihovnou), `ithaca-editor-run.sh`, záložky kroků, Projekt, prohlížeč hlavy ve `view3d`, spuštění modulu jako úlohy |
| `legacy-window` | legacy / `window` / `.worktrees/window` | hlavní okno přehrávače nad `ithaca::gui` a `PlayerHooks`, wrappery spouštějí okno |

Otázky čekající na uživatele: 12 otázek ke kontraktům (`handover/contracts.md`); úklid `/Users/j/AvatarBanks/113-richie.v2`;
pět skutečných bank jen ve starém formátu `legacy-wav` (převést × opustit); `voiki-convert` jako jediná cesta k bance
voiki s více samohláskami; ruční označení 57 kontrolních snímků rtů (nástroj `label`).

### 9.3 Stav repozitářů při commitu tohoto souboru (2026-12-06 15:45)

| Repozitář | `main` (pushnuto) | Poslední ověření koordinátorem |
|---|---|---|
| ithaca-lib | `9b43b1a` + tento soubor | čistý build 118/118, lint 0 |
| ithaca-legacy-wlib | `b961fa4` | čistý build 80/80, lint 0 |
| ithaca-avatar-editor-wlib | `caaca16` | extract 47 + 1 přeskočen, canvas/texture/tools 48, mouth 136, deform 51 (3 přeskočeny), headfit 15, ukázky 4; lint 0 |

Naplánované vyhodnocení v 19:30 (jen v běžící relaci koordinátora) zpracuje větve z tabulky v 9.2. Zprávy agentů:
`orchestrator_data/handover/*.md` (mimo Git, na disku tohoto stroje).

### 9.4 Stav v 16:30 (2026-12-06)

Dále ověřeno koordinátorem a pushnuto do `main`: editor `f57ec8c` (kostra okna editoru: `ithaca-editor-run.sh`, záložky
kroků, Projekt, prohlížeč hlavy; ctest 3/3) a legacy `0b8a8d6` (hlavní okno přehrávače; čistý build 81/81). Obě okna
běžela jen skrytě – první spuštění na obrazovce (a u přehrávače se skutečným zvukem) je na uživateli.

Rozhodnutí uživatele: přepínač 2D/3D vpravo nahoře pro celé okno; v režimu 3D se celé okno vykreslí dvakrát vedle
sebe (rozhraní stejné v obou polovinách, 3D model posunutý podle oka).

Běží na Opusu, NEZAČLENĚNO:

| Úkol | Repozitář / větev / worktree | Obsah |
|---|---|---|
| `deform-precision` | editor / `deform-precision` | zpřesnění řešiče + připomínky uživatele ke kódu |
| `mouth-calib` | editor / `mouth-calib` | horní vnější okraj, vnitřní dolní okraj; případně fit celého klipu |
| `lib-gaps` | ithaca-lib / worktree agenta pod `.claude/worktrees/` | 14 mezer knihovny z obou oken (Cmd na macOS, UV, tabulky, sledování složky, popisky, kamera, `statusBar`, widgety `keyboard` a `levelMeter`, …) |
| `stereo-ui` | ithaca-lib / worktree agenta + editor / `editor-stereo` | režim prezentace okna side-by-side, obraz závislý na oku, přepínač 2D/3D v záhlaví editoru |

Pozor při slučování: `lib-gaps` a `stereo-ui` mění stejné části knihovny (`app_host.cpp`, renderer, `view3d`) – slučovat
postupně, po každém čistý build; po sloučení knihovny přeložit a otestovat editor i legacy a odstranit obejití
označená `OBEJITI-ITHACA-LIB`.
