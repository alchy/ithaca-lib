"""Testy projektove konfigurace: vychozi chovani beze zmeny, useky, nalezy, testy, dokumentace a plachty.

@component orchestrator/tests
@purpose Testy projektove konfigurace orchestratoru (project.json).
@depends orchestrator
"""

import json
import os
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
import library_usage  # noqa: E402
import project  # noqa: E402
import server  # noqa: E402

DEFAULT_RESOURCES = ["journal", "posts", "backlog", "api-items", "decisions", "links", "previews", "streams"]


class ServerCase(unittest.TestCase):
    """Server na volnem portu; podtrida nastavi project_config v setUp."""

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
        db.configure()  # vratit vychozi useky a zdroje pro dalsi testy v procesu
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

    def call(self, method, path, body=None):
        data = json.dumps(body).encode("utf-8") if body is not None else None
        request = urllib.request.Request(self.url + path, data=data, method=method)
        try:
            with urllib.request.urlopen(request, timeout=5) as response:
                return response.status, json.loads(response.read().decode("utf-8"))
        except urllib.error.HTTPError as exc:
            with exc:
                return exc.code, json.loads(exc.read().decode("utf-8"))


class DefaultBehaviorTest(ServerCase):
    """Bez konfigurace: stejne useky, zdroje a cesty jako pred zavedenim projektu."""

    def test_meta_shape_unchanged(self):
        _status, meta = self.call("GET", "/api/meta")
        self.assertEqual(meta["sections"], ["general", "lib", "legacy", "avatar"])
        self.assertEqual(list(meta["resources"]), DEFAULT_RESOURCES)
        self.assertNotIn("project", meta)
        _status, summary = self.call("GET", "/api/summary")
        self.assertEqual(list(summary["counts"]), DEFAULT_RESOURCES)

    def test_project_routes_absent(self):
        for path in ("/api/findings", "/api/test-results", "/api/documents", "/api/diagrams", "/api/modules",
                     "/api/contracts", "/api/feedback", "/api/gates", "/api/checks", "/api/repository", "/api/library"):
            self.assertEqual(self.call("GET", path)[0], 404, path)

    def test_codemap_roots_default(self):
        self.assertIs(self.httpd.RequestHandlerClass.codemap_roots, server.CODEMAP_ROOTS)

    def test_streams_without_progress(self):
        _status, meta = self.call("GET", "/api/meta")
        self.assertNotIn("progress", meta["resources"]["streams"]["fields"])
        self.assertEqual(self.call("POST", "/api/streams", {"title": "t", "progress": 5})[0], 400)

    def test_default_section_general(self):
        self.assertEqual(self.call("POST", "/api/backlog", {"title": "t"})[1]["section"], "general")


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
            "port": 7999,
            "document_roots": {"docs": "docs", "single": "single.md", "missing": "neni"},
            "codemap_roots": {"none": "neni"},
        }
        (self.root / "project.json").write_text(json.dumps(config), encoding="utf-8")
        self.project_config = project.load_project(self.root / "project.json")

    def test_meta_and_sections(self):
        _status, meta = self.call("GET", "/api/meta")
        self.assertEqual(meta["sections"], ["main", "core", "relay"])
        self.assertEqual(meta["project"]["title"], "Testovací projekt")
        self.assertEqual(meta["project"]["owners"], {"core": "agent-core", "main": "koordinator"})
        self.assertEqual(self.call("POST", "/api/backlog", {"title": "t"})[1]["section"], "main")
        self.assertIn("findings", meta["resources"])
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
        status, row = self.call("POST", "/api/test-results", {"run": "baseline", "target": "relay pytest", "status": "pass"})
        self.assertEqual(status, 201)
        self.assertEqual(self.call("POST", "/api/test-results", {"run": "b", "target": "t", "status": "ok"})[0], 400)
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
        request = urllib.request.Request(self.url + path, data=json.dumps(body).encode("utf-8"), method=method)
        request.add_header("X-Actor", actor)
        try:
            with urllib.request.urlopen(request, timeout=5) as response:
                return response.status, json.loads(response.read().decode("utf-8"))
        except urllib.error.HTTPError as exc:
            with exc:
                return exc.code, json.loads(exc.read().decode("utf-8"))

    def test_coordinator_only_changes(self):
        status, contract = self.call_as("agent-core", "POST", "/api/contracts", {"title": "IStore", "module_id": "store"})
        self.assertEqual((status, contract["status"]), (201, "draft"))
        self.assertEqual(self.call_as("agent-core", "POST", "/api/contracts", {"title": "X", "status": "frozen"})[0], 403)
        self.assertEqual(self.call_as("agent-core", "PATCH", f"/api/contracts/{contract['id']}", {"status": "frozen"})[0], 403)
        self.assertEqual(self.call_as("koordinator", "PATCH", f"/api/contracts/{contract['id']}", {"status": "frozen"})[0], 200)
        self.assertEqual(self.call_as("agent-core", "PATCH", f"/api/contracts/{contract['id']}", {"status": "change_requested"})[0], 200)
        status, item = self.call_as("agent-core", "POST", "/api/feedback", {"title": "Rozdělit Store", "target_kind": "module", "target": "store"})
        self.assertEqual((status, item["decision"]), (201, "pending"))
        self.assertEqual(self.call_as("agent-core", "PATCH", f"/api/feedback/{item['id']}", {"decision": "accepted"})[0], 403)
        status, item = self.call_as("user", "PATCH", f"/api/feedback/{item['id']}", {"decision": "deferred", "reason": "po M1"})
        self.assertEqual((status, item["decision"], item["reason"]), (200, "deferred", "po M1"))

    def test_gates_and_checks(self):
        self.assertEqual(self.call("POST", "/api/gates", {"gate": "G1", "status": "pass", "source": "a.xml @ t"})[0], 201)
        self.assertEqual(self.call("POST", "/api/gates", {"gate": "G1", "status": "green"})[0], 400)
        status, check = self.call("POST", "/api/checks", {"module_id": "store", "title": "Klíče jen v enklávě"})
        self.assertEqual((status, check["status"]), (201, "open"))
        status, check = self.call("PATCH", f"/api/checks/{check['id']}", {"status": "ok", "reviewer": "revizor"})
        self.assertEqual((check["status"], check["reviewer"]), ("ok", "revizor"))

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
