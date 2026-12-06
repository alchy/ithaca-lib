"""Centralni orchestrator projektu Ithaca: pasivni REST API a webGUI nad SQLite.

Jen standardni knihovna Pythonu (http.server + sqlite3), zadny Node build.
Server sam nic nespousti - agenty ridi hlavni koordinator; tady se jen cte a zapisuje.

Spusteni (bezne pres ../orchestrator-run.sh):
    python3 orchestrator/server.py --port 7277 --data-dir orchestrator_data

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
from urllib.parse import parse_qs, urlparse

sys.path.insert(0, str(Path(__file__).resolve().parent))
import db  # noqa: E402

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

CONTENT_TYPES = {
    ".html": "text/html; charset=utf-8",
    ".js": "application/javascript; charset=utf-8",
    ".css": "text/css; charset=utf-8",
    ".svg": "image/svg+xml",
}


class OrchestratorHandler(BaseHTTPRequestHandler):
    """Jeden HTTP pozadavek. db_path a port nastavuje make_server() na tride."""

    db_path = None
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
            self.send_json(200, {"sections": db.SECTIONS, "resources": meta})
        elif name == "codemaps" and method == "GET":
            self.route_codemaps(parts[1:])
        elif name in db.RESOURCES:
            self.route_resource(method, name, parts[1:], query, conn)
        else:
            self.send_error_json(404, "neznama cesta API")

    def route_codemaps(self, rest):
        """Seznam map kodu, nebo jedna mapa: {markdown, mermaid}."""
        if not rest:
            listing = []
            for repo, folder in CODEMAP_ROOTS.items():
                index_file = folder / "index.json"
                if not index_file.is_file():
                    continue
                index = json.loads(index_file.read_text(encoding="utf-8"))
                for item in index.get("maps", []):
                    listing.append({"repo": repo, "project": index.get("title", repo), "name": item["name"], "title": item["title"]})
            self.send_json(200, listing)
            return
        if len(rest) != 2 or rest[0] not in CODEMAP_ROOTS:
            self.send_error_json(404, "mapa neexistuje")
            return
        folder = CODEMAP_ROOTS[rest[0]]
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
                row = db.create_row(conn, resource, self.read_json_body(), self.actor())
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
            row = db.update_row(conn, resource, row_id, self.read_json_body(), self.actor())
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


def make_server(data_dir, port):
    """Pripravi databazi a vrati HTTP server (port 0 = volny port, pro testy)."""
    data_dir = Path(data_dir)
    db_path = data_dir / "orchestrator.db"
    db.init_db(db_path)
    handler = type("Handler", (OrchestratorHandler,), {"db_path": db_path})
    return ThreadingHTTPServer(("127.0.0.1", port), handler), db_path


def main():
    parser = argparse.ArgumentParser(description="Centralni orchestrator projektu Ithaca")
    parser.add_argument("--port", type=int, default=7277)
    parser.add_argument("--data-dir", default=str(HERE.parent / "orchestrator_data"))
    args = parser.parse_args()

    server, db_path = make_server(args.data_dir, args.port)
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
