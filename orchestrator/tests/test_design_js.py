"""Spusti jednotkove testy JS barev a ukazky design systemu v Node (preskoci se, kdyz Node chybi).

@component orchestrator
@purpose Napojeni JS testu static/color-chips.js a design-showcase.js na unittest orchestratoru.
@depends -
"""

import shutil
import subprocess
import unittest
from pathlib import Path

HERE = Path(__file__).resolve().parent


class DesignLogicTest(unittest.TestCase):
    @unittest.skipUnless(shutil.which("node"), "node neni k dispozici")
    def test_design_logic(self):
        result = subprocess.run(["node", str(HERE / "test_design.js")], capture_output=True, text=True, timeout=60)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn("OK", result.stdout)


if __name__ == "__main__":
    unittest.main()
