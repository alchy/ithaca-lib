"""Testy stromu skladby a zavislosti a cesty GET /api/trees.

@component orchestrator/tests
@purpose Testy spojeni navrhu a kodu do stromu a cesty /api/trees.
@depends orchestrator
"""

import json
import tempfile
import unittest
from pathlib import Path

from support import PortalCase  # nastavi i sys.path na nastroj

import architecture  # noqa: E402
import trees  # noqa: E402


def method(signature, purpose=""):
    return {"signature": signature, "purpose": purpose}


DESIGN = {
    "layers": ["core", "app"],
    "lint_extra": {"tests": ["store"]},
    "modules": [
        {"id": "store", "layer": "core", "responsibility": "Uklada zaznamy.", "depends_on": [],
         "types": [{"name": "Store", "kind": "class", "file": "src/store/store.h",
                    "methods": [method("Result open(Path)", "Otevre."), method("void purge()")]},
                   {"name": "pomocne funkce", "kind": "function", "file": "src/store/store.h",
                    "methods": [method("int count()", "Pocet.")]}]},
        {"id": "cli", "layer": "app", "depends_on": ["store"]},
    ],
}

CODE = {
    "layers": ["L0", "L1"],
    "modules": [
        {"id": "store", "layer": "L0", "depends_on": [], "files": [{"path": "src/store/store.h", "purpose": "Uloziste."}],
         "types": [{"name": "Store", "kind": "class", "file": "src/store/store.h",
                    "methods": [method("Result open(Path path)"), method("void close()"), method("void close(int)")]},
                   {"name": "store", "kind": "file", "file": "src/store/store.h", "methods": [method("int count()")]}]},
        {"id": "net", "layer": "L0", "depends_on": ["store"], "types": []},
        {"id": "tests", "layer": "L1", "depends_on": ["store"], "types": []},
    ],
}


def flat(node):
    yield node
    for child in node["children"]:
        yield from flat(child)


def build(design=DESIGN, code=CODE):
    loaded = {}
    if design:
        loaded["design"] = architecture.parse(json.loads(json.dumps(design)))
    if code:
        loaded["code"] = architecture.parse(json.loads(json.dumps(code)))
    result = trees.build(loaded, "projekt", lambda module: "main")
    return result, {node["key"]: node for node in flat(result["tree"])}


class TreeTest(unittest.TestCase):
    def test_states_and_descriptions_from_design_and_code(self):
        result, nodes = build()
        state = {key: node["state"] for key, node in nodes.items()}
        self.assertEqual(state["m:store"], "built")
        self.assertEqual(state["m:cli"], "planned")
        self.assertEqual(state["m:net"], "extra")
        self.assertEqual(state["m:tests"], "built")  # komponenta z lint_extra
        prefix = "m:store/store.h"
        self.assertEqual(state[prefix + "/Store/open()"], "built")
        self.assertEqual(state[prefix + "/Store/close()"], "extra")
        self.assertEqual(state[prefix + "/Store/close()#2"], "extra")  # pretizena funkce ma vlastni klic
        self.assertEqual(state[prefix + "/Store/purge()"], "planned")
        self.assertEqual(state[prefix + "/count()"], "built")  # volna funkce navrzena ve skupine
        self.assertNotIn(prefix + "/pomocne funkce", state)
        self.assertEqual(nodes[prefix + "/count()"]["purpose"], "Pocet.")
        self.assertEqual(nodes[prefix]["purpose"], "Uloziste.")
        self.assertEqual(len(nodes), len(list(flat(result["tree"]))))  # klice jsou jedinecne

    def test_dependencies_in_both_directions(self):
        result, _ = build()
        modules = {m["id"]: m for m in result["modules"]}
        self.assertEqual(modules["cli"]["depends_on"], [{"id": "store", "state": "planned"}])
        self.assertEqual({e["id"]: e["state"] for e in modules["store"]["used_by"]},
                         {"cli": "planned", "net": "built", "tests": "built"})

    def test_module_without_designed_types_has_nothing_extra(self):
        design = {"modules": [{"id": "store", "layer": "core", "depends_on": []}]}
        _, nodes = build(design=design)
        self.assertEqual(nodes["m:store/store.h/Store/close()"]["state"], "built")

    def test_design_only_and_code_only(self):
        _, nodes = build(code=None)
        self.assertEqual({n["state"] for n in nodes.values()}, {"planned"})
        _, nodes = build(design=None)
        self.assertEqual({n["state"] for n in nodes.values()}, {"built"})


