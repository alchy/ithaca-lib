"""Projektovy portal (orchestrator): pasivni REST API a webGUI nad SQLite.

Jen standardni knihovna Pythonu (http.server + sqlite3), zadny Node build.
Server sam nic nespousti - agenty ridi koordinator; tady se jen cte a zapisuje.

Spusteni: orchestrator.py --project cesta/project.json start | serve (v projektu project-web/run.sh).
Tento soubor spousti spoustec (launcher.py) jako proces serveru:
    python3 orchestrator/server.py --project cesta/project.json --data-dir cesta/data [--port N]
Bez projektove konfigurace (project.json) server nebezi.

Kazdy zapis (POST, PATCH, PUT) prochazi funkci authorize(): podle role zapisujiciho (hlavicka
X-Actor, role z project.json) rozhodne, zda smi do zdroje, useku a pole zapsat. Jmeno je
deklarativni: pravidla chrani pred omylem, ne pred umyslem.

@component orchestrator
@purpose HTTP server: REST API, staticke webGUI, nahledy.
@depends -
"""

import argparse
import json
import os
import re
import shutil
import sys
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from urllib.parse import parse_qs, unquote, urlparse

sys.path.insert(0, str(Path(__file__).resolve().parent))
import architecture  # noqa: E402
import checkmeta  # noqa: E402
import db  # noqa: E402
import features  # noqa: E402
import mockups  # noqa: E402
import screens  # noqa: E402
import sails  # noqa: E402
import rules  # noqa: E402
import glossary  # noqa: E402
import designtokens  # noqa: E402
import project  # noqa: E402
import repository  # noqa: E402
import workplace  # noqa: E402
import trees  # noqa: E402

HERE = Path(__file__).resolve().parent
STATIC_DIR = HERE / "static"
# Prirucka portalu: reference REST API a popis webGUI; obe jsou v zalozce Dokumentace pod korenem "orchestrator".
DOCS_DIR = HERE / "docs"
API_DOC = DOCS_DIR / "api.md"
PORTAL_DOCS = (API_DOC, DOCS_DIR / "web.md")
MERMAID_JS = STATIC_DIR / "vendor" / "mermaid" / "mermaid.min.js"
MAX_BODY = 2 * 1024 * 1024  # 2 MB staci na text; chrani pred omylem poslanym souborem
MAX_PREVIEW = 64 * 1024 * 1024  # nejvetsi obrazek nahledu
IMAGE_TYPES = {
    ".png": "image/png",
    ".jpg": "image/jpeg",
    ".jpeg": "image/jpeg",
    ".webp": "image/webp",
    ".gif": "image/gif",
}

# Dokumentace projektu: jen Markdown, bez skrytych slozek a build vystupu; strop poctu souboru.
DOCUMENT_SUFFIX = ".md"
# HTML dokumentace se zobrazuje jen v iframe se sandboxem; skripty v ni nebezi.
HTML_SUFFIXES = (".html", ".htm")
HTML_CSP = "default-src 'none'; style-src 'unsafe-inline'; img-src data:; sandbox"
DOCUMENT_SKIP_DIRS = {"node_modules", "build", "3rd-party", "__pycache__"}
MAX_DOCUMENTS = 2000
MAX_DOCUMENT = 4 * 1024 * 1024
# Plachty (velke mapy zavislosti v SVG) lezi jen v <data-dir>/diagrams/; mimo ni se nic neservuje.
DIAGRAM_DIR_NAME = "diagrams"
# Vystup generatoru library_usage.py v datove slozce.
LIBRARY_USAGE_FILE = "library-usage.json"
# SVG se muze otevrit i primo v karte: zadne skripty, zadne vzdalene zdroje.
DIAGRAM_CSP = "default-src 'none'; style-src 'unsafe-inline'; img-src data:; sandbox"

CONTENT_TYPES = {
    ".html": "text/html; charset=utf-8",
    ".js": "application/javascript; charset=utf-8",
    ".css": "text/css; charset=utf-8",
    ".svg": "image/svg+xml",
}


# --- kdo smi co zapsat ------------------------------------------------------

# Zdroje, do kterych smi zapisovat role agent, revizor a generator ("state" = PUT /api/state).
# Koordinator a uzivatel smi vse krome vysledku testu a bran.
AGENT_RESOURCES = {"journal", "backlog", "feedback", "findings", "contracts", "api-items", "links", "previews", "state"}
SECTIONLESS_AGENT_RESOURCES = {"journal", "backlog", "feedback", "state"}
REVIEWER_RESOURCES = {"checks", "screen-reviews", "findings", "journal", "feedback", "state"}
GENERATOR_RESOURCES = {"test-results", "gates", "findings", "streams", "journal", "state"}
GENERATED_RESOURCES = {"test-results", "gates"}
# Klice stavu, ktere smi zapsat i agent a revizor: porty aplikaci projektu do zahlavi.
APPLICATION_STATE_PREFIX = "app:"
# Pole s autorstvim, ktera server pri POST doplni jmenem zapisujiciho (k poli "author", ma-li ho zdroj).
AUTHORSHIP_FIELDS = {"journal": ["agent"], "checks": ["reviewer"], "screen-reviews": ["reviewer"]}
ROLE_LABELS = {"user": "uzivatel", "coordinator": "koordinator", "agent": "agent", "reviewer": "revizor",
               "generator": "generator"}


def authorship_fields(resource):
    """Pole zdroje, ktera nesou jmeno zapisujiciho."""
    own = ["author"] if "author" in db.RESOURCES.get(resource, {}).get("fields", {}) else []
    return own + AUTHORSHIP_FIELDS.get(resource, [])


def _resource_refusal(config, actor, role, resource):
    """Text odmitnuti zapisu do zdroje, ktery role nesmi: kdo ho zapisuje a co ma zapisujici udelat misto toho."""
    coordinator = project.coordinator_name(config)
    who = f"{ROLE_LABELS[role]} '{actor}'"
    if resource in GENERATED_RESOURCES:
        return (f"zdroj '{resource}' zapisuji jen generatory z vystupu nastroju, ne {who}; vysledky testu zapis "
                f"prikazem 'run.sh junit', vlastni generator at zapisuje pod jmenem '{project.GENERATOR_ACTOR}' "
                "(nebo pod jmenem s roli generator v 'actors') a uvadi pole 'source'")
    hints = {
        "decisions": f"rozhodnuti zapisuje jen koordinator ({coordinator}) nebo uzivatel; navrh posli jako feedback "
                     "do sveho useku, otazku na uzivatele jako backlog kind=question",
        "posts": f"posty a poznamky zapisuje uzivatel ve webu nebo koordinator ({coordinator}); zpravu pro ostatni "
                 "zapis do deniku, navrh jako feedback",
        "streams": f"faze (streams) meni koordinator ({coordinator}), uzivatel nebo generator (run.sh import "
                   "z docs/roadmap.json); zmenu planu navrhni jako feedback target_kind=plan",
        "checks": f"body invariantu (checks) zapisuje revizor (jmeno {project.REVIEWER_PREFIX}<jmeno>) nebo "
                  f"koordinator ({coordinator}); vadu zapis jako nalez (findings)",
        "screen-reviews": f"verdikt shody GUI zapisuje revizor (jmeno {project.REVIEWER_PREFIX}<jmeno>) nebo "
                          f"koordinator ({coordinator}); odchylku, kterou vidis, zapis jako nalez (findings)",
        "state": f"stav portalu meni koordinator ({coordinator}), uzivatel nebo generator; {who} smi zapsat jen "
                 f"klice '{APPLICATION_STATE_PREFIX}<jmeno>' (porty aplikaci projektu)",
    }
    allowed = {"agent": AGENT_RESOURCES, "reviewer": REVIEWER_RESOURCES, "generator": GENERATOR_RESOURCES}[role]
    default = (f"zdroj '{resource}' {who} nezapisuje (smi: {', '.join(sorted(allowed - {'state'}))}); "
               f"pozadej koordinatora ({coordinator}), nebo to navrhni jako feedback")
    return hints.get(resource, default) if role != "generator" else default


