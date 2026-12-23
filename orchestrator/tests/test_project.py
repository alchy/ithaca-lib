"""Testy projektove konfigurace: useky, nalezy, testy, dokumentace, plachty a proces serveru.

@component orchestrator/tests
@purpose Testy projektove konfigurace orchestratoru (project.json).
@depends orchestrator
"""

import json
import shutil
import os
import re
import sys
import tempfile
import threading
import unittest
import urllib.error
import urllib.request
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent))
import architecture  # noqa: E402
import db  # noqa: E402
import features  # noqa: E402
import mockups  # noqa: E402
import screens  # noqa: E402
import sails  # noqa: E402
import rules  # noqa: E402
import glossary  # noqa: E402
import designtokens  # noqa: E402
import library_usage  # noqa: E402
import project  # noqa: E402
import server  # noqa: E402

GENERATOR = "generator"
REVIEWER = "review-gui"


DESIGN_TOKENS_CSS = """/* --zakomentovano: #000; */
:root {
  --nm-font-sans: -apple-system,
    sans-serif;
  --nm-font-mono: "SF Mono", monospace;
  --nm-radius-sm: 6px;
}
:root, [data-theme="dark"] { --bg-canvas: #121316; --text-primary: #F4F4F5; --accent: #B8643B;
  --bubble-out-bg: #2A221F; --bubble-out-text: #F4F4F5; --shadow-xs: 0 1px 2px rgba(0, 0, 0, 0.28); }
[data-theme="light"] { --bg-canvas: #E8E7E3; --text-primary: #18181B; }
[data-theme="dark"][data-palette="nocturno"] { --accent: #5E84B5; }
.nm-btn { font-size: 13px; } .nm-btn-primary { color: var(--accent); } .nm-pill { color: red; }
.x::after { content: "</style><b>"; }
"""


class ServerCase(unittest.TestCase):
    """Server na volnem portu; podtrida nastavi project_config v prepare()."""

    project_config = None

    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.root = Path(self.tmp.name)
        self.prepare()
        self.httpd, self.db_path = server.make_server(self.root / "data", 0, self.project_config)
        self.url = f"http://127.0.0.1:{self.httpd.server_address[1]}"
        self.thread = threading.Thread(target=self.httpd.serve_forever, daemon=True)
        self.thread.start()

    def tearDown(self):
        self.httpd.shutdown()
        self.httpd.server_close()
        self.thread.join()
        self.tmp.cleanup()

    def prepare(self):
        pass

    def raw(self, path):
        """GET vracejici (status, hlavicky, telo v bajtech)."""
        try:
            with urllib.request.urlopen(self.url + path, timeout=5) as response:
                return response.status, response.headers, response.read()
        except urllib.error.HTTPError as exc:
            with exc:
                return exc.code, exc.headers, exc.read()

    def call(self, method, path, body=None, actor="koordinator"):
        """Volani API; vychozi zapisujici je koordinator projektu (vlastnik vychoziho useku)."""
        data = json.dumps(body).encode("utf-8") if body is not None else None
        request = urllib.request.Request(self.url + path, data=data, method=method)
        request.add_header("X-Actor", actor)
        try:
            with urllib.request.urlopen(request, timeout=5) as response:
                return response.status, json.loads(response.read().decode("utf-8"))
        except urllib.error.HTTPError as exc:
            with exc:
                return exc.code, json.loads(exc.read().decode("utf-8"))

    def generate(self, resource, body):
        """Zapis generatoru (vysledky testu, brany) se zdrojem."""
        return self.call("POST", f"/api/{resource}", dict({"source": "vystup.xml @ t"}, **body), actor=GENERATOR)


FEATURES_TEXT = """# Cíle

## APCHAT-ONB-01 · Registrace zařízení
Aplikace: apchat
Oblast: onboarding
Verze: v1.0
Platformy: android, ios
Moduly: store
Stav: ios=blocked
Kritérium: Zařízení je registrované.
Uživatel si zaregistruje první zařízení.

## APSSH-TERM-01 · Terminál
Aplikace: apssh
Verze: v1.1
Platformy: cli
Stav: done

## APCHAT-ONB-02 · Později na iOS
Aplikace: apchat
Verze: v1.0
Platformy: android, ios
Stav: ios=later
"""

MOCKUP_HTML = "<!DOCTYPE html><html><head><title>M</title><script>localStorage.getItem('x')</script></head><body></body></html>"

SCREENS_TEXT = """## APCHAT-SCR-CHATS · Seznam chatů
Aplikace: apchat
Úsek: relay
Mockup: v2/app.html
Pohled: Chaty
Režim: mobil
Platformy: android, ios
Funkce: APCHAT-ONB-01
Moduly: store
"""

RULES_TEXT = """# Pravidla

## 1. Kód
| Pravidlo | Proč |
|---|---|
| bez diakritiky | lint |

## 6. Poznatky

| Datum | Poznatek | Důsledek |
|---|---|---|
| 2026-12-01 | první | a |
| 2026-12-02 | druhý | b |
| 2026-12-03 | třetí | c |
| 2026-12-04 | čtvrtý | d |

## 7. Jiné
| x | y |
|---|---|
| 1 | 2 |
"""

SAMPLE_ARCHITECTURE = {
    "layers": ["core", "app"],
    "repo_tree": [{"path": "src", "purpose": "zdrojaky"}, {"path": "src/store", "section": "core", "module_id": "store"},
                  {"path": "docs", "purpose": "dokumentace"}],
    "modules": [
        {"id": "store", "layer": "core", "language": "C++", "responsibility": "Úložiště", "depends_on": [],
         "section": "core",
         "types": [{"name": "Store", "kind": "class", "file": "src/store.h", "responsibility": "drží data",
                    "methods": [{"signature": "Result open(Path path)", "purpose": "otevře", "errors": "IoError",
                                 "thread": "worker"}, "void close()"],
                    "invariants": ["otevřeno jen jednou"], "replaces_old": "store.cpp"}],
         "tests": ["store_open_twice", {"name": "store_crash", "kind": "fault"}]},
        {"id": "relay", "layer": "app", "depends_on": ["store", "nothing"], "types": []},
    ],
}


