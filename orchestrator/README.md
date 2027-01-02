# Orchestrátor – projektový portál pro vývoj s AI agenty

## 1. Co to je a co není

Orchestrátor je **pasivní projektový portál**: lokální web projektu, na kterém je v každou chvíli vidět, čeho má
projekt dosáhnout, jak je navržený, co je rozpracované, co prošlo kontrolami a co čeká na rozhodnutí uživatele.
Je určený pro projekty, které staví AI agenti pod vedením koordinátora.

- **Je to** server REST API s webovým rozhraním nad databází SQLite, klient pro příkazovou řádku, založení kostry
  řízení projektu ze šablon, generátory (plachty, výsledky testů, použití knihovny) a lint hlaviček souborů
  a závislostí s mapou kódu.
- **Není to** plánovač ani spouštěč: **nic nespouští**, agenty neřídí a nic za ně nerozhoduje. Agenty řídí
  koordinátor; portál jen přijímá a zobrazuje záznamy a hlídá, kdo smí co zapsat.
- **Není součástí knihovny** ithaca-lib: nelinkuje se a knihovna ho nepotřebuje. Leží v ní jako samostatný nástroj
  ve složce `orchestrator/`; vše, co potřebuje, je v této složce.

Tento dokument popisuje, jak portál zprovoznit v libovolném repozitáři. Úplný popis zdrojů, polí a cest API je
v [docs/api.md](docs/api.md), popis webového rozhraní v [docs/web.md](docs/web.md).

**Agent, který má v projektu s portálem pracovat, čte nejdřív [AGENTS.md](AGENTS.md)** – stručný výtah,
co musí vědět, než cokoli zapíše. Tento dokument je pro toho, kdo portál zakládá nebo rozšiřuje.

## 2. Co je potřeba

| Co | Povinné | K čemu |
|---|---|---|
| Python 3.9 nebo novější | ano | celý nástroj: server, klient, spouštěč, generátory, lint |
| balíčky Pythonu | žádné | vše běží jen na standardní knihovně; nic se neinstaluje a žádné virtuální prostředí (`.venv`) nevzniká |
| `git` | ano | jméno repozitáře, větev a společná datová složka pro worktree |
| `bash` 3.2 nebo novější | ne | jen obalový skript `project-web/run.sh`; bez něj se volá vstupní bod přímo |
| graphviz (`dot`) | ne | plachty (mapy závislostí) a seznam porušení (cykly, zakázané směry, rozdíl návrhu a kódu); bez něj se negenerují a porušení se nehlídají |
| `node` | ne | jen testy webového rozhraní samotného orchestrátoru |

Co na stroji chybí, vypíše `python3 <ithaca-lib>/orchestrator/orchestrator.py doctor`. Po založení kostry
(kapitola 5) dělá totéž `project-web/run.sh doctor`. Obsazený port zjišťuje spouštěč sám (socketem), žádný
další nástroj k tomu nepotřebuje. Ověřeno na macOS; spouštěč služby počítá se systémem typu Unix (macOS, Linux).

## 3. Jeden vstupní bod

Všechno se volá jedním příkazem:

```
python3 <ithaca-lib>/orchestrator/orchestrator.py [--project <project.json>] <příkaz> [argumenty]
```

Příkazy nad projektem berou konfiguraci z `--project` (před příkazem i za ním) nebo z proměnné `ORCH_PROJECT`.
V repozitáři projektu se nevolá přímo: skript `project-web/run.sh <příkaz>` najde knihovnu, doplní projekt
a datovou složku a příkaz předá vstupnímu bodu beze změny, takže zná přesně tytéž příkazy.

