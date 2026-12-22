"""Spoustec portalu: beh serveru na pozadi nad jednim projektem (jen standardni knihovna).

Vola se ze vstupniho bodu orchestrator.py (prikazy serve, start, stop, restart, status, open).

Datova slozka: promenna ORCH_DATA_DIR (spolecna pro vsechny worktree repozitare; nastavuje ji
project-web/run.sh), jinak "data_dir" z project.json, jinak slozka .orchestrator vedle project.json.
V datove slozce lezi pid soubor (orchestrator.pid), log behu (logs/orchestrator-run.log) a soubor port.

Port: jen "port" z project.json. Zalozni port neni; obsazeny port je chyba pri startu. Obsazenost se
zjistuje socketem na 127.0.0.1 (zadny vnejsi nastroj).

Vlastni instance: pid z pid souboru se povazuje za bezici portal jen tehdy, kdyz proces zije a server
na portu projektu (nebo na portu, ktery si pri startu zapsal do datove slozky) hlasi ve stavu
(GET /api/state) stejny pid. Stop tedy nikdy nezabije proces, ktery
jen nahodou dostal cislo ze stareho pid souboru; stary soubor jen smaze.

Neodpovidajici instance: proces z pid souboru zije a na portu nekdo prijima spojeni, ale na GET /api/state
neprijde vcas zadna odpoved (zaseknuty nebo pretizeny server). Ze je to vlastni portal, se bez odpovedi
dokazat neda, proto ho stop nezabije a pid soubor necha na miste; stop, start, restart, serve i status
ten stav ohlasi s cislem procesu a s tim, co ma uzivatel udelat (unresponsive_error).

Navratovy kod prikazu status: 0 = portal bezi a odpovida, 1 = nebezi (i kdyz neodpovida).

@component orchestrator
@purpose Beh portalu na pozadi: start, stop, restart, status, pid soubor a log v datove slozce, kontrola portu.
@depends -
"""

import collections
import errno
import http.client
import json
import os
import signal
import socket
import subprocess
import sys
import time
import urllib.error
import urllib.request
import webbrowser
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import project  # noqa: E402

SERVER = HERE / "server.py"
DEFAULT_DATA_DIR = ".orchestrator"
PID_FILE_NAME = "orchestrator.pid"
PORT_FILE_NAME = "port"  # zapisuje server pri startu
LOG_FILE = Path("logs") / "orchestrator-run.log"
HOST = "127.0.0.1"
START_WAIT = 15.0  # nejdele cekani, nez server zacne odpovidat (s)
STOP_WAIT = 5.0    # nejdele cekani na ukonceni po SIGTERM, potom SIGKILL (s)
REPLY_WAIT = 2.0   # nejdele cekani na odpoved GET /api/state pri overovani vlastni instance (s)
POLL = 0.1

# Jedna instance portalu: konfigurace projektu, port a soubory v datove slozce.
Target = collections.namedtuple("Target", "project title port data pid_file log_file url")


class LauncherError(Exception):
    """Chyba spousteni; hint rika, co udelat."""

    def __init__(self, message, hint=""):
        super().__init__(message)
        self.hint = hint


def data_dir(config, env=None):
    """Datova slozka: ORCH_DATA_DIR, jinak data_dir z project.json, jinak .orchestrator vedle nej."""
    env = os.environ if env is None else env
    override = env.get("ORCH_DATA_DIR")
    if override:
        return Path(override).expanduser().resolve()
    return (config["data_dir"] or config["path"].parent / DEFAULT_DATA_DIR).resolve()


def target(project_path, env=None):
    """Nacte project.json a vrati Target; chybna konfigurace nebo chybejici port = LauncherError."""
    try:
        config = project.load_project(project_path)
    except project.ProjectError as exc:
        raise LauncherError(str(exc), "oprav project.json")
    if not config["port"]:
        raise LauncherError(f"{config['path']}: chybi 'port'", "port prideluje uzivatel; dopln ho do project.json")
    data = data_dir(config, env)
    return Target(config["path"], config["title"], config["port"], data, data / PID_FILE_NAME, data / LOG_FILE,
                  f"http://{HOST}:{config['port']}")


