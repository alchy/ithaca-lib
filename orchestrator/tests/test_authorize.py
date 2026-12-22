"""Testy prava zapisu: role zapisujicich, useky, zdroje, pole a autorstvi (server.authorize).

@component orchestrator/tests
@purpose Testy pravidel zapisu: kazda povolena i odmitnuta cesta vcetne zprav, ktere rikaji, co udelat.
@depends orchestrator
"""

import json
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from support import MINIMAL_PROJECT, PortalCase  # noqa: E402

import project  # noqa: E402
import server  # noqa: E402

RESOURCES = ["journal", "posts", "backlog", "api-items", "decisions", "links", "previews", "streams", "findings",
             "test-results", "contracts", "feedback", "gates", "checks", "screen-reviews"]
# Zdroje, do kterych smi role zapsat (koordinator a uzivatel: vse krome vysledku testu a bran).
ALLOWED = {
    "koordinator": set(RESOURCES) - {"test-results", "gates"},
    "zastupce": set(RESOURCES) - {"test-results", "gates"},
    "user": set(RESOURCES) - {"test-results", "gates"},
    "agent-core": {"journal", "backlog", "feedback", "findings", "contracts", "api-items", "links", "previews"},
    "pomocnik": {"journal", "backlog", "feedback"},
    "review-prvni": {"checks", "screen-reviews", "findings", "journal", "feedback"},
    "kontrolor": {"checks", "screen-reviews", "findings", "journal", "feedback"},
    "generator": {"test-results", "gates", "findings", "streams", "journal"},
    "lint-gen": {"test-results", "gates", "findings", "streams", "journal"},
}
# Usek, do ktereho jmeno v matici zapisuje: agent do sveho, agent bez useku do vychoziho.
SECTION = {"agent-core": "core", "pomocnik": "main"}


class RoleTest(unittest.TestCase):
    """Odvozeni role ze jmena (project.actor_role) a kontrola klice 'actors'."""

    def load(self, **changes):
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder) / "project.json"
            path.write_text(json.dumps(dict(MINIMAL_PROJECT, **changes)), encoding="utf-8")
            return project.load_project(path)

    def test_effective_roles(self):
        config = self.load()
        expected = {"user": "user", "koordinator": "coordinator", "zastupce": "coordinator", "agent-core": "agent",
                    "agent-app": "agent", "pomocnik": "agent", "kontrolor": "reviewer", "review-novy": "reviewer",
                    "generator": "generator", "lint-gen": "generator", "agent": None, "nekdo": None, "review-": None,
                    "generator-x": None, "": None}
        self.assertEqual({name: project.actor_role(config, name) for name in expected}, expected)
        self.assertEqual(project.owned_sections(config, "agent-core"), ["core"])
        self.assertEqual(project.owned_sections(config, "pomocnik"), [])
        self.assertEqual(project.coordinator_name(config), "koordinator")

    def test_coordinator_without_owner_of_default_section(self):
        config = self.load(owners={"core": "agent-core"})
        self.assertEqual(project.coordinator_name(config), "coordinator")
        self.assertEqual(project.actor_role(config, "coordinator"), "coordinator")
        self.assertIsNone(project.actor_role(config, "koordinator"))

    def test_actors_key_is_optional_and_validated(self):
        raw = dict(MINIMAL_PROJECT)
        del raw["actors"]
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder) / "project.json"
            path.write_text(json.dumps(raw), encoding="utf-8")
            self.assertEqual(project.load_project(path)["actors"], {})
        for actors in (["kontrolor"], {"Velke": "agent"}, {"x": "admin"}, {"user": "coordinator"},
                       {"generator": "agent"}, {"koordinator": "agent"}, {"agent-core": "reviewer"}):
            with self.assertRaises(project.ProjectError, msg=str(actors)):
                self.load(actors=actors)
        # Vlastnik useku smi byt v 'actors' jako agent nebo jako dalsi koordinator.
        self.assertEqual(project.actor_role(self.load(actors={"agent-core": "coordinator"}), "agent-core"), "coordinator")
        self.assertEqual(project.actor_role(self.load(actors={"agent-core": "agent"}), "agent-core"), "agent")

    def test_known_actors_lists_how_to_fix_the_name(self):
        text = project.known_actors(self.load())
        for fragment in ("koordinator (koordinator)", "zastupce (koordinator)", "agent-core (usek core)",
                         "agent-app (usek app)", "pomocnik (agent bez useku)", "kontrolor (revizor)",
                         "lint-gen (generator)", "review-<jmeno> (revizor)", "generator (generator)"):
            self.assertIn(fragment, text)

    def test_authorize_is_one_function_for_every_write(self):
        config = self.load()
        # Vraci telo k zapisu: autorstvi doplni tataz funkce, ktera rozhoduje o pravu.
        self.assertEqual(server.authorize(config, "agent-core", "POST", "backlog", {"section": "core"}),
                         {"section": "core", "author": "agent-core"})
        self.assertEqual(server.authorize(config, "agent-core", "PATCH", "backlog", {"title": "x"}, {"id": 1, "section": "core"}),
                         {"title": "x"})
        self.assertEqual(server.authorize(config, "review-a", "PATCH", "checks", {"status": "ok"}, {"id": 1, "section": "core"}),
                         {"status": "ok", "reviewer": "review-a"})
        self.assertEqual(server.authorize(config, "agent-core", "PUT", "state", {"key": "app:web", "value": "1"}),
                         {"key": "app:web", "value": "1"})
        with self.assertRaises(PermissionError):
            server.authorize(config, "agent-core", "POST", "backlog", {"section": "core", "author": "agent-app"})
        with self.assertRaises(PermissionError):
            server.authorize(config, "agent-core", "POST", "backlog", {"section": "app"})
        with self.assertRaises(PermissionError):
            server.authorize(config, "agent-core", "PATCH", "backlog", {"title": "x"}, {"id": 1, "section": "app"})
        with self.assertRaises(PermissionError):
            server.authorize(config, "agent-core", "PUT", "state", {"key": "phase", "value": "2"})
        with self.assertRaises(server.db.ValidationError):
            server.authorize(config, "generator", "POST", "gates", {"gate": "lint"})
        # Telo, ktere neni objekt, pravo zapisu neshodi; tvar odmitne az datova vrstva (400).
        self.assertEqual(server.authorize(config, "koordinator", "POST", "backlog", ["neni objekt"]), ["neni objekt"])


