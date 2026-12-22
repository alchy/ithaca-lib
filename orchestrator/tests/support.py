"""Spolecny zaklad testu portalu: server na volnem portu nad docasnou slozkou a minimalnim project.json.

@component orchestrator/tests
@purpose Spolecna priprava testu: minimalni projekt, server na volnem portu, volani API pod zvolenym jmenem.
@depends orchestrator
"""

import json
import sys
import tempfile
import threading
import unittest
import urllib.error
import urllib.request
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent))
import project  # noqa: E402
import server  # noqa: E402

# Nejmensi projekt se vsemi rolemi: koordinator (vlastnik vychoziho useku), dva agenti s usekem,
# agent bez useku, druhy koordinator, revizor a generator zapsani v "actors".
MINIMAL_PROJECT = {
    "title": "Testovací projekt",
    "sections": ["main", "core", "app"],
    "default_section": "main",
    "owners": {"main": "koordinator", "core": "agent-core", "app": "agent-app"},
    "actors": {"pomocnik": "agent", "zastupce": "coordinator", "kontrolor": "reviewer", "lint-gen": "generator"},
}


class PortalCase(unittest.TestCase):
    """Server nad docasnou datovou slozkou; podtrida muze zmenit PROJECT nebo doplnit soubory v prepare()."""

    PROJECT = MINIMAL_PROJECT
    ACTOR = "koordinator"  # vychozi zapisujici ve volani call()

    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.root = Path(self.tmp.name).resolve()
        self.config_path = self.root / "project.json"
        self.config_path.write_text(json.dumps(self.PROJECT), encoding="utf-8")
        self.prepare()
        self.project_config = project.load_project(self.config_path)
        self.start_server()

    def tearDown(self):
        self.stop_server()
        self.tmp.cleanup()

    def prepare(self):
        pass

    def start_server(self):
        self.httpd, self.db_path = server.make_server(self.root / "data", 0, self.project_config)
        self.url = f"http://127.0.0.1:{self.httpd.server_address[1]}"
        self.thread = threading.Thread(target=self.httpd.serve_forever, daemon=True)
        self.thread.start()

    def stop_server(self):
        self.httpd.shutdown()
        self.httpd.server_close()
        self.thread.join()

    def call(self, method, path, body=None, actor=None, headers=None):
        """Volani API; actor=None = vychozi zapisujici tridy, actor="" = bez hlavicky X-Actor."""
        data = json.dumps(body).encode("utf-8") if body is not None else None
        request = urllib.request.Request(self.url + path, data=data, method=method)
        actor = self.ACTOR if actor is None else actor
        if actor:
            request.add_header("X-Actor", actor)
        for key, value in (headers or {}).items():
            request.add_header(key, value)
        try:
            with urllib.request.urlopen(request, timeout=5) as response:
                return response.status, json.loads(response.read().decode("utf-8"))
        except urllib.error.HTTPError as exc:
            with exc:  # zavrit odpoved, jinak Python hlasi ResourceWarning
                return exc.code, json.loads(exc.read().decode("utf-8"))

    def raw(self, path):
        """GET vracejici (status, hlavicky, telo v bajtech)."""
        try:
            with urllib.request.urlopen(self.url + path, timeout=5) as response:
                return response.status, response.headers, response.read()
        except urllib.error.HTTPError as exc:
            with exc:
                return exc.code, exc.headers, exc.read()

    def refused(self, method, path, body, actor, *fragments):
        """Zapis musi skoncit 403 a zprava musi obsahovat vsechny casti (navod, co udelat)."""
        status, answer = self.call(method, path, body, actor=actor)
        self.assertEqual(status, 403, answer)
        for fragment in fragments:
            self.assertIn(fragment, answer["error"])
        return answer["error"]
