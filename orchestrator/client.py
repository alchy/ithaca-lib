"""Klient orchestratoru pro prikazovou radku (jen standardni knihovna).

Pouzivaji ho agenti i koordinator misto curl:
    python3 orchestrator/client.py summary
    python3 orchestrator/client.py list backlog status=open section=legacy
    python3 orchestrator/client.py post journal agent=legacy section=legacy status=done text="Pruzkum hotov"
    python3 orchestrator/client.py post api-items section=legacy kind=risk title="..." text=@soubor.md
    python3 orchestrator/client.py patch backlog 3 status=done
    python3 orchestrator/client.py state [key value]
    python3 orchestrator/client.py meta                          # zdroje, pole, povolene hodnoty, projekt
    python3 orchestrator/client.py wait --since-id 12 --timeout 600   # ceka na zapis uzivatele z webGUI

Hodnota "@cesta" se nacte ze souboru (dlouhe texty). Adresa: promenna ITHACA_ORCH_URL,
jinak soubor orchestrator_data/port, jinak se zkusi 7277 a 7278.
Ochrana pred zapisem do ciziho projektu: je-li nastavena ITHACA_ORCH_PROJECT (nazev projektu),
klient pred kazdym zapisem overi meta.project.title serveru a pri neshode skonci chybou.
Projekt s konfiguraci nastavi ITHACA_ORCH_CONFIG=<cesta k project.json>: adresa je pak
http://127.0.0.1:<port z konfigurace> a nazev projektu se bere z konfigurace; zadne porty se nezkousi.
ITHACA_ORCH_URL a ITHACA_ORCH_PROJECT maji prednost, jsou-li nastavene.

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

ROOT = Path(__file__).resolve().parent.parent
INT_FIELDS = {"blocking", "priority", "source_post_id", "stream", "position", "progress"}


def http(method, url, payload=None, actor="agent"):
    """Jeden pozadavek; vraci (status, data). Chybu spojeni hlasi jako status 0."""
    data = json.dumps(payload).encode("utf-8") if payload is not None else None
    request = urllib.request.Request(url, data=data, method=method)
    request.add_header("Content-Type", "application/json")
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
    """Najde bezici orchestrator."""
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
    candidates = []
    port_file = ROOT / "orchestrator_data" / "port"
    if port_file.exists():
        candidates.append(port_file.read_text(encoding="utf-8").strip())
    candidates += ["7277", "7278"]
    for port in candidates:
        url = f"http://127.0.0.1:{port}"
        status, data = http("GET", url + "/api/state")
        if status == 200 and "port" in data:
            return url
    sys.exit("CHYBA: orchestrator nebezi. Spust: ./orchestrator-run.sh start")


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
        sys.exit(f"CHYBA: {url} patri projektu '{actual or 'bez projektove konfigurace'}', "
                 f"ne '{expected}' (ITHACA_ORCH_PROJECT); zapis odmitnut")


def finish(status, data):
    print(json.dumps(data, ensure_ascii=False, indent=2))
    sys.exit(0 if 200 <= status < 300 else 1)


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


def main():
    args = sys.argv[1:]
    if not args or args[0] in ("-h", "--help"):
        print(__doc__)
        sys.exit(0)
    actor = os.environ.get("ITHACA_ORCH_ACTOR", "agent")
    url = base_url()
    command, rest = args[0], args[1:]

    if command == "summary":
        finish(*http("GET", url + "/api/summary"))
    elif command == "meta":
        finish(*http("GET", url + "/api/meta"))
    elif command == "state":
        if len(rest) == 2:
            verify_project(url)
            finish(*http("PUT", url + "/api/state", {"key": rest[0], "value": rest[1]}, actor))
        finish(*http("GET", url + "/api/state"))
    elif command == "list" and rest:
        query = urllib.parse.urlencode(parse_pairs(rest[1:]))
        finish(*http("GET", f"{url}/api/{rest[0]}?{query}"))
    elif command == "get" and len(rest) == 2:
        finish(*http("GET", f"{url}/api/{rest[0]}/{rest[1]}"))
    elif command == "post" and rest:
        verify_project(url)
        finish(*http("POST", f"{url}/api/{rest[0]}", parse_pairs(rest[1:]), actor))
    elif command == "patch" and len(rest) >= 3:
        verify_project(url)
        finish(*http("PATCH", f"{url}/api/{rest[0]}/{rest[1]}", parse_pairs(rest[2:]), actor))
    elif command == "wait":
        command_wait(url, rest)
    else:
        print(__doc__)
        sys.exit(1)


if __name__ == "__main__":
    main()