class AuthorizeCase(PortalCase):
    def body(self, resource, section=None):
        bodies = {
            "journal": {"text": "zaznam"},
            "posts": {"text": "post"},
            "backlog": {"title": "ukol"},
            "api-items": {"title": "pozadavek"},
            "decisions": {"title": "rozhodnuti"},
            "links": {"title": "odkaz", "url": "https://example.org"},
            "previews": {"title": "nahled", "path": str(self.image)},
            "streams": {"title": "faze"},
            "findings": {"title": "nalez", "code": f"N-{self.counter}"},
            "test-results": {"run": "beh", "target": "sada", "source": "vystup.xml @ t"},
            "contracts": {"title": "rozhrani"},
            "feedback": {"title": "navrh"},
            "gates": {"gate": "lint", "source": "lint.txt @ t"},
            "checks": {"module_id": "store", "title": "invariant"},
            "screen-reviews": {"screen_id": "NENI", "platform": "cli", "verdict": "match"},
        }
        self.counter += 1
        return dict(bodies[resource], **({"section": section} if section and resource != "screen-reviews" else {}))

    def prepare(self):
        self.counter = 1
        self.image = self.root / "render.png"
        self.image.write_bytes(b"\x89PNG\r\n\x1a\n" + b"x" * 32)


class UnknownActorTest(AuthorizeCase):
    def test_write_without_role_is_refused_with_instructions(self):
        writes = (("POST", "/api/journal", {"text": "t"}), ("PATCH", "/api/backlog/1", {"title": "x"}),
                  ("PUT", "/api/state", {"key": "app:web", "value": "5173"}),
                  ("POST", "/api/previews", self.body("previews")),
                  ("POST", "/api/screen-reviews", self.body("screen-reviews")))
        names = ("koordinator (koordinator)", "agent-core (usek core)", "agent-app (usek app)",
                 "review-<jmeno> (revizor)", "generator (generator)")
        for actor in ("agent", "nekdo-cizi", "review-", "generator-x"):
            for method, path, body in writes:
                message = self.refused(method, path, body, actor, "nema v projektu zadnou roli", "ITHACA_ORCH_ACTOR", *names)
                self.assertIn(f"'{actor}'", message)
        self.assertEqual(self.call("GET", "/api/journal")[1], [])
        self.assertNotIn("app:web", self.call("GET", "/api/state")[1])

    def test_write_without_any_name_says_that_no_name_was_given(self):
        """Chybejici (nebo prazdna) hlavicka X-Actor: zprava rika, ze jmeno chybi a jak ho nastavit, ne ze je nezname."""
        for headers in (None, {"X-Actor": "  "}):
            for method, path, body in (("POST", "/api/journal", {"text": "t"}), ("PATCH", "/api/backlog/1", {"title": "x"}),
                                       ("PUT", "/api/state", {"key": "app:web", "value": "5173"})):
                status, answer = self.call(method, path, body, actor="", headers=headers)
                self.assertEqual(status, 403, answer)
                for fragment in ("zapis bez jmena odmitnut", "chybi hlavicka X-Actor", "export ITHACA_ORCH_ACTOR=<jmeno>",
                                 "koordinator (koordinator)", "agent-core (usek core)", "review-<jmeno> (revizor)"):
                    self.assertIn(fragment, answer["error"])
                self.assertNotIn("zapisujici '", answer["error"])
                self.assertNotIn("'agent'", answer["error"])
        self.assertEqual(self.call("GET", "/api/journal")[1], [])

    def test_reading_needs_no_role(self):
        for path in ("/api/summary", "/api/meta", "/api/journal", "/api/state", "/api/events", "/api/backlog/1/history"):
            self.assertIn(self.call("GET", path, actor="")[0], (200, 404), path)


