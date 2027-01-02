// @component orchestrator
// @purpose Zalozka Stromy: skladba (vrstva, modul, soubor, typ, funkce) a zavislosti modulu jako node-link strom.
// @depends -
//
// Data sklada server (GET /api/trees). Tady je jen rozlozeni, sbalovani a vykresleni do SVG.
// Barva uzlu je stav: v kodu, navrzeno, v kodu navic; prazdny krouzek = bez popisu.
// Ciste funkce jsou exportovane pro jednotkove testy v Node (tests/test_trees.js).

(function (root) {
  const CHAR = 7.3;
  const SMALL_CHAR = 6.4;
  const ROW = 22;
  const PURPOSE_LIMIT = 70;
  const LEAVES = ["method", "function", "field", "class", "struct", "union", "interface", "key", "route", "command"];
  const VIEWS = { contain: "tree", data: "data_tree", api: "interface_tree" };
  const STATE_WORDS = { built: "v kódu", planned: "navrženo", extra: "v kódu navíc" };

  function short(text) {
    const sentence = text.split(/\.\s/)[0].replace(/\.$/, "");
    return sentence.length <= PURPOSE_LIMIT ? sentence : sentence.slice(0, PURPOSE_LIMIT - 1) + "…";
  }

  function described(node) {
    return Boolean(node.purpose) || !LEAVES.includes(node.kind);
  }

  // Uzavrene uzly po nacteni: otevreny je jen projekt a vrstvy.
  function defaultOpen(tree) {
    return new Set([tree.key, ...tree.children.map((c) => c.key)]);
  }

  function allKeys(node, keys = new Set()) {
    if (node.children.length) keys.add(node.key);
    for (const child of node.children) allKeys(child, keys);
    return keys;
  }

  // Jen moduly daneho useku; prazdne vrstvy zmizi.
  function filterSection(tree, modules, section) {
    if (!section) return tree;
    const wanted = new Set(modules.filter((m) => m.section === section).map((m) => "m:" + m.id));
    const layers = tree.children
      .map((layer) => layer.kind === "catalog" ? layer
        : Object.assign({}, layer, { children: layer.children.filter((m) => wanted.has(m.key)) }))
      .filter((layer) => layer.children.length);
    return Object.assign({}, tree, { children: layers });
  }

  // Strom zavislosti: modul -> co potrebuje (reverse: kdo ho pouziva). Modul se smi opakovat, kruh se neprochazi.
  function dependencyTree(modules, focus, reverse, title) {
    const byId = new Map(modules.map((m) => [m.id, m]));
    function build(id, edgeState, path, key) {
      const module = byId.get(id);
      const node = {
        key, label: id, kind: "module", module: module ? id : "", children: [],
        state: edgeState || (module ? module.state : "built"),
        purpose: module ? module.purpose : "externí závislost",
      };
      if (!module) return node;
      if (path.includes(id)) {
        node.label = id + " ↻";
        node.purpose = "kruh: modul už je výš";
        return node;
      }
      for (const edge of reverse ? module.used_by : module.depends_on) {
        node.children.push(build(edge.id, edge.state, path.concat(id), key + "/" + edge.id));
      }
      return node;
    }
    if (focus && byId.has(focus)) return build(focus, "", [], "d:" + focus);
    return {
      key: "d:", label: title, kind: "project", state: "built", purpose: "",
      children: modules.map((m) => build(m.id, "", [], "d:" + m.id)),
    };
  }

  function note(node, open) {
    const parts = [];
    if (node.children.length && !open.has(node.key)) parts.push("(" + node.children.length + ")");
    if (node.purpose) parts.push(short(node.purpose));
    return parts.join(" ");
  }

  function width(item) {
    return item.node.label.length * CHAR + (item.note ? item.note.length * SMALL_CHAR + 10 : 0);
  }

  // Rozlozeni viditelne casti: list ma vlastni radek, rodic stoji uprostred svych deti.
  function layout(tree, open) {
    const items = [];
    const links = [];
    let rows = 0;
    function place(node, depth) {
      const item = { node, depth, open: open.has(node.key), note: note(node, open), row: 0, x: 0 };
      items.push(item);
      const children = item.open ? node.children.map((child) => place(child, depth + 1)) : [];
      if (children.length) item.row = (children[0].row + children[children.length - 1].row) / 2;
      else item.row = rows++;
      for (const child of children) links.push([item, child]);
      return item;
    }
    place(tree, 0);
    const columns = [];
    for (const [parent] of links) columns[parent.depth] = Math.max(columns[parent.depth] || 0, width(parent));
    const starts = [16];
    for (let depth = 0; depth < columns.length; depth++) starts.push(starts[depth] + columns[depth] + 56);
    let total = 0;
    for (const item of items) {
      item.x = starts[item.depth];
      total = Math.max(total, item.x + width(item) + 30);
    }
    return { items, links, width: Math.ceil(total), height: rows * ROW + 16 };
  }

  // ------------------------------------------------------------------ DOM

  const view = { data: null, kind: "contain", open: null, focus: "", reverse: false, selected: null };

  function svg(tag, attrs, text) {
    const node = document.createElementNS("http://www.w3.org/2000/svg", tag);
    for (const [name, value] of Object.entries(attrs)) node.setAttribute(name, value);
    if (text !== undefined) node.textContent = text;
    return node;
  }

  function currentTree() {
    if (view.kind === "deps") return dependencyTree(view.data.modules, view.focus, view.reverse, view.data.tree.label);
    return filterSection(view.data[VIEWS[view.kind]], view.data.modules, state.section);
  }

  function draw() {
    const holder = document.getElementById("tree-canvas");
    const plan = layout(currentTree(), view.open);
    const picture = svg("svg", { width: plan.width, height: plan.height, class: "tree-svg" });
    const y = (item) => item.row * ROW + 16;
    for (const [parent, child] of plan.links) {
      const from = parent.x + 14 + width(parent);
      const middle = (from + child.x) / 2;
      picture.append(svg("path", {
        class: "tree-link",
        d: `M${from},${y(parent)} C${middle},${y(parent)} ${middle},${y(child)} ${child.x - 8},${y(child)}`,
      }));
    }
    for (const item of plan.items) {
      const node = item.node;
      const group = svg("g", { class: "tree-node tree-" + node.state + (view.selected === node.key ? " selected" : "") });
      const dot = svg("circle", { cx: item.x, cy: y(item), r: 5, class: described(node) ? "full" : "hollow" });
      const label = svg("text", { x: item.x + 10, y: y(item) + 4 });
      label.append(svg("tspan", {}, node.label));
      if (item.note) label.append(svg("tspan", { dx: 10, class: "tree-note" }, item.note));
      const toggle = () => {
        if (!node.children.length) return select(node);
        if (view.open.has(node.key)) view.open.delete(node.key);
        else view.open.add(node.key);
        draw();
      };
      dot.addEventListener("click", toggle);
      label.addEventListener("click", () => select(node));
      group.append(dot, label);
      picture.append(group);
    }
    holder.replaceChildren(picture);
  }

  function select(node) {
    view.selected = node.key;
    draw();
    const box = document.getElementById("tree-detail");
    box.replaceChildren();
    box.hidden = false;
    const head = el("div", "head");
    head.append(el("span", "title", node.label), el("span", "tag", node.kind), el("span", "tag tree-tag-" + node.state, STATE_WORDS[node.state]));
    box.append(head);
    if (node.signature) box.append(el("pre", "tree-signature", node.signature));
    box.append(el("div", "text", node.purpose || "Bez popisu."));
    if (node.design_purpose) box.append(el("div", "source", "V návrhu: " + node.design_purpose));
    if (node.file) box.append(el("div", "source", node.file));
    const moduleId = node.module || moduleOf(node.key);
    if (moduleId) box.append(feedbackForm(moduleId, node));
  }

  // Klic uzlu skladby zacina "m:<modul>/"; id modulu muze samo obsahovat lomitko.
  function moduleOf(key) {
    const found = view.data.modules
      .filter((m) => key === "m:" + m.id || key.startsWith("m:" + m.id + "/"))
      .sort((a, b) => b.id.length - a.id.length)[0];
    return found ? found.id : "";
  }

  function feedbackForm(moduleId, node) {
    const form = el("div", "actions");
    const input = document.createElement("input");
    input.type = "text";
    input.placeholder = "Připomínka k uzlu";
    const button = el("button", "primary", "Poslat");
    button.type = "button";
    button.onclick = async () => {
      if (!input.value.trim()) return;
      const module = view.data.modules.find((m) => m.id === moduleId);
      button.disabled = true;
      try {
        await api("POST", "feedback", {
          section: (module && module.section) || state.meta.project.default_section,
          target_kind: "module", target: moduleId, title: "Strom: " + node.label,
          text: input.value.trim() + (node.signature ? "\n\n" + node.signature : ""),
        });
        input.value = "";
        form.append(el("span", "hint", "Uloženo do zpětné vazby."));
      } catch (error) {
        form.append(el("span", "hint", "Neuloženo: " + error.message));
      }
      button.disabled = false;
    };
    form.append(input, button);
    return form;
  }

  function toolButton(label, active, action) {
    const button = el("button", active ? "primary" : "", label);
    button.type = "button";
    button.onclick = action;
    return button;
  }

  function reset(kind) {
    view.kind = kind;
    view.selected = null;
    view.open = kind === "deps" ? new Set([currentTree().key]) : defaultOpen(view.data[VIEWS[kind]]);
    show();
  }

  function show() {
    const content = document.getElementById("content");
    content.replaceChildren();
    const data = view.data;
    for (const [source, message] of Object.entries(data.errors)) content.append(el("div", "tag s-error", source + ": " + message));

    const guide = document.createElement("details");
    guide.append(el("summary", "", "Jak se stromy pracovat (pro agenty i pro tebe)"));
    const text = el("div", "card");
    renderMarkdown(data.guide, text);
    guide.append(text);
    content.append(guide);
    if (!data.modules.length) {
      content.append(el("div", "empty", "Žádná architektura. Napiš návrh do docs/architecture/design/ a spusť run.sh import."));
      return;
    }

    const bar = el("div", "codemap-bar");
    bar.append(toolButton("Skladba", view.kind === "contain", () => reset("contain")),
      toolButton("Data", view.kind === "data", () => reset("data")),
      toolButton("Rozhraní ven", view.kind === "api", () => reset("api")),
      toolButton("Závislosti", view.kind === "deps", () => reset("deps")));
    const select_ = document.createElement("select");
    if (view.kind !== "deps") {
      fillSelect(select_, state.meta.sections, state.section, "všechny úseky");
      select_.onchange = () => { state.section = select_.value; draw(); };
      bar.append(select_,
        toolButton("Rozbalit vše", false, () => { view.open = allKeys(currentTree()); draw(); }),
        toolButton("Sbalit", false, () => { view.open = defaultOpen(data[VIEWS[view.kind]]); draw(); }));
    } else {
      fillSelect(select_, data.modules.map((m) => m.id), view.focus, "všechny moduly");
      select_.onchange = () => { view.focus = select_.value; reset("deps"); };
      bar.append(select_, toolButton(view.reverse ? "kdo ho používá" : "co potřebuje", false,
        () => { view.reverse = !view.reverse; reset("deps"); }));
    }
    content.append(bar);

    const legend = el("div", "tree-legend");
    for (const [key, word] of Object.entries(STATE_WORDS)) legend.append(el("span", "tree-key tree-" + key, word));
    legend.append(el("span", "tree-key tree-hollow", "bez popisu"),
      el("span", "hint", "Klik na kolečko rozbalí, klik na jméno ukáže popis."));
    content.append(legend);
    const detail = el("div", "card");
    detail.id = "tree-detail";
    detail.hidden = true;
    const canvas = el("div", "tree-canvas");
    canvas.id = "tree-canvas";
    content.append(detail, canvas);
    if (view.kind === "api" && !data.interface_tree.children.length) {
      content.append(el("div", "empty", "Žádné rozhraní ven. Označ ho v komentáři: @route GET /cesta - popis, @command jmeno - popis."));
    }
    draw();
  }

  async function render() {
    view.data = await api("GET", "trees");
    view.selected = null;
    if (!view.open) view.open = defaultOpen(view.data[VIEWS[view.kind] || "tree"]);
    show();
  }

  const exported = { short, described, defaultOpen, allKeys, filterSection, dependencyTree, layout, render };
  if (typeof module !== "undefined" && module.exports) module.exports = exported;
  else root.Trees = exported;
})(typeof window !== "undefined" ? window : globalThis);