| Příkaz | Projekt | Co dělá |
|---|---|---|
| `serve` | ano | server v popředí (Ctrl+C ukončí) |
| `start` | ano | spustí portál na pozadí, počká, až odpovídá, a vypíše adresu; pid a log jsou v datové složce |
| `stop` | ano | zastaví portál spuštěný tímto nástrojem. Zastaví jen instanci ze svého pid souboru, a jen když portál na portu projektu hlásí tentýž pid; cizí proces nikdy nezabije. Když proces z pid souboru žije, ale portál neodpovídá, skončí kódem 1 a napíše číslo procesu a co udělat (viz pod tabulkou) |
| `restart` | ano | `stop` a `start` |
| `status` | ano | běží portál? adresa, projekt, datová složka a log. Návratový kód `0` = portál běží a odpovídá, `1` = neběží (nebo neodpovídá), takže funguje `run.sh status \|\| run.sh start` |
| `open` | ano | spustí portál, pokud neběží, a otevře ho ve výchozím prohlížeči |
| `client <příkaz>` | ano | čtení a zápis: `summary`, `meta`, `list`, `get`, `history`, `post`, `patch`, `state`, `wait`. Zápis potřebuje jméno v `ITHACA_ORCH_ACTOR` (kapitola 10) |
| `init` | ne | založí konfiguraci portálu a kostru řízení projektu (kapitola 5) |
| `check` | ano | kontrola konfigurace a dokumentů; každé varování je chyba. Řádky `DOPLNIT` připomínají nevyplněná místa šablon a kód nemění |
| `import` | ano | návrh architektury z repa, architektura z kódu, použití knihovny, plachty, fáze |
| `layers` | ano | vygeneruje `docs/layers.json` (mapa povolených závislostí pro lint) z návrhu: každý modul a jeho `depends_on`, k tomu komponenty z klíče `lint_extra` (testy, skripty). `check` hlásí, když soubor návrhu neodpovídá |
| `lint` | ano | hlavičky zdrojových souborů (`@component`, `@purpose`, `@depends`) a závislosti podle `docs/layers.json`. Vynechává složky `docs`, `deps`, složku portálu, cizí kód a prázdné soubory (bez obsahu nebo jen s bílými znaky, např. prázdný `__init__.py`) |
| `junit "<běh>" <úsek> <xml nebo složka>` | ano | generátor: z JUnit XML zapíše výsledky testů a bránu `tests`; nula vykonaných testů je neúspěch (kód 1). **Testy nespouští**: nejdřív je pusť sám. Soubor XML starší než poslední commit repozitáře odmítne (kód 1, nic nezapíše); `--allow-stale` ho zapíše s poznámkou v poli `text` a nejvýš jako `partial`. Volby `--feature <id> --platform <p>` navážou výsledek na funkci z katalogu, `--command "<příkaz>"` jen uloží text příkazu k výsledku (nic nepustí). Zapisuje vždy pod jménem `generator`, i když ho spustí agent |
| `localize` | ano | zkopíruje nástroj do `project-web/orchestrator/` jako místní instanci projektu, kterou jde upravovat (kapitola 9). `run.sh` ji pak používá přednostně. Existující kopii nepřepíše |
| `backup [cíl]` | ano | konzistentní kopie databáze a náhledů. Bez cíle do `~/Backups/<projekt>-portal/<čas>`; zadaný cíl se použije přesně tak, jak je (bez podsložky s časem), a existující zálohu v něm nepřepíše |
| `doctor` | ne | co na stroji chybí |
| `test` | ne | testy samotného nástroje a lint jeho zdrojových souborů |
| `help` | ne | přehled příkazů; s projektem i cesta ke knihovně a datová složka |

- Port je jen `port` z `project.json`. Záložní port není: když port drží jiný proces, `start` i `serve` skončí chybou.
- Neodpovídající portál: když proces z pid souboru žije a na portu někdo přijímá spojení, ale na
  `GET /api/state` nepřijde do 2 s odpověď (zaseknutý nebo přetížený server), `stop`, `start`, `restart`
  i `serve` skončí kódem 1 se zprávou `proces <pid> z pid souboru zije, ale portal … neodpovedel` a `status`
  vypíše `nebezi (neodpovida): …`. Nástroj takový proces nezabije, protože bez odpovědi nejde dokázat, že
  je to jeho vlastní portál, a pid soubor nechá na místě. Co dělat: zkusit příkaz za chvíli znovu; když
  neodpovídá dál, ověřit proces (`ps -p <pid> -o command=` má ukázat `orchestrator/server.py` a `project.json`
  projektu), ukončit ho ručně (`kill <pid>`) a pustit `start`.
