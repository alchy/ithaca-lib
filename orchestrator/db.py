"""Datova vrstva orchestratoru: schema SQLite a obecne operace nad zdroji (resources).

Kazdy zdroj (denik, posty, backlog, nalezy, rozhodnuti...) je popsan v RESOURCES jednim
slovnikem: tabulka, pole, povinna pole, vyctove hodnoty, pole, ktera lze menit ("patch"),
a pole, ktera se nastavuji jen pri zalozeni ("fixed"). Server (server.py) nad tim preklada
HTTP na volani techto funkci a rozhoduje, kdo smi co zapsat; tady jsou pravidla dat samotnych
(stavy backlogu a nalezu, jedinecny kod nalezu, navaznost rozhodnuti) a historie zmen.

@component orchestrator
@purpose Datova vrstva: schema SQLite a obecne operace nad zdroji.
@depends -
"""

import sqlite3
import time
from pathlib import Path

# Useky projektu: kazdy agent pracuje jen ve svem. Nastavuje je configure() z project.json;
# bez projektu server nebezi, proto je seznam do te doby prazdny.
SECTIONS = []
# Vychozi usek pole "section" do doby, nez ho configure() nahradi vychozim usekem projektu.
UNSET_SECTION = ""

# Popis zdroju. "fields": jmeno -> (typ, vychozi hodnota); None = povinne pole.
# "enums": povolene hodnoty; "patch": pole, ktera smi zmenit PATCH; "fixed": pole, ktera se
# prijmou pri zalozeni (POST) a pak uz se nemeni (nesmi byt zaroven v "patch").
RESOURCES = {
    "journal": {
        "table": "journal",
        "fields": {
            "agent": ("text", None),
            "section": ("text", UNSET_SECTION),
            "task": ("text", ""),
            "status": ("text", "info"),
            "text": ("text", None),
            "stream": ("int", 0),
            # Commit a vetev, ke kterym zaznam patri (zapisuje se jen pri zalozeni).
            "commit": ("text", ""),
            "branch": ("text", ""),
        },
        "enums": {
            "section": SECTIONS,
            "status": ["info", "started", "progress", "done", "blocked", "error"],
        },
        "patch": [],
        "fixed": ["agent", "section", "task", "status", "text", "stream", "commit", "branch"],
    },
    "posts": {
        "table": "posts",
        "fields": {
            "kind": ("text", "post"),
            "author": ("text", "user"),
            "section": ("text", UNSET_SECTION),
            "text": ("text", None),
            "status": ("text", "new"),
            # Pripnuti poznamky nahoru v zalozce Poznamky (0/1).
            "pinned": ("int", 0),
        },
        "enums": {
            "kind": ["post", "note", "reminder"],
            "section": SECTIONS,
            "status": ["new", "seen", "done"],
            "pinned": [0, 1],
        },
        "patch": ["status", "text", "section", "kind", "pinned"],
        "fixed": ["author"],
    },
    "backlog": {
        "table": "backlog",
        "fields": {
            "kind": ("text", "task"),
            "section": ("text", UNSET_SECTION),
            "title": ("text", None),
            "text": ("text", ""),
            "status": ("text", "open"),
            "blocking": ("int", 0),
            "priority": ("int", 2),
            "answer": ("text", ""),
            "author": ("text", "agent"),
            "source_post_id": ("int", 0),
            "stream": ("int", 0),
            # Commit, kterym byla prace prijata: hash, nebo text "bez commitu: <duvod>".
            "commit": ("text", ""),
            # Id polozky, ktera tuto nahrazuje (stav duplicate); 0 = zadna.
            "replaced_by": ("int", 0),
        },
        "enums": {
            "kind": ["task", "question", "idea", "bug"],
            "section": SECTIONS,
            # handed_over = agent predal praci; accepted = koordinator ji overil a prijal (s commitem).
            "status": ["open", "in_progress", "handed_over", "accepted", "answered", "rejected", "duplicate"],
        },
        "patch": ["kind", "section", "title", "text", "status", "blocking", "priority", "answer", "stream",
                  "commit", "replaced_by"],
        "fixed": ["author", "source_post_id"],
    },
    "api-items": {
        "table": "api_items",
        "fields": {
            "section": ("text", UNSET_SECTION),
            "kind": ("text", "requirement"),
            "title": ("text", None),
            "text": ("text", ""),
            "status": ("text", "open"),
            "author": ("text", "agent"),
        },
        "enums": {
            "section": SECTIONS,
            "kind": ["requirement", "risk", "doc", "summary"],
            "status": ["open", "agreed", "done", "rejected"],
        },
        "patch": ["section", "kind", "title", "text", "status"],
        "fixed": ["author"],
    },
    "decisions": {
        "table": "decisions",
        "fields": {
            "kind": ("text", "decision"),
            "section": ("text", UNSET_SECTION),
            "title": ("text", None),
            "text": ("text", ""),
            "author": ("text", "agent"),
            # Kdo rozhodl (ne kdo zaznam napsal) a ktere starsi rozhodnuti tento zaznam nahrazuje.
            "decided_by": ("text", "coordinator"),
            "supersedes": ("int", 0),
        },
        "enums": {
            "kind": ["decision", "conversation"],
            "section": SECTIONS,
            "decided_by": ["user", "coordinator", "agent"],
        },
        "patch": [],
        "fixed": ["kind", "section", "title", "text", "author", "decided_by", "supersedes"],
    },
    # Odkazy: repozitare, dokumentace, lokalni cesty - rozcestnik pro uzivatele i agenty.
    "links": {
        "table": "links",
        "fields": {
            "section": ("text", UNSET_SECTION),
            "title": ("text", None),
            "url": ("text", None),
            "text": ("text", ""),
            "author": ("text", "agent"),
            # Stav odkazu pro zalozku Poznamky: hotove odkazy jde skryt (mazani neni).
            "status": ("text", "active"),
            "pinned": ("int", 0),
        },
        "enums": {
            "section": SECTIONS,
            "status": ["active", "done"],
            "pinned": [0, 1],
        },
        "patch": ["section", "title", "url", "text", "status", "pinned"],
        "fixed": ["author"],
    },
    # Nahledy: rendery a obrazky z prace agentu. Server si obrazek pri zapisu zkopiruje
    # do slozky previews/ v datove slozce, aby galerie drzela i verze, ktere se na disku prepsaly.
    "previews": {
        "table": "previews",
        "fields": {
            "section": ("text", UNSET_SECTION),
            "step": ("text", ""),
            "title": ("text", None),
            "path": ("text", None),
            "text": ("text", ""),
            "metrics": ("text", ""),
            "author": ("text", "agent"),
            "stream": ("int", 0),
        },
        "enums": {
            "section": SECTIONS,
        },
        "patch": ["section", "step", "title", "text", "metrics", "stream"],
        "fixed": ["path", "author"],
    },
    # Streamy: pracovni proudy. Kazdy ma cil, stav a agenta; denik, backlog a nahledy
    # se k nemu hlasi polem "stream" (id streamu, 0 = zadny).
    "streams": {
        "table": "streams",
        "fields": {
            "section": ("text", UNSET_SECTION),
            "title": ("text", None),
            "text": ("text", ""),
            "status": ("text", "planned"),
            "agent": ("text", ""),
            "position": ("int", 0),
            # Postup faze roadmapy v procentech 0..100 (monitoring stavu projektu).
            "progress": ("int", 0),
        },
        "enums": {
            "section": SECTIONS,
            "status": ["planned", "active", "waiting", "done"],
        },
        "patch": ["section", "title", "text", "status", "agent", "position", "progress"],
    },
    # Nalezy auditu a jejich oprava: kod (napr. C-01), priorita, stav, misto v kodu.
    "findings": {
        "table": "findings",
        "fields": {
            "code": ("text", None),
            "section": ("text", UNSET_SECTION),
            "module_id": ("text", ""),
            "priority": ("text", "medium"),
            "status": ("text", "open"),
            "title": ("text", None),
            "location": ("text", ""),
            "text": ("text", ""),
            "evidence": ("text", ""),
            "remaining": ("text", ""),
            "source": ("text", ""),
            "author": ("text", "agent"),
            # Id nalezu, ktery tento nahrazuje (stav duplicate); 0 = zadny.
            "replaced_by": ("int", 0),
        },
        "enums": {
            "section": SECTIONS,
            "priority": ["critical", "high", "medium", "low", "info", "unrated"],
            "status": ["open", "in_progress", "partial", "fixed", "verified", "regressed", "refuted", "wontfix",
                       "duplicate"],
        },
        "patch": ["section", "module_id", "priority", "status", "title", "location", "text", "evidence", "remaining",
                  "source", "replaced_by"],
        "fixed": ["code", "author"],
    },
    # Vysledky testu a sestaveni: jeden radek = jeden cil v jednom behu.
    "test-results": {
        "table": "test_results",
        "fields": {
            "run": ("text", None),
            "section": ("text", UNSET_SECTION),
            "module_id": ("text", ""),
            "feature_id": ("text", ""),
            "platform": ("text", ""),
            "target": ("text", None),
            "command": ("text", ""),
            "status": ("text", "pass"),
            "metrics": ("text", ""),
            "text": ("text", ""),
            # Odkud vysledek pochazi (soubor @ cas zmeny); povinne - vysledky zapisuje jen generator.
            "source": ("text", None),
            "author": ("text", "agent"),
        },
        "enums": {
            "section": SECTIONS,
            "status": ["pass", "fail", "partial", "skip", "error"],
        },
        "patch": ["section", "module_id", "feature_id", "platform", "command", "status", "metrics", "text", "source"],
        "fixed": ["run", "target", "author"],
    },
    # Kontrakty (rozhrani) mezi vrstvami; zmrazeni a zmenu stavu schvaluje koordinator (viz server).
    "contracts": {
        "table": "contracts",
        "fields": {
            "section": ("text", UNSET_SECTION),
            "module_id": ("text", ""),
            "title": ("text", None),
            "text": ("text", ""),
            "status": ("text", "draft"),
            "author": ("text", "agent"),
        },
        "enums": {
            "section": SECTIONS,
            "status": ["draft", "frozen", "change_requested"],
        },
        "patch": ["section", "module_id", "title", "text", "status"],
        "fixed": ["author"],
    },
    # Zpetna vazba agentu ke modulu, kontraktu nebo planu; rozhoduje koordinator.
    "feedback": {
        "table": "feedback",
        "fields": {
            "section": ("text", UNSET_SECTION),
            "author": ("text", "agent"),
            "target_kind": ("text", "plan"),
            "target": ("text", ""),
            "title": ("text", None),
            "text": ("text", ""),
            "severity": ("text", "medium"),
            "decision": ("text", "pending"),
            "reason": ("text", ""),
        },
        "enums": {
            "section": SECTIONS,
            # lesson = navrh noveho poznatku do pravidel projektu (zapisuje ho jen koordinator).
            "target_kind": ["module", "contract", "plan", "other", "lesson"],
            "severity": ["low", "medium", "high", "critical"],
            "decision": ["pending", "accepted", "rejected", "deferred"],
        },
        "patch": ["title", "text", "severity", "decision", "reason"],
        "fixed": ["section", "author", "target_kind", "target"],
    },
    # Brany kvality: scope "project" (projektove brany G1-G9) nebo "module" (module_id = id modulu).
    # Stav plni generator z vystupu nastroje; source = soubor a cas, ze ktereho stav vznikl (povinne).
    "gates": {
        "table": "gates",
        "fields": {
            "section": ("text", UNSET_SECTION),
            "scope": ("text", "project"),
            "module_id": ("text", ""),
            "feature_id": ("text", ""),
            "platform": ("text", ""),
            "gate": ("text", None),
            "status": ("text", "unknown"),
            "text": ("text", ""),
            "source": ("text", None),
            "author": ("text", "agent"),
        },
        "enums": {
            "section": SECTIONS,
            "scope": ["project", "module"],
            "status": ["pass", "fail", "partial", "not_run", "unknown"],
        },
        "patch": ["section", "module_id", "feature_id", "platform", "status", "text", "source"],
        "fixed": ["scope", "gate", "author"],
    },
    # Checklist primarniho invariantu u modulu, ktere ho nesou; odskrtava revizni agent.
    "checks": {
        "table": "checks",
        "fields": {
            "section": ("text", UNSET_SECTION),
            "module_id": ("text", None),
            "title": ("text", None),
            "status": ("text", "open"),
            "reviewer": ("text", ""),
            "text": ("text", ""),
            "author": ("text", "agent"),
        },
        "enums": {
            "section": SECTIONS,
            "status": ["open", "ok", "fail"],
        },
        "patch": ["status", "reviewer", "text"],
        "fixed": ["section", "module_id", "title", "author"],
    },
    # Revize shody GUI s mockupem (brana gui-conformance): obrazovka x platforma, verdikt revizora.
    # Odchylka zalozi nalez v useku obrazovky (server). Zaznam se nemeni; nova revize = novy zaznam.
    "screen-reviews": {
        "table": "screen_reviews",
        "fields": {
            "section": ("text", UNSET_SECTION),
            "screen_id": ("text", None),
            "platform": ("text", None),
            "verdict": ("text", None),
            "reviewer": ("text", None),
            "text": ("text", ""),
            "finding_id": ("int", 0),
        },
        "enums": {
            "section": SECTIONS,
            "verdict": ["match", "deviation"],
        },
        "patch": [],
        "fixed": ["section", "screen_id", "platform", "verdict", "reviewer", "text", "finding_id"],
    },
}

