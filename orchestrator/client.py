"""Klient orchestratoru pro prikazovou radku (jen standardni knihovna).

Pouzivaji ho agenti i koordinator misto curl. Vola se pres vstupni bod orchestrator.py, v repozitari
projektu pres project-web/run.sh client:
    python3 orchestrator/orchestrator.py --project <project.json> client summary
    project-web/run.sh client list backlog status=open section=core
    project-web/run.sh client post journal section=core status=done text="Pruzkum hotov" commit=0123abc
    project-web/run.sh client post api-items section=core kind=risk title="..." text=@soubor.md
    project-web/run.sh client patch backlog 3 status=handed_over commit=0123abc
    project-web/run.sh client get backlog 3
    project-web/run.sh client history backlog 3            # kdo, kdy a co na zaznamu zmenil
    project-web/run.sh client state [key value]
    project-web/run.sh client meta                          # zdroje, pole, povolene hodnoty, projekt
    project-web/run.sh client tree                          # moduly po vrstvach a co potrebuji
    project-web/run.sh client tree store --diff             # modul: jen navrzene, navic a bez popisu
    project-web/run.sh client wait --since-id 12 --timeout 600   # ceka na zapis uzivatele z webGUI

Hodnota "@cesta" se nacte ze souboru (dlouhe texty).
Adresa: ITHACA_ORCH_CONFIG=<cesta k project.json> (adresa http://127.0.0.1:<port z konfigurace>, nazev
projektu z konfigurace), nebo ITHACA_ORCH_URL. Bez jedne z nich klient skonci chybou; zadne porty nezkousi.
Ochrana pred zapisem do ciziho projektu: pred kazdym zapisem klient overi meta.project.title serveru proti
nazvu z konfigurace nebo z ITHACA_ORCH_PROJECT a pri neshode skonci chybou.
ITHACA_ORCH_URL a ITHACA_ORCH_PROJECT maji prednost pred konfiguraci, jsou-li nastavene.
Jmeno zapisujiciho: ITHACA_ORCH_ACTOR (hlavicka X-Actor). Kdyz promenna neni nastavena, klient to pred zapisem
rekne sam (radek na chybovy vystup) a hlavicku neposle; server takovy zapis odmitne (403) a vyjmenuje jmena,
ktera projekt zna. Cteni jmeno nepotrebuje. Pole author, agent a reviewer doplni server sam podle jmena.

@component orchestrator
@purpose Klient REST API pro prikazovou radku (agenti a koordinator).
@depends -
"""

import json
import os
import sys
import time
import urllib.error
import urllib.parse
import urllib.request
from pathlib import Path

import trees

INT_FIELDS = {"blocking", "priority", "source_post_id", "stream", "position", "progress", "pinned", "replaced_by",
              "supersedes", "finding_id"}


ACTOR_ENV = "ITHACA_ORCH_ACTOR"
NO_ACTOR_MESSAGE = (f"CHYBA: promenna {ACTOR_ENV} neni nastavena, zapis nenese zadne jmeno a portal ho odmitne. "
                    f"Nastav sve jmeno a prikaz zopakuj: export {ACTOR_ENV}=<jmeno> (jmena, ktera projekt zna, "
                    "jsou v odpovedi portalu nize a v docs/portal-agents.md, kapitola 0).")


def http(method, url, payload=None, actor=""):
    """Jeden pozadavek; vraci (status, data). Chybu spojeni hlasi jako status 0.

    Bez jmena (actor prazdny) se hlavicka X-Actor neposila: cteni ji nepotrebuje, zapis server odmitne.
    """
    data = json.dumps(payload).encode("utf-8") if payload is not None else None
    request = urllib.request.Request(url, data=data, method=method)
    request.add_header("Content-Type", "application/json")
    if actor:
        request.add_header("X-Actor", actor)
    try:
        with urllib.request.urlopen(request, timeout=10) as response:
            return response.status, json.loads(response.read().decode("utf-8"))
    except urllib.error.HTTPError as exc:
        with exc:  # zavrit odpoved
            try:
                return exc.code, json.loads(exc.read().decode("utf-8"))
            except ValueError:
                return exc.code, {"error": str(exc)}
    except (urllib.error.URLError, OSError) as exc:
        return 0, {"error": f"server neodpovida: {exc}"}