class ResourceByRoleTest(AuthorizeCase):
    def test_matrix_of_roles_and_resources(self):
        for actor, allowed in ALLOWED.items():
            for resource in RESOURCES:
                status, answer = self.call("POST", f"/api/{resource}", self.body(resource, SECTION.get(actor)), actor=actor)
                where = f"{actor} -> {resource}: {answer}"
                if resource not in allowed:
                    self.assertEqual(status, 403, where)
                elif resource == "screen-reviews":
                    self.assertEqual(status, 400, where)  # pravo ma, obrazovka v katalogu neni
                else:
                    self.assertEqual(status, 201, where)

    def test_patch_follows_the_same_resource_rule(self):
        stream = self.call("POST", "/api/streams", {"title": "faze"})[1]
        check = self.call("POST", "/api/checks", {"module_id": "store", "title": "invariant"})[1]
        post = self.call("POST", "/api/posts", {"text": "poznamka", "kind": "note"}, actor="user")[1]
        gate = self.call("POST", "/api/gates", {"gate": "lint", "source": "a @ t"}, actor="generator")[1]
        self.refused("PATCH", f"/api/streams/{stream['id']}", {"progress": 50}, "agent-core", "faze (streams)", "feedback")
        self.assertEqual(self.call("PATCH", f"/api/streams/{stream['id']}", {"progress": 50}, actor="generator")[0], 200)
        self.refused("PATCH", f"/api/checks/{check['id']}", {"status": "ok"}, "agent-core", "revizor", "review-<jmeno>")
        self.refused("PATCH", f"/api/posts/{post['id']}", {"status": "done"}, "agent-core", "uzivatel ve webu")
        self.refused("PATCH", f"/api/posts/{post['id']}", {"status": "done"}, "review-prvni")
        self.assertEqual(self.call("PATCH", f"/api/posts/{post['id']}", {"status": "done"}, actor="user")[0], 200)
        self.refused("PATCH", f"/api/gates/{gate['id']}", {"status": "pass"}, "koordinator", "jen generatory")
        self.refused("PATCH", f"/api/gates/{gate['id']}", {"status": "pass"}, "user", "jen generatory")
        self.assertEqual(self.call("PATCH", f"/api/gates/{gate['id']}", {"status": "pass"}, actor="lint-gen")[0], 200)

    def test_refusals_say_what_to_do_instead(self):
        self.refused("POST", "/api/decisions", {"title": "x", "section": "core"}, "agent-core",
                     "jen koordinator (koordinator) nebo uzivatel", "feedback", "kind=question")
        self.refused("POST", "/api/posts", {"text": "x", "section": "core"}, "agent-core", "do deniku")
        self.refused("POST", "/api/test-results", self.body("test-results"), "agent-core", "run.sh junit", "'source'")
        self.refused("POST", "/api/test-results", self.body("test-results"), "koordinator", "jen generatory")
        self.refused("POST", "/api/gates", self.body("gates"), "user", "jen generatory")
        self.refused("POST", "/api/checks", self.body("checks", "core"), "agent-core", "nalez (findings)")
        self.refused("POST", "/api/screen-reviews", self.body("screen-reviews"), "agent-core", "review-<jmeno>")
        self.refused("POST", "/api/backlog", {"title": "x"}, "review-prvni", "revizor 'review-prvni' nezapisuje",
                     "checks, feedback, findings, journal, screen-reviews")
        self.refused("POST", "/api/contracts", {"title": "x"}, "generator", "generator 'generator' nezapisuje")
        self.refused("POST", "/api/findings", {"title": "x", "code": "P-1"}, "pomocnik", "nevlastni zadny usek",
                     "denik, backlog a zpetnou vazbu", "usek pozadej koordinatora")

    def test_state_keys(self):
        for actor in ("koordinator", "zastupce", "user", "generator", "lint-gen"):
            self.assertEqual(self.call("PUT", "/api/state", {"key": "phase", "value": actor}, actor=actor)[0], 200, actor)
        for actor in ("agent-core", "pomocnik", "review-prvni", "kontrolor"):
            self.refused("PUT", "/api/state", {"key": "phase", "value": "x"}, actor, "app:<jmeno>")
            self.assertEqual(self.call("PUT", "/api/state", {"key": "app:web", "value": "5173"}, actor=actor)[0], 200, actor)
        self.assertEqual(self.call("GET", "/api/state")[1]["phase"], "lint-gen")
        # Chybny tvar tela je az druha kontrola: neznamy zapisujici dostane 403, znamy 400.
        self.assertEqual(self.call("PUT", "/api/state", {"value": "x"}, actor="koordinator")[0], 400)


