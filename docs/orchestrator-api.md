# Orchestrátor projektu Ithaca – REST API

Orchestrátor je pasivní tabule: lehký webserver v Pythonu (jen standardní knihovna) nad
databází SQLite v `orchestrator_data/`. Nic sám nespouští. Agenty řídí hlavní koordinátor;
server jen přijímá a vydává záznamy.

- Adresa: `http://127.0.0.1:7277` (záložní port `7278`, když je `7277` obsazený cizím procesem).
  Skutečný port je ve stavu (`GET /api/state`), v deníku a v souboru `orchestrator_data/port`.
- Spuštění: `./orchestrator-run.sh start | run | stop | restart | status | open | test | clean`.
- Jiný projekt: `server.py --project project.json` (viz [Projektová konfigurace](#projektová-konfigurace---project)).
- Přístup jen z tohoto stroje (kontrola hlaviček `Host` a `Origin`).
- Těla požadavků i odpovědi jsou JSON v UTF-8. Chyba má tvar `{"error": "popis"}`.
- Hlavička `X-Actor` říká, kdo zapisuje: webGUI posílá `user`, agenti své jméno.

## Úseky

Každý záznam patří do jednoho úseku (`section`): `general`, `lib`, `legacy`, `avatar`.
Agent zapisuje jen do úseku svého repozitáře.

## Zdroje

Všechny zdroje mají `id`, `created_at`, `updated_at` a stejné operace:

| Operace | Cesta | Popis |
|---|---|---|
| `GET` | `/api/<zdroj>` | Výpis. Filtry: libovolné pole (`?section=legacy&status=open`), `since_id`, `limit` (výchozí 200, nejvýš 1000), `order=asc\|desc` (výchozí `desc`). |
| `POST` | `/api/<zdroj>` | Nový záznam. Odpověď `201` a celý záznam. Neznámé pole = chyba `400`. |
| `GET` | `/api/<zdroj>/<id>` | Jeden záznam. |
| `PATCH` | `/api/<zdroj>/<id>` | Změna povolených polí. |

### `journal` – deník úloh

Co který agent udělal. Záznamy se nemění.

| Pole | Hodnoty | Poznámka |
|---|---|---|
| `agent` | text | povinné; jméno agenta (`coordinator`, `legacy`, …) |
| `section` | úsek | výchozí `general` |
| `task` | text | krátké jméno úkolu |
| `status` | `info`, `started`, `progress`, `done`, `blocked`, `error` | výchozí `info` |
| `text` | text | povinné |

### `posts` – posty, poznámky a připomínky uživatele

| Pole | Hodnoty | Poznámka |
|---|---|---|
| `kind` | `post`, `note`, `reminder` | výchozí `post` |
| `author` | text | výchozí `user` |
| `section` | úsek | |
| `text` | text | povinné |
| `status` | `new`, `seen`, `done` | výchozí `new` |

Měnit lze `status`, `text`, `section`, `kind`.

### `backlog` – úkoly a otázky na uživatele

| Pole | Hodnoty | Poznámka |
|---|---|---|
| `kind` | `task`, `question`, `idea`, `bug` | výchozí `task` |
| `section` | úsek | |
| `title` | text | povinné |
| `text` | text | |
| `status` | `open`, `in_progress`, `answered`, `done`, `rejected` | výchozí `open` |
| `blocking` | `0` / `1` | `1` = bez odpovědi nelze v dané věci pokračovat |
| `priority` | číslo | `1` = nejvyšší; výchozí `2` |
| `answer` | text | odpověď uživatele na otázku |
| `author` | text | výchozí `agent` |
| `source_post_id` | číslo | post, ze kterého položka vznikla (`0` = žádný) |

Měnit lze `kind`, `section`, `title`, `text`, `status`, `blocking`, `priority`, `answer`.
Když `PATCH` nastaví `answer` a neuvede `status`, stav se sám změní na `answered`.

**Otázka na uživatele:** agent založí položku `kind=question` (podle potřeby `blocking=1`)
a pokračuje v nezávislé práci. Uživatel odpoví ve webGUI. Agent se o odpovědi dozví přes
`GET /api/events?actor=user&since_id=N` nebo příkazem `client.py wait`.

### `api-items` – požadavky na API, rizika a shrnutí architektury

| Pole | Hodnoty | Poznámka |
|---|---|---|
| `section` | úsek | kdo požadavek vznáší |
| `kind` | `requirement`, `risk`, `doc`, `summary` | výchozí `requirement`; `summary` = shrnutí architektury (např. přehrávač a loader z legacy pro avatar editor) |
| `title` | text | povinné |
| `text` | text | |
| `status` | `open`, `agreed`, `done`, `rejected` | výchozí `open` |
| `author` | text | výchozí `agent` |

Měnit lze `section`, `kind`, `title`, `text`, `status`.

### `decisions` – historie rozhodnutí a konverzací

| Pole | Hodnoty | Poznámka |
|---|---|---|
| `kind` | `decision`, `conversation` | výchozí `decision` |
| `section` | úsek | |
| `title` | text | povinné |
| `text` | text | |
| `author` | text | výchozí `agent` |

Záznamy se nemění; nové rozhodnutí se přidá jako nový záznam.

### `links` – odkazy

Rozcestník: repozitáře, dokumentace, běžící služby, lokální cesty.

| Pole | Hodnoty | Poznámka |
|---|---|---|
| `section` | úsek | |
| `title` | text | povinné |
| `url` | text | povinné; adresa `http(s)://…` (ve webGUI klikací) nebo lokální cesta (zobrazí se jako text) |
| `text` | text | popis |
| `author` | text | výchozí `agent` |

Měnit lze `section`, `title`, `url`, `text`.

### `streams` – pracovní proudy

Stream je jedna souvislá linka práce (např. „Knihovna: M0 kostra“, „Legacy: migrace enginů“).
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

Měnit lze všechna pole.

```
python3 orchestrator/client.py post journal agent=lib section=lib stream=3 status=progress text="…"
```

### `previews` – náhledy a rendery

Galerie obrázků z práce agentů (rendery, náhledy fitu, textury). Při zápisu si server
obrázek zkopíruje do `orchestrator_data/previews/`, takže galerie drží i verze, které se
na disku později přepsaly.

| Pole | Hodnoty | Poznámka |
|---|---|---|
| `section` | úsek | |
| `step` | text | krok workflow nebo úkolu (např. `fit`, `kotvy-brada`, `textura`) |
| `title` | text | povinné |
| `path` | text | povinné; absolutní cesta k existujícímu obrázku (`.png`, `.jpg`, `.jpeg`, `.webp`, `.gif`, nejvýš 64 MB) |
| `text` | text | co náhled ukazuje a co ověřuje |
| `metrics` | text | měřená čísla, nejlépe před → po |
| `author` | text | výchozí `agent` |

Měnit lze `section`, `step`, `title`, `text`, `metrics`. Obrázek vrací
`GET /api/previews/<id>/image`.

```
python3 orchestrator/client.py post previews section=avatar step=kotvy-brada \
    title="Brada po úpravě spline" path=/abs/cesta/render.png metrics="max posun 1,2 mm → 0,4 mm"
```

## Ostatní cesty

| Operace | Cesta | Popis |
|---|---|---|
| `GET` | `/api/summary` | Stav serveru, počty záznamů, otevřené otázky na uživatele, `last_event_id`. |
| `GET` | `/api/state` | Stav jako slovník (`port`, `url`, `started_at`, `pid` a vlastní klíče). |
| `PUT` | `/api/state` | `{"key": "...", "value": "..."}` – uloží jednu hodnotu stavu. |
| `GET` | `/api/events` | Kdo co zapsal: `since_id`, `actor`, `limit`. Každý `POST` a `PATCH` vytvoří událost `{resource, row_id, action, actor}`. |
| `GET` | `/api/meta` | Popis zdrojů (pole, výčtové hodnoty, měnitelná pole) – z něj se skládá webGUI. |
| `GET` | `/api/docs` | Tento dokument jako `{"markdown": "..."}`. |

## Klient pro příkazovou řádku

Agenti nepotřebují `curl`; stačí `python3`:

```
python3 orchestrator/client.py summary
python3 orchestrator/client.py list backlog status=open section=legacy
python3 orchestrator/client.py post journal agent=legacy section=legacy status=done text="Průzkum hotov"
python3 orchestrator/client.py post api-items section=legacy kind=risk title="..." text=@poznamky.md
python3 orchestrator/client.py patch backlog 3 status=done
python3 orchestrator/client.py state phase 2
python3 orchestrator/client.py wait --since-id 12 --timeout 600
```

- Hodnota `@cesta` se načte ze souboru (dlouhé texty).
- Číselná pole (`priority`, `blocking`, `position`, `progress`, …) se převedou na číslo jen tehdy, když hodnota
  číslem je (`findings.priority=high` zůstane textem).
- Jméno zapisujícího: proměnná `ITHACA_ORCH_ACTOR` (výchozí `agent`).
- Adresa: proměnná `ITHACA_ORCH_URL`, jinak `orchestrator_data/port`, jinak se zkusí `7277` a `7278`.
- `wait` skončí kódem `0`, když uživatel něco zapsal z webGUI (vypíše události), a kódem `2` po vypršení času.

## Projektová konfigurace (`--project`)

Stejný orchestrátor může řídit i jiný projekt. Spuštění s konfigurací:

```
python3 orchestrator/server.py --project cesta/project.json --data-dir cesta/.project-web
```

Bez `--project` se nic nemění: úseky `general`, `lib`, `legacy`, `avatar`, osm zdrojů výše,
mapy kódu tří repozitářů Ithaca, port `7277`. Cesty a zdroje z této kapitoly bez konfigurace
neexistují (`404`).

```json
{
  "title": "můj projekt – řízení",
  "sections": ["main", "core", "relay"],
  "default_section": "main",
  "owners": {"main": "koordinator", "core": "agent-core"},
  "port": 7280,
  "repository_root": "../..",
  "codemap_roots": {"core": "../docs/code-map"},
  "document_roots": {"docs": "../docs", "handover": "/abs/cesta/HANDOVER.md"}
}
```

| Klíč | Význam |
|---|---|
| `title` | povinné; název projektu v záhlaví a titulku webGUI |
| `sections` | povinné; úseky (`[a-z0-9_-]`); nahradí výchozí úseky u všech zdrojů |
| `default_section` | výchozí hodnota pole `section` (výchozí `general`); musí být v `sections`; jeho vlastník je koordinátor |
| `owners` | úsek → vlastník (jméno agenta); webGUI ho ukazuje u úseků; vlastník `default_section` = koordinátor |
| `repository_root` | kořen repozitáře projektu pro „Struktura repa“ |
| `port` | výchozí port; explicitní `--port` má přednost |
| `codemap_roots` | jméno → složka s `index.json` z `tools/codemap.py`; nahradí výchozí mapy kódu |
| `document_roots` | jméno → složka (rekurzivně všechny `.md` kromě skrytých složek, `build`, `node_modules`, `3rd-party`) nebo jeden `.md` soubor |

Relativní cesty se berou od složky souboru `project.json`. Neznámý klíč nebo chybná hodnota
= server se nespustí a vypíše chybu.

S konfigurací webGUI přidá záložky **Moduly**, **Nálezy**, **Testy**, **Brány**, **Kontrakty**, **Zpětná vazba**,
**Invarianty**, **Struktura repa**, **Knihovna**, **Dokumentace** a **Plachty**; záložku Streamy přejmenuje na
**Roadmapa** (fáze = streamy v `default_section`, pořadí `position`, postup `progress`). Přehled nahoře ukazuje
monitoring: fáze s procenty, poznámkou a časem změny, celkové procento (průměr fází), běžící agenty (poslední
záznam deníku agenta má stav `started`/`progress`), otevřené otázky na uživatele a co čeká na koordinátora.
Stránka se obnovuje sama po 5 s (jen přehled a seznamy; plátna a dokumenty ne).

`streams` má s konfigurací navíc pole `progress` (číslo 0–100, výchozí `0`, měnitelné); bez konfigurace
pole neexistuje.

**Koordinátor:** stav kontraktu (`frozen`, `draft`) a rozhodnutí o zpětné vazbě (`decision` ≠ `pending`,
`reason`) smí zapsat jen `X-Actor` rovný vlastníkovi `default_section` nebo `user` (webGUI); jinak `403`.
Hlavička je deklarativní (lokální nástroj bez přihlášení), chrání před omylem, ne před útočníkem.

### `findings` – nálezy auditu a jejich oprava

| Pole | Hodnoty | Poznámka |
|---|---|---|
| `code` | text | povinné; identifikátor nálezu (`C-01`, `H-12`, …); nemění se |
| `section` | úsek | |
| `priority` | `critical`, `high`, `medium`, `low`, `info`, `unrated` | výchozí `medium` |
| `status` | `open`, `in_progress`, `partial`, `fixed`, `verified`, `regressed`, `refuted`, `wontfix` | výchozí `open`; `verified` = oprava ověřená auditem |
| `title` | text | povinné |
| `location` | text | soubory a řádky (`cesta:řádek`) |
| `text` | text | scénář a dopad |
| `evidence` | text | důkaz posledního ověření |
| `remaining` | text | co ještě zbývá |
| `source` | text | odkud nález pochází (zpráva, triáž) |
| `author` | text | výchozí `agent` |

Měnit lze vše kromě `code` a `author`.

### `test-results` – výsledky testů a sestavení

| Pole | Hodnoty | Poznámka |
|---|---|---|
| `run` | text | povinné; jméno běhu (např. `baseline 2026-12-20`) |
| `section` | úsek | |
| `target` | text | povinné; co se testovalo (`relay pytest`, `apchat (ctest)`) |
| `command` | text | přesný příkaz |
| `status` | `pass`, `fail`, `partial`, `skip`, `error` | výchozí `pass` |
| `metrics` | text | čísla (počty testů, doba) |
| `text` | text | podrobnosti, cesta k logu |
| `author` | text | výchozí `agent` |

| `source` | text | odkud výsledek pochází: `soubor @ čas změny` (generátor); prázdné = ruční zápis |

Měnit lze `section`, `command`, `status`, `metrics`, `text`, `source`.

### `contracts` – kontrakty (rozhraní) mezi vrstvami

| Pole | Hodnoty | Poznámka |
|---|---|---|
| `section`, `module_id` | úsek, id modulu | |
| `title` | text | povinné; jméno rozhraní |
| `text` | text | definice nebo odkaz na hlavičku |
| `status` | `draft`, `frozen`, `change_requested` | výchozí `draft`; `frozen` a návrat do `draft` jen koordinátor |

### `feedback` – zpětná vazba agentů

| Pole | Hodnoty | Poznámka |
|---|---|---|
| `section`, `author` | úsek, agent | |
| `target_kind`, `target` | `module`, `contract`, `plan`, `other`; id cíle | výchozí `plan` |
| `title`, `text` | návrh | `title` povinné |
| `severity` | `low`, `medium`, `high`, `critical` | výchozí `medium` |
| `decision`, `reason` | `pending`, `accepted`, `rejected`, `deferred`; důvod | rozhoduje koordinátor |

### `gates` – brány kvality (semafor)

| Pole | Hodnoty | Poznámka |
|---|---|---|
| `scope` | id modulu nebo `project` | výchozí `project` (projektové brány G1–G9) |
| `gate` | text | povinné; např. `build`, `tests`, `lint`, `codemap-check`, `totp-isolation`, `log-secrets`, `G4` |
| `status` | `pass`, `fail`, `partial`, `not_run`, `unknown` | výchozí `unknown` |
| `text`, `source` | výsledek; `soubor @ čas` | plní generátor z výstupu nástroje |

Záložka Brány ukazuje poslední záznam každé dvojice (`scope`, `gate`) jako matici.

### `checks` – checklist primárního invariantu

| Pole | Hodnoty | Poznámka |
|---|---|---|
| `module_id`, `title` | id modulu; bod checklistu | povinné |
| `status` | `open`, `ok`, `fail` | výchozí `open` |
| `reviewer`, `text` | revizní agent; poznámka | |

Měnit lze `status`, `reviewer`, `text`.

### Architektura, struktura repa a použití knihovny

Data se nezapisují ručně po záznamech, ale generují nebo nahrávají jako soubory do datové složky:

| Soubor | Kdo ho vyrábí | Cesta API |
|---|---|---|
| `architecture/design.json` | návrh architektury (koordinátor) | `GET /api/modules`, `GET /api/modules/<id>` |
| `architecture/code.json` | stejný tvar vygenerovaný z kódu | totéž; GUI porovná plán se skutečností |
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
  `depends_mismatch` = rozdíl skutečných includů proti ručním `@depends` souboru.

### Dokumentace a plachty

| Operace | Cesta | Popis |
|---|---|---|
| `GET` | `/api/documents` | Seznam dokumentů `[{root, path, title}]`; `title` = první nadpis `# `, jinak jméno souboru. Nejvýš 2000 souborů. |
| `GET` | `/api/documents/<root>?path=<path>` | Jeden dokument `{root, path, markdown}` (nejvýš 4 MB). Cesta musí být v seznamu a ležet uvnitř kořene (`..` ani symlink ven neprojde). |
| `GET` | `/api/diagrams` | Plachty (velké mapy závislostí): `[{path, size}]` – všechny `.svg` v `<data-dir>/diagrams/`. |
| `GET` | `/api/diagrams/file?path=<path>` | SVG jedné plachty: `image/svg+xml`, `Content-Security-Policy: default-src 'none'; style-src 'unsafe-inline'; img-src data:; sandbox`, `nosniff`. |

Markdown vykresluje webGUI samo do DOM přes `textContent`: surové HTML se zobrazí jako text,
obrázky se nenačítají (jen popisek), klikací jsou jen odkazy `http(s)` (nová karta) a relativní
odkazy na `.md` (otevřou se v prohlížeči dokumentace). Bloky ` ```mermaid ` kreslí lokální Mermaid
v režimu `strict`. Plachty se vkládají jako `<img>`, takže skripty v SVG neběží ani v GUI, ani
při otevření v samostatné kartě (CSP `sandbox`). Soubory do `diagrams/` kopíruje importní skript
projektu; server nic mimo datovou složku neservíruje.

## Co se necommituje

`orchestrator_data/` (databáze, port, pid), `logs/` a `.venv/` jsou v `.gitignore`.
Příkaz `clean` maže `.venv` a cache, data orchestrátoru nikdy.
