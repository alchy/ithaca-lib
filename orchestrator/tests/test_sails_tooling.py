"""Testy voleb pouziti knihovny (vylouceni cest, prefix ithaca:, tranzitivni @depends, extra zvlast)
a driftu plachet navrh vs. kod jen mezi moduly projektu.

@component orchestrator/tests
@purpose Testy library_usage.py (--exclude, --depends-mode, --extra-separate) a driftu v sails.py.
@depends orchestrator
"""

import json
import shutil
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent))
import library_usage  # noqa: E402
import project  # noqa: E402
import sails  # noqa: E402


def write(path, text):
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(text, encoding="utf-8")


class LibraryUsageOptionsTest(unittest.TestCase):
    def setUp(self):
        self.root = Path(tempfile.mkdtemp())
        self.addCleanup(shutil.rmtree, self.root)
        lib = self.root / "lib"
        write(lib / "include" / "ithaca" / "core" / "result.h", "// @component core\nclass Result {};\n")
        write(lib / "include" / "ithaca" / "log" / "logger.h", "// @component log\nclass Logger {};\n")
        write(lib / "include" / "ithaca" / "io" / "file.h", "// @component io\nclass File {};\n")
        write(lib / "docs" / "layers.json", '{"core": [], "log": ["core"], "io": ["core", "log"]}')
        repo = self.root / "repo"
        # io tranzitivne potrebuje core a log; soubor je deklaruje s prefixem ithaca:
        write(repo / "src" / "a.cpp", "// @component a\n// @depends ithaca:io, ithaca:core, ithaca:log\n"
                                      "#include <ithaca/io/file.h>\nFile f;\n")
        # chybi log (primy include), nadbytecne io
        write(repo / "src" / "b.cpp", "// @component b\n// @depends ithaca:core, ithaca:io\n"
                                      "#include <ithaca/core/result.h>\n#include <ithaca/log/logger.h>\nResult r; Logger l;\n")
        # kopie knihovny jako submodul projektu: s --exclude deps se neskenuje
        write(repo / "deps" / "ithaca-lib" / "src" / "x.cpp", "// @component x\n// @depends core\n#include <ithaca/log/logger.h>\n")
        (self.root / "data").mkdir()

    def scan(self, **options):
        return library_usage.scan(self.root / "lib", self.root / "repo", self.root / "data", **options)

    def test_prefix_stripped(self):
        self.assertEqual(library_usage.library_component("ithaca:core", {"core": {}}), "core")
        self.assertEqual(library_usage.library_component("core", {"core": {}}), "core")
        self.assertIsNone(library_usage.library_component("ithaca:nic", {"core": {}}))
        self.assertIsNone(library_usage.library_component("store", {"core": {}}))

    def test_direct_default(self):
        result = self.scan()
        self.assertIn("x", result["modules"])  # bez --exclude se deps skenuje (puvodni chovani)
        self.assertEqual(result["modules"]["a"]["depends_mismatch"],
                         [{"file": "src/a.cpp", "missing": [], "extra": ["core", "log"]}])
        self.assertEqual(result["modules"]["b"]["depends_mismatch"],
                         [{"file": "src/b.cpp", "missing": ["log"], "extra": ["io"]}])
        self.assertNotIn("depends_extra", result["modules"]["a"])

    def test_exclude(self):
        result = self.scan(exclude=["deps"])
        self.assertNotIn("x", result["modules"])
        self.assertEqual(result["options"]["exclude"], ["deps"])

    def test_transitive(self):
        result = self.scan(depends_mode="transitive")
        self.assertEqual(result["modules"]["a"]["depends_mismatch"], [])
        self.assertEqual(result["modules"]["b"]["depends_mismatch"],
                         [{"file": "src/b.cpp", "missing": ["log"], "extra": ["io"]}])

    def test_extra_separate(self):
        result = self.scan(exclude=["deps"], extra_separate=True)
        self.assertEqual(result["modules"]["a"]["depends_mismatch"], [])
        self.assertEqual(result["modules"]["a"]["depends_extra"], [{"file": "src/a.cpp", "extra": ["core", "log"]}])
        self.assertEqual(result["modules"]["b"]["depends_mismatch"], [{"file": "src/b.cpp", "missing": ["log"], "extra": []}])
        self.assertEqual(result["modules"]["b"]["depends_extra"], [{"file": "src/b.cpp", "extra": ["io"]}])

    def test_unknown_mode(self):
        with self.assertRaises(ValueError):
            self.scan(depends_mode="vse")


@unittest.skipUnless(shutil.which("dot"), "graphviz dot neni k dispozici")
class SailsDriftTest(unittest.TestCase):
    def setUp(self):
        self.root = Path(tempfile.mkdtemp())
        self.addCleanup(shutil.rmtree, self.root)
        data = self.root / "data"
        design = {"layers": ["K0", "A"], "modules": [
            {"id": "base", "layer": "K0", "section": "core", "depends_on": ["ithaca:core"], "types": []},
            {"id": "app", "layer": "A", "section": "core", "depends_on": ["base", "ithaca:log"], "types": []},
            {"id": "tool", "layer": "A", "section": "core", "depends_on": ["base"], "types": []}]}
        code = {"layers": ["K0", "A"], "modules": [
            {"id": "base", "layer": "K0", "section": "core", "depends_on": [], "types": []},
            {"id": "app", "layer": "A", "section": "core", "depends_on": ["base"], "types": []},
            {"id": "tool", "layer": "A", "section": "core", "depends_on": [], "types": []}]}
        write(data / "architecture" / "design.json", json.dumps(design))
        write(data / "architecture" / "code.json", json.dumps(code))
        write(data / "library-usage.json", json.dumps({"modules": {
            "app": {"components": {}, "depends_mismatch": [{"file": "app.cpp", "missing": ["log"], "extra": []}],
                    "depends_extra": [{"file": "app.cpp", "extra": ["core"]}]}}}))
        write(self.root / "project.json", json.dumps({"title": "T", "sections": ["core"], "default_section": "core", "port": 7998}))
        self.config = project.load_project(self.root / "project.json")

    def test_drift_only_project_edges(self):
        index = sails.build(self.config, self.root / "data", shutil.which("dot"))
        violations = index["violations"]
        self.assertEqual(violations["forbidden"], [])
        architecture_drift = [d for d in violations["drift"] if d["file"] == "architektura: navrh vs. kod"]
        # base a app se lisi jen zavislosti na knihovne -> bez driftu; tool skutecne chybi hrana na base
        self.assertEqual(architecture_drift, [{"module": "tool", "file": "architektura: navrh vs. kod",
                                               "missing": [], "extra": ["base"]}])
        self.assertEqual([d["module"] for d in violations["drift"] if d["file"] == "app.cpp"], ["app"])
        self.assertEqual(violations["depends_extra"], [{"file": "app.cpp", "extra": ["core"], "module": "app"}])
        self.assertEqual(sails.library_usage(self.root / "data")[1], [d for d in violations["drift"] if d["file"] == "app.cpp"])


if __name__ == "__main__":
    unittest.main()
