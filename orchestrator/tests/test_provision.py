"""Testy zalozeni portalu: kostra ze sablon projde vsemi parsery, nic neprepise a jde naimportovat.

@component orchestrator/tests
@purpose Testy provision.py (init, check, import, backup, doctor) a klienta s ITHACA_ORCH_CONFIG.
@depends orchestrator
"""

import json
import os
import shutil
import subprocess
import sys
import tempfile
import threading
import unittest
import urllib.request
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent))
import architecture  # noqa: E402
import project  # noqa: E402
import provision  # noqa: E402
import server  # noqa: E402

CLIENT = HERE.parent / "client.py"


class ProvisionCase(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.repo = Path(self.tmp.name).resolve() / "repo"
        self.repo.mkdir()
        self.data = Path(self.tmp.name).resolve() / "data"
        self.config = self.repo / "project-web" / "project.json"
        self.httpd = None

    def tearDown(self):
        if self.httpd:
            self.httpd.shutdown()
            self.httpd.server_close()
            self.thread.join()
        server.db.configure()  # vratit vychozi useky pro dalsi testy
        self.tmp.cleanup()

    def init(self, **overrides):
        options = {"title": "Ukázka – projekt", "sections": ["main", "core", "app"], "port": 18000,
                   "layers": ["core", "service", "app"]}
        options.update(overrides)
        return provision.init(self.repo, **options)

    def start(self):
        """Server nad kostrou na volnem portu; port zapise do project.json (jako by byl zvoleny pri init)."""
        self.httpd, _db = server.make_server(self.data, 0, project.load_project(self.config))
        port = self.httpd.server_address[1]
        raw = json.loads(self.config.read_text(encoding="utf-8"))
        raw["port"] = port
        self.config.write_text(json.dumps(raw, ensure_ascii=False, indent=2), encoding="utf-8")
        self.url = f"http://127.0.0.1:{port}"
        # Stav "port" zapisuje server.main(); klient podle nej pozna bezici portal.
        connection = server.db.connect(_db)
        try:
            server.db.set_state(connection, "port", port)
        finally:
            connection.close()
        self.thread = threading.Thread(target=self.httpd.serve_forever, daemon=True)
        self.thread.start()

    def get(self, path):
        with urllib.request.urlopen(self.url + path, timeout=5) as response:
            return json.loads(response.read().decode("utf-8"))


class InitTest(ProvisionCase):
    def test_creates_skeleton_and_second_run_overwrites_nothing(self):
        created, kept = self.init()
        self.assertEqual(kept, [])
        for expected in ("project-web/project.json", "project-web/run.sh", "project-web/.gitignore", "project-web/.ithaca-lib",
                         "docs/features.md", "docs/rules.md", "docs/lessons.md", "docs/glossary.md",
                         "docs/libraries.md", "docs/bootstrap.md", "docs/portal-agents.md", "docs/checks.md",
                         "docs/review-manifest.md", "docs/audit.md", "docs/wip.md", "docs/deviations.md",
                         "docs/handoff/README.md", "docs/handoff/coordinator.md", "docs/roadmap.json",
                         "docs/layers.json", "docs/architecture/design/main.json",
                         "docs/architecture/design/core.json", "docs/architecture/design/app.json"):
            self.assertIn(expected, created)
            self.assertTrue((self.repo / expected).is_file(), expected)
        self.assertTrue(os.access(self.repo / "project-web" / "run.sh", os.X_OK))
        # Zadny nedosazeny klic sablony a zadna absolutni cesta stroje v zalozenych souborech.
        for path in created:
            text = (self.repo / path).read_text(encoding="utf-8")
            self.assertNotIn("{{", text, path)
            self.assertNotIn(str(self.repo), text, path)
        # Druhy beh: uzivatelem zmeneny soubor zustane, nic se nevytvori znovu.
        rules = self.repo / "docs" / "rules.md"
        rules.write_text("moje pravidla\n", encoding="utf-8")
        before = {path: (self.repo / path).read_bytes() for path in created}
        created_again, kept_again = self.init(title="Jiný název", port=18001)
        self.assertEqual(created_again, [])
        self.assertEqual(sorted(kept_again), sorted(created))
        self.assertEqual(before, {path: (self.repo / path).read_bytes() for path in created})

    def test_config_loads_and_owners_follow_sections(self):
        self.init()
        config = project.load_project(self.config)
        self.assertEqual(config["title"], "Ukázka – projekt")
        self.assertEqual(config["default_section"], "main")
        self.assertEqual(config["owners"], {"main": "koordinator", "core": "agent-core", "app": "agent-app"})
        self.assertEqual(config["repository_root"], self.repo)
        self.assertEqual([page["key"] for page in config["pages"]],
                         ["guide", "bootstrap", "wip", "checks", "review", "audit", "deviations", "libraries"])

    def test_nested_web_dir_keeps_paths_inside_repository(self):
        self.config = self.repo / "tools" / "portal" / "project.json"
        self.init(web_dir="tools/portal")
        config = project.load_project(self.config)
        self.assertEqual(config["repository_root"], self.repo)
        self.assertEqual(config["rules"], self.repo / "docs" / "rules.md")
        self.assertEqual(provision.check(self.config), [])
        self.assertIn('REPO="$(cd "$HERE/../.." && pwd)"', (self.config.parent / "run.sh").read_text(encoding="utf-8"))

    def test_rejects_bad_input(self):
        for overrides in ({"title": " "}, {"sections": []}, {"sections": ["main", "main"]}, {"sections": ["Main"]},
                          {"port": 80}, {"web_dir": "../outside"}, {"web_dir": "/absolute"}, {"layers": ["Bad Layer"]}):
            with self.assertRaises(provision.ProvisionError, msg=str(overrides)):
                self.init(**overrides)
        self.assertEqual(list(self.repo.iterdir()), [])


class CheckTest(ProvisionCase):
    def test_fresh_skeleton_has_no_problems(self):
        self.init()
        self.assertEqual(provision.check(self.config), [])

    def test_reports_each_kind_of_problem(self):
        self.init()
        docs = self.repo / "docs"
        (docs / "glossary.md").write_text("# Slovníček\n\n## Prázdný pojem\n", encoding="utf-8")
        (docs / "wip.md").unlink()
        (docs / "roadmap.json").write_text('{"phases": [{"key": "1", "title": "A", "status": "hotovo"}]}', encoding="utf-8")
        (docs / "architecture" / "design" / "core.json").write_text(json.dumps({
            "layers": ["core", "app"],
            "modules": [{"id": "store", "layer": "nizka", "depends_on": ["neexistuje", "sqlite:core", "ithaca:core"]}]}),
            encoding="utf-8")
        (docs / "architecture" / "design" / "cizi.json").write_text('{"modules": []}', encoding="utf-8")
        (docs / "architecture" / "design" / "app.json").write_text('{"layers": ["app", "core"], "modules": []}', encoding="utf-8")
        text = "\n".join(provision.check(self.config))
        for fragment in ("glossary.md", "stranka 'wip'", "'status' musi byt", "vrstva 'nizka'",
                         "neznama zavislost 'neexistuje'", "knihovna 'sqlite' neni", "nejmenuje podle zadneho useku",
                         "seznam 'layers' se lisi"):
            self.assertIn(fragment, text)
        # Prefix ithaca je v sablone mapy knihoven, proto se nehlasi.
        self.assertNotIn("knihovna 'ithaca'", text)

    def test_documented_design_example_passes_check(self):
        """Priklad navrhu z docs/bootstrap.md musi projit kontrolou, jakmile je knihovna v mape."""
        self.init()
        text = (self.repo / "docs" / "bootstrap.md").read_text(encoding="utf-8")
        example = json.loads(text.split("```json\n", 1)[1].split("```", 1)[0])
        (self.repo / "docs" / "architecture" / "design" / "core.json").write_text(json.dumps(example), encoding="utf-8")
        self.assertEqual(provision.check(self.config), ["modul 'store': knihovna 'sqlite' neni v docs/libraries.md"])
        libraries = self.repo / "docs" / "libraries.md"
        libraries.write_text(libraries.read_text(encoding="utf-8") + "| `sqlite` | SQLite | 3 | public domain | úložiště | store | store |\n", encoding="utf-8")
        self.assertEqual(provision.check(self.config), [])
        self.assertEqual(provision.import_all(self.config, self.data)[0][1], "ok")
        # Druhy priklad v dokumentu je mapa pro lint: platny JSON objekt komponenta -> seznam.
        lint_map = json.loads(text.split("```json\n", 2)[2].split("```", 1)[0])
        self.assertTrue(all(isinstance(value, list) for value in lint_map.values()))

    def test_unfilled_places_are_listed_but_are_not_problems(self):
        self.init()
        names = dict(provision.unfilled(self.config))
        self.assertEqual(names["features.md"], 3)  # cile, ne-cile, co by bylo selhani
        self.assertGreaterEqual(names["rules.md"], 4)
        # I dokumenty, ktere nejsou strankou portalu (predavaci list), a parametry v navodu pro agenty.
        self.assertGreaterEqual(names["handoff/coordinator.md"], 1)
        self.assertEqual(names["portal-agents.md"], 4)
        self.assertEqual(len(names), len(provision.unfilled(self.config)))  # zadny soubor dvakrat
        self.assertEqual(provision.check(self.config), [])
        text = (self.repo / "docs" / "features.md").read_text(encoding="utf-8")
        for label in ("Cíle", "Ne-cíle", "Co by bylo selhání, i kdyby vše běželo"):
            text = text.replace(f"**{label}.** Doplň", f"**{label}.** Hotový text; doplň")
        (self.repo / "docs" / "features.md").write_text(text, encoding="utf-8")
        self.assertNotIn("features.md", dict(provision.unfilled(self.config)))

    def test_broken_config_is_one_problem(self):
        self.init()
        self.config.write_text('{"title": "x", "sections": ["main"], "default_section": "main", "neznamy": 1}', encoding="utf-8")
        problems = provision.check(self.config)
        self.assertEqual(len(problems), 1)
        self.assertIn("nezname klice", problems[0])


class ServerOverSkeletonTest(ProvisionCase):
    """Server nad cerstvou kostrou: vsechny stranky se nactou bez varovani a s kontrolou OK."""

    def test_pages_load_without_warnings(self):
        self.init()
        steps = provision.import_all(self.config, self.data)
        self.assertEqual(steps[0][:2], ("navrh architektury", "ok"), steps)
        self.start()
        meta = self.get("/api/meta")["project"]
        self.assertEqual(meta["title"], "Ukázka – projekt")
        self.assertEqual(len(meta["pages"]), 8)
        for path in ("/api/features", "/api/glossary"):
            payload = self.get(path)
            self.assertEqual(payload["warnings"], [], path)
            self.assertEqual(payload["check"]["status"], "ok", path)
        self.assertEqual([f["id"] for f in self.get("/api/features")["features"]], ["BASE-SETUP-01"])
        self.assertGreaterEqual(len(self.get("/api/glossary")["terms"]), 10)
        rules = self.get("/api/rules")
        self.assertEqual(rules["warnings"], [])
        self.assertEqual(rules["lessons"], [])
        self.assertIn("Čistota kódu", rules["markdown"])
        modules = self.get("/api/modules")
        self.assertEqual((modules["errors"], modules["warnings"], modules["modules"]), ({}, {}, []))
        self.assertEqual(modules["layers"], ["core", "service", "app"])
        self.assertEqual(modules["checks"]["design"]["status"], "ok")
        for page in meta["pages"]:
            loaded = self.get("/api/pages/" + page["key"])
            self.assertEqual(loaded["warnings"], [], page["key"])
            self.assertTrue(loaded["markdown"].startswith("# "), page["key"])
        titles = {doc["path"] for doc in self.get("/api/documents") if doc["root"] == "docs"}
        self.assertIn("portal-agents.md", titles)
        self.assertIn("handoff/README.md", titles)


class ImportTest(ProvisionCase):
    def test_design_is_copied_stale_removed_and_invalid_blocks(self):
        self.init()
        design = self.repo / "docs" / "architecture" / "design"
        (design / "core.json").write_text(json.dumps({"layers": ["core", "service", "app"], "modules": [
            {"id": "store", "layer": "core", "responsibility": "Uklada zaznamy.", "depends_on": ["ithaca:core"]}]}),
            encoding="utf-8")
        target = self.data / "architecture" / "design"
        target.mkdir(parents=True)
        (target / "stary.json").write_text("{}", encoding="utf-8")
        steps = {name: (state, detail) for name, state, detail in provision.import_all(self.config, self.data)}
        self.assertEqual(steps["navrh architektury"], ("ok", "3 souboru"))
        self.assertEqual(sorted(p.name for p in target.glob("*.json")), ["app.json", "core.json", "main.json"])
        merged, errors = architecture.merge_files(architecture.source_files(self.data, "design"), ["main", "core", "app"])
        self.assertEqual((errors, [m["id"] for m in merged["modules"]]), ([], ["store"]))
        # Bez mapy vrstev a bez knihovny se kroky vynechaji s duvodem, ne potichu.
        self.assertEqual(steps["architektura z kodu"][0], "vynechano")
        self.assertEqual(steps["pouziti knihovny"][0], "vynechano")
        self.assertIn(steps["plachty"][0], ("ok", "vynechano"))
        if steps["plachty"][0] == "vynechano":
            self.assertIn("graphviz", steps["plachty"][1])
        self.assertEqual(steps["faze"][0], "vynechano")  # portal nebezi
        # Chybny navrh se nenahraje a puvodni kopie zustane.
        (design / "core.json").write_text('{"modules": [{"id": "store"}]}', encoding="utf-8")
        state, _detail = provision.import_all(self.config, self.data)[0][1:]
        self.assertEqual(state, "CHYBA")
        self.assertIn("ithaca:core", (target / "core.json").read_text(encoding="utf-8"))

    def test_roadmap_is_upserted_by_key(self):
        self.init()
        self.start()
        state, detail = provision.import_roadmap(project.load_project(self.config), self.repo, "koordinator")
        self.assertEqual((state, detail), ("ok", "5 fazi (novych 5, zmenenych 0)"))
        rows = self.get("/api/streams?order=asc&limit=1000")
        self.assertEqual([row["position"] for row in rows], [1, 2, 3, 4, 5])
        self.assertTrue(rows[0]["title"].startswith("1 · "))
        self.assertEqual({row["section"] for row in rows}, {"main"})
        # Zmena jedne faze v souboru zmeni jen ji; opakovany import nic nezapise.
        path = self.repo / "docs" / "roadmap.json"
        raw = json.loads(path.read_text(encoding="utf-8"))
        raw["phases"][0].update(status="done", progress=100)
        path.write_text(json.dumps(raw, ensure_ascii=False), encoding="utf-8")
        config = project.load_project(self.config)
        self.assertEqual(provision.import_roadmap(config, self.repo, "koordinator")[1], "5 fazi (novych 0, zmenenych 1)")
        self.assertEqual(provision.import_roadmap(config, self.repo, "koordinator")[1], "5 fazi (novych 0, zmenenych 0)")
        rows = self.get("/api/streams?order=asc&limit=1000")
        self.assertEqual(len(rows), 5)
        self.assertEqual((rows[0]["status"], rows[0]["progress"]), ("done", 100))

    def test_roadmap_refuses_other_project_on_the_port(self):
        self.init()
        self.start()
        config = project.load_project(self.config)
        config["title"] = "Jiný projekt"
        state, detail = provision.import_roadmap(config, self.repo, "koordinator")
        self.assertEqual(state, "CHYBA")
        self.assertIn("nic nezapsano", detail)
        self.assertEqual(self.get("/api/streams"), [])


class JunitTest(ProvisionCase):
    """Generator vysledku testu: stav z cisel v XML, nula testu neni uspech."""

    def xml(self, name, body):
        path = Path(self.tmp.name) / name
        path.write_text(body, encoding="utf-8")
        return path

    def test_status_rules(self):
        suite = {"tests": 5, "failures": 0, "errors": 0, "skipped": 0}
        self.assertEqual(provision.suite_status(suite), "pass")
        self.assertEqual(provision.suite_status(dict(suite, skipped=2)), "partial")
        self.assertEqual(provision.suite_status(dict(suite, failures=1)), "fail")
        self.assertEqual(provision.suite_status(dict(suite, errors=1)), "fail")
        self.assertEqual(provision.suite_status(dict(suite, tests=0)), "fail")
        self.assertEqual(provision.suite_status(dict(suite, tests=3, skipped=3)), "fail")

    def test_writes_results_and_gate_with_commit(self):
        self.init()
        self.start()
        report = self.xml("vysledky.xml", '<testsuites><testsuite name="core" tests="4" failures="0" errors="0" skipped="0"/>'
                                          '<testsuite name="app" tests="3" failures="0" errors="0" skipped="1"/></testsuites>')
        self.assertEqual(provision.import_junit(self.config, "beh 1", "core", report, command="make test"), ("partial", 2))
        rows = self.get("/api/test-results?order=asc")
        self.assertEqual([(r["target"], r["status"], r["author"], r["command"]) for r in rows],
                         [("core", "pass", "generator", "make test"), ("app", "partial", "generator", "make test")])
        self.assertIn("vykonano 2", rows[1]["metrics"])
        self.assertTrue(rows[0]["source"].startswith("vysledky.xml @ "))
        gate = self.get("/api/gates")[0]
        self.assertEqual((gate["gate"], gate["status"], gate["section"]), ("tests", "partial", "core"))

    def test_zero_tests_is_fail_and_command_line_returns_one(self):
        self.init()
        self.start()
        empty = self.xml("prazdne.xml", '<testsuite name="nic" tests="0"/>')
        code = provision.main(["junit", "--project", str(self.config), "--run", "beh", "--section", "core", str(empty)])
        self.assertEqual(code, 1)
        row = self.get("/api/test-results")[0]
        self.assertEqual(row["status"], "fail")
        self.assertIn("ZADNY VYKONANY TEST", row["text"])
        self.assertEqual(self.get("/api/gates")[0]["status"], "fail")

    def test_refuses_bad_input_and_other_project_without_writing(self):
        self.init()
        self.start()
        good = self.xml("ok.xml", '<testsuite name="a" tests="1"/>')
        for arguments in (("beh", "neni-usek", good), ("beh", "core", self.xml("spatne.xml", "<neco/>")),
                          ("beh", "core", self.xml("rozbite.xml", "<testsuite")), ("beh", "core", Path(self.tmp.name) / "neni.xml")):
            with self.assertRaises(provision.ProvisionError, msg=str(arguments)):
                provision.import_junit(self.config, *arguments)
        raw = json.loads(self.config.read_text(encoding="utf-8"))
        raw["title"] = "Jiný projekt"
        other = self.config.parent / "project-jiny.json"  # stejna slozka, stejny port, jiny nazev projektu
        other.write_text(json.dumps(raw), encoding="utf-8")
        with self.assertRaises(provision.ProvisionError) as caught:
            provision.import_junit(other, "beh", "core", good)
        self.assertIn("nic nezapsano", str(caught.exception))
        self.assertEqual(self.get("/api/test-results"), [])
        self.assertEqual(self.get("/api/gates"), [])


class BackupDoctorTest(ProvisionCase):
    def test_backup_copies_database_and_refuses_overwrite(self):
        self.init()
        self.start()
        destination = Path(self.tmp.name) / "zaloha"
        result = provision.backup(self.config, self.data, destination)
        self.assertTrue((result / "orchestrator.db").stat().st_size > 0)
        with self.assertRaises(provision.ProvisionError):
            provision.backup(self.config, self.data, destination)
        with self.assertRaises(provision.ProvisionError):
            provision.backup(self.config, Path(self.tmp.name) / "neni", Path(self.tmp.name) / "jinam")

    def test_doctor_lists_required_and_optional_tools(self):
        rows = {tool.split(" ")[0]: (found, required) for tool, found, required, _purpose in provision.doctor()}
        self.assertEqual(rows["python"], (True, True))
        self.assertEqual(rows["git"][1], True)
        self.assertEqual(rows["dot"][1], False)

    def test_command_line_returns_error_code_on_problem(self):
        self.assertEqual(provision.main(["init", "--target", str(self.repo), "--title", "Ukázka", "--port", "18000"]), 0)
        self.assertEqual(provision.main(["check", "--project", str(self.config)]), 0)
        (self.repo / "docs" / "wip.md").unlink()
        self.assertEqual(provision.main(["check", "--project", str(self.config)]), 1)
        self.assertEqual(provision.main(["init", "--target", str(self.repo / "neni"), "--title", "x", "--port", "18000"]), 1)


class ClientConfigTest(ProvisionCase):
    """Klient s ITHACA_ORCH_CONFIG: adresa a nazev z project.json, zadne zkouseni cizich portu."""

    def run_client(self, *arguments, config=None, extra=None):
        env = {key: value for key, value in os.environ.items() if not key.startswith("ITHACA_ORCH_")}
        env["ITHACA_ORCH_CONFIG"] = str(config or self.config)
        env.update(extra or {})
        return subprocess.run([sys.executable, str(CLIENT), *arguments], capture_output=True, text=True, env=env)

    def test_reads_and_writes_through_config(self):
        self.init()
        self.start()
        done = self.run_client("meta")
        self.assertEqual(done.returncode, 0, done.stderr)
        self.assertEqual(json.loads(done.stdout)["project"]["title"], "Ukázka – projekt")
        done = self.run_client("post", "journal", "agent=koordinator", "section=main", "status=started", "text=Začínám")
        self.assertEqual(done.returncode, 0, done.stderr)
        self.assertEqual(len(self.get("/api/journal")), 1)

    def test_refuses_write_when_title_differs(self):
        self.init()
        self.start()
        other = Path(self.tmp.name) / "jiny.json"
        other.write_text(json.dumps({"title": "Jiný projekt", "port": self.httpd.server_address[1]}), encoding="utf-8")
        done = self.run_client("post", "journal", "agent=x", "text=y", config=other)
        self.assertEqual(done.returncode, 1)
        self.assertIn("zapis odmitnut", done.stderr)
        self.assertEqual(self.get("/api/journal"), [])

    def test_does_not_probe_other_ports_when_portal_is_down(self):
        self.init()
        done = self.run_client("summary")
        self.assertEqual(done.returncode, 1)
        self.assertIn("nebezi", done.stderr)
        self.assertIn("18000", done.stderr)

    def test_missing_text_file_is_a_clean_error(self):
        self.init()
        self.start()
        done = self.run_client("post", "journal", "agent=x", "text=@neexistuje.md")
        self.assertEqual(done.returncode, 1)
        self.assertIn("soubor nelze precist", done.stderr)
        self.assertNotIn("Traceback", done.stderr)
        self.assertEqual(self.get("/api/journal"), [])

    def test_lists_modules_and_features_for_checking_ids(self):
        self.init()
        self.start()
        done = self.run_client("list", "features")
        self.assertEqual(done.returncode, 0, done.stderr)
        self.assertEqual([f["id"] for f in json.loads(done.stdout)["features"]], ["BASE-SETUP-01"])
        done = self.run_client("list", "modules")
        self.assertEqual(done.returncode, 0, done.stderr)
        self.assertEqual(json.loads(done.stdout)["modules"], [])

    def test_unreadable_config_is_an_error(self):
        done = self.run_client("summary", config=Path(self.tmp.name) / "neni.json")
        self.assertEqual(done.returncode, 1)
        self.assertIn("ITHACA_ORCH_CONFIG", done.stderr)


@unittest.skipUnless(shutil.which("git") and shutil.which("bash"), "potrebuje git a bash")
class WrapperWorktreeTest(ProvisionCase):
    """run.sh z hlavniho checkoutu i z worktree ukazuje na stejnou datovou slozku a najde knihovnu."""

    def git(self, *arguments, cwd=None):
        env = dict(os.environ, GIT_AUTHOR_NAME="t", GIT_AUTHOR_EMAIL="t@example.org",
                   GIT_COMMITTER_NAME="t", GIT_COMMITTER_EMAIL="t@example.org")
        subprocess.run(["git", *arguments], cwd=cwd or self.repo, check=True, capture_output=True, env=env)

    def help_lines(self, checkout):
        # Bez ITHACA_LIB: knihovnu musi najit podle souboru .ithaca-lib, ktery zapsal init (i z worktree).
        env = {key: value for key, value in os.environ.items() if key not in ("ORCH_DATA_DIR", "ITHACA_ORCH_CONFIG", "ITHACA_LIB")}
        done = subprocess.run(["bash", str(checkout / "project-web" / "run.sh"), "help"], capture_output=True, text=True, env=env)
        self.assertEqual(done.returncode, 0, done.stderr)
        return dict(line.split(": ", 1) for line in done.stdout.splitlines() if line.startswith(("knihovna: ", "data: ")))

    def test_worktrees_share_one_data_folder(self):
        self.init()
        self.git("init", "-q")
        self.git("add", "-A")
        self.git("commit", "-q", "-m", "kostra")
        linked = Path(self.tmp.name).resolve() / "wt"
        self.git("worktree", "add", "-q", str(linked), "-b", "prace")
        main, other = self.help_lines(self.repo), self.help_lines(linked)
        self.assertEqual(main["data"], str(self.repo / "project-web" / ".data"))
        self.assertEqual(other["data"], main["data"])
        self.assertEqual(main["knihovna"], str(HERE.parent.parent))
        # Datova slozka je v .gitignore slozky portalu.
        ignored = (self.repo / "project-web" / ".gitignore").read_text(encoding="utf-8")
        self.assertIn(".data/", ignored)
        self.assertIn(".ithaca-lib", ignored)
        self.assertFalse((linked / "project-web" / ".ithaca-lib").exists())  # worktree ho nema, cte hlavni checkout

    def test_check_and_doctor_run_through_wrapper(self):
        self.init()
        env = dict(os.environ, ITHACA_LIB=str(HERE.parent.parent))
        done = subprocess.run(["bash", str(self.repo / "project-web" / "run.sh"), "check"], capture_output=True, text=True, env=env)
        self.assertEqual(done.returncode, 0, done.stdout + done.stderr)
        self.assertIn("kontrola kostry: OK", done.stdout)
        done = subprocess.run(["bash", str(self.repo / "project-web" / "run.sh"), "neznamy"], capture_output=True, text=True, env=env)
        self.assertEqual(done.returncode, 1)
        # lint: soubor bez hlavicky je chyba, s hlavickou projde (mapa vrstev je zatim prazdna).
        source = self.repo / "src" / "store.py"
        source.parent.mkdir()
        source.write_text("x = 1\n", encoding="utf-8")
        done = subprocess.run(["bash", str(self.repo / "project-web" / "run.sh"), "lint"], capture_output=True, text=True, env=env)
        self.assertEqual(done.returncode, 1, done.stdout + done.stderr)
        source.write_text('"""Uloziste.\n\n@component store\n@purpose Uklada zaznamy.\n@depends -\n"""\n\n\nclass Store:\n    def open(self, path):\n        return path\n', encoding="utf-8")
        done = subprocess.run(["bash", str(self.repo / "project-web" / "run.sh"), "lint"], capture_output=True, text=True, env=env)
        self.assertEqual(done.returncode, 0, done.stdout + done.stderr)
        # S vyplnenou mapou pro lint (tvar z docs/bootstrap.md): skript portalu ani knihovna v deps/ se
        # nekontroluji, i kdyz v mape nejsou; zakazana zavislost je chyba.
        layers = self.repo / "docs" / "layers.json"
        layers.write_text('{"store": [], "service": ["store"]}\n', encoding="utf-8")
        vendored = self.repo / "deps" / "ithaca-lib" / "tools" / "bez_hlavicky.py"
        vendored.parent.mkdir(parents=True)
        vendored.write_text("x = 1\n", encoding="utf-8")
        done = subprocess.run(["bash", str(self.repo / "project-web" / "run.sh"), "lint"], capture_output=True, text=True, env=env)
        self.assertEqual(done.returncode, 0, done.stdout + done.stderr)
        service = self.repo / "src" / "service.py"
        # Tvar hlavicky s komentarem '#', jak ho uvadi docs/bootstrap.md.
        service.write_text("# @component service\n# @purpose Pouziva uloziste.\n# @depends store\n", encoding="utf-8")
        self.assertIn("# @depends -", (self.repo / "docs" / "bootstrap.md").read_text(encoding="utf-8"))
        done = subprocess.run(["bash", str(self.repo / "project-web" / "run.sh"), "lint"], capture_output=True, text=True, env=env)
        self.assertEqual(done.returncode, 0, done.stdout + done.stderr)
        layers.write_text('{"store": [], "service": []}\n', encoding="utf-8")
        done = subprocess.run(["bash", str(self.repo / "project-web" / "run.sh"), "lint"], capture_output=True, text=True, env=env)
        self.assertEqual(done.returncode, 1, done.stdout + done.stderr)
        layers.write_text('{"store": [], "service": ["store"]}\n', encoding="utf-8")
        # Architektura z kodu: jen moduly projektu (ne skript portalu ani deps), nacte ji server bez chyb.
        steps = {name: (state, detail) for name, state, detail in
                 provision.import_all(self.config, self.data, library=HERE.parent.parent)}
        self.assertEqual(steps["architektura z kodu"][0], "ok", steps)
        code, errors = architecture.merge_files(architecture.source_files(self.data, "code"), [])
        self.assertEqual(errors, [])
        self.assertEqual(sorted(module["id"] for module in code["modules"]), ["service", "store"])
        store = next(module for module in code["modules"] if module["id"] == "store")
        self.assertEqual([t["name"] for t in store["types"]], ["Store"])


if __name__ == "__main__":
    unittest.main()
