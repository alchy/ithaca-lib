"""Katalog obrazovek GUI a shoda implementace s mockupem (brana gui-conformance).

Format souboru (Markdown v repozitari, rucne):
    ## APCHAT-SCR-CHATS · Seznam chatu
    Aplikace: apchat
    Úsek: app-apchat
    Mockup: variant-2/apchat.html
    Pohled: Chaty
    Režim: mobil
    Téma: tmavý
    Platformy: android, ios
    Funkce: APCHAT-MSG-01
    Moduly: chat-ui
    Volny text = poznamka.

Snimky implementace: <data-dir>/screenshots/<id obrazovky>/<platforma>.png a <platforma>.json
({source, captured_at}); zapisuje je generator snimku (CLI tohoto souboru), ne GUI.
Stav bunky obrazovka x platforma: missing (chybi snimek), pending (snimek bez revize),
stale (revize starsi nez snimek), match, deviation - podle posledniho zaznamu screen-reviews.

Pouziti generatoru: python3 screens.py --data-dir DATA --screen ID --platform android --image s.png --source "..."

@component orchestrator
@purpose Katalog obrazovek GUI, snimky implementace a stav shody s mockupem.
@depends -
"""

import argparse
import json
import re
import shutil
import sys
import time
from pathlib import Path

MAX_FILE = 4 * 1024 * 1024
MAX_IMAGE = 32 * 1024 * 1024
DIRECTORY_NAME = "screenshots"
# Nadpis obrazovky: "## APCHAT-SCR-CHATS · Nazev"; jiny nadpis obrazovku ukonci.
RE_SCREEN = re.compile(r"^##\s+([A-Z0-9]+(?:[-_.][A-Z0-9]+)+)\s*(?:·|-|:)\s*(.+?)\s*$")
RE_HEADING = re.compile(r"^#{1,2}\s")
RE_FIELD = re.compile(r"^\s*([A-Za-zÁ-ž]+):\s*(.*)$")
RE_SAFE = re.compile(r"^[A-Za-z0-9][A-Za-z0-9_.-]{0,63}$")
FIELDS = {"aplikace": "application", "úsek": "section", "usek": "section", "mockup": "mockup", "pohled": "view",
          "režim": "mode", "rezim": "mode", "téma": "theme", "tema": "theme", "platformy": "platforms",
          "funkce": "features", "moduly": "modules"}
LIST_FIELDS = ("platforms", "features", "modules")


class ScreensError(Exception):
    """Katalog obrazovek nebo snimek nelze precist ci zapsat."""


def parse(text):
    """Vraci (screens, warnings)."""
    screens, warnings, current, body = [], [], None, []

    def close():
        if current is None:
            return
        current["note"] = "\n".join(body).strip()
        for key in ("section", "mockup"):
            if not current[key]:
                warnings.append(f"obrazovka {current['id']}: chybi '{key}'")
        if not current["platforms"]:
            warnings.append(f"obrazovka {current['id']}: chybi platformy")
        screens.append(current)

    for line in text.replace("\r\n", "\n").split("\n"):
        heading = RE_SCREEN.match(line)
        if heading:
            close()
            current, body = {"id": heading.group(1), "title": heading.group(2), "application": "", "section": "",
                             "mockup": "", "view": "", "mode": "", "theme": "", "platforms": [], "features": [],
                             "modules": [], "note": ""}, []
            continue
        if RE_HEADING.match(line):
            close()
            current, body = None, []
            continue
        if current is None:
            continue
        field = RE_FIELD.match(line)
        key = FIELDS.get(field.group(1).lower()) if field else None
        if not key:
            body.append(line)
        elif key in LIST_FIELDS:
            current[key] = [item.strip() for item in field.group(2).split(",") if item.strip()]
        else:
            current[key] = field.group(2).strip()
    close()
    seen = set()
    for screen in screens:
        if screen["id"] in seen:
            warnings.append(f"obrazovka {screen['id']} je v katalogu vickrat")
        seen.add(screen["id"])
    return screens, warnings


def load(path):
    path = Path(path)
    try:
        if path.stat().st_size > MAX_FILE:
            raise ScreensError(f"{path}: soubor je prilis velky")
        return parse(path.read_text(encoding="utf-8"))
    except OSError as exc:
        raise ScreensError(f"{path}: nelze precist: {exc}")


