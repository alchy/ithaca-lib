"""Ukazka design systemu z design-tokens.css zavazneho mockupu (zalozka GUI design).

Vstup je kopie mockupu v datove slozce (<data-dir>/mockups/<varianta>/design-tokens.css);
original ani kopie se nemeni. Server z CSS vycte:
- motivy a palety ze selektoru [data-theme="..."] a [data-palette="..."],
- nazvy vlastnich promennych (--nazev: hodnota) v poradi vyskytu,
- tridy komponent .nm-* a velikosti pisma (font-size: Npx) pouzite v CSS,
- font-stacky --nm-font-sans/display/mono z :root (pro dokumenty zalozky GUI design).
Stranka ukazky (build_page) vlozi CSS a skripty static/color-chips.js a static/design-showcase.js
primo do HTML; servuje se se stejnou CSP jako mockupy (bez site, sandbox allow-scripts),
barvy, kontrast a vzorky komponent pocita skript v prohlizeci z getComputedStyle.

@component orchestrator
@purpose Rozbor design-tokens.css zavazneho mockupu a stranka zive ukazky design systemu.
@depends -
"""

import html
import json
import re
from pathlib import Path

HERE = Path(__file__).resolve().parent
TOKENS_FILE = "design-tokens.css"
MAX_CSS = 2 * 1024 * 1024
SCRIPTS = ("color-chips.js", "design-showcase.js")
FONT_TOKENS = ("sans", "display", "mono")

COMMENT = re.compile(r"/\*.*?\*/", re.S)
THEME = re.compile(r'\[data-theme="([A-Za-z0-9_-]+)"\]')
PALETTE = re.compile(r'\[data-palette="([A-Za-z0-9_-]+)"\]')
VARIABLE = re.compile(r"(--[A-Za-z0-9_-]+)\s*:\s*([^;{}]*);")
COMPONENT = re.compile(r"\.(nm-[A-Za-z0-9_-]+)")
FONT_SIZE = re.compile(r"font-size\s*:\s*(\d+(?:\.\d+)?)px")
ROOT_BLOCK = re.compile(r"(?:^|})\s*:root\s*{([^}]*)}", re.S)


class TokensError(Exception):
    pass


def unique(items):
    seen = []
    for item in items:
        if item not in seen:
            seen.append(item)
    return seen


def read_css(path):
    """Text design-tokens.css; TokensError kdyz chybi, je prilis velky nebo nejde precist."""
    path = Path(path)
    if not path.is_file():
        raise TokensError(f"{path}: soubor neexistuje")
    try:
        if path.stat().st_size > MAX_CSS:
            raise TokensError(f"{path}: soubor je prilis velky")
        return path.read_text(encoding="utf-8", errors="replace")
    except OSError as exc:
        raise TokensError(f"{path}: nelze precist: {exc}") from exc


def parse(css):
    """Prehled tokenu: motivy, palety, promenne, tridy komponent, velikosti pisma a font-stacky."""
    text = COMMENT.sub("", css)
    fonts = {}
    for block in ROOT_BLOCK.findall(text):
        for name, value in VARIABLE.findall(block):
            key = name[len("--nm-font-"):] if name.startswith("--nm-font-") else ""
            if key in FONT_TOKENS and key not in fonts:
                fonts[key] = " ".join(value.split())
    return {
        "themes": unique(THEME.findall(text)),
        "palettes": unique(PALETTE.findall(text)),
        "variables": unique(name for name, _ in VARIABLE.findall(text)),
        "components": unique(COMPONENT.findall(text)),
        "font_sizes": sorted({float(size) for size in FONT_SIZE.findall(text)}),
        "fonts": fonts,
    }


def safe_inline(text, tag):
    # Vlozeny text nesmi ukoncit svuj element (</style> ani </script>).
    return re.sub("</(" + tag + ")", r"<\\/\1", text, flags=re.I)


