"""Pravidla a poznatky projektu z jednoho souboru Markdown v repozitari (zdroj pravdy je soubor).

Poznatky = radky prvni tabulky v sekci, jejiz nadpis obsahuje "Poznat" (napr. "## 6. Poznatky"),
sloupce Datum | Poznatek | Dusledek. Web soubor jen cte; novy poznatek navrhuji agenti pres frontu
zpetne vazby (target_kind lesson) a zapisuje ho koordinator.

@component orchestrator
@purpose Nacteni pravidel projektu a tabulky poznatku z Markdownu.
@depends -
"""

import re
from pathlib import Path

MAX_FILE = 4 * 1024 * 1024
RE_LESSONS = re.compile(r"^#{2,3}\s+.*poznat", re.I)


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
            header = row
            continue
        if all(set(cell) <= set("-: ") for cell in row):
            continue
        row += [""] * (3 - len(row))
        result.append({"date": row[0], "lesson": row[1], "consequence": row[2]})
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