# Stavy backlogu, ve kterych je prace jeste otevrena (prehled, souhrn).
BACKLOG_OPEN = ("open", "in_progress", "handed_over")
# Text misto hashe u prace, ktera zadny commit nema: "bez commitu: <duvod>".
NO_COMMIT_PREFIX = "bez commitu:"


for _name, _spec in RESOURCES.items():
    # Pole nemuze byt zaroven menitelne a jen pro zalozeni; chyba v popisu zdroje se ma ukazat hned.
    _both = set(_spec.get("fixed", [])) & set(_spec["patch"])
    _unknown = (set(_spec.get("fixed", [])) | set(_spec["patch"])) - set(_spec["fields"])
    if _both or _unknown:
        raise RuntimeError(f"zdroj {_name}: chybny popis poli {sorted(_both | _unknown)}")


def configure(sections, default_section):
    """Nastavi useky a vychozi usek projektu.

    Useky se meni na miste: enums vsech zdroju drzi odkaz na tentyz seznam SECTIONS.
    Stav je globalni pro proces (jeden server = jeden projekt); volat pred init_db().
    """
    if not sections or default_section not in sections:
        raise ValueError("configure: neprazdny seznam useku a vychozi usek z nej")
    SECTIONS[:] = list(sections)
    for spec in RESOURCES.values():
        if "section" in spec["fields"]:
            spec["fields"]["section"] = ("text", default_section)