- Neznámý příkaz nebo chybějící projekt skončí kódem 1 se zprávou, co zadat.
- Klient jde volat i bez projektu, když je nastavená `ITHACA_ORCH_URL` (kapitola 6).
- Každý krok `import` hlásí `ok`, `vynechano` (s důvodem) nebo `CHYBA`. Vynechaný krok není chyba: například
  architektura z kódu se přeskočí, dokud je `docs/layers.json` prázdný nebo v repu není žádný zdrojový
  soubor s hlavičkou, a použití knihovny se přeskočí, dokud žádný modul návrhu nezávisí na části knihovny
  ithaca-lib (`ithaca:<část>` v `depends_on`).

## 4. Kde co leží

Nástroj (vše ve složce `orchestrator/` knihovny):

| Co | Kde |
|---|---|
| Vstupní bod | `orchestrator.py` |
| Spouštěč služby (pozadí, pid soubor, log, kontrola portu) | `launcher.py` |
| Server REST API a webového rozhraní, databáze | `server.py`, `db.py`, `project.py` |
| Klient pro příkazovou řádku | `client.py` |
| Založení kostry, kontrola, import, záloha, výsledky testů | `provision.py`, šablony v `templates/` |
| Lint hlaviček a závislostí, mapa kódu | `codemap.py` |
| Generátory a parsery dokumentů | `sails.py`, `library_usage.py`, `mockups.py`, `screens.py`, `features.py`, `glossary.py`, `rules.py` a další |
| Webové rozhraní | `static/`; cizí knihovny (Mermaid s licencí, three.js) v `static/vendor/` |
| Příručka | `docs/api.md` (REST API, klient, konfigurace, příkazy), `docs/web.md` (webové rozhraní) |
| Návod pro agenty | `AGENTS.md` |
| Testy nástroje | `tests/`; mapa vrstev pro lint nástroje `layers.json` |

Projekt (repozitář, ve kterém portál běží):

| Co | Kde | V gitu |
|---|---|---|
| Konfigurace portálu | `project-web/project.json` | ano |
| Ovládání portálu | `project-web/run.sh` | ano |
| Data (databáze, log, plachty, kopie mockupů, pid, port) | `project-web/.data/` **v hlavním checkoutu** | ne (`project-web/.gitignore`) |
| Cíle a funkce | `docs/features.md` | ano |
| Pravidla, poznatky, slovníček | `docs/rules.md`, `docs/lessons.md`, `docs/glossary.md` | ano |
| Mapa vrstev pro lint | `docs/layers.json` (generuje `project-web/run.sh layers` z návrhu) | ano |
| Mapa knihoven | `docs/libraries.md` | ano |
| Návrh modulů po úsecích | `docs/architecture/design/<úsek>.json` | ano |
| Fáze plánu | `docs/roadmap.json` | ano |
| Plány fází (jeden soubor na fázi) a popis, co plán obsahuje | `docs/plans/<klíč fáze>-<název>.md`, `docs/plans/README.md` | ano |
| Návod pro agenty | `docs/portal-agents.md` | ano |
| Postup a architektonické principy | `docs/bootstrap.md` | ano |
| Kontroly, revize, audit | `docs/checks.md`, `docs/review-manifest.md`, `docs/audit.md` | ano |
| Rozpracováno, odchylky, předávání | `docs/wip.md`, `docs/deviations.md`, `docs/handoff/` | ano |

- Zdrojem pravdy jsou soubory v repu. Portál je zobrazuje; návrh architektury a fáze do něj přenáší
  `run.sh import`.
- Datová složka je jedna pro všechny worktree repozitáře: `run.sh` ji hledá v hlavním checkoutu (rodič
  společného adresáře gitu) a předá ji v proměnné `ORCH_DATA_DIR`. Bez `run.sh` platí `ORCH_DATA_DIR`,
  jinak `data_dir` z `project.json`, jinak složka `.orchestrator` vedle něj.
- Cesty v `project.json` jsou relativní ke složce, ve které soubor leží. Neznámý klíč znamená, že se
  server nespustí.
- Jinou složku než `project-web` zvolí `--web-dir` při zakládání.

## 5. Založení v repozitáři projektu

1. Zpřístupni ithaca-lib: buď jako submodul `deps/ithaca-lib` v repozitáři projektu, nebo jako checkout
   kdekoli na stroji. `init` si cestu ke knihovně, ze které byl spuštěn, zapíše do místního souboru
   `project-web/.ithaca-lib` (není v gitu). `run.sh` ji pak najde sám; nic dalšího není třeba nastavovat.
   Worktree soubor nemá (není v gitu), proto `run.sh` čte i `project-web/.ithaca-lib` z hlavního checkoutu. Na jiném stroji nebo po přesunu knihovny soubor přepiš (jeden řádek s cestou), nebo nastav
   proměnnou `ITHACA_LIB`.
