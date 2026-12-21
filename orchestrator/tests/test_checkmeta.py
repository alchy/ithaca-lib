"""Testy metadat kontrol: externi zavislosti, stav ok/warnings/error, cas a git, zapis jen pri zmene.

@component orchestrator/tests
@purpose Testy checkmeta.py a vysledku kontrol v API (/api/modules, /api/glossary, /api/check-runs).
@depends orchestrator
"""

import json
import os
import sqlite3
import sys
import tempfile
import unittest
from datetime import datetime, timedelta, timezone
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent))
sys.path.insert(0, str(Path(__file__).resolve().parent))
import architecture  # noqa: E402
import checkmeta  # noqa: E402
import project  # noqa: E402
from test_project import ServerCase  # noqa: E402

COMMIT = "b34b5db0123456789abcdef0123456789abcdef0"


def fake_git(root, branch="main", commit=COMMIT):
    """Minimalni .git bez spousteni gitu: HEAD na vetev a volny ref."""
    git = Path(root) / ".git"
    (git / "refs" / "heads").mkdir(parents=True)
    (git / "HEAD").write_text(f"ref: refs/heads/{branch}\n")
    (git / "refs" / "heads" / branch).write_text(commit + "\n")
    return git


def memory_db():
    conn = sqlite3.connect(":memory:")
    conn.row_factory = sqlite3.Row
    checkmeta.init_table(conn)
    return conn


class ExternalDependencyTest(unittest.TestCase):
    def test_library_dependency_is_external_not_unknown(self):
        data = architecture.parse({"modules": [
            {"id": "contract_chat", "layer": "core", "depends_on": ["ithaca:core", "store"]},
            {"id": "store", "layer": "core", "depends_on": ["chybi"]},
        ]})
        chat = data["modules"][0]
        self.assertEqual(chat["external_depends_on"], ["ithaca:core"])
        self.assertEqual(chat["depends_on"], ["ithaca:core", "store"])  # pole zustava beze zmeny
        self.assertEqual(data["warnings"], ["modul 'store' zavisi na neznamem modulu 'chybi'"])

    def test_colon_without_parts_still_warns(self):
        data = architecture.parse({"modules": [{"id": "a", "layer": "core", "depends_on": [":core", "lib:"]}]})
        self.assertEqual(len(data["warnings"]), 2)
        self.assertEqual(data["modules"][0]["external_depends_on"], [])


