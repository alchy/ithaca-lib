"""Testy zalozeni portalu: kostra ze sablon projde vsemi parsery, nic neprepise a jde naimportovat.

@component orchestrator/tests
@purpose Testy zalozeni kostry (init, check, layers, lint, import, junit, backup, doctor), obalu run.sh a klienta.
@depends orchestrator
"""

import contextlib
import io
import json
import os
import shutil
import subprocess
import sys
import tempfile
import threading
import unittest
import urllib.request
from unittest import mock
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent))
import architecture  # noqa: E402
import orchestrator as entry  # noqa: E402
import project  # noqa: E402
import provision  # noqa: E402
import server  # noqa: E402

CLIENT = HERE.parent / "client.py"
LIBRARY = HERE.parent.parent  # koren knihovny, ve ktere nastroj lezi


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

    def write_design(self, section, modules, **extra):
        """Navrh jednoho useku se spolecnym seznamem vrstev."""
        path = self.repo / "docs" / "architecture" / "design" / f"{section}.json"
        path.write_text(json.dumps(dict({"layers": ["core", "service", "app"], "modules": modules}, **extra)), encoding="utf-8")
        return path


class InitTest(ProvisionCase):
    def test_creates_skeleton_and_second_run_overwrites_nothing(self):
        created, kept = self.init()
        self.assertEqual(kept, [])
        for expected in ("project-web/project.json", "project-web/run.sh", "project-web/.gitignore", "project-web/.ithaca-lib",
                         "docs/features.md", "docs/rules.md", "docs/lessons.md", "docs/glossary.md",
                         "docs/libraries.md", "docs/bootstrap.md", "docs/portal-agents.md", "docs/checks.md",
                         "docs/review-manifest.md", "docs/audit.md", "docs/wip.md", "docs/deviations.md",
                         "docs/handoff/README.md", "docs/handoff/coordinator.md", "docs/plans/README.md", "docs/roadmap.json",
                         "docs/layers.json", "docs/architecture/design/main.json",
                         "docs/architecture/design/core.json", "docs/architecture/design/app.json"):
            self.assertIn(expected, created)
            self.assertTrue((self.repo / expected).is_file(), expected)
        self.assertTrue(os.access(self.repo / "project-web" / "run.sh", os.X_OK))
        # Popis planu faze: co plan obsahuje a jak se soubor jmenuje.
        plans = (self.repo / "docs" / "plans" / "README.md").read_text(encoding="utf-8")
        for fragment in ("docs/plans/<klíč fáze>-<název>.md", "| Úlohy |", "| Soubory |", "| Rozhraní |", "| Testy |",
                         "| Co plán neřeší |", "list streams order=asc", "Ukázka – projekt"):
            self.assertIn(fragment, plans)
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
        # Klic "actors" je v zalozene konfiguraci pripraveny (prazdny) a role plynou z vlastniku.
        self.assertEqual(json.loads(self.config.read_text(encoding="utf-8"))["actors"], {})
        self.assertEqual([project.actor_role(config, name) for name in ("koordinator", "agent-core", "review-x", "generator", "agent")],
                         ["coordinator", "agent", "reviewer", "generator", None])
        self.assertEqual((self.repo / "docs" / "layers.json").read_text(encoding="utf-8"), "{}\n")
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
        """Priklad navrhu z docs/bootstrap.md musi projit kontrolou, jakmile je knihovna v mape a mapa pro lint vygenerovana."""
        self.init()
        text = (self.repo / "docs" / "bootstrap.md").read_text(encoding="utf-8")
        example = json.loads(text.split("```json\n", 1)[1].split("```", 1)[0])
        (self.repo / "docs" / "architecture" / "design" / "core.json").write_text(json.dumps(example), encoding="utf-8")
        outdated = "docs/layers.json neodpovida navrhu architektury; vygeneruj ho znovu: project-web/run.sh layers"
        self.assertEqual(provision.check(self.config), ["modul 'store': knihovna 'sqlite' neni v docs/libraries.md", outdated])
        # Mapa pro lint se z chybneho navrhu nezapise.
        self.assertEqual(entry.main(["layers", "--project", str(self.config)]), 1)
        libraries = self.repo / "docs" / "libraries.md"
        libraries.write_text(libraries.read_text(encoding="utf-8") + "| `sqlite` | SQLite | 3 | public domain | úložiště | store | store |\n", encoding="utf-8")
        self.assertEqual(provision.check(self.config), [outdated])
        self.assertEqual(entry.main(["layers", "--project", str(self.config)]), 0)
        self.assertEqual(provision.check(self.config), [])
        self.assertEqual(provision.import_all(self.config, self.data)[0][1], "ok")
        # Druhy priklad v dokumentu je mapa pro lint presne tak, jak ji z prvniho prikladu vygeneruje prikaz layers.
        documented = text.split("```json\n", 2)[2].split("```", 1)[0]
        self.assertEqual(documented, (self.repo / "docs" / "layers.json").read_text(encoding="utf-8"))

    def test_documented_python_example_passes_check(self):
        """Treti priklad v docs/bootstrap.md (uplny navrh modulu v Pythonu) projde kontrolou bez dalsich uprav
        a kod napsany podle tabulky pod nim projde lintem (vcetne prazdneho __init__.py)."""
        self.init()
        text = (self.repo / "docs" / "bootstrap.md").read_text(encoding="utf-8")
        blocks = text.split("```json\n")
        self.assertEqual(len(blocks), 4)  # navrh v C++, mapa pro lint, navrh v Pythonu
        example = json.loads(blocks[3].split("```", 1)[0])
        module = example["modules"][0]
        self.assertEqual((module["id"], module["language"], example["lint_extra"]), ("notes", "Python 3", {"tests": ["notes"]}))
        self.assertTrue(all(method["errors"] for method in module["types"][0]["methods"]))
        self.assertTrue(module["tests"])
        # Priklad patri do souboru vychoziho useku (tam dokument doporucuje i lint_extra).
        (self.repo / "docs" / "architecture" / "design" / "main.json").write_text(json.dumps(example), encoding="utf-8")
        self.assertEqual(entry.main(["layers", "--project", str(self.config)]), 0)
        self.assertEqual(provision.check(self.config), [])
        self.assertEqual(json.loads((self.repo / "docs" / "layers.json").read_text(encoding="utf-8")),
                         {"notes": [], "tests": ["notes"]})
        self.assertEqual(provision.import_all(self.config, self.data)[0][1], "ok")
        header = '"""{0}\n\n@component {1}\n@purpose {0}\n@depends {2}\n"""\n'
        files = {"src/notes/__init__.py": "",
                 "src/notes/result.py": header.format("Hodnota nebo jmeno chyby.", "notes", "-") + "class Result:\n    pass\n",
                 "src/notes/notebook.py": header.format("Sada poznamek.", "notes", "-") + "from notes.result import Result\n",
                 "tests/test_notebook.py": header.format("Testy modulu notes.", "tests", "notes") + "from notes.notebook import NoteBook\n"}
        for name, body in files.items():
            path = self.repo / name
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_text(body, encoding="utf-8")
        out = io.StringIO()
        with contextlib.redirect_stdout(out):
            code = entry.main(["lint", "--project", str(self.config)])
        self.assertEqual((code, out.getvalue().strip()), (0, "Lint hlavicek a zavislosti: 0 chyb, 0 varovani."))

    def test_unfilled_places_are_listed_but_are_not_problems(self):
        self.init()
        names = dict(provision.unfilled(self.config))
        self.assertEqual(names["features.md"], 3)  # cile, ne-cile, co by bylo selhani
        self.assertGreaterEqual(names["rules.md"], 4)
        # I dokumenty, ktere nejsou strankou portalu (predavaci list), a parametry v navodu pro agenty.
        self.assertGreaterEqual(names["handoff/coordinator.md"], 1)
        self.assertEqual(names["portal-agents.md"], 4)
        # Popis planu faze obsahuje kostru se znackami <dopln>, ale je to navod: do pripominek se nepocita.
        guide = (self.repo / "docs" / "plans" / "README.md").read_text(encoding="utf-8")
        self.assertIn("<doplň>", guide)
        self.assertNotIn("plans/README.md", names)
        self.assertFalse(any("README" in name and "plans" in name for name in names))
        # Plan, ktery z kostry vznikne, se pocita, dokud v nem znacky zustavaji.
        (self.repo / "docs" / "plans" / "1-zazemi.md").write_text("# Fáze 1\n\n## Cíl\n<doplň>\n", encoding="utf-8")
        self.assertEqual(dict(provision.unfilled(self.config))["plans/1-zazemi.md"], 1)
        (self.repo / "docs" / "plans" / "1-zazemi.md").unlink()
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


