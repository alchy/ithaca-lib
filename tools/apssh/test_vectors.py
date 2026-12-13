"""Test zlatych vektoru apssh.

@component tools/tests
@purpose Overi, ze generator dava presne ulozene vektory apssh a ze priklady zprav projdou schematem CDDL.
@depends -
"""

import importlib.util
import subprocess
import sys
import unittest
from pathlib import Path

HERE = Path(__file__).resolve().parent
REQUIRED = ("cryptography", "cbor2", "pycddl")


@unittest.skipUnless(all(importlib.util.find_spec(name) for name in REQUIRED),
                     "chybi balicky z tools/apssh/requirements.txt")
class ApsshVectorsTest(unittest.TestCase):
    def test_generator_matches_stored_vectors(self):
        # Vola generate.py --check: vlastni testy generatoru, ulozene soubory, CDDL a katalog logu.
        result = subprocess.run([sys.executable, str(HERE / "generate.py"), "--check"],
                                capture_output=True, text=True)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)


if __name__ == "__main__":
    unittest.main()
