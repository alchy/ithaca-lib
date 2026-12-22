"""Testy vstupniho bodu: kazdy prikaz dojde ke sve funkci, chybne zadani skonci chybou s radou.

@component orchestrator/tests
@purpose Testy vstupniho bodu orchestrator.py (rozbor prikazove radky, predani modulum) a shody napovedy s navody.
@depends orchestrator
"""

import contextlib
import io
import json
import os
import re
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

HERE = Path(__file__).resolve().parent
TOOL = HERE.parent
sys.path.insert(0, str(TOOL))
import orchestrator as entry  # noqa: E402

EXPECTED_COMMANDS = ["serve", "start", "stop", "restart", "status", "open", "client", "init", "check", "import",
                     "layers", "lint", "junit", "backup", "localize", "doctor", "test", "help"]


class EntryCase(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.root = Path(self.tmp.name).resolve()
        self.config = self.root / "web" / "project.json"
        self.config.parent.mkdir()
        self.config.write_text(json.dumps({"title": "Vstupní bod", "sections": ["main"], "default_section": "main",
                                           "port": 18123, "repository_root": ".."}), encoding="utf-8")
        self.data = self.root / "data"
        # Prostredi testu: data mimo vychozi slozku, zadny projekt ani adresa z okoli.
        patcher = mock.patch.dict(os.environ, {"ORCH_DATA_DIR": str(self.data)})
        patcher.start()
        self.addCleanup(patcher.stop)
        for name in ("ORCH_PROJECT", "ITHACA_ORCH_CONFIG", "ITHACA_ORCH_URL"):
            os.environ.pop(name, None)

    def run_entry(self, *arguments):
        """Spusti vstupni bod v procesu testu; vraci (kod, standardni vystup, chybovy vystup)."""
        out, err = io.StringIO(), io.StringIO()
        with contextlib.redirect_stdout(out), contextlib.redirect_stderr(err):
            code = entry.main(list(arguments))
        return code, out.getvalue(), err.getvalue()

    def project(self, *arguments):
        return self.run_entry("--project", str(self.config), *arguments)


class DispatchTest(EntryCase):
    def test_command_table_is_the_documented_set(self):
        self.assertEqual(list(entry.COMMANDS), EXPECTED_COMMANDS)

    def test_service_commands_reach_the_launcher_with_the_project_target(self):
        calls = {"serve": ("serve", 0), "start": ("start", (11, True)), "stop": ("stop", ("stopped", 11)),
                 "restart": ("restart", 12), "open": ("open_browser", (11, True)),
                 "status": ("status", {"pid": None, "port_busy": False, "url": "u", "project": "p", "data": "d", "log": "l"})}
        for command, (function, result) in calls.items():
            with mock.patch.object(entry.launcher, function, return_value=result) as called:
                code, out, err = self.project(command)
            self.assertEqual(code, 1 if command == "status" else 0, (command, err))  # status: portal nebezi = kod 1
            called.assert_called_once()
            target = called.call_args.args[0]
            self.assertEqual((target.project, target.port, target.data), (self.config, 18123, self.data), command)
        # Projekt lze uvest i za prikazem a v promenne prostredi.
        with mock.patch.object(entry.launcher, "start", return_value=(11, False)) as called:
            code, out, _err = self.run_entry("start", "--project", str(self.config))
            self.assertEqual((code, out.strip()), (0, "orchestrator uz bezi (pid 11): http://127.0.0.1:18123"))
            with mock.patch.dict(os.environ, {"ORCH_PROJECT": str(self.config)}):
                self.assertEqual(self.run_entry("start")[0], 0)
        self.assertEqual(called.call_count, 2)

    def test_service_output_says_what_happened(self):
        with mock.patch.object(entry.launcher, "start", return_value=(11, True)):
            self.assertEqual(self.project("start")[1].strip(), "orchestrator bezi (pid 11): http://127.0.0.1:18123")
        with mock.patch.object(entry.launcher, "stop", return_value=("not_running", None)):
            self.assertEqual(self.project("stop")[1].strip(), "orchestrator nebezi")
        with mock.patch.object(entry.launcher, "stop", return_value=("foreign", 77)):
            self.assertIn("proces 77", self.project("stop")[1])
        # Zivy proces, ktery neodpovida: stop skonci kodem 1, rekne pid a co ma uzivatel udelat.
        with mock.patch.object(entry.launcher, "stop", return_value=("unresponsive", 78)):
            code, _out, err = self.project("stop")
        self.assertEqual(code, 1)
        for fragment in ("proces 78 z pid souboru zije", "neodpovedel", "Reseni:", "kill 78", "ps -p 78"):
            self.assertIn(fragment, err)
        # Status: kod 0 jen kdyz portal bezi; jinak 1 (i kdyz neodpovida), vypis zustava na standardnim vystupu.
        info = {"pid": 11, "unresponsive": None, "port_busy": False, "url": "http://127.0.0.1:18123", "project": "p", "data": "d", "log": "l"}
        with mock.patch.object(entry.launcher, "status", return_value=info):
            code, out, _err = self.project("status")
        self.assertEqual((code, out.splitlines()[0]), (0, "bezi: pid 11, http://127.0.0.1:18123"))
        with mock.patch.object(entry.launcher, "status", return_value=dict(info, pid=None)):
            code, out, _err = self.project("status")
        self.assertEqual((code, out.splitlines()[0]), (1, "nebezi"))
        with mock.patch.object(entry.launcher, "status", return_value=dict(info, pid=None, unresponsive=78, port_busy=True)):
            code, out, _err = self.project("status")
        self.assertEqual(code, 1)
        self.assertIn("nebezi (neodpovida): proces 78 z pid souboru zije", out)
        self.assertIn("kill 78", out)
        with mock.patch.object(entry.launcher, "start", side_effect=entry.launcher.LauncherError("port drzi jiny proces", "uvolni port")):
            code, _out, err = self.project("start")
        self.assertEqual(code, 1)
        self.assertIn("CHYBA: port drzi jiny proces", err)
        self.assertIn("Reseni: uvolni port", err)

    def test_client_arguments_pass_through_unchanged(self):
        for arguments in (["summary"], ["wait", "--since-id", "12", "--timeout", "600"], ["state", "app:api", ""],
                          ["post", "journal", "section=main", "text=--project neni volba"]):
            with mock.patch.object(entry.client, "main") as called, mock.patch.dict(os.environ, {}):
                code, _out, err = self.project("client", *arguments)
                self.assertEqual(code, 0, err)
                called.assert_called_once_with(arguments)
                self.assertEqual(os.environ["ITHACA_ORCH_CONFIG"], str(self.config))
        # Bez projektu klient bezi dal podle svych promennych (napr. ITHACA_ORCH_URL); konfiguraci mu nikdo nevnucuje.
        with mock.patch.object(entry.client, "main") as called, mock.patch.dict(os.environ, {}):
            self.assertEqual(self.run_entry("client", "meta")[0], 0)
            called.assert_called_once_with(["meta"])
            self.assertNotIn("ITHACA_ORCH_CONFIG", os.environ)
        # Projekt jen z ORCH_PROJECT neprepise adresu, kterou klientovi nekdo zadal primo.
        with mock.patch.object(entry.client, "main"), \
                mock.patch.dict(os.environ, {"ORCH_PROJECT": str(self.config), "ITHACA_ORCH_URL": "http://127.0.0.1:1"}):
            self.run_entry("client", "meta")
            self.assertNotIn("ITHACA_ORCH_CONFIG", os.environ)

    def test_init_and_doctor_need_no_project(self):
        with mock.patch.object(entry.provision, "init", return_value=(["a"], ["b"])) as called:
            code, out, err = self.run_entry("init", "--target", str(self.root), "--title", "Název", "--port", "18124",
                                            "--sections", "main, core", "--layers", "core,app", "--web-dir", "web2")
        self.assertEqual(code, 0, err)
        called.assert_called_once_with(str(self.root), "Název", ["main", "core"], 18124, "web2", ["core", "app"])
        self.assertIn("vytvoreno  a", out)
        self.assertIn("ponechano  b", out)
        self.assertIn("web2/run.sh doctor", out)
        # run.sh predava --project kazdemu prikazu; init a doctor ho prijmou a nepouziji.
        with mock.patch.object(entry.provision, "init", return_value=([], [])) as called:
            self.assertEqual(self.project("init", "--target", str(self.root), "--title", "x", "--port", "18124")[0], 0)
        called.assert_called_once_with(str(self.root), "x", ["main"], 18124, "project-web", [])
        rows = [("python >= 3.9", True, True, "k cemu"), ("dot", False, False, "plachty")]
        with mock.patch.object(entry.provision, "doctor", return_value=rows) as called:
            code, out, _err = self.run_entry("doctor")
            self.assertEqual(self.project("doctor")[0], 0)
        self.assertEqual((code, called.call_count), (0, 2))
        self.assertIn("chybi (volitelne)", out)
        with mock.patch.object(entry.provision, "doctor", return_value=[("git", False, True, "repozitar")]):
            code, out, _err = self.run_entry("doctor")
        self.assertEqual(code, 1)
        self.assertIn("CHYBI", out)

    def test_check_and_layers_reach_provision(self):
        with mock.patch.object(entry.provision, "check", return_value=[]) as check, \
                mock.patch.object(entry.provision, "unfilled", return_value=[("wip.md", 2)]):
            code, out, _err = self.project("check")
        check.assert_called_once_with(self.config)
        self.assertEqual(code, 0)
        self.assertIn("DOPLNIT: wip.md: 2 nevyplnenych mist", out)
        self.assertIn("kontrola kostry: OK", out)
        with mock.patch.object(entry.provision, "check", return_value=["chyba"]), \
                mock.patch.object(entry.provision, "unfilled", return_value=[]):
            code, out, _err = self.project("check")
        self.assertEqual(code, 1)
        self.assertIn("VAROVANI: chyba", out)
        with mock.patch.object(entry.provision, "write_layers", return_value=(Path("docs/layers.json"), 3, True)) as layers:
            code, out, _err = self.project("layers")
        layers.assert_called_once_with(self.config)
        self.assertEqual((code, out.strip()), (0, "mapa pro lint: layers.json, 3 komponent (zapsano)"))
        with mock.patch.object(entry.provision, "write_layers", side_effect=entry.provision.ProvisionError("navrh ma chyby")):
            code, _out, err = self.project("layers")
        self.assertEqual(code, 1)
        self.assertIn("CHYBA: navrh ma chyby", err)

    def test_import_and_backup_use_the_shared_data_folder(self):
        steps = [("navrh architektury", "ok", "1 souboru"), ("faze", "vynechano", "portal nebezi")]
        with mock.patch.object(entry.provision, "import_all", return_value=steps) as called:
            code, out, _err = self.project("import")
        called.assert_called_once_with(self.config, self.data, entry.LIBRARY)
        self.assertEqual(code, 0)
        self.assertIn("vynechano  faze: portal nebezi", out)
        with mock.patch.object(entry.provision, "import_all", return_value=[("faze", "CHYBA", "x")]) as called:
            code, _out, _err = self.project("import", "--library", "/jina/knihovna")
        called.assert_called_once_with(self.config, self.data, "/jina/knihovna")
        self.assertEqual(code, 1)
        with mock.patch.object(entry.provision, "backup", return_value=Path("/zaloha")) as called:
            code, out, _err = self.project("backup")
            self.project("backup", str(self.root / "cil"))
        self.assertEqual((code, out.strip()), (0, "zaloha: /zaloha"))
        self.assertEqual(called.call_args_list, [mock.call(self.config, self.data, None),
                                                 mock.call(self.config, self.data, str(self.root / "cil"))])
        # Bez ORCH_DATA_DIR plati data_dir z project.json, jinak slozka .orchestrator vedle nej.
        with mock.patch.dict(os.environ, {}), mock.patch.object(entry.provision, "backup", return_value=Path("/z")) as called:
            del os.environ["ORCH_DATA_DIR"]
            self.project("backup")
        called.assert_called_once_with(self.config, self.config.parent / ".orchestrator", None)

    def test_lint_builds_arguments_from_the_project(self):
        source = self.root / "src" / "store.py"
        source.parent.mkdir()
        source.write_text("x = 1\n", encoding="utf-8")
        exclude = ",".join(entry.provision.CODE_EXCLUDE + ["web"])
        with mock.patch.object(entry.codemap, "main", side_effect=SystemExit(1)) as called:
            code, _out, _err = self.project("lint")
        called.assert_called_once_with(["--root", str(self.root), "--lint", "--exclude", exclude])
        self.assertEqual(code, 1)
        # S neprazdnou mapou vrstev se kontroluji i zavislosti; dalsi volby jdou nastroji.
        layers = self.root / "docs" / "layers.json"
        layers.parent.mkdir()
        layers.write_text("{}\n", encoding="utf-8")
        with mock.patch.object(entry.codemap, "main", side_effect=SystemExit(0)) as called:
            self.assertEqual(self.project("lint")[0], 0)
        self.assertNotIn("--layers", called.call_args.args[0])
        layers.write_text('{"store": []}\n', encoding="utf-8")
        with mock.patch.object(entry.codemap, "main", side_effect=SystemExit(0)) as called:
            self.assertEqual(self.run_entry("lint", "--project", str(self.config), "--depth", "3")[0], 0)
        called.assert_called_once_with(["--root", str(self.root), "--lint", "--exclude", exclude,
                                        "--layers", str(layers), "--depth", "3"])
        # Skutecny beh: soubor bez hlavicky je chyba (kod 1), s hlavickou projde.
        code, out, _err = self.project("lint")
        self.assertEqual(code, 1, out)
        self.assertIn("1 chyb", out)
        source.write_text('"""Uloziste.\n\n@component store\n@purpose Uklada.\n@depends -\n"""\n', encoding="utf-8")
        code, out, _err = self.project("lint")
        self.assertEqual(code, 0, out)

    def test_junit_takes_run_section_and_path(self):
        with mock.patch.object(entry.provision, "import_junit", return_value=("pass", 2)) as called:
            code, out, _err = self.project("junit", "beh 1", "main", "vysledky.xml", "--feature", "APP-01",
                                           "--platform", "ios", "--command", "ctest --output-junit vysledky.xml")
        called.assert_called_once_with(self.config, "beh 1", "main", "vysledky.xml", "APP-01", "ios",
                                       "ctest --output-junit vysledky.xml", False)
        self.assertEqual((code, out.strip()), (0, "vysledky testu: 2 sad zapsano, brana tests: pass"))
        with mock.patch.object(entry.provision, "import_junit", return_value=("fail", 1)) as called:
            self.assertEqual(self.project("junit", "beh", "main", "x.xml")[0], 1)
        called.assert_called_once_with(self.config, "beh", "main", "x.xml", "", "", "", False)
        with mock.patch.object(entry.provision, "import_junit", return_value=("partial", 1)) as called:
            self.assertEqual(self.project("junit", "beh", "main", "x.xml", "--allow-stale")[0], 0)
        called.assert_called_once_with(self.config, "beh", "main", "x.xml", "", "", "", True)
        # Odmitnuty stary soubor: kod 1 a zprava, co udelat.
        refusal = entry.provision.ProvisionError("soubor s vysledky je starsi nez posledni commit; spust testy znovu")
        with mock.patch.object(entry.provision, "import_junit", side_effect=refusal):
            code, _out, err = self.project("junit", "beh", "main", "x.xml")
        self.assertEqual(code, 1)
        self.assertIn("CHYBA: soubor s vysledky je starsi", err)
        # Napoveda rika, ze --command testy nespousti.
        out = io.StringIO()
        with contextlib.redirect_stdout(out), self.assertRaises(SystemExit):
            entry.main(["junit", "--help"])
        self.assertIn("NESPOUSTI", out.getvalue())
        self.assertIn("--allow-stale", out.getvalue())
        with contextlib.redirect_stderr(io.StringIO()), self.assertRaises(SystemExit):
            entry.main(["--project", str(self.config), "junit", "beh", "main"])

    def test_test_runs_the_suite_and_the_lint_of_the_tool(self):
        with mock.patch.object(entry.subprocess, "call", return_value=0) as called:
            code, out, _err = self.run_entry("test")
        self.assertEqual(code, 0)
        self.assertIn("testy: OK, lint: OK", out)
        suite, lint = [call.args[0] for call in called.call_args_list]
        self.assertEqual(suite, [sys.executable, "-m", "unittest", "discover", "-s", str(TOOL / "tests")])
        self.assertEqual(lint, [sys.executable, str(TOOL / "codemap.py"), "--root", str(TOOL), "--lint",
                                "--layers", str(TOOL / "layers.json")])
        with mock.patch.object(entry.subprocess, "call", side_effect=[0, 1]):
            code, out, _err = self.run_entry("test")
        self.assertEqual(code, 1)
        self.assertIn("lint: CHYBA", out)
        with mock.patch.object(entry.subprocess, "call", side_effect=[1, 0]) as called:
            self.assertEqual(self.project("test", "-v")[0], 1)
        self.assertEqual(called.call_args_list[0].args[0][-1], "-v")

    def test_own_layers_cover_every_component_of_the_tool(self):
        """Mapa vrstev nastroje (prikaz test) zna vsechny komponenty jeho zdrojovych souboru."""
        layers = json.loads((TOOL / "layers.json").read_text(encoding="utf-8"))
        errors, _warnings = entry.codemap.lint(TOOL, 2, set(entry.codemap.DEFAULT_EXCLUDE), layers)
        self.assertEqual(errors, [])
        self.assertEqual(layers["orchestrator/tests"], ["orchestrator"])


class UsageTest(EntryCase):
    def test_help_lists_every_command(self):
        for arguments in ((), ("help",), ("--help",), ("-h",)):
            code, out, err = self.run_entry(*arguments)
            self.assertEqual((code, err), (0, ""), arguments)
            listed = re.findall(r"^  ([a-z]+) +\S", out.split("Prikazy:")[1], re.M)
            self.assertEqual(listed, EXPECTED_COMMANDS, arguments)
            self.assertIn("--project <project.json>", out)
            self.assertIn("ORCH_PROJECT", out)
            self.assertIn("Python 3.9+", out)
            self.assertNotIn("knihovna:", out)
        # S projektem navic cesta ke knihovne a datova slozka (tak ji ukazuje project-web/run.sh help).
        code, out, _err = self.project("help")
        self.assertEqual(code, 0)
        self.assertIn(f"knihovna: {TOOL.parent}", out)
        self.assertIn(f"data: {self.data}", out)

    def test_unknown_command_and_bad_options_fail_with_a_hint(self):
        code, out, err = self.run_entry("neznamy")
        self.assertEqual((code, out), (1, ""))
        self.assertIn("CHYBA: neznamy prikaz: neznamy", err)
        self.assertIn("orchestrator.py help", err)
        # Stare jmeno prikazu (run, clean) uz neexistuje.
        for removed in ("run", "clean"):
            self.assertEqual(self.project(removed)[0], 1)
        code, _out, err = self.run_entry("--project")
        self.assertEqual(code, 1)
        self.assertIn("--project bez souboru", err)
        code, _out, err = self.run_entry("--neni", "status")
        self.assertEqual(code, 1)
        self.assertIn("neznama volba", err)

    def test_project_commands_without_project_explain_what_to_pass(self):
        for command in ("serve", "start", "stop", "restart", "status", "open", "check", "import", "layers", "lint", "backup"):
            code, _out, err = self.run_entry(command)
            self.assertEqual(code, 1, command)
            self.assertIn(f"prikaz {command} potrebuje projekt", err)
            self.assertIn("--project <cesta>/project.json", err)
        code, _out, err = self.run_entry("junit", "beh", "main", "x.xml")
        self.assertEqual(code, 1)
        self.assertIn("potrebuje projekt", err)
        code, _out, err = self.run_entry("--project", str(self.root / "neni.json"), "check")
        self.assertEqual(code, 1)
        self.assertIn("neexistuje", err)


class GuideTest(unittest.TestCase):
    """Navody a obal projektu se nesmi rozejit se vstupnim bodem."""

    def test_readme_table_names_every_command(self):
        text = (TOOL / "README.md").read_text(encoding="utf-8")
        for command in EXPECTED_COMMANDS:
            self.assertRegex(text, r"\| `%s[` ]" % command, command)
        self.assertIn("Python 3.9", text)
        self.assertIn("standardní knihovn", text)
        self.assertIn("(AGENTS.md)", text)

    def test_guides_state_the_rules_a_tester_missed(self):
        """Vety, ktere tester v navodech nenasel: kazda ma byt tam, kde ji agent hleda."""
        read = lambda name: (TOOL / name).read_text(encoding="utf-8")  # noqa: E731
        agents, readme, api = read("AGENTS.md"), read("README.md"), read("docs/api.md")
        guide, bootstrap = read("templates/portal-agents.md.tmpl"), read("templates/bootstrap.md.tmpl")
        features, checks = read("templates/features.md.tmpl"), read("templates/checks.md.tmpl")
        # Id faze je id z vypisu streamu, ne klic z roadmap.json; a jak ho zjistit.
        for text in (agents, guide, bootstrap, api, read("templates/plans-README.md.tmpl")):
            self.assertRegex(text, r"ne `key`\s+z(e souboru| `docs/roadmap.json`)")
            self.assertIn("list streams order=asc", text)
        # Kde je zapsany port a kdo doplnuje mista v kapitole 0.
        for text in (agents, readme, guide):
            self.assertRegex(text, r"klíč(e)? `port`\s+v\s+`[\w{}-]+/project.json`")
            self.assertRegex(text, r"popisu\s+repozitáře \(README\)")
            self.assertRegex(text, r"po\s+dotazu\s+na\s+uživatele")
        # Navratovy kod prikazu status a spojeni se start.
        for text in (agents, readme, api, guide):
            self.assertRegex(text, r"status \\?\|\\?\| \S*run\.sh start")
        # junit testy nespousti, --command se jen zaznamena, stary soubor se odmitne.
        for text in (readme, api, guide, checks):
            self.assertRegex(text, r"(?i)testy\*{0,2} \*{0,2}nespouští")
            self.assertIn("--allow-stale", text)
            self.assertRegex(text, r"starší než (čas )?posledn\w+ commit")
        # Predani jen s commitem, overeni jen s dukazem, zmena rozhodnuti novym rozhodnutim.
        for text in (agents, api, guide):
            self.assertRegex(text, r"(?s)handed_over.{0,160}commit")
            self.assertRegex(text, r"(?s)verified.{0,200}evidence")
            self.assertIn("supersedes=<id", text)
        # Co znamenaji radky Aplikace a Oblast, s prikladem.
        self.assertRegex(features, r"(?s)`Aplikace` je volný text.*\(např\..*`Oblast` je také volný text.*\(např\.")
        # Prazdny soubor hlavicku nema; soubor s kodem v balicku nese komponentu modulu.
        self.assertIn("Prázdný soubor hlavičku nemá", bootstrap)
        self.assertIn("nese komponentu modulu", bootstrap)
        # Vystupy testu obsahuji jmeno stroje a nepatri do gitu.
        for text in (agents, guide, checks):
            self.assertRegex(text, r"(?s)build/.{0,200}jméno stroje")
        # lint_extra a repo_tree: kam patri a jak vypadaji.
        self.assertIn('{"path": "<složka od kořene repa>", "purpose": "<k čemu je>", "module_id": "<id modulu>"}', bootstrap)
        self.assertIn("do souboru výchozího úseku", bootstrap)
        # Nazev zpravy pro zapis bez jmena.
        for text in (agents, readme, api, guide):
            self.assertIn("zapis bez jmena odmitnut", text)
        self.assertNotIn("posílá klient `agent`", api)

    def test_wrapper_template_passes_every_command_to_the_entry_point(self):
        text = (TOOL / "templates" / "run.sh.tmpl").read_text(encoding="utf-8")
        self.assertIn('exec python3 "$LIB/orchestrator/orchestrator.py" --project "$CONFIG" "$@"', text)
        self.assertNotIn("case \"$command\"", text)
        for name in ("ITHACA_LIB", ".ithaca-lib", "deps/ithaca-lib", "../ithaca-lib", "ORCH_DATA_DIR", "ITHACA_ORCH_CONFIG"):
            self.assertIn(name, text)
        # Mistni instance projektu (prikaz localize) ma prednost pred knihovnou, jen ITHACA_LIB ji prebije.
        self.assertIn('for candidate in "${ITHACA_LIB:-}" "$HERE" ', text)

    def test_guides_say_how_a_project_adapts_the_tool(self):
        agents = (TOOL / "AGENTS.md").read_text(encoding="utf-8")
        readme = (TOOL / "README.md").read_text(encoding="utf-8")
        guide = (TOOL / "templates" / "portal-agents.md.tmpl").read_text(encoding="utf-8")
        for text in (agents, readme, guide):
            self.assertIn("localize", text)
            self.assertIn("ithaca-lib", text)
            self.assertRegex(text, r"(?s)[Dd]o ithaca-lib se.{0,40}necommituj")

    def test_removed_pieces_are_gone(self):
        library = TOOL.parent
        for removed in ("orchestrator-run.sh", "orchestrator/requirements.txt", "tools/codemap.py",
                        "tools/tests/test_codemap.py", "docs/orchestrator-api.md", "3rd-party/mermaid"):
            self.assertFalse((library / removed).exists(), removed)
        for present in ("codemap.py", "launcher.py", "docs/api.md", "docs/web.md", "static/vendor/mermaid/mermaid.min.js",
                        "static/vendor/mermaid/LICENSE"):
            self.assertTrue((TOOL / present).is_file(), present)

    def test_links_between_the_guides_resolve(self):
        """Kazdy relativni odkaz v navodech nastroje vede na existujici soubor a nadpis."""
        def anchor(heading):
            return re.sub(r"[^\w\s-]", "", heading.strip().lower()).replace(" ", "-")

        documents = [TOOL / "README.md", TOOL / "AGENTS.md", TOOL / "docs" / "api.md", TOOL / "docs" / "web.md"]
        broken = []
        for document in documents:
            for link in re.findall(r"\]\(([^)\s]+)\)", document.read_text(encoding="utf-8")):
                if link.startswith(("http://", "https://")):
                    continue
                name, _separator, fragment = link.partition("#")
                target = (document.parent / name).resolve() if name else document
                if not target.is_file():
                    broken.append(f"{document.name}: {link}")
                elif fragment:
                    headings = [anchor(line.lstrip("#")) for line in target.read_text(encoding="utf-8").splitlines()
                                if line.startswith("#")]
                    if fragment not in headings:
                        broken.append(f"{document.name}: {link}")
        self.assertEqual(broken, [])

    def test_guides_do_not_mention_removed_paths(self):
        removed = ("orchestrator-run.sh", "tools/codemap.py", "orchestrator-api.md", "requirements.txt", "lsof",
                   "provision.py init", "provision.py doctor", "run.sh run", "run.sh mockups")
        names = ["README.md", "AGENTS.md", "docs/api.md", "docs/web.md"] + \
                [path.relative_to(TOOL).as_posix() for path in sorted((TOOL / "templates").glob("*.tmpl"))]
        found = [f"{name}: {text}" for name in names for text in removed
                 if text in (TOOL / name).read_text(encoding="utf-8")]
        self.assertEqual(found, [])


if __name__ == "__main__":
    unittest.main()