class LayersTest(ProvisionCase):
    """Prikaz layers: mapa pro lint z navrhu (moduly a lint_extra), kontrola shody a chyby."""

    def test_map_is_generated_from_design_and_lint_extra(self):
        self.init()
        self.write_design("core", [{"id": "store", "layer": "core", "depends_on": ["ithaca:core"]},
                                   {"id": "service", "layer": "service", "depends_on": ["store", "ithaca:log", "ithaca:core"]}])
        self.write_design("app", [{"id": "gui", "layer": "app", "depends_on": ["service"]}],
                          lint_extra={"tests": ["store", "service"], "scripts": []})
        config = project.load_project(self.config)
        mapping, problems = provision.layers_map(config, self.repo)
        self.assertEqual(problems, [])
        self.assertEqual(mapping, {"store": ["ithaca:core"], "service": ["ithaca:core", "ithaca:log", "store"],
                                   "gui": ["service"], "tests": ["service", "store"], "scripts": []})
        self.assertIn("run.sh layers", "\n".join(provision.check(self.config)))
        path, count, changed = provision.write_layers(self.config)
        self.assertEqual((path, count, changed), (self.repo / "docs" / "layers.json", 5, True))
        text = path.read_text(encoding="utf-8")
        self.assertEqual(json.loads(text), mapping)
        self.assertEqual(list(json.loads(text)), sorted(mapping))  # serazeno, jedna komponenta na radek
        self.assertEqual(len(text.splitlines()), 7)
        self.assertEqual(provision.check(self.config), [])
        self.assertEqual(provision.write_layers(self.config)[2], False)  # druhy beh nic nemeni
        # Rucne prepsana mapa se stejnym obsahem (jine odsazeni) je v poradku; jiny obsah je problem.
        path.write_text(json.dumps(mapping), encoding="utf-8")
        self.assertEqual(provision.check(self.config), [])
        path.write_text(json.dumps(dict(mapping, gui=[])), encoding="utf-8")
        self.assertEqual(provision.check(self.config),
                         ["docs/layers.json neodpovida navrhu architektury; vygeneruj ho znovu: project-web/run.sh layers"])
        path.write_text("{neni json", encoding="utf-8")
        self.assertIn("nelze precist", provision.check(self.config)[0])

    def test_code_architecture_is_skipped_until_there_is_code(self):
        """Mapa pro lint vznika uz s navrhem; prazdna architektura z kodu nesmi v portalu zastinit navrh."""
        self.init()
        self.write_design("core", [{"id": "store", "layer": "core"}])
        provision.write_layers(self.config)
        steps = {name: (state, detail) for name, state, detail in
                 provision.import_all(self.config, self.data, library=LIBRARY)}
        self.assertEqual(steps["architektura z kodu"][0], "vynechano", steps)
        self.assertIn("zadny zdrojovy soubor", steps["architektura z kodu"][1])
        self.assertEqual(architecture.source_files(self.data, "code"), [])
        self.assertEqual(len(architecture.source_files(self.data, "design")), 3)

    def test_lint_extra_problems_and_broken_design(self):
        self.init()
        self.write_design("core", [{"id": "store", "layer": "core"}], lint_extra={"store": [], "tests": "store"})
        self.write_design("app", [], lint_extra=["tests"])
        problems = "\n".join(provision.check(self.config))
        for fragment in ("'lint_extra.tests' musi byt seznam", "'lint_extra' musi byt objekt",
                         "komponenta 'store' v 'lint_extra' je modul navrhu"):
            self.assertIn(fragment, problems)
        self.assertEqual(entry.main(["layers", "--project", str(self.config)]), 1)
        self.assertEqual((self.repo / "docs" / "layers.json").read_text(encoding="utf-8"), "{}\n")
        # Stejna komponenta ve dvou souborech.
        self.write_design("core", [], lint_extra={"tests": []})
        self.write_design("app", [], lint_extra={"tests": []})
        self.assertIn("komponenta 'tests' v 'lint_extra' uz je v", "\n".join(provision.check(self.config)))
        # Navrh, ktery nejde nacist, hlasi kontrola navrhu; mapa se neporovnava a nezapise.
        self.write_design("app", [])
        (self.repo / "docs" / "architecture" / "design" / "core.json").write_text('{"modules": [{"id": "store"}]}', encoding="utf-8")
        problems = provision.check(self.config)
        self.assertEqual(len(problems), 1, problems)
        self.assertNotIn("layers.json", problems[0])
        self.assertEqual(entry.main(["layers", "--project", str(self.config)]), 1)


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
        self.assertEqual(steps["pouziti knihovny"], ("vynechano", "neni zadana knihovna s hlavickami (--library)"))
        self.assertIn(steps["plachty"][0], ("ok", "vynechano"))
        if steps["plachty"][0] == "vynechano":
            self.assertIn("graphviz", steps["plachty"][1])
        self.assertEqual(steps["faze"][0], "vynechano")  # portal nebezi
        # Chybny navrh se nenahraje a puvodni kopie zustane.
        (design / "core.json").write_text('{"modules": [{"id": "store"}]}', encoding="utf-8")
        state, _detail = provision.import_all(self.config, self.data)[0][1:]
        self.assertEqual(state, "CHYBA")
        self.assertIn("ithaca:core", (target / "core.json").read_text(encoding="utf-8"))

    def test_library_step_runs_only_when_the_design_depends_on_the_library(self):
        """Projekt, ktery knihovnu nepouziva, krok 'pouziti knihovny' nespusti (zadne POZOR k hlavickam knihovny)."""
        self.init()
        self.assertFalse(provision.uses_library(project.load_project(self.config), self.repo))
        steps = {name: (state, detail) for name, state, detail in provision.import_all(self.config, self.data, library=LIBRARY)}
        self.assertEqual(steps["pouziti knihovny"][0], "vynechano")
        for fragment in ("zadny modul navrhu nezavisi", "ithaca:<cast>"):
            self.assertIn(fragment, steps["pouziti knihovny"][1])
        self.assertNotIn("POZOR", steps["pouziti knihovny"][1])
        self.assertFalse((self.data / "library").exists() and any((self.data / "library").iterdir()))
        # Jina knihovna s prefixem krok take nespusti; cast ithaca-lib ano.
        self.write_design("core", [{"id": "store", "layer": "core", "depends_on": ["sqlite:core"]}])
        self.assertFalse(provision.uses_library(project.load_project(self.config), self.repo))
        self.write_design("core", [{"id": "store", "layer": "core", "depends_on": ["ithaca:core"]}])
        self.assertTrue(provision.uses_library(project.load_project(self.config), self.repo))
        with mock.patch.object(provision, "run_tool", return_value=(True, "pouziti knihovny: 0 modulu")) as tool:
            state, detail = provision.import_library(project.load_project(self.config), self.repo, self.data, LIBRARY)
        self.assertEqual((state, detail), ("ok", "pouziti knihovny: 0 modulu"))
        self.assertEqual(Path(tool.call_args.args[0][0]).name, "library_usage.py")
        # Necitelny navrh krok nespusti a nespadne (chybu hlasi krok navrhu).
        (self.repo / "docs" / "architecture" / "design" / "core.json").write_text("{", encoding="utf-8")
        self.assertFalse(provision.uses_library(project.load_project(self.config), self.repo))

    def test_roadmap_is_upserted_by_key(self):
        self.init()
        self.start()
        state, detail = provision.import_roadmap(project.load_project(self.config), self.repo)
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
        self.assertEqual(provision.import_roadmap(config, self.repo)[1], "5 fazi (novych 0, zmenenych 1)")
        self.assertEqual(provision.import_roadmap(config, self.repo)[1], "5 fazi (novych 0, zmenenych 0)")
        rows = self.get("/api/streams?order=asc&limit=1000")
        self.assertEqual(len(rows), 5)
        self.assertEqual((rows[0]["status"], rows[0]["progress"]), ("done", 100))

    def test_roadmap_refuses_other_project_on_the_port(self):
        self.init()
        self.start()
        config = project.load_project(self.config)
        config["title"] = "Jiný projekt"
        state, detail = provision.import_roadmap(config, self.repo)
        self.assertEqual(state, "CHYBA")
        self.assertIn("nic nezapsano", detail)
        self.assertEqual(self.get("/api/streams"), [])


