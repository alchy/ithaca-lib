"""Testy REST API orchestratoru: server na volnem portu nad docasnou databazi.

@component orchestrator/tests
@purpose Testy REST API nad docasnou databazi.
@depends orchestrator
"""

import json
import sys
import tempfile
import threading
import unittest
import urllib.error
import urllib.request
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent))
import server  # noqa: E402


class ApiTest(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.start_server()

    def tearDown(self):
        self.stop_server()
        self.tmp.cleanup()

    def start_server(self):
        self.httpd, _db_path = server.make_server(self.tmp.name, 0)
        self.url = f"http://127.0.0.1:{self.httpd.server_address[1]}"
        self.thread = threading.Thread(target=self.httpd.serve_forever, daemon=True)
        self.thread.start()

    def stop_server(self):
        self.httpd.shutdown()
        self.httpd.server_close()
        self.thread.join()

    def call(self, method, path, body=None, actor="agent", headers=None):
        data = json.dumps(body).encode("utf-8") if body is not None else None
        request = urllib.request.Request(self.url + path, data=data, method=method)
        request.add_header("X-Actor", actor)
        for key, value in (headers or {}).items():
            request.add_header(key, value)
        try:
            with urllib.request.urlopen(request, timeout=5) as response:
                return response.status, json.loads(response.read().decode("utf-8"))
        except urllib.error.HTTPError as exc:
            with exc:  # zavrit odpoved, jinak Python hlasi ResourceWarning
                return exc.code, json.loads(exc.read().decode("utf-8"))

    def test_journal_create_and_filter(self):
        status, row = self.call("POST", "/api/journal", {"agent": "legacy", "section": "legacy", "text": "Průzkum hotov"})
        self.assertEqual(status, 201)
        self.assertEqual(row["status"], "info")
        self.assertEqual(row["text"], "Průzkum hotov")  # diakritika projde beze zmeny
        self.call("POST", "/api/journal", {"agent": "lib", "section": "lib", "text": "x"})
        status, rows = self.call("GET", "/api/journal?section=legacy")
        self.assertEqual(status, 200)
        self.assertEqual([r["agent"] for r in rows], ["legacy"])

    def test_validation_errors(self):
        self.assertEqual(self.call("POST", "/api/journal", {"agent": "a"})[0], 400)  # chybi text
        self.assertEqual(self.call("POST", "/api/journal", {"agent": "a", "text": "t", "section": "mars"})[0], 400)
        self.assertEqual(self.call("POST", "/api/journal", {"agent": "a", "text": "t", "bogus": 1})[0], 400)
        self.assertEqual(self.call("PATCH", "/api/journal/1", {"text": "zmena"})[0], 400)  # denik se nemeni
        self.assertEqual(self.call("GET", "/api/backlog/999")[0], 404)
        self.assertEqual(self.call("GET", "/api/nothing")[0], 404)

    def test_question_answer_sets_status_and_user_event(self):
        _status, question = self.call(
            "POST", "/api/backlog", {"kind": "question", "title": "Smim?", "blocking": 1, "section": "avatar"}
        )
        _status, summary = self.call("GET", "/api/summary")
        self.assertEqual([q["id"] for q in summary["open_questions"]], [question["id"]])
        since = summary["last_event_id"]

        status, answered = self.call("PATCH", f"/api/backlog/{question['id']}", {"answer": "Ano"}, actor="user")
        self.assertEqual(status, 200)
        self.assertEqual(answered["status"], "answered")

        _status, events = self.call("GET", f"/api/events?actor=user&since_id={since}")
        self.assertEqual(len(events), 1)
        self.assertEqual((events[0]["resource"], events[0]["action"]), ("backlog", "update"))
        _status, summary = self.call("GET", "/api/summary")
        self.assertEqual(summary["open_questions"], [])

    def test_links(self):
        self.assertEqual(self.call("POST", "/api/links", {"title": "bez adresy"})[0], 400)
        status, row = self.call("POST", "/api/links", {"section": "lib", "title": "Repo", "url": "https://example.org/x"})
        self.assertEqual(status, 201)
        status, row = self.call("PATCH", f"/api/links/{row['id']}", {"url": "/Users/j/Projects/ithaca-lib"})
        self.assertEqual(row["url"], "/Users/j/Projects/ithaca-lib")
        self.assertEqual(len(self.call("GET", "/api/links?section=lib")[1]), 1)

    def test_previews_copy_and_serve_image(self):
        image = Path(self.tmp.name) / "render.png"
        image.write_bytes(b"\x89PNG\r\n\x1a\n" + b"x" * 32)
        self.assertEqual(self.call("POST", "/api/previews", {"title": "t", "path": "relative.png"})[0], 400)
        self.assertEqual(self.call("POST", "/api/previews", {"title": "t", "path": str(Path(self.tmp.name) / "orchestrator.db")})[0], 400)
        status, row = self.call("POST", "/api/previews", {"section": "avatar", "step": "fit", "title": "Fit", "path": str(image)})
        self.assertEqual(status, 201)
        image.unlink()  # galerie drzi vlastni kopii
        with urllib.request.urlopen(f"{self.url}/api/previews/{row['id']}/image", timeout=5) as response:
            self.assertEqual(response.headers["Content-Type"], "image/png")
            self.assertTrue(response.read().startswith(b"\x89PNG"))
        self.assertEqual(self.call("GET", "/api/previews/999/image")[0], 404)

    def test_streams_link_journal_and_backlog(self):
        _status, stream = self.call("POST", "/api/streams", {"section": "lib", "title": "M0", "status": "active"})
        self.call("POST", "/api/journal", {"agent": "lib", "text": "start", "stream": stream["id"]})
        self.call("POST", "/api/journal", {"agent": "lib", "text": "jinde"})
        _status, rows = self.call("GET", f"/api/journal?stream={stream['id']}")
        self.assertEqual([r["text"] for r in rows], ["start"])
        _status, item = self.call("POST", "/api/backlog", {"title": "ukol"})
        self.assertEqual(item["stream"], 0)
        status, item = self.call("PATCH", f"/api/backlog/{item['id']}", {"stream": stream["id"]})
        self.assertEqual((status, item["stream"]), (200, stream["id"]))
        self.assertEqual(self.call("PATCH", f"/api/streams/{stream['id']}", {"status": "bogus"})[0], 400)

    def test_migration_adds_new_columns(self):
        import sqlite3
        self.stop_server()
        conn = sqlite3.connect(str(Path(self.tmp.name) / "orchestrator.db"))
        conn.execute("DROP TABLE journal")
        conn.execute("CREATE TABLE journal (id INTEGER PRIMARY KEY AUTOINCREMENT, created_at TEXT NOT NULL, "
                     "updated_at TEXT NOT NULL, agent TEXT NOT NULL, section TEXT NOT NULL, task TEXT NOT NULL, "
                     "status TEXT NOT NULL, text TEXT NOT NULL)")
        conn.execute("INSERT INTO journal (created_at, updated_at, agent, section, task, status, text) "
                     "VALUES ('t', 't', 'a', 'lib', '', 'info', 'stary zaznam')")
        conn.commit()
        conn.close()
        self.start_server()
        _status, rows = self.call("GET", "/api/journal")
        self.assertEqual((rows[0]["text"], rows[0]["stream"]), ("stary zaznam", 0))

    def test_since_id_and_order(self):
        ids = [self.call("POST", "/api/posts", {"text": f"post {i}"})[1]["id"] for i in range(3)]
        _status, rows = self.call("GET", f"/api/posts?since_id={ids[0]}&order=asc")
        self.assertEqual([r["id"] for r in rows], ids[1:])

    def test_state_and_persistence_across_restart(self):
        self.call("PUT", "/api/state", {"key": "phase", "value": "1"})
        self.call("POST", "/api/decisions", {"title": "Push průběžně", "text": "viz otázka 1"})
        self.stop_server()
        self.start_server()
        self.assertEqual(self.call("GET", "/api/state")[1]["phase"], "1")
        self.assertEqual(self.call("GET", "/api/decisions")[1][0]["title"], "Push průběžně")

    def test_foreign_host_and_origin_are_rejected(self):
        self.assertEqual(self.call("GET", "/api/state", headers={"Host": "evil.example"})[0], 403)
        status, _ = self.call("POST", "/api/posts", {"text": "x"}, headers={"Origin": "https://evil.example"})
        self.assertEqual(status, 403)

    def test_static_page_and_traversal(self):
        with urllib.request.urlopen(self.url + "/", timeout=5) as response:
            self.assertIn("orchestrátor", response.read().decode("utf-8"))
        self.assertEqual(self.call("GET", "/static/../server.py")[0], 404)

    def test_concurrent_writes(self):
        def write(index):
            self.call("POST", "/api/journal", {"agent": f"a{index % 3}", "text": f"zapis {index}"})

        threads = [threading.Thread(target=write, args=(i,)) for i in range(30)]
        for thread in threads:
            thread.start()
        for thread in threads:
            thread.join()
        self.assertEqual(self.call("GET", "/api/summary")[1]["counts"]["journal"], 30)


if __name__ == "__main__":
    unittest.main()
