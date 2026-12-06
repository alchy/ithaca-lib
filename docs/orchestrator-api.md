# Orchestrátor projektu Ithaca – REST API

Orchestrátor je pasivní tabule: lehký webserver v Pythonu (jen standardní knihovna) nad
databází SQLite v `orchestrator_data/`. Nic sám nespouští. Agenty řídí hlavní koordinátor;
server jen přijímá a vydává záznamy.

- Adresa: `http://127.0.0.1:7277` (záložní port `7278`, když je `7277` obsazený cizím procesem).
  Skutečný port je ve stavu (`GET /api/state`), v deníku a v souboru `orchestrator_data/port`.
- Spuštění: `./orchestrator-run.sh start | run | stop | restart | status | open | test | clean`.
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
- Jméno zapisujícího: proměnná `ITHACA_ORCH_ACTOR` (výchozí `agent`).
- Adresa: proměnná `ITHACA_ORCH_URL`, jinak `orchestrator_data/port`, jinak se zkusí `7277` a `7278`.
- `wait` skončí kódem `0`, když uživatel něco zapsal z webGUI (vypíše události), a kódem `2` po vypršení času.

## Co se necommituje

`orchestrator_data/` (databáze, port, pid), `logs/` a `.venv/` jsou v `.gitignore`.
Příkaz `clean` maže `.venv` a cache, data orchestrátoru nikdy.