class GeneratorActorTest(ProvisionCase):
    """Generatory zapisuji pod vestavenym jmenem generator, i kdyz je spusti agent se svym ITHACA_ORCH_ACTOR."""

    def test_import_and_junit_ignore_actor_from_environment(self):
        self.init()
        self.start()
        report = Path(self.tmp.name) / "vysledky.xml"
        report.write_text('<testsuite name="core" tests="2" failures="0" errors="0" skipped="0"/>', encoding="utf-8")
        before = os.environ.get("ITHACA_ORCH_ACTOR")
        os.environ["ITHACA_ORCH_ACTOR"] = "agent-core"
        try:
            with mock.patch.dict(os.environ, {"ORCH_DATA_DIR": str(self.data)}):
                self.assertEqual(entry.main(["--project", str(self.config), "import"]), 0)
            self.assertEqual(entry.main(["--project", str(self.config), "junit", "beh", "core", str(report)]), 0)
        finally:
            if before is None:
                del os.environ["ITHACA_ORCH_ACTOR"]
            else:
                os.environ["ITHACA_ORCH_ACTOR"] = before
        events = self.get("/api/events?limit=1000")
        self.assertEqual({event["resource"] for event in events}, {"streams", "test-results", "gates"})
        self.assertEqual({event["actor"] for event in events}, {"generator"})
        self.assertEqual(self.get("/api/test-results")[0]["author"], "generator")
        # Totez pres obalovy skript projektu: agent spusti run.sh junit a zapis presto patri generatoru.
        if shutil.which("bash"):
            env = dict(os.environ, ITHACA_LIB=str(LIBRARY), ITHACA_ORCH_ACTOR="agent-core", ORCH_DATA_DIR=str(self.data))
            done = subprocess.run(["bash", str(self.repo / "project-web" / "run.sh"), "junit", "beh 2", "core", str(report)],
                                  capture_output=True, text=True, env=env)
            self.assertEqual(done.returncode, 0, done.stdout + done.stderr)
            self.assertEqual({event["actor"] for event in self.get("/api/events?limit=1000")}, {"generator"})
            self.assertEqual(len(self.get("/api/test-results")), 2)

    def test_agent_cannot_write_test_results_by_hand(self):
        self.init()
        self.start()
        env = {key: value for key, value in os.environ.items() if not key.startswith("ITHACA_ORCH_")}
        env.update(ITHACA_ORCH_CONFIG=str(self.config), ITHACA_ORCH_ACTOR="agent-core")
        done = subprocess.run([sys.executable, str(CLIENT), "post", "test-results", "section=core", "run=rucne", "target=vse",
                               "source=moje slovo"], capture_output=True, text=True, env=env)
        self.assertEqual(done.returncode, 1)
        self.assertIn("run.sh junit", json.loads(done.stdout)["error"])
        self.assertIn("CHYBA 403", done.stderr)
        self.assertEqual(self.get("/api/test-results"), [])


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

    def git(self, *arguments, date=None):
        env = dict(os.environ, GIT_AUTHOR_NAME="t", GIT_AUTHOR_EMAIL="t@example.invalid", GIT_COMMITTER_NAME="t",
                   GIT_COMMITTER_EMAIL="t@example.invalid")
        if date is not None:
            env.update(GIT_AUTHOR_DATE=f"@{date} +0000", GIT_COMMITTER_DATE=f"@{date} +0000")
        subprocess.run(["git", "-C", str(self.repo), *arguments], check=True, capture_output=True, env=env)

    def test_file_older_than_head_commit_is_refused_and_allow_stale_marks_it(self):
        self.init()
        self.start()
        commit_time = 1_700_000_000
        self.git("init", "-q")
        self.git("add", "-A")
        self.git("commit", "-q", "-m", "kostra", date=commit_time)
        self.assertEqual(provision.head_commit_time(self.repo), commit_time)
        report = self.xml("vysledky.xml", '<testsuite name="core" tests="4" failures="0" errors="0" skipped="0"/>')
        os.utime(report, (commit_time - 60, commit_time - 60))
        # Stary soubor: chyba s navodem, nic se nezapise (ani pres prikazovou radku).
        with self.assertRaises(provision.ProvisionError) as caught:
            provision.import_junit(self.config, "beh", "core", report)
        for fragment in ("vysledky.xml", "starsi nez posledni commit", "nic nezapsano", "Spust testy znovu na tomto commitu",
                         "--allow-stale"):
            self.assertIn(fragment, str(caught.exception))
        err = io.StringIO()
        with contextlib.redirect_stderr(err):
            self.assertEqual(entry.main(["junit", "--project", str(self.config), "beh", "core", str(report)]), 1)
        self.assertIn("CHYBA: soubor s vysledky je starsi", err.getvalue())
        self.assertEqual(self.get("/api/test-results"), [])
        self.assertEqual(self.get("/api/gates"), [])
        # Slozka: staci jeden stary soubor a nezapise se nic, ani z cerstveho.
        folder = Path(self.tmp.name) / "xml"
        folder.mkdir()
        (folder / "a.xml").write_text('<testsuite name="novy" tests="1"/>', encoding="utf-8")
        (folder / "b.xml").write_text('<testsuite name="stary" tests="1"/>', encoding="utf-8")
        os.utime(folder / "a.xml", (commit_time + 60, commit_time + 60))
        os.utime(folder / "b.xml", (commit_time - 1, commit_time - 1))
        with self.assertRaises(provision.ProvisionError) as caught:
            provision.import_junit(self.config, "beh", "core", folder)
        self.assertIn("b.xml", str(caught.exception))
        self.assertNotIn("a.xml", str(caught.exception))
        self.assertEqual(self.get("/api/test-results"), [])
        # Vyslovna volba: zapise, oznaci v textu a vysledek stare sady i brana jsou nejvys partial.
        out = io.StringIO()
        with contextlib.redirect_stdout(out):
            code = entry.main(["junit", "--project", str(self.config), "beh stary", "core", str(folder), "--allow-stale"])
        self.assertEqual((code, out.getvalue().strip()), (0, "vysledky testu: 2 sad zapsano, brana tests: partial"))
        rows = {row["target"]: row for row in self.get("/api/test-results")}
        self.assertEqual((rows["novy"]["status"], rows["stary"]["status"]), ("pass", "partial"))
        self.assertIn("VYSLEDEK ZE SOUBORU STARSIHO NEZ COMMIT (--allow-stale)", rows["stary"]["text"])
        self.assertNotIn("STARSIHO", rows["novy"]["text"])
        gate = self.get("/api/gates")[0]
        self.assertEqual(gate["status"], "partial")
        self.assertIn("VYSLEDEK ZE SOUBORU STARSIHO NEZ COMMIT (--allow-stale): b.xml", gate["text"])
        # Stary soubor se selhanim zustava fail i s volbou.
        failed = self.xml("spatne.xml", '<testsuite name="rozbite" tests="2" failures="1"/>')
        os.utime(failed, (commit_time - 60, commit_time - 60))
        self.assertEqual(provision.import_junit(self.config, "beh", "core", failed, allow_stale=True), ("fail", 1))
        # Cerstvy soubor (zmeneny po commitu, i ve stejne sekunde) projde beze zmeny a bez poznamky.
        os.utime(report, (commit_time, commit_time))
        self.assertEqual(provision.import_junit(self.config, "beh novy", "core", report), ("pass", 1))
        row = self.get("/api/test-results")[0]
        self.assertEqual((row["run"], row["status"]), ("beh novy", "pass"))
        self.assertNotIn("STARSIHO", row["text"])
        self.assertNotIn("NEOVERENO", row["text"])
        self.assertEqual(self.get("/api/gates")[0]["status"], "pass")

    def test_repository_without_a_commit_does_not_block_but_says_so(self):
        """Bez gitu nebo bez commitu se stari overit neda: zapis probehne a text to rekne."""
        self.init()
        self.start()
        report = self.xml("vysledky.xml", '<testsuite name="core" tests="4"/>')
        os.utime(report, (1_000_000_000, 1_000_000_000))
        self.assertIsNone(provision.head_commit_time(self.repo))  # slozka neni repozitar
        self.assertEqual(provision.import_junit(self.config, "bez gitu", "core", report), ("pass", 1))
        self.assertIn("STARI SOUBORU NEOVERENO", self.get("/api/test-results")[0]["text"])
        self.assertIn("STARI SOUBORU NEOVERENO", self.get("/api/gates")[0]["text"])
        self.git("init", "-q")  # repozitar bez commitu
        self.assertIsNone(provision.head_commit_time(self.repo))
        self.assertEqual(provision.import_junit(self.config, "bez commitu", "core", report), ("pass", 1))
        self.assertIn("STARI SOUBORU NEOVERENO", self.get("/api/test-results")[0]["text"])
        with mock.patch.object(provision.subprocess, "run", side_effect=OSError("git neni")):
            self.assertIsNone(provision.head_commit_time(self.repo))

    def test_zero_tests_is_fail_and_command_line_returns_one(self):
        self.init()
        self.start()
        empty = self.xml("prazdne.xml", '<testsuite name="nic" tests="0"/>')
        code = entry.main(["junit", "--project", str(self.config), "beh", "core", str(empty)])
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
        # Obsazeny port zjistuje spoustec sam (socket); zadny vnejsi nastroj k tomu neni potreba.
        self.assertNotIn("lsof", rows)
        self.assertEqual({tool for tool, (_found, required) in rows.items() if required}, {"python", "git"})

    def test_command_line_returns_error_code_on_problem(self):
        self.assertEqual(entry.main(["init", "--target", str(self.repo), "--title", "Ukázka", "--port", "18000"]), 0)
        self.assertEqual(entry.main(["check", "--project", str(self.config)]), 0)
        (self.repo / "docs" / "wip.md").unlink()
        self.assertEqual(entry.main(["check", "--project", str(self.config)]), 1)
        self.assertEqual(entry.main(["init", "--target", str(self.repo / "neni"), "--title", "x", "--port", "18000"]), 1)