class ValidationError(Exception):
    """Chybny vstup od klienta (server ji prevede na HTTP 400)."""


def now_iso():
    """Cas zapisu v mistnim case, citelny v GUI i v logu."""
    return time.strftime("%Y-%m-%d %H:%M:%S")


def connect(db_path):
    """Otevre spojeni pro jeden pozadavek. WAL + busy_timeout: zapisuje vic agentu naraz."""
    conn = sqlite3.connect(str(db_path), timeout=10.0)
    conn.row_factory = sqlite3.Row
    conn.execute("PRAGMA journal_mode=WAL")
    conn.execute("PRAGMA busy_timeout=10000")
    return conn


def _quoted(name):
    """Jmeno sloupce v uvozovkach: nektera pole (commit) jsou v SQL klicova slova."""
    return '"' + name + '"'


def init_db(db_path):
    """Vytvori chybejici tabulky. Bezpecne volat pri kazdem startu."""
    Path(db_path).parent.mkdir(parents=True, exist_ok=True)
    conn = connect(db_path)
    try:
        for spec in RESOURCES.values():
            columns = ["id INTEGER PRIMARY KEY AUTOINCREMENT", "created_at TEXT NOT NULL", "updated_at TEXT NOT NULL"]
            for name, (kind, _default) in spec["fields"].items():
                sql_type = "INTEGER" if kind == "int" else "TEXT"
                columns.append(f"{_quoted(name)} {sql_type} NOT NULL")
            conn.execute(f"CREATE TABLE IF NOT EXISTS {spec['table']} ({', '.join(columns)})")
            # Jednoducha migrace: pole pridane v novejsi verzi se doplni do existujici tabulky.
            existing = {row[1] for row in conn.execute(f"PRAGMA table_info({spec['table']})").fetchall()}
            for name, (kind, default) in spec["fields"].items():
                if name not in existing:
                    sql_type = "INTEGER" if kind == "int" else "TEXT"
                    value = default if default is not None else ("0" if kind == "int" else "")
                    literal = str(int(value)) if kind == "int" else "'" + str(value).replace("'", "''") + "'"
                    conn.execute(f"ALTER TABLE {spec['table']} ADD COLUMN {_quoted(name)} {sql_type} NOT NULL DEFAULT {literal}")
        conn.execute(
            "CREATE TABLE IF NOT EXISTS events ("
            "id INTEGER PRIMARY KEY AUTOINCREMENT, created_at TEXT NOT NULL, "
            "resource TEXT NOT NULL, row_id INTEGER NOT NULL, action TEXT NOT NULL, actor TEXT NOT NULL)"
        )
        # Historie zmen: jeden radek za kazde pole, jehoz hodnota se pri PATCH opravdu zmenila.
        conn.execute(
            "CREATE TABLE IF NOT EXISTS changes ("
            "id INTEGER PRIMARY KEY AUTOINCREMENT, created_at TEXT NOT NULL, "
            "resource TEXT NOT NULL, row_id INTEGER NOT NULL, field TEXT NOT NULL, "
            '"old" TEXT NOT NULL, "new" TEXT NOT NULL, actor TEXT NOT NULL)'
        )
        conn.execute("CREATE INDEX IF NOT EXISTS changes_row ON changes (resource, row_id, id)")
        conn.execute(
            "CREATE TABLE IF NOT EXISTS state (key TEXT PRIMARY KEY, value TEXT NOT NULL, updated_at TEXT NOT NULL)"
        )
        conn.commit()
    finally:
        conn.close()


