"""Mockupy GUI pro projektovy web: kopie do datove slozky, index a import pripominek.

Pouziti (z projektu, server musi bezet jen pro import pripominek):
    python3 mockups.py --project project.json --data-dir DATA [--feedback feedback.json --url URL]

Kopiruje se slozka kazdeho mockupu (jen .html .css .js .svg .png, bez podslozek) do
<data-dir>/mockups/<varianta>/; nic mimo ni server neservuje. Do kopii HTML se vlozi kratky
skript: localStorage v pameti (iframe bez allow-same-origin ho nema) a fetch bez site, ktery
odeslani pripominky preda strance projektoveho webu (postMessage) a ohlasi chybu
"zpetna vazba pres projektovy web". Original se nemeni.

Import pripominek (feedback.json [{id, page, view, mode, theme, text, status}]) zapise do fronty
zpetne vazby: author "mockup", usek podle stranky, target "<varianta>/<stranka>#<pohled>",
titulek zacina "[mockup <id>]" - opakovany import nic nezdvoji.

@component orchestrator
@purpose Kopie mockupu GUI do datove slozky a import pripominek k mockupum do zpetne vazby.
@depends -
"""

import argparse
import json
import shutil
import sys
import time
import urllib.error
import urllib.request
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))

import project as project_config  # noqa: E402

DIRECTORY_NAME = "mockups"
INDEX_FILE = "index.json"
COPY_SUFFIXES = {".html", ".htm", ".css", ".js", ".svg", ".png"}
MAX_FILE = 16 * 1024 * 1024
# Bez allow-same-origin: skripty mockupu bezi, ale nemaji pristup k webu ani k siti.
MOCKUP_CSP = ("default-src 'none'; script-src 'self' 'unsafe-inline'; style-src 'self' 'unsafe-inline'; "
              "img-src 'self' data:; font-src 'self' data:; connect-src 'none'; frame-src 'none'; "
              "form-action 'none'; sandbox allow-scripts")
LOCAL_HOSTS = ("127.0.0.1", "localhost", "[::1]")


def mockup_csp(origin):
    """CSP mockupu s explicitnim puvodem serveru misto 'self'.

    Sandbox bez allow-same-origin dava dokumentu nepruhledny puvod; Firefox pak 'self' nevztahuje
    na server a CSS, obrazky ani skripty mockupu nenacte (Chrome ano). Bez puvodu = MOCKUP_CSP.
    """
    if not origin:
        return MOCKUP_CSP
    return MOCKUP_CSP.replace("'self'", origin)


def server_origin(host_header, bind_host, port):
    """Puvod serveru pro CSP: z hlavicky Host jen pro lokalni jmeno s portem serveru, jinak bind adresa."""
    value = (host_header or "").strip().lower()
    for name in LOCAL_HOSTS:
        if value == f"{name}:{port}":
            return f"http://{value}"
    host = bind_host if bind_host and bind_host not in ("0.0.0.0", "::", "") else "127.0.0.1"
    if ":" in host and not host.startswith("["):
        host = f"[{host}]"
    return f"http://{host}:{port}"