def project_config():
    """Nazev a port z ITHACA_ORCH_CONFIG (project.json); None bez promenne, chyba pri necitelnem souboru."""
    path = os.environ.get("ITHACA_ORCH_CONFIG")
    if not path:
        return None
    try:
        raw = json.loads(Path(path).expanduser().read_text(encoding="utf-8"))
        title, port = raw["title"], raw["port"]
    except (OSError, ValueError, KeyError, TypeError) as exc:
        sys.exit(f"CHYBA: ITHACA_ORCH_CONFIG={path}: nelze precist 'title' a 'port': {exc}")
    if not isinstance(title, str) or isinstance(port, bool) or not isinstance(port, int) or not 1 <= port <= 65535:
        sys.exit(f"CHYBA: ITHACA_ORCH_CONFIG={path}: 'title' musi byt text a 'port' cislo 1..65535")
    return {"title": title.strip(), "port": port}


def base_url():
    """Adresa portalu projektu z ITHACA_ORCH_URL nebo z konfigurace; jine porty se nikdy nezkousi."""
    env = os.environ.get("ITHACA_ORCH_URL")
    if env:
        return env.rstrip("/")
    config = project_config()
    if config:
        # S konfiguraci projektu se nikdy nezkousi cizi porty: bud bezi portal projektu, nebo nic.
        url = f"http://127.0.0.1:{config['port']}"
        status, data = http("GET", url + "/api/state")
        if status == 200 and "port" in data:
            return url
        sys.exit(f"CHYBA: portal projektu '{config['title']}' na {url} nebezi. Spust ho skriptem projektu (run.sh start).")
    sys.exit("CHYBA: neni zadan portal projektu. Pouzij skript projektu (project-web/run.sh client <prikaz>), "
             "nebo nastav ITHACA_ORCH_CONFIG=<cesta k project.json> (pripadne ITHACA_ORCH_URL=<adresa>).")


def parse_pairs(pairs):
    """Prevede 'klic=hodnota' na slovnik; '@soubor' nacte obsah souboru."""
    result = {}
    for pair in pairs:
        if "=" not in pair:
            sys.exit(f"CHYBA: ocekavam klic=hodnota, dostal jsem: {pair}")
        key, value = pair.split("=", 1)
        if value.startswith("@"):
            # Cesta je relativni k aktualni slozce, nebo absolutni; obsah souboru se ulozi do zaznamu.
            try:
                value = Path(value[1:]).expanduser().read_text(encoding="utf-8")
            except (OSError, UnicodeDecodeError) as exc:
                sys.exit(f"CHYBA: {key}=@{value[1:]}: soubor nelze precist ({exc}); nic nezapsano")
        # Cislo jen kdyz hodnota cislem je: findings.priority je text (high), backlog.priority cislo.
        is_number = value.lstrip("-").isdigit()
        result[key] = int(value) if key in INT_FIELDS and is_number else value
    return result


def writer_name():
    """Jmeno zapisujiciho z ITHACA_ORCH_ACTOR; prazdna nebo chybejici promenna = zadne jmeno ("")."""
    return os.environ.get(ACTOR_ENV, "").strip()


def warn_without_actor(actor):
    """Pred zapisem bez jmena rekne klient sam, co chybi; odpoved serveru (403 se znamymi jmeny) nasleduje."""
    if not actor:
        print(NO_ACTOR_MESSAGE, file=sys.stderr, flush=True)


def verify_project(url):
    """Pred zapisem: server musi patrit projektu z ITHACA_ORCH_PROJECT (bez promenne se nekontroluje)."""
    expected = os.environ.get("ITHACA_ORCH_PROJECT") or (project_config() or {}).get("title")
    if not expected:
        return
    status, meta = http("GET", url + "/api/meta")
    if status != 200:
        sys.exit(f"CHYBA: nelze overit projekt na {url}: {status} {meta}")
    actual = (meta.get("project") or {}).get("title")
    if actual != expected:
        sys.exit(f"CHYBA: {url} patri projektu '{actual or 'neznamemu'}', "
                 f"ne '{expected}' (ITHACA_ORCH_PROJECT); zapis odmitnut")


def finish(status, data):
    """Vypise odpoved serveru jako JSON; chybu (napr. 403 s navodem, co udelat) zopakuje i na chybovy vystup."""
    print(json.dumps(data, ensure_ascii=False, indent=2))
    if not 200 <= status < 300:
        message = data.get("error") if isinstance(data, dict) else None
        print(f"CHYBA {status}: {message or 'zapis ani cteni neprobehlo'}", file=sys.stderr)
        sys.exit(1)
    sys.exit(0)


