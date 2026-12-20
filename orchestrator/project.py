"""Projektova konfigurace orchestratoru (volitelny soubor project.json).

Bez konfigurace se orchestrator chova jako drive (useky a mapy kodu projektu Ithaca).
S konfiguraci dostane vlastni nazev, useky, port, mapy kodu, koreny dokumentace
a zdroje pro nalezy a vysledky testu. Relativni cesty se berou od slozky konfigurace.

@component orchestrator
@purpose Nacteni a kontrola projektove konfigurace project.json.
@depends -
"""

import json
import re
from pathlib import Path

NAME_PATTERN = re.compile(r"^[a-z0-9][a-z0-9_-]{0,63}$")
KNOWN_KEYS = {"title", "sections", "default_section", "owners", "port", "codemap_roots", "document_roots",
              "repository_root", "glossary", "features", "screens", "data_dir", "mockups", "rules"}


class ProjectError(Exception):
    """Chybna konfigurace projektu; server se s ni nespusti."""


def _check_name(value, what):
    if not isinstance(value, str) or not NAME_PATTERN.match(value):
        raise ProjectError(f"{what} '{value}' musi byt kratke jmeno z [a-z0-9_-]")
    return value


def _named_paths(raw, what, base):
    """Slovnik jmeno -> cesta; relativni cesty od slozky konfigurace."""
    if not isinstance(raw, dict):
        raise ProjectError(f"'{what}' musi byt objekt jmeno -> cesta")
    result = {}
    for name, path in raw.items():
        _check_name(name, f"jmeno v '{what}'")
        if not isinstance(path, str) or not path:
            raise ProjectError(f"cesta '{what}.{name}' musi byt neprazdny text")
        candidate = Path(path).expanduser()
        result[name] = (candidate if candidate.is_absolute() else base / candidate).resolve()
    return result


def _single_path(raw, key, base):
    """Volitelna jedna cesta (relativni od slozky konfigurace); None kdyz klic chybi."""
    return _named_paths({key.replace("_", "-"): raw[key]}, key, base)[key.replace("_", "-")] if key in raw else None


def _mockups(raw, sections, base):
    """Mockupy GUI: [{section, variant, file, binding}]; soubory se kopiruji do datove slozky."""
    if not isinstance(raw, list):
        raise ProjectError("'mockups' musi byt seznam {section, variant, file, binding}")
    result = []
    for index, item in enumerate(raw):
        if not isinstance(item, dict) or set(item) - {"section", "variant", "file", "binding"}:
            raise ProjectError(f"'mockups[{index}]' musi byt objekt s klici section, variant, file, binding")
        if item.get("section") not in sections:
            raise ProjectError(f"'mockups[{index}].section' musi byt jeden z 'sections'")
        _check_name(item.get("variant"), f"'mockups[{index}].variant'")
        file = item.get("file")
        if not isinstance(file, str) or not file.lower().endswith((".html", ".htm")):
            raise ProjectError(f"'mockups[{index}].file' musi byt cesta k HTML souboru")
        candidate = Path(file).expanduser()
        result.append({"section": item["section"], "variant": item["variant"],
                       "file": (candidate if candidate.is_absolute() else base / candidate).resolve(),
                       "binding": bool(item.get("binding", False))})
    return result


def load_project(path):
    """Nacte a zkontroluje project.json; vraci slovnik s hotovymi cestami."""
    config_path = Path(path).expanduser().resolve()
    try:
        raw = json.loads(config_path.read_text(encoding="utf-8"))
    except OSError as exc:
        raise ProjectError(f"konfiguraci nelze precist: {config_path}: {exc}")
    except json.JSONDecodeError as exc:
        raise ProjectError(f"konfigurace neni platny JSON: {config_path}: {exc}")
    if not isinstance(raw, dict):
        raise ProjectError("konfigurace musi byt JSON objekt")
    unknown = sorted(set(raw) - KNOWN_KEYS)
    if unknown:
        raise ProjectError(f"nezname klice konfigurace: {', '.join(unknown)}")

    title = raw.get("title")
    if not isinstance(title, str) or not title.strip():
        raise ProjectError("chybi 'title' (nazev projektu)")
    sections = raw.get("sections")
    if not isinstance(sections, list) or not sections:
        raise ProjectError("'sections' musi byt neprazdny seznam useku")
    for section in sections:
        _check_name(section, "usek")
    if len(set(sections)) != len(sections):
        raise ProjectError("useky v 'sections' se opakuji")
    # Vychozi usek pole section u vsech zdroju (bez konfigurace "general").
    default_section = raw.get("default_section", "general")
    if default_section not in sections:
        raise ProjectError(f"'default_section' ('{default_section}') musi byt jeden z 'sections'")
    owners = raw.get("owners", {})
    if not isinstance(owners, dict):
        raise ProjectError("'owners' musi byt objekt usek -> vlastnik")
    for section, owner in owners.items():
        if section not in sections:
            raise ProjectError(f"'owners': neznamy usek '{section}'")
        if not isinstance(owner, str) or not owner.strip():
            raise ProjectError(f"'owners.{section}' musi byt neprazdny text")
    port = raw.get("port", 0)
    if isinstance(port, bool) or not isinstance(port, int) or not 0 <= port <= 65535:
        raise ProjectError("'port' musi byt cislo 0..65535")

    base = config_path.parent
    return {
        "path": config_path,
        "title": title.strip(),
        "sections": list(sections),
        "default_section": default_section,
        "owners": {section: owner.strip() for section, owner in owners.items()},
        "port": port,
        "codemap_roots": _named_paths(raw.get("codemap_roots", {}), "codemap_roots", base),
        "document_roots": _named_paths(raw.get("document_roots", {}), "document_roots", base),
        "repository_root": _named_paths({"repository": raw["repository_root"]}, "repository_root", base)["repository"]
        if "repository_root" in raw else None,
        "glossary": _single_path(raw, "glossary", base),
        "features": _single_path(raw, "features", base),
        "screens": _single_path(raw, "screens", base),
        "rules": _single_path(raw, "rules", base),
        "data_dir": _single_path(raw, "data_dir", base),
        "mockups": _mockups(raw.get("mockups", []), sections, base),
    }