class SectionRuleTest(AuthorizeCase):
    def test_agent_writes_only_into_own_section(self):
        self.assertEqual(self.call("POST", "/api/backlog", {"title": "svuj", "section": "core"}, actor="agent-core")[0], 201)
        message = self.refused("POST", "/api/backlog", {"title": "cizi", "section": "app"}, "agent-core",
                               "zapis do useku 'app' smi jen jeho vlastnik (agent-app) nebo koordinator (koordinator)",
                               "feedback do sveho useku")
        self.assertIn("'agent-core' zapisuje do useku core", message)
        # Bez pole section plati vychozi usek, ktery patri koordinatorovi.
        self.refused("POST", "/api/backlog", {"title": "bez useku"}, "agent-core",
                     "zapis do useku 'main' smi jen koordinator (koordinator)")
        self.assertEqual(len(self.call("GET", "/api/backlog")[1]), 1)

    def test_coordinators_and_user_write_anywhere(self):
        for actor in ("koordinator", "zastupce", "user"):
            for section in ("main", "core", "app"):
                self.assertEqual(self.call("POST", "/api/backlog", {"title": "t", "section": section}, actor=actor)[0], 201)

    def test_reviewer_and_generator_write_into_any_section(self):
        for index, actor in enumerate(("review-prvni", "kontrolor", "generator", "lint-gen")):
            for section in ("main", "core", "app"):
                body = {"title": "t", "code": f"X-{index}-{section}", "section": section}
                self.assertEqual(self.call("POST", "/api/findings", body, actor=actor)[0], 201, actor)

    def test_patch_checks_stored_and_new_section(self):
        own = self.call("POST", "/api/backlog", {"title": "svuj", "section": "core"}, actor="agent-core")[1]
        foreign = self.call("POST", "/api/backlog", {"title": "cizi", "section": "app"}, actor="agent-app")[1]
        self.refused("PATCH", f"/api/backlog/{foreign['id']}", {"title": "prepsano"}, "agent-core", "zapis do useku 'app'")
        self.refused("PATCH", f"/api/backlog/{own['id']}", {"section": "app"}, "agent-core", "zapis do useku 'app'")
        self.assertEqual(self.call("PATCH", f"/api/backlog/{own['id']}", {"title": "upraveno"}, actor="agent-core")[0], 200)
        status, moved = self.call("PATCH", f"/api/backlog/{own['id']}", {"section": "app"})
        self.assertEqual((status, moved["section"]), (200, "app"))
        self.assertEqual(self.call("GET", f"/api/backlog/{foreign['id']}")[1]["title"], "cizi")
        # Neexistujici zaznam: znamy agent dostane 404, ne 403.
        self.assertEqual(self.call("PATCH", "/api/backlog/999", {"title": "x"}, actor="agent-core")[0], 404)

    def test_agent_without_section_writes_only_three_resources_into_default_section(self):
        for resource in ("journal", "backlog", "feedback"):
            self.assertEqual(self.call("POST", f"/api/{resource}", self.body(resource), actor="pomocnik")[0], 201, resource)
            self.refused("POST", f"/api/{resource}", self.body(resource, "core"), "pomocnik", "zapis do useku 'core'")