def _coerce(spec, name, value):
    """Prevede a zkontroluje jednu hodnotu podle popisu pole."""
    kind = spec["fields"][name][0]
    if kind == "int":
        if isinstance(value, bool):
            value = int(value)
        try:
            value = int(value)
        except (TypeError, ValueError):
            raise ValidationError(f"pole '{name}' musi byt cele cislo")
    else:
        if not isinstance(value, str):
            raise ValidationError(f"pole '{name}' musi byt text")
    allowed = spec["enums"].get(name)
    if allowed is not None and value not in allowed:
        raise ValidationError(f"pole '{name}' musi byt jedno z: {', '.join(map(str, allowed))}")
    return value


def _add_event(conn, resource, row_id, action, actor):
    conn.execute(
        "INSERT INTO events (created_at, resource, row_id, action, actor) VALUES (?, ?, ?, ?, ?)",
        (now_iso(), resource, row_id, action, actor),
    )


def _decorate(conn, resource, rows):
    """Doplni vypoctena pole: rozhodnuti nese superseded_by (id rozhodnuti, ktere ho nahrazuje, jinak 0)."""
    if resource == "decisions" and rows:
        newer = dict(conn.execute(
            "SELECT supersedes, MAX(id) FROM decisions WHERE supersedes > 0 GROUP BY supersedes").fetchall())
        for row in rows:
            row["superseded_by"] = newer.get(row["id"], 0)
    return rows


