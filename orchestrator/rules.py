"""Pravidla a poznatky projektu z jednoho souboru Markdown v repozitari (zdroj pravdy je soubor).

Poznatky = radky prvni tabulky v sekci, jejiz nadpis obsahuje "Poznat" (napr. "## 6. Poznatky"),
sloupce podle zahlavi (ID, Datum, Poznatek, Dusledek; bez zahlavi v poradi Datum | Poznatek | Dusledek).
Poznatky mohou byt i v samostatnem souboru (project.json "lessons"). Web soubor jen cte; novy poznatek navrhuji agenti pres frontu
zpetne vazby (target_kind lesson) a zapisuje ho koordinator.

@component orchestrator
@purpose Nacteni pravidel projektu a tabulky poznatku z Markdownu.
@depends -
"""

import re
from pathlib import Path

MAX_FILE = 4 * 1024 * 1024
RE_LESSONS = re.compile(r"^#{1,3}\s+.*poznat", re.I)
RE_LESSON_ID = re.compile(r"\*\*([A-Z]+-\d+)\*\*\s*")
# Sloupce tabulky podle zahlavi (poradi muze byt ruzne, napr. ID | Datum | Poznatek | Dusledek).
COLUMNS = {"id": "id", "datum": "date", "poznatek": "lesson", "důsledek": "consequence", "dusledek": "consequence"}


class RulesError(Exception):
    """Soubor pravidel nelze precist."""


def cells(line):
    return [cell.strip() for cell in line.strip().strip("|").split("|")]


def lessons(text):
    """Radky tabulky poznatku: [{date, lesson, consequence}] v poradi souboru."""
    result, inside, header = [], False, None
    for line in text.replace("\r\n", "\n").split("\n"):
        if line.startswith("#"):
            if inside and result:
                break
            inside = bool(RE_LESSONS.match(line))
            header = None
            continue
        if not inside or not line.strip().startswith("|"):
            if inside and result and not line.strip():
                break
            continue
        row = cells(line)
        if header is None:
            header = [COLUMNS.get(name.lower()) for name in row]
            if not any(header):
                header = ["date", "lesson", "consequence"]
            continue
        if all(set(cell) <= set("-: ") for cell in row):
            continue
        item = {"id": "", "date": "", "lesson": "", "consequence": ""}
        for key, value in zip(header, row):
            if key:
                item[key] = value
        marker = RE_LESSON_ID.match(item["lesson"])
        if marker and not item["id"]:
            item["id"] = marker.group(1)
        result.append(item)
    return result


def load(path):
    path = Path(path)
    try:
        if path.stat().st_size > MAX_FILE:
            raise RulesError(f"{path}: soubor je prilis velky")
        text = path.read_text(encoding="utf-8")
    except OSError as exc:
        raise RulesError(f"{path}: nelze precist: {exc}")
    return text, lessons(text)