def build_page(css, title, source):
    """Samostatna HTML stranka ukazky (CSS a skripty vlozene; data tokenu jako JSON)."""
    info = parse(css)
    info["source"] = source
    scripts = "\n".join(safe_inline((HERE / "static" / name).read_text(encoding="utf-8"), "script") for name in SCRIPTS)
    data = safe_inline(json.dumps(info, ensure_ascii=False), "script")
    return f"""<!doctype html>
<html lang="cs" data-theme="{html.escape(info['themes'][0] if info['themes'] else 'dark')}">
<head>
<meta charset="utf-8">
<title>Design systém – {html.escape(title)}</title>
<style>
{safe_inline(css, "style")}
</style>
<style>
body {{ margin: 0; padding: 16px 20px 32px; background: var(--bg-canvas); color: var(--text-primary); font-family: var(--nm-font-sans); }}
h1 {{ font: 600 18px var(--nm-font-display); margin: 0 0 4px; }}
h2 {{ font: 600 14px var(--nm-font-display); margin: 22px 0 8px; color: var(--text-secondary); text-transform: uppercase; letter-spacing: .06em; }}
.ds-source {{ font: 12px var(--nm-font-mono); color: var(--text-muted); }}
.ds-bar {{ position: sticky; top: 0; z-index: 2; display: flex; flex-wrap: wrap; gap: 6px 14px; align-items: center; padding: 8px 0; background: var(--bg-canvas); border-bottom: 1px solid var(--border-subtle); }}
.ds-bar label {{ font-size: 12px; color: var(--text-secondary); }}
.ds-bar button {{ cursor: pointer; }}
.ds-bar button[aria-pressed="true"] {{ border-color: var(--accent); color: var(--accent); }}
.ds-group {{ margin: 10px 0 4px; font: 12px var(--nm-font-mono); color: var(--text-muted); }}
.ds-swatches {{ display: grid; grid-template-columns: repeat(auto-fill, minmax(190px, 1fr)); gap: 8px; }}
.ds-swatch {{ display: flex; gap: 8px; align-items: center; padding: 6px; border: 1px solid var(--border-subtle); border-radius: var(--nm-radius-sm); background: var(--bg-surface); min-width: 0; }}
.ds-chip {{ flex: 0 0 34px; height: 34px; border-radius: var(--nm-radius-xs); border: 1px solid var(--border-strong); background-image: linear-gradient(45deg, #888 25%, transparent 25%, transparent 75%, #888 75%), linear-gradient(45deg, #888 25%, transparent 25%, transparent 75%, #888 75%); background-size: 8px 8px; background-position: 0 0, 4px 4px; position: relative; }}
.ds-chip i {{ position: absolute; inset: 0; border-radius: inherit; }}
.ds-meta {{ min-width: 0; font: 11px var(--nm-font-mono); line-height: 1.35; }}
.ds-meta b {{ display: block; font-weight: 600; color: var(--text-primary); overflow: hidden; text-overflow: ellipsis; white-space: nowrap; }}
.ds-meta span {{ color: var(--text-secondary); }}
.ds-meta .ds-ratio {{ display: inline-block; margin-top: 2px; padding: 0 5px; border-radius: 4px; font-weight: 600; color: #111; }}
.ds-ratio.good {{ background: #4ade80; }} .ds-ratio.fair {{ background: #facc15; }} .ds-ratio.poor {{ background: #f87171; }}
.ds-row {{ display: flex; flex-wrap: wrap; gap: 10px; align-items: center; margin: 6px 0; }}
.ds-font {{ margin: 8px 0; padding: 8px 10px; border: 1px solid var(--border-subtle); border-radius: var(--nm-radius-sm); background: var(--bg-surface); }}
.ds-font .ds-sample {{ font-size: 20px; margin: 4px 0; }}
.ds-scale {{ display: flex; gap: 6px 16px; flex-wrap: wrap; align-items: baseline; }}
.ds-box {{ display: flex; flex-direction: column; align-items: center; gap: 4px; font: 11px var(--nm-font-mono); color: var(--text-secondary); }}
.ds-radius {{ width: 56px; height: 40px; background: var(--accent-soft); border: 1px solid var(--accent); }}
.ds-space {{ height: 12px; background: var(--accent); border-radius: 2px; }}
.ds-shadow {{ width: 96px; height: 56px; background: var(--bg-surface); border-radius: var(--nm-radius-md); }}
.ds-bubble {{ max-width: 260px; padding: 8px 12px; border-radius: var(--nm-radius-lg); border: 1px solid var(--border-subtle); font-size: 14px; }}
.ds-empty {{ color: var(--text-muted); font-size: 13px; }}
</style>
</head>
<body>
<div id="ds-root"></div>
<script id="ds-data" type="application/json">{data}</script>
<script>
{scripts}
</script>
</body>
</html>
"""
