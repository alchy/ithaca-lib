"""Projektova konfigurace orchestratoru (soubor project.json; bez nej server nebezi).

Urcuje nazev, useky a jejich vlastniky, role zapisujicich, port, mapy kodu, koreny dokumentace
a soubory, ktere portal zobrazuje. Relativni cesty se berou od slozky konfigurace.

Role zapisujiciho (hlavicka X-Actor) se odvozuji tady (actor_role): server podle nich
rozhoduje, kdo smi co zapsat. Jmeno je deklarativni - chrani pred omylem, ne pred umyslem.

@component orchestrator
@purpose Nacteni a kontrola projektove konfigurace project.json.
@depends -
"""

import json
import re
from pathlib import Path

NAME_PATTERN = re.compile(r"^[a-z0-9][a-z0-9_-]{0,63}$")
KNOWN_KEYS = {"title", "sections", "default_section", "owners", "actors", "port", "codemap_roots", "document_roots",
              "repository_root", "glossary", "features", "screens", "data_dir", "mockups", "rules", "gui", "lessons", "pages",
              "key_catalogs"}
# Role, ktere lze priradit v klici "actors" (jmeno -> role).
ROLES = ("coordinator", "agent", "reviewer", "generator")
# Vestavena jmena: webGUI, generatory kostry a predpona revizoru (novy revizor nepotrebuje zmenu konfigurace).
USER_ACTOR = "user"
GENERATOR_ACTOR = "generator"
REVIEWER_PREFIX = "review-"
# Jmeno koordinatora, kdyz vychozi usek nema v "owners" vlastnika.
DEFAULT_COORDINATOR = "coordinator"


class ProjectError(Exception):
    """Chybna konfigurace projektu; server se s ni nespusti."""


def _check_name(value, what):
    if not isinstance(value, str) or not NAME_PATTERN.match(value):
        raise ProjectError(f"{what} '{value}' musi byt kratke jmeno z [a-z0-9_-]")
    return value


def _actors(raw, owners, coordinator):
    """Klic 'actors': jmeno -> role. Jmeno s pevnou roli (user, generator, vlastnik useku) nesmi dostat jinou."""
    if not isinstance(raw, dict):
        raise ProjectError("'actors' musi byt objekt jmeno -> role")
    result = {}
    for name, role in raw.items():
        _check_name(name, "jmeno v 'actors'")
        if role not in ROLES:
            raise ProjectError(f"'actors.{name}' musi byt jedna z roli: {', '.join(ROLES)}")
        if name == USER_ACTOR:
            raise ProjectError(f"'actors': jmeno '{USER_ACTOR}' je vyhrazene pro webGUI")
        if name == GENERATOR_ACTOR and role != "generator":
            raise ProjectError(f"'actors': jmeno '{GENERATOR_ACTOR}' je vestaveny generator a jinou roli mit nemuze")
        if name == coordinator and role != "coordinator":
            raise ProjectError(f"'actors.{name}': vlastnik vychoziho useku je koordinator a jinou roli mit nemuze")
        if name in owners.values() and role not in ("agent", "coordinator"):
            raise ProjectError(f"'actors.{name}': vlastnik useku je agent (nebo koordinator), ne '{role}'")
        result[name] = role
    return result


def coordinator_name(config):
    """Koordinator = vlastnik vychoziho useku; bez vlastnika vestavene jmeno 'coordinator'."""
    return config["owners"].get(config["default_section"], DEFAULT_COORDINATOR)


def actor_role(config, actor):
    """Role zapisujiciho: user, coordinator, agent, reviewer, generator, nebo None (nezname jmeno).

    Poradi: webGUI, koordinator (vlastnik vychoziho useku nebo 'actors'), vlastnik useku,
    vyslovna role z 'actors', vestaveny generator, predpona revizoru.
    """
    if actor == USER_ACTOR:
        return "user"
    if actor == coordinator_name(config) or config["actors"].get(actor) == "coordinator":
        return "coordinator"
    if actor in config["owners"].values():
        return "agent"
    if actor in config["actors"]:
        return config["actors"][actor]
    if actor == GENERATOR_ACTOR:
        return "generator"
    if actor.startswith(REVIEWER_PREFIX) and len(actor) > len(REVIEWER_PREFIX):
        return "reviewer"
    return None