class ProjectTest(ServerCase):
    def prepare(self):
        docs = self.root / "docs"
        (docs / "sub").mkdir(parents=True)
        (docs / "index.md").write_text("# Úvod\n\n<script>alert(1)</script>\n", encoding="utf-8")
        (docs / "page.html").write_text("<html><head><title>Stránka</title></head><body><script>x()</script></body></html>",
                                        encoding="utf-8")
        (docs / "sub" / "detail.md").write_text("bez nadpisu\n", encoding="utf-8")
        (docs / "secret.txt").write_text("ne", encoding="utf-8")
        (docs / ".hidden").mkdir()
        (docs / ".hidden" / "x.md").write_text("# skryte", encoding="utf-8")
        (self.root / "outside.md").write_text("# venku", encoding="utf-8")
        os.symlink(self.root / "outside.md", docs / "link.md")
        (self.root / "single.md").write_text("# Jeden soubor", encoding="utf-8")
        diagrams = self.root / "data" / "diagrams" / "cmake"
        diagrams.mkdir(parents=True)
        (diagrams / "graf.svg").write_text("<svg xmlns='http://www.w3.org/2000/svg'><script>alert(1)</script></svg>")
        (self.root / "data" / "diagrams" / "notes.txt").write_text("ne")
        repo = self.root / "repo"
        (repo / "src" / "store").mkdir(parents=True)
        (repo / "src" / "store" / "store.cpp").write_text(
            "// @component store\n// @depends core\n#include <ithaca/crypto/aead.h>\nAead::seal(x); Aead a;\n")
        (repo / "build" / "x").mkdir(parents=True)
        (repo / "build" / "x" / "ignored.cpp").write_text("")
        (repo / "extra").mkdir()
        library = self.root / "lib"
        (library / "include" / "ithaca" / "crypto").mkdir(parents=True)
        (library / "include" / "ithaca" / "crypto" / "aead.h").write_text(
            "// @component crypto\n// @purpose Sifrovani L1.\nclass Aead {\n  static int seal(int x);\n};\n")
        (library / "docs").mkdir()
        (library / "docs" / "layers.json").write_text('{"core": [], "crypto": ["core"]}')
        (self.root / "glossary.md").write_text(
            "# Slovníček\n\nÚvod.\n\n## Enkláva\nOddělený proces s klíči.\nViz: store, Klíč zařízení\nÚsek: core\n\n"
            "## Klíč zařízení\nPár klíčů zařízení.\n", encoding="utf-8")
        (self.root / "features.md").write_text(FEATURES_TEXT, encoding="utf-8")
        (self.root / "data" / "architecture").mkdir(parents=True)
        (self.root / "data" / "architecture" / "design.json").write_text(json.dumps(SAMPLE_ARCHITECTURE), encoding="utf-8")
        code = {"modules": [{"id": "store", "layer": "core", "section": "core",
                             "types": [{"name": "Store", "methods": ["Result open(Path path)"]}]}]}
        (self.root / "data" / "architecture" / "code.json").write_text(json.dumps(code), encoding="utf-8")
        config = {
            "title": "Testovací projekt",
            "sections": ["main", "core", "relay"],
            "default_section": "main",
            "owners": {"core": "agent-core", "main": "koordinator"},
            "repository_root": "repo",
            "glossary": "glossary.md",
            "features": "features.md",
            "screens": "screens.md",
            "rules": "pravidla.md",
            "lessons": "poznatky.md",
            "pages": [{"key": "haiku", "label": "Haiku review", "path": "manifest.md", "journal_task_prefix": "haiku-"},
                      {"key": "audit", "label": "Audit", "path": "manifest.md", "journal_task_prefix": "audit-",
                       "findings": True}],
            "gui": {"documents": [{"title": "Základ", "path": "design/zaklad.md"}],
                    "applications": [{"id": "apchat", "title": "APChat", "section": "relay", "mockup": "v2/app.html",
                                      "documents": [{"title": "GUI APChat", "path": "design/apchat.md"}]}]},
            "mockups": [{"section": "relay", "variant": "v2", "file": "mock/v2/app.html", "binding": True, "previous": "v1"},
                        {"section": "relay", "variant": "v1", "file": "mock/v1/app.html"}],
            "port": 7999,
            "document_roots": {"docs": "docs", "single": "single.md", "missing": "neni"},
            "codemap_roots": {"none": "neni"},
        }
        (self.root / "manifest.md").write_text("# Manifest\n\nH1 až H6\n", encoding="utf-8")
        for variant in ("v1", "v2"):
            folder = self.root / "mock" / variant
            folder.mkdir(parents=True)
            (folder / "app.html").write_text(MOCKUP_HTML, encoding="utf-8")
            (folder / "tokens.css").write_text("body{color:red}", encoding="utf-8")
            (folder / "notes.txt").write_text("neni pro web", encoding="utf-8")
        (self.root / "screens.md").write_text(SCREENS_TEXT, encoding="utf-8")
        (self.root / "pravidla.md").write_text(RULES_TEXT, encoding="utf-8")
        (self.root / "poznatky.md").write_text("# Poznatky\n\n| ID | Datum | Poznatek | Důsledek |\n|---|---|---|---|\n"
                                              "| P-01 | 2026-12-05 | samostatný | soubor |\n", encoding="utf-8")
        (self.root / "design").mkdir()
        (self.root / "design" / "zaklad.md").write_text("# Základ\n\n| Token | Hodnota |\n|---|---|\n| accent | #c46 |\n", encoding="utf-8")
        (self.root / "project.json").write_text(json.dumps(config), encoding="utf-8")
        self.project_config = project.load_project(self.root / "project.json")

    def test_meta_and_sections(self):
        _status, meta = self.call("GET", "/api/meta")
        self.assertEqual(meta["sections"], ["main", "core", "relay"])
        self.assertEqual(meta["project"]["title"], "Testovací projekt")
        self.assertEqual(meta["project"]["owners"], {"core": "agent-core", "main": "koordinator"})
        self.assertEqual(self.call("POST", "/api/backlog", {"title": "t"})[1]["section"], "main")
        self.assertIn("findings", meta["resources"])
        self.assertEqual(meta["project"]["coordinator"], "koordinator")
        self.assertEqual(self.call("POST", "/api/journal", {"agent": "a", "text": "t", "section": "lib"})[0], 400)
        self.assertEqual(self.call("POST", "/api/journal", {"agent": "a", "text": "t", "section": "relay"})[0], 201)
        self.assertEqual(self.call("GET", "/api/codemaps")[1], [])

    def test_findings_crud(self):
        status, row = self.call("POST", "/api/findings", {"code": "C-01", "title": "Jádro", "priority": "critical", "section": "core"})
        self.assertEqual((status, row["status"]), (201, "open"))
        self.assertEqual(self.call("POST", "/api/findings", {"code": "X", "title": "t", "priority": "mega"})[0], 400)
        self.assertEqual(self.call("POST", "/api/findings", {"title": "bez kodu"})[0], 400)
        status, row = self.call("PATCH", f"/api/findings/{row['id']}", {"status": "fixed", "remaining": "nic"})
        self.assertEqual((status, row["status"], row["remaining"]), (200, "fixed", "nic"))
        self.assertEqual(self.call("PATCH", f"/api/findings/{row['id']}", {"code": "C-02"})[0], 400)
        self.assertEqual(len(self.call("GET", "/api/findings?status=fixed")[1]), 1)

    def test_test_results(self):
        status, row = self.generate("test-results", {"run": "baseline", "target": "relay pytest", "status": "pass"})
        self.assertEqual(status, 201)
        self.assertEqual(self.generate("test-results", {"run": "b", "target": "t", "status": "ok"})[0], 400)
        # Vysledky testu zapisuje jen generator; rucni zapis koordinatora ani uzivatele neprojde.
        self.assertEqual(self.call("POST", "/api/test-results", {"run": "b", "target": "t", "source": "rucne"})[0], 403)
        self.assertEqual(self.call("GET", "/api/summary")[1]["counts"]["test-results"], 1)

    def test_documents_listing(self):
        _status, listing = self.call("GET", "/api/documents")
        entries = {(d["root"], d["path"]): d["title"] for d in listing}
        self.assertEqual(entries[("docs", "index.md")], "Úvod")
        self.assertEqual(entries[("docs", "sub/detail.md")], "detail.md")
        self.assertEqual(entries[("single", "single.md")], "Jeden soubor")
        self.assertNotIn(("docs", "secret.txt"), entries)
        self.assertNotIn(("docs", ".hidden/x.md"), entries)

    def test_document_read_returns_raw_markdown(self):
        status, data = self.call("GET", "/api/documents/docs?path=index.md")
        self.assertEqual(status, 200)
        # HTML se nevykresluje na serveru; GUI text vklada pres textContent.
        self.assertIn("<script>alert(1)</script>", data["markdown"])

    def test_document_traversal_rejected(self):
        for path in (
            "/api/documents/docs?path=../outside.md",
            "/api/documents/docs?path=/etc/passwd",
            "/api/documents/docs?path=secret.txt",
            "/api/documents/docs?path=link.md",  # symlink ven z korene
            "/api/documents/nothing?path=index.md",
            "/api/documents/docs/extra?path=index.md",
        ):
            self.assertEqual(self.call("GET", path)[0], 404, path)

    def test_diagrams_listing_and_headers(self):
        _status, listing = self.call("GET", "/api/diagrams")
        self.assertEqual([d["path"] for d in listing], ["cmake/graf.svg"])
        status, headers, body = self.raw("/api/diagrams/file?path=cmake/graf.svg")
        self.assertEqual(status, 200)
        self.assertEqual(headers["Content-Type"], "image/svg+xml")
        self.assertIn("default-src 'none'", headers["Content-Security-Policy"])
        self.assertIn("sandbox", headers["Content-Security-Policy"])
        self.assertEqual(headers["X-Content-Type-Options"], "nosniff")
        self.assertTrue(body.startswith(b"<svg"))

    def test_diagrams_traversal_rejected(self):
        for path in (
            "/api/diagrams/file?path=../orchestrator.db",
            "/api/diagrams/file?path=notes.txt",
            "/api/diagrams/file",
            "/api/diagrams/cmake/graf.svg",
        ):
            self.assertEqual(self.raw(path)[0], 404, path)


    def test_modules_listing(self):
        status, data = self.call("GET", "/api/modules")
        self.assertEqual(status, 200)
        self.assertEqual(data["sources"], ["design", "code"])
        self.assertEqual(data["layers"], ["core", "app"])
        store = next(m for m in data["modules"] if m["id"] == "store")
        self.assertEqual(store["sources"]["design"]["methods"], 2)
        self.assertEqual(store["sources"]["code"]["types"], 1)
        relay = next(m for m in data["modules"] if m["id"] == "relay")
        self.assertEqual(relay["section"], "relay")  # id modulu = usek projektu
        self.assertIn("nothing", " ".join(data["warnings"]["design"]))

    def test_module_detail(self):
        status, data = self.call("GET", "/api/modules/store")
        self.assertEqual(status, 200)
        design = data["versions"]["design"]
        self.assertEqual(design["dependents"], ["relay"])
        self.assertEqual(design["types"][0]["methods"][1]["signature"], "void close()")
        self.assertEqual(design["types"][0]["invariants"], "otevřeno jen jednou")
        self.assertEqual(design["tests"][1]["name"], "store_crash")
        self.assertEqual(set(data["versions"]), {"design", "code"})
        self.assertEqual(self.call("GET", "/api/modules/neni")[0], 404)

    def test_html_document_only_raw_with_sandbox(self):
        _status, listing = self.call("GET", "/api/documents")
        entry = next(d for d in listing if d["path"] == "page.html")
        self.assertEqual((entry["kind"], entry["title"]), ("html", "Stránka"))
        status, headers, body = self.raw("/api/documents/docs/raw?path=page.html")
        self.assertEqual((status, headers["Content-Type"]), (200, "text/html; charset=utf-8"))
        self.assertIn("sandbox", headers["Content-Security-Policy"])
        self.assertIn("default-src 'none'", headers["Content-Security-Policy"])
        self.assertEqual(self.call("GET", "/api/documents/docs?path=page.html")[0], 404)
        self.assertEqual(self.raw("/api/documents/docs/raw?path=index.md")[0], 404)
        self.assertEqual(self.raw("/api/documents/docs/raw?path=../outside.md")[0], 404)

    def test_orchestrator_manual_documents_listed(self):
        """Prirucka portalu ma dva dokumenty (REST API a webGUI); koren "orchestrator" nabizi oba."""
        _status, listing = self.call("GET", "/api/documents")
        own = {d["path"]: d["title"] for d in listing if d["root"] == "orchestrator"}
        self.assertEqual(sorted(own), ["api.md", "web.md"])
        self.assertIn("REST API", own["api.md"])
        self.assertIn("webové rozhraní", own["web.md"])
        for name in own:
            status, document = self.call("GET", f"/api/documents/orchestrator?path={name}")
            self.assertEqual(status, 200)
            self.assertTrue(document["markdown"].startswith("# Orchestrátor"))
        self.assertEqual(self.call("GET", "/api/documents/orchestrator?path=../README.md")[0], 404)
        status, docs = self.call("GET", "/api/docs")
        self.assertEqual(status, 200)
        self.assertEqual([item["path"] for item in docs["documents"]], ["api.md", "web.md"])
        self.assertEqual(docs["markdown"], docs["documents"][0]["markdown"])
        self.assertIn("## Zdroje", docs["markdown"])
        self.assertIn("## Poznámky", docs["documents"][1]["markdown"])

    def test_mermaid_is_served_from_the_tool_folder(self):
        """Knihovna diagramu lezi u nastroje (static/vendor/mermaid), ne v 3rd-party knihovny."""
        source = Path(server.MERMAID_JS)
        self.assertEqual(source.parent, Path(server.STATIC_DIR) / "vendor" / "mermaid")
        self.assertTrue((source.parent / "LICENSE").is_file())
        status, headers, body = self.raw("/vendor/mermaid.min.js")
        self.assertEqual((status, headers["Content-Type"]), (200, "application/javascript; charset=utf-8"))
        self.assertEqual(len(body), source.stat().st_size)

    def test_architecture_per_section_files(self):
        folder = self.root / "data" / "architecture" / "design"
        folder.mkdir()
        (folder / "relay.json").write_text(json.dumps({"modules": [
            {"id": "relay-server", "layer": "app", "depends_on": ["store"]}]}), encoding="utf-8")
        (folder / "core.json").write_text(json.dumps({"modules": [
            {"id": "intruder", "layer": "core", "section": "relay"}]}), encoding="utf-8")
        (folder / "dup.json").write_text(json.dumps({"modules": [{"id": "store", "layer": "core"}]}), encoding="utf-8")
        _status, data = self.call("GET", "/api/modules")
        modules = {m["id"]: m for m in data["modules"]}
        self.assertEqual(modules["relay-server"]["section"], "relay")  # usek z jmena souboru
        self.assertNotIn("intruder", modules)  # cizi usek v souboru useku = chyba
        self.assertIn("patri do useku 'relay', ne 'core'", data["errors"]["design"])
        self.assertIn("uz je v", data["errors"]["design"])  # duplicitni modul se preskoci
        self.assertNotIn("'store'", " ".join(data["warnings"]["design"]))  # store z jineho souboru je znamy

    def test_module_id_fields(self):
        for resource, body in (("findings", {"code": "X-1", "title": "t"}), ("test-results", {"run": "r", "target": "t"}),
                               ("gates", {"gate": "lint", "scope": "module"})):
            status, row = self.generate(resource, dict(body, module_id="store"))
            self.assertEqual((status, row["module_id"]), (201, "store"), resource)
            self.assertEqual(len(self.call("GET", f"/api/{resource}?module_id=store")[1]), 1)
        self.assertEqual(self.generate("gates", {"gate": "x", "scope": "store"})[0], 400)

    def test_client_refuses_foreign_project(self):
        import subprocess
        client = str(Path(__file__).resolve().parent.parent / "client.py")
        base = dict({k: v for k, v in os.environ.items() if not k.startswith("ITHACA_ORCH_")},
                    ITHACA_ORCH_URL=self.url, ITHACA_ORCH_ACTOR="koordinator")
        foreign = subprocess.run([sys.executable, client, "post", "posts", "text=x"], capture_output=True, text=True,
                                 env=dict(base, ITHACA_ORCH_PROJECT="Jiný projekt"), timeout=20)
        self.assertNotEqual(foreign.returncode, 0)
        self.assertIn("zapis odmitnut", foreign.stderr)
        same = subprocess.run([sys.executable, client, "post", "posts", "text=x"], capture_output=True, text=True,
                              env=dict(base, ITHACA_ORCH_PROJECT="Testovací projekt"), timeout=20)
        self.assertEqual(same.returncode, 0, same.stderr)
        without = subprocess.run([sys.executable, client, "post", "posts", "text=y"], capture_output=True, text=True,
                                 env={k: v for k, v in base.items() if k != "ITHACA_ORCH_PROJECT"}, timeout=20)
        self.assertEqual(without.returncode, 0, without.stderr)
        # Bez jmena zapisujiciho server zapis odmitne: klient vypise odpoved 403 a skonci kodem 1.
        nameless = subprocess.run([sys.executable, client, "post", "posts", "text=z"], capture_output=True, text=True,
                                  env={k: v for k, v in base.items() if k != "ITHACA_ORCH_ACTOR"}, timeout=20)
        self.assertEqual(nameless.returncode, 1)
        self.assertIn("zapis bez jmena odmitnut", json.loads(nameless.stdout)["error"])
        # Klient to rekne sam jeste pred odpovedi serveru: promenna neni nastavena.
        self.assertIn("promenna ITHACA_ORCH_ACTOR neni nastavena", nameless.stderr.splitlines()[0])
        self.assertIn("CHYBA 403", nameless.stderr)
        self.assertEqual(len(self.call("GET", "/api/posts")[1]), 2)
        # Klient bez adresy i konfigurace nezkousi zadne porty a rekne, co nastavit.
        lost = subprocess.run([sys.executable, client, "summary"], capture_output=True, text=True, timeout=20,
                              env={k: v for k, v in base.items() if k != "ITHACA_ORCH_URL"})
        self.assertEqual(lost.returncode, 1)
        self.assertIn("ITHACA_ORCH_CONFIG", lost.stderr)

    def test_glossary(self):
        status, data = self.call("GET", "/api/glossary")
        self.assertEqual(status, 200)
        self.assertEqual([t["term"] for t in data["terms"]], ["Enkláva", "Klíč zařízení"])
        self.assertEqual(data["terms"][0]["see"], ["store", "Klíč zařízení"])
        self.assertEqual(data["terms"][0]["section"], "core")
        self.assertEqual(data["terms"][0]["definition"], "Oddělený proces s klíči.")
        (self.root / "glossary.md").unlink()
        status, data = self.call("GET", "/api/glossary")
        self.assertEqual((status, data["terms"]), (200, []))
        self.assertIn("nelze precist", data["warnings"][0])

    def test_features_derived_state(self):
        _status, data = self.call("GET", "/api/features")
        onboarding = data["features"][0]
        self.assertEqual(onboarding["cells"]["android"]["state"], "planned")
        self.assertEqual(onboarding["cells"]["ios"]["state"], "blocked")
        self.assertIn("rucni stav 'done' neni povolen", " ".join(data["warnings"]))
        self.generate("test-results", {"run": "r1", "target": "onb", "status": "pass", "feature_id": "APCHAT-ONB-01",
                                       "platform": "android", "source": "junit.xml @ t"})
        _status, data = self.call("GET", "/api/features")
        cell = data["features"][0]["cells"]["android"]
        self.assertEqual(cell["state"], "done")
        self.assertIn("junit.xml @ t", cell["sources"][0])
        # ios=later u APCHAT-ONB-02 se do procenta v1.0 nepocita (2 + 1 bunky, 1 hotova).
        self.assertEqual(data["features"][2]["cells"]["ios"]["state"], "later")
        self.assertEqual(data["summary"]["apchat"]["v1.0"], {"cells": 3, "done": 1, "percent": 33})
        self.generate("gates", {"gate": "acceptance", "status": "pass", "feature_id": "APCHAT-ONB-01"})
        # Obrazovka funkce (screens.md) jeste nema shodu s mockupem -> nejvys done.
        self.assertEqual(self.call("GET", "/api/features")[1]["features"][0]["cells"]["android"]["state"], "done")
        self.generate("test-results", {"run": "r2", "target": "onb", "status": "fail", "feature_id": "APCHAT-ONB-01"})
        cells = self.call("GET", "/api/features")[1]["features"][0]["cells"]
        self.assertEqual((cells["android"]["state"], cells["ios"]["state"]), ("failing", "failing"))

    def test_mockups_copied_and_served_sandboxed(self):
        self.assertEqual(self.call("GET", "/api/mockups")[1]["mockups"][0]["copied"], False)
        index = mockups.copy_mockups(self.project_config["mockups"], self.root / "data")
        self.assertEqual(sorted(index["variants"]["v2"]["files"]), ["app.html", "tokens.css"])
        self.assertNotIn(mockups.SHIM_MARK, (self.root / "mock" / "v2" / "app.html").read_text(encoding="utf-8"))
        _status, data = self.call("GET", "/api/mockups")
        self.assertEqual([(m["variant"], m["binding"], m["copied"]) for m in data["mockups"]], [("v2", True, True), ("v1", False, True)])
        self.assertEqual(self.call("GET", "/api/meta")[1]["project"]["mockup_sections"], ["relay"])
        # Predchozi revize: v meta (stitek ve fronte) i v seznamu mockupu.
        self.assertEqual(self.call("GET", "/api/meta")[1]["project"]["mockup_previous"],
                         [{"section": "relay", "variant": "v2", "page": "app.html", "previous": "v1"}])
        self.assertEqual([m["previous"] for m in data["mockups"]], ["v1", ""])
        status, headers, body = self.raw("/api/mockups/v2/app.html")
        self.assertEqual(status, 200)
        csp = headers["Content-Security-Policy"]
        self.assertIn("sandbox allow-scripts", csp)
        self.assertIn("connect-src 'none'", csp)
        self.assertNotIn("allow-same-origin", csp)
        # Firefox: v sandboxu bez allow-same-origin 'self' neplati -> explicitni puvod serveru.
        self.assertNotIn("'self'", csp)
        self.assertIn("style-src " + self.url + " 'unsafe-inline'", csp)
        self.assertIn("img-src " + self.url + " data:", csp)
        # Firefox: styl/skript z mockupu v sandboxu prijde s "Origin: null" - jen GET kopii mockupu.
        def with_null_origin(method, path):
            request = urllib.request.Request(self.url + path, method=method, headers={"Origin": "null"},
                                             data=b"{}" if method == "POST" else None)
            try:
                with urllib.request.urlopen(request, timeout=5) as response:
                    return response.status
            except urllib.error.HTTPError as exc:
                with exc:
                    return exc.code
        self.assertEqual(with_null_origin("GET", "/api/mockups/v2/tokens.css"), 200)
        self.assertEqual(with_null_origin("GET", "/api/meta"), 403)
        self.assertEqual(with_null_origin("POST", "/api/mockups/v2/tokens.css"), 403)
        text = body.decode("utf-8")
        self.assertLess(text.index(mockups.SHIM_MARK), text.index("localStorage.getItem('x')"))
        self.assertEqual(self.raw("/api/mockups/v2/tokens.css")[1]["Content-Type"], "text/css; charset=utf-8")
        for path in ("/api/mockups/v2/notes.txt", "/api/mockups/v2/..%2F..%2Forchestrator.db", "/api/mockups/v3/app.html"):
            self.assertEqual(self.raw(path)[0], 404, path)
        # Opakovana kopie nevlozi skript dvakrat.
        mockups.copy_mockups(self.project_config["mockups"], self.root / "data")
        self.assertEqual(self.raw("/api/mockups/v2/app.html")[2].decode("utf-8").count('id="' + mockups.SHIM_MARK), 1)

    def test_mockup_feedback_rows(self):
        items = [{"id": 1, "page": "app.html", "view": "Chaty", "mode": "Mobil", "theme": "Tmavý", "text": "větší", "status": "done"},
                 {"id": 2, "page": "jine.html", "text": "x"}, {"id": 3, "page": "app.html", "text": " "}]
        rows = mockups.feedback_rows(items, self.project_config["mockups"], "main")
        self.assertEqual([(r["section"], r["decision"]) for r in rows], [("relay", "accepted"), ("main", "pending")])
        self.assertEqual(rows[0]["target"], "v2/app.html#Chaty")
        self.assertTrue(rows[0]["title"].startswith("[mockup 1]"))
        feedback_file = self.root / "feedback.json"
        feedback_file.write_text(json.dumps(items), encoding="utf-8")
        self.assertEqual(mockups.import_feedback(self.url, feedback_file, self.project_config), (2, 0))
        self.assertEqual(mockups.import_feedback(self.url, feedback_file, self.project_config), (0, 2))

    def test_screens_review_and_feature_cap(self):
        png = self.root / "shot.png"
        png.write_bytes(b"\x89PNG\r\n\x1a\n" + b"0" * 20)
        _status, data = self.call("GET", "/api/screens")
        self.assertEqual(data["screens"][0]["cells"]["android"]["state"], "missing")
        with self.assertRaises(screens.ScreensError):
            screens.store_screenshot(self.root / "data", "APCHAT-SCR-CHATS", "android", self.root / "features.md", "x")
        screens.store_screenshot(self.root / "data", "APCHAT-SCR-CHATS", "android", png, "emulator Pixel 8")
        cell = self.call("GET", "/api/screens")[1]["screens"][0]["cells"]["android"]
        self.assertEqual((cell["state"], cell["screenshot"]["source"]), ("pending", "emulator Pixel 8"))
        status, headers, _body = self.raw("/api/screens/APCHAT-SCR-CHATS/android/image")
        self.assertEqual((status, headers["Content-Type"]), (200, "image/png"))
        self.assertEqual(self.raw("/api/screens/APCHAT-SCR-CHATS/ios/image")[0], 404)
        self.assertEqual(self.raw("/api/screens/..%2F..%2Fx/android/image")[0], 404)
        # Revize: neznama obrazovka/platforma a odchylka bez popisu se odmitnou.
        def review(body, actor=REVIEWER):
            return self.call("POST", "/api/screen-reviews", body, actor=actor)
        self.assertEqual(review({"screen_id": "NE", "platform": "android", "verdict": "match"})[0], 400)
        self.assertEqual(review({"screen_id": "APCHAT-SCR-CHATS", "platform": "cli", "verdict": "match"})[0], 400)
        self.assertEqual(review({"screen_id": "APCHAT-SCR-CHATS", "platform": "android", "verdict": "deviation"})[0], 400)
        # Verdikt zapisuje revizor (nebo koordinator); agent useku ne a cizi jmeno revizora neprojde.
        deviation = {"screen_id": "APCHAT-SCR-CHATS", "platform": "android", "verdict": "deviation", "text": "jiné písmo"}
        self.assertEqual(review(deviation, actor="agent-core")[0], 403)
        self.assertEqual(review(dict(deviation, reviewer="nekdo-jiny"))[0], 403)
        # Revize s chybnym telem se odmitne cela: nezustane po ni nalez a dalsi revize projde.
        self.assertEqual(review(dict(deviation, nezname=1))[0], 400)
        self.assertEqual(review(dict(deviation, text=5))[0], 400)
        self.assertEqual(self.call("GET", "/api/findings")[1], [])
        self.assertEqual(self.call("GET", "/api/screen-reviews")[1], [])
        status, review_row = review(deviation)
        self.assertEqual((status, review_row["section"], review_row["reviewer"]), (201, "relay", REVIEWER))
        # Nalez zalozil server sam (vnitrni zapis): autor neni zapisujici a pravidlo autorstvi se na nej nevztahuje.
        finding = self.call("GET", f"/api/findings/{review_row['finding_id']}")[1]
        self.assertEqual((finding["section"], finding["module_id"], finding["code"], finding["author"]),
                         ("relay", "store", "GUI-APCHAT-SCR-CHATS-android-1", "gui-conformance"))
        self.assertEqual(self.call("GET", "/api/screens")[1]["screens"][0]["cells"]["android"]["state"], "deviation")
        # Funkce s testy a branami by byla verified, ale obrazovka nema shodu -> done.
        self.generate("test-results", {"run": "r", "target": "onb", "status": "pass", "feature_id": "APCHAT-ONB-01"})
        self.generate("gates", {"gate": "acceptance", "status": "pass", "feature_id": "APCHAT-ONB-01"})
        cell = self.call("GET", "/api/features")[1]["features"][0]["cells"]["android"]
        self.assertEqual(cell["state"], "done")
        self.assertIn("GUI bez shody s mockupem: APCHAT-SCR-CHATS", cell["sources"])
        status, match = review({"screen_id": "APCHAT-SCR-CHATS", "platform": "android", "verdict": "match"}, actor="koordinator")
        self.assertEqual((status, match["reviewer"]), (201, "koordinator"))
        self.assertEqual(self.call("GET", "/api/features")[1]["features"][0]["cells"]["android"]["state"], "verified")
        self.assertEqual(self.call("PATCH", f"/api/screen-reviews/{review_row['id']}", {"verdict": "match"}, actor=REVIEWER)[0], 400)
        # Dalsi odchylka dostane dalsi volny kod, i kdyz nalez s ocekavanym poradim uz existuje.
        self.assertEqual(self.call("POST", "/api/findings", {"code": "GUI-APCHAT-SCR-CHATS-android-3", "title": "rucne"})[0], 201)
        status, again = review(deviation)
        self.assertEqual(status, 201)
        self.assertEqual(self.call("GET", f"/api/findings/{again['finding_id']}")[1]["code"], "GUI-APCHAT-SCR-CHATS-android-4")

    def test_notes_links_and_posts(self):
        status, link = self.call("POST", "/api/links", {"title": "Firebase", "url": "https://console.firebase.google.com"}, actor="user")
        self.assertEqual((status, link["status"], link["section"]), (201, "active", "main"))
        self.assertEqual(self.call("PATCH", f"/api/links/{link['id']}", {"status": "done"})[1]["status"], "done")
        self.assertEqual(self.call("PATCH", f"/api/links/{link['id']}", {"status": "smazano"})[0], 400)
        self.assertEqual(self.call("PATCH", f"/api/links/{link['id']}", {"text": "nový text"})[1]["text"], "nový text")
        self.assertEqual(link["author"], "user")
        status, note = self.call("POST", "/api/posts", {"kind": "note", "text": "<b>bez html</b>", "section": "core"}, actor="user")
        self.assertEqual((status, note["status"], note["author"]), (201, "new", "user"))
        # Poznamky uzivatele agent nemeni.
        self.assertEqual(self.call("PATCH", f"/api/posts/{note['id']}", {"status": "done"}, actor="agent-core")[0], 403)
        self.assertEqual(self.call("PATCH", f"/api/posts/{note['id']}", {"status": "done"})[1]["status"], "done")
        self.assertEqual(len(self.call("GET", "/api/posts?kind=note")[1]), 1)
        self.assertIn("status", self.call("GET", "/api/meta")[1]["resources"]["links"]["patch"])
        # Pripnuti 0/1 u odkazu i poznamky.
        self.assertEqual((note["pinned"], link["pinned"]), (0, 0))
        self.assertEqual(self.call("PATCH", f"/api/posts/{note['id']}", {"pinned": 1})[1]["pinned"], 1)
        self.assertEqual(self.call("PATCH", f"/api/links/{link['id']}", {"pinned": 1})[1]["pinned"], 1)
        status, error = self.call("PATCH", f"/api/links/{link['id']}", {"pinned": 2})
        self.assertEqual(status, 400)
        self.assertIn("0, 1", error["error"])

    def test_reference_validation(self):
        status, error = self.call("POST", "/api/findings", {"code": "V-1", "title": "t", "module_id": "neexistuje"})
        self.assertEqual(status, 400)
        self.assertIn("module_id 'neexistuje' neni v architekture", error["error"])
        self.assertEqual(self.call("POST", "/api/findings", {"code": "V-2", "title": "t", "module_id": "store"})[0], 201)
        status, error = self.generate("test-results", {"run": "r", "target": "t", "feature_id": "NENI-01"})
        self.assertEqual(status, 400)
        self.assertIn("feature_id 'NENI-01' neni v katalogu", error["error"])
        self.assertEqual(self.generate("test-results", {"run": "r", "target": "t", "feature_id": "APCHAT-ONB-01"})[0], 201)
        _status, row = self.generate("gates", {"gate": "g"})
        self.assertEqual(self.call("PATCH", f"/api/gates/{row['id']}", {"module_id": "neni"}, actor=GENERATOR)[0], 400)

    def test_foreign_section_is_refused_without_journal_warning(self):
        def post(actor, body):
            return self.call("POST", "/api/backlog", body, actor=actor)[0]
        self.assertEqual(post("agent-core", {"title": "do ciziho", "section": "main"}), 403)
        self.assertEqual(post("agent-core", {"title": "do useku bez vlastnika", "section": "relay"}), 403)
        self.assertEqual(post("agent-core", {"title": "do sveho", "section": "core"}), 201)
        self.assertEqual(post("koordinator", {"title": "koordinator smi", "section": "core"}), 201)
        self.assertEqual(post("generator-x", {"title": "nezname jmeno", "section": "core"}), 403)
        self.assertEqual([row["title"] for row in self.call("GET", "/api/backlog?order=asc")[1]], ["do sveho", "koordinator smi"])
        self.assertEqual(self.call("GET", "/api/journal")[1], [])  # zadne varovani pod jmenem orchestrator

    def test_gui_design(self):
        _status, meta = self.call("GET", "/api/meta")
        self.assertTrue(meta["project"]["gui"])
        self.assertEqual(meta["project"]["gui_applications"], [{"id": "apchat", "section": "relay"}])
        _status, data = self.call("GET", "/api/gui")
        self.assertEqual(data["warnings"], [])
        shared = data["documents"][0]
        self.assertEqual((shared["title"], shared["exists"]), ("Základ", True))
        self.assertIn("| accent |", shared["markdown"])
        app = data["applications"][0]
        self.assertEqual((app["id"], app["section"], app["mockup"]), ("apchat", "relay", "v2/app.html"))
        # Chybejici dokument = pripravuje se, ne chyba.
        self.assertEqual((app["documents"][0]["exists"], app["documents"][0]["markdown"]), (False, ""))
        self.assertEqual(app["design"], {"tokens": False, "source": "", "fonts": {}})
        self.assertEqual(self.raw("/api/gui/apchat/tokens")[0], 404)

    def test_gui_design_tokens_showcase(self):
        (self.root / "mock" / "v2" / "design-tokens.css").write_text(DESIGN_TOKENS_CSS, encoding="utf-8")
        mockups.copy_mockups(self.project_config["mockups"], self.root / "data")
        design = self.call("GET", "/api/gui")[1]["applications"][0]["design"]
        self.assertEqual(design["source"], "v2/design-tokens.css")
        self.assertEqual(design["fonts"]["mono"], '"SF Mono", monospace')
        status, headers, body = self.raw("/api/gui/apchat/tokens")
        self.assertEqual(status, 200)
        csp = headers["Content-Security-Policy"]
        self.assertIn("sandbox allow-scripts", csp)
        self.assertIn("connect-src 'none'", csp)
        self.assertNotIn("allow-same-origin", csp)
        text = body.decode("utf-8")
        # CSS i skripty vlozene; vlozeny text neukonci svuj element.
        self.assertIn("--accent: #B8643B", text)
        self.assertIn("ColorChips", text)
        self.assertIn("DesignShowcase", text)
        self.assertNotIn("</style><b>", text)
        data = json.loads(re.search(r'<script id="ds-data" type="application/json">(.*?)</script>', text, re.S).group(1))
        self.assertEqual(data["themes"], ["dark", "light"])
        self.assertEqual(data["palettes"], ["nocturno"])
        self.assertIn("nm-btn-primary", data["components"])
        self.assertEqual(data["font_sizes"], [13.0])
        for path in ("/api/gui/neni/tokens", "/api/gui/apchat/jine", "/api/gui/apchat"):
            self.assertEqual(self.raw(path)[0], 404, path)

    def test_pages(self):
        _status, meta = self.call("GET", "/api/meta")
        self.assertEqual(meta["project"]["pages"], [{"key": "haiku", "label": "Haiku review"},
                                                    {"key": "audit", "label": "Audit"}])
        self.call("POST", "/api/journal", {"agent": "a", "section": "core", "task": "haiku-doc:x", "text": "verdikt"})
        self.call("POST", "/api/journal", {"agent": "a", "section": "core", "task": "jine", "text": "nic"})
        _status, data = self.call("GET", "/api/pages/haiku")
        self.assertIn("H1 až H6", data["markdown"])
        self.assertEqual([r["task"] for r in data["journal"]], ["haiku-doc:x"])
        self.assertFalse(data["findings_view"])
        self.assertEqual(data["findings"], [])   # bez findings: true se nalezy nectou
        self.assertEqual(self.raw("/api/pages/neni")[0], 404)
        with self.assertRaises(project.ProjectError):
            project._pages([{"key": "Spatne", "label": "x", "path": "a.md"}], self.root)
        with self.assertRaises(project.ProjectError):
            project._pages([{"key": "a", "label": "x", "path": "a.md", "findings": "ano"}], self.root)

    def test_page_with_findings(self):
        # Stranka s findings: true vrati nalezy se source == klic nebo s kodem s prefixem (velkymi pismeny).
        for body in ({"code": "X-1", "title": "zdroj", "source": "audit"},
                     {"code": "audit-2", "title": "kod malymi", "source": "jiny"},
                     {"code": "AUDIT-3", "title": "kod", "source": ""},
                     {"code": "HAIKU-4", "title": "cizi", "source": "haiku"}):
            self.assertEqual(self.call("POST", "/api/findings", dict(body, section="core"))[0], 201)
        _status, data = self.call("GET", "/api/pages/audit")
        self.assertTrue(data["findings_view"])
        self.assertEqual([r["title"] for r in data["findings"]], ["zdroj", "kod malymi", "kod"])
        self.assertIn("H1 až H6", data["markdown"])
        with self.assertRaises(project.ProjectError):
            project._pages([{"key": "a", "label": "x"}], self.root)

    def test_rules(self):
        _status, data = self.call("GET", "/api/rules")
        self.assertIn("## 6. Poznatky", data["markdown"])
        # Poznatky ze samostatneho souboru (lessons); bez nej z tabulky v pravidlech.
        self.assertEqual([(l["id"], l["lesson"]) for l in data["lessons"]], [("P-01", "samostatný")])
        self.assertTrue(data["lessons_path"].endswith("poznatky.md"))
        self.assertEqual([l["lesson"] for l in rules.lessons(RULES_TEXT)], ["první", "druhý", "třetí", "čtvrtý"])
        self.assertEqual(self.call("POST", "/api/feedback", {"title": "nový poznatek", "target_kind": "lesson"})[0], 201)

    @unittest.skipUnless(shutil.which("dot"), "graphviz dot neni k dispozici")
    def test_sails_generated(self):
        self.assertEqual(self.call("GET", "/api/sails")[1]["segments"], [])
        index = sails.build(self.project_config, self.root / "data", shutil.which("dot"))
        names = [s["name"] for s in index["segments"]]
        self.assertEqual(names[0], "00-prehled")
        self.assertIn("core", names)
        svg = (self.root / "data" / "diagrams" / "sails" / "00-prehled.svg").read_text(encoding="utf-8")
        self.assertIn("Legenda", svg)
        self.assertIn("závisí na →", svg)
        _status, data = self.call("GET", "/api/sails")
        self.assertEqual(data["source"], "code")
        self.assertIn("sails/00-prehled.svg", [d["path"] for d in self.call("GET", "/api/diagrams")[1]])

    def test_broken_architecture_reported(self):
        (self.root / "data" / "architecture" / "code.json").write_text("{neni json", encoding="utf-8")
        status, data = self.call("GET", "/api/modules")
        self.assertEqual(status, 200)
        self.assertIn("code", data["errors"])
        self.assertEqual(data["sources"], ["design"])


    def test_progress_field(self):
        status, row = self.call("POST", "/api/streams", {"title": "Faze 1", "progress": 40})
        self.assertEqual((status, row["progress"]), (201, 40))
        self.assertEqual(self.call("PATCH", f"/api/streams/{row['id']}", {"progress": 90})[1]["progress"], 90)

    def call_as(self, actor, method, path, body):
        return self.call(method, path, body, actor=actor)

    def test_coordinator_only_changes(self):
        status, contract = self.call_as("agent-core", "POST", "/api/contracts", {"title": "IStore", "module_id": "store", "section": "core"})
        self.assertEqual((status, contract["status"], contract["author"]), (201, "draft", "agent-core"))
        self.assertEqual(self.call_as("agent-core", "POST", "/api/contracts", {"title": "X", "section": "core", "status": "frozen"})[0], 403)
        self.assertEqual(self.call_as("agent-core", "PATCH", f"/api/contracts/{contract['id']}", {"status": "frozen"})[0], 403)
        self.assertEqual(self.call_as("koordinator", "PATCH", f"/api/contracts/{contract['id']}", {"status": "frozen"})[0], 200)
        self.assertEqual(self.call_as("agent-core", "PATCH", f"/api/contracts/{contract['id']}", {"status": "change_requested"})[0], 200)
        status, item = self.call_as("agent-core", "POST", "/api/feedback", {"title": "Rozdělit Store", "target_kind": "module",
                                                                            "target": "store", "section": "core"})
        self.assertEqual((status, item["decision"]), (201, "pending"))
        self.assertEqual(self.call_as("agent-core", "PATCH", f"/api/feedback/{item['id']}", {"decision": "accepted"})[0], 403)
        status, item = self.call_as("user", "PATCH", f"/api/feedback/{item['id']}", {"decision": "deferred", "reason": "po M1"})
        self.assertEqual((status, item["decision"], item["reason"]), (200, "deferred", "po M1"))

    def test_gates_and_checks(self):
        self.assertEqual(self.generate("gates", {"gate": "G1", "status": "pass", "source": "a.xml @ t"})[0], 201)
        self.assertEqual(self.generate("gates", {"gate": "G1", "status": "green"})[0], 400)
        self.assertEqual(self.call("POST", "/api/gates", {"gate": "G1", "status": "pass", "source": "rucne"}, actor="user")[0], 403)
        status, check = self.call("POST", "/api/checks", {"module_id": "store", "title": "Klíče jen v enklávě"})
        self.assertEqual((status, check["status"]), (201, "open"))
        status, check = self.call("PATCH", f"/api/checks/{check['id']}", {"status": "ok"}, actor=REVIEWER)
        self.assertEqual((check["status"], check["reviewer"]), ("ok", REVIEWER))

    def test_repository_scan(self):
        status, data = self.call("GET", "/api/repository")
        self.assertEqual((status, data["plan_source"]), (200, "design"))
        rows = {d["path"]: d for d in data["directories"]}
        self.assertEqual(rows["src/store"]["status"], "ok")
        self.assertEqual(rows["src/store"]["module_id"], "store")
        self.assertEqual(rows["src"]["files"], 1)
        self.assertEqual(rows["src"]["languages"], {"C++": 1})
        self.assertEqual(rows["docs"]["status"], "missing")
        self.assertEqual(rows["extra"]["status"], "unexpected")
        self.assertNotIn("build", rows)
        self.assertNotIn("build/x", rows)

    def test_library_usage(self):
        self.assertEqual(self.call("GET", "/api/library")[1]["generated_at"], "")
        result = library_usage.scan(self.root / "lib", self.root / "repo", self.root / "data")
        self.assertEqual(result["components"]["crypto"]["layer"], "L1")
        usage = result["modules"]["store"]
        self.assertEqual(usage["components"]["crypto"]["ithaca/crypto/aead.h"], ["Aead", "Aead::seal", "seal"])
        self.assertEqual(usage["depends_mismatch"], [{"file": "src/store/store.cpp", "missing": ["crypto"], "extra": []}])
        self.assertEqual(result["reverse"]["crypto"], {"store": ["ithaca/crypto/aead.h"]})
        (self.root / "data" / "library-usage.json").write_text(json.dumps(result), encoding="utf-8")
        self.assertIn("store", self.call("GET", "/api/library")[1]["modules"])


