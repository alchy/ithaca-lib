"""Testy spoustece portalu: start, status, stop a restart na pozadi, obsazeny port, stary pid soubor.

@component orchestrator/tests
@purpose Testy spoustece (launcher.py): beh na pozadi, pid soubor a log, kontrola portu, cizi proces se nezabiji.
@depends orchestrator
"""

import json
import os
import re
import socket
import subprocess
import sys
import tempfile
import time
import unittest
from pathlib import Path
from unittest import mock

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent))
import launcher  # noqa: E402

ENTRY = HERE.parent / "orchestrator.py"


def free_port():
    """Port, ktery je ted volny (system ho prave pridelil a hned uvolnil)."""
    with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as probe:
        probe.bind(("127.0.0.1", 0))
        return probe.getsockname()[1]


class LauncherCase(unittest.TestCase):
    """Projekt v docasne slozce na volnem portu; po testu se pripadna instance zastavi."""

    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.root = Path(self.tmp.name).resolve()
        self.port = free_port()
        self.config = self.root / "project.json"
        self.write_config(port=self.port, data_dir="web-data")
        self.data = self.root / "web-data"
        # Prostredi bez promennych, ktere by test presmerovaly na jiny projekt nebo jina data.
        self.env = {key: value for key, value in os.environ.items()
                    if key not in ("ORCH_PROJECT", "ORCH_DATA_DIR", "ITHACA_ORCH_CONFIG", "ITHACA_ORCH_URL")}
        self.addCleanup(self.cli, "stop")

    def write_config(self, **extra):
        raw = dict({"title": "Spouštěč – test", "sections": ["main"], "default_section": "main"}, **extra)
        self.config.write_text(json.dumps(raw), encoding="utf-8")

    def cli(self, *arguments, project=True, env=None):
        command = [sys.executable, str(ENTRY)] + (["--project", str(self.config)] if project else []) + list(arguments)
        return subprocess.run(command, capture_output=True, text=True, timeout=60, env=env or self.env)

    def target(self):
        return launcher.target(self.config, env=self.env)

    def started_pid(self, result):
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        match = re.search(r"\(pid (\d+)\): http://127\.0\.0\.1:%d$" % self.port, result.stdout.strip())
        self.assertIsNotNone(match, result.stdout)
        return int(match.group(1))

    def sleeper(self):
        """Cizi proces, ktery s portalem nema nic spolecneho."""
        process = subprocess.Popen([sys.executable, "-c", "import time; time.sleep(120)"])
        self.addCleanup(process.wait)
        self.addCleanup(process.kill)
        return process