class FieldRuleTest(AuthorizeCase):
    def test_contract_status(self):
        status, contract = self.call("POST", "/api/contracts", {"title": "IStore", "section": "core"}, actor="agent-core")
        self.assertEqual((status, contract["status"]), (201, "draft"))
        path = f"/api/contracts/{contract['id']}"
        self.refused("POST", "/api/contracts", {"title": "X", "section": "core", "status": "frozen"}, "agent-core",
                     "jen koordinator (koordinator) nebo uzivatel", "change_requested")
        self.refused("PATCH", path, {"status": "frozen"}, "agent-core", "change_requested", "target_kind=contract")
        self.assertEqual(self.call("PATCH", path, {"text": "navrh v1"}, actor="agent-core")[0], 200)  # navrh autor meni
        self.assertEqual(self.call("PATCH", path, {"status": "frozen"})[0], 200)
        # Zmrazeny kontrakt agent nemeni, jen pozada o zmenu; navrat do draft je na koordinatorovi.
        self.refused("PATCH", path, {"text": "potichu jinak"}, "agent-core", "je zmrazeny", "status=change_requested")
        self.refused("PATCH", path, {"status": "draft"}, "agent-core")
        self.assertEqual(self.call("PATCH", path, {"status": "change_requested"}, actor="agent-core")[0], 200)
        self.assertEqual(self.call("PATCH", path, {"status": "draft"}, actor="user")[0], 200)
        self.assertEqual(self.call("PATCH", path, {"status": "frozen"}, actor="zastupce")[0], 200)

    def test_feedback_decision(self):
        status, item = self.call("POST", "/api/feedback", {"title": "Rozdělit Store", "section": "core", "target_kind": "module"},
                                 actor="agent-core")
        self.assertEqual((status, item["decision"], item["author"]), (201, "pending", "agent-core"))
        path = f"/api/feedback/{item['id']}"
        self.refused("POST", "/api/feedback", {"title": "x", "section": "core", "decision": "accepted"}, "agent-core",
                     "rozhoduje jen koordinator (koordinator) nebo uzivatel")
        self.refused("POST", "/api/feedback", {"title": "x", "section": "core", "reason": "protoze"}, "agent-core")
        self.refused("PATCH", path, {"decision": "accepted"}, "agent-core", "pockej na rozhodnuti")
        self.refused("PATCH", path, {"reason": "sam sobe"}, "agent-core")
        self.refused("PATCH", path, {"decision": "rejected"}, "review-prvni")
        self.assertEqual(self.call("PATCH", path, {"text": "upresneni"}, actor="agent-core")[0], 200)
        status, item = self.call("PATCH", path, {"decision": "deferred", "reason": "po M1"}, actor="user")
        self.assertEqual((status, item["decision"], item["reason"]), (200, "deferred", "po M1"))
        self.assertEqual(self.call("PATCH", path, {"decision": "accepted", "reason": "ano"})[0], 200)

    def test_backlog_accept_and_answer(self):
        task = self.call("POST", "/api/backlog", {"title": "Ukol", "section": "core"}, actor="agent-core")[1]
        question = self.call("POST", "/api/backlog", {"title": "Smim?", "kind": "question", "section": "core"}, actor="agent-core")[1]
        path = f"/api/backlog/{task['id']}"
        self.assertEqual(self.call("PATCH", path, {"status": "in_progress"}, actor="agent-core")[0], 200)
        self.assertEqual(self.call("PATCH", path, {"status": "handed_over", "commit": "0123abc"}, actor="agent-core")[0], 200)
        self.refused("PATCH", path, {"status": "accepted"}, "agent-core", "jen koordinator (koordinator) nebo uzivatel",
                     "handed_over")
        self.refused("POST", "/api/backlog", {"title": "x", "section": "core", "status": "accepted", "commit": "abc"}, "agent-core")
        status, row = self.call("PATCH", path, {"status": "accepted"})  # commit ulozil agent pri predani
        self.assertEqual((status, row["status"], row["commit"]), (200, "accepted", "0123abc"))
        answer = f"/api/backlog/{question['id']}"
        self.refused("PATCH", answer, {"answer": "Ano"}, "agent-core", "jen uzivatel nebo koordinator")
        self.refused("PATCH", answer, {"status": "answered"}, "agent-core")
        self.refused("POST", "/api/backlog", {"title": "x", "section": "core", "kind": "question", "answer": "Ano"}, "agent-core")
        self.assertEqual(self.call("PATCH", answer, {"answer": "Ano"})[1]["status"], "answered")
        self.assertEqual(self.call("PATCH", answer, {"status": "answered", "answer": "Ne"}, actor="user")[0], 200)

    def test_finding_statuses(self):
        finding = self.call("POST", "/api/findings", {"code": "CORE-1", "title": "Chyba", "section": "core"}, actor="agent-core")[1]
        path = f"/api/findings/{finding['id']}"
        # Bez dukazu neni co overit: i revizor dostane 400 s tim, co dukaz je (pravo zapisu se kontroluje driv).
        self.refused("PATCH", path, {"status": "verified"}, "agent-core", "jen revizor")
        status, answer = self.call("PATCH", path, {"status": "verified"}, actor="review-prvni")
        self.assertEqual(status, 400, answer)
        for fragment in ("'verified'", "'evidence'", "prikaz nebo test", "vysledek", "commit"):
            self.assertIn(fragment, answer["error"])
        self.assertEqual(self.call("PATCH", path, {"status": "verified", "evidence": "  "}, actor="review-prvni")[0], 400)
        self.assertEqual(self.call("GET", path)[1]["status"], "open")
        self.assertEqual(self.call("POST", "/api/findings", {"code": "CORE-9", "title": "x", "status": "verified"},
                                   actor="review-prvni")[0], 400)
        status, row = self.call("PATCH", path, {"status": "verified", "evidence": "test store_open prosel, commit 0123abc"},
                                actor="review-prvni")
        self.assertEqual((status, row["status"]), (200, "verified"))
        # Dukaz overeneho nalezu nejde smazat.
        self.assertEqual(self.call("PATCH", path, {"evidence": ""}, actor="review-prvni")[0], 400)
        self.assertEqual(self.call("PATCH", path, {"status": "fixed", "evidence": "test x"}, actor="agent-core")[0], 200)
        self.refused("PATCH", path, {"status": "verified"}, "agent-core", "jen revizor", "nikdy ten, kdo opravoval", "'fixed'")
        self.refused("PATCH", path, {"status": "verified"}, "koordinator", "ani koordinator")
        self.refused("PATCH", path, {"status": "verified"}, "zastupce")
        self.refused("POST", "/api/findings", {"code": "CORE-2", "title": "x", "section": "core", "status": "verified"}, "agent-core")
        for actor in ("review-prvni", "kontrolor", "generator", "lint-gen", "user"):
            self.call("PATCH", path, {"status": "fixed"})
            self.assertEqual(self.call("PATCH", path, {"status": "verified"}, actor=actor)[0], 200, actor)
        for state in ("refuted", "wontfix"):
            for actor in ("agent-core", "review-prvni", "generator"):
                self.refused("PATCH", path, {"status": state}, actor, "jen koordinator (koordinator) nebo uzivatel", "feedback")
            self.assertEqual(self.call("PATCH", path, {"status": state})[0], 200)
            self.assertEqual(self.call("PATCH", path, {"status": state}, actor="user")[0], 200)