def owned_sections(config, actor):
    """Useky, ktere jmeno vlastni (v poradi useku projektu)."""
    return [section for section in config["sections"] if config["owners"].get(section) == actor]


def known_actors(config):
    """Jmena, pod kterymi lze zapisovat, pro chybovou zpravu: text s vlastniky, koordinatorem a vestavenymi jmeny."""
    coordinator = coordinator_name(config)
    parts = [f"{coordinator} (koordinator)"]
    extra = sorted(name for name, role in config["actors"].items() if role == "coordinator" and name != coordinator)
    parts += [f"{name} (koordinator)" for name in extra]
    for section in config["sections"]:
        owner = config["owners"].get(section)
        if owner and owner != coordinator:
            parts.append(f"{owner} (usek {section})")
    for name, role in sorted(config["actors"].items()):
        if role == "agent" and name not in config["owners"].values():
            parts.append(f"{name} (agent bez useku)")
        elif role in ("reviewer", "generator") and name != GENERATOR_ACTOR:
            parts.append(f"{name} ({'revizor' if role == 'reviewer' else 'generator'})")
    parts += [f"{REVIEWER_PREFIX}<jmeno> (revizor)", f"{GENERATOR_ACTOR} (generator)"]
    return ", ".join(parts)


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


PAGE_KEY = re.compile(r"^[a-z][a-z0-9-]{0,31}$")


def _pages(raw, base):
    """Vlastni globalni stranky: [{key, label, path, journal_task_prefix?, findings?}] - markdown ze souboru repa,
    volitelne zaznamy deniku, jejichz 'task' zacina prefixem (napr. "haiku-"), a s findings: true i nalezy
    (zdroj findings: source == key, nebo kod zacina prefixem bez ohledu na velikost pismen, napr. "AUDIT-")."""
    if not isinstance(raw, list):
        raise ProjectError("'pages' musi byt seznam {key, label, path, journal_task_prefix, findings}")
    result, seen = [], set()
    for index, item in enumerate(raw):
        where = f"'pages[{index}]'"
        if not isinstance(item, dict) or set(item) - {"key", "label", "path", "journal_task_prefix", "findings"}:
            raise ProjectError(f"{where} musi byt objekt s klici key, label, path (journal_task_prefix, findings)")
        key = item.get("key")
        if not isinstance(key, str) or not PAGE_KEY.match(key) or key in seen:
            raise ProjectError(f"{where}.key musi byt jedinecne jmeno [a-z0-9-]")
        label = item.get("label")
        if not isinstance(label, str) or not label.strip():
            raise ProjectError(f"{where}.label chybi")
        prefix = item.get("journal_task_prefix", "")
        if not isinstance(prefix, str):
            raise ProjectError(f"{where}.journal_task_prefix musi byt text")
        findings = item.get("findings", False)
        if not isinstance(findings, bool):
            raise ProjectError(f"{where}.findings musi byt true/false")
        seen.add(key)
        path = _single_path(item, "path", base)
        if path is None:
            raise ProjectError(f"{where}.path chybi")
        result.append({"key": key, "label": label.strip(), "path": path, "journal_task_prefix": prefix,
                       "findings": findings})
    return result


def _mockups(raw, sections, base):
    """Mockupy GUI: [{section, variant, file, binding, previous}]; soubory se kopiruji do datove slozky."""
    if not isinstance(raw, list):
        raise ProjectError("'mockups' musi byt seznam {section, variant, file, binding}")
    result = []
    for index, item in enumerate(raw):
        if not isinstance(item, dict) or set(item) - {"section", "variant", "file", "binding", "previous"}:
            raise ProjectError(f"'mockups[{index}]' musi byt objekt s klici section, variant, file, binding (previous)")
        if item.get("section") not in sections:
            raise ProjectError(f"'mockups[{index}].section' musi byt jeden z 'sections'")
        _check_name(item.get("variant"), f"'mockups[{index}].variant'")
        # previous = predchozi revize (varianta): jeji pripominky se ukazuji se stitkem, nove se k ni neukladaji.
        if "previous" in item:
            _check_name(item["previous"], f"'mockups[{index}].previous'")
            if item["previous"] == item.get("variant"):
                raise ProjectError(f"'mockups[{index}].previous' se musi lisit od variant")
        file = item.get("file")
        if not isinstance(file, str) or not file.lower().endswith((".html", ".htm")):
            raise ProjectError(f"'mockups[{index}].file' musi byt cesta k HTML souboru")
        candidate = Path(file).expanduser()
        result.append({"section": item["section"], "variant": item["variant"],
                       "file": (candidate if candidate.is_absolute() else base / candidate).resolve(),
                       "binding": bool(item.get("binding", False)), "previous": item.get("previous", "")})
    return result


