# Orchestrátor – REST API projektového portálu

Orchestrátor je pasivní tabule: lehký webserver v Pythonu (jen standardní knihovna) nad databází SQLite
v datové složce projektu. Nic sám nespouští. Agenty řídí koordinátor; server jen přijímá a vydává záznamy.

- Portál běží vždy nad jedním projektem, který popisuje soubor `project.json`
  (viz [Projektová konfigurace](#projektová-konfigurace---project)). Bez něj se server nespustí.
- Adresa: `http://127.0.0.1:<port z project.json>`. Záložní port není: když port drží cizí proces, start
  skončí chybou. Skutečný port je i ve stavu (`GET /api/state`) a v souboru `port` v datové složce.
- Spuštění: `python3 orchestrator/orchestrator.py --project cesta/project.json start | serve | stop | restart | status | open`
  (nebo `ORCH_PROJECT=cesta/project.json`); data, log a pid v datové složce projektu
  (viz [Datová složka – přehled](#klient-pro-příkazovou-řádku)). V repozitáři projektu totéž dělá
  `project-web/run.sh`. Příkazy `init`, `doctor`, `test` a `help` projekt nepotřebují.
- Přístup jen z tohoto stroje (kontrola hlaviček `Host` a `Origin`).
- Založení portálu v repozitáři projektu (konfigurace, kostra dokumentů, ovládací skript) popisuje
  [orchestrator/README.md](../README.md) a kapitola [Založení portálu a příkazy nad projektem](#založení-portálu-a-příkazy-nad-projektem).
- Co webové rozhraní ukazuje a jak (záložky, přehled, obnovování, mockupy, GUI design), popisuje [web.md](web.md).
- Těla požadavků i odpovědi jsou JSON v UTF-8. Chyba má tvar `{"error": "popis"}`.
- Hlavička `X-Actor` říká, kdo zapisuje: webGUI posílá `user`, agenti své jméno. Podle jména server určí
  roli a zápis, který roli nepatří, odmítne (`403`, viz [Role a právo zápisu](#role-a-právo-zápisu)).
## Úseky

Každý záznam patří do jednoho úseku (`section`). Úseky určuje `sections` v `project.json`; výchozí hodnota
pole `section` je `default_section`. Agent zapisuje jen do úseku, který vlastní.

## Zdroje

Všechny zdroje mají `id`, `created_at`, `updated_at` a stejné operace. Hodnota mimo výčet = `400`. Číselná pole
(`0` / `1`, pořadí, procenta, id) se v JSON posílají jako čísla. Hlavička `X-Actor` říká, kdo zapisuje: zapisuje
se do událostí (`/api/events`) a do historie změn a server podle ní rozhoduje, zda zápis projde. Zápis bez
hlavičky (nebo s prázdnou) nenese žádné jméno a skončí `403` se zprávou `zapis bez jmena odmitnut: …`, která
říká, jak jméno nastavit (`ITHACA_ORCH_ACTOR`), a vyjmenuje jména, která projekt zná.

Pole s autorstvím – `author`, u deníku `agent`, u `checks` a `screen-reviews` `reviewer` – **doplní server**
jménem z `X-Actor`, když v těle `POST` chybí (nebo je prázdné). Jiné jméno než své smí uvést jen koordinátor
a uživatel (zapisují za někoho); ostatním vrátí server `403`. Kde tabulka uvádí výchozí úsek, je to
`default_section` projektu.

| Operace | Cesta | Popis |
|---|---|---|
| `GET` | `/api/<zdroj>` | Výpis. Filtry: libovolné pole (`?section=core&status=open`), `since_id`, `limit` (výchozí 200, nejvýš 1000), `order=asc\|desc` (výchozí `desc`). |
| `POST` | `/api/<zdroj>` | Nový záznam. Odpověď `201` a celý záznam. Neznámé pole = chyba `400`. |
| `GET` | `/api/<zdroj>/<id>` | Jeden záznam. |
| `PATCH` | `/api/<zdroj>/<id>` | Změna povolených polí. Pole, které měnit nelze (pole jen pro založení; u zdrojů „záznamy se nemění“ každé), nebo neznámé pole = `400` a nic se nezmění; neexistující `id` = `404`. |
| `GET` | `/api/<zdroj>/<id>/history` | Historie změn záznamu od nejstarší: `[{id, created_at, resource, row_id, field, old, new, actor}]`. Jeden řádek za každé pole, jehož hodnota se při `PATCH` opravdu změnila (hodnoty jako text). Neexistující `id` = `404`. |

Pořadí kontrol při zápisu: nejdřív právo zápisu (`403`), potom tvar a hodnoty (`400`), nakonec existence záznamu
(`404`). Která pole lze měnit (`patch`) a která se nastavují jen při založení (`fixed`), vrací `/api/meta`.

### `journal` – deník úloh

Co který agent udělal. Záznamy se nemění.

| Pole | Hodnoty | Poznámka |
|---|---|---|
| `agent` | text | jméno agenta; doplní server z `X-Actor` |
| `section` | úsek | výchozí `default_section` |
| `task` | text | krátké jméno úkolu |
| `status` | `info`, `started`, `progress`, `done`, `blocked`, `error` | výchozí `info` |
| `text` | text | povinné |
| `stream` | číslo | id streamu (fáze), ke kterému záznam patří; `0` = žádný. Je to pole `id` z `GET /api/streams` (`run.sh client list streams order=asc`), ne `key` z `docs/roadmap.json` |
| `commit`, `branch` | text | commit a větev, ke kterým záznam patří; jen při založení |

Server sám do deníku nic nezapisuje (ani svůj start; ten je ve stavu, klíč `started_at`).

### `posts` – posty, poznámky a připomínky uživatele

Zapisuje jen uživatel a koordinátor.

| Pole | Hodnoty | Poznámka |
|---|---|---|
| `kind` | `post`, `note`, `reminder` | výchozí `post` |
| `author` | text | doplní server z `X-Actor` |
| `section` | úsek | |
| `text` | text | povinné |
| `status` | `new`, `seen`, `done` | výchozí `new` |
| `pinned` | `0` / `1` | připnutí nahoru v záložce Poznámky; výchozí `0` |

Měnit lze `status`, `text`, `section`, `kind`, `pinned`.

### `backlog` – úkoly a otázky na uživatele

| Pole | Hodnoty | Poznámka |
|---|---|---|
| `kind` | `task`, `question`, `idea`, `bug` | výchozí `task` |
| `section` | úsek | |
| `title` | text | povinné |
| `text` | text | |
| `status` | `open`, `in_progress`, `handed_over`, `accepted`, `answered`, `rejected`, `duplicate` | výchozí `open` |
| `blocking` | `0` / `1` | `1` = bez odpovědi nelze v dané věci pokračovat |
| `priority` | číslo | `1` = nejvyšší; výchozí `2` |
| `answer` | text | odpověď uživatele na otázku |
| `author` | text | doplní server z `X-Actor` |
| `source_post_id` | číslo | post, ze kterého položka vznikla (`0` = žádný) |
| `stream` | číslo | id streamu (fáze); `0` = žádný. Pole `id` z `GET /api/streams`, ne `key` z `docs/roadmap.json` |
| `commit` | text | commit, kterým byla práce předána nebo přijata; hash, nebo text `bez commitu: <důvod>` |
| `replaced_by` | číslo | id položky, která tuto nahrazuje (`0` = žádná) |

Měnit lze `kind`, `section`, `title`, `text`, `status`, `blocking`, `priority`, `answer`, `stream`, `commit`,
`replaced_by`. Když `PATCH` nastaví `answer` a neuvede `status`, stav se sám změní na `answered`.

Stavy úkolu: `open` → `in_progress` → `handed_over` (agent práci předal) → `accepted` (koordinátor nebo uživatel
ji ověřil a přijal). Stav `done` neexistuje. Otevřená práce jsou stavy `open`, `in_progress` a `handed_over`.

- `handed_over` i `accepted` vyžadují neprázdné `commit` (v témže zápisu, nebo už uložené); jinak `400`. U práce,
  která commit nemá, se uvede výslovně `bez commitu: <důvod>`. Dokud je položka předaná nebo přijatá, nejde
  `commit` vyprázdnit. `accepted` smí zapsat jen koordinátor nebo uživatel.
- `duplicate` vyžaduje `replaced_by` s id jiné existující položky backlogu; jinak `400`.
- `answer` a stav `answered` zapisuje jen koordinátor nebo uživatel.

**Otázka na uživatele:** agent založí položku `kind=question` (podle potřeby `blocking=1`)
a pokračuje v nezávislé práci. Uživatel odpoví ve webGUI. Agent se o odpovědi dozví přes
`GET /api/events?actor=user&since_id=N` nebo příkazem klienta `wait`. Aby odpověď neunikla, poznamená si agent
`last_event_id` ze `/api/summary` **před** položením otázky a použije ho jako `since_id` (`wait --since-id N`).
Každá událost má vlastní `id` (to je číslo pro další `since_id`) a pole `resource`, `row_id`, `action`, `actor`.
`wait` skončí při jakémkoli zápisu uživatele; zda jde o odpověď na tuto otázku, se pozná podle `resource=backlog`
a `row_id` otázky, nebo dotazem `GET /api/backlog/<id>` (pole `answer`, stav `answered`).

### `api-items` – požadavky na API, rizika a shrnutí architektury

| Pole | Hodnoty | Poznámka |
|---|---|---|
| `section` | úsek | kdo požadavek vznáší |
| `kind` | `requirement`, `risk`, `doc`, `summary` | výchozí `requirement`; `summary` = shrnutí architektury jedné části pro ostatní úseky |
| `title` | text | povinné |
| `text` | text | |
| `status` | `open`, `agreed`, `done`, `rejected` | výchozí `open` |
| `author` | text | doplní server z `X-Actor` |

Měnit lze `section`, `kind`, `title`, `text`, `status`.

### `decisions` – historie rozhodnutí a konverzací

Zapisuje jen koordinátor nebo uživatel.

| Pole | Hodnoty | Poznámka |
|---|---|---|
| `kind` | `decision`, `conversation` | výchozí `decision` |
| `section` | úsek | |
| `title` | text | povinné |
| `text` | text | |
| `author` | text | kdo záznam napsal; doplní server z `X-Actor` |
| `decided_by` | `user`, `coordinator`, `agent` | kdo rozhodl; výchozí `coordinator` |
| `supersedes` | číslo | id staršího rozhodnutí, které tento záznam nahrazuje (`0` = žádné); musí existovat, jinak `400` |
| `superseded_by` | číslo | jen v odpovědi (`GET` výpis i jeden záznam): id rozhodnutí, které tento záznam nahrazuje, jinak `0` |

Záznamy se nemění (ani `decided_by` a `supersedes`); nové rozhodnutí se přidá jako nový záznam. Rozhodnutí se
mění tak, že se zapíše nové se `supersedes=<id původního>`; chybová zpráva `400` při pokusu o `PATCH` to
připomene i s id (`… zmenu zapis jako nove rozhodnuti … supersedes=<id>`).

### `links` – odkazy

Rozcestník: repozitáře, dokumentace, běžící služby, lokální cesty.

| Pole | Hodnoty | Poznámka |
|---|---|---|
| `section` | úsek | |
| `title` | text | povinné |
| `url` | text | povinné; adresa `http(s)://…` (ve webGUI klikací) nebo lokální cesta (zobrazí se jako text) |
| `text` | text | popis |
| `author` | text | doplní server z `X-Actor` |
| `status` | `active`, `done` | výchozí `active`; hotové odkazy lze v záložce Poznámky skrýt |
| `pinned` | `0` / `1` | připnutí nahoru; výchozí `0` |

Měnit lze `section`, `title`, `url`, `text`, `status`, `pinned`.

### `streams` – pracovní proudy

Stream je jedna souvislá linka práce, typicky fáze plánu (např. „1 · Zázemí“). Zapisuje ho koordinátor,
uživatel nebo generátor (`run.sh import` z `docs/roadmap.json`).
Záznamy `journal`, `backlog` a `previews` se k němu hlásí polem `stream` (id streamu, `0` = žádný). Do pole
patří `id` záznamu ze zdroje `streams`, ne `key` fáze z `docs/roadmap.json`: klíč je jen začátek názvu
streamu (`<key> · <title>`), id přidělí portál při prvním importu. Zjistíš ho výpisem:

```
project-web/run.sh client list streams order=asc      # u každé fáze pole "id" a "title"
```
Záložka Streamy ukazuje proudy ve sloupcích podle úseku, u každého poslední záznamy deníku
a otevřené úkoly a otázky.

| Pole | Hodnoty | Poznámka |
|---|---|---|
| `section` | úsek | |
| `title` | text | povinné |
| `text` | text | cíl streamu, kdy je hotovo |
| `status` | `planned`, `active`, `waiting`, `done` | výchozí `planned`; `waiting` = čeká na uživatele nebo jiný stream |
| `agent` | text | kdo na něm pracuje |
| `position` | číslo | pořadí ve sloupci |
| `progress` | číslo | postup fáze v procentech 0–100; výchozí `0` |

Měnit lze všechna pole.

```
project-web/run.sh client post journal section=core stream=3 status=progress text="…"
```

### `previews` – náhledy a rendery

Galerie obrázků z práce agentů (rendery, náhledy fitu, textury). Při zápisu si server
obrázek zkopíruje do složky `previews/` v datové složce, takže galerie drží i verze, které se
na disku později přepsaly.

| Pole | Hodnoty | Poznámka |
|---|---|---|
| `section` | úsek | |
| `step` | text | krok workflow nebo úkolu (např. `fit`, `kotvy-brada`, `textura`) |
| `title` | text | povinné |
| `path` | text | povinné; absolutní cesta k existujícímu obrázku (`.png`, `.jpg`, `.jpeg`, `.webp`, `.gif`, nejvýš 64 MB) |
| `text` | text | co náhled ukazuje a co ověřuje |
| `metrics` | text | měřená čísla, nejlépe před → po |
| `author` | text | doplní server z `X-Actor` |
| `stream` | číslo | id streamu (fáze, pole `id` z `GET /api/streams`); `0` = žádný; měnitelné |

Měnit lze `section`, `step`, `title`, `text`, `metrics`, `stream`. Obrázek vrací
`GET /api/previews/<id>/image`.

```
project-web/run.sh client post previews section=app step=kotvy-brada \
    title="Brada po úpravě spline" path=/abs/cesta/render.png metrics="max posun 1,2 mm → 0,4 mm"
```

## Ostatní cesty

| Operace | Cesta | Popis |
|---|---|---|
| `GET` | `/api/summary` | Stav serveru (`state`), počty záznamů (`counts`), otevřené otázky na uživatele (`open_questions`), počet otevřených úkolů (`open_tasks`: položky backlogu druhu `task`, `bug` nebo `idea` ve stavu `open`, `in_progress` nebo `handed_over`), `last_event_id` a `workplace` (viz [Záhlaví: pracoviště](web.md#záhlaví-pracoviště)). |
| `GET` | `/api/state` | Stav jako slovník (`port`, `url`, `started_at`, `pid` a vlastní klíče). |
| `PUT` | `/api/state` | `{"key": "...", "value": "..."}` – uloží jednu hodnotu stavu (ukládá se jako text; klíč se nemaže, prázdný text ho jen vyprázdní). Koordinátor, uživatel a generátor smějí zapsat kterýkoli klíč, agent a revizor jen klíče začínající `app:`. |
| `GET` | `/api/events` | Kdo co zapsal: `since_id`, `actor`, `limit`. Každý `POST` a `PATCH` vytvoří událost `{resource, row_id, action, actor}`. |
| `GET` | `/api/meta` | Popis zdrojů (`fields`, výčtové hodnoty `enums`, měnitelná pole `patch`, pole jen pro založení `fixed`) a projektu (`project`: `title`, `default_section`, `owners`, `actors`, `coordinator`, …) – z něj se skládá webGUI. |
| `GET` | `/api/docs` | Příručka portálu: `{"markdown": "...", "documents": [{path, title, markdown}]}`; `markdown` je tento dokument, `documents` tento dokument a [web.md](web.md). |
| `GET` | `/api/check-runs` | Historie běhů kontrol (viz „Výsledek kontroly a historie“): `kind`, `limit` (výchozí 20, max. 500). |
| `GET` | `/api/trees` | Stromy z architektury (návrh i kód): `{tree, data_tree, interface_tree, modules, layers, sources, errors, guide}`. Uzel stromu: `{key, label, kind, state, purpose, children, signature?, file?, design_purpose?, module?}`; `state` = `built` (v kódu), `planned` (jen navrženo), `extra` (v kódu navíc). `modules[]` nese `depends_on` a `used_by` jako `[{id, state}]`. `guide` je [návod pro práci se stromy](trees.md). |

## Klient pro příkazovou řádku

Agenti nepotřebují `curl`; stačí `python3`:

```
project-web/run.sh client summary
project-web/run.sh client list backlog status=open section=core
project-web/run.sh client post journal section=core status=done commit=0123abc text="Průzkum hotov"
project-web/run.sh client post api-items section=core kind=risk title="..." text=@poznamky.md
project-web/run.sh client patch backlog 3 status=handed_over commit=0123abc
project-web/run.sh client history backlog 3
project-web/run.sh client state app:api 8080
project-web/run.sh client wait --since-id 12 --timeout 600
```

- Hodnota `@cesta` se načte ze souboru (dlouhé texty).
- Číselná pole (`priority`, `blocking`, `position`, `progress`, …) se převedou na číslo jen tehdy, když hodnota
  číslem je (`findings.priority=high` zůstane textem).
- Jméno zapisujícího: proměnná `ITHACA_ORCH_ACTOR`. Když není nastavená (nebo je prázdná), klient před zápisem
  (`post`, `patch`, `state` se dvěma argumenty) sám napíše na chybový výstup řádek `CHYBA: promenna
  ITHACA_ORCH_ACTOR neni nastavena, …` a hlavičku `X-Actor` nepošle; server zápis odmítne (`403`, `zapis bez
  jmena odmitnut`) a vyjmenuje jména, která projekt zná. Čtení jméno nepotřebuje a nic nehlásí.
- Adresa: proměnná `ITHACA_ORCH_URL`, jinak port z `ITHACA_ORCH_CONFIG` (viz níže). Bez jedné z nich klient skončí
  chybou; žádné porty nezkouší.
- Ochrana proti zápisu do cizího projektu: je-li nastavená `ITHACA_ORCH_PROJECT` (název projektu), klient před
  každým zápisem (`post`, `patch`, `state`) ověří `meta.project.title` a při neshodě skončí chybou bez zápisu.
  Agenti projektu musí mít nastavenou buď dvojici `ITHACA_ORCH_URL` a `ITHACA_ORCH_PROJECT`, nebo
  `ITHACA_ORCH_CONFIG` (další odrážka); skript `project-web/run.sh client` nastavuje `ITHACA_ORCH_CONFIG` sám.
- `ITHACA_ORCH_CONFIG=<cesta k project.json>`: adresa je `http://127.0.0.1:<port z konfigurace>` a název projektu
  pro ochranu zápisu se bere z konfigurace. Když portál projektu neběží, klient skončí chybou.
  `ITHACA_ORCH_URL` a `ITHACA_ORCH_PROJECT` mají přednost, jsou-li nastavené.
- `meta` vypíše `/api/meta` (zdroje, pole, povolené hodnoty, projekt).
- `history <zdroj> <id>` vypíše historii změn záznamu.
- `tree [modul] [--data | --api] [--diff]` vypíše strom jako odsazený text pro agenta: bez modulu přehled modulů
  a jejich závislostí, s modulem jeho skladbu a kdo ho používá; `--data` datové struktury a katalogy klíčů,
  `--api` rozhraní ven; `--diff` jen to, co je navržené, v kódu navíc nebo bez popisu. Neznámý modul = chyba se
  seznamem modulů.
- `wait` čeká jen na události s `actor=user` (zápis z webGUI). `--timeout` je v sekundách (výchozí 3600),
  `--interval` také (výchozí 5); bez `--since-id` se bere `last_event_id` z okamžiku spuštění. Skončí kódem `0`,
  když uživatel něco zapsal (vypíše události), a kódem `2` po vypršení času.
- Ostatní příkazy končí kódem `0` při odpovědi `2xx` a kódem `1` jinak; odpověď serveru (i chybu, např. `403`
  s návodem) vypíšou jako JSON na standardní výstup a chybu zopakují řádkem `CHYBA <kód>: …` na chybový výstup.
- Klient je modul `orchestrator/client.py` a volá se přes vstupní bod:
  `python3 orchestrator/orchestrator.py --project <project.json> client <příkaz>` (konfiguraci předá klientovi
  v `ITHACA_ORCH_CONFIG`). V repozitáři projektu `project-web/run.sh client <příkaz>` najde knihovnu
  i konfiguraci; tak jsou psané příklady v tomto dokumentu.
- Hodnota `@cesta` se čte relativně k aktuální složce (nebo absolutně); nečitelný soubor = chyba, nic se nezapíše.
- `X-Actor` koordinátora musí přesně odpovídat vlastníkovi `default_section` z `owners` (kostra z příkazu `init`
  používá `koordinator`); když `default_section` vlastníka nemá, je koordinátorem jméno `coordinator`.

**Proměnné prostředí – přehled**

| Proměnná | Kdo ji čte | Hodnota |
|---|---|---|
| `ORCH_PROJECT` | `orchestrator.py` | cesta k `project.json` (totéž co `--project`) |
| `ORCH_DATA_DIR` | `orchestrator.py` | datová složka (společná pro všechny worktree repozitáře); přednost před `data_dir` |
| `ITHACA_ORCH_CONFIG` | klient | cesta k `project.json`; z něj port a název projektu |
| `ITHACA_ORCH_URL` | klient | adresa portálu; přednost před konfigurací |
| `ITHACA_ORCH_PROJECT` | klient | **název** projektu (ne cesta) pro ochranu zápisu; přednost před konfigurací |
| `ITHACA_ORCH_ACTOR` | klient | jméno zapisujícího do hlavičky `X-Actor`; bez něj klient hlavičku neposílá, před zápisem to sám oznámí a server zápis odmítne (`403`, „zapis bez jmena odmitnut“). Pole `author`, `agent` a `reviewer` podle něj doplní server. Generátory `import` a `junit` ji nečtou a zapisují vždy jako `generator` |
| `ITHACA_LIB` | `project-web/run.sh` | kořen ithaca-lib |

**Datová složka – přehled**

| Jak portál běží | Kde jsou data (databáze, `port`, pid `orchestrator.pid`, log `logs/orchestrator-run.log`, plachty, náhledy) |
|---|---|
| `orchestrator.py --project` | `ORCH_DATA_DIR`, jinak `data_dir` z `project.json` (výchozí `.orchestrator` vedle něj) |
| `project-web/run.sh` (založeno příkazem `init`) | `project-web/.data/` v hlavním checkoutu repozitáře projektu |
| `server.py` spuštěný přímo (dělá to spouštěč; ručně není třeba) | povinné `--data-dir`; klíč `data_dir` server nečte |

## Projektová konfigurace (`--project`)

Portál řídí právě jeden projekt a bez konfigurace se nespustí:

```
python3 orchestrator/orchestrator.py --project cesta/project.json start   # start | serve | stop | restart | status | open
python3 orchestrator/server.py --project cesta/project.json --data-dir cesta/.project-web   # proces serveru, jak ho pouští spouštěč; --port má přednost před "port"
```

`server.py` vyžaduje `--project` i `--data-dir` a port (z konfigurace nebo `--port`). Příkaz `serve` pustí server
v popředí, `start` na pozadí s pid souborem a logem v datové složce; `stop` zastaví jen instanci ze svého pid
souboru (pid musí souhlasit s tím, co hlásí portál na portu projektu). Obsazený port je chyba; záložní port není.

| Příkaz | Návratový kód |
|---|---|
| `status` | `0` = portál běží a odpovídá (`bezi: pid …`); `1` = neběží (`nebezi`), port drží někdo jiný, nebo proces žije a neodpovídá (`nebezi (neodpovida): …`). Výpis (stav, `projekt`, `data`, `log`) jde vždy na standardní výstup; `run.sh status \|\| run.sh start` tedy spustí portál jen tehdy, když neběží |
| `start` | `0` = běží (nově spuštěn, nebo už běžel); `1` = obsazený port, server se nespustil, nebo neodpovídající instance |
| `stop` | `0` = zastaven, neběžel, nebo pid soubor ukazoval na cizí proces (soubor se smaže, proces se nechá být); `1` = neodpovídající instance |

**Neodpovídající instance.** Proces z pid souboru žije a port přijímá spojení, ale na `GET /api/state` nepřijde
do 2 s žádná odpověď (zaseknutý nebo přetížený server). Že jde o vlastní portál, se pak dokázat nedá: `stop`
ho nezabije a pid soubor nechá na místě, `start`, `restart` a `serve` nic nespustí. Všechny skončí kódem `1` se
zprávou `proces <pid> z pid souboru zije, ale portal na <adresa> neodpovedel na GET /api/state do 2 s` a radou:
zkusit příkaz znovu; když neodpovídá dál, ověřit proces (`ps -p <pid> -o command=`), ukončit ho ručně
(`kill <pid>`) a pustit `start`. Odpoví-li na portu někdo jiný (jiná služba, jiný pid), jde o starý pid soubor:
`stop` ho smaže a proces nechá být.

```json
{
  "title": "můj projekt – řízení",
  "sections": ["main", "core", "relay"],
  "default_section": "main",
  "owners": {"main": "koordinator", "core": "agent-core"},
  "actors": {"lint-gen": "generator", "pomocnik": "agent"},
  "port": 7280,
  "repository_root": "../..",
  "codemap_roots": {"core": "../docs/code-map"},
  "document_roots": {"docs": "../docs", "handover": "/abs/cesta/HANDOVER.md"}
}
```

| Klíč | Význam |
|---|---|
| `title` | povinné; název projektu v záhlaví a titulku webGUI |
| `sections` | povinné; úseky (`[a-z0-9_-]`) pro pole `section` všech zdrojů |
| `default_section` | výchozí hodnota pole `section` (bez klíče `general`); musí být v `sections`; jeho vlastník je koordinátor |
| `key_catalogs` | nepovinné; `{jméno: cesta}` k souborům JSON s katalogem klíčů pro pohled Data: `{"keys": {"case.status": {"type": "string", "purpose": "…"}}}`, nebo `keys` jako seznam objektů se jménem `name`. Popis se bere z `purpose`, `help` nebo `description`; klíče s tečkami se skládají do stromu. Nečitelný soubor se ukáže jako chyba na stránce |
| `owners` | úsek → vlastník (jméno agenta); webGUI ho ukazuje u úseků; vlastník `default_section` = koordinátor, vlastníci ostatních úseků jsou agenti svého úseku |
| `actors` | nepovinné; jméno (`[a-z0-9_-]`) → role `coordinator`, `agent`, `reviewer` nebo `generator` pro jména, která žádný úsek nevlastní (viz [Role a právo zápisu](#role-a-právo-zápisu)) |
| `repository_root` | kořen repozitáře projektu pro „Struktura repa“ |
| `port` | port portálu; explicitní `--port` má přednost |
| `codemap_roots` | jméno → složka s `index.json` z `orchestrator/codemap.py` (mapy kódu pro `/api/codemaps`); bez klíče žádné |
| `document_roots` | jméno → složka (rekurzivně všechny `.md` a `.html` kromě skrytých složek, `build`, `node_modules`, `3rd-party`) nebo jeden soubor |
| `data_dir` | datová složka pro `orchestrator.py --project` (databáze, `logs/`, pid), není-li nastavená `ORCH_DATA_DIR`; výchozí `.orchestrator` vedle `project.json` |
| `glossary` | Markdown slovníčku pojmů (záložka Slovníček) |
| `features` | Markdown katalogu funkcí aplikací (záložka Cíle a funkce) |
| `screens` | Markdown katalogu obrazovek GUI (brána `gui-conformance`) |
| `mockups` | seznam `{section, variant, file, binding}`: HTML mockup GUI pro úsek; `binding: true` = závazná varianta |
| `rules` | Markdown pravidel a poznatků projektu (záložka Pravidla) |
| `pages` | vlastní globální karty: `[{key, label, path, journal_task_prefix, findings}]`; `key` je jedinečné jméno `[a-z][a-z0-9-]{0,31}`, `path` je relativní ke složce `project.json`. Karta ukáže Markdown ze `path` a záznamy deníku, jejichž `task` začíná `journal_task_prefix` (zde záleží na velikosti písmen) (např. karta „Haiku review“ s manifestem kontrol a záznamy `haiku-…`). Volitelné `findings` (jen `true`/`false`, výchozí `false`; jiná hodnota, např. `"ano"`, = chyba načtení celého `project.json`, server nenaběhne) z karty udělá přehled nálezů jednoho auditu: nálezy se `source` == `key`, nebo s kódem, který začíná `journal_task_prefix` bez ohledu na velikost písmen (prefix `sec-` → kódy `SEC-…` i `sec-…`; dva audity se stejným prefixem se na kartě promíchají, proto prefix volit jedinečný a s oddělovačem, např. `sec-`, ne `sec`, který chytí i `SECURITY-…`; prázdný prefix = nálezy jen podle `source`). Řazení podle priority a filtry stavu a priority dělá jen web; API vrací nálezy podle `id`. Karta umí přidat nález (`POST /api/findings`, `source` = `key`, autor = kdo ho v GUI zadal; pole a pravidla v oddílu „`findings` – nálezy auditu a jejich oprava“) a ke každému zapsat `evidence` (vyjádření), `remaining` (způsob opravy) a `status` (`PATCH /api/findings/<id>`, posílá jen změněná pole). Markdown ze `path` je pak sbalený pod nálezy. Změna `pages` se projeví až po restartu portálu (konfigurace se čte při startu). |
| `lessons` | samostatný Markdown poznatků (tabulka pod nadpisem „Poznatky“, sloupce podle záhlaví ID, Datum, Poznatek, Důsledek); bez klíče se poznatky berou z tabulky v `rules` |
| `gui` | `{documents: [{title, path}], applications: [{id, title, section, mockup: "varianta/stránka.html", documents: [{title, path}]}]}` – záložka GUI design |

Relativní cesty se berou od složky souboru `project.json`. Neznámý klíč nebo chybná hodnota
= server se nespustí a vypíše chybu.

Záložky webového rozhraní, přehled, automatické obnovení a záložku Poznámky popisuje [web.md](web.md).

**Kontrola odkazů:** zápis (`POST`, `PATCH`) s `module_id`, které není v žádném zdroji
architektury, nebo s `feature_id`, které není v katalogu `features`, skončí `400` s popisem chyby. Kontrola
proběhne jen, když je s čím porovnat (architektura má moduly, katalog je nastavený a čitelný).

### Role a právo zápisu

Každý zápis (`POST`, `PATCH`, `PUT /api/state`) projde jednou funkcí (`authorize` v `server.py`), která podle
jména v `X-Actor` určí roli a rozhodne, zda zápis do zdroje, úseku a pole projde. `GET` je vždy povolený.
Jméno je deklarativní (lokální nástroj bez přihlášení): pravidla chrání před omylem, ne před úmyslem ani před
útočníkem. Nejde o řízení přístupu.

**Role podle jména** (v tomto pořadí):

| Jméno | Role |
|---|---|
| `user` | uživatel (webGUI); smí totéž co koordinátor a navíc stav nálezu `verified` |
| vlastník `default_section` z `owners` (bez vlastníka jméno `coordinator`); jméno s rolí `coordinator` v `actors` | koordinátor |
| vlastník jiného úseku z `owners` | agent svých úseků |
| jméno z `actors` | role podle `actors`; `agent` bez vlastního úseku smí zapsat jen `journal`, `backlog` a `feedback` do `default_section` |
| `generator` | generátor (vestavěné jméno) |
| jméno začínající `review-` | revizor (nový revizor nepotřebuje změnu konfigurace ani restart) |
| chybějící nebo prázdná hlavička `X-Actor` | bez jména: každý zápis `403` se zprávou `zapis bez jmena odmitnut: …` (jméno nebylo zadáno; nastav `ITHACA_ORCH_ACTOR`) a se seznamem známých jmen |
| cokoli jiného | bez role: každý zápis `403` se zprávou `zapisujici '<jméno>' nema v projektu zadnou roli`, seznamem známých jmen a pokynem nastavit `ITHACA_ORCH_ACTOR` |

V `actors` nejde použít jméno `user`, dát jménu `generator` jinou roli než `generator`, ani dát vlastníkovi úseku
roli revizora nebo generátoru; server se s takovou konfigurací nespustí.

**Zdroj podle role:**

| Role | Smí zapisovat |
|---|---|
| koordinátor, uživatel | vše kromě `test-results` a `gates`, v kterémkoli úseku; `PUT /api/state` kterýkoli klíč |
| agent | `journal`, `backlog`, `feedback`, `findings`, `contracts`, `api-items`, `links`, `previews`; jen ve svém úseku. Ne `posts`, `decisions`, `streams`, `checks`, `screen-reviews`. Stav jen klíče `app:` |
| revizor | `checks`, `screen-reviews`, `findings`, `journal`, `feedback` v kterémkoli úseku. Stav jen klíče `app:` |
| generátor | `test-results`, `gates`, `findings`, `streams`, `journal` v kterémkoli úseku; `PUT /api/state` kterýkoli klíč |

- `test-results` a `gates` zapisují jen generátory a pole `source` musí být neprázdné (`400`).
- **Úsek:** agent zapisuje jen do úseků, které vlastní. U `POST` rozhoduje `section` z těla, bez něj
  `default_section` (ten patří koordinátorovi – agent pole `section` uvádět musí). U `PATCH` rozhoduje úsek
  uloženého záznamu i nový `section` z těla. Zápis do cizího úseku se **odmítne** (`403`); server ho nezapíše
  a do deníku nic nepřidává.

**Pole podle role:**

| Zdroj | Pravidlo |
|---|---|
| `contracts` | stav `frozen` a návrat do `draft` jen koordinátor nebo uživatel; agent smí jen `change_requested`. Zmrazený kontrakt agent jinak nezmění |
| `feedback` | `decision` jiné než `pending` a `reason` jen koordinátor nebo uživatel |
| `backlog` | stav `accepted` jen koordinátor nebo uživatel; `answer` a stav `answered` jen koordinátor nebo uživatel. Stavy `handed_over` a `accepted` navíc potřebují `commit` (`400`, viz zdroj `backlog`) |
| `findings` | stav `verified` jen revizor, generátor nebo uživatel (nikdy agent ani koordinátor) a jen s neprázdným `evidence` (`400`); `refuted` a `wontfix` jen koordinátor nebo uživatel |
| `checks` | při `PATCH` se `status` doplní `reviewer` jménem zapisujícího; cizí jméno smí uvést jen koordinátor nebo uživatel |
| pole s autorstvím | viz [Zdroje](#zdroje): doplní je server, cizí jméno jen koordinátor nebo uživatel |

Zpráva u `403` vždy říká, co udělat místo toho, například `zapis do useku 'app' smi jen jeho vlastnik
(agent-app) nebo koordinator (koordinator); … Navrh zmeny posli jako feedback do sveho useku`. Záznamy, které
server zakládá sám (nález z odchylky při revizi GUI, `author=gui-conformance`), pravidlu autorství nepodléhají.

### `findings` – nálezy auditu a jejich oprava

| Pole | Hodnoty | Poznámka |
|---|---|---|
| `code` | text | povinné; identifikátor nálezu (`C-01`, `H-12`, …); jedinečný a nemění se. `POST` s kódem, který už existuje, skončí `400` s id existujícího nálezu |
| `section` | úsek | |
| `module_id` | id modulu | volitelné; stránka modulu ukazuje nálezy s přesně tímto `module_id` |
| `priority` | `critical`, `high`, `medium`, `low`, `info`, `unrated` | výchozí `medium` |
| `status` | `open`, `in_progress`, `partial`, `fixed`, `verified`, `regressed`, `refuted`, `wontfix`, `duplicate` | výchozí `open`; `verified` = oprava ověřená revizorem (ne tím, kdo opravoval); `duplicate` = totéž co jiný nález |
| `title` | text | povinné |
| `location` | text | soubory a řádky (`cesta:řádek`) |
| `text` | text | scénář a dopad |
| `evidence` | text | důkaz posledního ověření: příkaz nebo test, který běžel, jeho výsledek a commit, nad kterým běžel. Stav `verified` ho vyžaduje neprázdný (v témže zápisu, nebo už uložený), jinak `400`; u ověřeného nálezu ho nejde vyprázdnit |
| `remaining` | text | co ještě zbývá |
| `source` | text | odkud nález pochází (zpráva, triáž) |
| `author` | text | doplní server z `X-Actor` |
| `replaced_by` | číslo | id nálezu, který tento nahrazuje (`0` = žádný); stav `duplicate` ho vyžaduje a musí ukazovat na jiný existující nález, jinak `400` |

Měnit lze vše kromě `code` a `author`. Kdo smí zapsat `verified`, `refuted` a `wontfix`, je v kapitole
[Role a právo zápisu](#role-a-právo-zápisu).

### `test-results` – výsledky testů a sestavení

Zapisují jen generátory (např. příkaz `junit`); ruční zápis kohokoli jiného skončí `403`.

| Pole | Hodnoty | Poznámka |
|---|---|---|
| `run` | text | povinné; jméno běhu (např. `baseline 2026-12-20`) |
| `section` | úsek | |
| `module_id` | id modulu | volitelné; stránka modulu filtruje přesně |
| `feature_id`, `platform` | id funkce z katalogu; platforma | volitelné; z nich se odvozuje stav funkce (prázdná platforma = všechny) |
| `target` | text | povinné; co se testovalo (`relay pytest`, `app (ctest)`) |
| `command` | text | přesný příkaz |
| `status` | `pass`, `fail`, `partial`, `skip`, `error` | výchozí `pass` |
| `metrics` | text | čísla (počty testů, doba) |
| `text` | text | podrobnosti, cesta k logu |
| `author` | text | doplní server z `X-Actor` |
| `source` | text | povinné, neprázdné: odkud výsledek pochází (`soubor @ čas změny`) |

Měnit lze `section`, `module_id`, `feature_id`, `platform`, `command`, `status`, `metrics`, `text`, `source`.

### `contracts` – kontrakty (rozhraní) mezi vrstvami

| Pole | Hodnoty | Poznámka |
|---|---|---|
| `section`, `module_id` | úsek, id modulu | |
| `title` | text | povinné; jméno rozhraní |
| `text` | text | definice nebo odkaz na hlavičku |
| `status` | `draft`, `frozen`, `change_requested` | výchozí `draft`; `frozen` a návrat do `draft` jen koordinátor nebo uživatel |
| `author` | text | doplní server z `X-Actor` |

Měnit lze `section`, `module_id`, `title`, `text`, `status`. Žádost o změnu (`change_requested`) stav přepíše,
ale neztratí se: kdo a kdy stav měnil, vrací `GET /api/contracts/<id>/history`. Důvod žádosti patří do
zpětné vazby (`target_kind=contract`).

### `feedback` – zpětná vazba agentů

| Pole | Hodnoty | Poznámka |
|---|---|---|
| `section`, `author` | úsek; autor (doplní server z `X-Actor`) | |
| `target_kind`, `target` | `module`, `contract`, `plan`, `other`, `lesson` (návrh poznatku); id cíle | výchozí `plan` |
| `title`, `text` | návrh | `title` povinné |
| `severity` | `low`, `medium`, `high`, `critical` | výchozí `medium` |
| `decision`, `reason` | `pending`, `accepted`, `rejected`, `deferred`; důvod | rozhoduje koordinátor nebo uživatel |

Měnit lze `title`, `text`, `severity`, `decision`, `reason`.

### `gates` – brány kvality (semafor)

| Pole | Hodnoty | Poznámka |
|---|---|---|
| `scope` | `project` nebo `module` | výchozí `project` (projektové brány G1–G9) |
| `module_id` | id modulu | u `scope=module` |
| `feature_id`, `platform` | id funkce; platforma | volitelné; brána navázaná na funkci (např. akceptace) |
| `gate` | text | povinné; např. `build`, `tests`, `lint`, `codemap-check`, `totp-isolation`, `log-secrets`, `G4` |
| `status` | `pass`, `fail`, `partial`, `not_run`, `unknown` | výchozí `unknown` |
| `text`, `source` | výsledek; `soubor @ čas` | plní generátor z výstupu nástroje; `source` je povinné a neprázdné |

Záložka Brány ukazuje poslední záznam každé dvojice (`project` nebo `module_id`, `gate`) jako matici.
Brány zapisují jen generátory (`codemap --lint` → brána `lint`, JUnit, import G1–G9); zápis kohokoli jiného,
i z webGUI, skončí `403`. Vlastní generátor projektu posílá `X-Actor: generator` (nebo jméno s rolí `generator`
v `actors`).

### `checks` – checklist primárního invariantu

| Pole | Hodnoty | Poznámka |
|---|---|---|
| `module_id`, `title` | id modulu; bod checklistu | povinné |
| `status` | `open`, `ok`, `fail` | výchozí `open` |
| `reviewer`, `text` | revizní agent; poznámka | `reviewer` doplní server jménem toho, kdo bod založil nebo naposledy změnil jeho stav |

Měnit lze `status`, `reviewer`, `text`. Zapisuje revizor (jméno začínající `review-`), koordinátor nebo uživatel.

### Architektura, struktura repa a použití knihovny

Data se nezapisují ručně po záznamech, ale generují nebo nahrávají jako soubory do datové složky:

| Soubor | Kdo ho vyrábí | Cesta API |
|---|---|---|
| `architecture/design/<úsek>.json` | návrh architektury, jeden soubor na úsek (agent mění jen svůj) | `GET /api/modules`, `GET /api/modules/<id>` |
| `architecture/code/<jméno>.json` | stejný tvar vygenerovaný z kódu (`orchestrator/codemap.py --emit-architecture`) | totéž; GUI porovná plán se skutečností |
| `architecture/design.json`, `code.json` | starší jednosouborový tvar; stále se čte a slučuje | |
| `library-usage.json` | `orchestrator/library_usage.py` | `GET /api/library` |
| – (sken při dotazu) | `orchestrator/repository.py` | `GET /api/repository` |

Tvar architektury (`orchestrator/architecture.py`, další klíče se tolerují):

```json
{"layers": ["shared", "app"],
 "modules": [{"id": "store", "layer": "shared", "language": "C++20", "section": "shared-core",
              "responsibility": "…", "depends_on": [],
              "types": [{"name": "Store", "kind": "class", "file": "src/store.h", "responsibility": "…",
                         "methods": [{"signature": "Result<void> open(Path)", "purpose": "…", "errors": "…", "thread": "worker"}],
                         "fields": [{"name": "path", "purpose": "…"}],
                         "invariants": "…", "replaces_old": "…"}],
              "interfaces": [{"kind": "route", "name": "GET /api/items", "purpose": "…"}],
              "tests": ["store_open_twice"], "invariant_checks": ["Klíč nikdy neopustí enklávu"]}],
 "repo_tree": [{"path": "src/store", "purpose": "…", "section": "shared-core", "module_id": "store"}]}
```

- Sloučení souborů: soubor pojmenovaný podle úseku smí obsahovat jen moduly toho úseku (chybějící `section` se
  doplní, cizí = chyba souboru, soubor se přeskočí); duplicitní id modulu v dalším souboru = chyba, modul se
  přeskočí. Chyby jsou v `errors[zdroj]`, ostatní soubory se načtou.
- `orchestrator/codemap.py --root <repo> --emit-architecture code.json [--layers layers.json]`: modul = `@component`
  souboru, u modulu `files` (soubor a jeho `@purpose`) a `interfaces` (značky `@route` a `@command`), vrstva `L<n>` z pravidel vrstev, `depends_on` z `@depends` (jména komponent projektu a z mapy vrstev;
  externí závislost `<knihovna>:<část>`, např. `ithaca:core`, zůstává vždy, aby šel kód porovnat s návrhem).
- Deklarace s popisem (`orchestrator/declarations.py`): z hlaviček C a C++ (`.h`, `.hpp`) třídy, struktury, veřejné
  metody, volné funkce a datové položky, popis z komentáře nad deklarací (u položky i za řádkem); z Pythonu totéž
  (docstring, jinak komentář nad deklarací, u dataclass anotované položky); Kotlin (`class|interface|object` +
  `fun`) a Swift (`class|struct|protocol|enum|actor|extension` + `func`, bez `private`) jen jména a podpisy.
- Rozhraní ven: řádek komentáře nebo docstringu `@route GET /cesta - popis` nebo `@command jméno [volby] - popis`,
  v kterémkoli jazyce; soubory testů se přeskakují.
- `codemap.py --lint --descriptions` přidá za každý soubor varování s veřejnými jmény bez popisu (`.h`, `.hpp`,
  `.py`, bez testů); bez přepínače jen jeden souhrnný řádek na chybovém výstupu. Chyby lintu z toho nevznikají.
- `GET /api/modules` → `{sources, errors, warnings, layers, modules: [{id, layer, language, responsibility,
  depends_on, section, sources: {design|code: {types, methods, …}}}]}`. Úsek modulu: pole `section`, jinak id,
  pokud je to úsek projektu. Neznámé závislosti a moduly bez úseku jsou ve `warnings`.
- `GET /api/modules/<id>` → `{id, versions: {design|code: modul + dependents}}`.
- `GET /api/repository` → sken `repository_root` (bez `.git`, `build*`, cache a datové složky):
  `{root, files, scanned_at, plan_source, directories: [{path, depth, exists, files, languages, purpose,
  section, module_id, status}]}`; `status` = `ok`, `missing` (záměr bez adresáře), `unexpected` (adresář mimo
  záměr), `inside` (uvnitř zamýšleného adresáře). Výpis do hloubky 4, počty souborů z celého podstromu.
- `library_usage.py --library <ithaca-lib> --project <repo> --data-dir <data>` čte skutečné `#include`
  hlaviček knihovny, komponentu hlavičky z jejího `@component`, vrstvu (`L6`) z `@purpose`, pořadí z
  `docs/layers.json`; použité třídy a funkce hledá jednoduchým skenem identifikátorů (`Device`, `Device::connect`).
  Výstup: `{generated_at, components, modules: {modul: {files, components: {komponenta: {hlavička: [symboly]}},
  depends_mismatch: [{file, missing, extra}]}}, reverse: {komponenta: {modul: [hlavičky]}}, errors}`.
  `depends_mismatch` = rozdíl skutečných includů proti ručním `@depends` souboru. Jméno v `@depends` s prefixem
  (`ithaca:core`) se mapuje na komponentu knihovny (část za posledním `:`); ve výstupu (`missing`, `extra`) jsou
  vždy jména komponent bez prefixu (`core`). Skript je `orchestrator/library_usage.py` v kořeni ithaca-lib.
  Volby (výchozí chování beze změny):
  - `--exclude <cesta>` (opakovatelně, relativně ke kořeni projektu): adresář se neskenuje, např. `deps`, když
    projekt má knihovnu jako submodul a skenuje jinou kopii; kořen knihovny a datová složka se vynechávají vždy.
  - `--depends-mode transitive`: deklarovaná komponenta není „extra“, když ji includované komponenty potřebují
    tranzitivně podle `docs/layers.json` knihovny (konvence projektů, které v `@depends` uvádějí i tranzitivní
    části); `direct` (výchozí) = jen přímé includy. „Chybí“ se i v režimu `transitive` počítá jen z přímých
    includů: tranzitivně potřebná komponenta, která v `@depends` není, se jako chybějící NEhlásí.
  - `--extra-separate`: soubory s nadbytečnými `@depends` jdou do `depends_extra: [{file, extra}]` modulu,
    `depends_mismatch` pak nese jen chybějící (`extra: []`). Soubor s oběma stavy je v obou polích se stejnou
    cestou, např. `depends_mismatch: [{"file": "src/b.cpp", "missing": ["log"], "extra": []}]` a
    `depends_extra: [{"file": "src/b.cpp", "extra": ["io"]}]`. Výstup má navíc
    `options: {exclude, depends_mode, extra_separate}`.

### Dokumentace a plachty

| Operace | Cesta | Popis |
|---|---|---|
| `GET` | `/api/documents` | Seznam dokumentů `[{root, path, title, kind}]`; `kind` = `markdown` nebo `html`; `title` = první nadpis `# ` (HTML `<title>`), jinak jméno souboru. Nejvýš 2000 souborů. Kořen `orchestrator` = příručka portálu: tento dokument (`api.md`) a popis webového rozhraní (`web.md`). |
| `GET` | `/api/documents/<root>?path=<path>` | Markdown `{root, path, markdown}` (nejvýš 4 MB). Cesta musí být v seznamu a ležet uvnitř kořene (`..` ani symlink ven neprojde). |
| `GET` | `/api/documents/<root>/raw?path=<path>` | Jen HTML: soubor s CSP `default-src 'none'; style-src 'unsafe-inline'; img-src data:; sandbox` a `nosniff`. GUI ho ukáže v `<iframe sandbox="">` (bez skriptů). Markdown přes `/raw` ani HTML bez `/raw` neprojde (`404`). |
| `GET` | `/api/diagrams` | Plachty (velké mapy závislostí): `[{path, size}]` – všechny `.svg` v `<data-dir>/diagrams/`. |
| `GET` | `/api/diagrams/file?path=<path>` | SVG jedné plachty: `image/svg+xml`, `Content-Security-Policy: default-src 'none'; style-src 'unsafe-inline'; img-src data:; sandbox`, `nosniff`. |

Jak webové rozhraní dokumenty a plachty vykresluje, je ve [web.md](web.md#dokumentace-pravidla-a-plachty).

### Výsledek kontroly a historie

Architektura (každý zdroj zvlášť), funkce, slovníček a obrazovky se při každém `GET` znovu kontrolují.
Odpověď kromě dosavadního `warnings` (tvar beze změny) nese výsledek kontroly: `check` u `/api/glossary`,
`/api/features`, `/api/screens` a `checks: {design?, code?}` u `/api/modules`. Bez nastaveného souboru je `check: null`.

```json
{"kind": "architecture:design", "status": "ok", "count": 52,
 "checked_at": "2026-12-21T00:31:05Z", "evaluated_at": "2026-12-21T09:12:40Z", "stale": false,
 "branch": "main", "commit": "b34b5db", "run_id": 7, "warnings": [],
 "sources": [{"path": "/…/architecture/design/app-example.json", "mtime": "2026-12-20T22:10:00Z", "size": 18233}]}
```

| Pole | Význam |
|---|---|
| `kind` | `architecture:design`, `architecture:code`, `features`, `glossary`, `screens` |
| `status` | `ok` (bez varování), `warnings`, `error` (soubor nejde přečíst nebo má chybný tvar) |
| `count` | počet modulů, funkcí, pojmů nebo obrazovek |
| `checked_at` | UTC, kdy byl **tento** výsledek poprvé zjištěn (řádek v `check_runs`); dokud se nezmění výsledek ani zdroje, nemění se |
| `evaluated_at` | UTC, kdy kontrola proběhla v tomto požadavku |
| `stale` | `checked_at` je starší než 24 h (GUI ukáže „staré“) |
| `sources` | zdrojové soubory s `mtime` (UTC) a velikostí |
| `branch`, `commit` | větev a krátký commit repozitáře s daty; `.git` se hledá směrem nahoru od zdrojového souboru, pak od data-dir a nakonec od `project.json`. Bez gitu `null`; odpojený HEAD = `branch: null` s commitem. Git se nespouští, čte se `.git` (i soubor `gitdir:` worktree/submodulu, `packed-refs`). |

Funkce: `check.warnings` obsahuje jen varování katalogu funkcí; varování obrazovek, která `/api/features`
připojuje do `warnings`, patří do kontroly `screens` (vrací se i jako `screens_check`).

`branch` a `commit` v odpovědi jsou aktuální HEAD v čase požadavku; řádek historie se stejným `run_id`
drží HEAD z okamžiku prvního zjištění.

Historie: tabulka SQLite `check_runs` (`kind, checked_at, status, count, branch, commit, warnings_json`,
navíc `sources_json` a otisk). Nový řádek se zapíše **jen při změně** otisku (stav, počet, varování, cesty,
`mtime` a velikost zdrojů); změna gitu sama nový řádek nezapíše. `GET /api/check-runs?kind=&limit=` →
`{runs: [{id, kind, checked_at, status, count, branch, commit, warnings, sources, stale}]}`, nejnovější první.
(`/api/checks` je checklist invariantů, jiný zdroj.)

Jak výsledek kontroly ukazuje webové rozhraní, je ve [web.md](web.md#výsledek-kontrol).

**Externí závislosti**: `depends_on` ve tvaru `<knihovna>:<modul>` (např. `ithaca:core`), který není id modulu
projektu, je externí: nevaruje, modul ho má navíc v `external_depends_on` a stránka modulu ho ukáže zvlášť
(„Externí závislosti“, v grafu vrstva „externí“). Neznámé interní id dál varuje.

### Slovníček, cíle a funkce, mockupy a shoda GUI

Zdroj pravdy jsou soubory v repozitáři projektu (Markdown čitelný člověkem i malým modelem); web je jen čte.

| Operace | Cesta | Popis |
|---|---|---|
| `GET` | `/api/glossary` | `{path, terms: [{term, definition, see, section}], warnings}` ze souboru `glossary`. |
| `GET` | `/api/features` | `{path, features: [{id, title, application, area, version, platforms, modules, manual, criterion, description, cells}], summary, warnings}`. |
| `GET` | `/api/mockups` | `{copied_at, mockups: [{section, variant, page, binding, copied}], errors}`. |
| `GET` | `/api/mockups/<varianta>/<soubor>` | Kopie mockupu z `<data-dir>/mockups/` (jen soubory z indexu kopie). CSP `default-src 'none'; script-src <původ> 'unsafe-inline'; style-src <původ> 'unsafe-inline'; img-src <původ> data:; font-src <původ> data:; connect-src 'none'; frame-src 'none'; form-action 'none'; sandbox allow-scripts`. `<původ>` je explicitní původ serveru (`http://127.0.0.1:<port>`; z hlavičky `Host` jen pro `127.0.0.1`, `localhost` nebo `[::1]` s portem serveru) místo `'self'`: dokument v sandboxu bez `allow-same-origin` má neprůhledný původ a Firefox na něj `'self'` nevztahuje. Firefox z takového dokumentu posílá i u stylů a skriptů `Origin: null`; server ho přijme jen pro `GET /api/mockups/…` (odpověď je bez CORS), jinde dál 403. |
| `GET` | `/api/screens` | `{path, screens: [{id, title, application, section, mockup, view, mode, theme, platforms, features, modules, cells}], warnings}`. |
| `GET` | `/api/screens/<obrazovka>/<platforma>/image` | PNG snímku implementace z `<data-dir>/screenshots/`. |

**Slovníček** (`glossary`): `## Pojem`, definice, volitelně `Viz: modul, Pojem` a `Úsek: <úsek>`. Stránka
modulu ukazuje pojmy, které na modul odkazují (`Viz`) nebo patří do jeho úseku.

ID funkce i obrazovky je z velkých písmen a číslic oddělených `-` (např. `APP-ONB-01`); jakýkoli jiný
nadpis `#`/`##` (např. „Otevřené otázky“) položku ukončí a text pod ním se k ní nepřičte.

**Cíle a funkce** (`features`): `## <ID> · <název>` a řádky `Aplikace`, `Oblast`, `Verze`, `Platformy`, `Moduly`,
`Stav` (ručně jen `planned`, `in_progress`, `blocked`, `later`; `Stav: ios=later` nebo pro všechny `Stav: blocked`;
`later` = plánováno pro pozdější verzi, vlastní barva, do procenta verze se nepočítá),
`Kritérium`; zbytek je popis. Buňka funkce × platforma (`cells`) = `{state, sources}`:
`failing` (navázaný test nebo brána selhala), `verified` (poslední navázané testy i brány prošly a všechny
navázané obrazovky mají verdikt shody s mockupem), `done` (testy prošly), jinak ruční stav (výchozí `planned`).
Navázání = `feature_id` (+ `platform`) u `test-results` a `gates`. `summary[aplikace][verze] = {cells, done, percent}`;
procenta v1.0 ukazuje i přehled. Stránka modulu ukazuje funkce, které modul realizuje (`Moduly`).

**Mockupy** (`mockups`): kopírování mockupů do datové složky (`mockups.py`), jejich vložení do stránky, ukládání
připomínek a velikost rámce popisuje [web.md](web.md#mockupy-vložení-a-velikost-rámce).

**Shoda GUI** (`screens`, brána `gui-conformance`): `## <ID> · <název>` a řádky `Aplikace`, `Úsek`, `Mockup`
(`varianta/stránka.html`), `Pohled`, `Režim`, `Téma`, `Platformy`, `Funkce`, `Moduly`. Snímek implementace uloží
generátor: `python3 orchestrator/screens.py --data-dir <data> --screen <ID> --platform <p> --image s.png --source "…"`
(jen PNG; zdroj a čas pořízení se ukazují). Stav buňky: `missing`, `pending`, `stale` (revize starší než
snímek), `match`, `deviation`. GUI ukáže vlevo mockup, vpravo snímek a formulář revize.

### Pravidla a plachty podle standardu

| Operace | Cesta | Popis |
|---|---|---|
| `GET` | `/api/pages/<key>` | `{key, label, path, markdown, journal_task_prefix, journal: [...], findings_view, findings: [...], warnings}`; `path` absolutní; `findings_view` (bool) = hodnota `findings` karty v `project.json`; `warnings` = seznam textů (např. Markdown ze `path` nejde přečíst); `findings` jen u takové karty (jinak prázdný seznam), vzestupně podle `id`; seznam karet je v `/api/meta` → `project.pages`. |
| `GET` | `/api/rules` | `{path, markdown, lessons: [{id, date, lesson, consequence}], lessons_path, lessons_markdown, warnings}` ze souboru `rules` (a `lessons`); poznatky = první tabulka v sekci s nadpisem obsahujícím „Poznat“; `id` ze sloupce ID nebo z tučného `**P-01**` na začátku poznatku. |
| `GET` | `/api/sails` | Index plachet `{generated_at, source, segments: [{name, title, file, modules}], nodes: [{id, section, layer, boundary, depends_on, used_by, library}], violations: {cycles, forbidden, drift, depends_extra}, reduced_edges}`. |

Jak se pravidla a plachty zobrazují, je ve [web.md](web.md#dokumentace-pravidla-a-plachty).

**Plachty podle standardu** (`python3 orchestrator/sails.py --project project.json --data-dir <data>`, potřebuje
graphviz `dot`): ze sloučené architektury (zdroj `code`, jinak `design`) a `library-usage.json` vygeneruje do
`<data-dir>/diagrams/sails/` přehled úseků (bloky, hrany s počtem závislostí) a segment pro každý úsek a každou
hranici (`boundary` modulu, např. `totp-enclave`): moduly ve clusterech podle vrstev, sousedé mimo segment jen jako
portové uzly, části ithaca-lib jako komponenty, tranzitivní redukce hran (porušení zůstávají), úplná legenda a
odkaz zpět na přehled v každém obrázku, písmo 14 px. Porušení: cykly, zakázaný směr vrstev (závislost na vyšší
vrstvě podle pořadí `layers`) a drift `@depends` (libscan) nebo návrh vs. kód. Drift návrh vs. kód porovnává jen
hrany mezi moduly projektu (rozdíl v závislostech na knihovně hlásí libscan ze skutečných includů); soubory jen s
nadbytečnými `@depends` (`--extra-separate`) jsou zvlášť ve `violations.depends_extra`.

### GUI design

| Operace | Cesta | Popis |
|---|---|---|
| `GET` | `/api/gui` | `{documents: [{title, path, exists, markdown}], applications: [{id, title, section, mockup, documents, design: {tokens, source, fonts: {sans, display, mono}}}], warnings}`; chybějící dokument má `exists=false` (GUI ukáže „připravuje se“, ne chybu). `design.tokens` = ve složce kopie závazného mockupu je `design-tokens.css`; `fonts` jsou font-stacky `--nm-font-*` z jeho `:root`. |
| `GET` | `/api/gui/<aplikace>/tokens` | Živá ukázka design systému: HTML stránka složená z `design-tokens.css` kopie závazného mockupu (CSS a skripty `static/color-chips.js` + `static/design-showcase.js` vložené, data tokenů jako JSON). Stejná CSP jako mockupy (sandbox, `connect-src 'none'`). 404, když aplikace neexistuje nebo soubor není zkopírován. |

Záložku GUI design a živou ukázku design systému popisuje [web.md](web.md#gui-design).

### `screen-reviews` – revize shody GUI s mockupem

| Pole | Hodnoty | Poznámka |
|---|---|---|
| `screen_id`, `platform` | obrazovka a platforma z katalogu | povinné; jinak `400` |
| `verdict` | `match`, `deviation` | povinné |
| `reviewer` | text | doplní server z `X-Actor`; cizí jméno smí uvést jen koordinátor nebo uživatel |
| `text` | text | u `deviation` povinný popis odchylky |
| `section` | úsek | doplní server z obrazovky |
| `finding_id` | číslo | u `deviation` server založí nález `GUI-<obrazovka>-<platforma>-<n>` v úseku obrazovky |

Záznam se nemění; nová revize = nový záznam (rozhoduje poslední). Zapisuje revizor (jméno začínající `review-`),
koordinátor nebo uživatel.

## Založení portálu a příkazy nad projektem

Všechny příkazy má jediný vstupní bod `orchestrator/orchestrator.py`; v repozitáři projektu ho volá
`project-web/run.sh <příkaz>` a projekt i datovou složku doplní sám. Přehled vypíše příkaz `help`.

```
python3 orchestrator/orchestrator.py init --target <repo> --title "<název>" --port <port> [--sections a,b] [--layers x,y] [--web-dir project-web]
python3 orchestrator/orchestrator.py --project <repo>/project-web/project.json check
python3 orchestrator/orchestrator.py --project <repo>/project-web/project.json layers
python3 orchestrator/orchestrator.py --project <repo>/project-web/project.json lint
python3 orchestrator/orchestrator.py --project <…>/project.json import [--library <ithaca-lib>]
python3 orchestrator/orchestrator.py --project <…>/project.json backup [cíl]
python3 orchestrator/orchestrator.py doctor
python3 orchestrator/orchestrator.py --project <…>/project.json junit "<běh>" <úsek> <xml nebo složka> [--feature <id> --platform <p>] [--command "<příkaz>"] [--allow-stale]
python3 orchestrator/orchestrator.py test
```

`--project` lze psát před příkazem i za ním, nebo ho nahradit proměnnou `ORCH_PROJECT`. Datovou složku příkazy
`import` a `backup` berou stejně jako služba: `ORCH_DATA_DIR`, jinak `data_dir` z `project.json`.

| Příkaz | Co dělá | Návratový kód 1 |
|---|---|---|
| `init` | Výchozí `--sections main`, `--layers` prázdné. Ze šablon `orchestrator/templates/*.tmpl` založí `project-web/project.json`, `project-web/run.sh`, `project-web/.gitignore`, místní `project-web/.ithaca-lib` (cesta ke knihovně, není v gitu) a kostru v `docs/` (katalog funkcí, pravidla, poznatky, slovníček, mapa knihoven, postup a principy, návod pro agenty, kontroly, manifest revizí, audit, rozpracováno, odchylky, předávací listy, popis plánů fází `plans/README.md`, `roadmap.json`, vygenerovaný `layers.json` – pro prázdný návrh `{}`, prázdný návrh na každý úsek). Existující soubor nepřepíše; vypíše `vytvoreno` / `ponechano`. První úsek je `default_section` s vlastníkem `koordinator`, ostatní mají `agent-<úsek>`; klíč `actors` je prázdný objekt. | chybné zadání (prázdný název, port mimo 1024–65535, jméno mimo `[a-z0-9_-]`, cílová složka neexistuje) |
| `check` | Načte konfiguraci a dokumenty stejnými parsery jako server. Hlásí: chybu konfigurace, chybějící `port`, varování katalogu funkcí a slovníčku, chybějící soubor stránky nebo kořen dokumentace, chyby návrhu v `docs/architecture/design/*.json` (tvar, soubor mimo úseky, neznámá závislost, vrstva mimo vyhlášený seznam `layers`, rozdílný seznam `layers` ve dvou souborech, prefix knihovny, který není v prvním sloupci tabulek `docs/libraries.md`, chybný klíč `lint_extra`), `docs/layers.json`, který neodpovídá tomu, co by z návrhu vygeneroval příkaz `layers` (zpráva radí `project-web/run.sh layers`), chybný `docs/roadmap.json`. Navazování rozhodnutí (`supersedes`) se nekontroluje: je v databázi, ne v repu. Řádky `DOPLNIT: <soubor>: <počet>` připomínají nevyplněná místa šablon (`<doplň>`) a návratový kód nemění; `docs/plans/README.md` (popis a kostra plánu fáze) se mezi ně nepočítá. | aspoň jeden problém |
| `layers` | Vygeneruje `docs/layers.json` (mapa povolených závislostí pro `codemap --lint`) z návrhu: každé id modulu → seřazené `depends_on` přesně tak, jak je v návrhu (externí `ithaca:core` doslova). Komponenty kódu, které nejsou moduly návrhu (testy, skripty), bere z nepovinného klíče `lint_extra` (objekt komponenta → seznam povolených závislostí) v kterémkoli souboru návrhu. Vypíše počet komponent a `zapsano` / `beze zmeny`. | návrh má chyby (nic se nezapíše) |
| `import` | Kroky v pořadí: návrh architektury (kontrola a kopie do `<data>/architecture/design/`, soubory navíc smaže; chybný návrh se nenahraje), architektura z kódu (`orchestrator/codemap.py --emit-architecture`, jen když `docs/layers.json` není prázdný a v repu je aspoň jeden zdrojový soubor s hlavičkou), použití knihovny (`library_usage.py`; knihovna je ta, ve které nástroj leží, nebo `--library`; krok se vynechá s důvodem, když žádný modul návrhu nezávisí na části knihovny – `ithaca:<část>` v `depends_on` –, a také bez složky `include/`), plachty (`sails.py`, jen s graphviz `dot`), fáze (zapisuje jako `generator`, proměnnou `ITHACA_ORCH_ACTOR` nečte). Každý krok vypíše `ok`, `vynechano` s důvodem nebo `CHYBA`. | aspoň jeden krok `CHYBA` |
| `backup` | Kopie `orchestrator.db` přes zálohovací rozhraní SQLite s `PRAGMA integrity_check` a kopie složky `previews`. Výchozí cíl `~/Backups/<název>-portal/<čas>`; existující zálohu v cíli nepřepíše. | databáze chybí, cíl už zálohu obsahuje, kopie neprošla kontrolou |
| `junit` | Generátor výsledků testů. Z JUnit XML (soubor, nebo složka se soubory `*.xml`; kořen `<testsuite>` nebo `<testsuites>`) zapíše za každou sadu jeden záznam `test-results` (`run`, `section`, `target` = jméno sady, `status`, `metrics` s počty, `text` s větví a commitem repozitáře, `source` = `soubor @ čas změny`, `author=generator`) a jeden záznam `gates` (`scope=project`, `gate=tests`) s nejhorším stavem. Stav sady: `fail` při selhání, chybě nebo **žádném vykonaném testu**; `partial`, když se něco přeskočilo; jinak `pass`. S `--feature` (a `--platform`) se výsledky navážou na funkci z katalogu. **Testy nespouští:** `--command "<příkaz>"` jen uloží text příkazu do pole `command`. **Starý soubor:** je-li čas změny některého souboru XML starší než čas posledního commitu repozitáře (`git log -1 --format=%ct` v kořeni repozitáře), příkaz skončí chybou dřív, než cokoli zapíše, a radí pustit testy znovu nad tímto commitem. S `--allow-stale` zapíše i takový soubor: `text` výsledku i brány začíná `VYSLEDEK ZE SOUBORU STARSIHO NEZ COMMIT (--allow-stale)` a stav sady z takového souboru i brány je nejvýš `partial`. Nemá-li repozitář žádný commit nebo `git` selže, stáří se neověřuje a `text` začíná `STARI SOUBORU NEOVERENO (…)`. Zapisuje jen do běžícího portálu se stejným názvem projektu a vždy pod jménem `generator`, ať je `ITHACA_ORCH_ACTOR` jakkoli. | brána `fail`, chybný vstup, neznámý úsek, portál projektu neběží, soubor XML starší než poslední commit (bez `--allow-stale`) |
| `lint` | Zkontroluje hlavičky zdrojových souborů (`@component`, `@purpose`, `@depends`) v repozitáři projektu nástrojem `orchestrator/codemap.py --lint`; s neprázdným `docs/layers.json` i povolené závislosti. Vynechává složky `docs`, `deps`, složku portálu, cizí kód a prázdné soubory (bez obsahu nebo jen s bílými znaky, např. prázdný `__init__.py`; nenesou kód, a nejsou proto ani v mapě kódu a v architektuře z kódu). Další volby se předají nástroji. | aspoň jedna chyba |
| `doctor` | Vypíše stav nástrojů: Python ≥ 3.9, `git` (povinné), `bash`, `dot`, `node` (volitelné). Obsazený port zjišťuje spouštěč sám (spojením na `127.0.0.1`), žádný další nástroj nepotřebuje. | chybí povinný nástroj |
| `test` | Spustí testy samotného nástroje (`orchestrator/tests`) a lint jeho zdrojových souborů podle `orchestrator/layers.json`. | selhal test nebo lint |

**Fáze ze souboru** (`docs/roadmap.json`):

```json
{"phases": [{"key": "1", "title": "Zázemí", "status": "active", "progress": 40, "text": "Hotovo: … / Teď: … / Dál: …"}]}
```

`key` je jedinečný a bez znaku `·`; `status` jedno z `planned`, `active`, `waiting`, `done`; `progress` celé číslo
0–100. Import zapíše každou fázi jako stream ve `default_section` s názvem `<key> · <title>` a pořadím podle souboru.
Existující stream pozná podle části názvu před ` · ` a změní jen pole, která se liší; streamy, které v souboru nejsou,
nechá být. Zapisuje na `http://127.0.0.1:<port z project.json>` a jen tehdy, když tam běží portál se stejným názvem
projektu; jinak nic nezapíše (`vynechano`, když portál neběží, `CHYBA`, když běží cizí).

**Datová složka:** vstupní bod bere datovou složku z proměnné `ORCH_DATA_DIR`, je-li
nastavená (přednost před `data_dir` z `project.json`). Skript `project-web/run.sh` ji nastavuje na
`<hlavní checkout>/project-web/.data`, takže všechny worktree repozitáře sdílejí jednu databázi.

## Co se necommituje

Datová složka projektu (databáze, port, pid, log, plachty, náhledy; u kostry `project-web/.data/`) není v gitu.
Nástroj si žádné prostředí nezakládá (jen standardní knihovna Pythonu, žádné `.venv`); cache Pythonu
(`__pycache__/`) je v `.gitignore`. Příkaz `clean` proto zanikl; data projektu nemaže žádný příkaz.
