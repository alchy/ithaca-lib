# Orchestrátor – projektový portál pro vývoj s AI agenty

Orchestrátor je lokální web projektu: pasivní tabule, na které je v každou chvíli vidět, čeho má projekt
dosáhnout, jak je navržený, co je rozpracované, co prošlo kontrolami a co čeká na rozhodnutí uživatele.
Nic nespouští. Agenty řídí koordinátor; portál jen přijímá a zobrazuje záznamy.

Tento dokument popisuje, jak portál zprovoznit v libovolném repozitáři. Úplný popis zdrojů, polí a cest
API je v [docs/orchestrator-api.md](../docs/orchestrator-api.md).

**Agent, který má v projektu s portálem pracovat, čte nejdřív [AGENTS.md](AGENTS.md)** – stručný výtah,
co musí vědět, než cokoli zapíše. Tento dokument je pro toho, kdo portál zakládá nebo rozšiřuje.

## 1. Co je potřeba

| Co | Povinné | K čemu |
|---|---|---|
| Python 3.9 nebo novější | ano | server, klient a generátory |
| balíčky Pythonu | žádné | vše běží jen na standardní knihovně (`requirements.txt` je prázdný) |
| `git` | ano | jméno repozitáře, větev a společná datová složka pro worktree |
| `bash` 3.2 nebo novější, `lsof` | ano | spouštěč služby (kontrola, kdo drží port) |
| graphviz (`dot`) | ne | plachty (mapy závislostí) a seznam porušení (cykly, zakázané směry, rozdíl návrhu a kódu); bez něj se negenerují a porušení se nehlídají |
| `node` | ne | jen testy webového rozhraní samotného orchestrátoru |

Co na stroji chybí, vypíše `python3 <ithaca-lib>/orchestrator/provision.py doctor`. Po založení kostry
(kapitola 2) dělá totéž `project-web/run.sh doctor`.
Ověřeno na macOS. Na Linuxu spouštěč potřebuje `lsof`; příkaz `open` (otevření prohlížeče) je jen pro macOS.

## 2. Založení v repozitáři projektu

1. Zpřístupni ithaca-lib: buď jako submodul `deps/ithaca-lib` v repozitáři projektu, nebo jako checkout
   kdekoli na stroji. `init` si cestu ke knihovně, ze které byl spuštěn, zapíše do místního souboru
   `project-web/.ithaca-lib` (není v gitu). `run.sh` ji pak najde sám; nic dalšího není třeba nastavovat.
   Worktree soubor nemá (není v gitu), proto `run.sh` čte i `project-web/.ithaca-lib` z hlavního checkoutu. Na jiném stroji nebo po přesunu knihovny soubor přepiš (jeden řádek s cestou), nebo nastav
   proměnnou `ITHACA_LIB`.
2. Zjisti port. Každý repozitář má vlastní a přiděluje ho uživatel, který ho také doplní do informací
   o repozitáři; agent si port nevymýšlí a nezkouší volné porty, zeptá se. Záložní port není, obsazený port
   je chyba při startu.
3. Založ kostru:

```
python3 <ithaca-lib>/orchestrator/provision.py init \
    --target <kořen repozitáře projektu> \
    --title "<název projektu>" \
    --port <port> \
    --sections main,core,app \
    --layers core,service,app
```

- `--target` je kořen repozitáře projektu. `--sections` jsou úseky projektu (části s jedním vlastníkem);
  první patří koordinátorovi. Výchozí je jediný úsek `main`.
- `--layers` jsou vrstvy od nejnižší. Zapíšou se do klíče `layers` v souborech návrhu
  `docs/architecture/design/<úsek>.json`; to je jediný zdroj pořadí vrstev a jde tam kdykoli změnit
  (stejně ve všech souborech). Soubor `docs/layers.json` je něco jiného: mapa povolených závislostí pro
  lint kódu, která vzniká až s kódem (popis v `docs/bootstrap.md`, kapitola 2.4).
- Do `project-web/project.json` se zapíšou vlastníci úseků (`owners`: první úsek `koordinator`, ostatní
  `agent-<úsek>`) a prázdný klíč `actors` pro další jména a role (kapitola 9). Jména si uprav podle projektu.
- Existující soubor se nikdy nepřepíše. Příkaz vypíše, co vytvořil a co ponechal, takže ho lze pustit
  i v repozitáři, který část kostry už má.

4. Spusť a zkontroluj:

```
project-web/run.sh doctor     # co na stroji chybí
project-web/run.sh start      # spustí portál a vypíše adresu
project-web/run.sh import     # nahraje návrh a fáze z repa, vygeneruje plachty
project-web/run.sh check      # konfigurace a dokumenty bez varování; jinak kód 1
project-web/run.sh open       # otevře web v prohlížeči (jen macOS; jinde otevři vypsanou adresu)
```