class FeaturesParseTest(unittest.TestCase):
    def test_parse(self):
        items, warnings = features.parse(FEATURES_TEXT)
        self.assertEqual([f["id"] for f in items], ["APCHAT-ONB-01", "APSSH-TERM-01", "APCHAT-ONB-02"])
        self.assertEqual(items[2]["manual"], {"ios": "later"})
        first = items[0]
        self.assertEqual((first["application"], first["area"], first["version"]), ("apchat", "onboarding", "v1.0"))
        self.assertEqual(first["platforms"], ["android", "ios"])
        self.assertEqual(first["manual"], {"ios": "blocked"})
        self.assertEqual(first["criterion"], "Zařízení je registrované.")
        self.assertEqual(first["description"], "Uživatel si zaregistruje první zařízení.")
        self.assertEqual(items[1]["manual"], {})
        self.assertEqual(len(warnings), 1)


class ScreensParseTest(unittest.TestCase):
    def test_parse(self):
        items, warnings = screens.parse(SCREENS_TEXT + "\n## X-1 · Bez údajů\n")
        self.assertEqual(items[0]["platforms"], ["android", "ios"])
        self.assertEqual((items[0]["section"], items[0]["mockup"], items[0]["mode"]), ("relay", "v2/app.html", "mobil"))
        self.assertEqual(len(warnings), 3)

    def test_inject_shim(self):
        self.assertTrue(mockups.inject_shim("<p>bez hlavicky</p>").startswith("<script"))
        text = mockups.inject_shim('<html><head lang="cs"><script>a()</script>')
        self.assertLess(text.index(mockups.SHIM_MARK), text.index("a()"))