def stamp():
    return time.strftime("%Y-%m-%d %H:%M:%S")


def log_line(instance, text):
    instance.log_file.parent.mkdir(parents=True, exist_ok=True)
    with open(instance.log_file, "a", encoding="utf-8") as handle:
        handle.write(f"{stamp()} === {text} ===\n")


def port_in_use(port, timeout=0.5):
    """True, kdyz port na 127.0.0.1 nekdo drzi (server by se na nem nespustil).

    Dve zkousky: navazani adresy stejne jako server (SO_REUSEADDR) a spojeni. Spojeni odhali i proces
    naslouchajici na vsech adresach; volny je port jen tehdy, kdyz spojeni skonci odmitnutim (plna fronta
    ciziho serveru se projevi vyprsenim casu, ne odmitnutim).
    """
    with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as probe:
        probe.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        try:
            probe.bind((HOST, port))
        except OSError:
            return True
    with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as probe:
        probe.settimeout(timeout)
        return probe.connect_ex((HOST, port)) != errno.ECONNREFUSED


def read_pid(instance):
    """Cislo z pid souboru, nebo None (soubor chybi nebo neobsahuje cislo)."""
    try:
        pid = int(instance.pid_file.read_text(encoding="utf-8").strip())
    except (OSError, ValueError):
        return None
    return pid if pid > 0 else None


def process_alive(pid):
    """Zije proces s timto pid? Ukonceneho vlastniho potomka pritom uklidi (jinak by zustal jako zombie)."""
    try:
        if os.waitpid(pid, os.WNOHANG)[0] == pid:
            return False
    except OSError:
        pass  # neni nas potomek
    try:
        os.kill(pid, 0)
    except ProcessLookupError:
        return False
    except PermissionError:
        return True  # zije, ale patri jinemu uzivateli
    return True


def port_reply(port, timeout=REPLY_WAIT):
    """Co odpovi port na GET /api/state: (druh, pid).

    ("pid", cislo)  portal odpovedel a hlasi tento pid
    ("silent", None) nekdo na portu je, ale odpoved neprisla vcas (zaseknuty nebo pretizeny server)
    ("closed", None) na portu nikdo nenasloucha
    ("other", None)  odpovedel nekdo, kdo neni portal (jina sluzba, chyba HTTP, necitelna odpoved)
    """
    try:
        with urllib.request.urlopen(f"http://{HOST}:{port}/api/state", timeout=timeout) as response:
            return "pid", int(json.loads(response.read().decode("utf-8")).get("pid"))
    except urllib.error.HTTPError as exc:
        exc.close()
        return "other", None
    except (urllib.error.URLError, OSError) as exc:
        reason = getattr(exc, "reason", exc)
        if isinstance(reason, (socket.timeout, TimeoutError)) or isinstance(exc, (socket.timeout, TimeoutError)):
            return "silent", None
        if isinstance(reason, ConnectionRefusedError):
            return "closed", None
        return "other", None
    except (http.client.HTTPException, ValueError, TypeError, AttributeError):
        return "other", None


def reported_pid(port, timeout=REPLY_WAIT):
    """Pid, ktery hlasi portal na portu (GET /api/state); None, kdyz tam portal neodpovida."""
    return port_reply(port, timeout)[1]


def candidate_ports(instance):
    """Porty, na kterych muze bezet vlastni instance: port z project.json a port, ktery si server pri startu
    zapsal do datove slozky (lisi se, kdyz nekdo zmenil project.json za behu)."""
    ports = [instance.port]
    try:
        written = int((instance.data / PORT_FILE_NAME).read_text(encoding="utf-8").strip())
    except (OSError, ValueError):
        return ports
    return ports if written == instance.port or not 0 < written < 65536 else ports + [written]


