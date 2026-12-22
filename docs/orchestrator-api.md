# Orchestrátor – REST API projektového portálu

Orchestrátor je pasivní tabule: lehký webserver v Pythonu (jen standardní knihovna) nad databází SQLite
v datové složce projektu. Nic sám nespouští. Agenty řídí koordinátor; server jen přijímá a vydává záznamy.

- Portál běží vždy nad jedním projektem, který popisuje soubor `project.json`
  (viz [Projektová konfigurace](#projektová-konfigurace---project)). Bez něj se server nespustí.
- Adresa: `http://127.0.0.1:<port z project.json>`. Záložní port není: když port drží cizí proces, start
  skončí chybou. Skutečný port je i ve stavu (`GET /api/state`) a v souboru `port` v datové složce.
- Spuštění: `./orchestrator-run.sh --project cesta/project.json start | run | stop | restart | status | open | clean`
  (nebo `ORCH_PROJECT=cesta/project.json`); data, logy a pid ve složce `data_dir` projektu. V repozitáři
  projektu totéž dělá `project-web/run.sh`. Příkazy `test` a `help` projekt nepotřebují.
- Přístup jen z tohoto stroje (kontrola hlaviček `Host` a `Origin`).
- Založení portálu v repozitáři projektu (konfigurace, kostra dokumentů, ovládací skript) popisuje
  [orchestrator/README.md](../orchestrator/README.md) a kapitola [Založení portálu](#založení-portálu-provisionpy).
- Těla požadavků i odpovědi jsou JSON v UTF-8. Chyba má tvar `{"error": "popis"}`.
- Hlavička `X-Actor` říká, kdo zapisuje: webGUI posílá `user`, agenti své jméno. Podle jména server určí
  roli a zápis, který roli nepatří, odmítne (`403`, viz [Role a právo zápisu](#role-a-právo-zápisu)).

## Úseky

Každý záznam patří do jednoho úseku (`section`). Úseky určuje `sections` v `project.json`; výchozí hodnota
pole `section` je `default_section`. Agent zapisuje jen do úseku, který vlastní.

## Zdroje

Všechny zdroje mají `id`, `created_at`, `updated_at` a stejné operace. Hodnota mimo výčet = `400`. Číselná pole
(`0` / `1`, pořadí, procenta, id) se v JSON posílají jako čísla. Hlavička `X-Actor` říká, kdo zapisuje: zapisuje
se do událostí (`/api/events`) a do historie změn a server podle ní rozhoduje, zda zápis projde. Bez hlavičky je
zapisující `agent`; to je jméno bez role, takže zápis skončí `403`.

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
| `stream` | číslo | id streamu (fáze), ke kterému záznam patří; `0` = žádný |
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
| `stream` | číslo | id streamu (fáze); `0` = žádný |
| `commit` | text | commit, kterým byla práce předána nebo přijata; hash, nebo text `bez commitu: <důvod>` |
| `replaced_by` | číslo | id položky, která tuto nahrazuje (`0` = žádná) |

Měnit lze `kind`, `section`, `title`, `text`, `status`, `blocking`, `priority`, `answer`, `stream`, `commit`,
`replaced_by`. Když `PATCH` nastaví `answer` a neuvede `status`, stav se sám změní na `answered`.

Stavy úkolu: `open` → `in_progress` → `handed_over` (agent práci předal) → `accepted` (koordinátor nebo uživatel
ji ověřil a přijal). Stav `done` neexistuje. Otevřená práce jsou stavy `open`, `in_progress` a `handed_over`.

- `accepted` vyžaduje neprázdné `commit` (v témže zápisu, nebo už uložené); jinak `400`. U práce, která commit
  nemá, se uvede výslovně `bez commitu: <důvod>`. Zapsat ho smí jen koordinátor nebo uživatel.
- `duplicate` vyžaduje `replaced_by` s id jiné existující položky backlogu; jinak `400`.
- `answer` a stav `answered` zapisuje jen koordinátor nebo uživatel.

**Otázka na uživatele:** agent založí položku `kind=question` (podle potřeby `blocking=1`)
a pokračuje v nezávislé práci. Uživatel odpoví ve webGUI. Agent se o odpovědi dozví přes
`GET /api/events?actor=user&since_id=N` nebo příkazem `client.py wait`. Aby odpověď neunikla, poznamená si agent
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

Záznamy se nemění (ani `decided_by` a `supersedes`); nové rozhodnutí se přidá jako nový záznam.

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
Záznamy `journal`, `backlog` a `previews` se k němu hlásí polem `stream` (id streamu, `0` = žádný).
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
python3 orchestrator/client.py post journal section=core stream=3 status=progress text="…"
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
| `stream` | číslo | id streamu (fáze); `0` = žádný; měnitelné |

Měnit lze `section`, `step`, `title`, `text`, `metrics`, `stream`. Obrázek vrací
`GET /api/previews/<id>/image`.

```
python3 orchestrator/client.py post previews section=app step=kotvy-brada \
    title="Brada po úpravě spline" path=/abs/cesta/render.png metrics="max posun 1,2 mm → 0,4 mm"
```

## Ostatní cesty

| Operace | Cesta | Popis |
|---|---|---|
| `GET` | `/api/summary` | Stav serveru (`state`), počty záznamů (`counts`), otevřené otázky na uživatele (`open_questions`), počet otevřených úkolů (`open_tasks`: položky backlogu druhu `task`, `bug` nebo `idea` ve stavu `open`, `in_progress` nebo `handed_over`), `last_event_id` a `workplace` (viz [Záhlaví: pracoviště](#záhlaví-pracoviště)). |
| `GET` | `/api/state` | Stav jako slovník (`port`, `url`, `started_at`, `pid` a vlastní klíče). |
| `PUT` | `/api/state` | `{"key": "...", "value": "..."}` – uloží jednu hodnotu stavu (ukládá se jako text; klíč se nemaže, prázdný text ho jen vyprázdní). Koordinátor, uživatel a generátor smějí zapsat kterýkoli klíč, agent a revizor jen klíče začínající `app:`. |
| `GET` | `/api/events` | Kdo co zapsal: `since_id`, `actor`, `limit`. Každý `POST` a `PATCH` vytvoří událost `{resource, row_id, action, actor}`. |
| `GET` | `/api/meta` | Popis zdrojů (`fields`, výčtové hodnoty `enums`, měnitelná pole `patch`, pole jen pro založení `fixed`) a projektu (`project`: `title`, `default_section`, `owners`, `actors`, `coordinator`, …) – z něj se skládá webGUI. |
| `GET` | `/api/docs` | Tento dokument jako `{"markdown": "..."}`. |
| `GET` | `/api/check-runs` | Historie běhů kontrol (viz „Výsledek kontroly a historie“): `kind`, `limit` (výchozí 20, max. 500). |

## Klient pro příkazovou řádku

Agenti nepotřebují `curl`; stačí `python3`:

```
python3 orchestrator/client.py summary
python3 orchestrator/client.py list backlog status=open section=core
python3 orchestrator/client.py post journal section=core status=done commit=0123abc text="Průzkum hotov"
python3 orchestrator/client.py post api-items section=core kind=risk title="..." text=@poznamky.md
python3 orchestrator/client.py patch backlog 3 status=handed_over commit=0123abc
python3 orchestrator/client.py history backlog 3
python3 orchestrator/client.py state app:api 8080
python3 orchestrator/client.py wait --since-id 12 --timeout 600
```

- Hodnota `@cesta` se načte ze souboru (dlouhé texty).
- Číselná pole (`priority`, `blocking`, `position`, `progress`, …) se převedou na číslo jen tehdy, když hodnota
  číslem je (`findings.priority=high` zůstane textem).
- Jméno zapisujícího: proměnná `ITHACA_ORCH_ACTOR`. Bez ní posílá klient `agent`, což je jméno bez role: každý
  zápis skončí `403` a zpráva vyjmenuje jména, která projekt zná. Čtení jméno nepotřebuje.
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
- `wait` čeká jen na události s `actor=user` (zápis z webGUI). `--timeout` je v sekundách (výchozí 3600),
  `--interval` také (výchozí 5); bez `--since-id` se bere `last_event_id` z okamžiku spuštění. Skončí kódem `0`,
  když uživatel něco zapsal (vypíše události), a kódem `2` po vypršení času.
- Ostatní příkazy končí kódem `0` při odpovědi `2xx` a kódem `1` jinak; odpověď serveru (i chybu, např. `403`
  s návodem) vypíšou jako JSON na standardní výstup a chybu zopakují řádkem `CHYBA <kód>: …` na chybový výstup.
- Klient je soubor `orchestrator/client.py` v kořeni ithaca-lib; příklady v tomto dokumentu se spouštějí odtud
  s nastavenými proměnnými. V repozitáři projektu se nevolá přímo: `project-web/run.sh client <příkaz>` najde
  knihovnu i konfiguraci.
- Hodnota `@cesta` se čte relativně k aktuální složce (nebo absolutně); nečitelný soubor = chyba, nic se nezapíše.
- `X-Actor` koordinátora musí přesně odpovídat vlastníkovi `default_section` z `owners` (kostra z `provision.py`
  používá `koordinator`); když `default_section` vlastníka nemá, je koordinátorem jméno `coordinator`.

**Proměnné prostředí – přehled**

| Proměnná | Kdo ji čte | Hodnota |
|---|---|---|
| `ORCH_PROJECT` | `orchestrator-run.sh` | cesta k `project.json` (totéž co `--project`) |
| `ORCH_DATA_DIR` | `orchestrator-run.sh` | datová složka; přednost před `data_dir` |
| `ITHACA_ORCH_CONFIG` | klient | cesta k `project.json`; z něj port a název projektu |
| `ITHACA_ORCH_URL` | klient | adresa portálu; přednost před konfigurací |
| `ITHACA_ORCH_PROJECT` | klient | **název** projektu (ne cesta) pro ochranu zápisu; přednost před konfigurací |
| `ITHACA_ORCH_ACTOR` | klient | jméno zapisujícího do hlavičky `X-Actor`; bez něj `agent` (jméno bez role, zápis `403`). Pole `author`, `agent` a `reviewer` podle něj doplní server. Generátory `provision.py import` a `junit` ji nečtou a zapisují vždy jako `generator` |
| `ITHACA_LIB` | `project-web/run.sh` | kořen ithaca-lib |

**Datová složka – přehled**

| Jak portál běží | Kde jsou data (databáze, `port`, pid, logy, plachty, náhledy) |
|---|---|
| `orchestrator-run.sh --project` | `data_dir` z `project.json` (výchozí `.orchestrator` vedle něj), nebo `ORCH_DATA_DIR` |
| `project-web/run.sh` (založeno přes `provision.py`) | `project-web/.data/` v hlavním checkoutu repozitáře projektu |
| `server.py` spuštěný přímo | povinné `--data-dir`; klíč `data_dir` server nečte |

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
python3 orchestrator/client.py state app:api 8080
python3 orchestrator/client.py state app:api ""
```

Hodnota, která není port ani místní adresa, se v záhlaví neukáže (zůstane jen ve stavu).

## Projektová konfigurace (`--project`)

Portál řídí právě jeden projekt a bez konfigurace se nespustí:

```
./orchestrator-run.sh --project cesta/project.json start      # start | run | stop | restart | status | open | clean
python3 orchestrator/server.py --project cesta/project.json --data-dir cesta/.project-web   # přímo; --port má přednost před "port"
```

`server.py` vyžaduje `--project` i `--data-dir` a port (z konfigurace nebo `--port`).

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
| `owners` | úsek → vlastník (jméno agenta); webGUI ho ukazuje u úseků; vlastník `default_section` = koordinátor, vlastníci ostatních úseků jsou agenti svého úseku |
| `actors` | nepovinné; jméno (`[a-z0-9_-]`) → role `coordinator`, `agent`, `reviewer` nebo `generator` pro jména, která žádný úsek nevlastní (viz [Role a právo zápisu](#role-a-právo-zápisu)) |
| `repository_root` | kořen repozitáře projektu pro „Struktura repa“ |
| `port` | port portálu; explicitní `--port` má přednost |
| `codemap_roots` | jméno → složka s `index.json` z `tools/codemap.py` (mapy kódu pro `/api/codemaps`); bez klíče žádné |
| `document_roots` | jméno → složka (rekurzivně všechny `.md` a `.html` kromě skrytých složek, `build`, `node_modules`, `3rd-party`) nebo jeden soubor |
| `data_dir` | datová složka pro `orchestrator-run.sh --project` (databáze, `logs/`, pid); výchozí `.orchestrator` vedle `project.json` |
| `glossary` | Markdown slovníčku pojmů (záložka Slovníček) |
| `features` | Markdown katalogu funkcí aplikací (záložka Cíle a funkce) |
| `screens` | Markdown katalogu obrazovek GUI (brána `gui-conformance`) |
| `mockups` | seznam `{section, variant, file, binding}`: HTML mockup GUI pro úsek; `binding: true` = závazná varianta |
| `rules` | Markdown pravidel a poznatků projektu (záložka Pravidla) |
| `pages` | vlastní globální karty: `[{key, label, path, journal_task_prefix}]`; karta ukáže Markdown ze `path` a záznamy deníku, jejichž `task` začíná `journal_task_prefix` (např. karta „Haiku review“ s manifestem kontrol a záznamy `haiku-…`) |
| `lessons` | samostatný Markdown poznatků (tabulka pod nadpisem „Poznatky“, sloupce podle záhlaví ID, Datum, Poznatek, Důsledek); bez klíče se poznatky berou z tabulky v `rules` |
| `gui` | `{documents: [{title, path}], applications: [{id, title, section, mockup: "varianta/stránka.html", documents: [{title, path}]}]}` – záložka GUI design |

Relativní cesty se berou od složky souboru `project.json`. Neznámý klíč nebo chybná hodnota
= server se nespustí a vypíše chybu.

WebGUI má globálně **Přehled**, **Pravidla**, **Poznámky**, **Cíle a funkce**, **GUI design**
(jen s klíčem `gui`, zvýrazněná), **Úseky**, **Slovníček**, **Plachty**,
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

**Poznámky** (záložka hned za Pravidly): rychlý formulář nahoře (text, volitelně URL a název, úsek – výchozí
`default_section`). S URL se uloží jako `links`, bez URL jako `posts` s `kind=note`; `X-Actor` = `user`. Pod
formulářem jsou poznámky a odkazy všech úseků, nejnovější nahoře, s filtrem úseku, hledáním, úpravou textu a
stavem „hotovo“ (`PATCH status=done`; hotové lze skrýt) a připnutím (`PATCH pinned=1`; připnuté jsou nahoře).
Mazání není; formulář proto varuje „Sem nepatří hesla, klíče ani tokeny“. Klikatelné jsou jen odkazy `http(s)`
(`target=_blank`, `rel="noopener noreferrer"`), jiné schéma (`javascript:`, `file:` …) se ukáže jako text; text
poznámky se vkládá přes `textContent` (žádné HTML). Formulář se při automatickém obnovení nepřekresluje
(rozepsaný text, fokus i pozice zůstanou).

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
| cokoli jiného, i výchozí `agent` bez hlavičky | bez role: každý zápis `403` se seznamem známých jmen a pokynem nastavit `ITHACA_ORCH_ACTOR` |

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
| `backlog` | stav `accepted` jen koordinátor nebo uživatel; `answer` a stav `answered` jen koordinátor nebo uživatel |
| `findings` | stav `verified` jen revizor, generátor nebo uživatel (nikdy agent ani koordinátor); `refuted` a `wontfix` jen koordinátor nebo uživatel |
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
| `evidence` | text | důkaz posledního ověření |
| `remaining` | text | co ještě zbývá |
| `source` | text | odkud nález pochází (zpráva, triáž) |
| `author` | text | doplní server z `X-Actor` |
| `replaced_by` | číslo | id nálezu, který tento nahrazuje (`0` = žádný); stav `duplicate` ho vyžaduje a musí ukazovat na jiný existující nález, jinak `400` |

Měnit lze vše kromě `code` a `author`. Kdo smí zapsat `verified`, `refuted` a `wontfix`, je v kapitole
[Role a právo zápisu](#role-a-právo-zápisu).

### `test-results` – výsledky testů a sestavení

Zapisují jen generátory (např. `provision.py junit`); ruční zápis kohokoli jiného skončí `403`.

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
| `architecture/code/<jméno>.json` | stejný tvar vygenerovaný z kódu (`tools/codemap.py --emit-architecture`) | totéž; GUI porovná plán se skutečností |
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
                         "invariants": "…", "replaces_old": "…"}],
              "tests": ["store_open_twice"], "invariant_checks": ["Klíč nikdy neopustí enklávu"]}],
 "repo_tree": [{"path": "src/store", "purpose": "…", "section": "shared-core", "module_id": "store"}]}
```

- Sloučení souborů: soubor pojmenovaný podle úseku smí obsahovat jen moduly toho úseku (chybějící `section` se
  doplní, cizí = chyba souboru, soubor se přeskočí); duplicitní id modulu v dalším souboru = chyba, modul se
  přeskočí. Chyby jsou v `errors[zdroj]`, ostatní soubory se načtou.
- `tools/codemap.py --root <repo> --emit-architecture code.json [--layers layers.json]`: modul = `@component`
  souboru, vrstva `L<n>` z pravidel vrstev, `depends_on` z `@depends` (jména komponent projektu a z mapy vrstev;
  externí závislost `<knihovna>:<část>`, např. `ithaca:core`, zůstává vždy, aby šel kód porovnat s návrhem); typy a veřejné metody z hlaviček C++
  (třídy a struktury, sekce `public:`, deklarace na jednom řádku), Kotlin (`class|interface|object` + `fun`),
  Swift (`class|struct|protocol|enum|actor|extension` + `func`, bez `private`) a Python (třídy + veřejné `def`).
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
| `GET` | `/api/documents` | Seznam dokumentů `[{root, path, title, kind}]`; `kind` = `markdown` nebo `html`; `title` = první nadpis `# ` (HTML `<title>`), jinak jméno souboru. Nejvýš 2000 souborů. Kořen `orchestrator` = tento dokument. |
| `GET` | `/api/documents/<root>?path=<path>` | Markdown `{root, path, markdown}` (nejvýš 4 MB). Cesta musí být v seznamu a ležet uvnitř kořene (`..` ani symlink ven neprojde). |
| `GET` | `/api/documents/<root>/raw?path=<path>` | Jen HTML: soubor s CSP `default-src 'none'; style-src 'unsafe-inline'; img-src data:; sandbox` a `nosniff`. GUI ho ukáže v `<iframe sandbox="">` (bez skriptů). Markdown přes `/raw` ani HTML bez `/raw` neprojde (`404`). |
| `GET` | `/api/diagrams` | Plachty (velké mapy závislostí): `[{path, size}]` – všechny `.svg` v `<data-dir>/diagrams/`. |
| `GET` | `/api/diagrams/file?path=<path>` | SVG jedné plachty: `image/svg+xml`, `Content-Security-Policy: default-src 'none'; style-src 'unsafe-inline'; img-src data:; sandbox`, `nosniff`. |

Markdown vykresluje webGUI samo do DOM přes `textContent`: surové HTML se zobrazí jako text,
obrázky se nenačítají (jen popisek), klikací jsou jen odkazy `http(s)` (nová karta) a relativní
odkazy na `.md` (otevřou se v prohlížeči dokumentace). Bloky ` ```mermaid ` kreslí lokální Mermaid
v režimu `strict`. Plachty se vkládají jako `<img>`, takže skripty v SVG neběží ani v GUI, ani
při otevření v samostatné kartě (CSP `sandbox`). Soubory do `diagrams/` kopíruje importní skript
projektu; server nic mimo datovou složku neservíruje.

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

GUI: úspěch zeleně „✓ design: kontrola OK (52 modulů) — 2026-12-21 00:31 UTC, main @ b34b5db“, varování
„⚠ design: … — <čas>, <větev> @ <commit>“, chyba „✗ …“; starší než 24 h se štítkem „staré“. Pod tím rozbalovací
„Historie kontrol“ (posledních 10 běhů).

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
mají stránku na celou šířku (`main.wide-page`). Po změně skriptu je třeba kopie obnovit (`run.sh mockups`). Položka `mockups` může mít `previous` (varianta předchozí revize, např.
`"variant-2"`): panel v mockupu ukáže i připomínky `<previous>/<stránka>#…` se štítkem „předchozí revize“ a fronta
zpětné vazby u nich ukáže štítek; nové připomínky se ukládají jen k aktuální variantě. `/api/mockups` vrací
`previous`, `meta.project.mockup_previous: [{section, variant, page, previous}]`. `--feedback` importuje připomínky `[{id, page, view, mode, theme, text, status}]` do
`feedback` (`author=mockup`, úsek podle stránky závazné varianty, titulek `[mockup <id>]` = bez duplicit;
`status=done` → `decision=accepted`).

**Shoda GUI** (`screens`, brána `gui-conformance`): `## <ID> · <název>` a řádky `Aplikace`, `Úsek`, `Mockup`
(`varianta/stránka.html`), `Pohled`, `Režim`, `Téma`, `Platformy`, `Funkce`, `Moduly`. Snímek implementace uloží
generátor: `python3 orchestrator/screens.py --data-dir <data> --screen <ID> --platform <p> --image s.png --source "…"`
(jen PNG; zdroj a čas pořízení se ukazují). Stav buňky: `missing`, `pending`, `stale` (revize starší než
snímek), `match`, `deviation`. GUI ukáže vlevo mockup, vpravo snímek a formulář revize.

### Pravidla a plachty podle standardu

| Operace | Cesta | Popis |
|---|---|---|
| `GET` | `/api/pages/<key>` | `{key, label, path, markdown, journal_task_prefix, journal: [...], warnings}`; seznam karet je v `/api/meta` → `project.pages`. |
| `GET` | `/api/rules` | `{path, markdown, lessons: [{id, date, lesson, consequence}], lessons_path, lessons_markdown, warnings}` ze souboru `rules` (a `lessons`); poznatky = první tabulka v sekci s nadpisem obsahujícím „Poznat“; `id` ze sloupce ID nebo z tučného `**P-01**` na začátku poznatku. |
| `GET` | `/api/sails` | Index plachet `{generated_at, source, segments: [{name, title, file, modules}], nodes: [{id, section, layer, boundary, depends_on, used_by, library}], violations: {cycles, forbidden, drift, depends_extra}, reduced_edges}`. |

**Pravidla** se zobrazují jako globální záložka hned za Přehledem (stejný bezpečný renderer Markdownu, tabulky
fungují); přehled ukazuje odkaz „Pravidla a poznatky (N poznatků)“ a poslední 3 poznatky. Nový poznatek agent
navrhuje přes `feedback` s `target_kind=lesson`; do souboru ho zapisuje jen koordinátor.

**Plachty podle standardu** (`python3 orchestrator/sails.py --project project.json --data-dir <data>`, potřebuje
graphviz `dot`): ze sloučené architektury (zdroj `code`, jinak `design`) a `library-usage.json` vygeneruje do
`<data-dir>/diagrams/sails/` přehled úseků (bloky, hrany s počtem závislostí) a segment pro každý úsek a každou
hranici (`boundary` modulu, např. `totp-enclave`): moduly ve clusterech podle vrstev, sousedé mimo segment jen jako
portové uzly, části ithaca-lib jako komponenty, tranzitivní redukce hran (porušení zůstávají), úplná legenda a
odkaz zpět na přehled v každém obrázku, písmo 14 px. Porušení: cykly, zakázaný směr vrstev (závislost na vyšší
vrstvě podle pořadí `layers`) a drift `@depends` (libscan) nebo návrh vs. kód. Drift návrh vs. kód porovnává jen
hrany mezi moduly projektu (rozdíl v závislostech na knihovně hlásí libscan ze skutečných includů); soubory jen s
nadbytečnými `@depends` (`--extra-separate`) jsou zvlášť ve `violations.depends_extra`. Záložka Plachty ukazuje standard
nahoře a staré plachty jako „Archiv – starý kód“; pod plátnem jsou segmenty, Porušení s odkazy do segmentů a
prohledávatelná tabulka „závisí na / používají ho“.

### GUI design

| Operace | Cesta | Popis |
|---|---|---|
| `GET` | `/api/gui` | `{documents: [{title, path, exists, markdown}], applications: [{id, title, section, mockup, documents, design: {tokens, source, fonts: {sans, display, mono}}}], warnings}`; chybějící dokument má `exists=false` (GUI ukáže „připravuje se“, ne chybu). `design.tokens` = ve složce kopie závazného mockupu je `design-tokens.css`; `fonts` jsou font-stacky `--nm-font-*` z jeho `:root`. |
| `GET` | `/api/gui/<aplikace>/tokens` | Živá ukázka design systému: HTML stránka složená z `design-tokens.css` kopie závazného mockupu (CSS a skripty `static/color-chips.js` + `static/design-showcase.js` vložené, data tokenů jako JSON). Stejná CSP jako mockupy (sandbox, `connect-src 'none'`). 404, když aplikace neexistuje nebo soubor není zkopírován. |

Záložka **GUI design**: přepínač aplikace, souhrn shody GUI per platforma (shoda / odchylka / chybí snímek /
čeká na revizi) z obrazovek aplikace, závazný mockup na celou šířku (`mockup`, stejný sandbox jako Mockupy), pod ním
mřížka obrazovek z katalogu `screens` (funkce, moduly, stav per platforma). Klik na obrazovku pošle mockupu zprávu
`ithaca-mockup-open {view, mode, theme}`; vložený skript kopie klikne na ovládací prvek s přesně tímto textem
(režim, téma, pohled) a vrátí, co našel – co nenašel, GUI vypíše („přepněte ručně“). Pod tím dokumenty designu
(sdílené + aplikace) vykreslené bezpečným rendererem Markdownu. Odkazy vedou na archiv variant (Mockupy úseku)
a stránky úseků Mockupy a Shoda GUI odkazují zpět na záložku. `meta.project` má navíc `gui` (bool) a
`gui_applications: [{id, section}]`.

Nad mockupem je **živá ukázka design systému** (`/api/gui/<aplikace>/tokens` v iframe `sandbox="allow-scripts"`).
Bere `design-tokens.css` ze stejné složky jako závazná stránka aplikace – po přepnutí `gui.applications[].mockup`
na novou revizi (a `run.sh mockups`) ukazuje novou revizi. Obsah: přepínač tématu (`[data-theme]`) a palety
(`[data-palette]`, „výchozí“ = bez atributu); barevné tokeny po skupinách se vzorkem, hex hodnotou a kontrastem WCAG
(≥ 4,5 zelená, ≥ 3 žlutá, jinak červená; proti `--bg-canvas`, plochy `--bg-*`/`*-bg` jako `--text-primary` na ploše,
`*-text` proti svému `*-bg`; průhledné barvy složené na `--bg-canvas`); typografie (`--nm-font-sans/display/mono`
a stupnice `font-size` použitých v CSS); rohy (`*radius*`), mezery (`*space*`), stíny (`*shadow*`); vzorky komponent
jen pro třídy, které CSS definuje (`nm-btn*`, `nm-pill*` s `nm-dot`, `nm-input/select/textarea`, `nm-segment`,
`nm-switch`, `nm-card*`, `nm-kicker`, `nm-mono`) a bubliny z tokenů `--bubble-*`. Dokumenty designu se v této
záložce vykreslují písmem mockupu (`--nm-font-sans`, kód `--nm-font-mono`) a každá barva `#RRGGBB`, `#RRGGBBAA`
nebo `rgb(a)(…)` v textu i tabulkách dostane čtvereček se vzorkem (`#RGB` záměrně ne – koliduje s čísly úkolů).
Přímý odkaz na globální záložku: `/#tab=gui` (platí pro každou záložku z navigace projektu).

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

## Založení portálu (`provision.py`)

```
python3 orchestrator/provision.py init --target <repo> --title "<název>" --port <port> [--sections a,b] [--layers x,y] [--web-dir project-web]
python3 orchestrator/provision.py check --project <repo>/project-web/project.json
python3 orchestrator/provision.py layers --project <repo>/project-web/project.json
python3 orchestrator/provision.py import --project <…>/project.json --data-dir <data> [--library <ithaca-lib>]
python3 orchestrator/provision.py backup --project <…>/project.json --data-dir <data> [cíl]
python3 orchestrator/provision.py doctor
python3 orchestrator/provision.py junit --project <…>/project.json --run "<běh>" --section <úsek> [--feature <id> --platform <p>] [--command "<příkaz>"] <xml nebo složka>
```

| Příkaz | Co dělá | Návratový kód 1 |
|---|---|---|
| `init` | Výchozí `--sections main`, `--layers` prázdné. Ze šablon `orchestrator/templates/*.tmpl` založí `project-web/project.json`, `project-web/run.sh`, `project-web/.gitignore`, místní `project-web/.ithaca-lib` (cesta ke knihovně, není v gitu) a kostru v `docs/` (katalog funkcí, pravidla, poznatky, slovníček, mapa knihoven, postup a principy, návod pro agenty, kontroly, manifest revizí, audit, rozpracováno, odchylky, předávací listy, `roadmap.json`, vygenerovaný `layers.json` – pro prázdný návrh `{}`, prázdný návrh na každý úsek). Existující soubor nepřepíše; vypíše `vytvoreno` / `ponechano`. První úsek je `default_section` s vlastníkem `koordinator`, ostatní mají `agent-<úsek>`; klíč `actors` je prázdný objekt. | chybné zadání (prázdný název, port mimo 1024–65535, jméno mimo `[a-z0-9_-]`, cílová složka neexistuje) |
| `check` | Načte konfiguraci a dokumenty stejnými parsery jako server. Hlásí: chybu konfigurace, chybějící `port`, varování katalogu funkcí a slovníčku, chybějící soubor stránky nebo kořen dokumentace, chyby návrhu v `docs/architecture/design/*.json` (tvar, soubor mimo úseky, neznámá závislost, vrstva mimo vyhlášený seznam `layers`, rozdílný seznam `layers` ve dvou souborech, prefix knihovny, který není v prvním sloupci tabulek `docs/libraries.md`, chybný klíč `lint_extra`), `docs/layers.json`, který neodpovídá tomu, co by z návrhu vygeneroval příkaz `layers` (zpráva radí `project-web/run.sh layers`), chybný `docs/roadmap.json`. Navazování rozhodnutí (`supersedes`) se nekontroluje: je v databázi, ne v repu. Řádky `DOPLNIT: <soubor>: <počet>` připomínají nevyplněná místa šablon (`<doplň>`) a návratový kód nemění. | aspoň jeden problém |
| `layers` | Vygeneruje `docs/layers.json` (mapa povolených závislostí pro `codemap --lint`) z návrhu: každé id modulu → seřazené `depends_on` přesně tak, jak je v návrhu (externí `ithaca:core` doslova). Komponenty kódu, které nejsou moduly návrhu (testy, skripty), bere z nepovinného klíče `lint_extra` (objekt komponenta → seznam povolených závislostí) v kterémkoli souboru návrhu. Vypíše počet komponent a `zapsano` / `beze zmeny`. | návrh má chyby (nic se nezapíše) |
| `import` | Kroky v pořadí: návrh architektury (kontrola a kopie do `<data>/architecture/design/`, soubory navíc smaže; chybný návrh se nenahraje), architektura z kódu (`tools/codemap.py --emit-architecture`, jen když `docs/layers.json` není prázdný, je zadána `--library` a v repu je aspoň jeden zdrojový soubor s hlavičkou), použití knihovny (`library_usage.py`, jen s `--library`), plachty (`sails.py`, jen s graphviz `dot`), fáze (zapisuje jako `generator`, proměnnou `ITHACA_ORCH_ACTOR` nečte). Každý krok vypíše `ok`, `vynechano` s důvodem nebo `CHYBA`. | aspoň jeden krok `CHYBA` |
| `backup` | Kopie `orchestrator.db` přes zálohovací rozhraní SQLite s `PRAGMA integrity_check` a kopie složky `previews`. Výchozí cíl `~/Backups/<název>-portal/<čas>`; existující zálohu v cíli nepřepíše. | databáze chybí, cíl už zálohu obsahuje, kopie neprošla kontrolou |
| `junit` | Generátor výsledků testů. Z JUnit XML (soubor, nebo složka se soubory `*.xml`; kořen `<testsuite>` nebo `<testsuites>`) zapíše za každou sadu jeden záznam `test-results` (`run`, `section`, `target` = jméno sady, `status`, `metrics` s počty, `text` s větví a commitem repozitáře, `source` = `soubor @ čas změny`, `author=generator`) a jeden záznam `gates` (`scope=project`, `gate=tests`) s nejhorším stavem. Stav sady: `fail` při selhání, chybě nebo **žádném vykonaném testu**; `partial`, když se něco přeskočilo; jinak `pass`. S `--feature` (a `--platform`) se výsledky navážou na funkci z katalogu. Zapisuje jen do běžícího portálu se stejným názvem projektu a vždy pod jménem `generator`, ať je `ITHACA_ORCH_ACTOR` jakkoli. | brána `fail`, chybný vstup, neznámý úsek, portál projektu neběží |
| `doctor` | Vypíše stav nástrojů: Python ≥ 3.9, `git`, `lsof` (povinné), `dot`, `node` (volitelné). | chybí povinný nástroj |

**Fáze ze souboru** (`docs/roadmap.json`):

```json
{"phases": [{"key": "1", "title": "Zázemí", "status": "active", "progress": 40, "text": "Hotovo: … / Teď: … / Dál: …"}]}
```

`key` je jedinečný a bez znaku `·`; `status` jedno z `planned`, `active`, `waiting`, `done`; `progress` celé číslo
0–100. Import zapíše každou fázi jako stream ve `default_section` s názvem `<key> · <title>` a pořadím podle souboru.
Existující stream pozná podle části názvu před ` · ` a změní jen pole, která se liší; streamy, které v souboru nejsou,
nechá být. Zapisuje na `http://127.0.0.1:<port z project.json>` a jen tehdy, když tam běží portál se stejným názvem
projektu; jinak nic nezapíše (`vynechano`, když portál neběží, `CHYBA`, když běží cizí).

**Datová složka:** spouštěč `orchestrator-run.sh --project` bere datovou složku z proměnné `ORCH_DATA_DIR`, je-li
nastavená (přednost před `data_dir` z `project.json`). Skript `project-web/run.sh` ji nastavuje na
`<hlavní checkout>/project-web/.data`, takže všechny worktree repozitáře sdílejí jednu databázi.

## Co se necommituje

Datová složka projektu (databáze, port, pid, logy, plachty, náhledy; u kostry `project-web/.data/`) a `.venv/`
v kořeni ithaca-lib nejsou v gitu. Příkaz `clean` maže `.venv` a cache, data projektu nikdy.