def get_row(conn, resource, row_id):
    spec = RESOURCES[resource]
    row = conn.execute(f"SELECT * FROM {spec['table']} WHERE id = ?", (row_id,)).fetchone()
    return _decorate(conn, resource, [dict(row)])[0] if row else None


def _exists(conn, resource, row_id):
    table = RESOURCES[resource]["table"]
    return conn.execute(f"SELECT 1 FROM {table} WHERE id = ?", (row_id,)).fetchone() is not None


def _check_rules(conn, resource, row_id, row):
    """Pravidla dat nad vyslednym zaznamem (pri zalozeni i zmene); row_id je None u noveho zaznamu.

    Chyba rika, co ma zapisujici udelat, aby zapis prosel.
    """
    if resource == "backlog" and row["status"] == "accepted" and not row["commit"].strip():
        raise ValidationError(
            "stav 'accepted' potrebuje pole 'commit': hash commitu, kterym byla prace sloucena, "
            f"nebo text '{NO_COMMIT_PREFIX} <duvod>' u prace bez commitu")
    if resource == "backlog" and row["status"] == "handed_over" and not row["commit"].strip():
        raise ValidationError(
            "stav 'handed_over' potrebuje pole 'commit': nejdriv praci commitni a hash commitu, ktery predavas, "
            f"posli v temze zapisu (status=handed_over commit=<hash>), nebo uved text '{NO_COMMIT_PREFIX} <duvod>' "
            "u prace bez commitu")
    if resource == "findings" and row["status"] == "verified" and not row["evidence"].strip():
        raise ValidationError(
            "stav 'verified' potrebuje neprazdne pole 'evidence' (v temze zapisu, nebo uz ulozene): cim jsi opravu "
            "overil - spusteny prikaz nebo test a jeho vysledek a commit, nad kterym bezel "
            "(napr. evidence=\"test store_open_twice prosel, commit 0123abc\")")
    if resource in ("backlog", "findings"):
        target = row["replaced_by"]
        if row["status"] == "duplicate" and target <= 0:
            raise ValidationError(
                f"stav 'duplicate' potrebuje pole 'replaced_by' s id zaznamu ve zdroji '{resource}', ktery tento nahrazuje")
        if target < 0:
            raise ValidationError("pole 'replaced_by' musi byt id existujiciho zaznamu, nebo 0")
        if target > 0 and (target == row_id or not _exists(conn, resource, target)):
            raise ValidationError(
                f"pole 'replaced_by' musi ukazovat na jiny existujici zaznam ve zdroji '{resource}' (id {target} to neni)")
    if resource == "decisions" and row["supersedes"] != 0 and (row["supersedes"] < 0 or not _exists(conn, resource, row["supersedes"])):
        raise ValidationError(
            f"pole 'supersedes' musi byt id existujiciho rozhodnuti (id {row['supersedes']} neexistuje); "
            "zname rozhodnuti vypise GET /api/decisions")