def screenshot(data_dir, screen_id, platform):
    """Snimek implementace: {path, source, captured_at} nebo None. Cesta jen z bezpecnych jmen."""
    if not RE_SAFE.match(screen_id) or not RE_SAFE.match(platform):
        return None
    image = Path(data_dir) / DIRECTORY_NAME / screen_id / f"{platform}.png"
    if not image.is_file():
        return None
    meta_path = image.with_suffix(".json")
    meta = {}
    if meta_path.is_file():
        try:
            meta = json.loads(meta_path.read_text(encoding="utf-8"))
        except (OSError, json.JSONDecodeError) as exc:
            meta = {"source": f"popis snimku nelze precist: {exc}"}
    captured = meta.get("captured_at") or time.strftime("%Y-%m-%d %H:%M:%S", time.localtime(image.stat().st_mtime))
    return {"path": image, "source": meta.get("source", ""), "captured_at": captured}


def derive(screens, reviews, data_dir):
    """Doplni screens[i]["cells"][platforma] = {state, screenshot, review}."""
    latest = {}
    for row in sorted(reviews, key=lambda r: r["id"]):
        latest[(row["screen_id"], row["platform"])] = row
    for screen in screens:
        cells = {}
        for platform in screen["platforms"]:
            shot = screenshot(data_dir, screen["id"], platform)
            review = latest.get((screen["id"], platform))
            if shot is None:
                state = "missing"
            elif review is None:
                state = "pending"
            elif review["created_at"] < shot["captured_at"]:
                state = "stale"
            else:
                state = review["verdict"]
            cells[platform] = {"state": state, "review": review,
                               "screenshot": {k: shot[k] for k in ("source", "captured_at")} if shot else None}
        screen["cells"] = cells
    return screens


def feature_blockers(screens):
    """{(feature_id, platforma): [id obrazovky bez shody]} pro pravidlo 'verified jen se shodou GUI'."""
    result = {}
    for screen in screens:
        for platform, cell in screen.get("cells", {}).items():
            if cell["state"] != "match":
                for feature in screen["features"]:
                    result.setdefault((feature, platform), []).append(screen["id"])
    return result


def store_screenshot(data_dir, screen_id, platform, image, source):
    """Generator snimku: zkopiruje PNG a zapise zdroj a cas."""
    if not RE_SAFE.match(screen_id) or not RE_SAFE.match(platform):
        raise ScreensError("id obrazovky a platforma musi byt kratka jmena [A-Za-z0-9_.-]")
    image = Path(image)
    try:
        if image.read_bytes()[:8] != b"\x89PNG\r\n\x1a\n":
            raise ScreensError(f"{image}: neni PNG")
        if image.stat().st_size > MAX_IMAGE:
            raise ScreensError(f"{image}: snimek je prilis velky")
        target = Path(data_dir) / DIRECTORY_NAME / screen_id / f"{platform}.png"
        target.parent.mkdir(parents=True, exist_ok=True)
        temporary = target.with_suffix(".tmp")
        shutil.copyfile(image, temporary)
        temporary.replace(target)
        meta = {"source": source or str(image), "captured_at": time.strftime("%Y-%m-%d %H:%M:%S")}
        target.with_suffix(".json").write_text(json.dumps(meta, ensure_ascii=False) + "\n", encoding="utf-8")
    except OSError as exc:
        raise ScreensError(f"snimek nelze ulozit: {exc}")
    return target


def main():
    parser = argparse.ArgumentParser(description="Ulozi snimek implementace obrazovky pro branu gui-conformance")
    parser.add_argument("--data-dir", required=True, type=Path)
    parser.add_argument("--screen", required=True)
    parser.add_argument("--platform", required=True)
    parser.add_argument("--image", required=True, type=Path)
    parser.add_argument("--source", default="", help="odkud snimek je (nastroj, build, zarizeni)")
    args = parser.parse_args()
    try:
        target = store_screenshot(args.data_dir, args.screen, args.platform, args.image, args.source)
    except ScreensError as exc:
        print(f"CHYBA: {exc}", file=sys.stderr)
        return 1
    print(f"snimek ulozen: {target}", file=sys.stderr)
    return 0


if __name__ == "__main__":
    sys.exit(main())
