# Orchestrátor – webové rozhraní portálu

Co webové rozhraní (webGUI) portálu ukazuje a jak. Rozhraní je statická stránka ze složky `orchestrator/static/`
(bez sestavení, bez vzdálených zdrojů), kterou servíruje server portálu na `http://127.0.0.1:<port z project.json>`.
Všechna data čte z REST API a zapisuje pod jménem `user`; zdroje, pole, role a ostatní cesty popisuje
[api.md](api.md). Portál nic nespouští: rozhraní jen zobrazuje záznamy a přijímá zápisy uživatele.

Diagramy Mermaid kreslí místní kopie knihovny v `orchestrator/static/vendor/mermaid/` (cesta `/vendor/mermaid.min.js`).

## Záhlaví: pracoviště

`/api/summary` nese klíč `workplace`, ze kterého webGUI skládá druhý řádek záhlaví:

```json
{"repository": "muj-projekt", "folder": "/cesta/k/pracovni/slozce", "branch": "main", "commit": "b34b5db",
 "applications": [{"name": "api", "port": 8080, "url": "http://127.0.0.1:8080", "listening": true}]}
```

| Pole | Význam |
|---|---|
| `repository` | jméno repozitáře: poslední část adresy vzdáleného `origin` bez `.git`, jinak jméno složky hlavního checkoutu; bez gitu `null` |
| `folder` | kořen pracovního stromu (u worktree složka worktree); bez gitu `repository_root` projektu nebo složka s `project.json` |
| `branch`, `commit` | větev a krátký commit; odpojený HEAD = `branch: null` |
| `applications` | další aplikace projektu ze stavu: klíč `app:<jméno>` (`[A-Za-z0-9._-]`, nejvýš 40 znaků), hodnota port nebo místní adresa `http(s)://127.0.0.1:<port>/…`; nejvýš 20, seřazené podle jména |
| `applications[].listening` | na `127.0.0.1:<port>` něco přijímá spojení (zkouší se při každém dotazu, limit 0,15 s) |

Git se hledá od `repository_root` a od `project.json`. Git se
nespouští, čte se složka `.git` (i worktree). Aplikaci přihlásí ten, kdo ji spustil, a po ukončení ji odhlásí:

```
project-web/run.sh client state app:api 8080
project-web/run.sh client state app:api ""
```

Hodnota, která není port ani místní adresa, se v záhlaví neukáže (zůstane jen ve stavu).

## Záložky, přehled a automatické obnovení

WebGUI má globálně **Přehled**, **Pravidla**, **Poznámky**, **Cíle a funkce**, **GUI design**
(jen s klíčem `gui`, zvýrazněná), **Úseky**, **Slovníček**, **Stromy**, **Plachty**,
**Dokumentace**, **Struktura repa** a **Knihovna**. Ostatní záložky jsou uvnitř **stránky úseku** (karta úseku
v Úsecích): Moduly, Kontrakty, Nálezy, Testy, Brány, Invarianty, Deník, Úkoly a otázky, Roadmapa; úsek
`default_section` navíc Zpětná vazba, Rozhodnutí, Posty, Odkazy, API a Náhledy; úsek s mockupy navíc Mockupy,
Shoda GUI a Zpětná vazba. Na stránce úseku je úsek daný stránkou (filtr úseku se skryje). Streamy se jmenují
**Roadmapa** (fáze = streamy v `default_section`, pořadí `position`, postup `progress`). Přehled nahoře ukazuje
monitoring: fáze s procenty, poznámkou a časem změny, celkové procento (průměr fází), běžící agenty (poslední
záznam deníku agenta má stav `started`/`progress`), otevřené otázky na uživatele a co čeká na koordinátora.
Automatické obnovení (`static/refresh.js`): každých 5 s se načte jen `/api/summary`;
bez nové události (`last_event_id`) se DOM nemění vůbec. Při změně se obsah překreslí jen tehdy, když uživatel
nepíše (fokus v poli, otevřený formulář nebo neodeslaný text = jen značka „nová data – obnovit“); při překreslení
zůstane scroll okna i vnitřních kontejnerů, rozbalené položky a fokus. Rozepsaný text se při přechodu mezi
záložkami drží v paměti podle klíče pole. Plátna, dokumenty, mockupy a pravidla se neobnovují.