def new_values(conn, resource, data):
    """Zkontroluje telo noveho zaznamu a vrati hodnoty vsech poli; nic nezapisuje.

    Neznama pole odmitne, chybejici doplni vychozi hodnotou, overi pravidla dat. Server ji vola i sam,
    kdyz musi vedet, ze zapis projde, driv nez zalozi navazany zaznam (revize GUI a jeji nalez).
    """
    spec = RESOURCES[resource]
    if not isinstance(data, dict):
        raise ValidationError("telo pozadavku musi byt JSON objekt")
    unknown = [k for k in data if k not in spec["fields"]]
    if unknown:
        raise ValidationError(f"neznama pole: {', '.join(unknown)}")
    values = {}
    for name, (_kind, default) in spec["fields"].items():
        if name in data:
            values[name] = _coerce(spec, name, data[name])
        elif default is None:
            raise ValidationError(f"chybi povinne pole '{name}'")
        else:
            values[name] = default
        if default is None and values[name] == "":
            raise ValidationError(f"povinne pole '{name}' nesmi byt prazdne")
    if resource == "findings":
        # Kod nalezu je trvaly a jedinecny; hlida se tady, ne indexem (stara data mohou mit duplicity).
        same = conn.execute("SELECT id FROM findings WHERE code = ? ORDER BY id LIMIT 1", (values["code"],)).fetchone()
        if same:
            raise ValidationError(
                f"nalez s kodem '{values['code']}' uz existuje (id {same[0]}); zmen ten zaznam (PATCH), "
                "nebo zvol dalsi volny kod")
    _check_rules(conn, resource, None, values)
    return values


