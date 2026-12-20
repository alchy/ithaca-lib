"""Datova vrstva orchestratoru: schema SQLite a obecne operace nad zdroji (resources).

Kazdy zdroj (denik, posty, backlog, polozky API, rozhodnuti) je popsan v RESOURCES
jednim slovnikem: tabulka, pole, povinna pole, vyctove hodnoty a pole, ktera lze menit.
Server (server.py) nad tim jen preklada HTTP na volani techto funkci.

@component orchestrator
@purpose Datova vrstva: schema SQLite a obecne operace nad zdroji.
@depends -
"""

import sqlite3
import time
from pathlib import Path

# Useky projektu: kazdy agent pracuje jen ve svem. Projektova konfigurace je meni pres configure().
DEFAULT_SECTIONS = ["general", "lib", "legacy", "avatar"]
SECTIONS = list(DEFAULT_SECTIONS)

# Popis zdroju. "fields": jmeno -> (typ, vychozi hodnota); None = povinne pole.
# "enums": povolene hodnoty; "patch": pole, ktera smi zmenit PATCH.
RESOURCES = {
    "journal": {
        "table": "journal",
        "fields": {
            "agent": ("text", None),
            "section": ("text", "general"),
            "task": ("text", ""),
            "status": ("text", "info"),
            "text": ("text", None),
            "stream": ("int", 0),
        },
        "enums": {
            "section": SECTIONS,
            "status": ["info", "started", "progress", "done", "blocked", "error"],
        },
        "patch": [],
    },
    "posts": {
        "table": "posts",
        "fields": {
            "kind": ("text", "post"),
            "author": ("text", "user"),
            "section": ("text", "general"),
            "text": ("text", None),
            "status": ("text", "new"),
        },
        "enums": {
            "kind": ["post", "note", "reminder"],
            "section": SECTIONS,
            "status": ["new", "seen", "done"],
        },
        "patch": ["status", "text", "section", "kind"],
    },
    "backlog": {
        "table": "backlog",
        "fields": {
            "kind": ("text", "task"),
            "section": ("text", "general"),
            "title": ("text", None),
            "text": ("text", ""),
            "status": ("text", "open"),
            "blocking": ("int", 0),
            "priority": ("int", 2),
            "answer": ("text", ""),
            "author": ("text", "agent"),
            "source_post_id": ("int", 0),
            "stream": ("int", 0),
        },
        "enums": {
            "kind": ["task", "question", "idea", "bug"],
            "section": SECTIONS,
            "status": ["open", "in_progress", "answered", "done", "rejected"],
        },
        "patch": ["kind", "section", "title", "text", "status", "blocking", "priority", "answer", "stream"],
    },
    "api-items": {
        "table": "api_items",
        "fields": {
            "section": ("text", "general"),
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
    },
    "decisions": {
        "table": "decisions",
        "fields": {
            "kind": ("text", "decision"),
            "section": ("text", "general"),
            "title": ("text", None),
            "text": ("text", ""),
            "author": ("text", "agent"),
        },
        "enums": {
            "kind": ["decision", "conversation"],
            "section": SECTIONS,
        },
        "patch": [],
    },
    # Odkazy: repozitare, dokumentace, lokalni cesty - rozcestnik pro uzivatele i agenty.
    "links": {
        "table": "links",
        "fields": {
            "section": ("text", "general"),
            "title": ("text", None),
            "url": ("text", None),
            "text": ("text", ""),
            "author": ("text", "agent"),
        },
        "enums": {
            "section": SECTIONS,
        },
        "patch": ["section", "title", "url", "text"],
    },
    # Nahledy: rendery a obrazky z prace agentu. Server si obrazek pri zapisu zkopiruje
    # do orchestrator_data/previews/, aby galerie drzela i verze, ktere se na disku prepsaly.
    "previews": {
        "table": "previews",
        "fields": {
            "section": ("text", "general"),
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
    },
    # Streamy: pracovni proudy. Kazdy ma cil, stav a agenta; denik, backlog a nahledy
    # se k nemu hlasi polem "stream" (id streamu, 0 = zadny).
    "streams": {
        "table": "streams",
        "fields": {
            "section": ("text", "general"),
            "title": ("text", None),
            "text": ("text", ""),
            "status": ("text", "planned"),
            "agent": ("text", ""),
            "position": ("int", 0),
        },
        "enums": {
            "section": SECTIONS,
            "status": ["planned", "active", "waiting", "done"],
        },
        "patch": ["section", "title", "text", "status", "agent", "position"],
    },
}


# Zdroje jen pro projekt s konfiguraci (project.json); bez ni se nezaregistruji,
# takze vychozi schema, /api/meta i /api/summary zustavaji beze zmeny.
PROJECT_RESOURCES = {
    # Nalezy auditu a jejich oprava: kod (napr. C-01), priorita, stav, misto v kodu.
    "findings": {
        "table": "findings",
        "fields": {
            "code": ("text", None),
            "section": ("text", "general"),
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
        },
        "enums": {
            "section": SECTIONS,
            "priority": ["critical", "high", "medium", "low", "info", "unrated"],
            "status": ["open", "in_progress", "partial", "fixed", "verified", "regressed", "refuted", "wontfix"],
        },
        "patch": ["section", "module_id", "priority", "status", "title", "location", "text", "evidence", "remaining", "source"],
    },
    # Vysledky testu a sestaveni: jeden radek = jeden cil v jednom behu.
    "test-results": {
        "table": "test_results",
        "fields": {
            "run": ("text", None),
            "section": ("text", "general"),
            "module_id": ("text", ""),
            "feature_id": ("text", ""),
            "platform": ("text", ""),
            "target": ("text", None),
            "command": ("text", ""),
            "status": ("text", "pass"),
            "metrics": ("text", ""),
            "text": ("text", ""),
            "source": ("text", ""),
            "author": ("text", "agent"),
        },
        "enums": {
            "section": SECTIONS,
            "status": ["pass", "fail", "partial", "skip", "error"],
        },
        "patch": ["section", "module_id", "feature_id", "platform", "command", "status", "metrics", "text", "source"],
    },
    # Kontrakty (rozhrani) mezi vrstvami; zmrazeni a zmenu stavu schvaluje koordinator (viz server).
    "contracts": {
        "table": "contracts",
        "fields": {
            "section": ("text", "general"),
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
    },
    # Zpetna vazba agentu ke modulu, kontraktu nebo planu; rozhoduje koordinator.
    "feedback": {
        "table": "feedback",
        "fields": {
            "section": ("text", "general"),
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
    },
    # Brany kvality: scope "project" (projektove brany G1-G9) nebo "module" (module_id = id modulu).
    # Stav plni generator z vystupu nastroje; source = soubor a cas, ze ktereho stav vznikl.
    "gates": {
        "table": "gates",
        "fields": {
            "section": ("text", "general"),
            "scope": ("text", "project"),
            "module_id": ("text", ""),
            "feature_id": ("text", ""),
            "platform": ("text", ""),
            "gate": ("text", None),
            "status": ("text", "unknown"),
            "text": ("text", ""),
            "source": ("text", ""),
            "author": ("text", "agent"),
        },
        "enums": {
            "section": SECTIONS,
            "scope": ["project", "module"],
            "status": ["pass", "fail", "partial", "not_run", "unknown"],
        },
        "patch": ["section", "module_id", "feature_id", "platform", "status", "text", "source"],
    },
    # Checklist primarniho invariantu u modulu, ktere ho nesou; odskrtava revizni agent.
    "checks": {
        "table": "checks",
        "fields": {
            "section": ("text", "general"),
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
    },
    # Revize shody GUI s mockupem (brana gui-conformance): obrazovka x platforma, verdikt revizora.
    # Odchylka zalozi nalez v useku obrazovky (server). Zaznam se nemeni; nova revize = novy zaznam.
    "screen-reviews": {
        "table": "screen_reviews",
        "fields": {
            "section": ("text", "general"),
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
    },
}


# Pole navic u vychozich zdroju, jen s projektovou konfiguraci (vychozi schema se nemeni).
PROJECT_FIELDS = {
    # Postup faze roadmapy v procentech 0..100 (monitoring stavu projektu).
    "streams": {"progress": ("int", 0)},
    # Stav odkazu pro zalozku Poznamky: hotove odkazy jde skryt (mazani neni).
    "links": {"status": ("text", "active"), "pinned": ("int", 0)},
    # Pripnuti poznamky nahoru v zalozce Poznamky (0/1).
    "posts": {"pinned": ("int", 0)},
}
# Vyctove hodnoty projektovych poli.
PROJECT_ENUMS = {
    "links": {"status": ["active", "done"], "pinned": [0, 1]},
    "posts": {"pinned": [0, 1]},
}


def configure(sections=None, project_resources=False, default_section="general"):
    """Nastavi useky, vychozi usek a projektove zdroje; bez argumentu vrati vychozi stav.

    Useky se meni na miste: enums vsech zdroju drzi odkaz na tentyz seznam SECTIONS.
    Stav je globalni pro proces (jeden server = jeden projekt); volat pred init_db().
    """
    SECTIONS[:] = list(sections) if sections else DEFAULT_SECTIONS
    for name, spec in PROJECT_RESOURCES.items():
        if project_resources:
            RESOURCES[name] = spec
        else:
            RESOURCES.pop(name, None)
    for resource, fields in PROJECT_FIELDS.items():
        spec = RESOURCES[resource]
        for name, field in fields.items():
            if project_resources:
                spec["fields"][name] = field
                if name not in spec["patch"]:
                    spec["patch"].append(name)
            else:
                spec["fields"].pop(name, None)
                if name in spec["patch"]:
                    spec["patch"].remove(name)
        for name, values in PROJECT_ENUMS.get(resource, {}).items():
            if project_resources:
                spec["enums"][name] = values
            else:
                spec["enums"].pop(name, None)
    for spec in list(RESOURCES.values()) + list(PROJECT_RESOURCES.values()):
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


def init_db(db_path):
    """Vytvori chybejici tabulky. Bezpecne volat pri kazdem startu."""
    Path(db_path).parent.mkdir(parents=True, exist_ok=True)
    conn = connect(db_path)
    try:
        for spec in RESOURCES.values():
            columns = ["id INTEGER PRIMARY KEY AUTOINCREMENT", "created_at TEXT NOT NULL", "updated_at TEXT NOT NULL"]
            for name, (kind, _default) in spec["fields"].items():
                sql_type = "INTEGER" if kind == "int" else "TEXT"
                columns.append(f"{name} {sql_type} NOT NULL")
            conn.execute(f"CREATE TABLE IF NOT EXISTS {spec['table']} ({', '.join(columns)})")
            # Jednoducha migrace: pole pridane v novejsi verzi se doplni do existujici tabulky.
            existing = {row[1] for row in conn.execute(f"PRAGMA table_info({spec['table']})").fetchall()}
            for name, (kind, default) in spec["fields"].items():
                if name not in existing:
                    sql_type = "INTEGER" if kind == "int" else "TEXT"
                    value = default if default is not None else ("0" if kind == "int" else "")
                    literal = str(int(value)) if kind == "int" else "'" + str(value).replace("'", "''") + "'"
                    conn.execute(f"ALTER TABLE {spec['table']} ADD COLUMN {name} {sql_type} NOT NULL DEFAULT {literal}")
        conn.execute(
            "CREATE TABLE IF NOT EXISTS events ("
            "id INTEGER PRIMARY KEY AUTOINCREMENT, created_at TEXT NOT NULL, "
            "resource TEXT NOT NULL, row_id INTEGER NOT NULL, action TEXT NOT NULL, actor TEXT NOT NULL)"
        )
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


def get_row(conn, resource, row_id):
    spec = RESOURCES[resource]
    row = conn.execute(f"SELECT * FROM {spec['table']} WHERE id = ?", (row_id,)).fetchone()
    return dict(row) if row else None


def create_row(conn, resource, data, actor):
    """Vlozi novy zaznam. Neznama pole odmitne, chybejici doplni vychozi hodnotou."""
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
    stamp = now_iso()
    names = ["created_at", "updated_at"] + list(values)
    params = [stamp, stamp] + list(values.values())
    marks = ", ".join("?" for _ in names)
    cur = conn.execute(f"INSERT INTO {spec['table']} ({', '.join(names)}) VALUES ({marks})", params)
    _add_event(conn, resource, cur.lastrowid, "create", actor)
    conn.commit()
    return get_row(conn, resource, cur.lastrowid)


def update_row(conn, resource, row_id, data, actor):
    """Zmeni povolena pole zaznamu. Vraci None, kdyz zaznam neexistuje."""
    spec = RESOURCES[resource]
    if not isinstance(data, dict) or not data:
        raise ValidationError("telo pozadavku musi byt neprazdny JSON objekt")
    not_allowed = [k for k in data if k not in spec["patch"]]
    if not_allowed:
        raise ValidationError(f"tato pole nelze menit: {', '.join(not_allowed)}")
    if get_row(conn, resource, row_id) is None:
        return None
    values = {name: _coerce(spec, name, value) for name, value in data.items()}
    # Odpoved na otazku bez vyslovneho stavu znamena "zodpovezeno".
    if resource == "backlog" and values.get("answer") and "status" not in values:
        values["status"] = "answered"
    assignments = ", ".join(f"{name} = ?" for name in values)
    conn.execute(
        f"UPDATE {spec['table']} SET {assignments}, updated_at = ? WHERE id = ?",
        list(values.values()) + [now_iso(), row_id],
    )
    _add_event(conn, resource, row_id, "update", actor)
    conn.commit()
    return get_row(conn, resource, row_id)


def list_rows(conn, resource, filters, since_id=0, limit=200, order="desc"):
    """Vypis zaznamu. filters: pole -> hodnota (presna shoda)."""
    spec = RESOURCES[resource]
    where, params = ["id > ?"], [since_id]
    for name, value in filters.items():
        if name not in spec["fields"]:
            raise ValidationError(f"nezname pole filtru: {name}")
        where.append(f"{name} = ?")
        params.append(value)
    direction = "ASC" if order == "asc" else "DESC"
    limit = max(1, min(int(limit), 1000))
    sql = f"SELECT * FROM {spec['table']} WHERE {' AND '.join(where)} ORDER BY id {direction} LIMIT ?"
    return [dict(r) for r in conn.execute(sql, params + [limit]).fetchall()]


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
    """Prehled pro uvodni stranku GUI: stav, pocty a otevrene otazky na uzivatele."""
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
    last_event = conn.execute("SELECT COALESCE(MAX(id), 0) FROM events").fetchone()[0]
    return {"state": get_state(conn), "counts": counts, "open_questions": questions, "last_event_id": last_event}