class DesignTokensParseTest(unittest.TestCase):
    def test_parse(self):
        info = designtokens.parse(DESIGN_TOKENS_CSS)
        self.assertEqual(info["fonts"], {"sans": "-apple-system, sans-serif", "mono": '"SF Mono", monospace'})
        self.assertIn("--bubble-out-bg", info["variables"])
        self.assertNotIn("--zakomentovano", info["variables"])
        self.assertEqual(designtokens.safe_inline("a</STYLE>b", "style"), "a<\\/STYLE>b")


class GuiConfigTest(unittest.TestCase):
    def test_invalid_gui_rejected(self):
        with tempfile.TemporaryDirectory() as folder:
            config = Path(folder) / "project.json"
            base = {"title": "T", "sections": ["main", "app"], "default_section": "main"}
            for gui in ({"applications": [{"id": "x", "section": "neni"}]}, {"applications": [{"id": "x", "section": "app", "mockup": "bez-lomitka"}]},
                        {"neznamy": 1}, {"documents": [{"title": "t"}]}):
                config.write_text(json.dumps(dict(base, gui=gui)), encoding="utf-8")
                with self.assertRaises(project.ProjectError, msg=str(gui)):
                    project.load_project(config)
            config.write_text(json.dumps(base), encoding="utf-8")
            self.assertIsNone(project.load_project(config)["gui"])

    def test_shim_opens_view(self):
        self.assertIn("ithaca-mockup-open", mockups.SHIM)

    def test_mockup_previous_validated(self):
        with tempfile.TemporaryDirectory() as folder:
            config = Path(folder) / "project.json"
            base = {"title": "T", "sections": ["main", "app"], "default_section": "main"}
            item = {"section": "app", "variant": "r2", "file": "a.html", "binding": True}
            for previous in ("r2", "../x", 5):
                config.write_text(json.dumps(dict(base, mockups=[dict(item, previous=previous)])), encoding="utf-8")
                with self.assertRaises(project.ProjectError, msg=str(previous)):
                    project.load_project(config)
            config.write_text(json.dumps(dict(base, mockups=[item])), encoding="utf-8")
            self.assertEqual(project.load_project(config)["mockups"][0]["previous"], "")

    def test_mockup_csp_origin(self):
        # Puvod z hlavicky Host jen pro lokalni jmeno s portem serveru, jinak bind adresa.
        self.assertEqual(mockups.server_origin("localhost:7278", "127.0.0.1", 7278), "http://localhost:7278")
        self.assertEqual(mockups.server_origin("[::1]:7278", "127.0.0.1", 7278), "http://[::1]:7278")
        self.assertEqual(mockups.server_origin("evil.example:7278", "127.0.0.1", 7278), "http://127.0.0.1:7278")
        self.assertEqual(mockups.server_origin("localhost:9999", "127.0.0.1", 7278), "http://127.0.0.1:7278")
        self.assertEqual(mockups.server_origin(None, "0.0.0.0", 7278), "http://127.0.0.1:7278")
        csp = mockups.mockup_csp("http://127.0.0.1:7278")
        self.assertIn("script-src http://127.0.0.1:7278 'unsafe-inline'", csp)
        self.assertIn("connect-src 'none'", csp)
        self.assertTrue(csp.endswith("sandbox allow-scripts"))
        self.assertEqual(mockups.mockup_csp(""), mockups.MOCKUP_CSP)