def create_row(conn, resource, data, actor):
    """Vlozi novy zaznam. Neznama pole odmitne, chybejici doplni vychozi hodnotou."""
    spec = RESOURCES[resource]
    conn.execute("BEGIN IMMEDIATE")  # kontrola (jedinecny kod, odkazy na jine zaznamy) a zapis v jedne transakci
    try:
        values = new_values(conn, resource, data)
        stamp = now_iso()
        names = ["created_at", "updated_at"] + list(values)
        params = [stamp, stamp] + list(values.values())
        marks = ", ".join("?" for _ in names)
        columns = ", ".join(_quoted(name) for name in names)
        cur = conn.execute(f"INSERT INTO {spec['table']} ({columns}) VALUES ({marks})", params)
        _add_event(conn, resource, cur.lastrowid, "create", actor)
        conn.commit()
    except BaseException:
        conn.rollback()
        raise
    return get_row(conn, resource, cur.lastrowid)


def update_row(conn, resource, row_id, data, actor):
    """Zmeni povolena pole zaznamu a zapise historii zmen. Vraci None, kdyz zaznam neexistuje."""
    spec = RESOURCES[resource]
    if not isinstance(data, dict) or not data:
        raise ValidationError("telo pozadavku musi byt neprazdny JSON objekt")
    not_allowed = [k for k in data if k not in spec["patch"]]
    if not_allowed:
        fixed = [k for k in not_allowed if k in spec.get("fixed", [])]
        hint = (f" (pole {', '.join(fixed)} se nastavuji jen pri zalozeni; opravu zapis jako novy zaznam)"
                if fixed else "")
        if resource == "decisions":
            # Rozhodnuti se nemeni; zmena je nove rozhodnuti, ktere to stare nahrazuje.
            hint += (f"; rozhodnuti se nemeni - zmenu zapis jako nove rozhodnuti, ktere toto nahrazuje: "
                     f"POST /api/decisions s polem supersedes={row_id} (klient: post decisions ... supersedes={row_id})")
        raise ValidationError(f"tato pole nelze menit: {', '.join(not_allowed)}{hint}")
    conn.execute("BEGIN IMMEDIATE")  # cteni puvodniho stavu a zapis historie v jedne transakci
    try:
        current = conn.execute(f"SELECT * FROM {spec['table']} WHERE id = ?", (row_id,)).fetchone()
        if current is None:
            conn.rollback()
            return None
        current = dict(current)
        values = {name: _coerce(spec, name, value) for name, value in data.items()}
        for name, value in values.items():
            if spec["fields"][name][1] is None and value == "":
                raise ValidationError(f"povinne pole '{name}' nesmi byt prazdne")
        # Odpoved na otazku bez vyslovneho stavu znamena "zodpovezeno".
        if resource == "backlog" and values.get("answer") and "status" not in values:
            values["status"] = "answered"
        if {"status", "commit", "replaced_by", "supersedes", "evidence"} & set(values):
            _check_rules(conn, resource, row_id, dict(current, **values))
        stamp = now_iso()
        assignments = ", ".join(f"{_quoted(name)} = ?" for name in values)
        conn.execute(
            f"UPDATE {spec['table']} SET {assignments}, updated_at = ? WHERE id = ?",
            list(values.values()) + [stamp, row_id],
        )
        for name, value in values.items():
            if current[name] != value:
                conn.execute(
                    'INSERT INTO changes (created_at, resource, row_id, field, "old", "new", actor) '
                    "VALUES (?, ?, ?, ?, ?, ?, ?)",
                    (stamp, resource, row_id, name, str(current[name]), str(value), actor),
                )
        _add_event(conn, resource, row_id, "update", actor)
        conn.commit()
    except BaseException:
        conn.rollback()
        raise
    return get_row(conn, resource, row_id)