2. Zjisti port. Každý repozitář má vlastní a přiděluje ho uživatel; agent si port nevymýšlí a nezkouší
   volné porty, zeptá se. Port se zapisuje na jedno místo: `init --port` ho uloží do klíče `port`
   v `project-web/project.json`, odkud ho čte portál i klient. Uživatel ho navíc sám doplní do popisu
   repozitáře (README). Zbylá místa `<doplň>` v `docs/portal-agents.md`, kapitola 0 (cizí porty, intervaly,
   konvence), vyplní koordinátor po dotazu na uživatele. Záložní port není, obsazený port je chyba při startu.
3. Založ kostru:

```
python3 <ithaca-lib>/orchestrator/orchestrator.py init \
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
  `agent-<úsek>`) a prázdný klíč `actors` pro další jména a role (kapitola 10). Jména si uprav podle projektu.
- Existující soubor se nikdy nepřepíše. Příkaz vypíše, co vytvořil a co ponechal, takže ho lze pustit
  i v repozitáři, který část kostry už má.

4. Spusť a zkontroluj:

```
project-web/run.sh doctor     # co na stroji chybí
project-web/run.sh start      # spustí portál a vypíše adresu
project-web/run.sh import     # nahraje návrh a fáze z repa, vygeneruje plachty
project-web/run.sh check      # konfigurace a dokumenty bez varování; jinak kód 1
project-web/run.sh open       # otevře web ve výchozím prohlížeči
```

Portál si žádné prostředí nezakládá. Prostředí pro testy a nástroje vlastního projektu si projekt zakládá
zvlášť ve svém repu.

Výstup `import` na čerstvé kostře vypadá takto:

```
ok         navrh architektury: 3 souboru
vynechano  architektura z kodu: docs/layers.json je prazdny (navrh jeste nema moduly; mapu generuje prikaz layers)
vynechano  pouziti knihovny: zadny modul navrhu nezavisi na casti knihovny ithaca-lib (zavislost 'ithaca:<cast>' v depends_on)
ok         plachty: plachty: 1 obrazku, 0 modulu (zdroj design), …; cykly 0, zakazane hrany 0, drift 0
ok         faze: 5 fazi (novych 5, zmenenych 0)
```

`check` na čerstvé kostře vypíše několik řádků `DOPLNIT: <soubor>: <počet> nevyplnenych mist` (prochází
všechny dokumenty v `docs/` a hledá značku `<doplň>` a nevyplněné cíle v katalogu funkcí; `docs/plans/README.md`
s kostrou plánu se nepočítá) a nakonec
`kontrola kostry: OK` (kód 0). `DOPLNIT` není varování: připomíná místa, kam má koordinátor něco dopsat.
Varování začíná slovem `VAROVANI` a znamená kód 1. `lint` na kostře bez zdrojových souborů hlásí „0 chyb“,
protože nemá co kontrolovat; začne mít smysl s prvním souborem kódu.

Za stavem je poslední řádek výstupu daného nástroje. U plachet říká, kolik obrázků a modulů vzniklo a kolik
je porušení (cykly, závislosti proti směru vrstev, rozdíly návrhu a kódu). Krok „pouziti knihovny“ běží
jen u projektu, jehož návrh na knihovně závisí (`ithaca:<část>`); text `POZOR: …` u něj je pak varování
nástroje ke knihovně samotné, pro projekt neznamená chybu.

5. Commitni `project-web/` a `docs/`. Dál postupuj podle `docs/bootstrap.md` (od cílů ke kódu).

## 6. Proměnné prostředí

| Proměnná | Význam |
|---|---|
| `ITHACA_LIB` | kořen ithaca-lib; má přednost před souborem `project-web/.ithaca-lib` a před `deps/ithaca-lib` |
| `ORCH_PROJECT` | cesta k `project.json`; totéž co `--project` |
| `ORCH_DATA_DIR` | datová složka portálu, společná pro všechny worktree (má přednost před `data_dir` v `project.json`). Nastavuje ji `run.sh` |
| `ITHACA_ORCH_CONFIG` | cesta k `project.json`; klient z ní vezme port a název projektu. Nastavuje ji `run.sh` |
| `ITHACA_ORCH_ACTOR` | jméno zapisujícího (vlastník úseku, koordinátor, `review-<…>`, `generator`). Bez proměnné klient před zápisem sám napíše, že není nastavená, a portál zápis odmítne zprávou „zapis bez jmena odmitnut“; jméno, které projekt nezná, odmítne zprávou „zapisujici '<jméno>' nema v projektu zadnou roli“ (kapitola 10) |
| `ITHACA_ORCH_URL`, `ITHACA_ORCH_PROJECT` | přímé zadání adresy a názvu projektu; mají přednost před konfigurací |

S `ITHACA_ORCH_CONFIG` klient nikdy nezkouší jiné porty: buď běží portál projektu, nebo skončí chybou.
Před každým zápisem ověří název projektu na serveru a při neshodě nic nezapíše. Klient spuštěný přímo, bez
`run.sh client` a bez proměnných, skončí chybou a řekne, co nastavit; žádné porty nezkouší.

## 7. Záhlaví portálu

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

## 8. Co kostra zakládá a proč

Kostra vychází z praxe projektů, které portál používají. Každý dokument odpovídá jedné oblasti řízení:

| Oblast | Dokument | Stránka portálu |
|---|---|---|
| Cíle | `features.md`: cíle, ne-cíle, funkce s měřitelným kritériem | Cíle a funkce |
| Architektura | `bootstrap.md` (principy), `layers.json`, `architecture/design/`, `deviations.md` | Postup a principy, Moduly, Plachty, Odchylky |
| Knihovny | `libraries.md`: části ithaca-lib a externí knihovny | Knihovny, Knihovna |
| Úkoly a plán | `roadmap.json`, `plans/README.md` (co obsahuje plán fáze a jak se soubor jmenuje), úkoly v portálu | Přehled, Roadmapa |
| Kontroly | `checks.md`: doporučená sada kontrol | Kontroly, Brány, Testy |
| Revize | `review-manifest.md` (malý model v kolech), `audit.md` (větší model) | Revize, Audit |
| Čistota kódu | `rules.md`, kapitola 2, s tím, jak se každé pravidlo ověřuje | Pravidla |
| Rozpracovaná práce | `wip.md`, `handoff/` | Rozpracováno |
| Práce s portálem | `portal-agents.md` | Návod pro agenty |

Stav „hotovo“ a „ověřeno“ portál odvozuje z výsledků testů a bran, které zapisují generátory. Agent je
ručně nezapisuje.

**Stromy.** Z návrhu a z komentářů v kódu portál skládá node-link stromy (skladba, data, rozhraní ven,
závislosti) se stavem každého uzlu; agent je čte příkazem `client tree`. Postup „nejdřív strom, potom kód“:
[docs/trees.md](docs/trees.md).

## 9. Úpravy a rozšíření

**Jak projekt s nástrojem pracuje.** Projekt si orchestrátor instaluje z repozitáře ithaca-lib (kapitola 5)
a používá ho tak, jak je. Když mu v něčem nevyhovuje, přizpůsobí si ho, v tomto pořadí:

1. nastavením v `project.json` (úseky, stránky `pages`, kořeny dokumentace),
2. vlastními dokumenty v repu a vlastními generátory v nástrojích projektu,
3. úpravou kódu portálu ve **vlastní místní instanci**.

Místní instanci založí `project-web/run.sh localize`: zkopíruje nástroj do `project-web/orchestrator/` a do
souboru `ORIGIN` zapíše, z jakého commitu knihovny kopie vznikla. Od té chvíle:

- `run.sh` používá místní instanci přednostně (před knihovnou); příkazy se nemění,
- kód instance patří repozitáři projektu: upravuje se a commituje tam, **do ithaca-lib se necommituje**,
- po změně kódu se portál restartuje (`run.sh restart`) a změna se zapíše do deníku,
- pustit její testy jde `python3 project-web/orchestrator/orchestrator.py test`,
- novější verzi z knihovny si projekt přebírá sám a vědomě (porovnáním s `ORIGIN`); samo se nic neaktualizuje.

Knihovna sama se mění jen tehdy, když jde o obecné vylepšení pro všechny projekty a rozhodne o tom ten, kdo
ithaca-lib spravuje. Agent projektu do ní nezasahuje.
- Testy a lint nástroje: `python3 orchestrator/orchestrator.py test` (pustí
  `python3 -m unittest discover -s orchestrator/tests` a lint zdrojových souborů nástroje podle
  `orchestrator/layers.json`). Lint hlaviček a vrstev celé knihovny:
  `python3 orchestrator/codemap.py --root . --lint --layers docs/layers.json`. Týž nástroj generuje i mapu
  kódu v `docs/code-map/` (po změně kódu `python3 orchestrator/codemap.py --root .`).

Kam co v kódu patří (všechny cesty jsou v `orchestrator/`):

| Chci přidat | Kde |
|---|---|
| stránku s dokumentem z repa | bez kódu: klíč `pages` v `project.json` |
| pole nebo zdroj záznamů | `db.py`: slovník `RESOURCES` (pole, výčty, `patch` = měnitelná pole, `fixed` = pole jen pro založení). Sloupec do existující databáze doplní server sám při startu. Pravidlo nad daty (povinná kombinace polí, odkaz na jiný záznam) patří do `_check_rules`. Pole popiš v `docs/api.md`; klient změnu nepotřebuje. Test v `tests/test_api.py` nebo `tests/test_project.py` |
| pravidlo, kdo smí co zapsat | `server.py`, funkce `authorize` (jediné místo; volá se pro každý zápis a vrací tělo s doplněným autorstvím); odvození role ze jména v `project.py`, funkce `actor_role`. Chybová zpráva říká, co má zapisující udělat. Test v `tests/test_authorize.py` |
| cestu API | `server.py`, metoda `route_api` a vlastní `route_<jméno>`; popis do `docs/api.md` |
| záložku nebo vykreslení ve webu | `static/app.js` (společné záložky, obnovování), `static/project.js` (záložky projektu), `static/index.html`, `static/style.css`; popis do `docs/web.md` |
| logiku webu, kterou jde testovat bez prohlížeče | `static/refresh.js` a test `tests/test_refresh.js` |
| příkaz vstupního bodu | `orchestrator.py`: funkce `command_<jméno>` a řádek v tabulce `COMMANDS`; logika patří do modulu (`provision.py`, `launcher.py`), ne do vstupního bodu. Doplň tabulku v kapitole 3; `run.sh` se nemění, příkazy jen předává. Test v `tests/test_orchestrator.py` |
| chování služby (start, stop, pid soubor, port) | `launcher.py`; test v `tests/test_launcher.py` |
| generátor | dva druhy: soubor do datové složky po vzoru `sails.py` nebo `library_usage.py` (krok do `provision.py`, funkce `import_all`), nebo zápis záznamů přes REST po vzoru `provision.py`, funkce `import_junit` (nikdy přímo do databáze) |
| soubor kostry projektu | šablona v `templates/` a řádek v seznamu `DOCUMENTS` v `provision.py`; test v `tests/test_provision.py` |
| parser dokumentu z repa | po vzoru `features.py`, `glossary.py`, `rules.py`; zapojit do `provision.py`, funkce `check` |

Navržené a zatím nepostavené: [projekt přenositelný i s portálem a správce portálu](docs/zadani-prenositelny-projekt.md).

## 10. Role a pravidla zápisu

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
- Zápis bez jména, pod jménem bez role, do cizího úseku nebo do zdroje či pole, které roli nepatří, skončí
  chybou `403` se zprávou, co udělat místo toho. Čtení je volné.
- Pravidla nad daty vrací `400`: předání (`handed_over`) i přijetí (`accepted`) úkolu potřebuje `commit`,
  stav nálezu `verified` neprázdné `evidence` (příkaz nebo test, jeho výsledek, commit) a rozhodnutí se
  nemění – nahrazuje ho nové rozhodnutí se `supersedes=<id>`.
- Pole `author` (u deníku `agent`, u revizí `reviewer`) doplní server jménem zapisujícího.
- Jméno je deklarativní (lokální nástroj bez přihlášení). Pravidla chrání před omylem, ne před úmyslem;
  nejde o řízení přístupu.

Úplná pravidla jsou v [docs/api.md](docs/api.md#role-a-právo-zápisu), kapitola „Role a právo zápisu“.