SHIM_MARK = "ithaca-mockup-shim"
ACK_TIMEOUT_MS = 10000
LIST_WAIT_MS = 3000
SIZE_DELAY_MS = 80
SHIM = """<script id="%s">
(function () {
  // Iframe bez allow-same-origin nema localStorage: nahrada v pameti, aby mockup fungoval.
  try { window.localStorage.getItem("x"); } catch (e) {
    var data = {};
    var memory = { getItem: function (k) { return k in data ? data[k] : null; },
      setItem: function (k, v) { data[k] = String(v); }, removeItem: function (k) { delete data[k]; },
      clear: function () { data = {}; }, key: function (i) { return Object.keys(data)[i] || null; },
      get length() { return Object.keys(data).length; } };
    Object.defineProperty(window, "localStorage", { value: memory, configurable: true });
  }
  // Zadna sit (CSP connect-src 'none'): pripominku ulozi rodicovska stranka projektoveho webu.
  // POST -> zprava ithaca-mockup-feedback {request, payload}; ceka na ithaca-mockup-feedback-ack (max 10 s).
  // GET -> seznam pripominek teto stranky, ktery rodic posila zpravou ithaca-mockup-feedback-list.
  // Prvni GET ceka na prvni seznam od rodice (max %d ms), aby mockup nebral prazdny seznam za vychozi stav.
  var entries = [];
  var waiting = {};
  var sequence = 0;
  var listed;
  var listReady = new Promise(function (resolve) { listed = resolve; setTimeout(resolve, %d); });
  function json(body) { return new Response(JSON.stringify(body), { status: 200, headers: { "Content-Type": "application/json" } }); }
  parent.postMessage({ type: "ithaca-mockup-feedback-list?" }, "*");
  window.fetch = function (url, options) {
    var method = String((options && options.method) || "GET").toUpperCase();
    if (method !== "POST") return listReady.then(function () { return json(entries); });
    var payload;
    try { payload = JSON.parse(options.body); } catch (e) { return Promise.reject(new Error("neplatná připomínka")); }
    var request = ++sequence;
    return new Promise(function (resolve, reject) {
      var timer = setTimeout(function () {
        delete waiting[request];
        reject(new Error("projektový web neodpověděl – připomínka neuložena"));
      }, %d);
      waiting[request] = { resolve: resolve, reject: reject, timer: timer };
      parent.postMessage({ type: "ithaca-mockup-feedback", request: request, payload: payload }, "*");
    });
  };
  // Klik na prvni ovladaci prvek s presne timto textem (pohled, rezim, tema); vraci, zda se nasel.
  function press(label) {
    if (!label) return true;
    var wanted = String(label).trim().toLowerCase();
    var nodes = document.querySelectorAll("button, a, [role=tab], [role=button], [onclick]");
    for (var i = 0; i < nodes.length; i++) {
      if ((nodes[i].textContent || "").trim().toLowerCase() === wanted) { nodes[i].click(); return true; }
    }
    return false;
  }
  window.addEventListener("message", function (event) {
    if (event.source !== parent || !event.data) return;
    // Vysledek ulozeni pripominky: ok -> Response 200 {id}, jinak chyba ze serveru.
    if (event.data.type === "ithaca-mockup-feedback-ack") {
      var item = waiting[event.data.request];
      if (!item) return;
      delete waiting[event.data.request];
      clearTimeout(item.timer);
      if (event.data.ok) item.resolve(json({ id: event.data.id }));
      else item.reject(new Error(event.data.error || "uložení selhalo"));
      return;
    }
    if (event.data.type === "ithaca-mockup-feedback-list") {
      entries = Array.isArray(event.data.payload) ? event.data.payload : [];
      listed();
      return;
    }
    var meta = function () { return typeof window.getFbMeta === "function" ? window.getFbMeta() : { page: location.pathname.split("/").pop() }; };
    // Rodic se muze zeptat na aktualni pohled (predvyplneni formulare).
    if (event.data.type === "ithaca-mockup-meta?") parent.postMessage({ type: "ithaca-mockup-meta", payload: meta() }, "*");
    // Otevrit pohled obrazovky z katalogu: rezim, tema, pohled podle textu ovladacich prvku.
    if (event.data.type === "ithaca-mockup-open") {
      var want = event.data.payload || {};
      var found = { mode: press(want.mode), theme: press(want.theme), view: press(want.view) };
      parent.postMessage({ type: "ithaca-mockup-opened", payload: { found: found, meta: meta() } }, "*");
      reportSize();
    }
  });
  // Vyska obsahu pro rodice (ramec bez vlastniho posuvniku): po nacteni, pri zmene velikosti obsahu
  // a po kliknuti (prepnuti pohledu, rezimu, tematu). Odesila se se zpozdenim, vice zmen = jedna zprava.
  var sizeTimer = null;
  function reportSize() {
    clearTimeout(sizeTimer);
    sizeTimer = setTimeout(function () {
      var root = document.documentElement;
      var info = typeof window.getFbMeta === "function" ? window.getFbMeta() : {};
      parent.postMessage({ type: "ithaca-mockup-size", payload: { height: root ? root.scrollHeight : 0, mode: info.mode || "" } }, "*");
    }, %d);
  }
  window.addEventListener("load", reportSize);
  if (typeof document.addEventListener === "function") document.addEventListener("click", function () { setTimeout(reportSize, 150); }, true);
  if (typeof ResizeObserver === "function") {
    var observe = function () { if (document.body) new ResizeObserver(reportSize).observe(document.body); };
    if (document.body) observe(); else document.addEventListener("DOMContentLoaded", observe);
  }
})();
</script>
""" % (SHIM_MARK, LIST_WAIT_MS, LIST_WAIT_MS, ACK_TIMEOUT_MS, SIZE_DELAY_MS)