def authorize(config, actor, method, resource, body, stored_row=None):
    """Rozhodne, zda zapis projde; jinak PermissionError (403) nebo db.ValidationError (400) s navodem.

    Jedine misto, kde se rozhoduje o pravu zapisu: role (project.actor_role), zdroj, usek, pole
    a autorstvi. Vraci telo, ktere se ma zapsat (s doplnenym jmenem zapisujiciho v polich s autorstvim).
    resource je jmeno zdroje, nebo "state" pro PUT /api/state; stored_row je ulozeny zaznam u PATCH
    (None u POST a kdyz zaznam neexistuje). Cteni (GET) se nekontroluje.
    """
    original, body = body, (body if isinstance(body, dict) else {})
    role = project.actor_role(config, actor) if actor else None
    coordinator = project.coordinator_name(config)
    if not actor:
        raise PermissionError(
            "zapis bez jmena odmitnut: pozadavek nenese zadne jmeno zapisujiciho (chybi hlavicka X-Actor; klient ji "
            "posila z promenne ITHACA_ORCH_ACTOR, ktera nejspis neni nastavena). Nastav sve jmeno a zapis zopakuj: "
            f"export ITHACA_ORCH_ACTOR=<jmeno>; jmena, ktera projekt zna: {project.known_actors(config)}")
    if role is None:
        raise PermissionError(
            f"zapisujici '{actor}' nema v projektu zadnou roli, zapis odmitnut; nastav promennou ITHACA_ORCH_ACTOR "
            f"(hlavicka X-Actor) na sve jmeno: {project.known_actors(config)}")
    full = role in ("user", "coordinator")
    creating = method == "POST"

    # Zdroj podle role.
    if full:
        if resource in GENERATED_RESOURCES:
            raise PermissionError(_resource_refusal(config, actor, role, resource))
    else:
        sectionless = role == "agent" and not project.owned_sections(config, actor)
        allowed = {"agent": SECTIONLESS_AGENT_RESOURCES if sectionless else AGENT_RESOURCES,
                   "reviewer": REVIEWER_RESOURCES, "generator": GENERATOR_RESOURCES}[role]
        if resource not in allowed:
            if sectionless and resource in AGENT_RESOURCES:
                raise PermissionError(
                    f"agent '{actor}' nevlastni zadny usek, smi zapsat jen denik, backlog a zpetnou vazbu "
                    f"do useku '{config['default_section']}'; o usek pozadej koordinatora ({coordinator})")
            raise PermissionError(_resource_refusal(config, actor, role, resource))

    if resource == "state":
        key = str(body.get("key", ""))
        if role in ("agent", "reviewer") and not key.startswith(APPLICATION_STATE_PREFIX):
            raise PermissionError(_resource_refusal(config, actor, role, resource))
        return original

    # Usek: agent jen do sveho (u zmeny usek ulozeneho zaznamu i novy usek z tela).
    if role == "agent":
        own = project.owned_sections(config, actor) or [config["default_section"]]
        touched = [body.get("section", config["default_section"])] if creating else []
        if not creating:
            touched = ([stored_row["section"]] if stored_row and "section" in stored_row else []) + (
                [body["section"]] if "section" in body else [])
        for section in touched:
            if section in config["sections"] and section not in own:
                owner = config["owners"].get(section)
                holder = f"jeho vlastnik ({owner})" if owner and owner != coordinator else "koordinator"
                both = f"{holder} nebo koordinator ({coordinator})" if holder != "koordinator" else f"koordinator ({coordinator})"
                raise PermissionError(
                    f"zapis do useku '{section}' smi jen {both}; '{actor}' zapisuje do useku "
                    f"{', '.join(own)}. Navrh zmeny posli jako feedback do sveho useku (target = cizi modul)")

    # Pole podle role.
    status = body.get("status")
    if resource in GENERATED_RESOURCES:
        if (creating and not str(body.get("source", "")).strip()) or (not creating and "source" in body and not str(body["source"]).strip()):
            raise db.ValidationError(
                f"zdroj '{resource}' potrebuje neprazdne pole 'source': odkud vysledek pochazi (soubor a cas zmeny, "
                "napr. 'vysledky.xml @ 2026-01-05 10:00:00')")
    elif resource == "contracts" and not full:
        if status is not None and status not in (("draft", "change_requested") if creating else ("change_requested",)):
            raise PermissionError(
                f"stav kontraktu '{status}' zapisuje jen koordinator ({coordinator}) nebo uzivatel; o zmenu "
                "zmrazeneho kontraktu pozadej stavem 'change_requested' a duvod zapis jako feedback target_kind=contract")
        if not creating and stored_row and stored_row.get("status") == "frozen" and set(body) - {"status"}:
            raise PermissionError(
                f"kontrakt #{stored_row['id']} je zmrazeny, jeho text meni jen koordinator ({coordinator}); pozadej "
                "o zmenu: PATCH status=change_requested a duvod jako feedback target_kind=contract")
    elif resource == "feedback" and not full:
        decided = body.get("decision", "pending") != "pending"
        reasoned = bool(str(body.get("reason", "")).strip()) if creating else "reason" in body
        if decided or reasoned:
            raise PermissionError(
                f"o zpetne vazbe rozhoduje jen koordinator ({coordinator}) nebo uzivatel (pole 'decision' a 'reason'); "
                "sam zapis jen navrh a pockej na rozhodnuti")
    elif resource == "backlog" and not full:
        if status == "accepted":
            raise PermissionError(
                f"stav 'accepted' zapisuje jen koordinator ({coordinator}) nebo uzivatel po overeni a slouceni; "
                "svou praci predej stavem 'handed_over' a zaznamem deniku 'done' s commitem")
        answering = bool(str(body.get("answer", "")).strip()) if creating else "answer" in body
        if answering or status == "answered":
            raise PermissionError(
                f"odpoved na otazku (pole 'answer', stav 'answered') zapisuje jen uzivatel nebo koordinator "
                f"({coordinator}); svuj nazor napis do textu otazky nebo jako feedback")
    elif resource == "findings":
        if status == "verified" and role not in ("reviewer", "generator", "user"):
            raise PermissionError(
                f"stav 'verified' zapisuje jen revizor (jmeno {project.REVIEWER_PREFIX}<jmeno>), generator nebo "
                "uzivatel - nikdy ten, kdo opravoval, ani koordinator; opravu predej stavem 'fixed' s dukazem "
                "v poli 'evidence' a over ji nezavislym revizorem")
        if status in ("refuted", "wontfix") and not full:
            raise PermissionError(
                f"stavy 'refuted' a 'wontfix' zapisuje jen koordinator ({coordinator}) nebo uzivatel; duvod, "
                "proc nalez neplati nebo se neopravi, posli jako feedback")
    return apply_authorship(config, actor, resource, original, creating)


def apply_authorship(config, actor, resource, body, creating=True):
    """Cast authorize(): doplni pole s autorstvim jmenem zapisujiciho; cizi jmeno smi uvest jen koordinator
    a uzivatel (jinak 403). Vnitrni zapisy serveru (nalez z revize GUI) touto cestou nejdou.

    U zmeny (PATCH) se tyka jen checks.reviewer: kdo meni stav bodu invariantu, je jeho revizor.
    """
    if not isinstance(body, dict):
        return body
    fields = authorship_fields(resource) if creating else (["reviewer"] if resource == "checks" else [])
    if not fields:
        return body
    full = project.actor_role(config, actor) in ("user", "coordinator")
    body = dict(body)
    for field in fields:
        value = body.get(field)
        if value is None or value == "":
            if creating or "status" in body:
                body[field] = actor
        elif value != actor and not full:
            raise PermissionError(
                f"pole '{field}' musi byt tvoje jmeno ('{actor}'), ne '{value}'; pole vynech, server ho doplni sam. "
                f"Za jineho smi zapsat jen koordinator ({project.coordinator_name(config)}) nebo uzivatel")
    return body