Tlačítka na kartách posílají `PATCH` se stavem a server na ně uplatní stejná pravidla jako na klienta; odmítnutí
se ukáže na kartě. Tlačítko **Ověřeno** se proto u nálezu nabízí jen tehdy, když nález už má vyplněné pole `evidence`
(důkaz zapisuje ten, kdo ověřoval, klientem: `patch findings <id> status=verified evidence="…"`); web pole pro
důkaz nemá. Přijetí úkolu z webu posílá uložený `commit`, nebo výslovně `bez commitu: …`.

## Stromy

Node-link stromy z architektury (návrh i kód), data z `GET /api/trees`. Postup práce: [trees.md](trees.md)
(na stránce je i sbalený nahoře).

| Pohled | Co ukazuje | Odkud |
|---|---|---|
| Skladba | vrstva, modul, soubor, typ, metody, funkce, položky | `architecture/design`, `architecture/code` |
| Data | struktury s položkami a katalogy klíčů | totéž + `key_catalogs` |
| Rozhraní ven | cesty REST a příkazy po modulech | `interfaces` v návrhu, `@route` a `@command` v kódu |
| Závislosti | co modul potřebuje, nebo kdo ho používá | `depends_on` |

Barva uzlu je stav (zelená v kódu, oranžová navrženo, červená v kódu navíc), prázdný kroužek = bez popisu. Klik na
kolečko rozbalí, klik na jméno ukáže popis, podpis a soubor a dovolí poslat připomínku (zapíše se jako zpětná
vazba k modulu). Kromě Závislostí jde strom omezit na jeden úsek.

## Poznámky

**Poznámky** (záložka hned za Pravidly): rychlý formulář nahoře (text, volitelně URL a název, úsek – výchozí
`default_section`). S URL se uloží jako `links`, bez URL jako `posts` s `kind=note`; `X-Actor` = `user`. Pod
formulářem jsou poznámky a odkazy všech úseků, nejnovější nahoře, s filtrem úseku, hledáním, úpravou textu a
stavem „hotovo“ (`PATCH status=done`; hotové lze skrýt) a připnutím (`PATCH pinned=1`; připnuté jsou nahoře).
Mazání není; formulář proto varuje „Sem nepatří hesla, klíče ani tokeny“. Klikatelné jsou jen odkazy `http(s)`
(`target=_blank`, `rel="noopener noreferrer"`), jiné schéma (`javascript:`, `file:` …) se ukáže jako text; text
poznámky se vkládá přes `textContent` (žádné HTML). Formulář se při automatickém obnovení nepřekresluje
(rozepsaný text, fokus i pozice zůstanou).

## Dokumentace, pravidla a plachty

