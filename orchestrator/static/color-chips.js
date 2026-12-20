// @component orchestrator
// @purpose Barvy v textu: rozpoznani #RRGGBB a rgb(a)(...), kontrast WCAG a vzorky barev v dokumentech.
// @depends -
//
// Pouziva zalozka GUI design (vzorek u kazde barvy v dokumentech) a stranka ukazky design systemu
// (designtokens.py vklada tento soubor do HTML). Ciste funkce jsou exportovane pro testy v Node
// (tests/test_color_chips.js); addChips potrebuje DOM.

(function (root) {
  // #RGB/#RGBA se zamerne nehleda (koliduje s cisly ukolu typu #123); jen 6 nebo 8 hex cislic.
  const PATTERN = /#[0-9A-Fa-f]{8}(?![0-9A-Za-z_])|#[0-9A-Fa-f]{6}(?![0-9A-Za-z_])|rgba?\(\s*[0-9.,%\s/]+\)/g;
  const GOOD = 4.5;
  const FAIR = 3;

  function clamp(value, low, high) { return Math.min(high, Math.max(low, value)); }

  function channel(text) {
    const value = text.trim();
    if (value.endsWith("%")) return clamp(Math.round(parseFloat(value) * 2.55), 0, 255);
    return clamp(Math.round(parseFloat(value)), 0, 255);
  }

  function alpha(text) {
    if (text === undefined) return 1;
    const value = text.trim();
    if (value.endsWith("%")) return clamp(parseFloat(value) / 100, 0, 1);
    return clamp(parseFloat(value), 0, 1);
  }

  // Barva z textu -> {r, g, b, a}; null kdyz nejde o podporovany zapis.
  function parseColor(text) {
    const value = String(text || "").trim();
    let match = /^#([0-9a-f]{6})([0-9a-f]{2})?$/i.exec(value);
    if (match) {
      const number = parseInt(match[1], 16);
      return { r: number >> 16, g: (number >> 8) & 255, b: number & 255, a: match[2] ? parseInt(match[2], 16) / 255 : 1 };
    }
    match = /^#([0-9a-f]{3})$/i.exec(value);
    if (match) {
      const [r, g, b] = match[1].split("").map((c) => parseInt(c + c, 16));
      return { r, g, b, a: 1 };
    }
    match = /^rgba?\(([^)]*)\)$/i.exec(value);
    if (!match) return null;
    const parts = match[1].includes(",") ? match[1].split(",") : match[1].replace("/", " / ").split(/\s+/).filter((p) => p && p !== "/");
    if (parts.length < 3 || parts.length > 4) return null;
    if (parts.some((p) => !/^\s*[0-9.]+%?\s*$/.test(p))) return null;
    return { r: channel(parts[0]), g: channel(parts[1]), b: channel(parts[2]), a: alpha(parts[3]) };
  }

  // Pruhledna barva slozena na nepruhledne pozadi.
  function composite(color, background) {
    const a = color.a;
    return {
      r: Math.round(color.r * a + background.r * (1 - a)),
      g: Math.round(color.g * a + background.g * (1 - a)),
      b: Math.round(color.b * a + background.b * (1 - a)),
      a: 1,
    };
  }

  function luminance(color) {
    const [r, g, b] = [color.r, color.g, color.b].map((v) => {
      const s = v / 255;
      return s <= 0.03928 ? s / 12.92 : Math.pow((s + 0.055) / 1.055, 2.4);
    });
    return 0.2126 * r + 0.7152 * g + 0.0722 * b;
  }

  // Kontrast WCAG 2.x (1..21); popredi s pruhlednosti se nejdriv slozi na pozadi.
  function contrastRatio(foreground, background) {
    const fg = foreground.a < 1 ? composite(foreground, background) : foreground;
    const high = Math.max(luminance(fg), luminance(background));
    const low = Math.min(luminance(fg), luminance(background));
    return (high + 0.05) / (low + 0.05);
  }

  // >= 4,5 = good (zelena), >= 3 = fair (zluta), jinak poor (cervena).
  function ratioClass(ratio) {
    if (ratio >= GOOD) return "good";
    if (ratio >= FAIR) return "fair";
    return "poor";
  }

  function toHex(color) {
    const hex = [color.r, color.g, color.b].map((v) => v.toString(16).padStart(2, "0")).join("").toUpperCase();
    return "#" + hex + (color.a < 1 ? Math.round(color.a * 255).toString(16).padStart(2, "0").toUpperCase() : "");
  }

  // Vyskyty barev v textu: [{index, value}] jen pro platne zapisy.
  function findColors(text) {
    const found = [];
    for (const match of String(text).matchAll(PATTERN)) {
      if (parseColor(match[0])) found.push({ index: match.index, value: match[0] });
    }
    return found;
  }

  // Ke kazde barve v textovych uzlech kontejneru prida ctvereck se vzorkem (span.color-chip).
  function addChips(container) {
    const doc = container.ownerDocument;
    const walker = doc.createTreeWalker(container, 4 /* NodeFilter.SHOW_TEXT */);
    const nodes = [];
    while (walker.nextNode()) nodes.push(walker.currentNode);
    let count = 0;
    for (const node of nodes) {
      const found = findColors(node.nodeValue);
      if (!found.length) continue;
      const fragment = doc.createDocumentFragment();
      let position = 0;
      for (const item of found) {
        fragment.append(node.nodeValue.slice(position, item.index));
        const chip = doc.createElement("span");
        chip.className = "color-chip";
        chip.title = item.value;
        chip.setAttribute("aria-hidden", "true");
        chip.style.setProperty("--chip", item.value);
        fragment.append(chip, item.value);
        position = item.index + item.value.length;
        count += 1;
      }
      fragment.append(node.nodeValue.slice(position));
      node.parentNode.replaceChild(fragment, node);
    }
    return count;
  }

  const api = { parseColor, composite, luminance, contrastRatio, ratioClass, toHex, findColors, addChips, GOOD, FAIR };
  if (typeof module !== "undefined" && module.exports) module.exports = api;
  else root.ColorChips = api;
})(typeof window !== "undefined" ? window : globalThis);
