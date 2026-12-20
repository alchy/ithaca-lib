"""Centralni orchestrator projektu Ithaca: pasivni REST API a webGUI nad SQLite.

Jen standardni knihovna Pythonu (http.server + sqlite3), zadny Node build.
Server sam nic nespousti - agenty ridi hlavni koordinator; tady se jen cte a zapisuje.

Spusteni (bezne pres ../orchestrator-run.sh):
    python3 orchestrator/server.py --port 7277 --data-dir orchestrator_data
Jiny projekt (vlastni nazev, useky, dokumentace, plachty, nalezy, testy):
    python3 orchestrator/server.py --project cesta/project.json --data-dir cesta/data

@component orchestrator
@purpose HTTP server: REST API, staticke webGUI, nahledy.
@depends -
"""

import argparse
import json
import os
import shutil
import sys
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from urllib.parse import parse_qs, unquote, urlparse

sys.path.insert(0, str(Path(__file__).resolve().parent))
import architecture  # noqa: E402
import db  # noqa: E402
import project  # noqa: E402
import repository  # noqa: E402

HERE = Path(__file__).resolve().parent
STATIC_DIR = HERE / "static"
API_DOC = HERE.parent / "docs" / "orchestrator-api.md"
MERMAID_JS = HERE.parent / "3rd-party" / "mermaid" / "mermaid.min.js"
# Mapy kodu (docs/code-map/ z tools/codemap.py) vsech tri repozitaru; chybejici slozka se preskoci.
CODEMAP_ROOTS = {
    "lib": HERE.parent / "docs" / "code-map",
    "legacy": HERE.parent.parent / "ithaca-legacy-wlib" / "docs" / "code-map",
    "avatar": HERE.parent.parent / "ithaca-avatar-editor-wlib" / "docs" / "code-map",
}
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


