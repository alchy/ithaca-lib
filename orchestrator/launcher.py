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

@component orchestrator
@purpose Beh portalu na pozadi: start, stop, restart, status, pid soubor a log v datove slozce, kontrola portu.
@depends -
"""

import collections
import errno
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


def reported_pid(port, timeout=2.0):
    """Pid, ktery hlasi portal na portu (GET /api/state); None, kdyz tam portal neodpovida."""
    try:
        with urllib.request.urlopen(f"http://{HOST}:{port}/api/state", timeout=timeout) as response:
            return int(json.loads(response.read().decode("utf-8")).get("pid"))
    except (urllib.error.URLError, OSError, ValueError, TypeError, AttributeError):
        return None


def candidate_ports(instance):
    """Porty, na kterych muze bezet vlastni instance: port z project.json a port, ktery si server pri startu
    zapsal do datove slozky (lisi se, kdyz nekdo zmenil project.json za behu)."""
    ports = [instance.port]
    try:
        written = int((instance.data / PORT_FILE_NAME).read_text(encoding="utf-8").strip())
    except (OSError, ValueError):
        return ports
    return ports if written == instance.port or not 0 < written < 65536 else ports + [written]


def confirmed_port(instance, pid):
    """Port, na kterem portal hlasi prave tento pid; None = proces neni (odpovidajici) portal tohoto projektu."""
    for port in candidate_ports(instance):
        if reported_pid(port) == pid:
            return port
    return None


def running(instance):
    """(pid, port) vlastni bezici instance: pid soubor, zivy proces a portal hlasi tentyz pid. Jinak (None, None)."""
    pid = read_pid(instance)
    if pid is None or not process_alive(pid):
        return None, None
    port = confirmed_port(instance, pid)
    return (pid, port) if port is not None else (None, None)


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
    pid = running_pid(instance)
    if pid is not None:
        return pid, False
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
    """Zastavi jen vlastni instanci. Vraci (stav, pid): stopped, not_running, nebo foreign.

    foreign = pid ze souboru zije, ale neni to portal tohoto projektu (stary pid soubor); nic se nezabiji.
    """
    pid = read_pid(instance)
    if pid is None or not process_alive(pid):
        remove_pid_file(instance)
        return "not_running", None
    if confirmed_port(instance, pid) is None:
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
    """Stop a start; vraci pid nove instance."""
    stop(instance)
    return start(instance)[0]


def status(instance):
    """Stav instance: {pid (None = nebezi), port_busy, url, project, data, log}.

    url je adresa, na ktere instance opravdu bezi (po zmene portu v project.json za behu jeste stara).
    """
    pid, port = running(instance)
    return {"pid": pid, "port_busy": pid is None and port_in_use(instance.port),
            "url": instance.url if pid is None else f"http://{HOST}:{port}",
            "project": str(instance.project), "data": str(instance.data), "log": str(instance.log_file)}


def serve(instance):
    """Server v popredi (Ctrl+C ukonci). Pid soubor zapise take, aby status a stop videly i tuto instanci."""
    pid = running_pid(instance)
    if pid is not None:
        raise LauncherError(f"portal uz bezi na pozadi (pid {pid})", "nejdriv ho zastav prikazem stop")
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
