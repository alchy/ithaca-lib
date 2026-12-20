"""Slovnicek pojmu projektu ze souboru Markdown v repozitari (zdroj pravdy je soubor, ne web).

Format souboru:
    ## Pojem
    Kratka definice (jeden nebo vice odstavcu).
    Viz: modul-nebo-pojem, dalsi
    Úsek: shared-core

Radky "Viz:" a "Úsek:" (i "Usek:") jsou volitelne. Text pred prvnim "## " je uvod a nepocita se.

@component orchestrator
@purpose Nacteni slovnicku pojmu projektu z Markdownu.
@depends -
"""

import re
from pathlib import Path

MAX_FILE = 4 * 1024 * 1024
RE_TERM = re.compile(r"^##\s+(.+?)\s*#*\s*$")
RE_SEE = re.compile(r"^\s*Viz:\s*(.*)$", re.I)
RE_SECTION = re.compile(r"^\s*[ÚU]sek:\s*(.*)$", re.I)


class GlossaryError(Exception):
    """Soubor slovnicku nelze precist."""


def parse(text):
    """Vraci (terms, warnings); terms = [{term, definition, see: [..], section}]."""
    terms, warnings, current, body = [], [], None, []

    def close():
        if current is None:
            return
        current["definition"] = "\n".join(body).strip()
        if not current["definition"]:
            warnings.append(f"pojem '{current['term']}' nema definici")
        terms.append(current)

    for line in text.replace("\r\n", "\n").split("\n"):
        heading = RE_TERM.match(line)
        if heading:
            close()
            current, body = {"term": heading.group(1), "definition": "", "see": [], "section": ""}, []
            continue
        if current is None:
            continue
        see = RE_SEE.match(line)
        section = RE_SECTION.match(line)
        if see:
            current["see"] += [item.strip() for item in see.group(1).split(",") if item.strip()]
        elif section:
            current["section"] = section.group(1).strip()
        else:
            body.append(line)
    close()
    names = [t["term"].lower() for t in terms]
    warnings += [f"pojem '{t['term']}' je ve slovnicku vickrat" for i, t in enumerate(terms) if t["term"].lower() in names[:i]]
    return terms, warnings


def load(path):
    path = Path(path)
    try:
        if path.stat().st_size > MAX_FILE:
            raise GlossaryError(f"{path}: soubor je prilis velky")
        return parse(path.read_text(encoding="utf-8"))
    except OSError as exc:
        raise GlossaryError(f"{path}: nelze precist: {exc}")
