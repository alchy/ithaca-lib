"""Testy REST API orchestratoru: server na volnem portu nad docasnou databazi a minimalnim projektem.

@component orchestrator/tests
@purpose Testy REST API nad docasnou databazi (zdroje, filtry, stav, historie zmen, pravidla dat).
@depends orchestrator
"""

import sqlite3
import sys
import threading
import unittest
import urllib.request
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from support import PortalCase  # noqa: E402

GENERATOR = "generator"


class ApiTest(PortalCase):
    def test_journal_create_and_filter(self):
        status, row = self.call("POST", "/api/journal", {"section": "core", "text": "Průzkum hotov"}, actor="agent-core")
        self.assertEqual(status, 201)
        self.assertEqual(row["status"], "info")
        self.assertEqual(row["text"], "Průzkum hotov")  # diakritika projde beze zmeny
        self.call("POST", "/api/journal", {"section": "app", "text": "x"}, actor="agent-app")
        status, rows = self.call("GET", "/api/journal?section=core")
        self.assertEqual(status, 200)
        self.assertEqual([r["agent"] for r in rows], ["agent-core"])

    def test_validation_errors(self):
        self.assertEqual(self.call("POST", "/api/journal", {"task": "a"})[0], 400)  # chybi text
        self.assertEqual(self.call("POST", "/api/journal", {"text": "t", "section": "mars"})[0], 400)
        self.assertEqual(self.call("POST", "/api/journal", {"text": "t", "bogus": 1})[0], 400)
        self.assertEqual(self.call("POST", "/api/journal", {"text": "t"})[0], 201)
        status, answer = self.call("PATCH", "/api/journal/1", {"text": "zmena"})  # denik se nemeni
        self.assertEqual(status, 400)
        self.assertIn("jen pri zalozeni", answer["error"])
        self.assertEqual(self.call("GET", "/api/backlog/999")[0], 404)
        self.assertEqual(self.call("PATCH", "/api/backlog/999", {"title": "x"})[0], 404)
        self.assertEqual(self.call("GET", "/api/nothing")[0], 404)
        self.assertEqual(self.call("GET", "/api/backlog/1/neco")[0], 404)

    def test_question_answer_sets_status_and_user_event(self):
        _status, question = self.call(
            "POST", "/api/backlog", {"kind": "question", "title": "Smim?", "blocking": 1, "section": "app"}, actor="agent-app"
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
        status, row = self.call("POST", "/api/links", {"section": "core", "title": "Repo", "url": "https://example.org/x"})
        self.assertEqual(status, 201)
        status, row = self.call("PATCH", f"/api/links/{row['id']}", {"url": "/cesta/k/repozitari"})
        self.assertEqual(row["url"], "/cesta/k/repozitari")
        self.assertEqual(len(self.call("GET", "/api/links?section=core")[1]), 1)

    def test_previews_copy_and_serve_image(self):
        image = self.root / "render.png"
        image.write_bytes(b"\x89PNG\r\n\x1a\n" + b"x" * 32)
        self.assertEqual(self.call("POST", "/api/previews", {"title": "t", "path": "relative.png"})[0], 400)
        self.assertEqual(self.call("POST", "/api/previews", {"title": "t", "path": str(self.db_path)})[0], 400)
        status, row = self.call("POST", "/api/previews", {"section": "app", "step": "fit", "title": "Fit", "path": str(image)},
                                actor="agent-app")
        self.assertEqual((status, row["author"]), (201, "agent-app"))
        image.unlink()  # galerie drzi vlastni kopii
        with urllib.request.urlopen(f"{self.url}/api/previews/{row['id']}/image", timeout=5) as response:
            self.assertEqual(response.headers["Content-Type"], "image/png")
            self.assertTrue(response.read().startswith(b"\x89PNG"))
        self.assertEqual(self.call("GET", "/api/previews/999/image")[0], 404)

    def test_previews_are_authorized_before_the_file_is_copied(self):
        image = self.root / "render.png"
        image.write_bytes(b"\x89PNG\r\n\x1a\n" + b"x" * 32)
        body = {"section": "core", "title": "Cizi", "path": str(image)}
        self.refused("POST", "/api/previews", body, "agent-app", "zapis do useku 'core'")
        self.refused("POST", "/api/previews", body, "", "ITHACA_ORCH_ACTOR")
        self.assertEqual(self.call("GET", "/api/previews")[1], [])
        self.assertFalse((self.root / "data" / "previews").exists())

    def test_streams_link_journal_and_backlog(self):
        _status, stream = self.call("POST", "/api/streams", {"section": "core", "title": "M0", "status": "active"})
        self.call("POST", "/api/journal", {"text": "start", "stream": stream["id"]})
        self.call("POST", "/api/journal", {"text": "jinde"})
        _status, rows = self.call("GET", f"/api/journal?stream={stream['id']}")
        self.assertEqual([r["text"] for r in rows], ["start"])
        _status, item = self.call("POST", "/api/backlog", {"title": "ukol"})
        self.assertEqual(item["stream"], 0)
        status, item = self.call("PATCH", f"/api/backlog/{item['id']}", {"stream": stream["id"]})
        self.assertEqual((status, item["stream"]), (200, stream["id"]))
        self.assertEqual(self.call("PATCH", f"/api/streams/{stream['id']}", {"status": "bogus"})[0], 400)

    def test_migration_adds_new_columns(self):
        self.stop_server()
        conn = sqlite3.connect(str(self.db_path))
        conn.execute("DROP TABLE journal")
        conn.execute("CREATE TABLE journal (id INTEGER PRIMARY KEY AUTOINCREMENT, created_at TEXT NOT NULL, "
                     "updated_at TEXT NOT NULL, agent TEXT NOT NULL, section TEXT NOT NULL, task TEXT NOT NULL, "
                     "status TEXT NOT NULL, text TEXT NOT NULL)")
        conn.execute("INSERT INTO journal (created_at, updated_at, agent, section, task, status, text) "
                     "VALUES ('t', 't', 'a', 'core', '', 'info', 'stary zaznam')")
        conn.commit()
        conn.close()
        self.start_server()
        _status, rows = self.call("GET", "/api/journal")
        # Nova pole vcetne sloupce "commit" (klicove slovo SQL) se doplni s vychozi hodnotou.
        self.assertEqual((rows[0]["text"], rows[0]["stream"], rows[0]["commit"], rows[0]["branch"]), ("stary zaznam", 0, "", ""))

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
        actors = ["koordinator", "agent-core", "agent-app"]
        sections = ["main", "core", "app"]

        def write(index):
            self.call("POST", "/api/journal", {"section": sections[index % 3], "text": f"zapis {index}"}, actor=actors[index % 3])

        threads = [threading.Thread(target=write, args=(i,)) for i in range(30)]
        for thread in threads:
            thread.start()
        for thread in threads:
            thread.join()
        self.assertEqual(self.call("GET", "/api/summary")[1]["counts"]["journal"], 30)

    def test_server_writes_nothing_into_journal_on_its_own(self):
        # Start serveru ani odmitnuty zapis do ciziho useku nezanechaji v deniku zaznam.
        self.refused("POST", "/api/backlog", {"title": "cizi", "section": "core"}, "agent-app")
        self.assertEqual(self.call("GET", "/api/journal")[1], [])


class MetaTest(PortalCase):
    """Jeden rezim: kazdy server ma projekt, vsechny zdroje a jejich pole."""

    def test_meta_lists_all_resources_project_and_fixed_fields(self):
        _status, meta = self.call("GET", "/api/meta")
        self.assertEqual(meta["sections"], ["main", "core", "app"])
        self.assertEqual(list(meta["resources"]), [
            "journal", "posts", "backlog", "api-items", "decisions", "links", "previews", "streams", "findings",
            "test-results", "contracts", "feedback", "gates", "checks", "screen-reviews"])
        self.assertEqual(meta["project"]["title"], "Testovací projekt")
        self.assertEqual(meta["project"]["coordinator"], "koordinator")
        self.assertEqual(meta["project"]["actors"]["kontrolor"], "reviewer")
        self.assertEqual(meta["resources"]["backlog"]["enums"]["status"],
                         ["open", "in_progress", "handed_over", "accepted", "answered", "rejected", "duplicate"])
        self.assertIn("duplicate", meta["resources"]["findings"]["enums"]["status"])
        for resource, fields in (("journal", ["commit", "branch"]), ("decisions", ["decided_by", "supersedes"]),
                                 ("findings", ["code"])):
            for field in fields:
                self.assertIn(field, meta["resources"][resource]["fixed"], resource)
                self.assertNotIn(field, meta["resources"][resource]["patch"], resource)
        for field in ("commit", "replaced_by"):
            self.assertIn(field, meta["resources"]["backlog"]["patch"])
        self.assertIn("progress", meta["resources"]["streams"]["patch"])
        self.assertIn("pinned", meta["resources"]["posts"]["patch"])
        self.assertEqual(self.call("GET", "/api/codemaps")[1], [])
        _status, summary = self.call("GET", "/api/summary")
        self.assertEqual(list(summary["counts"]), list(meta["resources"]))

    def test_default_section_is_the_projects(self):
        self.assertEqual(self.call("POST", "/api/backlog", {"title": "t"})[1]["section"], "main")

    def test_project_routes_answer_without_optional_files(self):
        for path in ("/api/findings", "/api/test-results", "/api/documents", "/api/diagrams", "/api/modules",
                     "/api/contracts", "/api/feedback", "/api/gates", "/api/checks", "/api/library",
                     "/api/glossary", "/api/features", "/api/gui", "/api/rules", "/api/screens", "/api/sails"):
            self.assertEqual(self.call("GET", path)[0], 200, path)

    def test_server_needs_a_project(self):
        import server
        with self.assertRaises(ValueError):
            server.make_server(self.root / "jina-data", 0, None)
        self.assertFalse(hasattr(server, "CODEMAP_ROOTS"))
        self.assertFalse(hasattr(server.db, "DEFAULT_SECTIONS"))
        self.assertFalse(hasattr(server.db, "PROJECT_RESOURCES"))


class DataRulesTest(PortalCase):
    """Pravidla dat: stavy backlogu a nalezu, jedinecny kod nalezu, navaznost rozhodnuti, pole jen pro zalozeni."""

    def test_backlog_statuses_and_accept_needs_commit(self):
        _status, task = self.call("POST", "/api/backlog", {"title": "Ukol", "section": "core"}, actor="agent-core")
        self.assertEqual((task["commit"], task["replaced_by"]), ("", 0))
        status, answer = self.call("PATCH", f"/api/backlog/{task['id']}", {"status": "done"})
        self.assertEqual(status, 400)
        self.assertIn("handed_over", answer["error"])
        # Predani bez commitu neprojde (stejne pravidlo jako u prijeti); nic se nezmeni.
        status, answer = self.call("PATCH", f"/api/backlog/{task['id']}", {"status": "handed_over"}, actor="agent-core")
        self.assertEqual(status, 400)
        for fragment in ("'handed_over'", "'commit'", "bez commitu: <duvod>", "commitni"):
            self.assertIn(fragment, answer["error"])
        self.assertEqual(self.call("GET", f"/api/backlog/{task['id']}")[1]["status"], "open")
        self.assertEqual(self.call("POST", "/api/backlog", {"title": "x", "status": "handed_over"})[0], 400)
        status, row = self.call("PATCH", f"/api/backlog/{task['id']}",
                                {"status": "handed_over", "commit": "bez commitu: jen pruzkum, zadna zmena v repu"}, actor="agent-core")
        self.assertEqual((status, row["status"]), (200, "handed_over"))
        # Commit predane polozky nejde smazat; novy hash ano.
        self.assertEqual(self.call("PATCH", f"/api/backlog/{task['id']}", {"commit": ""}, actor="agent-core")[0], 400)
        self.assertEqual(self.call("PATCH", f"/api/backlog/{task['id']}", {"commit": "0aa11bb"}, actor="agent-core")[0], 200)
        # Commit ulozeny predem: predani ho v temze zapisu nepotrebuje.
        _status, early = self.call("POST", "/api/backlog", {"title": "Driv commit", "section": "core"}, actor="agent-core")
        self.assertEqual(self.call("PATCH", f"/api/backlog/{early['id']}", {"commit": "1234567"}, actor="agent-core")[0], 200)
        self.assertEqual(self.call("PATCH", f"/api/backlog/{early['id']}", {"status": "handed_over"}, actor="agent-core")[0], 200)
        self.call("PATCH", f"/api/backlog/{task['id']}", {"status": "open", "commit": ""})
        status, answer = self.call("PATCH", f"/api/backlog/{task['id']}", {"status": "accepted"})
        self.assertEqual(status, 400)
        self.assertIn("'commit'", answer["error"])
        self.assertIn("bez commitu: <duvod>", answer["error"])
        status, row = self.call("PATCH", f"/api/backlog/{task['id']}", {"status": "accepted", "commit": "0123abc"})
        self.assertEqual((status, row["status"], row["commit"]), (200, "accepted", "0123abc"))
        # Commit uz je ulozeny: dalsi prijeti ho nepotrebuje znovu, ale smazat ho u prijate polozky nejde.
        self.call("PATCH", f"/api/backlog/{task['id']}", {"status": "open"})
        self.assertEqual(self.call("PATCH", f"/api/backlog/{task['id']}", {"status": "accepted"})[0], 200)
        self.assertEqual(self.call("PATCH", f"/api/backlog/{task['id']}", {"commit": " "})[0], 400)
        # Prace bez commitu: vyslovny text misto hashe (posila ho i webGUI).
        _status, other = self.call("POST", "/api/backlog", {"title": "Bez kodu"})
        status, row = self.call("PATCH", f"/api/backlog/{other['id']}",
                                {"status": "accepted", "commit": "bez commitu: přijato uživatelem ve webu"}, actor="user")
        self.assertEqual((status, row["status"]), (200, "accepted"))
        # Stejne pravidlo plati pri zalozeni.
        self.assertEqual(self.call("POST", "/api/backlog", {"title": "x", "status": "accepted"})[0], 400)
        self.assertEqual(self.call("POST", "/api/backlog", {"title": "x", "status": "accepted", "commit": "abc"})[0], 201)

    def test_backlog_duplicate_needs_existing_other_row(self):
        first = self.call("POST", "/api/backlog", {"title": "Prvni"})[1]
        second = self.call("POST", "/api/backlog", {"title": "Druhy"})[1]
        path = f"/api/backlog/{second['id']}"
        status, answer = self.call("PATCH", path, {"status": "duplicate"})
        self.assertEqual(status, 400)
        self.assertIn("replaced_by", answer["error"])
        self.assertEqual(self.call("PATCH", path, {"status": "duplicate", "replaced_by": 999})[0], 400)
        self.assertEqual(self.call("PATCH", path, {"status": "duplicate", "replaced_by": second["id"]})[0], 400)
        self.assertEqual(self.call("PATCH", path, {"replaced_by": -1})[0], 400)
        status, row = self.call("PATCH", path, {"status": "duplicate", "replaced_by": first["id"]})
        self.assertEqual((status, row["status"], row["replaced_by"]), (200, "duplicate", first["id"]))
        self.assertEqual(self.call("PATCH", path, {"replaced_by": 0})[0], 400)  # duplicitni polozka musi nekam ukazovat

    def test_findings_code_is_unique_and_duplicate_status(self):
        status, first = self.call("POST", "/api/findings", {"code": "CORE-1", "title": "Prvni", "section": "core"}, actor="agent-core")
        self.assertEqual(status, 201)
        status, answer = self.call("POST", "/api/findings", {"code": "CORE-1", "title": "Znovu", "section": "app"}, actor="agent-app")
        self.assertEqual(status, 400)
        self.assertIn(f"uz existuje (id {first['id']})", answer["error"])
        self.assertIn("dalsi volny kod", answer["error"])
        second = self.call("POST", "/api/findings", {"code": "CORE-2", "title": "Totez"})[1]
        path = f"/api/findings/{second['id']}"
        self.assertEqual(self.call("PATCH", path, {"status": "duplicate"})[0], 400)
        self.assertEqual(self.call("PATCH", path, {"status": "duplicate", "replaced_by": 999})[0], 400)
        status, row = self.call("PATCH", path, {"status": "duplicate", "replaced_by": first["id"]})
        self.assertEqual((status, row["status"], row["replaced_by"]), (200, "duplicate", first["id"]))
        # Jedinecnost hlida kod, ne index: databaze zadny jedinecny index na kodu nema.
        conn = sqlite3.connect(str(self.db_path))
        try:
            indexes = conn.execute("SELECT sql FROM sqlite_master WHERE type = 'index' AND tbl_name = 'findings'").fetchall()
        finally:
            conn.close()
        self.assertEqual([sql for (sql,) in indexes if sql and "UNIQUE" in sql.upper()], [])

    def test_concurrent_posts_with_one_code_create_one_finding(self):
        results = []

        def write(index):
            results.append(self.call("POST", "/api/findings", {"code": "SPOL-1", "title": f"soubeh {index}"})[0])

        threads = [threading.Thread(target=write, args=(i,)) for i in range(12)]
        for thread in threads:
            thread.start()
        for thread in threads:
            thread.join()
        self.assertEqual(sorted(results), [201] + [400] * 11)
        self.assertEqual(len(self.call("GET", "/api/findings?code=SPOL-1")[1]), 1)

    def test_decisions_decided_by_and_supersedes(self):
        status, first = self.call("POST", "/api/decisions", {"title": "Prvni"})
        self.assertEqual((status, first["decided_by"], first["supersedes"], first["superseded_by"]), (201, "coordinator", 0, 0))
        self.assertEqual(self.call("POST", "/api/decisions", {"title": "x", "decided_by": "nikdo"})[0], 400)
        status, answer = self.call("POST", "/api/decisions", {"title": "x", "supersedes": 999})
        self.assertEqual(status, 400)
        self.assertIn("existujiciho rozhodnuti", answer["error"])
        status, second = self.call("POST", "/api/decisions", {"title": "Druhe", "decided_by": "user", "supersedes": first["id"]},
                                   actor="user")
        self.assertEqual((status, second["decided_by"], second["supersedes"]), (201, "user", first["id"]))
        self.assertEqual(self.call("GET", f"/api/decisions/{first['id']}")[1]["superseded_by"], second["id"])
        listed = {row["id"]: row["superseded_by"] for row in self.call("GET", "/api/decisions")[1]}
        self.assertEqual(listed, {first["id"]: second["id"], second["id"]: 0})
        # Rozhodnuti se nemeni, ani nova pole.
        for body in ({"decided_by": "agent"}, {"supersedes": 0}, {"title": "jinak"}):
            status, answer = self.call("PATCH", f"/api/decisions/{first['id']}", body)
            self.assertEqual(status, 400)
            # Zprava rika, jak se rozhodnuti meni: novym rozhodnutim, ktere toto nahrazuje.
            for fragment in ("tato pole nelze menit", "nove rozhodnuti", f"supersedes={first['id']}"):
                self.assertIn(fragment, answer["error"])
        # U jinych zdroju se o rozhodnutich nemluvi.
        _status, entry = self.call("POST", "/api/journal", {"text": "x"})
        self.assertNotIn("supersedes", self.call("PATCH", f"/api/journal/{entry['id']}", {"text": "y"})[1]["error"])

    def test_journal_commit_and_branch_are_create_only(self):
        status, row = self.call("POST", "/api/journal", {"text": "hotovo", "status": "done", "commit": "0123abc", "branch": "prace"})
        self.assertEqual((status, row["commit"], row["branch"]), (201, "0123abc", "prace"))
        self.assertEqual(self.call("GET", "/api/journal?commit=0123abc")[1][0]["id"], row["id"])
        status, answer = self.call("PATCH", f"/api/journal/{row['id']}", {"commit": "jiny"})
        self.assertEqual(status, 400)
        self.assertIn("commit", answer["error"])

    def test_history_records_only_real_changes_oldest_first(self):
        _status, question = self.call("POST", "/api/backlog", {"kind": "question", "title": "Smim?"})
        path = f"/api/backlog/{question['id']}"
        self.assertEqual(self.call("GET", path + "/history")[1], [])
        self.call("PATCH", path, {"title": "Smim?", "priority": 1})  # titulek se nezmenil
        self.call("PATCH", path, {"answer": "Ano"}, actor="user")  # stav se zmeni sam na answered
        status, history = self.call("GET", path + "/history")
        self.assertEqual(status, 200)
        self.assertEqual([(h["field"], h["old"], h["new"], h["actor"]) for h in history],
                         [("priority", "2", "1", "koordinator"), ("answer", "", "Ano", "user"),
                          ("status", "open", "answered", "user")])
        self.assertEqual(sorted(history[0]), ["actor", "created_at", "field", "id", "new", "old", "resource", "row_id"])
        self.assertEqual({h["resource"] for h in history}, {"backlog"})
        self.assertLess(history[0]["id"], history[1]["id"])
        self.assertEqual(self.call("GET", "/api/backlog/999/history")[0], 404)
        # Historie je vlastni tabulka, ne udalosti: udalost vznikne i pri zapisu beze zmeny.
        self.assertEqual(len(self.call("GET", f"/api/events?since_id=1")[1]), 2)

    def test_contract_change_request_keeps_history(self):
        _status, contract = self.call("POST", "/api/contracts", {"title": "IStore", "section": "core"}, actor="agent-core")
        path = f"/api/contracts/{contract['id']}"
        self.call("PATCH", path, {"status": "frozen"})
        self.call("PATCH", path, {"status": "change_requested"}, actor="agent-core")
        self.call("PATCH", path, {"status": "frozen", "text": "v2"})
        history = self.call("GET", path + "/history")[1]
        self.assertEqual([(h["field"], h["new"], h["actor"]) for h in history],
                         [("status", "frozen", "koordinator"), ("status", "change_requested", "agent-core"),
                          ("status", "frozen", "koordinator"), ("text", "v2", "koordinator")])

    def test_summary_counts_open_tasks(self):
        for body in ({"title": "a"}, {"title": "b", "kind": "bug", "status": "in_progress"},
                     {"title": "c", "kind": "idea", "status": "handed_over", "commit": "abc"}, {"title": "d", "status": "rejected"},
                     {"title": "e", "status": "accepted", "commit": "abc"}, {"title": "f", "kind": "question"}):
            self.assertEqual(self.call("POST", "/api/backlog", body)[0], 201, body)
        summary = self.call("GET", "/api/summary")[1]
        self.assertEqual(summary["open_tasks"], 3)
        self.assertEqual(len(summary["open_questions"]), 1)

    def test_generated_resources_need_source(self):
        for resource, body in (("test-results", {"run": "r", "target": "t"}), ("gates", {"gate": "lint"})):
            status, answer = self.call("POST", f"/api/{resource}", body, actor=GENERATOR)
            self.assertEqual(status, 400, resource)
            self.assertIn("'source'", answer["error"])
            self.assertEqual(self.call("POST", f"/api/{resource}", dict(body, source=" "), actor=GENERATOR)[0], 400)
            status, row = self.call("POST", f"/api/{resource}", dict(body, source="vystup.xml @ t"), actor=GENERATOR)
            self.assertEqual((status, row["author"]), (201, GENERATOR), resource)
            self.assertEqual(self.call("PATCH", f"/api/{resource}/{row['id']}", {"source": ""}, actor=GENERATOR)[0], 400)
            self.assertEqual(self.call("PATCH", f"/api/{resource}/{row['id']}", {"status": "fail"}, actor=GENERATOR)[0], 200)

    def test_required_field_cannot_be_emptied(self):
        _status, row = self.call("POST", "/api/backlog", {"title": "Ukol"})
        self.assertEqual(self.call("PATCH", f"/api/backlog/{row['id']}", {"title": ""})[0], 400)


if __name__ == "__main__":
    unittest.main()