`start` si při prvním spuštění vytvoří prostředí `.venv` v kořeni ithaca-lib (není v gitu knihovny). Prostředí
pro testy a nástroje vlastního projektu si projekt zakládá zvlášť ve svém repu.

Výstup `import` na čerstvé kostře vypadá takto:

```
ok         navrh architektury: 3 souboru
vynechano  architektura z kodu: docs/layers.json je prazdny (navrh jeste nema moduly; mapu generuje prikaz layers)
ok         pouziti knihovny: …
ok         plachty: plachty: 1 obrazku, 0 modulu (zdroj design), …; cykly 0, zakazane hrany 0, drift 0
ok         faze: 5 fazi (novych 5, zmenenych 0)
```

`check` na čerstvé kostře vypíše několik řádků `DOPLNIT: <soubor>: <počet> nevyplnenych mist` (prochází
všechny dokumenty v `docs/` a hledá značku `<doplň>` a nevyplněné cíle v katalogu funkcí) a nakonec
`kontrola kostry: OK` (kód 0). `DOPLNIT` není varování: připomíná místa, kam má koordinátor něco dopsat.
Varování začíná slovem `VAROVANI` a znamená kód 1. `lint` na kostře bez zdrojových souborů hlásí „0 chyb“,
protože nemá co kontrolovat; začne mít smysl s prvním souborem kódu.

Za stavem je poslední řádek výstupu daného nástroje. U plachet říká, kolik obrázků a modulů vzniklo a kolik
je porušení (cykly, závislosti proti směru vrstev, rozdíly návrhu a kódu). Text `POZOR: …` u použití
knihovny je varování nástroje ke knihovně samotné, pro projekt neznamená chybu.

5. Commitni `project-web/` a `docs/`. Dál postupuj podle `docs/bootstrap.md` (od cílů ke kódu).

## 3. Kde co leží

| Co | Kde | V gitu |
|---|---|---|
| Konfigurace portálu | `project-web/project.json` | ano |
| Ovládání portálu | `project-web/run.sh` | ano |
| Data (databáze, logy, plachty, kopie mockupů, pid, port) | `project-web/.data/` **v hlavním checkoutu** | ne (`project-web/.gitignore`) |
| Cíle a funkce | `docs/features.md` | ano |
| Pravidla, poznatky, slovníček | `docs/rules.md`, `docs/lessons.md`, `docs/glossary.md` | ano |
| Mapa vrstev pro lint | `docs/layers.json` (generuje `project-web/run.sh layers` z návrhu) | ano |
| Mapa knihoven | `docs/libraries.md` | ano |
| Návrh modulů po úsecích | `docs/architecture/design/<úsek>.json` | ano |
| Fáze plánu | `docs/roadmap.json` | ano |
| Návod pro agenty | `docs/portal-agents.md` | ano |
| Postup a architektonické principy | `docs/bootstrap.md` | ano |
| Kontroly, revize, audit | `docs/checks.md`, `docs/review-manifest.md`, `docs/audit.md` | ano |
| Rozpracováno, odchylky, předávání | `docs/wip.md`, `docs/deviations.md`, `docs/handoff/` | ano |

- Zdrojem pravdy jsou soubory v repu. Portál je zobrazuje; návrh architektury a fáze do něj přenáší
  `run.sh import`.
- Datová složka je jedna pro všechny worktree repozitáře: `run.sh` ji hledá v hlavním checkoutu (rodič
  společného adresáře gitu). Jinou složku určí proměnná `ORCH_DATA_DIR`.
- Cesty v `project.json` jsou relativní ke složce, ve které soubor leží. Neznámý klíč znamená, že se
  server nespustí.
- Jinou složku než `project-web` zvolí `--web-dir` při zakládání.

## 4. Příkazy `project-web/run.sh`

| Příkaz | Co dělá |
|---|---|
| `start`, `stop`, `restart`, `status`, `run`, `open` | služba portálu (`run` = v popředí) |
| `client <příkaz>` | čtení a zápis: `summary`, `meta`, `list`, `get`, `history`, `post`, `patch`, `state`, `wait`. Zápis potřebuje jméno v `ITHACA_ORCH_ACTOR` (kapitola 9) |
| `import` | návrh architektury z repa, architektura z kódu, použití knihovny, plachty, fáze |
| `check` | kontrola konfigurace a dokumentů; každé varování je chyba. Řádky `DOPLNIT` připomínají nevyplněná místa šablon a kód nemění |
| `layers` | vygeneruje `docs/layers.json` (mapa povolených závislostí pro lint) z návrhu: každý modul a jeho `depends_on`, k tomu komponenty z klíče `lint_extra` (testy, skripty). `check` hlásí, když soubor návrhu neodpovídá |
| `lint` | hlavičky zdrojových souborů (`@component`, `@purpose`, `@depends`) a závislosti podle `docs/layers.json`. Vynechává složky `docs`, `deps`, složku portálu a cizí kód |
| `junit "<běh>" <úsek> <xml nebo složka>` | generátor: z JUnit XML zapíše výsledky testů a bránu `tests`; nula vykonaných testů je neúspěch (kód 1). Volby `--feature <id> --platform <p>` navážou výsledek na funkci z katalogu, `--command "<příkaz>"` uloží příkaz. Zapisuje vždy pod jménem `generator`, i když ho spustí agent |
| `backup [cíl]` | konzistentní kopie databáze a náhledů. Bez cíle do `~/Backups/<projekt>-portal/<čas>`; zadaný cíl se použije přesně tak, jak je (bez podsložky s časem), a existující zálohu v něm nepřepíše |
| `doctor` | co na stroji chybí |

