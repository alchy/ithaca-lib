"""Spusti jednotkove testy skriptu vlozeneho do kopii mockupu v Node (preskoci se, kdyz Node chybi).

@component orchestrator
@purpose Napojeni JS testu mockups.SHIM (fetch bez site, ack, seznam pripominek) na unittest orchestratoru.
@depends -
"""

import re
import shutil
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent))

import mockups  # noqa: E402


class MockupShimTest(unittest.TestCase):
    @unittest.skipUnless(shutil.which("node"), "node neni k dispozici")
    def test_shim(self):
        body = re.search(r"<script[^>]*>(.*)</script>", mockups.SHIM, re.S).group(1)
        with tempfile.NamedTemporaryFile("w", suffix=".js", delete=False, encoding="utf-8") as handle:
            handle.write(body)
        try:
            result = subprocess.run(["node", str(HERE / "test_mockup_shim.js"), handle.name], capture_output=True, text=True, timeout=60)
        finally:
            Path(handle.name).unlink()
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertIn("OK", result.stdout)


if __name__ == "__main__":
    unittest.main()