class BackgroundServiceTest(LauncherCase):
    def test_start_status_stop_and_restart(self):
        self.assertIn("nebezi", self.cli("status").stdout)
        pid = self.started_pid(self.cli("start"))
        self.assertEqual(launcher.read_pid(self.target()), pid)
        self.assertEqual(launcher.reported_pid(self.port), pid)
        log = self.data / "logs" / "orchestrator-run.log"
        self.assertIn(f"=== start, port {self.port} ===", log.read_text(encoding="utf-8"))
        self.assertTrue((self.data / "orchestrator.db").is_file())
        status = self.cli("status")
        self.assertEqual(status.returncode, 0, status.stderr)
        self.assertIn(f"bezi: pid {pid}, http://127.0.0.1:{self.port}", status.stdout)
        self.assertIn(f"projekt: {self.config}", status.stdout)
        self.assertIn(f"data: {self.data}", status.stdout)
        self.assertIn(f"log: {log}", status.stdout)
        # Druhy start nic nespusti a ohlasi bezici instanci.
        again = self.cli("start")
        self.assertIn(f"uz bezi (pid {pid})", again.stdout)
        # Restart: nova instance na stejnem portu, stara je pryc.
        new_pid = self.started_pid(self.cli("restart"))
        self.assertNotEqual(new_pid, pid)
        self.assertFalse(launcher.process_alive(pid))
        self.assertEqual(launcher.reported_pid(self.port), new_pid)
        stopped = self.cli("stop")
        self.assertEqual(stopped.returncode, 0, stopped.stderr)
        self.assertIn(f"zastaven (pid {new_pid})", stopped.stdout)
        self.assertFalse(launcher.process_alive(new_pid))
        self.assertFalse((self.data / "orchestrator.pid").exists())
        self.assertFalse(launcher.port_in_use(self.port))
        self.assertIn(f"=== stop (pid {new_pid}) ===", log.read_text(encoding="utf-8"))
        self.assertIn("nebezi", self.cli("status").stdout)
        self.assertIn("nebezi", self.cli("stop").stdout)

    def test_refuses_a_busy_port_and_starts_nothing(self):
        with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as holder:
            holder.bind(("127.0.0.1", self.port))
            holder.listen(1)
            self.assertTrue(launcher.port_in_use(self.port))
            result = self.cli("start")
            self.assertEqual(result.returncode, 1, result.stdout)
            self.assertIn(f"port {self.port}", result.stderr)
            self.assertIn("drzi jiny proces", result.stderr)
            self.assertIn("zalozni port neni", result.stderr)
            self.assertFalse((self.data / "orchestrator.pid").exists())
            self.assertIn("obsazeny", self.cli("status").stdout)
            self.assertEqual(self.cli("serve").returncode, 1)
        self.assertFalse(launcher.port_in_use(self.port))

    def test_stale_pid_file_is_removed_and_does_not_block_start(self):
        finished = subprocess.Popen([sys.executable, "-c", "pass"])
        finished.wait()
        self.data.mkdir()
        pid_file = self.data / "orchestrator.pid"
        pid_file.write_text(f"{finished.pid}\n", encoding="utf-8")
        self.assertIn("nebezi", self.cli("status").stdout)
        self.assertEqual(launcher.stop(self.target()), ("not_running", None))
        self.assertFalse(pid_file.exists())
        # Necitelny obsah a mrtvy pid startu nevadi: soubor se prepise skutecnym pid.
        pid_file.write_text("neni cislo\n", encoding="utf-8")
        self.assertIsNone(launcher.read_pid(self.target()))
        pid_file.write_text(f"{finished.pid}\n", encoding="utf-8")
        pid = self.started_pid(self.cli("start"))
        self.assertEqual(launcher.read_pid(self.target()), pid)
        self.assertIn("zastaven", self.cli("stop").stdout)

    def test_never_kills_a_process_that_is_not_its_own(self):
        other = self.sleeper()
        self.data.mkdir()
        pid_file = self.data / "orchestrator.pid"
        # Pid soubor ukazuje na zivy cizi proces a portal nebezi: nic se nezabije, soubor zmizi.
        pid_file.write_text(f"{other.pid}\n", encoding="utf-8")
        self.assertIsNone(launcher.running_pid(self.target()))
        result = self.cli("stop")
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn(f"proces {other.pid}", result.stdout)
        self.assertIn("nechavam ho byt", result.stdout)
        self.assertIsNone(other.poll())
        self.assertFalse(pid_file.exists())
        # Portal bezi, ale pid soubor ukazuje na cizi proces: stop nezabije ani jeden z nich.
        pid = self.started_pid(self.cli("start"))
        pid_file.write_text(f"{other.pid}\n", encoding="utf-8")
        self.assertEqual(launcher.stop(self.target()), ("foreign", other.pid))
        self.assertIsNone(other.poll())
        self.assertEqual(launcher.reported_pid(self.port), pid)
        # Restart s cizim pid souborem cizi proces take nezabije; port drzi bezici portal, takze skonci chybou.
        pid_file.write_text(f"{other.pid}\n", encoding="utf-8")
        self.assertEqual(self.cli("restart").returncode, 1)
        self.assertIsNone(other.poll())
        self.assertEqual(launcher.reported_pid(self.port), pid)
        # Uklid: s pravym pid souborem jde portal zastavit.
        pid_file.write_text(f"{pid}\n", encoding="utf-8")
        self.assertEqual(launcher.stop(self.target()), ("stopped", pid))
        self.assertIsNone(other.poll())

    def test_port_changed_in_config_while_running_does_not_orphan_the_server(self):
        """Zmena portu v project.json za behu: instance je porad nase (port si zapsala do datove slozky)."""
        pid = self.started_pid(self.cli("start"))
        new_port = free_port()
        self.write_config(port=new_port, data_dir="web-data")
        status = self.cli("status").stdout
        self.assertIn(f"bezi: pid {pid}, http://127.0.0.1:{self.port}", status)
        again = self.cli("start")
        self.assertIn(f"uz bezi (pid {pid}): http://127.0.0.1:{self.port}", again.stdout)
        self.assertEqual(launcher.stop(self.target()), ("stopped", pid))
        self.assertFalse(launcher.process_alive(pid))
        self.assertFalse(launcher.port_in_use(self.port))
        # Novy start uz bezi na novem portu.
        result = self.cli("start")
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn(f"http://127.0.0.1:{new_port}", result.stdout)
        self.assertEqual(launcher.reported_pid(new_port), launcher.read_pid(self.target()))
        self.assertIn("zastaven", self.cli("stop").stdout)

    def test_start_fails_cleanly_when_the_server_dies(self):
        broken = self.root / "broken.py"
        broken.write_text("import sys\nprint('nejde to')\nsys.exit(3)\n", encoding="utf-8")
        with mock.patch.object(launcher, "SERVER", broken):
            with self.assertRaises(launcher.LauncherError) as raised:
                launcher.start(self.target(), wait=20)
        self.assertIn("nespustil", str(raised.exception))
        self.assertIn("orchestrator-run.log", raised.exception.hint)
        self.assertFalse((self.data / "orchestrator.pid").exists())
        self.assertIn("nejde to", (self.data / "logs" / "orchestrator-run.log").read_text(encoding="utf-8"))

    def test_serve_runs_in_foreground_and_is_visible_to_status_and_stop(self):
        process = subprocess.Popen([sys.executable, str(ENTRY), "--project", str(self.config), "serve"],
                                   stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, env=self.env)
        self.addCleanup(process.stdout.close)
        self.addCleanup(process.wait)
        self.addCleanup(process.kill)
        deadline = time.monotonic() + 20
        while time.monotonic() < deadline and launcher.reported_pid(self.port) != process.pid:
            self.assertIsNone(process.poll(), "server v popredi skoncil")
            time.sleep(0.1)
        self.assertEqual(launcher.reported_pid(self.port), process.pid)
        self.assertIn(f"bezi: pid {process.pid}", self.cli("status").stdout)
        # Druha instance nad tymz projektem se nespusti (ani v popredi, ani na pozadi).
        self.assertEqual(self.cli("serve").returncode, 1)
        self.assertIn(f"uz bezi (pid {process.pid})", self.cli("start").stdout)
        self.assertIn(f"zastaven (pid {process.pid})", self.cli("stop").stdout)
        process.wait(timeout=10)
        self.assertFalse(launcher.port_in_use(self.port))


