// @component orchestrator
// @purpose Ziva ukazka design systemu mockupu: barvy s kontrastem WCAG, typografie, rohy, mezery, stiny a komponenty.
// @depends -
// Pouziva window.ColorChips (static/color-chips.js, stejna komponenta; designtokens.py ho vklada pred tento skript).
//
// Bezi jen uvnitr stranky, kterou sklada designtokens.py (sandboxovany iframe, CSP mockupu, bez site).
// Data (motivy, palety, nazvy promennych, tridy komponent, velikosti pisma) jsou v <script id="ds-data">;
// skutecne hodnoty se ctou z getComputedStyle po prepnuti data-theme/data-palette na <html>.
// Ciste funkce (tokenGroup, contrastTarget, componentSamples) jsou exportovane pro testy v Node.

(function (root) {
  const SAMPLE = "Příliš žluťoučký kůň úpěl ďábelské ódy 0123456789";

  // Skupina tokenu podle prefixu: --nm-graphite-950 -> --nm-graphite, --bg-canvas -> --bg.
  function tokenGroup(name) {
    const parts = name.replace(/^--/, "").split("-");
    return "--" + (parts[0] === "nm" && parts.length > 2 ? parts[0] + "-" + parts[1] : parts[0]);
  }

  // Proti cemu merit kontrast tokenu: {kind: "on-bg" | "text-on", against: nazev promenne}.
  // *-text s parem *-bg: text na sve plose; plochy (--bg-*, *-bg): text-primary na plose; jinak proti --bg-canvas.
  function contrastTarget(name, names) {
    if (/-text$/.test(name)) {
      const pair = name.replace(/-text$/, "-bg");
      if (names.includes(pair)) return { kind: "on-bg", against: pair };
    }
    if ((/^--bg-/.test(name) || /-bg$/.test(name)) && name !== "--bg-canvas" && names.includes("--text-primary")) {
      return { kind: "text-on", against: "--text-primary" };
    }
    return { kind: "on-bg", against: "--bg-canvas" };
  }

  // Vzorky komponent jen pro tridy, ktere CSS mockupu opravdu definuje.
  function componentSamples(classes) {
    const has = (name) => classes.includes(name);
    const samples = [];
    if (has("nm-btn")) {
      const variants = classes.filter((c) => c.startsWith("nm-btn-"));
      samples.push({ group: "Tlačítka", items: [{ tag: "button", cls: "nm-btn", text: "nm-btn" }]
        .concat(variants.map((v) => ({ tag: "button", cls: "nm-btn " + v, text: v === "nm-btn-icon" ? "★" : v }))) });
    }
    if (has("nm-pill")) {
      const variants = classes.filter((c) => c.startsWith("nm-pill-"));
      samples.push({ group: "Štítky stavu", items: [{ tag: "span", cls: "nm-pill", text: "nm-pill", dot: has("nm-dot") }]
        .concat(variants.map((v) => ({ tag: "span", cls: "nm-pill " + v, text: v, dot: has("nm-dot") }))) });
    }
    const fields = [];
    if (has("nm-input")) fields.push({ tag: "input", cls: "nm-input", text: "nm-input" });
    if (has("nm-select")) fields.push({ tag: "select", cls: "nm-select", text: "nm-select" });
    if (has("nm-textarea")) fields.push({ tag: "textarea", cls: "nm-textarea", text: "nm-textarea" });
    if (has("nm-segment")) fields.push({ tag: "segment", cls: "nm-segment", text: "nm-segment" });
    if (has("nm-switch")) fields.push({ tag: "switch", cls: "nm-switch", text: "nm-switch" });
    if (fields.length) samples.push({ group: "Pole a přepínače", items: fields });
    const blocks = ["nm-card", "nm-card-subtle", "nm-kicker", "nm-mono"].filter(has)
      .map((c) => ({ tag: "div", cls: c, text: c }));
    if (blocks.length) samples.push({ group: "Karty a text", items: blocks });
    return samples;
  }

  function node(tag, cls, text) {
    const item = document.createElement(tag);
    if (cls) item.className = cls;
    if (text !== undefined) item.textContent = text;
    return item;
  }

  // Skutecna barva tokenu (var() i rgba s promennou) pres vypocteny styl pomocneho prvku.
  function resolved(probe, name) {
    probe.style.color = "";
    probe.style.color = "var(" + name + ")";
    return root.ColorChips.parseColor(getComputedStyle(probe).color);
  }

  function swatch(name, raw, color, ratio, target) {
    const box = node("div", "ds-swatch");
    const chip = node("div", "ds-chip");
    const fill = node("i");
    fill.style.background = "var(" + name + ")";
    chip.append(fill);
    const meta = node("div", "ds-meta");
    meta.append(node("b", "", name), node("span", "", root.ColorChips.toHex(color) + (raw.startsWith("#") ? "" : " · " + raw)));
    const label = (target.kind === "text-on" ? "text " : "vs ") + target.against.replace(/^--/, "");
    const badge = node("span", "ds-ratio " + root.ColorChips.ratioClass(ratio), ratio.toFixed(2) + ":1");
    badge.title = "Kontrast WCAG: " + label;
    meta.append(node("br"), badge, node("span", "", " " + label));
    box.append(chip, meta);
    return box;
  }

  function colorsSection(data, style, probe) {
    const section = node("section");
    section.append(node("h2", "", "Barvy"));
    const names = data.variables.filter((n) => CSS.supports("color", style.getPropertyValue(n).trim()));
    const canvas = resolved(probe, "--bg-canvas") || { r: 0, g: 0, b: 0, a: 1 };
    section.append(node("div", "ds-source", "Kontrast WCAG proti --bg-canvas (" + root.ColorChips.toHex(canvas) +
      "); plochy: text-primary na ploše; *-text: text na své ploše *-bg. ≥ 4,5 zelená, ≥ 3 žlutá, jinak červená."));
    let current = "";
    let grid = null;
    for (const name of names) {
      const color = resolved(probe, name);
      if (!color) continue;
      const group = tokenGroup(name);
      if (group !== current) {
        current = group;
        section.append(node("div", "ds-group", group + "-*"));
        grid = node("div", "ds-swatches");
        section.append(grid);
      }
      const target = contrastTarget(name, names);
      const other = resolved(probe, target.against) || canvas;
      const flat = (c) => (c.a < 1 ? root.ColorChips.composite(c, canvas) : c);
      const ratio = target.kind === "text-on"
        ? root.ColorChips.contrastRatio(other, flat(color))
        : root.ColorChips.contrastRatio(color, flat(other));
      grid.append(swatch(name, style.getPropertyValue(name).trim(), color, ratio, target));
    }
    if (!names.length) section.append(node("div", "ds-empty", "CSS nedefinuje žádné barevné tokeny."));
    return section;
  }

  function typographySection(data) {
    const section = node("section");
    section.append(node("h2", "", "Typografie"));
    for (const key of ["sans", "display", "mono"]) {
      const name = "--nm-font-" + key;
      if (!data.variables.includes(name)) continue;
      const box = node("div", "ds-font");
      box.append(node("div", "ds-source", name + ": " + (data.fonts[key] || "")));
      const sample = node("div", "ds-sample", SAMPLE);
      sample.style.fontFamily = "var(" + name + ")";
      box.append(sample);
      section.append(box);
    }
    if (data.font_sizes.length) {
      section.append(node("div", "ds-group", "Stupnice velikostí (font-size v CSS mockupu)"));
      const scale = node("div", "ds-scale");
      for (const size of data.font_sizes) {
        const item = node("span", "", size + " px Aa");
        item.style.fontSize = size + "px";
        scale.append(item);
      }
      section.append(scale);
    }
    return section;
  }

  function scaleSection(title, names, style, build) {
    const section = node("section");
    section.append(node("h2", "", title));
    const row = node("div", "ds-row");
    for (const name of names) {
      const box = node("div", "ds-box");
      box.append(build(name), node("span", "", name + ": " + style.getPropertyValue(name).trim()));
      row.append(box);
    }
    if (!names.length) row.append(node("div", "ds-empty", "Žádné tokeny."));
    section.append(row);
    return section;
  }

  function sampleNode(item) {
    if (item.tag === "input") { const input = node("input", item.cls); input.placeholder = item.text; return input; }
    if (item.tag === "textarea") { const area = node("textarea", item.cls); area.placeholder = item.text; area.rows = 2; return area; }
    if (item.tag === "select") {
      const select = node("select", item.cls);
      select.append(node("option", "", item.text), node("option", "", "druhá volba"));
      return select;
    }
    if (item.tag === "segment") {
      const segment = node("div", item.cls);
      segment.append(node("button", "active", "Aktivní"), node("button", "", "Další"), node("button", "", "Třetí"));
      return segment;
    }
    if (item.tag === "switch") {
      const wrap = node("span", "ds-row");
      wrap.append(node("span", item.cls), node("span", item.cls + " on"), node("span", "ds-source", "nm-switch / .on"));
      return wrap;
    }
    const element = node(item.tag, item.cls);
    if (item.dot) element.append(node("span", "nm-dot"));
    element.append(item.text);
    if (item.cls.startsWith("nm-card")) element.style.padding = "10px 14px";
    return element;
  }

  function componentsSection(data) {
    const section = node("section");
    section.append(node("h2", "", "Komponenty (třídy CSS mockupu)"));
    const samples = componentSamples(data.components);
    for (const sample of samples) {
      section.append(node("div", "ds-group", sample.group));
      const row = node("div", "ds-row");
      for (const item of sample.items) row.append(sampleNode(item));
      section.append(row);
    }
    if (data.variables.includes("--bubble-out-bg") && data.variables.includes("--bubble-in-bg")) {
      section.append(node("div", "ds-group", "Bubliny zpráv (tokeny --bubble-*; CSS mockupu pro ně nemá třídu)"));
      const row = node("div", "ds-row");
      const incoming = node("div", "ds-bubble", "Příchozí zpráva – --bubble-in-bg");
      incoming.style.background = "var(--bubble-in-bg)";
      incoming.style.color = "var(--bubble-in-text, var(--text-primary))";
      const outgoing = node("div", "ds-bubble", "Odchozí zpráva – --bubble-out-bg");
      outgoing.style.background = "var(--bubble-out-bg)";
      outgoing.style.color = "var(--bubble-out-text, var(--text-primary))";
      outgoing.style.borderColor = "var(--bubble-out-border, var(--border-subtle))";
      row.append(incoming, outgoing);
      section.append(row);
    }
    if (!samples.length) section.append(node("div", "ds-empty", "CSS mockupu nedefinuje třídy komponent nm-*."));
    return section;
  }

  function choiceBar(label, values, current, title, onPick) {
    const wrap = node("span", "ds-row");
    wrap.append(node("label", "", label));
    for (const value of values) {
      const button = node("button", "nm-btn nm-btn-sm", title(value));
      button.type = "button";
      button.setAttribute("aria-pressed", String(value === current));
      button.onclick = () => onPick(value);
      wrap.append(button);
    }
    return wrap;
  }

  function start() {
    const data = JSON.parse(document.getElementById("ds-data").textContent);
    const state = { theme: data.themes[0] || "", palette: "" };
    const html = document.documentElement;
    const host = document.getElementById("ds-root");

    function render() {
      if (state.theme) html.dataset.theme = state.theme; else delete html.dataset.theme;
      if (state.palette) html.dataset.palette = state.palette; else delete html.dataset.palette;
      const style = getComputedStyle(html);
      const probe = node("span");
      document.body.append(probe);
      const head = node("header");
      head.append(node("h1", "", "Design systém"), node("div", "ds-source", data.source));
      const bar = node("div", "ds-bar");
      const themeNames = { dark: "tmavé", light: "světlé" };
      if (data.themes.length) bar.append(choiceBar("Téma", data.themes, state.theme, (v) => themeNames[v] || v, (v) => { state.theme = v; render(); }));
      bar.append(choiceBar("Paleta", [""].concat(data.palettes), state.palette, (v) => v || "výchozí", (v) => { state.palette = v; render(); }));
      const by = (pattern) => data.variables.filter((n) => pattern.test(n));
      host.replaceChildren(head, bar,
        colorsSection(data, style, probe),
        typographySection(data),
        scaleSection("Rohy", by(/radius/), style, (n) => { const b = node("div", "ds-radius"); b.style.borderRadius = "var(" + n + ")"; return b; }),
        scaleSection("Mezery", by(/space/), style, (n) => { const b = node("div", "ds-space"); b.style.width = "var(" + n + ")"; return b; }),
        scaleSection("Stíny", by(/shadow/), style, (n) => { const b = node("div", "ds-shadow"); b.style.boxShadow = "var(" + n + ")"; return b; }),
        componentsSection(data));
      probe.remove();
    }
    render();
  }

  const api = { tokenGroup, contrastTarget, componentSamples };
  if (typeof module !== "undefined" && module.exports) module.exports = api;
  else {
    root.DesignShowcase = api;
    if (document.getElementById("ds-data")) start();
  }
})(typeof window !== "undefined" ? window : globalThis);