def command_wait(url, args):
    """Ceka na novou udalost od uzivatele (zapis z webGUI). Navratovy kod 0 = neco prislo, 2 = vyprsel cas."""
    since_id, timeout, interval = None, 3600, 5
    index = 0
    while index < len(args):
        if args[index] == "--since-id":
            since_id = int(args[index + 1])
        elif args[index] == "--timeout":
            timeout = int(args[index + 1])
        elif args[index] == "--interval":
            interval = int(args[index + 1])
        else:
            sys.exit(f"CHYBA: neznamy parametr {args[index]}")
        index += 2
    if since_id is None:
        _status, data = http("GET", url + "/api/summary")
        since_id = data.get("last_event_id", 0)
    deadline = time.time() + timeout
    while time.time() < deadline:
        status, events = http("GET", f"{url}/api/events?actor=user&since_id={since_id}")
        if status == 200 and events:
            print(json.dumps(events, ensure_ascii=False, indent=2))
            sys.exit(0)
        time.sleep(interval)
    print(json.dumps({"timeout": True, "since_id": since_id}))
    sys.exit(2)


def command_tree(url, args):
    """Vypise strom jako text. Parametry: [modul] [--data | --api] [--diff]."""
    diff = "--diff" in args
    views = [a[2:] for a in args if a in ("--data", "--api")]
    rest = [a for a in args if a not in ("--diff", "--data", "--api")]
    if len(rest) > 1 or len(views) > 1 or any(a.startswith("-") for a in rest):
        sys.exit("CHYBA: pouziti: tree [modul] [--data | --api] [--diff]")
    status, data = http("GET", url + "/api/trees")
    if status != 200:
        finish(status, data)
    if not data["modules"]:
        sys.exit("CHYBA: portal nema zadnou architekturu; napis navrh a spust import")
    result = trees.text(data, rest[0] if rest else "", diff, views[0] if views else "")
    if result is None:
        sys.exit(f"CHYBA: modul '{rest[0]}' neexistuje; moduly: " + ", ".join(m["id"] for m in data["modules"]))
    print(result)
    sys.exit(0)


def main(argv=None):
    args = sys.argv[1:] if argv is None else list(argv)
    if not args or args[0] in ("-h", "--help"):
        print(__doc__)
        sys.exit(0)
    actor = writer_name()
    url = base_url()
    command, rest = args[0], args[1:]

    if command == "summary":
        # @command summary - prehled projektu
        finish(*http("GET", url + "/api/summary"))
    elif command == "meta":
        # @command meta - popis zdroju a poli
        finish(*http("GET", url + "/api/meta"))
    elif command == "state":
        # @command state [klic hodnota] - cteni nebo zapis stavu
        if len(rest) == 2:
            warn_without_actor(actor)
            verify_project(url)
            finish(*http("PUT", url + "/api/state", {"key": rest[0], "value": rest[1]}, actor))
        finish(*http("GET", url + "/api/state"))
    elif command == "list" and rest:
        # @command list <zdroj> [pole=hodnota] - vypis zaznamu
        query = urllib.parse.urlencode(parse_pairs(rest[1:]))
        finish(*http("GET", f"{url}/api/{rest[0]}?{query}"))
    elif command == "get" and len(rest) == 2:
        # @command get <zdroj> <id> - jeden zaznam
        finish(*http("GET", f"{url}/api/{rest[0]}/{rest[1]}"))
    elif command == "history" and len(rest) == 2:
        # @command history <zdroj> <id> - historie zaznamu
        finish(*http("GET", f"{url}/api/{rest[0]}/{rest[1]}/history"))
    elif command == "post" and rest:
        # @command post <zdroj> pole=hodnota - novy zaznam
        warn_without_actor(actor)
        verify_project(url)
        finish(*http("POST", f"{url}/api/{rest[0]}", parse_pairs(rest[1:]), actor))
    elif command == "patch" and len(rest) >= 3:
        # @command patch <zdroj> <id> pole=hodnota - zmena zaznamu
        warn_without_actor(actor)
        verify_project(url)
        finish(*http("PATCH", f"{url}/api/{rest[0]}/{rest[1]}", parse_pairs(rest[2:]), actor))
    elif command == "tree":
        # @command tree [modul] [--data | --api] [--diff] - stromy skladby, dat a rozhrani
        command_tree(url, rest)
    elif command == "wait":
        # @command wait - cekani na udalost od uzivatele
        command_wait(url, rest)
    else:
        print(__doc__)
        sys.exit(1)


if __name__ == "__main__":
    main()