class TreeTextTest(unittest.TestCase):
    def test_overview_module_and_differences(self):
        result, _ = build()
        overview = trees.text(result)
        self.assertIn("vrstva core", overview)
        self.assertIn("cli [navrzeno]", overview)
        module = trees.text(result, "store", diff=True)
        self.assertIn("pouzivaji ho: cli [navrzeno]", module)
        self.assertIn("purge() [navrzeno", module)
        self.assertIn("close() [v kodu navic, bez popisu]", module)
        self.assertNotIn("count()", module)  # hotove a popsane se nevypisuje
        self.assertIsNone(trees.text(result, "neni"))


class TreeApiTest(PortalCase):
    def prepare(self):
        folder = self.root / "data" / "architecture"
        folder.mkdir(parents=True)
        (folder / "design.json").write_text(json.dumps(DESIGN), encoding="utf-8")

    def test_api_returns_tree(self):
        status, data = self.call("GET", "/api/trees")
        self.assertEqual(status, 200, data)
        self.assertEqual(data["sources"], ["design"])
        self.assertIn("client tree", data["guide"])
        self.assertEqual([n["label"] for n in data["tree"]["children"]], ["core", "app"])


class DataAndInterfaceTest(unittest.TestCase):
    def test_data_tree_keeps_structures_and_catalogs(self):
        design = {"modules": [{"id": "m", "layer": "core", "depends_on": [],
                               "types": [{"name": "Rec", "kind": "struct", "file": "m/rec.h",
                                          "fields": [{"name": "size", "purpose": "Velikost."}]},
                                         {"name": "Empty", "kind": "class", "file": "m/rec.h"}]}]}
        catalogs = {"saa": {"case.status": {"type": "string", "purpose": "Stav."}, "case": {"type": "", "purpose": ""}}}
        result = trees.build({"design": architecture.parse(design)}, "p", lambda m: "main", catalogs)
        keys = [n["key"] for n in flat(result["data_tree"])]
        self.assertIn("m:m/rec.h/Rec/size", keys)
        self.assertNotIn("m:m/rec.h/Empty", keys)
        nodes = {n["key"]: n for n in flat(result["data_tree"])}
        self.assertEqual("key", nodes["k:saa/case"]["kind"])
        self.assertEqual("Stav.", nodes["k:saa/case.status"]["purpose"])
        self.assertIn("status - Stav.", trees.text(result, view="data"))

    def test_interfaces_are_compared_with_design(self):
        design = {"modules": [{"id": "web", "layer": "app", "depends_on": [], "interfaces": [
            {"kind": "route", "name": "GET /a", "purpose": "A."}, {"kind": "route", "name": "GET /b"}]}]}
        code = {"modules": [{"id": "web", "layer": "app", "depends_on": [], "interfaces": [
            {"kind": "route", "name": "GET /a"}, {"kind": "command", "name": "run", "purpose": "Spusti."}]}]}
        result = build(design, code)[0]
        states = {n["label"]: n["state"] for n in flat(result["interface_tree"]) if n["kind"] in ("route", "command")}
        self.assertEqual({"GET /a": "built", "GET /b": "planned", "run": "extra"}, states)
        self.assertIn("GET /b [navrzeno", trees.text(result, "web", True, "api"))
        self.assertEqual("zadne rozhrani ven", trees.text(build()[0], view="api"))

    def test_catalog_file_is_read_and_bad_one_reported(self):
        with tempfile.TemporaryDirectory() as folder:
            good = Path(folder) / "keys.json"
            good.write_text('{"keys": {"a.b": {"type": "string", "help": "Napoveda."}}}', encoding="utf-8")
            self.assertEqual({"a.b": {"type": "string", "purpose": "Napoveda."}}, trees.read_catalog(good))
            good.write_text('{"other": 1}', encoding="utf-8")
            with self.assertRaises(ValueError):
                trees.read_catalog(good)


if __name__ == "__main__":
    unittest.main()
