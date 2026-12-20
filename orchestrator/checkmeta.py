"""Metadata vysledku kontroly (architektura, funkce, slovnicek, obrazovky) a historie behu kontrol.

Kazdy vysledek kontroly nese, odkud a kdy pochazi:
    {"kind", "status": "ok"|"warnings"|"error", "count", "checked_at" (UTC ISO),
     "evaluated_at" (UTC ISO), "sources": [{"path", "mtime"}], "branch", "commit", "warnings": [text]}
checked_at = cas, kdy byl tento vysledek poprve zjisten (zaznam v tabulce check_runs);
dokud se nezmeni vysledek ani zdrojove soubory, zustava stejny. evaluated_at = cas tohoto pozadavku.
Novy zaznam do check_runs se zapise jen pri zmene (otisk = stav, pocet, varovani, zdroje s mtime
a velikosti); git do otisku nepatri. branch a commit se ctou primo ze slozky .git (bez spousteni
gitu); bez repozitare jsou null.

@component orchestrator
@purpose Metadata kontrol (cas, zdroje, git) a zapis historie behu kontrol jen pri zmene.
@depends -
"""

import hashlib
import json
import threading
from datetime import datetime, timedelta, timezone
from pathlib import Path

STATUSES = ("ok", "warnings", "error")
STALE_AFTER = timedelta(hours=24)
MAX_LIMIT = 500
# Porovnani s poslednim zaznamem a zapis musi byt atomicke i pri soubeznych pozadavcich.
_LOCK = threading.Lock()


def utc_now():
    """Aktualni cas v UTC; testy ho nahrazuji (monkeypatch), aby nemusely cekat."""
    return datetime.now(timezone.utc)


def iso(moment):
    """UTC ISO cas bez mikrosekund, napr. 2026-12-21T00:31:05Z."""
    return moment.astimezone(timezone.utc).replace(microsecond=0).isoformat().replace("+00:00", "Z")


def parse_iso(text):
    """Opak iso(); None pri neplatnem textu."""
    try:
        return datetime.fromisoformat(str(text).replace("Z", "+00:00"))
    except ValueError:
        return None


def is_stale(checked_at, now=None):
    """True, je-li vysledek starsi nez 24 h."""
    moment = parse_iso(checked_at)
    return moment is not None and (now or utc_now()) - moment > STALE_AFTER


# --- git ------------------------------------------------------------------

def find_git(start):
    """Slozka .git nad cestou start (soubor i adresar); None, neni-li."""
    if start is None:
        return None
    current = Path(start).expanduser().resolve()
    if current.is_file() or not current.exists():
        current = current.parent
    for folder in [current, *current.parents]:
        candidate = folder / ".git"
        if candidate.exists():
            return candidate
    return None


def _git_dir(dot_git):
    """Skutecny adresar gitu: .git, nebo cil radku 'gitdir:' (worktree, submodul)."""
    if dot_git.is_dir():
        return dot_git
    text = dot_git.read_text(encoding="utf-8").strip()
    if not text.startswith("gitdir:"):
        return None
    target = Path(text[len("gitdir:"):].strip())
    return target if target.is_absolute() else (dot_git.parent / target).resolve()


def _read_ref(git_dir, ref):
    """Hash pro ref z volneho souboru nebo z packed-refs (i ve spolecnem adresari worktree)."""
    folders = [git_dir]
    common = git_dir / "commondir"
    if common.is_file():
        target = Path(common.read_text(encoding="utf-8").strip())
        folders.append(target if target.is_absolute() else (git_dir / target).resolve())
    for folder in folders:
        loose = folder / ref
        if loose.is_file():
            return loose.read_text(encoding="utf-8").strip()
        packed = folder / "packed-refs"
        if packed.is_file():
            for line in packed.read_text(encoding="utf-8").splitlines():
                parts = line.split(" ", 1)
                if len(parts) == 2 and parts[1].strip() == ref:
                    return parts[0]
    return None


def git_info(*starts):
    """{branch, commit} repozitare nad prvni cestou, ktera v gitu lezi; bez gitu oba null.

    Odpojeny HEAD: branch null, commit vyplnen. Poskozeny .git nevyhodi vyjimku.
    """
    for start in starts:
        dot_git = find_git(start)
        if dot_git is None:
            continue
        try:
            git_dir = _git_dir(dot_git)
            if git_dir is None:
                continue
            head = (git_dir / "HEAD").read_text(encoding="utf-8").strip()
            if head.startswith("ref:"):
                ref = head[4:].strip()
                branch = ref[len("refs/heads/"):] if ref.startswith("refs/heads/") else ref
                commit = _read_ref(git_dir, ref)
            else:
                branch, commit = None, head
            return {"branch": branch, "commit": commit[:7] if commit else None}
        except (OSError, UnicodeDecodeError):
            continue
    return {"branch": None, "commit": None}


