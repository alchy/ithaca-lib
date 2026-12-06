"""Test prikladu z dokumentace.

@component artifact-python-tests
@purpose Vyjme priklad v Pythonu ze stranky docs/api/artifact.md a spusti ho, aby dokumentace odpovidala modulu.
@depends artifact-python
"""
import os
import re
import tempfile
import unittest

import ithaca_artifact as ia

ROOT = os.environ.get("ITHACA_LIB_ROOT") or os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..")
PAGE = os.path.join(ROOT, "docs", "api", "artifact.md")
HEADING = "### Příklad v Pythonu"


def example_source() -> str:
    """Prvni blok ```python pod nadpisem prikladu."""
    with open(PAGE, encoding="utf-8") as handle:
        page = handle.read()
    start = page.index(HEADING)
    match = re.search(r"```python\n(.*?)\n```", page[start:], re.DOTALL)
    assert match is not None, "the page has no python example under %r" % HEADING
    return match.group(1)


class DocsExampleTest(unittest.TestCase):
    def test_example_from_the_api_page_runs(self):
        namespace: dict = {}
        exec(compile(example_source(), PAGE, "exec"), namespace)
        with tempfile.TemporaryDirectory(prefix="ithaca-artifact-docs-") as folder:
            result = namespace["example"](folder)

            tracking = result["tracking"]
            self.assertEqual((tracking.format, tracking.status, tracking.revision), ("ithaca-head-tracking", ia.FINAL, 2))
            self.assertEqual(tracking.data, {"frames_done": 5})
            self.assertEqual(result["fits_written"], 1)

            fit = result["fit"]
            self.assertEqual((fit.format, fit.status), ("ithaca-head-fit", ia.FINAL))   # final vstup -> final vystup
            self.assertEqual(fit.data, {"points_used": 5, "mean_x": 3.0})
            self.assertEqual(fit.inputs[0].fingerprint, tracking.fingerprint)
            self.assertEqual(result["freshness"], ia.FRESH)

            # Samostatne funkce z prikladu.
            path = os.path.join(folder, "single", "tracking.artifact.json")
            written = namespace["write_tracking"](path, 2, [[1.0, 2.0], [3.0, 4.0]])
            self.assertEqual((written.status, written.files[0].path), (ia.DRAFT, "tracking.r1.points.msgpack"))
            fit_path = os.path.join(folder, "single", "fit.artifact.json")
            self.assertEqual(namespace["fit_freshness"](path, fit_path), ia.MISSING)
            self.assertEqual(namespace["fit_from_tracking"](path, fit_path).data, {"points_used": 2, "mean_x": 2.0})
            namespace["write_tracking"](path, 3, [[1.0, 2.0], [3.0, 4.0], [5.0, 6.0]], final=True)
            self.assertEqual(namespace["fit_freshness"](path, fit_path), ia.STALE)


if __name__ == "__main__":
    unittest.main()