class AuthorshipTest(AuthorizeCase):
    def test_server_fills_author_agent_and_reviewer(self):
        self.assertEqual(self.call("POST", "/api/backlog", {"title": "t", "section": "core"}, actor="agent-core")[1]["author"], "agent-core")
        self.assertEqual(self.call("POST", "/api/journal", {"text": "t", "section": "core"}, actor="agent-core")[1]["agent"], "agent-core")
        self.assertEqual(self.call("POST", "/api/journal", {"text": "t", "agent": ""}, actor="review-prvni")[1]["agent"], "review-prvni")
        self.assertEqual(self.call("POST", "/api/findings", {"title": "t", "code": "G-1"}, actor="lint-gen")[1]["author"], "lint-gen")
        self.assertEqual(self.call("POST", "/api/posts", {"text": "t"}, actor="user")[1]["author"], "user")
        self.assertEqual(self.call("POST", "/api/posts", {"text": "t"})[1]["author"], "koordinator")
        check = self.call("POST", "/api/checks", {"module_id": "store", "title": "invariant"}, actor="review-prvni")[1]
        self.assertEqual((check["reviewer"], check["author"]), ("review-prvni", "review-prvni"))

    def test_explicit_own_name_passes_and_foreign_name_is_refused(self):
        body = {"title": "t", "section": "core", "author": "agent-core"}
        self.assertEqual(self.call("POST", "/api/backlog", body, actor="agent-core")[0], 201)
        self.refused("POST", "/api/backlog", dict(body, author="agent-app"), "agent-core",
                     "pole 'author' musi byt tvoje jmeno ('agent-core'), ne 'agent-app'", "pole vynech",
                     "jen koordinator (koordinator) nebo uzivatel")
        self.refused("POST", "/api/journal", {"text": "t", "section": "core", "agent": "koordinator"}, "agent-core", "pole 'agent'")
        self.refused("POST", "/api/journal", {"text": "t", "agent": "orchestrator"}, "generator", "pole 'agent'")
        self.refused("POST", "/api/checks", {"module_id": "m", "title": "t", "reviewer": "nekdo"}, "review-prvni", "pole 'reviewer'")
        self.refused("POST", "/api/findings", {"title": "t", "code": "R-1", "author": "agent-core"}, "review-prvni", "pole 'author'")
        self.assertEqual(len(self.call("GET", "/api/backlog")[1]), 1)

    def test_coordinator_and_user_may_record_for_someone_else(self):
        for actor in ("koordinator", "zastupce", "user"):
            status, row = self.call("POST", "/api/backlog", {"title": "t", "section": "core", "author": "agent-core"}, actor=actor)
            self.assertEqual((status, row["author"]), (201, "agent-core"), actor)
            status, row = self.call("POST", "/api/journal", {"text": "t", "agent": "agent-app"}, actor=actor)
            self.assertEqual((status, row["agent"]), (201, "agent-app"), actor)

    def test_check_reviewer_follows_who_changes_the_status(self):
        check = self.call("POST", "/api/checks", {"module_id": "store", "title": "Klíče jen v enklávě"})[1]
        self.assertEqual((check["status"], check["reviewer"]), ("open", "koordinator"))
        path = f"/api/checks/{check['id']}"
        status, row = self.call("PATCH", path, {"status": "ok"}, actor="review-prvni")
        self.assertEqual((status, row["status"], row["reviewer"]), (200, "ok", "review-prvni"))
        self.refused("PATCH", path, {"status": "fail", "reviewer": "kontrolor"}, "review-prvni", "pole 'reviewer'")
        self.assertEqual(self.call("PATCH", path, {"text": "poznamka"}, actor="kontrolor")[1]["reviewer"], "review-prvni")
        self.assertEqual(self.call("PATCH", path, {"status": "fail", "reviewer": "kontrolor"})[1]["reviewer"], "kontrolor")


if __name__ == "__main__":
    unittest.main()