Každý krok `import` hlásí `ok`, `vynechano` (s důvodem) nebo `CHYBA`. Vynechaný krok není chyba: například
architektura z kódu se přeskočí, dokud je `docs/layers.json` prázdný nebo v repu není žádný zdrojový
soubor s hlavičkou.

## 5. Proměnné prostředí

| Proměnná | Význam |
|---|---|
| `ITHACA_LIB` | kořen ithaca-lib; má přednost před souborem `project-web/.ithaca-lib` a před `deps/ithaca-lib` |
| `ORCH_DATA_DIR` | datová složka portálu (má přednost před `data_dir` v `project.json`) |
| `ITHACA_ORCH_CONFIG` | cesta k `project.json`; klient z ní vezme port a název projektu. Nastavuje ji `run.sh` |
| `ITHACA_ORCH_ACTOR` | jméno zapisujícího (vlastník úseku, koordinátor, `review-<…>`, `generator`); bez známého jména portál zápis odmítne (kapitola 9) |
| `ITHACA_ORCH_URL`, `ITHACA_ORCH_PROJECT` | přímé zadání adresy a názvu projektu; mají přednost před konfigurací |

S `ITHACA_ORCH_CONFIG` klient nikdy nezkouší jiné porty: buď běží portál projektu, nebo skončí chybou.
Před každým zápisem ověří název projektu na serveru a při neshodě nic nezapíše. Klient spuštěný přímo, bez
`run.sh client` a bez proměnných, skončí chybou a řekne, co nastavit; žádné porty nezkouší.

## 6. Záhlaví portálu

Záhlaví vždy ukazuje jméno repozitáře (z adresy `origin`, jinak jméno složky), pracovní složku, větev
s commitem a porty dalších běžících aplikací projektu. Složka a větev patří checkoutu, ze kterého byl portál
spuštěn; příkazy z jiného worktree mluví s týmž portálem, a proto vidí tytéž údaje. Aplikaci přihlásí ten, kdo ji spustil:

```
project-web/run.sh client state app:<jméno> <port>    # nebo adresa http://127.0.0.1:<port>/…
project-web/run.sh client state app:<jméno> ""        # odhlášení
```

Místo portu jde zapsat celá místní adresa aplikace, např. `http://127.0.0.1:8080/admin`. Plné kolečko za
portem znamená, že na portu něco naslouchá, prázdné, že ne (přihlásit jde i aplikaci, která ještě neběží).
Po odhlášení klíč ve stavu zůstane s prázdnou hodnotou, ale ze záhlaví aplikace zmizí.

## 7. Co kostra zakládá a proč

Kostra vychází z praxe projektů, které portál používají. Každý dokument odpovídá jedné oblasti řízení:

| Oblast | Dokument | Stránka portálu |
|---|---|---|
| Cíle | `features.md`: cíle, ne-cíle, funkce s měřitelným kritériem | Cíle a funkce |
| Architektura | `bootstrap.md` (principy), `layers.json`, `architecture/design/`, `deviations.md` | Postup a principy, Moduly, Plachty, Odchylky |
| Knihovny | `libraries.md`: části ithaca-lib a externí knihovny | Knihovny, Knihovna |
| Úkoly a plán | `roadmap.json`, úkoly v portálu | Přehled, Roadmapa |
| Kontroly | `checks.md`: doporučená sada kontrol | Kontroly, Brány, Testy |
| Revize | `review-manifest.md` (malý model v kolech), `audit.md` (větší model) | Revize, Audit |
| Čistota kódu | `rules.md`, kapitola 2, s tím, jak se každé pravidlo ověřuje | Pravidla |
| Rozpracovaná práce | `wip.md`, `handoff/` | Rozpracováno |
| Práce s portálem | `portal-agents.md` | Návod pro agenty |

Stav „hotovo“ a „ověřeno“ portál odvozuje z výsledků testů a bran, které zapisují generátory. Agent je
ručně nezapisuje.

## 8. Úpravy a rozšíření