class MockupError(Exception):
    """Mockup nelze zkopirovat nebo importovat."""


def log(message):
    print(message, file=sys.stderr)


def inject_shim(text):
    """Vlozi skript hned za <head> (pred skripty mockupu); bez <head> na zacatek."""
    if SHIM_MARK in text:
        return text
    lower = text.lower()
    start = lower.find("<head")
    if start >= 0:
        end = text.find(">", start)
        if end >= 0:
            return text[:end + 1] + "\n" + SHIM + text[end + 1:]
    return SHIM + text


def copy_mockups(entries, data_dir):
    """Zkopiruje slozky mockupu do <data-dir>/mockups/<varianta>/ a zapise index; vraci index."""
    root = Path(data_dir) / DIRECTORY_NAME
    index = {"copied_at": time.strftime("%Y-%m-%dT%H:%M:%S"), "variants": {}, "errors": []}
    for entry in entries:
        source_dir = entry["file"].parent
        target_dir = root / entry["variant"]
        variant = index["variants"].setdefault(entry["variant"], {"source": str(source_dir), "files": []})
        if not entry["file"].is_file():
            index["errors"].append(f"{entry['file']}: soubor neexistuje")
            log(f"CHYBA mockup: {entry['file']} neexistuje")
            continue
        target_dir.mkdir(parents=True, exist_ok=True)
        for source in sorted(source_dir.iterdir()):
            if not source.is_file() or source.suffix.lower() not in COPY_SUFFIXES or source.name.startswith("."):
                continue
            if source.stat().st_size > MAX_FILE:
                index["errors"].append(f"{source}: soubor je prilis velky")
                log(f"CHYBA mockup: {source} je prilis velky")
                continue
            temporary = target_dir / (source.name + ".tmp")
            if source.suffix.lower() in (".html", ".htm"):
                temporary.write_text(inject_shim(source.read_text(encoding="utf-8", errors="replace")), encoding="utf-8")
            else:
                shutil.copyfile(source, temporary)
            temporary.replace(target_dir / source.name)
            if source.name not in variant["files"]:
                variant["files"].append(source.name)
    root.mkdir(parents=True, exist_ok=True)
    temporary = root / (INDEX_FILE + ".tmp")
    temporary.write_text(json.dumps(index, ensure_ascii=False, indent=1) + "\n", encoding="utf-8")
    temporary.replace(root / INDEX_FILE)
    return index


def read_index(data_dir):
    """Index kopii; prazdny, kdyz mockupy jeste nebyly zkopirovany."""
    path = Path(data_dir) / DIRECTORY_NAME / INDEX_FILE
    if not path.is_file():
        return {"copied_at": "", "variants": {}, "errors": []}
    try:
        return json.loads(path.read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError) as exc:
        raise MockupError(f"{path}: index mockupu nelze precist: {exc}")