class TargetTest(LauncherCase):
    def test_data_dir_order_environment_then_config_then_default(self):
        self.assertEqual(self.target().data, self.data)
        shared = self.root / "spolecna"
        self.assertEqual(launcher.target(self.config, env={"ORCH_DATA_DIR": str(shared)}).data, shared)
        self.write_config(port=self.port)
        instance = self.target()
        self.assertEqual(instance.data, self.root / ".orchestrator")
        self.assertEqual(instance.pid_file, self.root / ".orchestrator" / "orchestrator.pid")
        self.assertEqual(instance.log_file, self.root / ".orchestrator" / "logs" / "orchestrator-run.log")
        self.assertEqual(instance.url, f"http://127.0.0.1:{self.port}")

    def test_missing_port_or_broken_config_is_an_error_with_a_hint(self):
        self.write_config()
        with self.assertRaises(launcher.LauncherError) as raised:
            self.target()
        self.assertIn("chybi 'port'", str(raised.exception))
        self.assertIn("uzivatel", raised.exception.hint)
        self.write_config(port=self.port, neznamy=1)
        with self.assertRaises(launcher.LauncherError):
            self.target()
        result = self.cli("start")
        self.assertEqual(result.returncode, 1)
        self.assertIn("nezname klice", result.stderr)

    def test_status_reads_project_from_argument_or_environment(self):
        result = self.cli("status")
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn(f"data: {self.data}", result.stdout)
        self.assertIn(str(self.data / "logs" / "orchestrator-run.log"), result.stdout)
        result = self.cli("status", project=False, env=dict(self.env, ORCH_PROJECT=str(self.config)))
        self.assertIn(f"data: {self.data}", result.stdout)
        shared = self.root / "spolecna"
        result = self.cli("status", env=dict(self.env, ORCH_DATA_DIR=str(shared)))
        self.assertIn(f"data: {shared}", result.stdout)
        missing = subprocess.run([sys.executable, str(ENTRY), "--project", str(self.root / "neni.json"), "status"],
                                 capture_output=True, text=True, timeout=60, env=self.env)
        self.assertEqual(missing.returncode, 1)
        self.assertIn("neexistuje", missing.stderr)

    def test_service_commands_need_a_project(self):
        for command in ("serve", "start", "stop", "restart", "status", "open"):
            result = self.cli(command, project=False)
            self.assertEqual(result.returncode, 1, command)
            self.assertIn("--project", result.stderr)
            self.assertIn("project-web/run.sh " + command, result.stderr)
        self.assertFalse(self.data.exists())

    def test_open_starts_the_portal_and_opens_its_address(self):
        instance = self.target()
        with mock.patch.object(launcher, "start", return_value=(4321, True)) as start, \
                mock.patch.object(launcher.webbrowser, "open", return_value=True) as browser:
            self.assertEqual(launcher.open_browser(instance), (4321, True))
        start.assert_called_once_with(instance)
        browser.assert_called_once_with(f"http://127.0.0.1:{self.port}")


if __name__ == "__main__":
    unittest.main()