def _gui_documents(raw, where, base):
    if not isinstance(raw, list):
        raise ProjectError(f"'{where}' musi byt seznam {{title, path}}")
    result = []
    for index, item in enumerate(raw):
        if not isinstance(item, dict) or not isinstance(item.get("title"), str) or not isinstance(item.get("path"), str):
            raise ProjectError(f"'{where}[{index}]' musi byt objekt {{title, path}}")
        candidate = Path(item["path"]).expanduser()
        result.append({"title": item["title"], "path": (candidate if candidate.is_absolute() else base / candidate).resolve()})
    return result


def _gui(raw, sections, base):
    """GUI design: sdilene dokumenty a aplikace {id, title, section, mockup, documents}."""
    if raw is None:
        return None
    if not isinstance(raw, dict) or set(raw) - {"documents", "applications"}:
        raise ProjectError("'gui' musi byt objekt s klici documents, applications")
    applications = []
    for index, item in enumerate(raw.get("applications", [])):
        where = f"gui.applications[{index}]"
        if not isinstance(item, dict) or set(item) - {"id", "title", "section", "mockup", "documents"}:
            raise ProjectError(f"'{where}' musi byt objekt s klici id, title, section, mockup, documents")
        _check_name(item.get("id"), f"'{where}.id'")
        if item.get("section") not in sections:
            raise ProjectError(f"'{where}.section' musi byt jeden z 'sections'")
        mockup = item.get("mockup", "")
        if not isinstance(mockup, str) or (mockup and mockup.count("/") != 1):
            raise ProjectError(f"'{where}.mockup' musi byt 'varianta/stranka.html'")
        applications.append({"id": item["id"], "title": str(item.get("title") or item["id"]), "section": item["section"],
                             "mockup": mockup, "documents": _gui_documents(item.get("documents", []), where + ".documents", base)})
    return {"documents": _gui_documents(raw.get("documents", []), "gui.documents", base), "applications": applications}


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
    # Vychozi usek pole section u vsech zdroju (bez klice "general", ktery pak musi byt mezi useky).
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
    owners = {section: owner.strip() for section, owner in owners.items()}
    actors = _actors(raw.get("actors", {}), owners, owners.get(default_section, DEFAULT_COORDINATOR))
    port = raw.get("port", 0)
    if isinstance(port, bool) or not isinstance(port, int) or not 0 <= port <= 65535:
        raise ProjectError("'port' musi byt cislo 0..65535")

    base = config_path.parent
    return {
        "path": config_path,
        "title": title.strip(),
        "sections": list(sections),
        "default_section": default_section,
        "owners": owners,
        "actors": actors,
        "port": port,
        "codemap_roots": _named_paths(raw.get("codemap_roots", {}), "codemap_roots", base),
        "document_roots": _named_paths(raw.get("document_roots", {}), "document_roots", base),
        "repository_root": _named_paths({"repository": raw["repository_root"]}, "repository_root", base)["repository"]
        if "repository_root" in raw else None,
        "glossary": _single_path(raw, "glossary", base),
        "features": _single_path(raw, "features", base),
        "screens": _single_path(raw, "screens", base),
        "rules": _single_path(raw, "rules", base),
        "lessons": _single_path(raw, "lessons", base),
        "gui": _gui(raw.get("gui"), sections, base),
        "data_dir": _single_path(raw, "data_dir", base),
        "key_catalogs": _named_paths(raw.get("key_catalogs", {}), "key_catalogs", base),
        "mockups": _mockups(raw.get("mockups", []), sections, base),
        "pages": _pages(raw.get("pages", []), base),
    }
