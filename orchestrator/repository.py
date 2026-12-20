"""Struktura repozitare: zamer (repo_tree z architektury) proti skutecnemu stavu pracovniho stromu.

Sken bezi na pozadani (kazdy dotaz na /api/repository), nic se nesleduje v realnem case.
Ignoruje .git, build adresare, cache a datovou slozku webu.

@component orchestrator
@purpose Sken adresaru repozitare a porovnani se zamyslenou strukturou.
@depends -
"""

import os
from pathlib import Path

MAX_DEPTH = 4  # hloubka vypisu; pocty souboru se pocitaji z celeho podstromu
MAX_FILES = 200000
IGNORED_NAMES = {".git", "node_modules", "__pycache__", ".venv", ".gradle", ".build", ".idea", ".vscode",
                 "DerivedData", ".cache", ".pytest_cache"}
IGNORED_PREFIXES = ("build", "cmake-build")
LANGUAGES = {
    ".cpp": "C++", ".cc": "C++", ".cxx": "C++", ".h": "C/C++ hlavičky", ".hpp": "C/C++ hlavičky", ".c": "C",
    ".py": "Python", ".kt": "Kotlin", ".kts": "Gradle", ".java": "Java", ".swift": "Swift", ".m": "Objective-C",
    ".mm": "Objective-C++", ".js": "JavaScript", ".ts": "TypeScript", ".html": "HTML", ".css": "CSS",
    ".md": "Markdown", ".json": "JSON", ".cmake": "CMake", ".sh": "Shell", ".ps1": "PowerShell",
    ".toml": "TOML", ".yml": "YAML", ".yaml": "YAML", ".svg": "SVG", ".cddl": "CDDL", ".xml": "XML",
}
NAMED_LANGUAGES = {"CMakeLists.txt": "CMake", "Package.swift": "Swift", "Containerfile": "Container",
                   "Dockerfile": "Container"}


def is_ignored(name):
    return name in IGNORED_NAMES or name.startswith(IGNORED_PREFIXES)


def language_of(name):
    if name in NAMED_LANGUAGES:
        return NAMED_LANGUAGES[name]
    return LANGUAGES.get(Path(name).suffix.lower(), "jiné")


def scan(root, ignored_paths=(), intended=()):
    """Vrati {root, files, directories, errors}; directories = [{path, depth, exists, files,
    languages, purpose, section, module_id, status}].

    status: "ok" = zamysleny a existuje (nebo zamer chybi uplne), "missing" = zamysleny a chybi,
    "unexpected" = existuje a nepokryva ho zadny zamysleny adresar, "inside" = lezi uvnitr zamysleneho.
    """
    root = Path(root).resolve()
    ignored = {Path(p).resolve() for p in ignored_paths}
    stats, errors, total = {}, [], 0

    def on_error(exc):
        errors.append(f"nelze cist {getattr(exc, 'filename', '?')}: {exc}")

    for folder, dirs, names in os.walk(root, onerror=on_error):
        current = Path(folder)
        dirs[:] = sorted(d for d in dirs if not is_ignored(d) and (current / d).resolve() not in ignored)
        relative = current.relative_to(root).as_posix()
        parts = [] if relative == "." else relative.split("/")
        # Pocty souboru se pricitaji vsem predkum (cely podstrom).
        for depth in range(len(parts) + 1):
            entry = stats.setdefault("/".join(parts[:depth]), {"files": 0, "languages": {}})
            entry["files"] += len(names)
            for name in names:
                language = language_of(name)
                entry["languages"][language] = entry["languages"].get(language, 0) + 1
        total += len(names)
        if total > MAX_FILES:
            errors.append(f"sken zastaven po {MAX_FILES} souborech")
            break

    plan = {item["path"]: item for item in intended}
    paths = {p for p in stats if p and p.count("/") < MAX_DEPTH} | set(plan)
    directories = []
    for path in sorted(paths):
        item = plan.get(path, {})
        exists = path in stats
        if item:
            status = "ok" if exists else "missing"
        elif any(path.startswith(p + "/") for p in plan):
            status = "inside"
        else:
            status = "unexpected" if plan else "ok"
        entry = stats.get(path, {"files": 0, "languages": {}})
        directories.append({
            "path": path,
            "depth": path.count("/"),
            "exists": exists,
            "files": entry["files"],
            "languages": dict(sorted(entry["languages"].items(), key=lambda pair: -pair[1])),
            "purpose": item.get("purpose", ""),
            "section": item.get("section", ""),
            "module_id": item.get("module_id", ""),
            "status": status,
        })
    return {"root": str(root), "files": stats.get("", {"files": 0})["files"], "directories": directories,
            "errors": errors}
