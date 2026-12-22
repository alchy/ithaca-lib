"""Pracoviste portalu pro zahlavi webGUI: jmeno repozitare v gitu, pracovni slozka a porty aplikaci.

Zahlavi ma vzdy rict, ke kteremu repozitari a slozce portal patri, aby si ho nikdo nespletl
s portalem jineho projektu. Vedle toho ukazuje dalsi bezici aplikace projektu (napr. vyvojovy
server): agent je zapise do stavu klicem "app:<jmeno>" s hodnotou port nebo adresa
    python3 orchestrator/client.py state app:relay 8080
a prazdnou hodnotou je zase odebere. U kazde aplikace se zkusi, zda na portu neco nasloucha.

Git se nespousti; cte se slozka .git (stejne jako v checkmeta).

@component orchestrator
@purpose Jmeno repozitare, pracovni slozka a porty aplikaci projektu pro zahlavi webGUI.
@depends -
"""

import re
import socket
from pathlib import Path

import checkmeta

APP_PREFIX = "app:"
APP_NAME = re.compile(r"^[A-Za-z0-9][A-Za-z0-9._-]{0,39}$")
MAX_APPLICATIONS = 20
CONNECT_TIMEOUT = 0.15
URL_PORT = re.compile(r"^https?://(?:127\.0\.0\.1|localhost|\[::1\]):(\d{1,5})(?:/.*)?$")
DEFAULT_PORTS = {"http": 80, "https": 443}


def _common_dir(git_dir):
    """Spolecny adresar gitu (u worktree je config v hlavnim .git, ne ve worktrees/<jmeno>)."""
    common = git_dir / "commondir"
    if common.is_file():
        target = Path(common.read_text(encoding="utf-8").strip())
        return target if target.is_absolute() else (git_dir / target).resolve()
    return git_dir


def _origin_url(config_text):
    """Adresa vzdaleneho repozitare 'origin' z textu .git/config; None, kdyz chybi."""
    in_origin = False
    for line in config_text.splitlines():
        line = line.strip()
        if line.startswith("["):
            in_origin = re.sub(r"\s+", " ", line) == '[remote "origin"]'
        elif in_origin and "=" in line:
            key, value = line.split("=", 1)
            if key.strip() == "url":
                return value.strip()
    return None


def repository_name(url):
    """Jmeno repozitare z adresy: posledni cast cesty bez '.git' (https i tvar git@host:kdo/repo.git)."""
    if not url:
        return None
    tail = re.split(r"[/:]", url.rstrip("/"))[-1]
    if tail.endswith(".git"):
        tail = tail[:-4]
    return tail or None


def git_identity(*starts):
    """{name, folder, branch, commit} repozitare nad prvni cestou, ktera v gitu lezi.

    name = jmeno repozitare z adresy 'origin', jinak jmeno slozky hlavniho checkoutu.
    folder = koren pracovniho stromu (u worktree slozka worktree). Bez gitu vse null.
    """
    for start in starts:
        dot_git = checkmeta.find_git(start)
        if dot_git is None:
            continue
        try:
            git_dir = checkmeta._git_dir(dot_git)
            if git_dir is None:
                continue
            common = _common_dir(git_dir)
            config = common / "config"
            url = _origin_url(config.read_text(encoding="utf-8")) if config.is_file() else None
            # Hlavni checkout: rodic spolecneho .git (u holeho repozitare jmeno adresare bez .git).
            fallback = common.parent.name if common.name == ".git" else common.name
            if fallback.endswith(".git"):
                fallback = fallback[:-4]
            result = {"name": repository_name(url) or fallback or None, "folder": str(dot_git.parent)}
            result.update(checkmeta.git_info(start))
            return result
        except (OSError, UnicodeDecodeError):
            continue
    return {"name": None, "folder": None, "branch": None, "commit": None}


def _port_of(value):
    """Port z hodnoty stavu: cislo, nebo mistni adresa http(s)://127.0.0.1:<port>/…; jinak None."""
    text = str(value).strip()
    if text.isdigit():
        port = int(text)
    else:
        match = URL_PORT.match(text)
        if not match:
            return None
        port = int(match.group(1))
    return port if 1 <= port <= 65535 else None


def is_listening(port, timeout=CONNECT_TIMEOUT):
    """True, kdyz na 127.0.0.1:<port> neco prijima spojeni."""
    try:
        with socket.create_connection(("127.0.0.1", port), timeout=timeout):
            return True
    except OSError:
        return False


def applications(state, probe=is_listening):
    """Aplikace projektu ze stavu: [{name, port, url, listening}], serazene podle jmena.

    Bere jen klice "app:<jmeno>" s platnym jmenem a mistnim portem; ostatni preskoci.
    probe je vymenitelny kvuli testum.
    """
    result = []
    for key in sorted(state):
        if not key.startswith(APP_PREFIX):
            continue
        name = key[len(APP_PREFIX):]
        port = _port_of(state[key])
        if not APP_NAME.match(name) or port is None:
            continue
        text = str(state[key]).strip()
        url = text if not text.isdigit() else f"http://127.0.0.1:{port}"
        result.append({"name": name, "port": port, "url": url, "listening": bool(probe(port))})
        if len(result) >= MAX_APPLICATIONS:
            break
    return result


def describe(state, *starts, fallback_folder=None, probe=is_listening):
    """Popis pracoviste pro /api/summary: {repository, folder, branch, commit, applications}.

    starts = kde hledat git (koren repozitare projektu, soubor projektu, slozka orchestratoru).
    fallback_folder = slozka, ktera se ukaze, kdyz zadna z cest v gitu nelezi.
    """
    identity = git_identity(*starts)
    folder = identity["folder"] or (str(fallback_folder) if fallback_folder else None)
    return {"repository": identity["name"], "folder": folder, "branch": identity["branch"],
            "commit": identity["commit"], "applications": applications(state, probe)}