# --- vysledek kontroly ----------------------------------------------------

def sources(paths):
    """[{path, mtime (UTC ISO), size}] pro existujici soubory; chybejici maji mtime null."""
    result = []
    for path in paths:
        path = Path(path)
        try:
            info = path.stat()
            result.append({"path": str(path), "mtime": iso(datetime.fromtimestamp(info.st_mtime, timezone.utc)),
                           "size": info.st_size})
        except OSError:
            result.append({"path": str(path), "mtime": None, "size": None})
    return result


def build(kind, warnings, count, source_paths, git_starts=(), error=False):
    """Vysledek kontroly bez zapisu; status podle chyby a varovani."""
    status = "error" if error else ("warnings" if warnings else "ok")
    now = iso(utc_now())
    result = {"kind": kind, "status": status, "count": count, "checked_at": now, "evaluated_at": now,
              "sources": sources(source_paths), "warnings": list(warnings)}
    result.update(git_info(*git_starts))
    return result


def fingerprint(result):
    """Otisk vysledku pro rozhodnuti 'zmenilo se?'; cas a git se nepocitaji."""
    payload = {key: result[key] for key in ("kind", "status", "count", "warnings")}
    payload["sources"] = [[s["path"], s["mtime"], s["size"]] for s in result["sources"]]
    return hashlib.sha256(json.dumps(payload, ensure_ascii=False, sort_keys=True).encode("utf-8")).hexdigest()


def init_table(conn):
    """Tabulka historie behu kontrol (vola server.make_server po db.init_db)."""
    conn.execute(
        "CREATE TABLE IF NOT EXISTS check_runs ("
        "id INTEGER PRIMARY KEY AUTOINCREMENT, kind TEXT NOT NULL, checked_at TEXT NOT NULL, "
        "status TEXT NOT NULL, count INTEGER NOT NULL, branch TEXT, \"commit\" TEXT, "
        "warnings_json TEXT NOT NULL, sources_json TEXT NOT NULL, fingerprint TEXT NOT NULL)"
    )
    conn.execute("CREATE INDEX IF NOT EXISTS check_runs_kind ON check_runs (kind, id)")


def record(conn, result):
    """Zapise vysledek do check_runs jen pri zmene; doplni checked_at, stale a run_id. Vraci result."""
    digest = fingerprint(result)
    with _LOCK:
        last = conn.execute("SELECT id, checked_at, fingerprint FROM check_runs WHERE kind = ? ORDER BY id DESC LIMIT 1",
                            (result["kind"],)).fetchone()
        if last is not None and last["fingerprint"] == digest:
            result["checked_at"], result["run_id"] = last["checked_at"], last["id"]
        else:
            cursor = conn.execute(
                "INSERT INTO check_runs (kind, checked_at, status, count, branch, \"commit\", warnings_json, "
                "sources_json, fingerprint) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?)",
                (result["kind"], result["checked_at"], result["status"], result["count"], result["branch"],
                 result["commit"], json.dumps(result["warnings"], ensure_ascii=False),
                 json.dumps(result["sources"], ensure_ascii=False), digest))
            conn.commit()
            result["run_id"] = cursor.lastrowid
    result["stale"] = is_stale(result["checked_at"])
    return result


def history(conn, kind=None, limit=20):
    """Posledni behy kontrol (nejnovejsi prvni), volitelne jen jednoho druhu."""
    try:
        limit = max(1, min(int(limit), MAX_LIMIT))
    except (TypeError, ValueError):
        limit = 20
    sql = "SELECT id, kind, checked_at, status, count, branch, \"commit\", warnings_json, sources_json FROM check_runs"
    params = []
    if kind:
        sql += " WHERE kind = ?"
        params.append(kind)
    rows = conn.execute(sql + " ORDER BY id DESC LIMIT ?", params + [limit]).fetchall()
    result = []
    for row in rows:
        item = {key: row[key] for key in ("id", "kind", "checked_at", "status", "count", "branch", "commit")}
        item["warnings"] = json.loads(row["warnings_json"])
        item["sources"] = json.loads(row["sources_json"])
        item["stale"] = is_stale(row["checked_at"])
        result.append(item)
    return result