class GitInfoTest(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.root = Path(self.tmp.name)

    def tearDown(self):
        self.tmp.cleanup()

    def test_branch_and_short_commit_from_parent_folder(self):
        fake_git(self.root)
        (self.root / "data" / "architecture").mkdir(parents=True)
        self.assertEqual(checkmeta.git_info(self.root / "data" / "architecture" / "x.json"),
                         {"branch": "main", "commit": "b34b5db"})

    def test_worktree_file_with_commondir_and_packed_refs(self):
        common = self.root / "main.git"
        (common / "worktrees" / "wt").mkdir(parents=True)
        (common / "packed-refs").write_text(f"# pack-refs\n{COMMIT} refs/heads/feature/x\n")
        (common / "worktrees" / "wt" / "HEAD").write_text("ref: refs/heads/feature/x\n")
        (common / "worktrees" / "wt" / "commondir").write_text("../..\n")
        work = self.root / "wt"
        work.mkdir()
        (work / ".git").write_text(f"gitdir: {common / 'worktrees' / 'wt'}\n")
        self.assertEqual(checkmeta.git_info(work), {"branch": "feature/x", "commit": "b34b5db"})

    def test_detached_head(self):
        git = fake_git(self.root)
        (git / "HEAD").write_text(COMMIT + "\n")
        self.assertEqual(checkmeta.git_info(self.root), {"branch": None, "commit": "b34b5db"})

    def test_missing_git_gives_null(self):
        if checkmeta.find_git(self.root) is not None:
            self.skipTest("docasna slozka lezi v gitu")
        self.assertEqual(checkmeta.git_info(self.root, None, self.root / "nic.json"), {"branch": None, "commit": None})

    def test_broken_git_does_not_raise(self):
        (self.root / ".git").write_text("nesmysl\n")
        self.assertEqual(checkmeta.git_info(self.root)["commit"], None)


class CheckResultTest(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.root = Path(self.tmp.name)
        fake_git(self.root)
        self.source = self.root / "glossary.md"
        self.source.write_text("## Pojem\nDefinice.\n")
        self.conn = memory_db()
        self.original_now = checkmeta.utc_now

    def tearDown(self):
        checkmeta.utc_now = self.original_now
        self.conn.close()
        self.tmp.cleanup()

    def build(self, warnings=(), error=False):
        return checkmeta.build("glossary", list(warnings), 1, [self.source], [self.source], error)

    def count_rows(self):
        return self.conn.execute("SELECT COUNT(*) FROM check_runs").fetchone()[0]

    def test_status_ok_warnings_error(self):
        self.assertEqual(self.build()["status"], "ok")
        self.assertEqual(self.build(["pojem 'X' nema definici"])["status"], "warnings")
        self.assertEqual(self.build(["nelze precist"], error=True)["status"], "error")

    def test_metadata(self):
        result = checkmeta.record(self.conn, self.build())
        self.assertRegex(result["checked_at"], r"^\d{4}-\d\d-\d\dT\d\d:\d\d:\d\dZ$")
        self.assertEqual((result["branch"], result["commit"]), ("main", "b34b5db"))
        self.assertEqual(result["sources"][0]["path"], str(self.source))
        self.assertRegex(result["sources"][0]["mtime"], r"Z$")
        self.assertFalse(result["stale"])
        self.assertEqual(result["count"], 1)

    def test_written_only_on_change(self):
        checkmeta.utc_now = lambda: datetime(2026, 12, 20, 10, 0, tzinfo=timezone.utc)
        first = checkmeta.record(self.conn, self.build())
        checkmeta.utc_now = lambda: datetime(2026, 12, 20, 11, 0, tzinfo=timezone.utc)
        second = checkmeta.record(self.conn, self.build())
        self.assertEqual(self.count_rows(), 1)
        self.assertEqual(second["checked_at"], first["checked_at"])  # cas prvniho zjisteni
        self.assertEqual(second["evaluated_at"], "2026-12-20T11:00:00Z")
        checkmeta.record(self.conn, self.build(["nove varovani"]))
        self.assertEqual(self.count_rows(), 2)
        stamp = self.source.stat().st_mtime + 60
        os.utime(self.source, (stamp, stamp))  # zmena zdroje bez zmeny vysledku
        checkmeta.record(self.conn, self.build(["nove varovani"]))
        self.assertEqual(self.count_rows(), 3)
        runs = checkmeta.history(self.conn, "glossary", 2)
        self.assertEqual([r["status"] for r in runs], ["warnings", "warnings"])
        self.assertEqual(runs[0]["warnings"], ["nove varovani"])

    def test_git_change_alone_is_not_recorded(self):
        checkmeta.record(self.conn, self.build())
        (self.root / ".git" / "refs" / "heads" / "main").write_text("c" * 40 + "\n")
        checkmeta.record(self.conn, self.build())
        self.assertEqual(self.count_rows(), 1)

    def test_older_than_24_hours_is_stale(self):
        checkmeta.utc_now = lambda: datetime.now(timezone.utc) - timedelta(hours=25)
        checkmeta.record(self.conn, self.build())
        checkmeta.utc_now = self.original_now
        result = checkmeta.record(self.conn, self.build())
        self.assertTrue(result["stale"])
        self.assertTrue(checkmeta.history(self.conn)[0]["stale"])


class CheckApiTest(ServerCase):
    """Kontroly v API: ithaca:core nevaruje, vysledek nese cas a git, historie bez duplicit."""

    def prepare(self):
        fake_git(self.root)
        design = self.root / "data" / "architecture" / "design"
        design.mkdir(parents=True)
        (design / "core.json").write_text(json.dumps({"modules": [
            {"id": "contract_chat", "layer": "core", "section": "core", "depends_on": ["ithaca:core"]}]}))
        (self.root / "glossary.md").write_text("## Pojem\n\n## Pojem\nDefinice.\n", encoding="utf-8")
        config = {"title": "Test", "sections": ["main", "core"], "default_section": "main", "glossary": "glossary.md"}
        (self.root / "project.json").write_text(json.dumps(config), encoding="utf-8")
        self.project_config = project.load_project(self.root / "project.json")

    def test_modules_check_ok_with_git_and_history(self):
        for _ in range(3):
            status, data = self.call("GET", "/api/modules")
            self.assertEqual(status, 200)
        self.assertEqual(data["warnings"], {})
        check = data["checks"]["design"]
        self.assertEqual((check["status"], check["count"], check["branch"], check["commit"]), ("ok", 1, "main", "b34b5db"))
        self.assertEqual(data["modules"][0]["external_depends_on"], ["ithaca:core"])
        status, history = self.call("GET", "/api/check-runs?kind=architecture:design&limit=5")
        self.assertEqual(status, 200)
        self.assertEqual(len(history["runs"]), 1)
        self.assertEqual(history["runs"][0]["status"], "ok")

    def test_glossary_warnings_carry_metadata(self):
        status, data = self.call("GET", "/api/glossary")
        self.assertEqual(status, 200)
        self.assertEqual(data["check"]["status"], "warnings")
        self.assertEqual(data["check"]["warnings"], data["warnings"])
        self.assertEqual(data["check"]["branch"], "main")
        status, history = self.call("GET", "/api/check-runs?limit=10")
        self.assertEqual([r["kind"] for r in history["runs"]], ["glossary"])

    def test_invariant_checklist_unchanged(self):
        status, rows = self.call("GET", "/api/checks")
        self.assertEqual((status, rows), (200, []))


if __name__ == "__main__":
    unittest.main()