Cesty API jsou v [api.md](api.md#dokumentace-a-plachty) a [api.md](api.md#pravidla-a-plachty-podle-standardu).

Markdown vykresluje webGUI samo do DOM přes `textContent`: surové HTML se zobrazí jako text,
obrázky se nenačítají (jen popisek), klikací jsou jen odkazy `http(s)` (nová karta) a relativní
odkazy na `.md` (otevřou se v prohlížeči dokumentace). Bloky ` ```mermaid ` kreslí lokální Mermaid
v režimu `strict`. Plachty se vkládají jako `<img>`, takže skripty v SVG neběží ani v GUI, ani
při otevření v samostatné kartě (CSP `sandbox`). Soubory do `diagrams/` kopíruje importní skript
projektu; server nic mimo datovou složku neservíruje.

**Pravidla** se zobrazují jako globální záložka hned za Přehledem (stejný bezpečný renderer Markdownu, tabulky
fungují); přehled ukazuje odkaz „Pravidla a poznatky (N poznatků)“ a poslední 3 poznatky. Nový poznatek agent
navrhuje přes `feedback` s `target_kind=lesson`; do souboru ho zapisuje jen koordinátor.

Záložka Plachty ukazuje standard
nahoře a staré plachty jako „Archiv – starý kód“; pod plátnem jsou segmenty, Porušení s odkazy do segmentů a
prohledávatelná tabulka „závisí na / používají ho“.

## Výsledek kontrol

Tvar výsledku a historii běhů popisuje [api.md](api.md#výsledek-kontroly-a-historie).

GUI: úspěch zeleně „✓ design: kontrola OK (52 modulů) — 2026-12-21 00:31 UTC, main @ b34b5db“, varování
„⚠ design: … — <čas>, <větev> @ <commit>“, chyba „✗ …“; starší než 24 h se štítkem „staré“. Pod tím rozbalovací
„Historie kontrol“ (posledních 10 běhů).

## Mockupy: vložení a velikost rámce

Cesty API a katalogy (`mockups`, `screens`) jsou v [api.md](api.md#slovníček-cíle-a-funkce-mockupy-a-shoda-gui).

**Mockupy** (`mockups`): `python3 orchestrator/mockups.py --project project.json --data-dir <data>
[--feedback feedback.json --url <adresa>]` zkopíruje složku každého mockupu (jen `.html .css .js .svg .png`) do
`<data-dir>/mockups/<varianta>/` a do kopií HTML vloží krátký skript: `localStorage` v paměti (iframe bez
`allow-same-origin` ho nemá) a `fetch` bez sítě (`connect-src 'none'` platí dál). Originál se nemění. GUI ukazuje
mockup v `<iframe sandbox="allow-scripts">`. Připomínka napsaná přímo v mockupu se uloží hned:
`POST` fetch pošle rodiči `ithaca-mockup-feedback {request, payload: {page, view, mode, theme, text}}`, rodič
(jen od `source == frame.contentWindow`) ji zapíše do `feedback` stejně jako formulář (úsek rámce – v záložce GUI
design úsek aplikace, varianta, `target=<varianta>/<stránka>#<pohled>`, `author=user`, text max. 4000 znaků)
a odpoví `ithaca-mockup-feedback-ack {request, ok, id | error}`; fetch se pak vyřeší jako `Response 200 {id}`,
nebo zamítne s chybou serveru (bez odpovědi do 10 s chyba „projektový web neodpověděl“). `GET` fetch vrátí seznam
připomínek stránky `[{id, text, view, mode, status: pending|in_progress|done, reply}]` (tvar pro `agent-chat.js`;
`decision` pending → pending, deferred → in_progress, jinak done, `reply` = rozhodnutí + důvod), který rodič
posílá zprávou `ithaca-mockup-feedback-list` na dotaz `ithaca-mockup-feedback-list?` (shim se ptá hned po načtení;
první `GET` čeká na seznam max. 3 s) a po každém uložení. Formulář pod mockupem (stránka
úseku Mockupy) zůstává jako záloha (stránku, pohled, režim a téma předvyplní mockup). Rámec mockupu nemá
vlastní posuvník: shim posílá `ithaca-mockup-size {height, mode}` (`scrollHeight`, po načtení, přes `ResizeObserver`
na `body` a po kliknutí / otevření pohledu) a rodič nastaví výšku iframe (`static/mockup-size.js`): minimum Mobil
960 px, jinak 1000 px, strop 4000 px, tolerance 8 px; rychle po sobě jdoucí zvětšení (obsah „100vh + k“ roste s rámcem)
se po 5 krocích zastaví, počítadlo se nuluje po 1,5 s klidu nebo při zmenšení. Bez zprávy má rámec 90vh. Platí
v záložce GUI design, v úseku aplikace (Mockupy, archiv variant) i ve srovnání snímků. Záložky GUI design a Mockupy
mají stránku na celou šířku (`main.wide-page`). Po změně skriptu je třeba kopie obnovit (znovu spustit `mockups.py`, viz začátek odstavce). Položka `mockups` může mít `previous` (varianta předchozí revize, např.
`"variant-2"`): panel v mockupu ukáže i připomínky `<previous>/<stránka>#…` se štítkem „předchozí revize“ a fronta
zpětné vazby u nich ukáže štítek; nové připomínky se ukládají jen k aktuální variantě. `/api/mockups` vrací
`previous`, `meta.project.mockup_previous: [{section, variant, page, previous}]`. `--feedback` importuje připomínky `[{id, page, view, mode, theme, text, status}]` do
`feedback` (`author=mockup`, úsek podle stránky závazné varianty, titulek `[mockup <id>]` = bez duplicit;
`status=done` → `decision=accepted`).

## GUI design

Cesty API jsou v [api.md](api.md#gui-design).

Záložka **GUI design**: přepínač aplikace, souhrn shody GUI per platforma (shoda / odchylka / chybí snímek /
čeká na revizi) z obrazovek aplikace, závazný mockup na celou šířku (`mockup`, stejný sandbox jako Mockupy), pod ním
mřížka obrazovek z katalogu `screens` (funkce, moduly, stav per platforma). Klik na obrazovku pošle mockupu zprávu
`ithaca-mockup-open {view, mode, theme}`; vložený skript kopie klikne na ovládací prvek s přesně tímto textem
(režim, téma, pohled) a vrátí, co našel – co nenašel, GUI vypíše („přepněte ručně“). Pod tím dokumenty designu
(sdílené + aplikace) vykreslené bezpečným rendererem Markdownu. Odkazy vedou na archiv variant (Mockupy úseku)
a stránky úseků Mockupy a Shoda GUI odkazují zpět na záložku. `meta.project` má navíc `gui` (bool) a
`gui_applications: [{id, section}]`.

### Živá ukázka design systému

Nad mockupem je **živá ukázka design systému** (`/api/gui/<aplikace>/tokens` v iframe `sandbox="allow-scripts"`).
Bere `design-tokens.css` ze stejné složky jako závazná stránka aplikace – po přepnutí `gui.applications[].mockup`
na novou revizi (a novém spuštění `mockups.py`) ukazuje novou revizi. Obsah: přepínač tématu (`[data-theme]`) a palety
(`[data-palette]`, „výchozí“ = bez atributu); barevné tokeny po skupinách se vzorkem, hex hodnotou a kontrastem WCAG
(≥ 4,5 zelená, ≥ 3 žlutá, jinak červená; proti `--bg-canvas`, plochy `--bg-*`/`*-bg` jako `--text-primary` na ploše,
`*-text` proti svému `*-bg`; průhledné barvy složené na `--bg-canvas`); typografie (`--nm-font-sans/display/mono`
a stupnice `font-size` použitých v CSS); rohy (`*radius*`), mezery (`*space*`), stíny (`*shadow*`); vzorky komponent
jen pro třídy, které CSS definuje (`nm-btn*`, `nm-pill*` s `nm-dot`, `nm-input/select/textarea`, `nm-segment`,
`nm-switch`, `nm-card*`, `nm-kicker`, `nm-mono`) a bubliny z tokenů `--bubble-*`. Dokumenty designu se v této
záložce vykreslují písmem mockupu (`--nm-font-sans`, kód `--nm-font-mono`) a každá barva `#RRGGBB`, `#RRGGBBAA`
nebo `rgb(a)(…)` v textu i tabulkách dostane čtvereček se vzorkem (`#RGB` záměrně ne – koliduje s čísly úkolů).
Přímý odkaz na globální záložku: `/#tab=gui` (platí pro každou záložku z navigace projektu).
