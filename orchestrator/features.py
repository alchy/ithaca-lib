"""Cile a funkce aplikaci: katalog ze souboru Markdown v repozitari a stav odvozeny z testu a bran.

Format souboru (citelny pro cloveka i maly model):
    ## APCHAT-ONB-01 · Registrace prvniho zarizeni
    Aplikace: apchat
    Oblast: onboarding
    Verze: v1.0
    Platformy: android, ios, macos
    Moduly: chat-service, device-registration
    Stav: android=in_progress, ios=blocked
    Kritérium: Po pruvodci je zarizeni registrovane a vidi kontakty.
    Volny text = popis pro uzivatele.

Rucni stav (radek "Stav") smi byt jen planned, in_progress, blocked, later; vychozi planned.
later = platforma je planovana az pro pozdejsi verzi; bunka se nepocita do procenta hotovych.
done a verified se nezapisuji: odvozuji se z test-results a gates s feature_id (a platform,
prazdna platforma plati pro vsechny). done = posledni vysledky vsech navazanych testu prosly;
verified = navic prosly vsechny navazane brany a vsechny navazane obrazovky maji verdikt shody
s mockupem (brana gui-conformance); failing = neco navazaneho selhalo.

@component orchestrator
@purpose Katalog funkci aplikaci a odvozeni jejich stavu z vysledku testu a bran.
@depends -
"""

import re
from pathlib import Path

MAX_FILE = 4 * 1024 * 1024
# later = planovano pro pozdejsi verzi (ne v teto); do procenta verze se nepocita.
MANUAL_STATES = ("planned", "in_progress", "blocked", "later")
# Nadpis funkce: "## APCHAT-ONB-01 · Nazev"; jiny nadpis (napr. "## Otevrene otazky") funkci ukonci.
RE_FEATURE = re.compile(r"^##\s+([A-Z0-9]+(?:[-_.][A-Z0-9]+)+)\s*(?:·|-|:)\s*(.+?)\s*$")
RE_HEADING = re.compile(r"^#{1,2}\s")
FIELDS = {
    "aplikace": "application", "oblast": "area", "verze": "version", "platformy": "platforms",
    "moduly": "modules", "stav": "manual", "kritérium": "criterion", "kriterium": "criterion",
}
RE_FIELD = re.compile(r"^\s*([A-Za-zÁ-ž]+):\s*(.*)$")


class FeaturesError(Exception):
    """Soubor katalogu funkci nelze precist."""


def split_list(value):
    return [item.strip() for item in value.split(",") if item.strip()]


def parse(text):
    """Vraci (features, warnings)."""
    features, warnings, current, body = [], [], None, []

    def close():
        if current is None:
            return
        current["description"] = "\n".join(body).strip()
        for key in ("application", "version"):
            if not current[key]:
                warnings.append(f"funkce {current['id']}: chybi '{key}'")
        if not current["platforms"]:
            warnings.append(f"funkce {current['id']}: chybi platformy")
        features.append(current)

    for line in text.replace("\r\n", "\n").split("\n"):
        heading = RE_FEATURE.match(line)
        if heading:
            close()
            current, body = {"id": heading.group(1), "title": heading.group(2), "application": "", "area": "",
                             "version": "", "platforms": [], "modules": [], "manual": {}, "criterion": "",
                             "description": ""}, []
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
            continue
        value = field.group(2).strip()
        if key in ("platforms", "modules"):
            current[key] = split_list(value)
        elif key == "manual":
            for item in split_list(value):
                platform, _, state = item.partition("=")
                state = state.strip() or platform.strip()
                platform = platform.strip() if "=" in item else "*"
                if state not in MANUAL_STATES:
                    warnings.append(f"funkce {current['id']}: rucni stav '{state}' neni povolen "
                                    f"(jen {', '.join(MANUAL_STATES)}; done/verified se odvozuji z testu a bran)")
                    continue
                current["manual"][platform] = state
        else:
            current[key] = value
    close()
    seen = set()
    for feature in features:
        if feature["id"] in seen:
            warnings.append(f"funkce {feature['id']} je v katalogu vickrat")
        seen.add(feature["id"])
    return features, warnings


def load(path):
    path = Path(path)
    try:
        if path.stat().st_size > MAX_FILE:
            raise FeaturesError(f"{path}: soubor je prilis velky")
        return parse(path.read_text(encoding="utf-8"))
    except OSError as exc:
        raise FeaturesError(f"{path}: nelze precist: {exc}")


def latest(rows, key):
    """Posledni zaznam (podle id) pro kazdy klic."""
    result = {}
    for row in sorted(rows, key=lambda r: r["id"]):
        result[key(row)] = row
    return list(result.values())


def derive(features, test_rows, gate_rows, screen_blockers=None):
    """Doplni features[i]["cells"][platforma] = {state, sources} a vrati souhrn {aplikace: {verze: {...}}}.

    screen_blockers: {(feature_id, platforma): [obrazovky bez shody GUI s mockupem]}; takova
    funkce zustane nejvys "done".
    """
    screen_blockers = screen_blockers or {}
    summary = {}
    for feature in features:
        cells = {}
        for platform in feature["platforms"]:
            def linked(rows):
                return [r for r in rows if r.get("feature_id") == feature["id"] and r.get("platform", "") in ("", platform)]
            tests = latest(linked(test_rows), lambda r: (r["target"], r.get("platform", "")))
            gates = latest(linked(gate_rows), lambda r: (r["gate"], r.get("module_id", ""), r.get("platform", "")))
            sources = [f"test {r['target']}: {r['status']} ({r.get('source') or 'bez zdroje'})" for r in tests]
            sources += [f"brana {r['gate']}: {r['status']} ({r.get('source') or 'bez zdroje'})" for r in gates]
            if any(r["status"] in ("fail", "error") for r in tests + gates):
                state = "failing"
            elif tests and all(r["status"] == "pass" for r in tests):
                state = "verified" if gates and all(r["status"] == "pass" for r in gates) else "done"
                blockers = screen_blockers.get((feature["id"], platform), [])
                if state == "verified" and blockers:
                    state = "done"
                    sources.append("GUI bez shody s mockupem: " + ", ".join(blockers))
            else:
                state = feature["manual"].get(platform) or feature["manual"].get("*") or "planned"
            cells[platform] = {"state": state, "sources": sources}
        feature["cells"] = cells
        bucket = summary.setdefault(feature["application"] or "?", {}).setdefault(feature["version"] or "?",
                                                                               {"cells": 0, "done": 0, "percent": 0})
        counted = [c for c in cells.values() if c["state"] != "later"]
        bucket["cells"] += len(counted)
        bucket["done"] += sum(1 for c in counted if c["state"] in ("done", "verified"))
    for versions in summary.values():
        for bucket in versions.values():
            bucket["percent"] = round(100 * bucket["done"] / bucket["cells"]) if bucket["cells"] else 0
    return summary
