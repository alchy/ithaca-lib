"""Testy pracoviste pro zahlavi webGUI: jmeno repozitare, slozka, vetev a porty aplikaci projektu.

@component orchestrator/tests
@purpose Testy popisu pracoviste (git bez spousteni gitu, aplikace ze stavu, /api/summary).
@depends orchestrator
"""

import json
import socket
import sys
import tempfile
import threading
import unittest
import urllib.request
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent))
import server  # noqa: E402
import workplace  # noqa: E402


def make_repo(root, url=None, branch="main", commit="0123456789abcdef0123456789abcdef01234567"):
    """Minimalni slozka .git (bez spousteni gitu): HEAD, ref a volitelne origin v config."""
    git = Path(root) / ".git"
    (git / "refs" / "heads").mkdir(parents=True)
    (git / "HEAD").write_text(f"ref: refs/heads/{branch}\n", encoding="utf-8")
    (git / "refs" / "heads" / branch).write_text(commit + "\n", encoding="utf-8")
    config = "[core]\n\tbare = false\n"
    if url:
        config += f'[remote "origin"]\n\turl = {url}\n\tfetch = +refs/heads/*:refs/remotes/origin/*\n'
    (git / "config").write_text(config, encoding="utf-8")
    return git


class RepositoryNameTest(unittest.TestCase):
    def test_name_from_url_forms(self):
        self.assertEqual(workplace.repository_name("https://example.org/team/demo-app.git"), "demo-app")
        self.assertEqual(workplace.repository_name("git@example.org:team/demo-app.git"), "demo-app")
        self.assertEqual(workplace.repository_name("https://example.org/team/demo-app/"), "demo-app")
        self.assertIsNone(workplace.repository_name(""))
        self.assertIsNone(workplace.repository_name(None))