def probe(instance):
    """Stav instance podle pid souboru a odpovedi portu: (stav, pid, port).

    running       proces zije a portal na portu hlasi tentyz pid (port = kde bezi)
    not_running   pid soubor chybi, je necitelny, nebo proces nezije (pid a port None)
    unresponsive  proces zije, zadny port jeho pid nepotvrdil a aspon jeden neodpovedel vcas (port = ktery)
    foreign       proces zije, ale portal tohoto projektu to neni (port volny nebo odpovida nekdo jiny)
    """
    pid = read_pid(instance)
    if pid is None or not process_alive(pid):
        return "not_running", None, None
    silent = None
    for port in candidate_ports(instance):
        kind, reported = port_reply(port)
        if kind == "pid" and reported == pid:
            return "running", pid, port
        if kind == "silent" and silent is None:
            silent = port
    if silent is not None:
        return "unresponsive", pid, silent
    return "foreign", pid, None


def running(instance):
    """(pid, port) vlastni bezici instance: pid soubor, zivy proces a portal hlasi tentyz pid. Jinak (None, None)."""
    state, pid, port = probe(instance)
    return (pid, port) if state == "running" else (None, None)


def unresponsive_text(pid, url):
    """Veta o instanci, ktera zije, ale neodpovida (pro stop, start, restart, serve i status)."""
    return (f"proces {pid} z pid souboru zije, ale portal na {url} neodpovedel na GET /api/state do "
            f"{REPLY_WAIT:g} s (zaseknuty nebo pretizeny server)")


def unresponsive_hint(pid, log):
    """Co ma uzivatel udelat s neodpovidajici instanci; nastroj sam proces nezabije."""
    return (f"zkus prikaz za chvili znovu. Kdyz portal neodpovida dal, over, ze proces {pid} je server portalu "
            f"tohoto projektu (ps -p {pid} -o command= ma ukazat orchestrator/server.py a tento project.json), "
            f"ukonci ho sam (kill {pid}) a spust portal prikazem start. Nastroj ho nezabije: bez odpovedi nejde "
            f"dokazat, ze je to jeho vlastni proces. Log: {log}")


def unresponsive_error(instance, pid, port=None):
    """LauncherError pro instanci, ktera zije, ale neodpovida."""
    url = f"http://{HOST}:{port}" if port else instance.url
    return LauncherError(unresponsive_text(pid, url), unresponsive_hint(pid, instance.log_file))


def running_pid(instance):
    return running(instance)[0]


def remove_pid_file(instance):
    try:
        instance.pid_file.unlink()
    except OSError:
        pass


def check_port_free(instance):
    if port_in_use(instance.port):
        raise LauncherError(f"port {instance.port} (z project.json) drzi jiny proces",
                            f"uvolni port, nebo zmen 'port' v {instance.project}; zalozni port neni")


def start(instance, wait=START_WAIT):
    """Spusti server na pozadi a pocka, az odpovida. Vraci (pid, True = prave spusten / False = uz bezel)."""
    state, pid, port = probe(instance)
    if state == "running":
        return pid, False
    if state == "unresponsive":
        # Port drzi nejspis vlastni zaseknuty server: obecna hlaska "port drzi jiny proces" by neporadila.
        raise unresponsive_error(instance, pid, port)
    check_port_free(instance)
    instance.data.mkdir(parents=True, exist_ok=True)
    log_line(instance, f"start, port {instance.port}")
    command = [sys.executable, str(SERVER), "--project", str(instance.project), "--data-dir", str(instance.data),
               "--port", str(instance.port)]
    with open(instance.log_file, "a", encoding="utf-8") as log:
        # Vlastni relace: server prezije konec terminalu i tohoto procesu.
        process = subprocess.Popen(command, stdin=subprocess.DEVNULL, stdout=log, stderr=subprocess.STDOUT,
                                   start_new_session=True)
    instance.pid_file.write_text(f"{process.pid}\n", encoding="utf-8")
    deadline = time.monotonic() + wait
    while time.monotonic() < deadline and process.poll() is None:
        if reported_pid(instance.port, timeout=1.0) == process.pid:
            return process.pid, True
        time.sleep(POLL)
    if process.poll() is None:
        process.kill()
        process.wait()
    remove_pid_file(instance)
    raise LauncherError("server se nespustil", f"viz {instance.log_file}")