class ServerCommandLineTest(unittest.TestCase):
    """Proces serveru (pousti ho spoustec): bez projektu, datove slozky a portu se nespusti."""

    def test_server_command_line_needs_project_data_dir_and_port(self):
        import subprocess
        script = str(Path(__file__).resolve().parent.parent / "server.py")
        with tempfile.TemporaryDirectory() as folder:
            config = Path(folder) / "project.json"
            config.write_text(json.dumps({"title": "T", "sections": ["main"], "default_section": "main"}), encoding="utf-8")
            for arguments, fragment in (([], "--project"), (["--project", str(config)], "--data-dir"),
                                        (["--project", str(config), "--data-dir", folder], "chybi port"),
                                        (["--project", str(Path(folder) / "neni.json"), "--data-dir", folder], "nelze precist")):
                result = subprocess.run([sys.executable, script, *arguments], capture_output=True, text=True, timeout=30)
                self.assertEqual(result.returncode, 2, arguments)
                self.assertIn(fragment, result.stderr)
            self.assertFalse((Path(folder) / "orchestrator.db").exists())


class SailsLogicTest(unittest.TestCase):
    def test_transitive_reduction(self):
        edges = [("a", "b"), ("b", "c"), ("a", "c"), ("a", "d")]
        self.assertEqual(sails.transitive_reduction(edges), [("a", "b"), ("a", "d"), ("b", "c")])
        self.assertIn(("a", "c"), sails.transitive_reduction(edges, keep=frozenset({("a", "c")})))

    def test_cycles(self):
        graph = {"a": {"b"}, "b": {"c"}, "c": {"a"}, "d": {"a"}}
        self.assertEqual(sails.cycles(graph), [["a", "b", "c"]])
        self.assertEqual(sails.cycles({"a": {"b"}}), [])

    def test_lessons_by_header(self):
        text = "# Poznatky\n\n| ID | Datum | Poznatek | Důsledek |\n|---|---|---|---|\n| P-01 | 2026-12-20 | x | y |\n"
        self.assertEqual(rules.lessons(text), [{"id": "P-01", "date": "2026-12-20", "lesson": "x", "consequence": "y"}])
        bold = "## Poznatky\n| Datum | Poznatek | Důsledek |\n|---|---|---|\n| d | **P-02** text | z |\n"
        self.assertEqual(rules.lessons(bold)[0]["id"], "P-02")

    def test_feature_ends_at_other_heading(self):
        text = "## APCHAT-ONB-01 · A\nAplikace: apchat\nVerze: v1.0\nPlatformy: android\nPopis.\n\n## Otevřené otázky\nNepatří k funkci.\n## Legenda - moduly\nTaky ne.\n"
        items, _warnings = features.parse(text)
        self.assertEqual([f["id"] for f in items], ["APCHAT-ONB-01"])
        self.assertEqual(items[0]["description"], "Popis.")
        shots, _warnings = screens.parse("## A-1 · S\nÚsek: x\nPoznámka.\n## Další sekce\nne\n")
        self.assertEqual(shots[0]["note"], "Poznámka.")

    def test_rules_lessons(self):
        self.assertEqual(len(rules.lessons(RULES_TEXT)), 4)
        self.assertEqual(rules.lessons("# Úvod\n| a | b |\n|---|---|\n| 1 | 2 |\n"), [])