class OrchestratorHandler(BaseHTTPRequestHandler):
    """Jeden HTTP pozadavek. db_path a project nastavuje make_server() na tride."""

    db_path = None
    project = None  # projektova konfigurace (project.load_project); make_server() ji vzdy nastavi
    codemap_roots = {}
    server_version = "IthacaOrchestrator/1"

    # --- pomocne odpovedi -------------------------------------------------

    def log_message(self, fmt, *args):
        # Log bez barev a bez DNS dotazu; wrapper ho presmeruje do ./logs/.
        sys.stderr.write("%s %s\n" % (db.now_iso(), fmt % args))

    def send_json(self, status, payload):
        body = json.dumps(payload, ensure_ascii=False).encode("utf-8")
        self.send_response(status)
        self.send_header("Content-Type", "application/json; charset=utf-8")
        self.send_header("Content-Length", str(len(body)))
        self.send_header("Cache-Control", "no-store")
        self.end_headers()
        self.wfile.write(body)

    def send_error_json(self, status, message):
        self.send_json(status, {"error": message})

    def read_json_body(self):
        length = int(self.headers.get("Content-Length") or 0)
        if length > MAX_BODY:
            raise db.ValidationError("telo pozadavku je prilis velke")
        raw = self.rfile.read(length) if length else b""
        if not raw:
            return {}
        try:
            return json.loads(raw.decode("utf-8"))
        except (UnicodeDecodeError, json.JSONDecodeError):
            raise db.ValidationError("telo pozadavku neni platny JSON v UTF-8")

    def is_local_request(self):
        """Server je jen pro tento stroj: odmitne cizi Host i cizi Origin (ochrana pred weby v prohlizeci)."""
        host = (self.headers.get("Host") or "").split(":")[0]
        if host not in ("127.0.0.1", "localhost"):
            return False
        origin = self.headers.get("Origin")
        # Firefox posila z dokumentu v sandboxu (nepruhledny puvod) i u GET stylu a skriptu "Origin: null".
        # Povolit jen cteni souboru kopii mockupu; odpoved je bez CORS, cizi stranka ji neprecte.
        if origin == "null" and self.command == "GET" and urlparse(self.path).path.startswith("/api/mockups/"):
            return True
        if origin:
            origin_host = urlparse(origin).hostname
            if origin_host not in ("127.0.0.1", "localhost"):
                return False
        return True

    def actor(self):
        """Kdo zapisuje: GUI posila 'user', agenti sve jmeno; bez hlavicky prazdny text (zapis bez jmena se odmitne)."""
        return (self.headers.get("X-Actor") or "").strip()[:64]

    def authorize(self, method, resource, body, stored_row=None):
        """Kontrola prava zapisu pro tento pozadavek; vraci telo k zapisu (viz authorize() na urovni modulu)."""
        return authorize(self.project, self.actor(), method, resource, body, stored_row)

    # --- smerovani --------------------------------------------------------

    def do_GET(self):
        self.route("GET")

    def do_POST(self):
        self.route("POST")

    def do_PATCH(self):
        self.route("PATCH")

    def do_PUT(self):
        self.route("PUT")

    def route(self, method):
        if not self.is_local_request():
            self.send_error_json(403, "pristup jen z 127.0.0.1")
            return
        url = urlparse(self.path)
        parts = [p for p in url.path.split("/") if p]
        query = {k: v[0] for k, v in parse_qs(url.query).items()}
        try:
            if parts[:1] == ["api"]:
                conn = db.connect(self.db_path)
                try:
                    self.route_api(method, parts[1:], query, conn)
                finally:
                    conn.close()
            elif method == "GET" and parts == ["vendor", "mermaid.min.js"]:
                self.send_file(MERMAID_JS, "application/javascript; charset=utf-8")
            elif method == "GET":
                self.serve_static(parts)
            else:
                self.send_error_json(405, "metoda neni povolena")
        except db.ValidationError as exc:
            self.send_error_json(400, str(exc))
        except PermissionError as exc:
            self.log_message("ODMITNUTO %s %s (%s): %s", method, self.path, self.actor(), exc)
            self.send_error_json(403, str(exc))
        except Exception as exc:  # posledni zachrana: chybu vratit klientovi i zapsat do logu
            self.log_message("CHYBA %s %s: %r", method, self.path, exc)
            self.send_error_json(500, f"vnitrni chyba: {exc}")

    def route_api(self, method, parts, query, conn):
        name = parts[0] if parts else ""

        if name == "summary" and method == "GET":
            # @route GET /api/summary - prehled pro zahlavi a uvodni stranku
            payload = db.summary(conn)
            # Zahlavi GUI: repozitar, pracovni slozka a porty dalsich aplikaci projektu.
            payload["workplace"] = self.workplace(payload["state"])
            self.send_json(200, payload)
        elif name == "state" and method == "GET":
            # @route GET /api/state - stav projektu (klic a hodnota)
            self.send_json(200, db.get_state(conn))
        elif name == "state" and method == "PUT":
            # @route PUT /api/state - zapis jedne hodnoty stavu
            body = self.read_json_body()
            self.authorize("PUT", "state", body)
            if not isinstance(body, dict) or "key" not in body or "value" not in body:
                raise db.ValidationError("ocekavam {\"key\": ..., \"value\": ...}")
            db.set_state(conn, body["key"], body["value"])
            self.send_json(200, db.get_state(conn))
        elif name == "events" and method == "GET":
            # @route GET /api/events - udalosti od zadaneho cisla
            rows = db.list_events(
                conn,
                since_id=int(query.get("since_id", 0)),
                actor=query.get("actor"),
                limit=int(query.get("limit", 200)),
            )
            self.send_json(200, rows)
        elif name == "docs" and method == "GET":
            # @route GET /api/docs - prirucka API a webu
            # "markdown" = reference API (jako driv); "documents" = cela prirucka (API a webGUI).
            documents = [{"path": path.name, "title": markdown_title(path), "markdown": path.read_text(encoding="utf-8")}
                         for path in PORTAL_DOCS if path.is_file()]
            text = next((item["markdown"] for item in documents if item["path"] == API_DOC.name), "")
            self.send_json(200, {"markdown": text, "documents": documents})
        elif name == "meta" and method == "GET":
            # @route GET /api/meta - popis zdroju, poli a projektu
            # Popis zdroju pro GUI a klienty: pole, vyctove hodnoty, menitelna pole a pole jen pro zalozeni.
            meta = {
                res: {"fields": list(spec["fields"]), "enums": spec["enums"], "patch": spec["patch"],
                      "fixed": spec.get("fixed", [])}
                for res, spec in db.RESOURCES.items()
            }
            payload = {"sections": db.SECTIONS, "resources": meta}
            payload["project"] = {
                "title": self.project["title"],
                "default_section": self.project["default_section"],
                "owners": self.project["owners"],
                "actors": self.project["actors"],
                "coordinator": project.coordinator_name(self.project),
                "document_roots": list(self.project["document_roots"]),
                "mockup_sections": sorted({m["section"] for m in self.project["mockups"]}),
                "mockup_previous": [{"section": m["section"], "variant": m["variant"], "page": m["file"].name, "previous": m["previous"]}
                                    for m in self.project["mockups"] if m.get("previous")],
                "gui": bool(self.project["gui"]),
                "pages": [{"key": p["key"], "label": p["label"]} for p in self.project["pages"]],
                "gui_applications": [{"id": a["id"], "section": a["section"]} for a in (self.project["gui"] or {}).get("applications", [])],
            }
            self.send_json(200, payload)
        elif name == "codemaps" and method == "GET":
            # @route GET /api/codemaps - mapy kodu
            self.route_codemaps(parts[1:])
        elif name == "documents" and method == "GET":
            # @route GET /api/documents - dokumentace repozitaru
            self.route_documents(parts[1:], query)
        elif name == "diagrams" and method == "GET":
            # @route GET /api/diagrams - diagramy Mermaid z dokumentace
            self.route_diagrams(parts[1:], query)
        elif name == "trees" and method == "GET":
            # @route GET /api/trees - stromy skladby, dat, rozhrani a zavislosti
            self.route_trees()
        elif name == "modules" and method == "GET":
            # @route GET /api/modules - plachty modulu
            self.route_modules(parts[1:], conn)
        elif name == "repository" and method == "GET":
            # @route GET /api/repository - struktura repa proti navrhu
            self.route_repository()
        elif name == "library" and method == "GET":
            # @route GET /api/library - pouziti knihovny
            self.route_library()
        elif name == "glossary" and method == "GET":
            # @route GET /api/glossary - slovnicek
            self.route_glossary(conn)
        elif name == "features" and method == "GET":
            # @route GET /api/features - cile a funkce
            self.route_features(conn)
        elif name == "mockups" and method == "GET":
            # @route GET /api/mockups - navrhy obrazovek
            self.route_mockups(parts[1:])
        elif name == "screens" and method == "GET":
            # @route GET /api/screens - obrazovky GUI
            self.route_screens(parts[1:], conn)
        elif name == "sails" and method == "GET":
            # @route GET /api/sails - plachty zavislosti
            self.route_sails()
        elif name == "rules" and method == "GET":
            # @route GET /api/rules - pravidla projektu
            self.route_rules()
        elif name == "pages" and method == "GET":
            # @route GET /api/pages - vlastni stranky projektu
            self.route_pages(parts[1:], conn)
        elif name == "gui" and method == "GET":
            # @route GET /api/gui - navrh GUI
            self.route_gui(parts[1:])
        elif name == "check-runs" and method == "GET":
            # @route GET /api/check-runs - historie behu kontrol
            # Historie behu kontrol; /api/checks je checklist invariantu (jiny zdroj).
            self.send_json(200, {"runs": checkmeta.history(conn, query.get("kind") or None, query.get("limit", 20))})
        elif name in db.RESOURCES:
            # @route GET /api/<zdroj> - zaznamy zdroje (nalezy, ukoly, zpetna vazba, ...)
            # @route POST /api/<zdroj> - novy zaznam
            # @route PATCH /api/<zdroj>/<id> - zmena zaznamu
            self.route_resource(method, name, parts[1:], query, conn)
        else:
            self.send_error_json(404, "neznama cesta API")

    def workplace(self, state):
        """Popis pracoviste: repozitar projektu (repository_root, jinak slozka s project.json)."""
        root = self.project["repository_root"]
        return workplace.describe(state, root, self.project["path"],
                                  fallback_folder=root or self.project["path"].parent)

    def route_codemaps(self, rest):
        """Seznam map kodu, nebo jedna mapa: {markdown, mermaid}."""
        if not rest:
            listing = []
            for repo, folder in self.codemap_roots.items():
                index_file = folder / "index.json"
                if not index_file.is_file():
                    continue
                index = json.loads(index_file.read_text(encoding="utf-8"))
                for item in index.get("maps", []):
                    listing.append({"repo": repo, "project": index.get("title", repo), "name": item["name"], "title": item["title"]})
            self.send_json(200, listing)
            return
        if len(rest) != 2 or rest[0] not in self.codemap_roots:
            self.send_error_json(404, "mapa neexistuje")
            return
        folder = self.codemap_roots[rest[0]]
        index_file = folder / "index.json"
        index = json.loads(index_file.read_text(encoding="utf-8")) if index_file.is_file() else {"maps": []}
        # Jmeno souboru se bere jen z indexu, nikdy primo z adresy (ochrana pred "..").
        item = next((m for m in index.get("maps", []) if m["name"] == rest[1]), None)
        target = folder / item["file"] if item else None
        if target is None or target.parent != folder or not target.is_file():
            self.send_error_json(404, "mapa neexistuje")
            return
        markdown = target.read_text(encoding="utf-8")
        start = markdown.find("```mermaid")
        end = markdown.find("```", start + 10) if start >= 0 else -1
        mermaid = markdown[start + 10:end].strip() if end > start >= 0 else ""
        rest_text = (markdown[:start] + markdown[end + 3:]).strip() if end > start >= 0 else markdown
        self.send_json(200, {"title": item["title"], "mermaid": mermaid, "markdown": rest_text})

    # --- dokumentace a plachty (jen s projektovou konfiguraci) --------------

    def document_index(self):
        """Seznam Markdown souboru ve vsech korenech: [{root, path, title}] a mapa na cesty."""
        listing, files = [], {}
        for root_name, root in self.project["document_roots"].items():
            if root.is_file():
                candidates = [(root.name, root)] if root.suffix in (DOCUMENT_SUFFIX,) + HTML_SUFFIXES else []
            elif root.is_dir():
                candidates = []
                for folder, dirs, names in os.walk(root):
                    dirs[:] = sorted(d for d in dirs if not d.startswith(".") and d not in DOCUMENT_SKIP_DIRS)
                    for file_name in sorted(names):
                        if file_name.endswith((DOCUMENT_SUFFIX,) + HTML_SUFFIXES) and not file_name.startswith("."):
                            target = Path(folder) / file_name
                            candidates.append((target.relative_to(root).as_posix(), target))
            else:
                self.log_message("dokumentace: koren '%s' neexistuje: %s", root_name, root)
                continue
            for relative, target in candidates:
                if len(listing) >= MAX_DOCUMENTS:
                    self.log_message("dokumentace: dosazen strop %d souboru, zbytek se nezobrazi", MAX_DOCUMENTS)
                    return listing, files
                kind = "html" if target.suffix in HTML_SUFFIXES else "markdown"
                title = html_title(target) if kind == "html" else markdown_title(target)
                listing.append({"root": root_name, "path": relative, "title": title, "kind": kind})
                files[(root_name, relative)] = (root, target)
        # Prirucka portalu (API a webGUI) patri k dokumentaci kazdeho projektu.
        if "orchestrator" not in self.project["document_roots"]:
            for path in PORTAL_DOCS:
                if path.is_file():
                    listing.append({"root": "orchestrator", "path": path.name, "title": markdown_title(path), "kind": "markdown"})
                    files[("orchestrator", path.name)] = (path, path)
        return listing, files

    def route_documents(self, rest, query):
        """Seznam dokumentu, Markdown jako {root, path, markdown}, HTML pres /raw do iframe se sandboxem."""
        listing, files = self.document_index()
        if not rest:
            self.send_json(200, listing)
            return
        # Cesta se bere jen z indexu, nikdy primo z adresy (ochrana pred ".." a odkazy ven).
        key = (rest[0], query.get("path", ""))
        raw = rest[1:] == ["raw"]
        if not (len(rest) == 1 or raw) or key not in files:
            self.send_error_json(404, "dokument neexistuje")
            return
        root, target = files[key]
        resolved = target.resolve()
        inside = resolved == root.resolve() if root.is_file() else root.resolve() in resolved.parents
        if not inside or not resolved.is_file():
            self.send_error_json(404, "dokument neexistuje")
            return
        if resolved.stat().st_size > MAX_DOCUMENT:
            raise db.ValidationError("dokument je prilis velky")
        if raw != (resolved.suffix in HTML_SUFFIXES):
            self.send_error_json(404, "HTML jen pres /raw, Markdown jen bez /raw")
            return
        if raw:
            body = resolved.read_bytes()
            self.send_response(200)
            self.send_header("Content-Type", "text/html; charset=utf-8")
            self.send_header("Content-Security-Policy", HTML_CSP)
            self.send_header("X-Content-Type-Options", "nosniff")
            self.send_header("Content-Length", str(len(body)))
            self.send_header("Cache-Control", "no-store")
            self.end_headers()
            self.wfile.write(body)
            return
        text = resolved.read_text(encoding="utf-8", errors="replace")
        self.send_json(200, {"root": key[0], "path": key[1], "markdown": text})

    def diagram_index(self):
        """Plachty v <data-dir>/diagrams/: relativni cesta -> soubor."""
        folder = Path(self.db_path).parent / DIAGRAM_DIR_NAME
        files = {}
        if folder.is_dir():
            # Nejdriv souhrnne plachty v koreni, pak podslozky.
            for target in sorted(folder.rglob("*.svg"), key=lambda t: (len(t.relative_to(folder).parts) > 1, t.as_posix())):
                relative = target.relative_to(folder)
                if any(part.startswith(".") for part in relative.parts):
                    continue
                files[relative.as_posix()] = target
        return folder, files

    def route_diagrams(self, rest, query):
        """Seznam plachet, nebo SVG jedne plachty (GET /api/diagrams/file?path=...)."""
        folder, files = self.diagram_index()
        if not rest:
            listing = [{"path": path, "size": target.stat().st_size} for path, target in files.items()]
            self.send_json(200, listing)
            return
        target = files.get(query.get("path", "")) if rest == ["file"] else None
        resolved = target.resolve() if target else None
        if resolved is None or folder.resolve() not in resolved.parents or not resolved.is_file():
            self.send_error_json(404, "plachta neexistuje")
            return
        body = resolved.read_bytes()
        self.send_response(200)
        self.send_header("Content-Type", "image/svg+xml")
        self.send_header("Content-Security-Policy", DIAGRAM_CSP)
        self.send_header("X-Content-Type-Options", "nosniff")
        self.send_header("Content-Length", str(len(body)))
        self.send_header("Cache-Control", "no-store")
        self.end_headers()
        self.wfile.write(body)

    def check_starts(self, *paths):
        """Kde hledat git pro metadata kontroly: zdrojove soubory, data-dir, soubor projektu."""
        return [*paths, Path(self.db_path).parent, self.project["path"]]

    def record_check(self, conn, kind, warnings, count, source_paths, error=False):
        """Vysledek kontroly s casem, zdroji a gitem; do historie jen pri zmene."""
        result = checkmeta.build(kind, warnings, count, source_paths, self.check_starts(*source_paths[:1]), error)
        return checkmeta.record(conn, result)

    def route_modules(self, rest, conn=None):
        """Moduly z architektury (navrh i kod): seznam, nebo jeden modul ve vsech zdrojich."""
        loaded, errors = architecture.load_all(Path(self.db_path).parent, db.SECTIONS)
        for source, message in errors.items():
            self.log_message("architektura (%s): %s", source, message)
        if not rest:
            layers, merged = [], {}
            for source, data in loaded.items():
                layers += [layer for layer in data["layers"] if layer not in layers]
                for module in data["modules"]:
                    entry = merged.setdefault(module["id"], {
                        key: module[key] for key in ("id", "layer", "language", "responsibility", "depends_on",
                                                     "external_depends_on")
                    } | {"section": self.module_section(module), "sources": {}})
                    entry["sources"][source] = {
                        "types": len(module["types"]),
                        "methods": sum(len(t["methods"]) for t in module["types"]),
                        "layer": module["layer"],
                        "depends_on": module["depends_on"],
                    }
            warnings = {}
            for source, data in loaded.items():
                missing = [f"modul '{m['id']}' nema usek projektu (pole 'section')"
                           for m in data["modules"] if not self.module_section(m)]
                if data["warnings"] or missing:
                    warnings[source] = data["warnings"] + missing
            # Vysledek kontroly kazdeho zdroje (i ok) s casem, zdroji a gitem.
            checks = {}
            for source in architecture.SOURCES:
                if source not in loaded and source not in errors:
                    continue
                problems = [errors[source]] if source in errors else []
                count = len(loaded[source]["modules"]) if source in loaded else 0
                checks[source] = self.record_check(conn, "architecture:" + source, problems + warnings.get(source, []),
                                                   count, architecture.source_files(Path(self.db_path).parent, source),
                                                   error=bool(problems))
            self.send_json(200, {"sources": list(loaded), "errors": errors, "warnings": warnings, "checks": checks,
                                 "layers": layers, "modules": list(merged.values())})
            return
        module_id = unquote("/".join(rest))
        versions = {}
        for source, data in loaded.items():
            module = next((m for m in data["modules"] if m["id"] == module_id), None)
            if module:
                dependents = [m["id"] for m in data["modules"] if module_id in m["depends_on"]]
                versions[source] = module | {"section": self.module_section(module), "dependents": dependents}
        if not versions:
            self.send_error_json(404, "modul neexistuje")
            return
        self.send_json(200, {"id": module_id, "versions": versions, "errors": errors})

    def route_trees(self):
        """Stromy skladby a zavislosti z architektury (navrh i kod)."""
        loaded, errors = architecture.load_all(Path(self.db_path).parent, db.SECTIONS)
        for source, message in errors.items():
            self.log_message("architektura (%s): %s", source, message)
        catalogs = {}
        for name, path in self.project["key_catalogs"].items():
            try:
                catalogs[name] = trees.read_catalog(path)
            except ValueError as exc:
                errors["klice " + name] = str(exc)
        result = trees.build(loaded, self.project["title"], self.module_section, catalogs)
        guide = (HERE / "docs" / "trees.md").read_text(encoding="utf-8")
        self.send_json(200, result | {"errors": errors, "guide": guide})

    def route_repository(self):
        """Sken pracovniho stromu repozitare proti repo_tree z architektury (navrh, jinak kod)."""
        root = self.project["repository_root"]
        if root is None or not root.is_dir():
            self.send_error_json(404, "repozitar neni nastaven nebo neexistuje (repository_root v project.json)")
            return
        loaded, errors = architecture.load_all(Path(self.db_path).parent, db.SECTIONS)
        for source, message in errors.items():
            self.log_message("architektura (%s): %s", source, message)
        plan_source = next((s for s in architecture.SOURCES if s in loaded and loaded[s]["repo_tree"]), "")
        intended = loaded[plan_source]["repo_tree"] if plan_source else []
        result = repository.scan(root, [Path(self.db_path).parent], intended)
        for message in result["errors"]:
            self.log_message("sken repozitare: %s", message)
        result["plan_source"] = plan_source
        result["scanned_at"] = db.now_iso()
        self.send_json(200, result)

    def route_library(self):
        """Vygenerovane pouziti knihovny (library_usage.py); bez souboru prazdna odpoved s vysvetlenim."""
        target = Path(self.db_path).parent / LIBRARY_USAGE_FILE
        if not target.is_file():
            self.send_json(200, {"generated_at": "", "components": {}, "modules": {}, "reverse": {},
                                 "note": "sken jeste nebezel (library_usage.py)"})
            return
        try:
            data = json.loads(target.read_text(encoding="utf-8"))
        except (OSError, json.JSONDecodeError) as exc:
            self.log_message("pouziti knihovny: nelze cist %s: %r", target, exc)
            raise db.ValidationError(f"soubor {LIBRARY_USAGE_FILE} nelze precist: {exc}")
        self.send_json(200, data)

    def route_glossary(self, conn):
        """Slovnicek pojmu ze souboru v repozitari (project.json 'glossary'); jen ke cteni."""
        path = self.project["glossary"]
        if path is None:
            self.send_json(200, {"path": "", "terms": [], "check": None,
                                 "warnings": ["slovnicek neni nastaven (glossary v project.json)"]})
            return
        try:
            terms, warnings = glossary.load(path)
        except glossary.GlossaryError as exc:
            self.log_message("slovnicek: %s", exc)
            check = self.record_check(conn, "glossary", [str(exc)], 0, [path], error=True)
            self.send_json(200, {"path": str(path), "terms": [], "warnings": [str(exc)], "check": check})
            return
        check = self.record_check(conn, "glossary", warnings, len(terms), [path])
        self.send_json(200, {"path": str(path), "terms": terms, "warnings": warnings, "check": check})

    def route_features(self, conn):
        """Katalog funkci ze souboru v repozitari; stav done/verified odvozeny z testu a bran s feature_id."""
        path = self.project["features"]
        if path is None:
            self.send_json(200, {"path": "", "features": [], "summary": {}, "check": None,
                                 "warnings": ["katalog funkci neni nastaven (features v project.json)"]})
            return
        try:
            items, warnings = features.load(path)
        except features.FeaturesError as exc:
            self.log_message("katalog funkci: %s", exc)
            check = self.record_check(conn, "features", [str(exc)], 0, [path], error=True)
            self.send_json(200, {"path": str(path), "features": [], "summary": {}, "warnings": [str(exc)], "check": check})
            return
        tests = [dict(r) for r in conn.execute("SELECT * FROM test_results WHERE feature_id != ''").fetchall()]
        gates = [dict(r) for r in conn.execute("SELECT * FROM gates WHERE feature_id != ''").fetchall()]
        # Funkce s obrazovkou bez shody GUI s mockupem nemuze byt "verified".
        own_warnings = list(warnings)
        catalog, screen_warnings, screens_check = self.load_screens(conn, record=True)
        warnings += screen_warnings
        summary = features.derive(items, tests, gates, screens.feature_blockers(catalog))
        # Varovani obrazovek patri do kontroly obrazovek; tady jen katalog funkci.
        check = self.record_check(conn, "features", own_warnings, len(items), [path])
        self.send_json(200, {"path": str(path), "features": items, "summary": summary, "warnings": warnings,
                             "check": check, "screens_check": screens_check})

    def route_sails(self):
        """Index plachet podle standardu (sails.py): segmenty, porušeni, tabulka zavislosti."""
        path = Path(self.db_path).parent / sails.INDEX_FILE
        if not path.is_file():
            self.send_json(200, {"generated_at": "", "segments": [], "nodes": [], "violations": {}, "errors": {},
                                 "note": "plachty jeste nebyly vygenerovany (orchestrator/sails.py)"})
            return
        try:
            self.send_json(200, json.loads(path.read_text(encoding="utf-8")))
        except (OSError, json.JSONDecodeError) as exc:
            self.log_message("plachty: %s", exc)
            self.send_error_json(500, f"index plachet nelze precist: {exc}")

    def gui_tokens_path(self, app):
        """Cesta ke kopii design-tokens.css ve slozce zavazneho mockupu aplikace, nebo None."""
        if not app.get("mockup"):
            return None
        variant = app["mockup"].split("/")[0]
        data_dir = Path(self.db_path).parent
        try:
            files = mockups.read_index(data_dir)["variants"].get(variant, {}).get("files", [])
        except mockups.MockupError as exc:
            self.log_message("mockupy: %s", exc)
            return None
        if designtokens.TOKENS_FILE not in files:
            return None
        return data_dir / mockups.DIRECTORY_NAME / variant / designtokens.TOKENS_FILE

    def gui_design(self, app, warnings):
        """Prehled design systemu aplikace pro GUI: zda je ukazka k dispozici a font-stacky mockupu."""
        path = self.gui_tokens_path(app)
        if path is None:
            return {"tokens": False, "source": "", "fonts": {}}
        try:
            fonts = designtokens.parse(designtokens.read_css(path))["fonts"]
        except designtokens.TokensError as exc:
            self.log_message("design tokeny: %s", exc)
            warnings.append(str(exc))
            return {"tokens": False, "source": "", "fonts": {}}
        return {"tokens": True, "source": app["mockup"].split("/")[0] + "/" + designtokens.TOKENS_FILE, "fonts": fonts}

    def route_gui_tokens(self, app_id):
        """Stranka ukazky design systemu z design-tokens.css zavazneho mockupu (sandbox, CSP mockupu)."""
        gui = self.project["gui"]
        app = next((a for a in (gui or {}).get("applications", []) if a["id"] == app_id), None)
        path = self.gui_tokens_path(app) if app else None
        if path is None:
            self.send_error_json(404, "design-tokens.css zavazneho mockupu neni zkopirovan")
            return
        try:
            css = designtokens.read_css(path)
        except designtokens.TokensError as exc:
            self.log_message("design tokeny: %s", exc)
            self.send_error_json(404, str(exc))
            return
        source = app["mockup"].split("/")[0] + "/" + designtokens.TOKENS_FILE
        body = designtokens.build_page(css, app.get("title") or app_id, source).encode("utf-8")
        self.send_response(200)
        self.send_header("Content-Type", "text/html; charset=utf-8")
        self.send_header("Content-Security-Policy", self.mockup_csp())
        self.send_header("X-Content-Type-Options", "nosniff")
        self.send_header("Content-Length", str(len(body)))
        self.send_header("Cache-Control", "no-store")
        self.end_headers()
        self.wfile.write(body)

    def route_gui(self, rest=()):
        """GUI design: dokumenty (Markdown, chybejici = pripravuje se) a aplikace s mockupem; /api/gui/<app>/tokens = ukazka."""
        if len(rest) == 2 and rest[1] == "tokens":
            self.route_gui_tokens(rest[0])
            return
        if rest:
            self.send_error_json(404, "neznama cesta API")
            return
        gui = self.project["gui"]
        if gui is None:
            self.send_json(200, {"documents": [], "applications": [], "warnings": ["GUI design neni nastaven (gui v project.json)"]})
            return
        warnings = []

        def read(document):
            path = document["path"]
            entry = {"title": document["title"], "path": str(path), "exists": path.is_file(), "markdown": ""}
            if not entry["exists"]:
                return entry
            try:
                if path.stat().st_size > MAX_DOCUMENT:
                    raise OSError("soubor je prilis velky")
                entry["markdown"] = path.read_text(encoding="utf-8", errors="replace")
            except OSError as exc:
                self.log_message("GUI design %s: %s", path, exc)
                warnings.append(f"{path}: nelze precist: {exc}")
            return entry

        applications = [dict(app, documents=[read(d) for d in app["documents"]], design=self.gui_design(app, warnings))
                        for app in gui["applications"]]
        self.send_json(200, {"documents": [read(d) for d in gui["documents"]], "applications": applications, "warnings": warnings})

    def route_pages(self, rest, conn):
        """Vlastni stranka projektu (project.json 'pages'): markdown ze souboru + zaznamy deniku podle prefixu ulohy
        a u stranky s findings: true nalezy (source == klic stranky, nebo kod zacina prefixem bez ohledu na velikost pismen)."""
        pages = {p["key"]: p for p in self.project["pages"]}
        if not rest:
            self.send_json(200, [{"key": p["key"], "label": p["label"]} for p in pages.values()])
            return
        page = pages.get(rest[0])
        if page is None or len(rest) != 1:
            self.send_error_json(404, "neznama stranka")
            return
        warnings, markdown = [], ""
        try:
            markdown = page["path"].read_text(encoding="utf-8")
        except (OSError, UnicodeDecodeError) as exc:
            self.log_message("stranka %s: %s", page["key"], exc)
            warnings.append(f"soubor {page['path']} nejde precist: {exc}")
        journal = []
        if page["journal_task_prefix"]:
            rows = db.list_rows(conn, "journal", {}, limit=1000)
            journal = [r for r in rows if str(r.get("task") or "").startswith(page["journal_task_prefix"])]
        findings = []
        if page["findings"]:
            prefix_upper = page["journal_task_prefix"].upper()
            since = 0
            while True:   # po strankach po 1000 (list_rows vic nevrati), at se zadny nalez neztrati
                rows = db.list_rows(conn, "findings", {}, since_id=since, limit=1000, order="asc")
                for row in rows:
                    code_val = str(row.get("code") or "").upper()
                    if str(row.get("source") or "") == page["key"] or (prefix_upper and code_val.startswith(prefix_upper)):
                        findings.append(row)
                if len(rows) < 1000:
                    break
                since = rows[-1]["id"]
        self.send_json(200, {"key": page["key"], "label": page["label"], "path": str(page["path"]), "markdown": markdown,
                             "journal_task_prefix": page["journal_task_prefix"], "journal": journal,
                             "findings_view": page["findings"], "findings": findings, "warnings": warnings})

    def route_rules(self):
        """Pravidla a poznatky projektu ze souboru v repozitari (project.json 'rules'); jen ke cteni."""
        path = self.project["rules"]
        if path is None:
            self.send_json(200, {"path": "", "markdown": "", "lessons": [], "warnings": ["pravidla nejsou nastavena (rules v project.json)"]})
            return
        try:
            markdown, lessons = rules.load(path)
        except rules.RulesError as exc:
            self.log_message("pravidla: %s", exc)
            self.send_json(200, {"path": str(path), "markdown": "", "lessons": [], "warnings": [str(exc)]})
            return
        warnings, lessons_path, lessons_markdown = [], "", ""
        # Poznatky v samostatnem souboru (project.json "lessons"); bez klice z tabulky v pravidlech.
        if self.project["lessons"] is not None:
            lessons_path = str(self.project["lessons"])
            try:
                lessons_markdown, lessons = rules.load(self.project["lessons"])
            except rules.RulesError as exc:
                self.log_message("poznatky: %s", exc)
                warnings.append(str(exc))
                lessons = []
        self.send_json(200, {"path": str(path), "markdown": markdown, "lessons": lessons, "lessons_path": lessons_path,
                             "lessons_markdown": lessons_markdown, "warnings": warnings})

    def load_screens(self, conn, record=False):
        """Katalog obrazovek se stavem shody; ([], [varovani]) bez klice 'screens' nebo pri chybe.

        record=True: vrati navic vysledek kontroly (zapis do historie jen pri zmene).
        """
        path = self.project["screens"]
        if path is None:
            return ([], [], None) if record else ([], [])
        try:
            catalog, warnings = screens.load(path)
        except screens.ScreensError as exc:
            self.log_message("katalog obrazovek: %s", exc)
            if record:
                return [], [str(exc)], self.record_check(conn, "screens", [str(exc)], 0, [path], error=True)
            return [], [str(exc)]
        reviews = [dict(r) for r in conn.execute("SELECT * FROM screen_reviews").fetchall()]
        catalog = screens.derive(catalog, reviews, Path(self.db_path).parent)
        if record:
            return catalog, warnings, self.record_check(conn, "screens", warnings, len(catalog), [path])
        return catalog, warnings

    def route_screens(self, rest, conn):
        """Katalog obrazovek se stavem brany gui-conformance, nebo snimek: /api/screens/<id>/<platforma>/image."""
        if not rest:
            catalog, warnings, check = self.load_screens(conn, record=True)
            self.send_json(200, {"path": str(self.project["screens"] or ""), "screens": catalog, "warnings": warnings,
                                 "check": check})
            return
        shot = screens.screenshot(Path(self.db_path).parent, rest[0], rest[1]) if len(rest) == 3 and rest[2] == "image" else None
        if shot is None:
            self.send_error_json(404, "snimek neexistuje")
            return
        self.send_file_nocache(shot["path"], "image/png")

    def send_file_nocache(self, target, content_type, csp=None):
        body = target.read_bytes()
        self.send_response(200)
        self.send_header("Content-Type", content_type)
        if csp:
            self.send_header("Content-Security-Policy", csp)
        self.send_header("X-Content-Type-Options", "nosniff")
        self.send_header("Content-Length", str(len(body)))
        self.send_header("Cache-Control", "no-store")
        self.end_headers()
        self.wfile.write(body)

    def route_mockups(self, rest):
        """Seznam mockupu, nebo soubor kopie: /api/mockups/<varianta>/<soubor> (jen z indexu kopii)."""
        data_dir = Path(self.db_path).parent
        try:
            index = mockups.read_index(data_dir)
        except mockups.MockupError as exc:
            self.log_message("mockupy: %s", exc)
            index = {"copied_at": "", "variants": {}, "errors": [str(exc)]}
        if not rest:
            listing = [{"section": e["section"], "variant": e["variant"], "page": e["file"].name, "binding": e["binding"],
                        "previous": e.get("previous", ""),
                        "copied": e["file"].name in index["variants"].get(e["variant"], {}).get("files", [])}
                       for e in self.project["mockups"]]
            self.send_json(200, {"copied_at": index["copied_at"], "mockups": listing, "errors": index["errors"]})
            return
        files = index["variants"].get(rest[0], {}).get("files", []) if len(rest) == 2 else []
        if rest[-1] not in files:
            self.send_error_json(404, "soubor mockupu neexistuje")
            return
        folder = (data_dir / mockups.DIRECTORY_NAME).resolve()
        target = (folder / rest[0] / rest[1]).resolve()
        if folder not in target.parents or not target.is_file():
            self.send_error_json(404, "soubor mockupu neexistuje")
            return
        suffix = target.suffix.lower()
        content_type = CONTENT_TYPES.get(".html" if suffix == ".htm" else suffix) or "image/png"
        self.send_file_nocache(target, content_type, self.mockup_csp())

    def mockup_csp(self):
        """CSP sandboxovanych stranek (mockupy, ukazka design systemu) s explicitnim puvodem serveru."""
        bind_host, port = self.server.server_address[:2]
        return mockups.mockup_csp(mockups.server_origin(self.headers.get("Host"), str(bind_host), port))

    def create_screen_review(self, conn, body):
        """Revize shody GUI: obrazovka a platforma z katalogu, usek obrazovky; odchylka = nalez v useku."""
        if not isinstance(body, dict):
            raise db.ValidationError("telo pozadavku musi byt JSON objekt")
        catalog, _warnings = self.load_screens(conn)
        screen = next((s for s in catalog if s["id"] == body.get("screen_id")), None)
        if screen is None:
            raise db.ValidationError(f"obrazovka '{body.get('screen_id')}' neni v katalogu obrazovek")
        if body.get("platform") not in screen["platforms"]:
            raise db.ValidationError(f"obrazovka {screen['id']} nema platformu '{body.get('platform')}'")
        section = screen["section"] if screen["section"] in db.SECTIONS else self.project["default_section"]
        body = dict(body, section=section)
        # Cele telo revize se overi driv, nez vznikne nalez: jinak by po odmitnute revizi zustal nalez bez revize.
        db.new_values(conn, "screen-reviews", body)
        if body.get("verdict") == "deviation":
            if not str(body.get("text", "")).strip():
                raise db.ValidationError("odchylka potrebuje popis (text)")
            # Kod nalezu je jedinecny: dalsi volne poradi pro tuto obrazovku a platformu.
            prefix = f"GUI-{screen['id']}-{body['platform']}-"
            number = 1 + conn.execute("SELECT COUNT(*) FROM screen_reviews WHERE screen_id = ? AND platform = ?",
                                      (screen["id"], body["platform"])).fetchone()[0]
            while conn.execute("SELECT 1 FROM findings WHERE code = ?", (prefix + str(number),)).fetchone():
                number += 1
            finding = db.create_row(conn, "findings", {
                "code": prefix + str(number), "section": section, "author": "gui-conformance",
                "source": f"revize GUI {body['reviewer']} @ {db.now_iso()}",
                "module_id": screen["modules"][0] if screen["modules"] else "", "priority": "medium",
                "title": f"Odchylka GUI od mockupu: {screen['title']} ({body['platform']})",
                "location": f"mockup {screen['mockup']} · {screen['view']} · {screen['mode']} · {screen['theme']}",
                "text": f"{body['text']}\n\nRevizor: {body['reviewer']}"}, self.actor())
            body["finding_id"] = finding["id"]
        return db.create_row(conn, "screen-reviews", body, self.actor())

    def reference_check(self, resource, body):
        """module_id musi byt v architekture a feature_id v katalogu funkci (jinak 400).

        Kontrola probehne jen kdyz je s cim porovnat (architektura ma moduly, katalog je nastaven a cte se).
        """
        if not isinstance(body, dict):
            return
        module_id = body.get("module_id")
        if module_id and "module_id" in db.RESOURCES[resource]["fields"]:
            loaded, _errors = architecture.load_all(Path(self.db_path).parent, db.SECTIONS)
            known = {m["id"] for data in loaded.values() for m in data["modules"]}
            if known and module_id not in known:
                raise db.ValidationError(f"module_id '{module_id}' neni v architekture (zname moduly viz /api/modules)")
        feature_id = body.get("feature_id")
        if feature_id and "feature_id" in db.RESOURCES[resource]["fields"] and self.project["features"] is not None:
            try:
                items, _warnings = features.load(self.project["features"])
            except features.FeaturesError as exc:
                self.log_message("kontrola feature_id preskocena: %s", exc)
                return
            if feature_id not in {f["id"] for f in items}:
                raise db.ValidationError(f"feature_id '{feature_id}' neni v katalogu funkci ({self.project['features'].name})")

    def module_section(self, module):
        """Usek modulu: vyslovne pole 'section', jinak id, pokud je to usek projektu."""
        if module["section"] in db.SECTIONS:
            return module["section"]
        return module["id"] if module["id"] in db.SECTIONS else ""

    def preview_file(self, row_id):
        """Kopie obrazku nahledu v datech orchestratoru (None, kdyz neexistuje)."""
        folder = Path(self.db_path).parent / "previews"
        for suffix in IMAGE_TYPES:
            candidate = folder / f"{row_id}{suffix}"
            if candidate.is_file():
                return candidate
        return None

    def create_preview(self, conn):
        """Novy nahled: overi pravo zapisu a obrazek na disku, zapise zaznam a obrazek si zkopiruje."""
        body = self.read_json_body()
        body = self.authorize("POST", "previews", body)
        source = Path(str(body.get("path", ""))) if isinstance(body, dict) else Path("")
        if not source.is_absolute() or not source.is_file():
            raise db.ValidationError("pole 'path' musi byt absolutni cesta k existujicimu obrazku")
        if source.suffix.lower() not in IMAGE_TYPES:
            raise db.ValidationError("nahled musi byt obrazek: " + ", ".join(IMAGE_TYPES))
        if source.stat().st_size > MAX_PREVIEW:
            raise db.ValidationError("obrazek je prilis velky")
        row = db.create_row(conn, "previews", body, self.actor())
        folder = Path(self.db_path).parent / "previews"
        folder.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(source, folder / f"{row['id']}{source.suffix.lower()}")
        return row

    def send_preview_image(self, row_id):
        target = self.preview_file(row_id)
        if target is None:
            self.send_error_json(404, "obrazek nahledu neexistuje")
            return
        body = target.read_bytes()
        self.send_response(200)
        self.send_header("Content-Type", IMAGE_TYPES[target.suffix])
        self.send_header("Content-Length", str(len(body)))
        self.send_header("Cache-Control", "max-age=3600")
        self.end_headers()
        self.wfile.write(body)

    def route_resource(self, method, resource, rest, query, conn):
        if resource == "previews" and method == "POST" and not rest:
            self.send_json(201, self.create_preview(conn))
            return
        if resource == "previews" and method == "GET" and len(rest) == 2 and rest[1] == "image":
            try:
                self.send_preview_image(int(rest[0]))
            except ValueError:
                raise db.ValidationError("id musi byt cislo")
            return
        actor = self.actor()
        if not rest:
            if method == "GET":
                since_id = int(query.pop("since_id", 0))
                limit = int(query.pop("limit", 200))
                order = query.pop("order", "desc")
                self.send_json(200, db.list_rows(conn, resource, query, since_id, limit, order))
            elif method == "POST":
                body = self.read_json_body()
                body = self.authorize("POST", resource, body)
                if resource == "screen-reviews":
                    self.send_json(201, self.create_screen_review(conn, body))
                    return
                self.reference_check(resource, body)
                self.send_json(201, db.create_row(conn, resource, body, actor))
            else:
                self.send_error_json(405, "metoda neni povolena")
            return
        try:
            row_id = int(rest[0])
        except ValueError:
            raise db.ValidationError("id musi byt cislo")
        if method == "GET" and rest[1:] == ["history"]:
            # Historie zmen zaznamu (kdo, kdy, ktere pole, z ceho na co), od nejstarsi.
            if db.get_row(conn, resource, row_id) is None:
                self.send_error_json(404, "zaznam neexistuje")
            else:
                self.send_json(200, db.list_changes(conn, resource, row_id))
            return
        if len(rest) != 1:
            self.send_error_json(404, "neznama cesta API")
            return
        if method == "GET":
            row = db.get_row(conn, resource, row_id)
        elif method == "PATCH":
            body = self.read_json_body()
            body = self.authorize("PATCH", resource, body, db.get_row(conn, resource, row_id))
            self.reference_check(resource, body)
            row = db.update_row(conn, resource, row_id, body, actor)
        else:
            self.send_error_json(405, "metoda neni povolena")
            return
        if row is None:
            self.send_error_json(404, "zaznam neexistuje")
        else:
            self.send_json(200, row)

    def send_file(self, target, content_type):
        if not target.is_file():
            self.send_error_json(404, "soubor neexistuje")
            return
        body = target.read_bytes()
        self.send_response(200)
        self.send_header("Content-Type", content_type)
        self.send_header("Content-Length", str(len(body)))
        self.send_header("Cache-Control", "max-age=86400")
        self.end_headers()
        self.wfile.write(body)

    def serve_static(self, parts):
        relative = "/".join(parts[1:]) if parts[:1] == ["static"] else ("index.html" if not parts else None)
        if relative is None:
            self.send_error_json(404, "stranka neexistuje")
            return
        target = (STATIC_DIR / relative).resolve()
        # Ochrana pred vystupem ze slozky static pres "..".
        if STATIC_DIR.resolve() not in target.parents or not target.is_file():
            self.send_error_json(404, "soubor neexistuje")
            return
        body = target.read_bytes()
        self.send_response(200)
        self.send_header("Content-Type", CONTENT_TYPES.get(target.suffix, "application/octet-stream"))
        self.send_header("Content-Length", str(len(body)))
        self.send_header("Cache-Control", "no-store")
        self.end_headers()
        self.wfile.write(body)