def stop(instance, wait=STOP_WAIT):
    """Zastavi jen vlastni instanci. Vraci (stav, pid): stopped, not_running, foreign, nebo unresponsive.

    foreign = pid ze souboru zije, ale neni to portal tohoto projektu (stary pid soubor); nic se nezabiji.
    unresponsive = proces zije, ale portal neodpovida, takze nejde dokazat, ze je vlastni: nic se nezabiji
    a pid soubor zustava (je to jedina stopa k procesu); co dal, rika unresponsive_error().
    """
    state, pid, _port = probe(instance)
    if state == "not_running":
        remove_pid_file(instance)
        return "not_running", None
    if state == "unresponsive":
        return "unresponsive", pid
    if state == "foreign":
        remove_pid_file(instance)
        return "foreign", pid
    try:
        os.kill(pid, signal.SIGTERM)
    except ProcessLookupError:
        pass
    deadline = time.monotonic() + wait
    while process_alive(pid) and time.monotonic() < deadline:
        time.sleep(POLL)
    if process_alive(pid):
        try:
            os.kill(pid, signal.SIGKILL)
        except ProcessLookupError:
            pass
        while process_alive(pid) and time.monotonic() < deadline + wait:
            time.sleep(POLL)
    remove_pid_file(instance)
    log_line(instance, f"stop (pid {pid})")
    return "stopped", pid


def restart(instance):
    """Stop a start; vraci pid nove instance. Neodpovidajici instance = chyba s navodem (nic se nespusti)."""
    state, pid = stop(instance)
    if state == "unresponsive":
        raise unresponsive_error(instance, pid)
    return start(instance)[0]


def status(instance):
    """Stav instance: {pid (None = nebezi), unresponsive, port_busy, url, project, data, log}.

    url je adresa, na ktere instance opravdu bezi (po zmene portu v project.json za behu jeste stara).
    unresponsive je pid procesu z pid souboru, ktery zije, ale portal neodpovida (jinak None); url je pak
    adresa, ktera neodpovedela.
    """
    state, found, port = probe(instance)
    pid = found if state == "running" else None
    return {"pid": pid, "unresponsive": found if state == "unresponsive" else None,
            "port_busy": pid is None and port_in_use(instance.port),
            "url": instance.url if port is None else f"http://{HOST}:{port}",
            "project": str(instance.project), "data": str(instance.data), "log": str(instance.log_file)}


def serve(instance):
    """Server v popredi (Ctrl+C ukonci). Pid soubor zapise take, aby status a stop videly i tuto instanci."""
    state, pid, port = probe(instance)
    if state == "running":
        raise LauncherError(f"portal uz bezi na pozadi (pid {pid})", "nejdriv ho zastav prikazem stop")
    if state == "unresponsive":
        raise unresponsive_error(instance, pid, port)
    check_port_free(instance)
    instance.data.mkdir(parents=True, exist_ok=True)
    log_line(instance, f"serve (popredi), port {instance.port}")
    instance.pid_file.write_text(f"{os.getpid()}\n", encoding="utf-8")
    import server  # az tady: ostatni prikazy spoustece server nenacitaji
    try:
        server.main(["--project", str(instance.project), "--data-dir", str(instance.data), "--port", str(instance.port)])
    finally:
        if read_pid(instance) == os.getpid():
            remove_pid_file(instance)
    return 0


def open_browser(instance):
    """Spusti portal, pokud nebezi, a otevre ho ve vychozim prohlizeci; vraci (pid, otevreno)."""
    pid, _started = start(instance)
    return pid, bool(webbrowser.open(instance.url))