class ClientConfigTest(ProvisionCase):
    """Klient s ITHACA_ORCH_CONFIG: adresa a nazev z project.json, zadne zkouseni cizich portu."""

    def run_client(self, *arguments, config=None, extra=None):
        env = {key: value for key, value in os.environ.items() if not key.startswith("ITHACA_ORCH_")}
        env["ITHACA_ORCH_CONFIG"] = str(config or self.config)
        env["ITHACA_ORCH_ACTOR"] = "koordinator"
        env.update(extra or {})
        return subprocess.run([sys.executable, str(CLIENT), *arguments], capture_output=True, text=True, env=env)

    def test_reads_and_writes_through_config(self):
        self.init()
        self.start()
        done = self.run_client("meta")
        self.assertEqual(done.returncode, 0, done.stderr)
        self.assertEqual(json.loads(done.stdout)["project"]["title"], "Ukázka – projekt")
        done = self.run_client("post", "journal", "section=main", "status=started", "text=Začínám", "commit=0123abc")
        self.assertEqual(done.returncode, 0, done.stderr)
        row = self.get("/api/journal")[0]
        self.assertEqual((row["agent"], row["commit"]), ("koordinator", "0123abc"))  # jmeno doplnil server
        # Historie zmen zaznamu pres klienta.
        task = json.loads(self.run_client("post", "backlog", "title=Úkol").stdout)
        self.assertEqual(self.run_client("patch", "backlog", str(task["id"]), "status=accepted", "commit=0123abc").returncode, 0)
        history = json.loads(self.run_client("history", "backlog", str(task["id"])).stdout)
        self.assertEqual([(h["field"], h["new"]) for h in history], [("status", "accepted"), ("commit", "0123abc")])

    def test_write_without_actor_prints_the_refusal_and_returns_one(self):
        self.init()
        self.start()
        done = self.run_client("post", "journal", "section=main", "text=Kdo jsem?", extra={"ITHACA_ORCH_ACTOR": ""})
        self.assertEqual(done.returncode, 1)
        answer = json.loads(done.stdout)["error"]
        for fragment in ("zapis bez jmena odmitnut", "ITHACA_ORCH_ACTOR", "koordinator (koordinator)", "agent-core (usek core)",
                         "review-<jmeno>", "generator"):
            self.assertIn(fragment, answer)
        self.assertNotIn("zapisujici 'agent'", answer)
        # Klient rekne sam, ze promenna neni nastavena, driv nez vypise odpoved serveru; stejne bez promenne uplne.
        self.assertIn("promenna ITHACA_ORCH_ACTOR neni nastavena", done.stderr.splitlines()[0])
        self.assertIn("export ITHACA_ORCH_ACTOR=<jmeno>", done.stderr)
        self.assertIn("CHYBA 403", done.stderr)
        env = {key: value for key, value in os.environ.items() if not key.startswith("ITHACA_ORCH_")}
        unset = subprocess.run([sys.executable, str(CLIENT), "patch", "backlog", "1", "status=in_progress"],
                               capture_output=True, text=True, env=dict(env, ITHACA_ORCH_CONFIG=str(self.config)))
        self.assertEqual(unset.returncode, 1)
        self.assertIn("promenna ITHACA_ORCH_ACTOR neni nastavena", unset.stderr)
        # Cteni jmeno nepotrebuje a nic nehlasi; nezname jmeno ma dal puvodni zpravu.
        reading = self.run_client("summary", extra={"ITHACA_ORCH_ACTOR": ""})
        self.assertEqual((reading.returncode, reading.stderr), (0, ""))
        unknown = self.run_client("post", "journal", "section=main", "text=x", extra={"ITHACA_ORCH_ACTOR": "nekdo"})
        self.assertIn("zapisujici 'nekdo' nema v projektu zadnou roli", json.loads(unknown.stdout)["error"])
        self.assertNotIn("neni nastavena", unknown.stderr)
        self.assertEqual(self.get("/api/journal"), [])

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

    def test_localize_makes_a_project_owned_instance_that_the_wrapper_prefers(self):
        self.init()
        self.git("init", "-q")
        self.assertEqual(self.help_lines(self.repo)["knihovna"], str(LIBRARY))
        env = {key: value for key, value in os.environ.items() if key not in ("ORCH_DATA_DIR", "ITHACA_ORCH_CONFIG", "ITHACA_LIB")}
        run = str(self.repo / "project-web" / "run.sh")
        done = subprocess.run(["bash", run, "localize"], capture_output=True, text=True, env=env)
        self.assertEqual(done.returncode, 0, done.stdout + done.stderr)
        local = self.repo / "project-web" / "orchestrator"
        for name in ("orchestrator.py", "server.py", "AGENTS.md", "templates/run.sh.tmpl", "static/app.js", "tests/test_api.py"):
            self.assertTrue((local / name).is_file(), name)
        self.assertFalse(list(local.rglob("__pycache__")))
        origin = (local / "ORIGIN").read_text(encoding="utf-8")
        self.assertIn("do ithaca-lib se necommituji", origin)
        self.assertNotIn(str(LIBRARY), origin)  # zadna cesta stroje v souboru, ktery se commituje
        self.assertIn("necommituji", done.stdout)
        # Obal od ted pouziva mistni instanci (i bez souboru .ithaca-lib) a prikazy funguji dal.
        self.assertEqual(self.help_lines(self.repo)["knihovna"], str(self.repo / "project-web"))
        (self.repo / "project-web" / ".ithaca-lib").unlink()
        self.assertEqual(self.help_lines(self.repo)["knihovna"], str(self.repo / "project-web"))
        done = subprocess.run(["bash", run, "check"], capture_output=True, text=True, env=env)
        self.assertEqual(done.returncode, 0, done.stdout + done.stderr)
        # Uprava mistni instance se projevi; knihovna zustava beze zmeny.
        entry_file = local / "orchestrator.py"
        entry_file.write_text(entry_file.read_text(encoding="utf-8").replace("Orchestrator: pasivni projektovy portal", "Mistni orchestrator projektu"), encoding="utf-8")
        done = subprocess.run(["bash", run, "help"], capture_output=True, text=True, env=env)
        self.assertIn("Mistni orchestrator projektu", done.stdout)
        # Lint projektu mistni instanci nekontroluje (slozka portalu je vynechana) a kopie se neprepise.
        done = subprocess.run(["bash", run, "lint"], capture_output=True, text=True, env=env)
        self.assertEqual(done.returncode, 0, done.stdout + done.stderr)
        done = subprocess.run(["bash", run, "localize"], capture_output=True, text=True, env=env)
        self.assertEqual(done.returncode, 1)
        self.assertIn("mistni instance uz existuje", done.stdout + done.stderr)
        self.assertIn("Mistni orchestrator projektu", entry_file.read_text(encoding="utf-8"))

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
        self.assertEqual(main["knihovna"], str(LIBRARY))
        # Datova slozka je v .gitignore slozky portalu.
        ignored = (self.repo / "project-web" / ".gitignore").read_text(encoding="utf-8")
        self.assertIn(".data/", ignored)
        self.assertIn(".ithaca-lib", ignored)
        self.assertFalse((linked / "project-web" / ".ithaca-lib").exists())  # worktree ho nema, cte hlavni checkout
        # Obal jen predava prikazy vstupnimu bodu: napoveda je jeho (i bez prikazu), status z worktree
        # ukazuje tutez datovou slozku a konfiguraci sveho checkoutu.
        env = {key: value for key, value in os.environ.items() if key not in ("ORCH_DATA_DIR", "ITHACA_ORCH_CONFIG", "ITHACA_LIB")}
        for arguments in (["help"], []):
            done = subprocess.run(["bash", str(linked / "project-web" / "run.sh"), *arguments], capture_output=True, text=True, env=env)
            self.assertEqual(done.returncode, 0, done.stderr)
            for command in entry.COMMANDS:
                self.assertRegex(done.stdout, r"(?m)^  %s +\S" % command)
        for checkout in (self.repo, linked):
            done = subprocess.run(["bash", str(checkout / "project-web" / "run.sh"), "status"], capture_output=True, text=True, env=env)
            self.assertEqual((done.returncode, done.stderr), (1, ""))  # portal nebezi: kod 1 bez chybove zpravy
            self.assertIn("nebezi", done.stdout)
            self.assertIn("data: " + main["data"], done.stdout)
            self.assertIn(f"projekt: {checkout / 'project-web' / 'project.json'}", done.stdout)

    def test_check_and_doctor_run_through_wrapper(self):
        self.init()
        env = dict(os.environ, ITHACA_LIB=str(LIBRARY))
        done = subprocess.run(["bash", str(self.repo / "project-web" / "run.sh"), "check"], capture_output=True, text=True, env=env)
        self.assertEqual(done.returncode, 0, done.stdout + done.stderr)
        self.assertIn("kontrola kostry: OK", done.stdout)
        done = subprocess.run(["bash", str(self.repo / "project-web" / "run.sh"), "neznamy"], capture_output=True, text=True, env=env)
        self.assertEqual(done.returncode, 1)
        # lint: soubor bez hlavicky je chyba, s hlavickou projde (mapa vrstev je zatim prazdna).
        run = str(self.repo / "project-web" / "run.sh")
        source = self.repo / "src" / "store.py"
        source.parent.mkdir()
        source.write_text("x = 1\n", encoding="utf-8")
        done = subprocess.run(["bash", run, "lint"], capture_output=True, text=True, env=env)
        self.assertEqual(done.returncode, 1, done.stdout + done.stderr)
        source.write_text('"""Uloziste.\n\n@component store\n@purpose Uklada zaznamy.\n@depends -\n"""\n\n\nclass Store:\n    def open(self, path):\n        return path\n', encoding="utf-8")
        done = subprocess.run(["bash", run, "lint"], capture_output=True, text=True, env=env)
        self.assertEqual(done.returncode, 0, done.stdout + done.stderr)
        # Mapa pro lint se generuje z navrhu (run.sh layers): skript portalu ani knihovna v deps/ se
        # nekontroluji, i kdyz v mape nejsou; zakazana zavislost je chyba.
        modules = [{"id": "store", "layer": "core"}, {"id": "service", "layer": "service", "depends_on": ["store"]}]
        self.write_design("core", modules, lint_extra={"tests": ["store"]})
        layers = self.repo / "docs" / "layers.json"
        done = subprocess.run(["bash", run, "check"], capture_output=True, text=True, env=env)
        self.assertEqual(done.returncode, 1, done.stdout + done.stderr)
        self.assertIn("project-web/run.sh layers", done.stdout)
        done = subprocess.run(["bash", run, "layers"], capture_output=True, text=True, env=env)
        self.assertEqual(done.returncode, 0, done.stdout + done.stderr)
        self.assertIn("3 komponent (zapsano)", done.stdout)
        self.assertEqual(json.loads(layers.read_text(encoding="utf-8")), {"service": ["store"], "store": [], "tests": ["store"]})
        done = subprocess.run(["bash", run, "check"], capture_output=True, text=True, env=env)
        self.assertEqual(done.returncode, 0, done.stdout + done.stderr)
        vendored = self.repo / "deps" / "ithaca-lib" / "tools" / "bez_hlavicky.py"
        vendored.parent.mkdir(parents=True)
        vendored.write_text("x = 1\n", encoding="utf-8")
        done = subprocess.run(["bash", run, "lint"], capture_output=True, text=True, env=env)
        self.assertEqual(done.returncode, 0, done.stdout + done.stderr)
        service = self.repo / "src" / "service.py"
        # Tvar hlavicky s komentarem '#', jak ho uvadi docs/bootstrap.md.
        service.write_text("# @component service\n# @purpose Pouziva uloziste.\n# @depends store\n", encoding="utf-8")
        self.assertIn("# @depends -", (self.repo / "docs" / "bootstrap.md").read_text(encoding="utf-8"))
        # Test neni modul navrhu: jeho komponenta je v lint_extra.
        test_file = self.repo / "tests" / "test_store.py"
        test_file.parent.mkdir()
        test_file.write_text("# @component tests\n# @purpose Testy uloziste.\n# @depends store\n", encoding="utf-8")
        done = subprocess.run(["bash", run, "lint"], capture_output=True, text=True, env=env)
        self.assertEqual(done.returncode, 0, done.stdout + done.stderr)
        self.write_design("core", [modules[0], {"id": "service", "layer": "service"}], lint_extra={"tests": ["store"]})
        subprocess.run(["bash", run, "layers"], capture_output=True, text=True, env=env, check=True)
        done = subprocess.run(["bash", run, "lint"], capture_output=True, text=True, env=env)
        self.assertEqual(done.returncode, 1, done.stdout + done.stderr)
        self.write_design("core", modules, lint_extra={"tests": ["store"]})
        subprocess.run(["bash", run, "layers"], capture_output=True, text=True, env=env, check=True)
        # Architektura z kodu: jen komponenty projektu (ne skript portalu ani deps), nacte ji server bez chyb.
        steps = {name: (state, detail) for name, state, detail in
                 provision.import_all(self.config, self.data, library=LIBRARY)}
        self.assertEqual(steps["architektura z kodu"][0], "ok", steps)
        code, errors = architecture.merge_files(architecture.source_files(self.data, "code"), [])
        self.assertEqual(errors, [])
        self.assertEqual(sorted(module["id"] for module in code["modules"]), ["service", "store", "tests"])
        store = next(module for module in code["modules"] if module["id"] == "store")
        self.assertEqual([t["name"] for t in store["types"]], ["Store"])


if __name__ == "__main__":
    unittest.main()