class GlossaryParseTest(unittest.TestCase):
    def test_parse(self):
        terms, warnings = glossary.parse("úvod\n## A\ntext\nUsek: x\n## B\n## a\nZnovu.\n")
        self.assertEqual([(t["term"], t["section"]) for t in terms], [("A", "x"), ("B", ""), ("a", "")])
        self.assertIn("pojem 'B' nema definici", warnings)
        self.assertIn("pojem 'a' je ve slovnicku vickrat", warnings)


class ArchitectureParseTest(unittest.TestCase):
    def test_invalid(self):
        for raw in (
            [],
            {"modules": [{"layer": "core"}]},
            {"modules": [{"id": "a", "layer": "x"}, {"id": "a", "layer": "x"}]},
            {"modules": [{"id": "a b", "layer": "x"}]},
            {"modules": [{"id": "a", "layer": "x", "depends_on": "b"}]},
            {"modules": [{"id": "a", "layer": "x", "types": [{"name": "T", "methods": [{"purpose": "bez signatury"}]}]}]},
            {"modules": [], "repo_tree": [{"path": "../ven"}]},
            {"modules": [], "repo_tree": "src"},
        ):
            with self.assertRaises(architecture.ArchitectureError, msg=json.dumps(raw)):
                architecture.parse(raw)

    def test_layers_order_from_modules(self):
        data = architecture.parse({"modules": [{"id": "b", "layer": "app"}, {"id": "a", "layer": "core"}]})
        self.assertEqual(data["layers"], ["app", "core"])