class GitIdentityTest(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.root = Path(self.tmp.name).resolve() / "checkout-folder"
        self.root.mkdir()

    def tearDown(self):
        self.tmp.cleanup()

    def test_name_from_origin_and_folder_is_worktree_root(self):
        make_repo(self.root, url="https://example.org/team/demo-app.git")
        nested = self.root / "docs" / "deep"
        nested.mkdir(parents=True)
        identity = workplace.git_identity(nested)
        self.assertEqual(identity, {"name": "demo-app", "folder": str(self.root), "branch": "main", "commit": "0123456"})

    def test_without_origin_name_is_checkout_folder(self):
        make_repo(self.root)
        self.assertEqual(workplace.git_identity(self.root)["name"], "checkout-folder")

    def test_worktree_reads_name_from_main_checkout_and_shows_own_folder(self):
        git = make_repo(self.root, url="git@example.org:team/demo-app.git")
        linked = Path(self.tmp.name).resolve() / "wt-feature"
        linked.mkdir()
        private = git / "worktrees" / "wt-feature"
        private.mkdir(parents=True)
        (private / "HEAD").write_text("ref: refs/heads/feature\n", encoding="utf-8")
        (private / "commondir").write_text("../..\n", encoding="utf-8")
        (git / "refs" / "heads" / "feature").write_text("f" * 40 + "\n", encoding="utf-8")
        (linked / ".git").write_text(f"gitdir: {private}\n", encoding="utf-8")
        identity = workplace.git_identity(linked)
        self.assertEqual(identity, {"name": "demo-app", "folder": str(linked), "branch": "feature", "commit": "fffffff"})

    def test_no_git_gives_nulls_and_first_git_wins(self):
        outside = Path(self.tmp.name).resolve() / "plain"
        outside.mkdir()
        # Docasna slozka nesmi lezet v gitu; kdyby lezela, test by nic nedokazal.
        if workplace.checkmeta.find_git(outside) is None:
            self.assertEqual(workplace.git_identity(outside), {"name": None, "folder": None, "branch": None, "commit": None})
        make_repo(self.root, url="https://example.org/team/demo-app.git")
        self.assertEqual(workplace.git_identity(None, self.root)["name"], "demo-app")

    def test_damaged_git_does_not_raise(self):
        (self.root / ".git").write_text("nesmysl\n", encoding="utf-8")
        self.assertIsNone(workplace.git_identity(self.root)["name"])


class ApplicationsTest(unittest.TestCase):
    def test_only_valid_app_keys_sorted_with_probe(self):
        state = {"port": "7000", "app:web": "5173", "app:api": "http://127.0.0.1:8080/health",
                 "app:bad name": "9000", "app:remote": "http://example.org:80", "app:zero": "0",
                 "app:gone": "", "app:big": "70000"}
        result = workplace.applications(state, probe=lambda port: port == 8080)
        self.assertEqual(result, [
            {"name": "api", "port": 8080, "url": "http://127.0.0.1:8080/health", "listening": True},
            {"name": "web", "port": 5173, "url": "http://127.0.0.1:5173", "listening": False},
        ])

    def test_limit(self):
        state = {f"app:a{index:02d}": str(8000 + index) for index in range(30)}
        self.assertEqual(len(workplace.applications(state, probe=lambda port: False)), workplace.MAX_APPLICATIONS)

    def test_is_listening_on_real_socket(self):
        listener = socket.socket()
        listener.bind(("127.0.0.1", 0))
        listener.listen(1)
        port = listener.getsockname()[1]
        try:
            self.assertTrue(workplace.is_listening(port))
        finally:
            listener.close()
        self.assertFalse(workplace.is_listening(port))


class SummaryWorkplaceTest(unittest.TestCase):
    """Server s projektem: /api/summary nese pracoviste repozitare projektu a aplikace ze stavu."""

    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        base = Path(self.tmp.name).resolve()
        self.repo = base / "demo-checkout"
        (self.repo / "project-web").mkdir(parents=True)
        make_repo(self.repo, url="https://example.org/team/demo-app.git", branch="work")
        config = self.repo / "project-web" / "project.json"
        config.write_text(json.dumps({"title": "demo", "sections": ["main", "side"], "default_section": "main",
                                      "owners": {"main": "koordinator", "side": "agent-main"},
                                      "repository_root": ".."}), encoding="utf-8")
        self.httpd, _db = server.make_server(base / "data", 0, server.project.load_project(config))
        self.url = f"http://127.0.0.1:{self.httpd.server_address[1]}"
        self.thread = threading.Thread(target=self.httpd.serve_forever, daemon=True)
        self.thread.start()

    def tearDown(self):
        self.httpd.shutdown()
        self.httpd.server_close()
        self.thread.join()
        self.tmp.cleanup()

    def call(self, method, path, body=None):
        data = json.dumps(body).encode("utf-8") if body is not None else None
        request = urllib.request.Request(self.url + path, data=data, method=method)
        request.add_header("X-Actor", "agent-main")  # vlastnik useku: porty aplikaci smi zapsat kazdy znamy zapisujici
        with urllib.request.urlopen(request, timeout=5) as response:
            return json.loads(response.read().decode("utf-8"))

    def test_summary_has_repository_folder_and_applications(self):
        listener = socket.socket()
        listener.bind(("127.0.0.1", 0))
        listener.listen(1)
        port = listener.getsockname()[1]
        try:
            self.call("PUT", "/api/state", {"key": "app:api", "value": str(port)})
            place = self.call("GET", "/api/summary")["workplace"]
        finally:
            listener.close()
        self.assertEqual(place["repository"], "demo-app")
        self.assertEqual(place["folder"], str(self.repo))
        self.assertEqual((place["branch"], place["commit"]), ("work", "0123456"))
        self.assertEqual(place["applications"], [{"name": "api", "port": port, "url": f"http://127.0.0.1:{port}", "listening": True}])


if __name__ == "__main__":
    unittest.main()