def list_changes(conn, resource, row_id):
    """Historie zmen jednoho zaznamu od nejstarsi: [{id, created_at, resource, row_id, field, old, new, actor}]."""
    rows = conn.execute(
        "SELECT * FROM changes WHERE resource = ? AND row_id = ? ORDER BY id ASC", (resource, row_id)).fetchall()
    return [dict(r) for r in rows]


def list_rows(conn, resource, filters, since_id=0, limit=200, order="desc"):
    """Vypis zaznamu. filters: pole -> hodnota (presna shoda)."""
    spec = RESOURCES[resource]
    where, params = ["id > ?"], [since_id]
    for name, value in filters.items():
        if name not in spec["fields"]:
            raise ValidationError(f"nezname pole filtru: {name}")
        where.append(f"{_quoted(name)} = ?")
        params.append(value)
    direction = "ASC" if order == "asc" else "DESC"
    limit = max(1, min(int(limit), 1000))
    sql = f"SELECT * FROM {spec['table']} WHERE {' AND '.join(where)} ORDER BY id {direction} LIMIT ?"
    return _decorate(conn, resource, [dict(r) for r in conn.execute(sql, params + [limit]).fetchall()])


def list_events(conn, since_id=0, actor=None, limit=200):
    """Udalosti (kdo co zmenil) od daneho id; slouzi klientovi 'wait'."""
    where, params = ["id > ?"], [since_id]
    if actor:
        where.append("actor = ?")
        params.append(actor)
    limit = max(1, min(int(limit), 1000))
    sql = f"SELECT * FROM events WHERE {' AND '.join(where)} ORDER BY id ASC LIMIT ?"
    return [dict(r) for r in conn.execute(sql, params + [limit]).fetchall()]


def get_state(conn):
    return {r["key"]: r["value"] for r in conn.execute("SELECT key, value FROM state").fetchall()}


def set_state(conn, key, value):
    conn.execute(
        "INSERT INTO state (key, value, updated_at) VALUES (?, ?, ?) "
        "ON CONFLICT(key) DO UPDATE SET value = excluded.value, updated_at = excluded.updated_at",
        (str(key), str(value), now_iso()),
    )
    conn.commit()


def summary(conn):
    """Prehled pro uvodni stranku GUI: stav, pocty, otevrene otazky na uzivatele a pocet otevrenych ukolu."""
    counts = {}
    for resource, spec in RESOURCES.items():
        counts[resource] = conn.execute(f"SELECT COUNT(*) FROM {spec['table']}").fetchone()[0]
    questions = [
        dict(r)
        for r in conn.execute(
            "SELECT * FROM backlog WHERE kind = 'question' AND status IN ('open', 'in_progress') "
            "ORDER BY blocking DESC, id ASC"
        ).fetchall()
    ]
    marks = ", ".join("?" for _ in BACKLOG_OPEN)
    open_tasks = conn.execute(
        f"SELECT COUNT(*) FROM backlog WHERE kind IN ('task', 'bug', 'idea') AND status IN ({marks})", BACKLOG_OPEN
    ).fetchone()[0]
    last_event = conn.execute("SELECT COALESCE(MAX(id), 0) FROM events").fetchone()[0]
    return {"state": get_state(conn), "counts": counts, "open_questions": questions, "open_tasks": open_tasks,
            "last_event_id": last_event}