def markdown_title(target):
    """Prvni nadpis '# ' v uvodu souboru, jinak jmeno souboru."""
    try:
        with open(target, encoding="utf-8", errors="replace") as handle:
            for _index, line in zip(range(40), handle):
                if line.startswith("# "):
                    return line[2:].strip()
    except OSError as exc:
        sys.stderr.write("%s dokumentace: nelze cist %s: %r\n" % (db.now_iso(), target, exc))
    return target.name


def html_title(target):
    """Obsah <title> v uvodu HTML souboru, jinak jmeno souboru."""
    try:
        with open(target, encoding="utf-8", errors="replace") as handle:
            head = handle.read(8192)
    except OSError as exc:
        sys.stderr.write("%s dokumentace: nelze cist %s: %r\n" % (db.now_iso(), target, exc))
        return target.name
    match = re.search(r"<title[^>]*>(.*?)</title>", head, re.I | re.S)
    return " ".join(match.group(1).split()) if match and match.group(1).strip() else target.name


def make_server(data_dir, port, project_config):
    """Pripravi databazi a vrati HTTP server (port 0 = volny port, pro testy).

    project_config: vysledek project.load_project(); bez projektu server nebezi.
    """
    if not project_config:
        raise ValueError("server potrebuje projektovou konfiguraci (project.load_project)")
    data_dir = Path(data_dir)
    db_path = data_dir / "orchestrator.db"
    db.configure(project_config["sections"], project_config["default_section"])
    db.init_db(db_path)
    conn = db.connect(db_path)
    try:
        checkmeta.init_table(conn)
        conn.commit()
    finally:
        conn.close()
    attributes = {"db_path": db_path, "project": project_config, "codemap_roots": project_config["codemap_roots"]}
    handler = type("Handler", (OrchestratorHandler,), attributes)
    return ThreadingHTTPServer(("127.0.0.1", port), handler), db_path