class OrchestratorHandler(BaseHTTPRequestHandler):
    """Jeden HTTP pozadavek. db_path a port nastavuje make_server() na tride."""

    db_path = None
    project = None  # projektova konfigurace (project.load_project) nebo None = vychozi chovani
    codemap_roots = CODEMAP_ROOTS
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
        if origin:
            origin_host = urlparse(origin).hostname
            if origin_host not in ("127.0.0.1", "localhost"):
                return False
        return True

    def actor(self):
        """Kdo zapisuje: GUI posila 'user', agenti sve jmeno. Podle toho filtruje klient 'wait'."""
        return (self.headers.get("X-Actor") or "agent")[:64]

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
            self.send_json(200, db.summary(conn))
        elif name == "state" and method == "GET":
            self.send_json(200, db.get_state(conn))
        elif name == "state" and method == "PUT":
            body = self.read_json_body()
            if not isinstance(body, dict) or "key" not in body or "value" not in body:
                raise db.ValidationError("ocekavam {\"key\": ..., \"value\": ...}")
            db.set_state(conn, body["key"], body["value"])
            self.send_json(200, db.get_state(conn))
        elif name == "events" and method == "GET":
            rows = db.list_events(
                conn,
                since_id=int(query.get("since_id", 0)),
                actor=query.get("actor"),
                limit=int(query.get("limit", 200)),
            )
            self.send_json(200, rows)
        elif name == "docs" and method == "GET":
            text = API_DOC.read_text(encoding="utf-8") if API_DOC.exists() else ""
            self.send_json(200, {"markdown": text})
        elif name == "meta" and method == "GET":
            # Popis zdroju pro GUI a klienty: pole, vyctove hodnoty, menitelna pole.
            meta = {
                res: {"fields": list(spec["fields"]), "enums": spec["enums"], "patch": spec["patch"]}
                for res, spec in db.RESOURCES.items()
            }
            payload = {"sections": db.SECTIONS, "resources": meta}
            if self.project:
                payload["project"] = {
                    "title": self.project["title"],
                    "default_section": self.project["default_section"],
                    "owners": self.project["owners"],
                    "document_roots": list(self.project["document_roots"]),
                }
            self.send_json(200, payload)
        elif name == "codemaps" and method == "GET":
            self.route_codemaps(parts[1:])
        elif name == "documents" and method == "GET" and self.project:
            self.route_documents(parts[1:], query)
        elif name == "diagrams" and method == "GET" and self.project:
            self.route_diagrams(parts[1:], query)
        elif name == "modules" and method == "GET" and self.project:
            self.route_modules(parts[1:])
        elif name == "repository" and method == "GET" and self.project:
            self.route_repository()
        elif name == "library" and method == "GET" and self.project:
            self.route_library()
        elif name in db.RESOURCES:
            self.route_resource(method, name, parts[1:], query, conn)
        else:
            self.send_error_json(404, "neznama cesta API")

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
                candidates = [(root.name, root)] if root.suffix == DOCUMENT_SUFFIX else []
            elif root.is_dir():
                candidates = []
                for folder, dirs, names in os.walk(root):
                    dirs[:] = sorted(d for d in dirs if not d.startswith(".") and d not in DOCUMENT_SKIP_DIRS)
                    for file_name in sorted(names):
                        if file_name.endswith(DOCUMENT_SUFFIX) and not file_name.startswith("."):
                            target = Path(folder) / file_name
                            candidates.append((target.relative_to(root).as_posix(), target))
            else:
                self.log_message("dokumentace: koren '%s' neexistuje: %s", root_name, root)
                continue
            for relative, target in candidates:
                if len(listing) >= MAX_DOCUMENTS:
                    self.log_message("dokumentace: dosazen strop %d souboru, zbytek se nezobrazi", MAX_DOCUMENTS)
                    return listing, files
                listing.append({"root": root_name, "path": relative, "title": markdown_title(target)})
                files[(root_name, relative)] = (root, target)
        return listing, files

    def route_documents(self, rest, query):
        """Seznam dokumentu, nebo jeden dokument jako {root, path, markdown}."""
        listing, files = self.document_index()
        if not rest:
            self.send_json(200, listing)
            return
        # Cesta se bere jen z indexu, nikdy primo z adresy (ochrana pred ".." a odkazy ven).
        key = (rest[0], query.get("path", ""))
        if len(rest) != 1 or key not in files:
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

    def route_modules(self, rest):
        """Moduly z architektury (navrh i kod): seznam, nebo jeden modul ve vsech zdrojich."""
        loaded, errors = architecture.load_all(Path(self.db_path).parent)
        for source, message in errors.items():
            self.log_message("architektura (%s): %s", source, message)
        if not rest:
            layers, merged = [], {}
            for source, data in loaded.items():
                layers += [layer for layer in data["layers"] if layer not in layers]
                for module in data["modules"]:
                    entry = merged.setdefault(module["id"], {
                        key: module[key] for key in ("id", "layer", "language", "responsibility", "depends_on")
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
            self.send_json(200, {"sources": list(loaded), "errors": errors, "warnings": warnings,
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

    def route_repository(self):
        """Sken pracovniho stromu repozitare proti repo_tree z architektury (navrh, jinak kod)."""
        root = self.project["repository_root"]
        if root is None or not root.is_dir():
            self.send_error_json(404, "repozitar neni nastaven nebo neexistuje (repository_root v project.json)")
            return
        loaded, errors = architecture.load_all(Path(self.db_path).parent)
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

    def coordinator_check(self, resource, body, creating):
        """Stav kontraktu a rozhodnuti o zpetne vazbe meni jen koordinator (vlastnik vychoziho useku) nebo uzivatel."""
        if not self.project or not isinstance(body, dict):
            return
        if resource == "contracts":
            allowed = ("draft", "change_requested") if creating else ("change_requested",)
            needs = "status" in body and body["status"] not in allowed
        elif resource == "feedback":
            needs = body.get("decision", "pending") != "pending" or (not creating and "reason" in body)
        else:
            return
        coordinator = self.project["owners"].get(self.project["default_section"], "coordinator")
        if needs and self.actor() not in (coordinator, "user"):
            raise PermissionError(f"tuto zmenu smi udelat jen koordinator ({coordinator}) nebo uzivatel")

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
        """Novy nahled: overi obrazek na disku, zapise zaznam a obrazek si zkopiruje."""
        body = self.read_json_body()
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
        if not rest:
            if method == "GET":
                since_id = int(query.pop("since_id", 0))
                limit = int(query.pop("limit", 200))
                order = query.pop("order", "desc")
                self.send_json(200, db.list_rows(conn, resource, query, since_id, limit, order))
            elif method == "POST":
                body = self.read_json_body()
                self.coordinator_check(resource, body, creating=True)
                row = db.create_row(conn, resource, body, self.actor())
                self.send_json(201, row)
            else:
                self.send_error_json(405, "metoda neni povolena")
            return
        try:
            row_id = int(rest[0])
        except ValueError:
            raise db.ValidationError("id musi byt cislo")
        if method == "GET":
            row = db.get_row(conn, resource, row_id)
        elif method == "PATCH":
            body = self.read_json_body()
            self.coordinator_check(resource, body, creating=False)
            row = db.update_row(conn, resource, row_id, body, self.actor())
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


def make_server(data_dir, port, project_config=None):
    """Pripravi databazi a vrati HTTP server (port 0 = volny port, pro testy).

    project_config: vysledek project.load_project(), nebo None = vychozi chovani (Ithaca).
    """
    data_dir = Path(data_dir)
    db_path = data_dir / "orchestrator.db"
    if project_config:
        db.configure(project_config["sections"], True, project_config["default_section"])
    else:
        db.configure()
    db.init_db(db_path)
    attributes = {"db_path": db_path}
    if project_config:
        attributes["project"] = project_config
        attributes["codemap_roots"] = project_config["codemap_roots"]
    handler = type("Handler", (OrchestratorHandler,), attributes)
    return ThreadingHTTPServer(("127.0.0.1", port), handler), db_path


def main():
    parser = argparse.ArgumentParser(description="Centralni orchestrator projektu Ithaca")
    parser.add_argument("--port", type=int, default=None, help="vychozi 7277, nebo 'port' z --project")
    parser.add_argument("--data-dir", default=str(HERE.parent / "orchestrator_data"))
    parser.add_argument("--project", default=None, help="projektova konfigurace project.json (volitelne)")
    args = parser.parse_args()

    project_config = None
    if args.project:
        try:
            project_config = project.load_project(args.project)
        except project.ProjectError as exc:
            parser.error(str(exc))
    port = args.port
    if port is None:
        port = project_config["port"] if project_config and project_config["port"] else 7277

    server, db_path = make_server(args.data_dir, port, project_config)
    port = server.server_address[1]

    # Skutecne pouzity port do stavu i deniku (zadani: zalozni port se musi zapsat).
    conn = db.connect(db_path)
    try:
        db.set_state(conn, "port", port)
        db.set_state(conn, "url", f"http://127.0.0.1:{port}")
        db.set_state(conn, "started_at", db.now_iso())
        db.set_state(conn, "pid", os.getpid())
        db.create_row(
            conn,
            "journal",
            {"agent": "orchestrator", "status": "started", "task": "server", "text": f"Server bezi na portu {port}."},
            "orchestrator",
        )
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
