"""Spusti jednotkove testy JS logiky stromu v Node (preskoci se, kdyz Node chybi).

@component orchestrator
@purpose Napojeni JS testu static/trees.js na unittest orchestratoru.
@depends -
"""

import shutil
import subprocess
import unittest
from pathlib import Path

HERE = Path(__file__).resolve().parent


class TreeLogicTest(unittest.TestCase):
    @unittest.skipUnless(shutil.which("node"), "node neni k dispozici")
    def test_tree_logic(self):
        result = subprocess.run(["node", str(HERE / "test_trees.js")], capture_output=True, text=True, timeout=60)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn("OK", result.stdout)


if __name__ == "__main__":
    unittest.main()