def main(argv=None):
    parser = argparse.ArgumentParser(description="Projektovy portal (orchestrator)")
    parser.add_argument("--project", required=True, help="projektova konfigurace project.json")
    parser.add_argument("--data-dir", required=True, help="datova slozka (databaze, nahledy, plachty)")
    parser.add_argument("--port", type=int, default=None, help="vychozi je 'port' z project.json")
    args = parser.parse_args(argv)

    try:
        project_config = project.load_project(args.project)
    except project.ProjectError as exc:
        parser.error(str(exc))
    port = args.port if args.port is not None else project_config["port"]
    if not port:
        parser.error("chybi port: dopln 'port' do project.json, nebo zadej --port")

    server, db_path = make_server(args.data_dir, port, project_config)
    port = server.server_address[1]

    # Skutecne pouzity port a cas startu jen do stavu; denik je pro praci agentu, ne pro provoz serveru.
    conn = db.connect(db_path)
    try:
        db.set_state(conn, "port", port)
        db.set_state(conn, "url", f"http://127.0.0.1:{port}")
        db.set_state(conn, "started_at", db.now_iso())
        db.set_state(conn, "pid", os.getpid())
    finally:
        conn.close()
    (Path(args.data_dir) / "port").write_text(str(port), encoding="utf-8")

    print(f"{db.now_iso()} orchestrator bezi: http://127.0.0.1:{port} (data: {args.data_dir})", flush=True)
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        pass
    finally:
        server.server_close()


if __name__ == "__main__":
    main()
