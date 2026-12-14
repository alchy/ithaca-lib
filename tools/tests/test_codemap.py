"""Testy generatoru mapy kodu a lintu hlavicek.

@component tools/tests
@purpose Testy generatoru mapy kodu a lintu hlavicek a zavislosti.
@depends tools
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
