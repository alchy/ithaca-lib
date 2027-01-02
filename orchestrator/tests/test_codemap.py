"""Testy generatoru mapy kodu a lintu hlavicek.

@component orchestrator/tests
@purpose Testy generatoru mapy kodu a lintu hlavicek a zavislosti.
@depends orchestrator
"""

import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent))
import codemap  # noqa: E402

EXCLUDE = set(codemap.DEFAULT_EXCLUDE)


def write(root, relative, text):
    path = root / relative
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(text, encoding="utf-8")


class CodemapTest(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.root = Path(self.tmp.name)
        write(self.root, "src/core/log.h", "// @component core\n// @purpose Logger.\n// @depends -\nvoid logInfo(const char* text);\n")
        write(self.root, "src/gui/window.cpp",
              "// @component gui\n// @purpose Okno.\n// @depends core\n// @thread gui\n#include \"core/log.h\"\nvoid openWindow() {\n}\n")

    def tearDown(self):
        self.tmp.cleanup()

    def test_header_component_and_edge_in_diagram(self):
        outputs = codemap.generate(self.root, "test", 2, EXCLUDE)
        self.assertIn("gui.md", outputs)
        self.assertIn("openWindow()", outputs["gui.md"])
        self.assertIn("n_src_gui_window_cpp --> n_src_core_log_h", outputs["gui.md"])
        self.assertIn("n_gui -->|1| n_core", outputs["overview.md"])
        self.assertIn("| gui |", outputs["gui.md"])  # sloupec Vlakno

    def test_emit_architecture(self):
        write(self.root, "src/core/store.h",
              "// @component core\n// @purpose Uloziste.\n// @depends -\nclass Store;\nclass Store {\npublic:\n"
              "    Result open(Path path);\n    void close();\nprivate:\n    void secret();\n};\nstruct Options {\n    int size() const;\n};\n")
        write(self.root, "apps/android/Chat.kt",
              "// @component chat-android\n// @depends core\nclass ChatPort {\n    fun send(text: String): Boolean {\n    }\n"
              "    private fun hidden() {}\n}\nfun topLevel() {}\n")
        write(self.root, "tools/run.py", "# @component tools\nclass Runner:\n    def start(self):\n        pass\n"
              "    def _hidden(self):\n        pass\ndef main():\n    pass\n")
        data = codemap.emit_architecture(self.root, 2, EXCLUDE, {"core": [], "gui": ["core"]})
        modules = {m["id"]: m for m in data["modules"]}
        core = modules["core"]
        self.assertEqual(core["layer"], "L0")
        store = next(t for t in core["types"] if t["name"] == "Store")
        self.assertEqual([m["signature"] for m in store["methods"]], ["Result open(Path path)", "void close()"])
        options = next(t for t in core["types"] if t["name"] == "Options")
        self.assertEqual([m["signature"] for m in options["methods"]], ["int size() const"])
        chat = modules["chat-android"]
        self.assertEqual(chat["depends_on"], ["core"])
        self.assertEqual(chat["language"], "Kotlin")
        port = next(t for t in chat["types"] if t["name"] == "ChatPort")
        self.assertEqual([m["signature"] for m in port["methods"]], ["fun send(text: String): Boolean"])
        self.assertEqual(next(t for t in chat["types"] if t["kind"] == "file")["methods"], [{"signature": "fun topLevel() {}"}])
        runner = next(t for t in modules["tools"]["types"] if t["name"] == "Runner")
        self.assertEqual([m["signature"] for m in runner["methods"]], ["def start(self)"])
        self.assertIn("gui", modules)  # komponenta z hlavicky souboru window.cpp

    def test_emit_architecture_keeps_external_dependencies(self):
        write(self.root, "src/store/store.py",
              "# @component store\n# @purpose Uloziste.\n# @depends ithaca:core, sqlite:core, neznamy, :spatne, taky:\n")
        write(self.root, "src/service/service.py", "# @component service\n# @purpose Sluzba.\n# @depends store, ithaca:log\n")
        # Mapa vrstev z navrhu nese externi zavislosti jen jako hodnoty, ne jako klice.
        layers = {"store": ["ithaca:core", "sqlite:core"], "service": ["ithaca:log", "store"]}
        modules = {m["id"]: m for m in codemap.emit_architecture(self.root, 2, EXCLUDE, layers)["modules"]}
        self.assertEqual(modules["store"]["depends_on"], ["ithaca:core", "sqlite:core"])
        self.assertEqual(modules["service"]["depends_on"], ["store", "ithaca:log"])
        self.assertEqual((modules["store"]["layer"], modules["service"]["layer"]), ("L1", "L2"))
        self.assertTrue(codemap.is_external("ithaca:core"))
        self.assertFalse(any(codemap.is_external(name) for name in ("core", ":core", "ithaca:", "")))

    def test_undocumented_public_names_skip_tests(self):
        write(self.root, "src/doc/api.py", '"""@component doc"""\n\ndef bare():\n    pass\n\n\ndef told():\n    """Rika."""\n')
        write(self.root, "src/doc/tests/test_api.py", "def test_bare():\n    pass\n")
        missing = codemap.undocumented(self.root, EXCLUDE)
        self.assertEqual(["bare"], missing["src/doc/api.py"])
        self.assertNotIn("src/doc/tests/test_api.py", missing)

    def test_lint_clean(self):
        self.assertEqual(codemap.lint(self.root, 2, EXCLUDE, {}), ([], []))

    def test_lint_reports_missing_header_and_undeclared_dependency(self):
        write(self.root, "src/gui/bad.cpp", "#include \"core/log.h\"\n")
        write(self.root, "src/core/sneaky.cpp", "// @component core\n// @purpose X.\n// @depends -\n#include \"gui/window.h\"\n")
        write(self.root, "src/gui/window.h", "// @component gui\n// @purpose Okno.\n// @depends core\n")
        errors, warnings = codemap.lint(self.root, 2, EXCLUDE, {})
        self.assertTrue(any("bad.cpp" in e and "chybi" in e for e in errors))
        self.assertTrue(any("sneaky.cpp" in e and "'gui'" in e for e in errors))
        self.assertTrue(any("window.h" in w for w in warnings))  # deklarovana, ale nepouzita zavislost

    def test_empty_files_are_skipped_by_lint_map_and_architecture(self):
        """Prazdny soubor (napr. __init__.py balicku) nenese kod: hlavicku nepotrebuje a v mape neni."""
        write(self.root, "src/store/__init__.py", "")
        write(self.root, "src/store/blank.py", " \n\t\n\n")
        write(self.root, "src/store/store.py", '"""Uloziste.\n\n@component store\n@purpose Uklada.\n@depends -\n"""\n\ndef open_store():\n    pass\n')
        self.assertTrue(codemap.is_blank(self.root / "src/store/__init__.py"))
        self.assertTrue(codemap.is_blank(self.root / "src/store/blank.py"))
        self.assertFalse(codemap.is_blank(self.root / "src/store/store.py"))
        self.assertFalse(codemap.is_blank(self.root / "src/store/neni.py"))  # necitelny soubor se nevynechava potichu
        names = [f.as_posix() for f in codemap.scan_files(self.root, EXCLUDE)]
        self.assertEqual(names, ["src/core/log.h", "src/gui/window.cpp", "src/store/store.py"])
        self.assertEqual(codemap.lint(self.root, 2, EXCLUDE, {}), ([], []))
        outputs = codemap.generate(self.root, "Test", 2, EXCLUDE)
        self.assertNotIn("__init__", "".join(outputs.values()))
        self.assertNotIn("blank.py", "".join(outputs.values()))
        data = codemap.emit_architecture(self.root, 2, EXCLUDE, {})
        self.assertEqual([t["file"] for m in data["modules"] if m["id"] == "store" for t in m["types"]], ["src/store/store.py"])
        # Soubor balicku s kodem (i jedinym radkem) hlavicku potrebuje.
        write(self.root, "src/store/__init__.py", "from store import open_store\n")
        errors, _warnings = codemap.lint(self.root, 2, EXCLUDE, {})
        self.assertEqual(errors, ["src/store/__init__.py: v hlavicce chybi @component, @purpose, @depends"])

    def test_import_from_a_package_with_an_empty_init_reaches_the_module(self):
        """'from balicek import modul' vede na balicek/modul.py, i kdyz prazdny __init__.py v rozboru neni."""
        write(self.root, "src/store/__init__.py", "")
        write(self.root, "src/store/records.py", '"""Zaznamy.\n\n@component store\n@purpose Zaznamy.\n@depends -\n"""\n')
        write(self.root, "src/app/main.py",
              '"""Aplikace.\n\n@component app\n@purpose Spusteni.\n@depends store\n"""\nfrom store import records, neni as jinak\n')
        self.assertEqual(codemap.lint(self.root, 2, EXCLUDE, {}), ([], []))
        write(self.root, "src/app/main.py",
              '"""Aplikace.\n\n@component app\n@purpose Spusteni.\n@depends -\n"""\nfrom store import records\n')
        errors, _warnings = codemap.lint(self.root, 2, EXCLUDE, {})
        self.assertEqual(errors, ["src/app/main.py: pouziva komponentu 'store', ale nema ji v @depends"])

    def test_relative_import_resolves_from_the_source_folder(self):
        """'from . import x' vede na sourozence (x.py i balicek x/__init__.py), ne na x.py jinde v repu."""
        header = '"""{0}.\n\n@component {1}\n@purpose {0}.\n@depends {2}\n"""\n'
        # Stejna jmena v jine komponente: drive vyhral prvni soubor v repu, jehoz cesta konci na /x.py.
        write(self.root, "contract/gen/account.py", header.format("Kontrakt", "contract", "-"))
        write(self.root, "contract/gen/totp.py", header.format("Kontrakt", "contract", "-"))
        write(self.root, "relay/app/account/__init__.py", header.format("Ucet", "relay", "-") + "VALUE = 1\n")
        write(self.root, "relay/app/infra/totp.py", header.format("Totp", "relay", "-"))
        write(self.root, "relay/app/infra/keys.py", header.format("Klice", "relay", "-"))
        write(self.root, "relay/app/main.py", header.format("Aplikace", "relay", "-") + "from . import account\n")
        write(self.root, "relay/app/infra/limits.py", header.format("Limity", "relay", "-") + "from . import keys, totp\n")
        write(self.root, "relay/app/infra/deep.py", header.format("Hloubka", "relay", "-") + "from .. import account\nfrom ..infra import totp\n")
        errors, _warnings = codemap.lint(self.root, 2, EXCLUDE, {"relay": [], "contract": [], "core": [], "gui": ["core"]})
        self.assertEqual(errors, [])
        edges = {(a.as_posix(), b.as_posix()) for a, b in codemap.analyze(self.root, 2, EXCLUDE)[2]}
        self.assertIn(("relay/app/main.py", "relay/app/account/__init__.py"), edges)
        self.assertIn(("relay/app/infra/limits.py", "relay/app/infra/totp.py"), edges)
        self.assertIn(("relay/app/infra/limits.py", "relay/app/infra/keys.py"), edges)
        self.assertIn(("relay/app/infra/deep.py", "relay/app/account/__init__.py"), edges)
        self.assertIn(("relay/app/infra/deep.py", "relay/app/infra/totp.py"), edges)
        self.assertFalse(any(b.startswith("contract/") for _a, b in edges))
        # Relativni import, ktery u zdroje nic nema, jinam nevede.
        write(self.root, "relay/app/infra/lonely.py", header.format("Sam", "relay", "-") + "from . import account\n")
        edges = {(a.as_posix(), b.as_posix()) for a, b in codemap.analyze(self.root, 2, EXCLUDE)[2]}
        self.assertFalse(any(a == "relay/app/infra/lonely.py" for a, _b in edges))

    def test_absolute_import_with_several_matches_takes_the_shortest_path(self):
        """Vic souboru konci na a/b.py: vyhraje nejkratsi cesta (pak abecedne), nezavisle na poradi souboru."""
        header = '"""{0}.\n\n@component {1}\n@purpose {0}.\n@depends {2}\n"""\n'
        write(self.root, "zz/pkg/mod.py", header.format("Kratka", "zz", "-"))
        write(self.root, "aa/deep/pkg/mod.py", header.format("Dlouha", "aa", "-"))
        write(self.root, "app/run.py", header.format("Beh", "app", "zz") + "from pkg import mod\n")
        errors, _warnings = codemap.lint(self.root, 2, EXCLUDE, {})
        self.assertEqual(errors, [])
        edges = {(a.as_posix(), b.as_posix()) for a, b in codemap.analyze(self.root, 2, EXCLUDE)[2]}
        self.assertIn(("app/run.py", "zz/pkg/mod.py"), edges)
        self.assertNotIn(("app/run.py", "aa/deep/pkg/mod.py"), edges)
        # Stejna delka cesty: abecedne (bb/ pred zz/), nezavisle na poradi souboru.
        write(self.root, "bb/pkg/mod.py", header.format("Kratka B", "bb", "-"))
        edges = {(a.as_posix(), b.as_posix()) for a, b in codemap.analyze(self.root, 2, EXCLUDE)[2]}
        self.assertIn(("app/run.py", "bb/pkg/mod.py"), edges)
        self.assertNotIn(("app/run.py", "zz/pkg/mod.py"), edges)

    def test_relative_import_beyond_the_root_and_package_before_module(self):
        """Tecky nad koren repa = zadny cil; balicek x/__init__.py ma prednost pred x.py (jako Python)."""
        header = '"""{0}.\n\n@component {1}\n@purpose {0}.\n@depends {2}\n"""\n'
        write(self.root, "x.py", header.format("Koren", "root", "-"))
        write(self.root, "pkg/both.py", header.format("Modul", "pkg", "-"))
        write(self.root, "pkg/both/__init__.py", header.format("Balicek", "pkg", "-") + "VALUE = 1\n")
        write(self.root, "pkg/run.py", header.format("Beh", "pkg", "-") + "from .. import x\nfrom . import both\n")
        edges = {(a.as_posix(), b.as_posix()) for a, b in codemap.analyze(self.root, 2, EXCLUDE)[2]}
        self.assertIn(("pkg/run.py", "x.py"), edges)                    # ".." z pkg/ = koren repa
        self.assertIn(("pkg/run.py", "pkg/both/__init__.py"), edges)
        self.assertNotIn(("pkg/run.py", "pkg/both.py"), edges)
        write(self.root, "pkg/run.py", header.format("Beh", "pkg", "-") + "from ... import x\n")
        edges = {(a.as_posix(), b.as_posix()) for a, b in codemap.analyze(self.root, 2, EXCLUDE)[2]}
        self.assertFalse(any(a == "pkg/run.py" for a, _b in edges))     # "..." je nad korenem

    def test_lint_layer_rules(self):
        errors, _ = codemap.lint(self.root, 2, EXCLUDE, {"gui": [], "core": []})
        self.assertTrue(any("pravidla vrstev" in e for e in errors))

    def test_angle_include_creates_edge_and_missing_layer_is_error(self):
        write(self.root, "src/gui/page.cpp",
              "// @component gui\n// @purpose Stranka.\n// @depends -\n#include <core/log.h>\n#include <vector>\n")
        errors, _ = codemap.lint(self.root, 2, EXCLUDE, {})
        self.assertTrue(any("page.cpp" in e and "'core'" in e for e in errors))
        errors, _ = codemap.lint(self.root, 2, EXCLUDE, {"core": []})
        self.assertTrue(any("neni v pravidlech vrstev" in e for e in errors))

    def test_system_include_is_not_matched_to_own_file(self):
        write(self.root, "src/core/time.h", "// @component core\n// @purpose Cas.\n// @depends -\n")
        write(self.root, "src/gui/clock.cpp", "// @component gui\n// @purpose Hodiny.\n// @depends -\n#include <time.h>\n")
        errors, _ = codemap.lint(self.root, 2, EXCLUDE, {})
        self.assertFalse(any("clock.cpp" in e for e in errors))

    def test_indented_example_is_not_a_header(self):
        self.assertEqual(codemap.parse_header(["    @component gui", "text"]), {})

    def test_script_reference_with_a_path_does_not_match_a_same_named_file(self):
        write(self.root, "relay/server.py", '"""\n@component relay\n@purpose Server.\n@depends -\n"""\n')
        write(self.root, "other/server.py", '"""\n@component other\n@purpose Jiny server.\n@depends -\n"""\n')
        write(self.root, "run.sh", '# @component wrappers\n# @purpose Spusteni.\n# @depends relay\npython3 "$ROOT/relay/server.py"\n')
        errors, _ = codemap.lint(self.root, 2, EXCLUDE, {})
        self.assertEqual(errors, [])
        # Jen jmeno souboru (bez cesty) dal odkazuje na vsechny soubory toho jmena.
        write(self.root, "run.sh", '# @component wrappers\n# @purpose Spusteni.\n# @depends relay\ncd relay && python3 server.py\n')
        errors, _ = codemap.lint(self.root, 2, EXCLUDE, {})
        self.assertTrue(any("other" in error for error in errors), errors)

    def test_order_does_not_depend_on_the_platform(self):
        # Velke pismeno pred malym (poradi podle textu cesty), stejne na Windows i na Linuxu.
        write(self.root, "src/core/Zeta.h", "// @component core\n// @purpose Z.\n// @depends -\n")
        write(self.root, "src/core/alpha.h", "// @component core\n// @purpose A.\n// @depends -\n")
        files = [f.as_posix() for f in codemap.scan_files(self.root, EXCLUDE)]
        self.assertEqual(files, ["src/core/Zeta.h", "src/core/alpha.h", "src/core/log.h", "src/gui/window.cpp"])
        table = codemap.generate(self.root, "test", 2, EXCLUDE)["core.md"]
        self.assertLess(table.index("src/core/Zeta.h"), table.index("src/core/alpha.h"))
        self.assertNotIn("\\", "".join(codemap.generate(self.root, "test", 2, EXCLUDE).values()))

    def test_check_ignores_line_endings_and_folder_name(self):
        out = self.root / "docs" / "code-map"
        out.mkdir(parents=True)
        outputs = codemap.generate(self.root, "knihovna", 2, EXCLUDE)
        for name, content in outputs.items():
            (out / name).write_bytes(content.replace("\n", "\r\n").encode("utf-8"))   # pracovni kopie s CRLF
        self.assertEqual(codemap.stale_outputs(out, outputs), [])
        # Nadpis se bere z ulozene mapy, ne ze jmena slozky (ta se na kazdem stroji jmenuje jinak).
        self.assertEqual(codemap.stored_title(out), "knihovna")
        again = codemap.generate(self.root, codemap.stored_title(out) or self.root.name, 2, EXCLUDE)
        self.assertEqual(codemap.stale_outputs(out, again), [])
        (out / "gui.md").write_bytes(b"jiny obsah\n")
        (out / "stara.md").write_bytes(b"x\n")
        self.assertEqual(codemap.stale_outputs(out, outputs), ["gui.md", "stara.md"])
        self.assertIsNone(codemap.stored_title(self.root / "neni"))


if __name__ == "__main__":
    unittest.main()