class LoadProjectTest(unittest.TestCase):
    def write(self, folder, config):
        target = Path(folder) / "project.json"
        target.write_text(json.dumps(config), encoding="utf-8")
        return target

    def test_invalid_configs(self):
        with tempfile.TemporaryDirectory() as folder:
            bad = [
                {"sections": ["general"]},
                {"title": "t", "sections": []},
                {"title": "t", "sections": ["core"]},
                {"title": "t", "sections": ["general", "Velka"]},
                {"title": "t", "sections": ["general"], "port": "7280"},
                {"title": "t", "sections": ["general"], "bogus": 1},
                {"title": "t", "sections": ["general"], "document_roots": ["docs"]},
                {"title": "t", "sections": ["main"], "default_section": "general"},
                {"title": "t", "sections": ["general"], "owners": {"jinde": "x"}},
            ]
            for config in bad:
                with self.assertRaises(project.ProjectError, msg=json.dumps(config)):
                    project.load_project(self.write(folder, config))
            with self.assertRaises(project.ProjectError):
                project.load_project(Path(folder) / "neni.json")

    def test_relative_paths(self):
        with tempfile.TemporaryDirectory() as folder:
            config = project.load_project(self.write(folder, {
                "title": "t", "sections": ["general"], "document_roots": {"docs": "docs"},
            }))
            self.assertEqual(config["document_roots"]["docs"], (Path(folder) / "docs").resolve())
            self.assertEqual(config["port"], 0)


if __name__ == "__main__":
    unittest.main()