- Projekt si portál přizpůsobuje v tomto pořadí: `project.json` (úseky, stránky `pages`, kořeny dokumentace),
  vlastní dokumenty v repu, vlastní generátory v nástrojích projektu, teprve potom úprava kódu portálu.
- Doplněk užitečný i jiným projektům patří sem, do ithaca-lib, aby se kopie portálu nerozcházely.
  Rozhraní se jen přidává, nemění. Změna jde s testem a dokumentací.
- Testy: `python3 -m unittest discover -s orchestrator/tests`. Lint hlaviček a vrstev:
  `python3 tools/codemap.py --root . --lint --layers docs/layers.json`. Nástroj `tools/codemap.py` leží
  v kořeni ithaca-lib; generuje i mapu kódu v `docs/code-map/` (po změně kódu `python3 tools/codemap.py --root .`).

Kam co v kódu patří (všechny cesty jsou v `orchestrator/`):

| Chci přidat | Kde |
|---|---|
| stránku s dokumentem z repa | bez kódu: klíč `pages` v `project.json` |
| pole nebo zdroj záznamů | `db.py`: slovník `RESOURCES` (pole, výčty, `patch` = měnitelná pole, `fixed` = pole jen pro založení). Sloupec do existující databáze doplní server sám při startu. Pravidlo nad daty (povinná kombinace polí, odkaz na jiný záznam) patří do `_check_rules`. Pole popiš v `docs/orchestrator-api.md`; klient změnu nepotřebuje. Test v `tests/test_api.py` nebo `tests/test_project.py` |
| pravidlo, kdo smí co zapsat | `server.py`, funkce `authorize` (jediné místo; volá se pro každý zápis a vrací tělo s doplněným autorstvím); odvození role ze jména v `project.py`, funkce `actor_role`. Chybová zpráva říká, co má zapisující udělat. Test v `tests/test_authorize.py` |
| cestu API | `server.py`, metoda `route_api` a vlastní `route_<jméno>`; popis do `docs/orchestrator-api.md` |
| záložku nebo vykreslení ve webu | `static/app.js` (společné záložky, obnovování), `static/project.js` (záložky projektu), `static/index.html`, `static/style.css` |
| logiku webu, kterou jde testovat bez prohlížeče | `static/refresh.js` a test `tests/test_refresh.js` |
| generátor | dva druhy: soubor do datové složky po vzoru `sails.py` nebo `library_usage.py` (krok do `provision.py`, funkce `import_all`), nebo zápis záznamů přes REST po vzoru `provision.py`, funkce `import_junit` (nikdy přímo do databáze) |
| soubor kostry projektu | šablona v `templates/` a řádek v seznamu `DOCUMENTS` v `provision.py`; test v `tests/test_provision.py` |
| parser dokumentu z repa | po vzoru `features.py`, `glossary.py`, `rules.py`; zapojit do `provision.py`, funkce `check` |

## 9. Role a pravidla zápisu

Portál běží vždy nad jedním projektem (`project.json`); režim bez projektu neexistuje. Každý zápis nese jméno
zapisujícího (proměnná `ITHACA_ORCH_ACTOR`, hlavička `X-Actor`) a portál podle něj určí roli:

| Role | Jméno | Smí zapsat |
|---|---|---|
| uživatel | `user` (webové rozhraní) | vše kromě výsledků testů a bran |
| koordinátor | vlastník `default_section` z `owners`; další v `actors` | vše kromě výsledků testů a bran, v kterémkoli úseku; ne stav nálezu `verified` |
| agent | vlastník úseku z `owners` | jen ve svém úseku: deník, úkoly, zpětná vazba, nálezy, kontrakty, požadavky, odkazy, náhledy |
| revizor | jméno začínající `review-`; další v `actors` | body invariantu, verdikty shody GUI, nálezy (i stav `verified`), deník, zpětná vazba |
| generátor | `generator`; další v `actors` | výsledky testů a brány (jen on), nálezy, fáze, deník, stav |

- Další jména přidá klíč `actors` v `project.json`: `{"jméno": "coordinator" | "agent" | "reviewer" | "generator"}`.
  Agent z `actors` bez vlastního úseku smí zapsat jen deník, úkoly a zpětnou vazbu do `default_section`.
- Zápis pod jménem bez role, do cizího úseku nebo do zdroje či pole, které roli nepatří, skončí chybou `403`
  se zprávou, co udělat místo toho. Čtení je volné.
- Pole `author` (u deníku `agent`, u revizí `reviewer`) doplní server jménem zapisujícího.
- Jméno je deklarativní (lokální nástroj bez přihlášení). Pravidla chrání před omylem, ne před úmyslem;
  nejde o řízení přístupu.

Úplná pravidla jsou v [docs/orchestrator-api.md](../docs/orchestrator-api.md), kapitola „Role a právo zápisu“.