def feedback_rows(items, entries, default_section):
    """Pripominky z feedback.json -> zaznamy zpetne vazby (bez zapisu)."""
    binding = {e["file"].name: e for e in entries if e["binding"]} or {e["file"].name: e for e in entries}
    rows = []
    for item in items:
        if not isinstance(item, dict) or "id" not in item or not str(item.get("text", "")).strip():
            continue
        page = str(item.get("page", ""))
        entry = binding.get(page)
        view = " · ".join(str(item.get(k, "")) for k in ("view", "mode", "theme") if item.get(k))
        text = str(item["text"]).strip()
        done = item.get("status") == "done"
        rows.append({
            "section": entry["section"] if entry else default_section,
            "author": "mockup",
            "target_kind": "other",
            "target": f"{entry['variant'] if entry else '?'}/{page}#{item.get('view', '')}",
            "title": f"[mockup {item['id']}] {page} · {item.get('view', '')}: {text[:60]}",
            "text": f"{text}\n\nPohled: {view}\nZáznam: {item.get('timestamp', '')}",
            "severity": "low",
            "decision": "accepted" if done else "pending",
            "reason": "zapracováno v mockupu (feedback.json status done)" if done else "",
        })
    return rows


def request(url, method, path, actor, body=None):
    data = json.dumps(body).encode("utf-8") if body is not None else None
    headers = {"Content-Type": "application/json", "X-Actor": actor}
    req = urllib.request.Request(url.rstrip("/") + path, data=data, method=method, headers=headers)
    try:
        with urllib.request.urlopen(req, timeout=20) as response:
            return json.loads(response.read().decode("utf-8"))
    except urllib.error.HTTPError as exc:
        raise MockupError(f"{method} {path}: HTTP {exc.code}: {exc.read().decode('utf-8', 'replace')}")
    except urllib.error.URLError as exc:
        raise MockupError(f"{method} {path}: server nedostupny: {exc.reason}")


def import_feedback(url, feedback_file, config):
    """Zapise nove pripominky do zpetne vazby; vraci (nove, preskocene)."""
    try:
        items = json.loads(Path(feedback_file).read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError) as exc:
        raise MockupError(f"{feedback_file}: nelze precist: {exc}")
    if not isinstance(items, list):
        raise MockupError(f"{feedback_file}: ocekavam seznam pripominek")
    actor = config["owners"].get(config["default_section"], "user")
    existing = request(url, "GET", "/api/feedback?limit=100000&author=mockup", actor)
    known = {row["title"].split("]", 1)[0] for row in existing if row["title"].startswith("[mockup ")}
    created = skipped = 0
    for row in feedback_rows(items, config["mockups"], config["default_section"]):
        if row["title"].split("]", 1)[0] in known:
            skipped += 1
            continue
        request(url, "POST", "/api/feedback", actor, row)
        created += 1
    return created, skipped


def main():
    parser = argparse.ArgumentParser(description="Kopie mockupu GUI do datove slozky projektoveho webu")
    parser.add_argument("--project", required=True, type=Path)
    parser.add_argument("--data-dir", required=True, type=Path)
    parser.add_argument("--feedback", type=Path, help="feedback.json s pripominkami k mockupum")
    parser.add_argument("--url", help="adresa bezici instance (pro import pripominek)")
    args = parser.parse_args()
    try:
        config = project_config.load_project(args.project)
        index = copy_mockups(config["mockups"], args.data_dir)
        files = sum(len(v["files"]) for v in index["variants"].values())
        log(f"mockupy: {len(index['variants'])} variant, {files} souboru -> {args.data_dir / DIRECTORY_NAME}")
        if args.feedback:
            if not args.url:
                raise MockupError("--feedback potrebuje --url")
            created, skipped = import_feedback(args.url, args.feedback, config)
            log(f"pripominky k mockupum: {created} novych, {skipped} uz bylo")
    except (project_config.ProjectError, MockupError, OSError) as exc:
        log(f"CHYBA: {exc}")
        return 1
    return 1 if index["errors"] else 0


if __name__ == "__main__":
    sys.exit(main())
