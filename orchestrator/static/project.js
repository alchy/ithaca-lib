// @component orchestrator/gui
// @purpose Zalozky projektu ve webGUI: moduly, nalezy, testy, dokumentace (Markdown) a plachty (SVG).
// @depends -
//
// Nacita se pred app.js a pouziva jeho pomocne funkce ($, el, api, loadMermaid, TABS).
// Server bezi vzdy s konfiguraci projektu (meta.project); applyProject podle ni slozi navigaci.
// Markdown se sklada z DOM uzlu pres textContent: zadne surove HTML, zadne vzdalene zdroje.

"use strict";

const PROJECT_TABS = {
  modules: { label: "Moduly" },
  findings: {
    label: "Nálezy", resource: "findings", title: "title", extraFilter: "status", order: "asc", limit: 1000,
    add: ["code", "section", "module_id", "priority", "status", "title", "location", "text"],
  },
  // Vysledky testu a brany zapisuji jen generatory, proto nemaji formular (add je prazdne).
  "test-results": { label: "Testy", resource: "test-results", title: "target", extraFilter: "status", limit: 1000, add: [] },
  // Brany maji vlastni pohled (semafor); resource jen kvuli filtru useku.
  gates: { label: "Brány", resource: "gates", title: "gate", extraFilter: null, add: [] },
  contracts: {
    label: "Kontrakty", resource: "contracts", title: "title", extraFilter: "status", limit: 1000,
    add: ["section", "module_id", "title", "text"],
  },
  feedback: {
    label: "Zpětná vazba", resource: "feedback", title: "title", extraFilter: "decision", limit: 1000,
    add: ["section", "target_kind", "target", "severity", "title", "text"],
  },
  checks: {
    label: "Invarianty", resource: "checks", title: "title", extraFilter: "status", order: "asc", limit: 1000,
    add: ["section", "module_id", "title", "text"],
  },
  repository: { label: "Struktura repa" },
  library: { label: "Knihovna" },
  documents: { label: "Dokumentace" },
  diagrams: { label: "Plachty" },
  trees: { label: "Stromy" },
  sections: { label: "Úseky" },
  glossary: { label: "Slovníček" },
  features: { label: "Cíle a funkce" },
  mockups: { label: "Mockupy" },
  screens: { label: "Shoda GUI" },
  rules: { label: "Pravidla" },
  notes: { label: "Poznámky" },
  gui: { label: "GUI design", highlight: true },
};

// Globalni navigace projektu; ostatni zalozky jsou uvnitr stranky useku.
const GLOBAL_NAV = ["overview", "rules", "notes", "features", "gui", "sections", "glossary", "trees", "diagrams", "documents", "repository", "library"];
const SECTION_PAGE_TABS = ["modules", "contracts", "findings", "test-results", "gates", "checks", "journal", "backlog", "streams"];
// Usek koordinatora (default_section) ma navic rozhodovani a komunikaci s uzivatelem.
const MAIN_PAGE_TABS = ["streams", "backlog", "feedback", "decisions", "contracts", "findings", "test-results", "gates",
  "journal", "posts", "links", "api-items", "previews", "modules", "checks"];

const PROJECT_LABELS = {
  code: "Kód (např. C-01)", location: "Místo v kódu", evidence: "Důkaz", remaining: "Zbývá",
  source: "Zdroj", run: "Běh (např. baseline 2026-12-20)", target: "Cíl", command: "Příkaz",
  module_id: "Modul (id)", target_kind: "K čemu", severity: "Závažnost", reviewer: "Revizor", decision: "Rozhodnutí",
  progress: "Postup (%)", scope: "Rozsah", gate: "Brána",
};

// Nastavi nazev projektu a slozi zalozky a globalni navigaci podle project.json.
function applyProject(meta) {
  document.title = meta.project.title;
  document.querySelector("header h1").textContent = meta.project.title;
  Object.assign(LABELS, PROJECT_LABELS);
  // Zalozka GUI design jen kdyz je v project.json klic gui.
  state.nav = meta.project.gui ? GLOBAL_NAV : GLOBAL_NAV.filter((key) => key !== "gui");
  // Vlastni stranky (project.json pages) jako globalni zalozky za "Pravidla".
  const pageTabs = (meta.project.pages || []).map((page) => "page-" + page.key);
  for (const page of meta.project.pages || []) PROJECT_TABS["page-" + page.key] = { label: page.label, page: page.key };
  if (pageTabs.length) state.nav = state.nav.flatMap((key) => (key === "rules" ? [key].concat(pageTabs) : [key]));
  // Zalozky z tohoto souboru pred "Mapa kodu" a "Dokumentace API".
  const tail = { codemap: TABS.codemap, docs: TABS.docs };
  delete TABS.codemap;
  delete TABS.docs;
  Object.assign(TABS, PROJECT_TABS, tail);
  // Primy odkaz na globalni zalozku: #tab=gui (napr. pro snimky v jinem prohlizeci).
  const wanted = new URLSearchParams(location.hash.slice(1)).get("tab");
  if (wanted && state.nav.includes(wanted)) state.tab = wanted;
}

// --- Navigace: useky a stranka useku -------------------------------------------

function openGlobal(tab) {
  RefreshLogic.rememberDrafts(document, state);
  state.pageSection = "";
  state.section = "";
  state.tab = tab;
  state.extra = "";
  refresh();
}

function openSection(section, inner) {
  RefreshLogic.rememberDrafts(document, state);
  state.pageSection = section;
  state.section = section;
  state.tab = inner || (section === state.meta.project.default_section ? "streams" : "modules");
  state.extra = "";
  $("add-form").hidden = true;
  refresh();
}

function openModule(id, section) {
  modules.id = id;
  const known = modules.data && modules.data.modules.find((m) => m.id === id);
  openSection((known && known.section) || section || state.pageSection || state.meta.project.default_section, "modules");
}

// Lista stranky useku (nad nastrojovou listou); bez useku skryta.
function renderSectionBar() {
  const bar = $("section-bar");
  if (!state.pageSection) { bar.hidden = true; return; }
  bar.hidden = false;
  bar.replaceChildren();
  const owner = state.meta.project.owners[state.pageSection];
  bar.append(el("span", "section-name", "Úsek " + state.pageSection + (owner ? " · " + owner : "")));
  const main = state.pageSection === state.meta.project.default_section;
  // Mockupy a shoda GUI jen u useku, ktere maji mockup (project.json mockups).
  const extra = (state.meta.project.mockup_sections || []).includes(state.pageSection) ? ["mockups", "screens", "feedback"] : [];
  for (const key of (main ? MAIN_PAGE_TABS : SECTION_PAGE_TABS).concat(extra)) {
    const button = el("button", key === state.tab ? "active" : "", TABS[key].label);
    button.type = "button";
    button.onclick = () => { if (key === "modules") modules.id = ""; openSection(state.pageSection, key); };
    bar.append(button);
  }
}

async function renderSections() {
  const content = $("content");
  content.replaceChildren();
  const [moduleData, findings, journal, backlog] = await Promise.all([
    api("GET", "modules"), api("GET", "findings?limit=1000"), api("GET", "journal?limit=300"), api("GET", "backlog?limit=1000"),
  ]);
  const grid = el("div", "section-grid");
  for (const section of state.meta.sections) {
    const card = el("article", "card module-card");
    const head = el("div", "head");
    head.append(el("span", "title", section));
    const owner = state.meta.project.owners[section];
    if (owner) head.append(el("span", "tag", owner));
    if (section === state.meta.project.default_section) head.append(el("span", "tag s-in_progress", "koordinace"));
    card.append(head);
    const open = findings.filter((f) => f.section === section && ["open", "in_progress", "partial", "regressed"].includes(f.status));
    const last = journal.find((j) => j.section === section);
    // Otevrena prace useku: open, in_progress i handed_over (predane cekaji na prijeti).
    const work = backlog.filter((b) => b.section === section && RefreshLogic.isOpenWork(b.status));
    const handed = work.filter((b) => b.status === "handed_over").length;
    card.append(el("div", "source", moduleData.modules.filter((m) => m.section === section).length + " modulů · " +
      open.length + " otevřených nálezů · " + work.length + " otevřených úkolů a otázek" + (handed ? " (" + handed + " předáno)" : "") +
      " · poslední deník: " + (last ? last.created_at + " " + last.agent : "–")));
    card.onclick = () => { modules.id = ""; openSection(section); };
    if ((state.meta.project.mockup_sections || []).includes(section)) {
      const link = el("a", "", "Mockupy GUI →");
      link.href = "#";
      link.onclick = (event) => { event.preventDefault(); event.stopPropagation(); openSection(section, "mockups"); };
      card.append(link);
    }
    grid.append(card);
  }
  content.append(grid);
}

// --- Karty nalezu a vysledku testu -------------------------------------------

// Stav "duplicate" tlacitko nema: server k nemu vyzaduje replaced_by (cislo nahrazujiciho nalezu).
const FINDING_ACTIONS = [
  ["in_progress", "V práci"], ["fixed", "Opraveno"], ["verified", "Ověřeno"],
  ["regressed", "Regrese"], ["wontfix", "Neopravovat"], ["open", "Znovu otevřít"],
];

// Doplni do karty pole specificka pro projektove zdroje; vraci seznam akci [popis, telo].
// Pripominka k predchozi revizi mockupu (mockups[].previous): stitek ve fronte zpetne vazby.
function previousRevision(row) {
  const target = String(row.target || "");
  return (state.meta.project.mockup_previous || []).find((m) => m.section === row.section && target.startsWith(m.previous + "/" + m.page + "#"));
}

function projectCardDetails(resource, row, card, head) {
  if (resource === "feedback" && previousRevision(row)) {
    const known = previousRevision(row);
    head.insertBefore(el("span", "tag", "předchozí revize (" + known.previous + " → " + known.variant + ")"), head.children[1] || null);
  }
  if (resource === "findings") {
    head.insertBefore(el("span", "tag p-" + row.priority, row.priority), head.children[1] || null);
    head.insertBefore(el("span", "tag code", row.code), head.firstChild);
    if (row.location) card.append(el("code", "location", row.location));
    if (row.evidence) card.append(labeledBlock("Důkaz", row.evidence));
    if (row.remaining) card.append(labeledBlock("Zbývá", row.remaining));
    if (row.source) card.append(el("div", "source", "Zdroj: " + row.source));
    // Duplicitni nalez jde jen znovu otevrit; dalsi prace patri k nalezu, ktery ho nahradil.
    // "Overeno" jen u nalezu, ktery uz ma dukaz: server stav verified bez pole evidence odmitne
    // a web pole pro dukaz nema (dukaz zapisuje revizor klientem).
    return FINDING_ACTIONS.filter(([status]) => status !== row.status && (row.status !== "duplicate" || status === "open")
      && (status !== "verified" || String(row.evidence || "").trim()))
      .map(([status, label]) => [label, { status }]);
  }
  if (resource === "test-results") {
    head.insertBefore(el("span", "tag", row.run), head.children[1] || null);
    if (row.command) card.append(el("code", "location", row.command));
    if (row.metrics) card.append(el("div", "answer", row.metrics));
    if (row.source) card.append(el("div", "source", "Zdroj: " + row.source));
  }
  if (resource === "gates") {
    head.insertBefore(el("span", "tag", row.module_id || "project"), head.children[1] || null);
    card.append(el("div", "source", "Zdroj: " + (row.source || "neuveden")));
  }
  if (resource === "contracts") {
    if (row.module_id) head.insertBefore(el("span", "tag", row.module_id), head.children[1] || null);
    // Zmrazeni a navrat do navrhu schvaluje koordinator (server overi X-Actor).
    return [["Zmrazit", { status: "frozen" }], ["Požádat o změnu", { status: "change_requested" }], ["Zpět do návrhu", { status: "draft" }]]
      .filter(([, body]) => body.status !== row.status);
  }
  if (resource === "feedback") {
    head.insertBefore(el("span", "tag s-" + row.decision, row.decision), head.children[1] || null);
    head.insertBefore(el("span", "tag p-" + row.severity, row.severity), head.children[1] || null);
    if (row.target) head.insertBefore(el("span", "tag", row.target_kind + ": " + row.target), head.children[1] || null);
    if (row.reason) card.append(el("div", "answer", "Důvod: " + row.reason));
    card.append(inputActions(resource, row, "reason", "Důvod rozhodnutí…",
      [["Přijmout", "accepted"], ["Zamítnout", "rejected"], ["Odložit", "deferred"]], "decision"));
  }
  if (resource === "checks") {
    head.insertBefore(el("span", "tag", row.module_id), head.children[1] || null);
    if (row.reviewer) card.append(el("div", "source", "Revizor: " + row.reviewer));
    card.append(inputActions(resource, row, "reviewer", "Jméno revizora…", [["V pořádku", "ok"], ["Selhalo", "fail"], ["Znovu otevřít", "open"]], "status"));
  }
  return [];
}

// Akce s textovym polem (duvod rozhodnuti, jmeno revizora): pole se posle spolu se stavem.
function inputActions(resource, row, field, placeholder, choices, statusField) {
  const holder = el("div", "actions");
  const input = document.createElement("input");
  input.placeholder = placeholder;
  input.value = row[field] || "";
  holder.append(input);
  for (const [label, value] of choices) {
    if (value === row[statusField]) continue;
    const button = el("button", "", label);
    button.type = "button";
    button.onclick = async () => {
      try {
        await api("PATCH", resource + "/" + row.id, { [statusField]: value, [field]: input.value.trim() });
        refresh();
      } catch (error) {
        holder.append(el("span", "tag s-error", error.message));
      }
    };
    holder.append(button);
  }
  return holder;
}

// --- Prehled: monitoring stavu projektu ----------------------------------------

function progressBar(percent) {
  const bar = el("div", "progress");
  const fill = el("div", "progress-fill");
  fill.style.width = Math.max(0, Math.min(100, percent)) + "%";
  bar.append(fill, el("span", "progress-label", percent + " %"));
  return bar;
}

// Vraci radky backlogu, aby je prehled nemusel nacitat znovu (seznam otevrenych ukolu).
async function renderProjectStatus(content) {
  const main = state.meta.project.default_section;
  const [phases, journal, feedback, contracts, backlog] = await Promise.all([
    api("GET", "streams?order=asc&limit=1000&section=" + encodeURIComponent(main)),
    api("GET", "journal?limit=300"),
    api("GET", "feedback?decision=pending&limit=1000"),
    api("GET", "contracts?status=change_requested&limit=1000"),
    api("GET", "backlog?limit=1000"),
  ]);
  const open = backlog.filter((q) => q.kind === "question" && RefreshLogic.isOpenWork(q.status));
  if (open.length) {
    const banner = el("div", "attention", "Otázky na uživatele: " + open.length + " (" + open.filter((q) => q.blocking).length + " blokujících) – viz níže");
    content.append(banner);
  }
  // Predane ukoly cekaji na prijeti (koordinator nebo uzivatel); zustavaji mezi otevrenymi ukoly nize.
  const handed = backlog.filter((b) => b.kind !== "question" && b.status === "handed_over");
  if (handed.length) content.append(el("div", "attention soft", "Čeká na přijetí: " + handed.length + " předaných úkolů – viz Otevřené úkoly níže"));
  if (feedback.length || contracts.length) {
    content.append(el("div", "attention soft", "Čeká na koordinátora: " + feedback.length + " zpětných vazeb, " + contracts.length + " žádostí o změnu kontraktu"));
  }
  phases.sort((a, b) => a.position - b.position || a.id - b.id);
  const total = phases.length ? Math.round(phases.reduce((sum, p) => sum + (p.progress || 0), 0) / phases.length) : 0;
  const last = phases.reduce((latest, p) => (p.updated_at > latest ? p.updated_at : latest), "");
  content.append(el("h2", "", "Stav projektu · celkem " + total + " % · poslední změna " + (last || "–")));
  const featureData = await api("GET", "features");
  const goals = featureSummaryLine(featureData.summary);
  if (goals) content.append(el("div", "goal-line", "Cíle v1.0 (hotové funkce × platformy): " + goals));
  const rulesLine = await rulesBlock();
  if (rulesLine) content.append(rulesLine);
  const table = el("div", "phases");
  for (const phase of phases) {
    const row = el("div", "phase st-" + phase.status);
    row.append(el("span", "phase-title", phase.title), progressBar(phase.progress || 0),
      el("span", "phase-note", phase.text || ""), el("span", "meta", phase.updated_at));
    table.append(row);
  }
  content.append(table);
  // Bezici agenti: posledni zaznam deniku kazdeho agenta je started/progress.
  const latest = new Map();
  for (const entry of journal) if (!latest.has(entry.agent)) latest.set(entry.agent, entry);
  const running = [...latest.values()].filter((e) => ["started", "progress"].includes(e.status));
  content.append(el("h2", "", "Běžící agenti (" + running.length + ")"));
  if (!running.length) content.append(el("div", "empty", "Nikdo nehlásí rozpracovanou práci."));
  for (const entry of running) content.append(renderCard("journal", entry));
  return backlog;
}

function labeledBlock(label, text) {
  const block = el("details", "labeled");
  block.append(el("summary", "", label), el("div", "text", text));
  return block;
}

// --- Markdown: bezpecny prevod na DOM -----------------------------------------

const INLINE_PATTERN = /(`+)([\s\S]*?)\1|\*\*([^*]+?)\*\*|!\[([^\]]*)\]\(([^)]*)\)|\[([^\]]+)\]\(([^)\s]*)[^)]*\)|\*([^*\s][^*]*?)\*/g;

// Inline prvky: kod, tucne, kurziva, odkazy. Obrazky se nenacitaji (jen popisek).
function appendInline(parent, text, context) {
  let last = 0;
  for (const match of text.matchAll(INLINE_PATTERN)) {
    if (match.index > last) parent.append(text.slice(last, match.index));
    last = match.index + match[0].length;
    if (match[1]) parent.append(el("code", "", match[2]));
    else if (match[3] !== undefined) { const strong = el("strong"); appendInline(strong, match[3], context); parent.append(strong); }
    else if (match[5] !== undefined) parent.append(el("span", "md-image", "[obrázek: " + (match[4] || match[5]) + "]"));
    else if (match[6] !== undefined) parent.append(markdownLink(match[6], match[7], context));
    else if (match[8] !== undefined) { const em = el("em"); appendInline(em, match[8], context); parent.append(em); }
  }
  if (last < text.length) parent.append(text.slice(last));
}

// Odkaz: http(s) do nove karty, relativni .md uvnitr prohlizece, ostatni jen jako text.
function markdownLink(label, target, context) {
  if (/^https?:\/\//i.test(target)) {
    const link = el("a", "", label);
    link.href = target;
    link.target = "_blank";
    link.rel = "noopener noreferrer";
    return link;
  }
  const file = target.split("#")[0];
  if (context && context.open && /\.md$/i.test(file) && !/^[a-z]+:/i.test(file)) {
    const link = el("a", "", label);
    link.href = "#";
    link.title = file;
    link.onclick = (event) => { event.preventDefault(); context.open(file); };
    return link;
  }
  const span = el("span", "md-dead-link", label);
  span.title = target;
  return span;
}

const BLOCK_START = /^(#{1,6}\s|```|>|\s*([-*+]|\d+[.)])\s|\|)/;

function renderMarkdown(text, container, context) {
  const lines = text.replace(/\r\n?/g, "\n").split("\n");
  let index = 0;
  while (index < lines.length) {
    const line = lines[index];
    if (!line.trim()) { index += 1; continue; }
    const fence = line.match(/^\s*```\s*([\w-]*)/);
    if (fence) {
      const code = [];
      index += 1;
      while (index < lines.length && !/^\s*```\s*$/.test(lines[index])) { code.push(lines[index]); index += 1; }
      index += 1;
      container.append(codeBlock(code.join("\n"), fence[1]));
      continue;
    }
    const heading = line.match(/^(#{1,6})\s+(.*?)\s*#*\s*$/);
    if (heading) {
      const node = el("h" + heading[1].length, "md-heading");
      appendInline(node, heading[2], context);
      container.append(node);
      index += 1;
      continue;
    }
    if (/^\s*([-*_])(\s*\1){2,}\s*$/.test(line)) { container.append(el("hr")); index += 1; continue; }
    if (line.trim().startsWith("|") && index + 1 < lines.length && /^\s*\|?\s*:?-{2,}/.test(lines[index + 1])) {
      const rows = [];
      while (index < lines.length && lines[index].trim().startsWith("|")) { rows.push(lines[index]); index += 1; }
      container.append(markdownTable(rows, context));
      continue;
    }
    if (line.startsWith(">")) {
      const quoted = [];
      while (index < lines.length && lines[index].startsWith(">")) { quoted.push(lines[index].replace(/^>\s?/, "")); index += 1; }
      const quote = el("blockquote");
      renderMarkdown(quoted.join("\n"), quote, context);
      container.append(quote);
      continue;
    }
    if (/^\s*([-*+]|\d+[.)])\s+/.test(line)) {
      const items = [];
      while (index < lines.length && lines[index].trim()) {
        const item = lines[index].match(/^(\s*)([-*+]|\d+[.)])\s+(.*)$/);
        if (item) items.push({ indent: item[1].length, ordered: /\d/.test(item[2]), text: item[3] });
        else if (items.length) items[items.length - 1].text += " " + lines[index].trim();
        index += 1;
      }
      container.append(markdownList(items, context));
      continue;
    }
    const paragraph = [];
    while (index < lines.length && lines[index].trim() && (!paragraph.length || !BLOCK_START.test(lines[index]))) {
      paragraph.push(lines[index].trim());
      index += 1;
    }
    const node = el("p");
    appendInline(node, paragraph.join(" "), context);
    container.append(node);
  }
}

// Seznam s vnorenim podle odsazeni.
function markdownList(items, context) {
  const root = el(items[0].ordered ? "ol" : "ul");
  const stack = [{ indent: items[0].indent, list: root }];
  for (const item of items) {
    while (stack.length > 1 && item.indent < stack[stack.length - 1].indent) stack.pop();
    let top = stack[stack.length - 1];
    if (item.indent > top.indent && top.list.lastChild) {
      const nested = el(item.ordered ? "ol" : "ul");
      top.list.lastChild.append(nested);
      stack.push({ indent: item.indent, list: nested });
      top = stack[stack.length - 1];
    }
    const entry = el("li");
    appendInline(entry, item.text, context);
    top.list.append(entry);
  }
  return root;
}

function splitRow(row) {
  return row.trim().replace(/^\|/, "").replace(/\|$/, "").split(/(?<!\\)\|/).map((cell) => cell.trim().replace(/\\\|/g, "|"));
}

function markdownTable(rows, context) {
  const table = el("table", "md-table");
  const head = el("tr");
  for (const cell of splitRow(rows[0])) { const th = el("th"); appendInline(th, cell, context); head.append(th); }
  table.append(head);
  for (const row of rows.slice(2)) {
    const tr = el("tr");
    for (const cell of splitRow(row)) { const td = el("td"); appendInline(td, cell, context); tr.append(td); }
    table.append(tr);
  }
  const wrap = el("div", "md-table-wrap");
  wrap.append(table);
  return wrap;
}

// Blok kodu; Mermaid se vykresli lokalni knihovnou v rezimu strict (velke diagramy az na klik).
function codeBlock(code, language) {
  const pre = el("pre", "md-code");
  pre.append(el("code", "", code));
  if (language !== "mermaid") return pre;
  const holder = el("div", "md-mermaid");
  const draw = async () => {
    try {
      await loadMermaid();
      codemap.counter += 1;
      const result = await window.mermaid.render("md-mermaid-" + codemap.counter, code);
      // Vyjimka z pravidla "zadne innerHTML" jako u mapy kodu: SVG vyrabi Mermaid v rezimu strict.
      holder.innerHTML = result.svg;
    } catch (error) {
      holder.replaceChildren(el("div", "empty", "Diagram nelze vykreslit: " + error.message), pre);
    }
  };
  if (code.length < 20000) draw();
  else {
    const button = el("button", "", "Vykreslit velký diagram (" + Math.round(code.length / 1024) + " kB)");
    button.type = "button";
    button.onclick = draw;
    holder.append(button, pre);
  }
  return holder;
}

// --- Zalozka Moduly: topologie, typy a metody (navrh vs. kod) -------------------

const modules = { data: null, id: "", source: "" };
const SOURCE_LABELS = { design: "návrh", code: "kód" };

function mermaidName(prefix, value) {
  return prefix + "_" + value.replace(/[^A-Za-z0-9_]/g, "_");
}

function mermaidLabel(value) {
  return value.replace(/["<>{}\[\]|]/g, " ");
}

// Graf z dat: moduly ve vrstvach (subgraph), hrany = depends_on. focus = zvyrazneny modul.
// library = [[modul, komponenta, vrstva]]: zavislosti na knihovne carkovane v podgrafu knihovny.
function topologySource(layers, nodes, edges, focus, library) {
  const lines = ["flowchart TB"];
  const libraryNodes = [...new Map((library || []).map(([, component, layer]) => [component, layer])).entries()];
  if (libraryNodes.length) {
    lines.push("  subgraph LIBRARY [\"ithaca-lib\"]");
    for (const [component, layer] of libraryNodes) {
      lines.push("    " + mermaidName("C", component) + "([\"" + mermaidLabel(component + (layer ? " " + layer : "")) + "\"])");
    }
    lines.push("  end");
  }
  for (const layer of layers) {
    const inLayer = nodes.filter((n) => n.layer === layer);
    if (!inLayer.length) continue;
    lines.push("  subgraph " + mermaidName("L", layer) + " [\"" + mermaidLabel(layer) + "\"]");
    for (const node of inLayer) lines.push("    " + mermaidName("M", node.id) + "[\"" + mermaidLabel(node.id) + "\"]");
    lines.push("  end");
  }
  for (const [from, to] of edges) lines.push("  " + mermaidName("M", from) + " --> " + mermaidName("M", to));
  for (const [from, component] of library || []) lines.push("  " + mermaidName("M", from) + " -.-> " + mermaidName("C", component));
  if (focus) lines.push("  style " + mermaidName("M", focus) + " stroke-width:3px");
  return lines.join("\n");
}

async function drawMermaid(holder, source) {
  try {
    await loadMermaid();
    codemap.counter += 1;
    const result = await window.mermaid.render("module-graph-" + codemap.counter, source);
    // Vyjimka z pravidla "zadne innerHTML": SVG vyrabi Mermaid v rezimu strict z ocistenych jmen.
    holder.innerHTML = result.svg;
  } catch (error) {
    const pre = el("pre", "md-code");
    pre.append(el("code", "", source));
    holder.replaceChildren(el("div", "empty", "Graf nelze vykreslit: " + error.message), pre);
  }
}

function methodName(signature) {
  const match = signature.match(/([A-Za-z_~][\w~]*)\s*\(/);
  return match ? match[1] : signature;
}

function sourceBadges(present) {
  const holder = el("span");
  for (const source of present) holder.append(el("span", "tag src-" + source, SOURCE_LABELS[source] || source));
  return holder;
}

function sectionTag(section) {
  const owner = state.meta.project.owners[section];
  return el("span", "tag section", section + (owner ? " · " + owner : ""));
}

// --- Vysledek kontroly (architektura, funkce, slovnicek, obrazovky): cas, git, stav, historie ---

const CHECK_STALE_MS = 24 * 3600 * 1000;

// "2026-12-21T00:31:05Z" -> "2026-12-21 00:31 UTC".
function checkTime(iso) {
  return iso ? iso.slice(0, 16).replace("T", " ") + " UTC" : "čas neznámý";
}

// "<cas>, <vetev> @ <commit>"; bez gitu "bez gitu".
function checkOrigin(check) {
  const where = check.commit ? (check.branch || "odpojený HEAD") + " @ " + check.commit : "bez gitu";
  return checkTime(check.checked_at) + ", " + where;
}

function checkIsStale(check) {
  return Boolean(check.stale) || (Date.now() - Date.parse(check.checked_at) > CHECK_STALE_MS);
}

// Radky vysledku kontroly; varovani mimo kontrolu (extra) se ukazou postaru bez metadat.
function checkBlock(label, check, noun, extra) {
  const block = el("div", "check-block");
  if (check) {
    const suffix = " — " + checkOrigin(check);
    const stale = () => (checkIsStale(check) ? el("span", "tag check-stale", "staré") : "");
    const sourceHint = check.sources.map((s) => s.path + " (" + checkTime(s.mtime) + ")").join("\n");
    const line = (className, text) => {
      const row = el("div", className, text + suffix);
      row.title = "Zdroje:\n" + sourceHint + "\nzjištěno " + checkTime(check.checked_at) + ", ověřeno " + checkTime(check.evaluated_at);
      row.append(" ", stale());
      block.append(row);
    };
    if (check.status === "ok") line("check-ok", "✓ " + label + ": kontrola OK (" + check.count + " " + noun + ")");
    else if (check.status === "error") for (const text of check.warnings) line("check-error", "✗ " + label + ": " + text);
    else for (const text of check.warnings) line("check-warn", "⚠ " + label + ": " + text);
  }
  const known = new Set(check ? check.warnings : []);
  for (const text of extra || []) if (!known.has(text)) block.append(el("div", "source", "⚠ " + text));
  return block;
}

// Kratky seznam poslednich behu kontrol (nacita se az po rozbaleni).
function checkHistory(kinds) {
  const details = el("details", "check-history");
  details.append(el("summary", "", "Historie kontrol"));
  const list = el("div");
  details.append(list);
  details.ontoggle = async () => {
    if (!details.open) return;
    list.replaceChildren(el("div", "hint", "načítám…"));
    const rows = [];
    for (const kind of kinds) rows.push(...(await api("GET", "check-runs?kind=" + encodeURIComponent(kind) + "&limit=10")).runs);
    rows.sort((a, b) => b.checked_at.localeCompare(a.checked_at) || b.id - a.id);
    list.replaceChildren();
    if (!rows.length) { list.append(el("div", "empty", "Zatím žádný běh.")); return; }
    for (const run of rows.slice(0, 10)) {
      const mark = run.status === "ok" ? "✓" : (run.status === "error" ? "✗" : "⚠");
      const text = mark + " " + run.kind + ": " + run.status + " (" + run.count + ", varování " + run.warnings.length + ") — " + checkOrigin(run);
      const row = el("div", "check-" + (run.status === "ok" ? "ok" : (run.status === "error" ? "error" : "warn")), text);
      if (run.warnings.length) row.title = run.warnings.join("\n");
      if (checkIsStale(run)) row.append(" ", el("span", "tag check-stale", "staré"));
      list.append(row);
    }
  };
  return details;
}

async function renderModules() {
  const content = $("content");
  content.replaceChildren();
  modules.data = await api("GET", "modules");
  const data = modules.data;
  const checks = data.checks || {};
  for (const [source, message] of Object.entries(data.errors)) if (!checks[source]) content.append(el("div", "tag s-error", source + ": " + message));
  for (const [source, list] of Object.entries(data.warnings)) if (!checks[source]) for (const text of list) content.append(el("div", "empty", "⚠ " + source + ": " + text));
  for (const [source, check] of Object.entries(checks)) content.append(checkBlock(source, check, "modulů"));
  if (Object.keys(checks).length) content.append(checkHistory(Object.keys(checks).map((source) => "architecture:" + source)));
  if (!data.modules.length) {
    content.append(el("div", "empty", "Žádná architektura. Import: tools/project-web/run.sh architecture <soubor.json> [design|code]"));
    return;
  }
  if (modules.id && data.modules.some((m) => m.id === modules.id)) { await renderModule(content); return; }
  modules.id = "";
  // Filtr useku (mimo stranku useku, kde je usek dany).
  const bar = el("div", "codemap-bar");
  bar.hidden = Boolean(state.pageSection);
  const select = document.createElement("select");
  fillSelect(select, state.meta.sections, state.section, "všechny úseky");
  select.onchange = () => { state.section = select.value; renderModules(); };
  bar.append(el("span", "", "Úsek"), select);
  if (state.section) bar.append(el("span", "hint", "vlastník: " + (state.meta.project.owners[state.section] || "neurčen")));
  content.append(bar);
  const visible = data.modules.filter((m) => !state.section || m.section === state.section);
  const visibleIds = new Set(visible.map((m) => m.id));
  content.append(el("h2", "", "Topologie (" + data.sources.map((s) => SOURCE_LABELS[s] || s).join(" + ") + ")"));
  const graph = el("div", "md-mermaid module-graph");
  content.append(graph);
  const edges = visible.flatMap((m) => m.depends_on.filter((d) => visibleIds.has(d)).map((d) => [m.id, d]));
  if (visible.length) drawMermaid(graph, topologySource(data.layers, visible, edges, ""));
  for (const layer of data.layers) {
    const inLayer = visible.filter((m) => m.layer === layer);
    if (!inLayer.length) continue;
    content.append(el("h2", "", "Vrstva " + layer));
    for (const module of inLayer) {
      const card = el("article", "card module-card");
      const head = el("div", "head");
      head.append(el("span", "title", module.id));
      if (module.language) head.append(el("span", "tag", module.language));
      head.append(module.section ? sectionTag(module.section) : el("span", "tag s-open", "bez úseku"));
      head.append(sourceBadges(Object.keys(module.sources)));
      const counts = Object.entries(module.sources).map(([s, c]) => (SOURCE_LABELS[s] || s) + ": " + c.types + " typů, " + c.methods + " metod");
      head.append(el("span", "meta", counts.join(" · ")));
      card.append(head);
      if (module.responsibility) card.append(el("div", "text", module.responsibility));
      card.onclick = () => { modules.id = module.id; modules.source = ""; renderModules(); };
      content.append(card);
    }
  }
}

async function renderModule(content) {
  const [detail, library] = await Promise.all([api("GET", "modules/" + encodeURIComponent(modules.id)), api("GET", "library")]);
  const usage = library.modules[modules.id];
  const present = Object.keys(detail.versions);
  if (!present.includes(modules.source)) modules.source = present[0];
  const module = detail.versions[modules.source];
  const bar = el("div", "codemap-bar");
  const back = el("button", "", "← Všechny moduly");
  back.type = "button";
  back.onclick = () => { modules.id = ""; renderModules(); };
  bar.append(back);
  for (const source of present) {
    const button = el("button", source === modules.source ? "primary" : "", "Zdroj: " + (SOURCE_LABELS[source] || source));
    button.type = "button";
    button.onclick = () => { modules.source = source; renderModules(); };
    bar.append(button);
  }
  content.append(bar);
  const head = el("div", "card");
  const line = el("div", "head");
  line.append(el("span", "title", module.id), el("span", "tag", "vrstva " + module.layer));
  if (module.language) line.append(el("span", "tag", module.language));
  if (module.section) line.append(sectionTag(module.section));
  line.append(sourceBadges(present));
  head.append(line);
  if (module.responsibility) head.append(el("div", "text", module.responsibility));
  const external = module.external_depends_on || [];
  const internal = module.depends_on.filter((d) => !external.includes(d));
  head.append(el("div", "source", "Závisí na: " + (internal.join(", ") || "nic") + " · Používají ho: " + (module.dependents.join(", ") || "nikdo")));
  if (external.length) head.append(el("div", "source", "Externí závislosti: " + external.join(", ")));
  content.append(head);

  // Plachta modulu: jeho zavislosti ven a dovnitr, ve vrstvach.
  content.append(el("h2", "", "Topologie modulu"));
  const all = modules.data.modules;
  const ids = new Set([module.id, ...module.depends_on, ...module.dependents]);
  const nodes = [...ids].map((id) => all.find((m) => m.id === id) || { id, layer: external.includes(id) ? "externí" : "neznámá" });
  const edges = module.depends_on.map((d) => [module.id, d]).concat(module.dependents.map((d) => [d, module.id]));
  const layers = modules.data.layers.concat(["externí", "neznámá"].filter((layer) => nodes.some((n) => n.layer === layer)));
  const graph = el("div", "md-mermaid module-graph");
  content.append(graph);
  const libraryEdges = usage ? Object.keys(usage.components).map((c) => [module.id, c, (library.components[c] || {}).layer || ""]) : [];
  drawMermaid(graph, topologySource(layers, nodes, edges, module.id, libraryEdges));
  if (usage) content.append(libraryBlock(usage, library.components));
  else content.append(el("div", "empty", library.generated_at ? "Modul v kódu nepoužívá ithaca-lib (nebo zatím nemá kód)." : "Závislosti na ithaca-lib: sken ještě neběžel (run.sh libscan)."));

  // Mapa typu a metod; pri dvou zdrojich porovnani podle jmena typu a metody.
  const other = present.find((s) => s !== modules.source);
  const otherTypes = other ? detail.versions[other].types : null;
  content.append(el("h2", "", "Typy a metody (" + (SOURCE_LABELS[modules.source] || modules.source) + ")"));
  if (!module.types.length) content.append(el("div", "empty", "Žádné typy."));
  for (const type of module.types) {
    const counterpart = otherTypes ? otherTypes.find((t) => t.name === type.name) : null;
    const box = el("details", "card type-card");
    box.open = module.types.length <= 8;
    const summary = el("summary", "head");
    summary.append(el("span", "title", type.name));
    if (type.kind) summary.append(el("span", "tag", type.kind));
    if (otherTypes) summary.append(el("span", "tag " + (counterpart ? "s-done" : "s-open"), counterpart ? "i v " + SOURCE_LABELS[other] : "chybí v " + SOURCE_LABELS[other]));
    summary.append(el("span", "meta", type.file));
    box.append(summary);
    if (type.responsibility) box.append(el("div", "text", type.responsibility));
    const otherNames = counterpart ? new Set(counterpart.methods.map((m) => methodName(m.signature))) : null;
    const list = el("ul", "method-list");
    for (const methodItem of type.methods) {
      const entry = el("li");
      entry.append(el("code", "", methodItem.signature));
      if (otherNames && !otherNames.has(methodName(methodItem.signature))) entry.append(el("span", "tag s-open", "chybí v " + SOURCE_LABELS[other]));
      const notes = [methodItem.purpose, methodItem.errors && "Chyby: " + methodItem.errors, methodItem.thread && "Vlákno: " + methodItem.thread].filter(Boolean);
      if (notes.length) entry.append(el("div", "source", notes.join(" · ")));
      list.append(entry);
    }
    if (counterpart) {
      const names = new Set(type.methods.map((m) => methodName(m.signature)));
      for (const missing of counterpart.methods.filter((m) => !names.has(methodName(m.signature)))) {
        const entry = el("li", "missing");
        entry.append(el("code", "", missing.signature), el("span", "tag s-open", "jen v " + SOURCE_LABELS[other]));
        list.append(entry);
      }
    }
    box.append(list);
    if (type.invariants) box.append(labeledBlock("Invarianty", type.invariants));
    if (type.replaces_old) box.append(labeledBlock("Nahrazuje starý kód", type.replaces_old));
    content.append(box);
  }
  if (otherTypes) {
    for (const missing of otherTypes.filter((t) => !module.types.some((x) => x.name === t.name))) {
      const card = el("article", "card missing");
      const missingHead = el("div", "head");
      missingHead.append(el("span", "title", missing.name), el("span", "tag s-open", "jen v " + SOURCE_LABELS[other]), el("span", "meta", missing.file));
      card.append(missingHead);
      content.append(card);
    }
  }
  if (module.tests.length) {
    content.append(el("h2", "", "Testy modulu"));
    const list = el("ul", "method-list");
    for (const test of module.tests) {
      const entry = el("li");
      entry.append(el("code", "", test.name));
      if (test.text) entry.append(el("div", "source", test.text));
      list.append(entry);
    }
    content.append(list);
  }

  // Zaznamy vazane primo na modul: kontrakty, invarianty, brany, zpetna vazba.
  const byModule = "?limit=1000&module_id=" + encodeURIComponent(module.id);
  const [contractRows, checkRows, gateRows, findingRows, testRows, feedbackRows] = await Promise.all([
    api("GET", "contracts" + byModule), api("GET", "checks" + byModule), api("GET", "gates" + byModule),
    api("GET", "findings" + byModule), api("GET", "test-results" + byModule),
    api("GET", "feedback?limit=1000&target=" + encodeURIComponent(module.id)),
  ]);
  for (const [label, resource, rows] of [["Kontrakty", "contracts", contractRows], ["Invarianty (checklist)", "checks", checkRows],
    ["Brány kvality", "gates", gateRows], ["Nálezy a opravy", "findings", findingRows], ["Výsledky testů", "test-results", testRows],
    ["Zpětná vazba", "feedback", feedbackRows]]) {
    const block = el("details", "related");
    block.open = rows.length > 0 && resource !== "feedback";
    block.append(el("summary", "", label + " (" + rows.length + ")"));
    for (const row of rows) block.append(renderCard(resource, row));
    content.append(block);
  }

  // Souvisejici zaznamy podle useku modulu a dokumentace podle jmena modulu.
  if (module.section) {
    const query = "?limit=1000&section=" + encodeURIComponent(module.section);
    const [streamRows, backlogRows] = await Promise.all([api("GET", "streams" + query), api("GET", "backlog" + query)]);
    const groups = [["Roadmapa", "streams", streamRows], ["Úkoly", "backlog", backlogRows]];
    content.append(el("h2", "", "Úsek " + module.section + " (sdílí všechny moduly úseku)"));
    for (const [label, resource, rows] of groups) {
      const block = el("details", "related");
      block.append(el("summary", "", label + " (" + rows.length + ")"));
      for (const row of rows) block.append(renderCard(resource, row));
      content.append(block);
    }
  } else {
    content.append(el("div", "empty", "Modul nemá úsek (pole 'section'), proto nejsou připojeny úkoly a roadmapa úseku."));
  }
  const featureData = await api("GET", "features");
  const realized = featureData.features.filter((f) => f.modules.includes(module.id));
  const featureBlock = el("details", "related");
  featureBlock.open = realized.length > 0;
  featureBlock.append(el("summary", "", "Funkce, které modul realizuje (" + realized.length + ")"));
  if (realized.length) featureBlock.append(featureTable(realized));
  content.append(featureBlock);
  content.append(await glossaryBlock(module));
  if (!documents.list) documents.list = await api("GET", "documents");
  const needle = module.id.toLowerCase();
  const related = documents.list.filter((d) => d.path.toLowerCase().includes(needle) || d.title.toLowerCase().includes(needle));
  const docBlock = el("details", "related");
  docBlock.append(el("summary", "", "Dokumentace (" + related.length + ")"));
  for (const item of related) {
    const button = el("button", "", item.root + " / " + item.path);
    button.type = "button";
    button.onclick = () => { documents.root = item.root; documents.path = item.path; openGlobal("documents"); };
    docBlock.append(button);
  }
  content.append(docBlock);
}

// --- Zalozka Brany: semafor modulu a projektovych bran --------------------------

const GATE_LABELS = { pass: "●", fail: "●", partial: "◐", not_run: "○", unknown: "?" };

async function renderGates() {
  const content = $("content");
  content.replaceChildren();
  const params = new URLSearchParams({ limit: "1000", order: "asc" });
  if (state.section) params.set("section", state.section);
  const rows = await api("GET", "gates?" + params.toString());
  if (!rows.length) {
    content.append(el("div", "empty", "Žádné brány. Plní je generátory (import výstupů nástrojů), ne ruční zápis."));
    return;
  }
  // Posledni zaznam pro dvojici (scope, gate) vyhrava.
  const latest = new Map();
  // Radek matice: "project", nebo id modulu.
  for (const row of rows) row.scope = row.scope === "module" ? row.module_id || "(modul?)" : "project";
  for (const row of rows) latest.set(row.scope + "\u0000" + row.gate, row);
  const scopes = [...new Set(rows.map((r) => r.scope))].sort((a, b) => (a === "project" ? -1 : b === "project" ? 1 : a.localeCompare(b)));
  for (const group of [["project"], scopes.filter((s) => s !== "project")]) {
    if (!group.some((s) => scopes.includes(s))) continue;
    const gates = [...new Set(rows.filter((r) => group.includes(r.scope)).map((r) => r.gate))];
    content.append(el("h2", "", group[0] === "project" ? "Projektové brány" : "Brány modulů"));
    const table = el("table", "md-table gate-table");
    const head = el("tr");
    head.append(el("th", "", "Rozsah"));
    for (const gate of gates) head.append(el("th", "", gate));
    table.append(head);
    for (const scope of group.filter((s) => scopes.includes(s))) {
      const line = el("tr");
      line.append(el("th", "", scope));
      for (const gate of gates) {
        const row = latest.get(scope + "\u0000" + gate);
        const cell = el("td", row ? "gate g-" + row.status : "gate");
        if (row) {
          cell.append(el("span", "gate-dot", GATE_LABELS[row.status] || "?"), el("span", "", " " + row.status));
          cell.title = row.text + "\nZdroj: " + (row.source || "neuveden") + "\nZapsáno: " + row.updated_at;
          cell.onclick = () => { detail.replaceChildren(renderCard("gates", row)); };
        }
        line.append(cell);
      }
      table.append(line);
    }
    const wrap = el("div", "md-table-wrap");
    wrap.append(table);
    content.append(wrap);
  }
  const detail = el("div", "");
  content.append(el("div", "hint", "Klik na buňku ukáže podrobnosti a zdroj (soubor a čas)."), detail);
}

// --- Zalozka Struktura repa: zamer proti skutecnosti -----------------------------

const REPOSITORY_STATUS = { ok: "", missing: "chybí", unexpected: "nečekané", inside: "" };

async function renderRepository() {
  const content = $("content");
  content.replaceChildren(el("div", "empty", "Skenuji pracovní strom…"));
  let data;
  try {
    data = await api("GET", "repository");
  } catch (error) {
    content.replaceChildren(el("div", "empty", "Strukturu nelze načíst: " + error.message));
    return;
  }
  content.replaceChildren();
  const bar = el("div", "codemap-bar");
  const again = el("button", "", "Znovu skenovat");
  again.type = "button";
  again.onclick = renderRepository;
  bar.append(again, el("span", "hint", data.root + " · " + data.files + " souborů · sken " + data.scanned_at +
    " · záměr: " + (data.plan_source ? SOURCE_LABELS[data.plan_source] || data.plan_source : "zatím žádný (repo_tree v architektuře)")));
  content.append(bar);
  for (const message of data.errors) content.append(el("div", "tag s-error", message));
  const table = el("table", "md-table repo-table");
  const head = el("tr");
  for (const label of ["Adresář", "Účel (záměr)", "Úsek", "Modul", "Soubory", "Jazyky", "Stav"]) head.append(el("th", "", label));
  table.append(head);
  for (const item of data.directories) {
    if (state.section && item.section && item.section !== state.section) continue;
    const line = el("tr", "repo-" + item.status);
    const name = el("td", "repo-path", item.path.split("/").pop());
    name.style.paddingLeft = 8 + item.depth * 18 + "px";
    name.title = item.path;
    const moduleCell = el("td");
    if (item.module_id) {
      const link = el("a", "", item.module_id);
      link.href = "#";
      link.onclick = (event) => { event.preventDefault(); openModule(item.module_id, item.section); };
      moduleCell.append(link);
    }
    const languages = Object.entries(item.languages).slice(0, 4).map(([language, count]) => language + " " + count).join(", ");
    line.append(name, el("td", "", item.purpose), el("td", "", item.section ? item.section + ((state.meta.project.owners[item.section] && " · " + state.meta.project.owners[item.section]) || "") : ""),
      moduleCell, el("td", "", item.exists ? String(item.files) : "–"), el("td", "", languages), el("td", "", REPOSITORY_STATUS[item.status]));
    table.append(line);
  }
  const wrap = el("div", "md-table-wrap");
  wrap.append(table);
  content.append(wrap);
}

// --- Zalozka Knihovna: ktere casti ithaca-lib kdo pouziva (dopad zmeny) ----------

async function renderLibrary() {
  const content = $("content");
  content.replaceChildren();
  const data = await api("GET", "library");
  if (!data.generated_at) {
    content.append(el("div", "empty", "Sken použití knihovny ještě neběžel: tools/project-web/run.sh libscan"));
    return;
  }
  content.append(el("div", "hint", "Vygenerováno " + data.generated_at + " ze skutečných #include (" + data.project_root + ")"));
  for (const message of data.errors || []) content.append(el("div", "source", "⚠ " + message));
  const components = Object.entries(data.components).sort((a, b) => a[1].order - b[1].order);
  content.append(el("h2", "", "Komponenty knihovny a jejich uživatelé"));
  for (const [component, info] of components) {
    const users = data.reverse[component] || {};
    const box = el("details", "card");
    const summary = el("summary", "head");
    summary.append(el("span", "title", component));
    if (info.layer) summary.append(el("span", "tag", info.layer));
    summary.append(el("span", "meta", Object.keys(users).length + " modulů · " + info.headers + " hlaviček"));
    box.append(summary);
    for (const [moduleId, headers] of Object.entries(users)) {
      const line = el("div", "stream-line");
      const link = el("a", "", moduleId);
      link.href = "#";
      link.onclick = (event) => { event.preventDefault(); openModule(moduleId, ""); };
      line.append(link, el("span", "", headers.join(", ")));
      box.append(line);
    }
    content.append(box);
  }
  const mismatches = Object.entries(data.modules).filter(([, m]) => m.depends_mismatch.length);
  content.append(el("h2", "", "Rozdíl skutečných #include proti @depends (" + mismatches.reduce((n, [, m]) => n + m.depends_mismatch.length, 0) + " souborů)"));
  for (const [moduleId, info] of mismatches) {
    const box = el("details", "card");
    box.append(el("summary", "title", moduleId + " (" + info.depends_mismatch.length + ")"));
    for (const item of info.depends_mismatch) {
      const parts = [];
      if (item.missing.length) parts.push("chybí v @depends: " + item.missing.join(", "));
      if (item.extra.length) parts.push("v @depends navíc: " + item.extra.join(", "));
      box.append(el("div", "source", item.file + " — " + parts.join("; ")));
    }
    content.append(box);
  }
}

// Zavislosti modulu na knihovne (komponenta -> hlavicka -> symboly) do stranky modulu.
function libraryBlock(usage, components) {
  const block = el("details", "related");
  const entries = Object.entries(usage.components).sort((a, b) => (components[a[0]] || {}).order - (components[b[0]] || {}).order);
  block.open = true;
  block.append(el("summary", "", "Závislosti na ithaca-lib (" + entries.length + " komponent, ze skutečných #include)"));
  for (const [component, headers] of entries) {
    const info = components[component] || {};
    block.append(el("div", "title", component + (info.layer ? " · " + info.layer : "")));
    const list = el("ul", "method-list");
    for (const [header, symbols] of Object.entries(headers)) {
      const entry = el("li");
      entry.append(el("code", "", header));
      if (symbols.length) entry.append(el("div", "source", symbols.join(", ")));
      list.append(entry);
    }
    block.append(list);
  }
  for (const item of usage.depends_mismatch) {
    block.append(el("div", "source", "⚠ " + item.file + ": chybí v @depends " + (item.missing.join(", ") || "–") + "; navíc " + (item.extra.join(", ") || "–")));
  }
  return block;
}

// --- Zalozka Slovnicek: pojmy ze souboru v repozitari (jen ke cteni) -------------

const glossaryState = { data: null, filter: "" };

// Odkaz "Viz": modul otevre stranku modulu, pojem vyfiltruje slovnicek.
function glossaryLink(target, moduleIds) {
  const link = el("a", "", target);
  link.href = "#";
  link.onclick = (event) => {
    event.preventDefault();
    if (moduleIds.has(target)) openModule(target, "");
    else { glossaryState.filter = target; openGlobal("glossary"); }
  };
  return link;
}

function glossaryCard(term, moduleIds) {
  const card = el("article", "card");
  const head = el("div", "head");
  head.append(el("span", "title", term.term));
  if (term.section) head.append(el("span", "tag section", term.section));
  card.append(head);
  const body = el("div", "doc-article glossary-body");
  renderMarkdown(term.definition, body, null);
  card.append(body);
  if (term.see.length) {
    const line = el("div", "source", "Viz: ");
    term.see.forEach((target, index) => {
      if (index) line.append(", ");
      line.append(glossaryLink(target, moduleIds));
    });
    card.append(line);
  }
  return card;
}

async function loadGlossary() {
  const [data, moduleData] = await Promise.all([api("GET", "glossary"), api("GET", "modules")]);
  glossaryState.data = data;
  return new Set(moduleData.modules.map((m) => m.id));
}

async function renderGlossary() {
  const content = $("content");
  content.replaceChildren();
  const moduleIds = await loadGlossary();
  const data = glossaryState.data;
  const bar = el("div", "codemap-bar");
  const input = document.createElement("input");
  input.placeholder = "Hledat pojem nebo text…";
  input.value = glossaryState.filter;
  bar.append(input, el("span", "hint", data.terms.length + " pojmů · zdroj: " + (data.path || "nenastaven") + " (mění se soubor v repu)"));
  content.append(bar, checkBlock("slovníček", data.check, "pojmů", data.warnings));
  if (data.check) content.append(checkHistory(["glossary"]));
  const list = el("div");
  content.append(list);
  const fill = () => {
    list.replaceChildren();
    const needle = glossaryState.filter.toLowerCase();
    const shown = data.terms.filter((t) => !needle || (t.term + " " + t.definition + " " + t.see.join(" ")).toLowerCase().includes(needle));
    if (!shown.length) list.append(el("div", "empty", "Nic nenalezeno."));
    for (const term of shown.sort((a, b) => a.term.localeCompare(b.term, "cs"))) list.append(glossaryCard(term, moduleIds));
  };
  input.oninput = () => { glossaryState.filter = input.value; fill(); };
  fill();
}

// Pojmy modulu: odkaz "Viz" na modul, nebo stejny usek.
async function glossaryBlock(module) {
  const moduleIds = await loadGlossary();
  const terms = glossaryState.data.terms.filter((t) => t.see.includes(module.id) || (module.section && t.section === module.section));
  const block = el("details", "related");
  block.append(el("summary", "", "Pojmy ze slovníčku (" + terms.length + ")"));
  for (const term of terms) block.append(glossaryCard(term, moduleIds));
  return block;
}

// --- Zalozka Cile a funkce: matice funkce x platforma -----------------------------

const featureState = { application: "", version: "" };
const FEATURE_STATES = { planned: "plán", in_progress: "rozprac.", blocked: "blok.", later: "později", done: "hotovo", verified: "ověřeno", failing: "selhává" };

function featureCell(cell) {
  const td = el("td", "feature f-" + cell.state, FEATURE_STATES[cell.state] || cell.state);
  // Zdroj odvozeneho stavu: navazane testy a brany (rucni stav zdroj nema).
  td.title = cell.sources.length ? cell.sources.join("\n") : "ruční stav z katalogu (bez navázaných testů a bran)";
  return td;
}

function featureSummaryLine(summary) {
  const parts = Object.entries(summary).map(([application, versions]) => {
    const bucket = versions["v1.0"];
    return bucket ? application + " v1.0: " + bucket.percent + " % (" + bucket.done + "/" + bucket.cells + ")" : null;
  }).filter(Boolean);
  return parts.join(" · ");
}

function featureTable(items) {
  const platforms = [...new Set(items.flatMap((f) => f.platforms))];
  const table = el("table", "md-table feature-table");
  const head = el("tr");
  for (const label of ["Funkce", "Aplikace", "Oblast", "Verze"].concat(platforms)) head.append(el("th", "", label));
  table.append(head);
  for (const feature of items) {
    const row = el("tr");
    const name = el("td");
    const details = el("details");
    details.append(el("summary", "", feature.id + " · " + feature.title));
    if (feature.description) details.append(el("div", "source", feature.description));
    if (feature.criterion) details.append(el("div", "source", "Kritérium: " + feature.criterion));
    if (feature.modules.length) {
      const line = el("div", "source", "Moduly: ");
      feature.modules.forEach((id, index) => {
        if (index) line.append(", ");
        const link = el("a", "", id);
        link.href = "#";
        link.onclick = (event) => { event.preventDefault(); openModule(id, ""); };
        line.append(link);
      });
      details.append(line);
    }
    name.append(details);
    row.append(name, el("td", "", feature.application), el("td", "", feature.area), el("td", "", feature.version));
    for (const platform of platforms) row.append(feature.cells[platform] ? featureCell(feature.cells[platform]) : el("td", "feature f-none", "–"));
    table.append(row);
  }
  const wrap = el("div", "md-table-wrap");
  wrap.append(table);
  return wrap;
}

async function renderFeatures() {
  const content = $("content");
  content.replaceChildren();
  const data = await api("GET", "features");
  const bar = el("div", "codemap-bar");
  const applicationSelect = document.createElement("select");
  const versionSelect = document.createElement("select");
  fillSelect(applicationSelect, [...new Set(data.features.map((f) => f.application))], featureState.application, "všechny aplikace");
  fillSelect(versionSelect, [...new Set(data.features.map((f) => f.version))], featureState.version, "všechny verze");
  applicationSelect.onchange = () => { featureState.application = applicationSelect.value; renderFeatures(); };
  versionSelect.onchange = () => { featureState.version = versionSelect.value; renderFeatures(); };
  bar.append(applicationSelect, versionSelect, el("span", "hint", featureSummaryLine(data.summary) + " · zdroj: " + (data.path || "nenastaven")));
  // Varovani obrazovek (pripojena k warnings) patri do kontroly obrazovek; bez ni zustanou postaru.
  const screenWarnings = data.screens_check ? data.screens_check.warnings : [];
  const ownWarnings = data.warnings.filter((w) => !screenWarnings.includes(w));
  content.append(bar, checkBlock("funkce", data.check, "funkcí", ownWarnings));
  if (data.screens_check && data.screens_check.status !== "ok") content.append(checkBlock("obrazovky", data.screens_check, "obrazovek"));
  if (data.check) content.append(checkHistory(["features"]));
  const items = data.features.filter((f) => (!featureState.application || f.application === featureState.application) &&
    (!featureState.version || f.version === featureState.version));
  if (!items.length) { content.append(el("div", "empty", "Žádné funkce.")); return; }
  content.append(el("div", "hint", "„hotovo“ a „ověřeno“ se odvozují z testů a bran s feature_id; najetím myší se ukáže zdroj."), featureTable(items));
}

// --- Mockupy GUI a shoda implementace s mockupem (stranka useku aplikace) -------

const mockupState = { list: null, variant: "", page: "", meta: null, frame: null };
const SCREEN_STATES = { missing: "chybí snímek", pending: "čeká na revizi", stale: "nový snímek, revize stará",
  match: "shoda", deviation: "odchylka" };

function mockupUrl(variant, page) {
  return "/api/mockups/" + encodeURIComponent(variant) + "/" + encodeURIComponent(page);
}

// Iframe mockupu: skripty bezi (prepinani pohledu), ale bez allow-same-origin a bez site (CSP serveru).
// section = usek, do ktereho se ukladaji pripominky psane primo v mockupu (vychozi: otevreny usek).
function mockupFrame(variant, page, section) {
  const frame = document.createElement("iframe");
  frame.className = "doc-frame mockup-frame";
  frame.setAttribute("sandbox", "allow-scripts");
  frame.setAttribute("referrerpolicy", "no-referrer");
  frame.dataset.variant = variant;
  frame.dataset.page = page;
  frame.dataset.section = section || state.pageSection;
  frame.src = mockupUrl(variant, page);
  return frame;
}

const MOCKUP_FEEDBACK_MAX = 4000;
const MOCKUP_DECISIONS = { accepted: "přijato", rejected: "zamítnuto", deferred: "odloženo" };

// Ulozeni pripominky k mockupu do fronty zpetne vazby (formular i pole primo v mockupu).
async function saveMockupFeedback(section, variant, fields) {
  const text = String(fields.text || "").trim();
  if (!text) throw new Error("Chybí text připomínky.");
  if (text.length > MOCKUP_FEEDBACK_MAX) throw new Error("Připomínka je delší než " + MOCKUP_FEEDBACK_MAX + " znaků.");
  const page = String(fields.page || "");
  const view = String(fields.view || "");
  return api("POST", "feedback", {
    section, author: "user", target_kind: "other", target: variant + "/" + page + "#" + view,
    title: "[mockup] " + page + " · " + view + ": " + text.slice(0, 60),
    text: text + "\n\nPohled: " + [view, fields.mode, fields.theme].filter(Boolean).join(" · "),
    severity: "low",
  });
}

// Seznam pripominek teto stranky a varianty ve tvaru, ktery cte agent-chat.js mockupu (renderEntries).
async function sendMockupFeedbackList(frame) {
  if (!frame.contentWindow) return;
  try {
    const params = new URLSearchParams({ section: frame.dataset.section, target_kind: "other", limit: "1000", order: "asc" });
    const rows = await api("GET", "feedback?" + params.toString());
    // Pripominky predchozi revize (mockups[].previous) se ukazi se stitkem; nove se ukladaji jen k aktualni variante.
    const known = (state.meta.project.mockup_previous || []).find((m) => m.variant === frame.dataset.variant && m.page === frame.dataset.page);
    const prefixes = [[frame.dataset.variant + "/" + frame.dataset.page + "#", ""]];
    if (known) prefixes.unshift([known.previous + "/" + known.page + "#", "předchozí revize (" + known.previous + ")"]);
    const entries = [];
    for (const row of Array.isArray(rows) ? rows : rows.items || []) {
      const match = prefixes.find(([prefix]) => String(row.target || "").startsWith(prefix));
      if (match) entries.push(mockupEntry(row, match[0], match[1]));
    }
    frame.contentWindow.postMessage({ type: "ithaca-mockup-feedback-list", payload: entries }, "*");
  } catch (error) {
    console.error("seznam pripominek k mockupu:", error);
  }
}

// Zaznam fronty zpetne vazby ve tvaru pro agent-chat.js; label = stitek (napr. predchozi revize) v miste rezimu.
function mockupEntry(row, prefix, label) {
  return {
    id: row.id,
    text: String(row.text || "").split("\n\nPohled: ")[0],
    view: String(row.target).slice(prefix.length),
    mode: label,
    status: row.decision === "pending" ? "pending" : row.decision === "deferred" ? "in_progress" : "done",
    reply: row.decision !== "pending" ? [MOCKUP_DECISIONS[row.decision] || row.decision, row.reason].filter(Boolean).join(": ") : "",
  };
}

// Zpravy jen z iframe aktualniho mockupu (ne z jinych oken).
window.addEventListener("message", (event) => {
  if (!mockupState.frame || event.source !== mockupState.frame.contentWindow || !event.data) return;
  const payload = event.data.payload || {};
  if (event.data.type === "ithaca-mockup-opened") {
    const status = $("gui-open-status");
    const found = payload.found || {};
    const missing = ["view", "mode", "theme"].filter((key) => found[key] === false);
    if (status) status.textContent = missing.length ? "V mockupu se nenašel ovládací prvek pro: " + missing.join(", ") + " – přepněte ručně."
      : "Pohled otevřen: " + [payload.meta && payload.meta.view, payload.meta && payload.meta.mode, payload.meta && payload.meta.theme].filter(Boolean).join(" · ");
    return;
  }
  // Vyska ramce podle obsahu mockupu (bez vlastniho posuvniku); limity a ochrana proti cyklu v MockupSize.
  if (event.data.type === "ithaca-mockup-size") {
    const frame = mockupState.frame;
    const result = MockupSize.next(frame.mockupSize, payload, Date.now());
    frame.mockupSize = result.state;
    if (result.height !== null) frame.style.height = result.height + "px";
    return;
  }
  // Mockup se po nacteni pta na seznam svych pripominek.
  if (event.data.type === "ithaca-mockup-feedback-list?") { sendMockupFeedbackList(mockupState.frame); return; }
  // Pripominka napsana primo v mockupu: ulozit hned, vysledek vratit do iframe (ack), obnovit seznam.
  if (event.data.type === "ithaca-mockup-feedback" && event.data.request !== undefined) {
    const frame = mockupState.frame;
    const reply = (body) => frame.contentWindow.postMessage(Object.assign({ type: "ithaca-mockup-feedback-ack", request: event.data.request }, body), "*");
    saveMockupFeedback(frame.dataset.section, frame.dataset.variant, payload)
      .then((row) => { reply({ ok: true, id: row.id }); sendMockupFeedbackList(frame); })
      .catch((error) => { console.error("pripominka z mockupu:", error); reply({ ok: false, error: error.message }); });
    return;
  }
  if (event.data.type === "ithaca-mockup-meta" || event.data.type === "ithaca-mockup-feedback") {
    mockupState.meta = payload;
    const form = $("mockup-feedback");
    if (!form) return;
    for (const key of ["page", "view", "mode", "theme"]) if (payload[key]) form.elements[key].value = payload[key];
    if (event.data.type === "ithaca-mockup-feedback" && payload.text) {
      form.elements.text.value = payload.text;
      form.elements.text.focus();
    }
  }
});

function mockupFeedbackForm(section, variant) {
  const form = el("form", "mockup-form");
  form.id = "mockup-feedback";
  for (const [name, label] of [["page", "Stránka"], ["view", "Pohled"], ["mode", "Režim"], ["theme", "Téma"]]) {
    const field = el("label", "", label + " ");
    const input = document.createElement("input");
    input.name = name;
    field.append(input);
    form.append(field);
  }
  const text = document.createElement("textarea");
  text.name = "text";
  text.placeholder = "Připomínka k mockupu…";
  const pick = el("button", "", "Převzít aktuální pohled");
  pick.type = "button";
  pick.onclick = () => { if (mockupState.frame) mockupState.frame.contentWindow.postMessage({ type: "ithaca-mockup-meta?" }, "*"); };
  const save = el("button", "primary", "Uložit do zpětné vazby");
  save.type = "submit";
  const status = el("span", "hint", "");
  form.append(text, pick, save, status);
  form.onsubmit = async (event) => {
    event.preventDefault();
    const f = form.elements;
    try {
      await saveMockupFeedback(section, variant, { page: f.page.value, view: f.view.value, mode: f.mode.value, theme: f.theme.value, text: f.text.value });
      f.text.value = "";
      status.textContent = "Uloženo do zpětné vazby úseku " + section + ".";
      if (mockupState.frame) sendMockupFeedbackList(mockupState.frame);
    } catch (error) {
      status.textContent = "Chyba: " + error.message;
    }
  };
  return form;
}

// Odkaz ze stranky useku na globalni zalozku GUI design.
function guiLink() {
  const link = el("a", "gui-link", "GUI design aplikace (dokumenty, závazný mockup, obrazovky) →");
  link.href = "#";
  link.hidden = !state.meta.project.gui;
  link.onclick = (event) => {
    event.preventDefault();
    const known = (state.meta.project.gui_applications || []).find((a) => a.section === state.pageSection);
    if (known) guiState.app = known.id;
    openGlobal("gui");
  };
  return link;
}

async function renderMockups() {
  const content = $("content");
  content.replaceChildren();
  const data = await api("GET", "mockups");
  const items = data.mockups.filter((m) => m.section === state.pageSection);
  for (const error of data.errors) content.append(el("div", "source", "⚠ " + error));
  if (!items.length) { content.append(el("div", "empty", "Úsek nemá mockupy (mockups v project.json).")); return; }
  // Zavazna varianta prvni, ostatni jsou archiv.
  items.sort((a, b) => Number(b.binding) - Number(a.binding) || a.variant.localeCompare(b.variant));
  if (!items.some((m) => m.variant === mockupState.variant && m.page === mockupState.page)) {
    mockupState.variant = items[0].variant;
    mockupState.page = items[0].page;
  }
  const bar = el("div", "codemap-bar");
  for (const item of items) {
    const active = item.variant === mockupState.variant && item.page === mockupState.page;
    const button = el("button", active ? "primary" : "", item.variant + " · " + item.page + (item.binding ? " (závazná)" : " (archiv, nezávazné)"));
    button.type = "button";
    button.onclick = () => { mockupState.variant = item.variant; mockupState.page = item.page; renderMockups(); };
    bar.append(button);
  }
  bar.append(el("span", "hint", "kopie z " + (data.copied_at || "–") + " · skripty běží bez sítě"));
  content.append(bar);
  const current = items.find((m) => m.variant === mockupState.variant && m.page === mockupState.page);
  if (!current.copied) {
    content.append(el("div", "empty", "Mockup ještě není zkopírován do datové složky (spusť generátor orchestrator/mockups.py)."));
    return;
  }
  if (!current.binding) content.append(el("div", "attention", "Archivní varianta – nezávazná. Závazná specifikace GUI je označena „závazná“."));
  content.append(guiLink());
  mockupState.frame = mockupFrame(current.variant, current.page);
  content.append(mockupState.frame, mockupFeedbackForm(state.pageSection, current.variant));
}

// Brana gui-conformance: obrazovky useku x platformy; vedle sebe mockup a snimek implementace.
const screenState = { id: "", platform: "" };

function screenCompare(screen, platform, binding) {
  const cell = screen.cells[platform];
  const wrap = el("div", "screen-compare");
  const left = el("div", "screen-side");
  const [variant, page] = screen.mockup.split("/");
  left.append(el("div", "source", "Mockup " + screen.mockup + " · pohled: " + [screen.view, screen.mode, screen.theme].filter(Boolean).join(" · ")));
  if (variant && page && binding.has(screen.mockup)) {
    mockupState.frame = mockupFrame(variant, page);
    left.append(mockupState.frame);
  } else {
    left.append(el("div", "empty", "Mockup není mezi zkopírovanými závaznými mockupy."));
  }
  const right = el("div", "screen-side");
  if (cell.screenshot) {
    right.append(el("div", "source", "Implementace (" + platform + "): " + cell.screenshot.source + " @ " + cell.screenshot.captured_at));
    const image = document.createElement("img");
    image.className = "screen-shot";
    image.alt = screen.id + " " + platform;
    image.src = "/api/screens/" + encodeURIComponent(screen.id) + "/" + encodeURIComponent(platform) + "/image?t=" + encodeURIComponent(cell.screenshot.captured_at);
    right.append(image);
  } else {
    right.append(el("div", "empty", "Chybí snímek implementace (generátor: run.sh screenshot " + screen.id + " " + platform + " <png>)."));
  }
  wrap.append(left, right);
  const review = el("form", "mockup-form");
  const verdict = document.createElement("select");
  fillSelect(verdict, ["match", "deviation"], "match", null);
  verdict.options[0].textContent = "shoda";
  verdict.options[1].textContent = "odchylka";
  const text = document.createElement("textarea");
  text.placeholder = "Popis odchylky (u odchylky povinný; vznikne z něj nález v úseku)";
  const save = el("button", "primary", "Zapsat revizi");
  save.type = "submit";
  save.disabled = !cell.screenshot;
  const status = el("span", "hint", cell.review ? "Poslední revize: " + cell.review.reviewer + " · " + (SCREEN_STATES[cell.review.verdict] || cell.review.verdict) + " · " + cell.review.created_at : "");
  review.append(verdict, text, save, status);
  review.onsubmit = async (event) => {
    event.preventDefault();
    try {
      await api("POST", "screen-reviews", { screen_id: screen.id, platform, verdict: verdict.value, text: text.value.trim() });
      renderScreens();
    } catch (error) {
      status.textContent = "Chyba: " + error.message;
    }
  };
  const block = el("div");
  block.append(wrap, review);
  return block;
}

async function renderScreens() {
  const content = $("content");
  content.replaceChildren();
  const [data, mockupData] = await Promise.all([api("GET", "screens"), api("GET", "mockups")]);
  const binding = new Set(mockupData.mockups.filter((m) => m.binding && m.copied).map((m) => m.variant + "/" + m.page));
  content.append(checkBlock("obrazovky", data.check, "obrazovek", data.warnings));
  if (data.check) content.append(checkHistory(["screens"]));
  content.append(guiLink());
  const items = data.screens.filter((s) => !state.pageSection || s.section === state.pageSection);
  if (!items.length) { content.append(el("div", "empty", "Žádné obrazovky v katalogu (screens v project.json).")); return; }
  const platforms = [...new Set(items.flatMap((s) => s.platforms))];
  const table = el("table", "md-table feature-table");
  const head = el("tr");
  for (const label of ["Obrazovka", "Mockup", "Funkce"].concat(platforms)) head.append(el("th", "", label));
  table.append(head);
  for (const screen of items) {
    const row = el("tr");
    row.append(el("td", "", screen.id + " · " + screen.title), el("td", "", screen.mockup + " · " + screen.view), el("td", "", screen.features.join(", ")));
    for (const platform of platforms) {
      const cell = screen.cells[platform];
      if (!cell) { row.append(el("td", "feature f-none", "–")); continue; }
      const td = el("td", "feature g-" + cell.state, SCREEN_STATES[cell.state] || cell.state);
      td.onclick = () => { screenState.id = screen.id; screenState.platform = platform; renderScreens(); };
      row.append(td);
    }
    table.append(row);
  }
  const wrap = el("div", "md-table-wrap");
  wrap.append(table);
  content.append(el("div", "hint", "Brána gui-conformance: stav nastavuje jen revize (shoda/odchylka); klikněte na buňku pro porovnání."), wrap);
  const selected = items.find((s) => s.id === screenState.id);
  if (selected && selected.cells[screenState.platform]) {
    content.append(el("h2", "", selected.id + " · " + screenState.platform), screenCompare(selected, screenState.platform, binding));
  }
}

// --- Zalozka Pravidla: pravidla a poznatky ze souboru v repozitari (jen ke cteni) ---

async function renderRules() {
  const content = $("content");
  content.replaceChildren();
  const data = await api("GET", "rules");
  for (const warning of data.warnings) content.append(el("div", "source", "⚠ " + warning));
  content.append(el("div", "hint", "Zdroj: " + (data.path || "nenastaven") + " · mění ho jen koordinátor; nový poznatek navrhněte přes zpětnou vazbu (druh „lesson“)."));
  const article = el("article", "doc-article");
  renderMarkdown(data.markdown, article, null);
  content.append(article);
  // Poznatky ze samostatneho souboru (project.json lessons).
  if (data.lessons_markdown) {
    content.append(el("div", "hint", "Poznatky: " + data.lessons_path));
    const lessons = el("article", "doc-article");
    renderMarkdown(data.lessons_markdown, lessons, null);
    content.append(lessons);
  }
}

// --- Vlastni stranka (project.json pages): nalezy + dokument + zaznamy deniku podle prefixu ulohy ---

const PAGE_FINDING_PRIORITY_ORDER = { critical: 0, high: 1, medium: 2, low: 3, info: 4, unrated: 5 };
const PAGE_FINDING_STATUS_ACTIONS = [
  ["in_progress", "V práci"],
  ["partial", "Částečně"],
  ["fixed", "Opraveno"],
  ["verified", "Ověřeno"],
  ["refuted", "Vyvráceno"],
  ["wontfix", "Neopravovat"],
  ["open", "Znovu otevřít"],
];
// Filtr karty nalezu podle klice stranky (kazda karta s findings: true ma vlastni).
const pageFilters = {};
function pageFilterFor(key) { return (pageFilters[key] ||= { status: "all", priority: "all" }); }

function renderPageFindingCard(row, onUpdated) {
  const card = el("article", "card" + ((row.priority === "critical" || row.priority === "high") && row.status === "open" ? " blocking" : ""));
  const head = el("div", "head");
  if (row.code) head.append(el("span", "tag code", row.code));
  if (row.priority) head.append(el("span", "tag p-" + row.priority, row.priority));
  if (row.status) head.append(el("span", "tag s-" + row.status, row.status));
  if (row.section) head.append(el("span", "tag section", row.section));
  if (row.module_id) head.append(el("span", "tag", row.module_id));
  if (row.title) head.append(el("span", "title", row.title));
  const who = row.author ? row.author + " · " : "";
  head.append(el("span", "meta", "#" + row.id + " · " + who + (row.updated_at || row.created_at || "")));
  card.append(head);
  if (row.location) card.append(el("code", "location", row.location));
  if (row.text) card.append(el("div", "text", row.text));
  if (row.evidence) card.append(el("div", "answer", "Vyjádření orchestrátora / důkaz:\n" + row.evidence));
  if (row.remaining) card.append(el("div", "answer", "Způsob opravy / zbývá:\n" + row.remaining));

  const replyBox = document.createElement("details");
  replyBox.className = "labeled";
  replyBox.open = !row.evidence && row.status === "open";
  const summary = el("summary", "", "Vyjádření orchestrátora, způsob opravy a změna stavu");
  replyBox.append(summary);

  const formWrap = el("div", "actions");
  formWrap.style.flexDirection = "column";
  formWrap.style.alignItems = "stretch";

  const evLabel = el("label", "", "Vyjádření orchestrátora / důkaz:");
  evLabel.style.fontSize = "12px";
  const evInput = document.createElement("textarea");
  evInput.rows = 2;
  evInput.style.width = "100%";
  evInput.placeholder = "Stanovisko koordinátora, analýza, commit opravy nebo důvod zamítnutí…";
  // defaultValue: predvyplneny text neni rozepsany koncept (RefreshLogic.dirtyFields)
  evInput.defaultValue = evInput.value = row.evidence || "";
  evLabel.append(evInput);

  const remLabel = el("label", "", "Způsob opravy / zbývá:");
  remLabel.style.fontSize = "12px";
  const remInput = document.createElement("textarea");
  remInput.rows = 2;
  remInput.style.width = "100%";
  remInput.placeholder = "Navržený nebo schválený postup opravy, vlastník, co zbývá…";
  remInput.defaultValue = remInput.value = row.remaining || "";
  remLabel.append(remInput);

  const btnRow = el("div", "actions");
  const patchFinding = async (newStatus) => {
    // Jen zmenena pole: soubezny zapis jineho pole agentem se neprepise.
    const body = {};
    if (evInput.value.trim() !== (row.evidence || "")) body.evidence = evInput.value.trim();
    if (remInput.value.trim() !== (row.remaining || "")) body.remaining = remInput.value.trim();
    if (newStatus) body.status = newStatus;
    if (!Object.keys(body).length) { onUpdated(); return; }
    try {
      await api("PATCH", "findings/" + row.id, body);
      onUpdated();
    } catch (error) {
      btnRow.append(el("span", "tag s-error", error.message));
    }
  };
  const saveBtn = el("button", "primary", "Uložit vyjádření");
  saveBtn.type = "button";
  saveBtn.onclick = () => patchFinding(null);
  btnRow.append(saveBtn);

  for (const [status, label] of PAGE_FINDING_STATUS_ACTIONS) {
    if (status === row.status) continue;
    const btn = el("button", "", label);
    btn.type = "button";
    btn.onclick = () => patchFinding(status);
    btnRow.append(btn);
  }

  formWrap.append(evLabel, remLabel, btnRow);
  replyBox.append(formWrap);
  card.append(replyBox);
  return card;
}

function renderPageFindingsSection(data, container) {
  const all = (data.findings || []).slice().sort((a, b) => {
    const pa = PAGE_FINDING_PRIORITY_ORDER[a.priority] ?? 9;
    const pb = PAGE_FINDING_PRIORITY_ORDER[b.priority] ?? 9;
    if (pa !== pb) return pa - pb;
    return String(a.code || "").localeCompare(String(b.code || ""), undefined, { numeric: true });
  });

  const openCount = all.filter((f) => ["open", "in_progress", "partial", "regressed"].includes(f.status)).length;
  const highCount = all.filter((f) => ["critical", "high"].includes(f.priority) && ["open", "in_progress", "partial", "regressed"].includes(f.status)).length;
  const fixedCount = all.filter((f) => ["fixed", "verified"].includes(f.status)).length;
  const headerRow = el("div", "actions");
  headerRow.append(el("h2", "", "Jednotlivé nálezy (" + all.length + ")"));
  headerRow.append(el("span", "tag s-open", "otevřené: " + openCount));
  if (highCount) headerRow.append(el("span", "tag p-high", "critical/high: " + highCount));
  headerRow.append(el("span", "tag s-fixed", "opraveno/ověřeno: " + fixedCount));

  const addToggle = el("button", "primary", "+ Přidat nález");
  addToggle.type = "button";
  addToggle.style.marginLeft = "auto";
  headerRow.append(addToggle);
  container.append(headerRow);

  const addForm = el("form", "card");
  addForm.hidden = true;
  const defaultPrefix = (data.journal_task_prefix || (data.key + "-")).toUpperCase();
  // Dalsi cislo = nejvetsi cislo kodu s timto prefixem + 1 (mezery v cislovani nevadi).
  let maxNum = 0;
  for (const row of all) {
    const code = String(row.code || "").toUpperCase();
    if (code.startsWith(defaultPrefix)) maxNum = Math.max(maxNum, parseInt(code.slice(defaultPrefix.length), 10) || 0);
  }
  const nextNum = String(maxNum + 1).padStart(2, "0");
  const fCode = document.createElement("input"); fCode.placeholder = "Kód (např. " + defaultPrefix + nextNum + ")"; fCode.defaultValue = fCode.value = defaultPrefix + nextNum;
  const fSection = document.createElement("select"); fillSelect(fSection, state.meta.sections, state.meta.project.default_section, null);
  const fModule = document.createElement("input"); fModule.placeholder = "Modul (id modulu z mapy)";
  const fPriority = document.createElement("select"); fillSelect(fPriority, state.meta.resources.findings.enums.priority, "high", null);
  const fTitle = document.createElement("input"); fTitle.placeholder = "Název nálezu"; fTitle.style.flex = "2";
  const fLoc = document.createElement("input"); fLoc.placeholder = "Místo v kódu (soubor:řádek)"; fLoc.style.width = "100%";
  const fText = document.createElement("textarea"); fText.rows = 3; fText.placeholder = "Popis problému, dopad, spouštěcí stav…"; fText.style.width = "100%";
  const fRem = document.createElement("textarea"); fRem.rows = 2; fRem.placeholder = "Navrhovaný způsob opravy…"; fRem.style.width = "100%";
  const r1 = el("div", "actions"); r1.append(fCode, fSection, fModule, fPriority, fTitle);
  const r2 = el("div", "actions"); r2.append(fLoc);
  const r3 = el("div", "actions"); r3.append(fText);
  const r4 = el("div", "actions"); r4.append(fRem);
  const r5 = el("div", "actions");
  const submitBtn = el("button", "primary", "Uložit nález"); submitBtn.type = "submit";
  const cancelBtn = el("button", "", "Zrušit"); cancelBtn.type = "button"; cancelBtn.onclick = () => { addForm.hidden = true; };
  r5.append(submitBtn, cancelBtn);
  addForm.append(r1, r2, r3, r4, r5);
  addForm.onsubmit = async (event) => {
    event.preventDefault();
    try {
      await api("POST", "findings", {
        code: fCode.value.trim(),
        section: fSection.value,
        module_id: fModule.value.trim(),
        priority: fPriority.value,
        status: "open",
        title: fTitle.value.trim(),
        location: fLoc.value.trim(),
        text: fText.value.trim(),
        remaining: fRem.value.trim(),
        source: data.key,   // autor = kdo nalez zadal (server doplni podle X-Actor)
      });
      addForm.hidden = true;
      renderPage();
    } catch (error) {
      r5.append(el("span", "tag s-error", error.message));
    }
  };
  addToggle.onclick = () => { addForm.hidden = !addForm.hidden; };
  container.append(addForm);

  const filterBar = el("div", "actions");
  const pageFilter = pageFilterFor(data.key);
  const statusChoices = [["all", "Všechny stavy"], ["active", "Aktivní (open/in_progress)"], ["fixed", "Opraveno / Ověřeno"], ["closed", "Vyvráceno / Wontfix / Duplicita"]];
  for (const [val, lbl] of statusChoices) {
    const b = el("button", pageFilter.status === val ? "primary" : "", lbl);
    b.type = "button";
    b.onclick = () => { pageFilter.status = val; renderPage(); };
    filterBar.append(b);
  }
  const prioChoices = [["all", "Všechny priority"], ["high", "Critical + High"], ["medium", "Medium"], ["low", "Low + Info"]];
  for (const [val, lbl] of prioChoices) {
    const b = el("button", pageFilter.priority === val ? "primary" : "", lbl);
    b.type = "button";
    b.onclick = () => { pageFilter.priority = val; renderPage(); };
    filterBar.append(b);
  }
  container.append(filterBar);

  const visible = all.filter((row) => {
    if (pageFilter.status === "active" && !["open", "in_progress", "partial", "regressed"].includes(row.status)) return false;
    if (pageFilter.status === "fixed" && !["fixed", "verified"].includes(row.status)) return false;
    if (pageFilter.status === "closed" && !["refuted", "wontfix", "duplicate"].includes(row.status)) return false;
    if (pageFilter.priority === "high" && !["critical", "high"].includes(row.priority)) return false;
    if (pageFilter.priority === "medium" && row.priority !== "medium") return false;
    if (pageFilter.priority === "low" && !["low", "info", "unrated"].includes(row.priority)) return false;
    return true;
  });

  if (!visible.length) {
    container.append(el("div", "hint", all.length ? "Žádný nález neodpovídá zvolenému filtru." : "Zatím žádné nálezy."));
    return;
  }
  for (const row of visible) container.append(renderPageFindingCard(row, () => renderPage()));
}

async function renderPage() {
  const content = $("content");
  content.replaceChildren();
  const data = await api("GET", "pages/" + encodeURIComponent(TABS[state.tab].page));
  for (const warning of data.warnings) content.append(el("div", "source", "⚠ " + warning));
  if (data.findings_view) {   // project.json pages[].findings: true
    content.append(el("div", "hint", "Nálezy se ukládají jednotlivě v DB orchestrátoru (/api/findings, zdroj „" + data.key + "“). Koordinátor i uživatel mohou ke každému zapsat vyjádření, způsob opravy a stav."));
    renderPageFindingsSection(data, content);
    if (data.markdown) {
      const details = document.createElement("details");
      details.className = "labeled";
      details.append(el("summary", "", "Přehledový protokol (" + data.path + ")"));
      const article = el("article", "doc-article");
      renderMarkdown(data.markdown, article, null);
      details.append(article);
      content.append(details);
    }
  } else {
    content.append(el("div", "hint", "Zdroj: " + data.path + " · mění ho jen koordinátor."));
    const article = el("article", "doc-article");
    renderMarkdown(data.markdown, article, null);
    content.append(article);
  }
  if (!data.journal_task_prefix) return;
  content.append(el("h2", "", "Záznamy deníku (úloha „" + data.journal_task_prefix + "…“): " + data.journal.length));
  if (!data.journal.length) { content.append(el("div", "hint", "Zatím žádné záznamy.")); return; }
  const table = el("table", "page-journal");
  const head = el("tr");
  for (const name of ["Čas", "Úsek", "Agent", "Úloha", "Záznam"]) head.append(el("th", "", name));
  table.append(head);
  for (const row of data.journal) {
    const line = el("tr");
    for (const value of [row.created_at || "", row.section || "", row.agent || "", row.task || "", row.text || ""]) line.append(el("td", "", String(value)));
    table.append(line);
  }
  content.append(table);
}

// Odkaz na prehledu: pocet poznatku a posledni tri.
async function rulesBlock() {
  const data = await api("GET", "rules");
  if (!data.path) return null;
  const block = el("div", "rules-line");
  const link = el("a", "", "Pravidla a poznatky (" + data.lessons.length + " poznatků)");
  link.href = "#";
  link.onclick = (event) => { event.preventDefault(); openGlobal("rules"); };
  block.append(link);
  const list = el("ul");
  for (const lesson of data.lessons.slice(-3).reverse()) list.append(el("li", "", lesson.date + " · " + lesson.lesson.replace(/\*\*/g, "") + " → " + lesson.consequence));
  block.append(list);
  return block;
}

// --- Plachty podle standardu: segmenty, porušeni, tabulka zavislosti ---------------

async function sailsPanel(selectPath) {
  const data = await api("GET", "sails");
  const panel = el("div", "sails-panel");
  if (!data.segments.length) {
    panel.append(el("div", "hint", "Plachty nového kódu: " + (data.note || "žádné") + "."));
    return panel;
  }
  const bar = el("div", "codemap-bar");
  bar.append(el("span", "hint", "Segmenty (" + data.generated_at + ", zdroj " + data.source + "):"));
  for (const segment of data.segments) {
    const button = el("button", diagrams.path === segment.file ? "primary" : "", segment.title);
    button.type = "button";
    button.onclick = () => selectPath(segment.file);
    bar.append(button);
  }
  panel.append(bar);
  const violations = data.violations || {};
  const count = (violations.cycles || []).length + (violations.forbidden || []).length + (violations.drift || []).length;
  const block = el("details", "related");
  block.append(el("summary", "", "Porušení (" + count + ")"));
  const segmentOf = new Map(data.nodes.map((n) => [n.id, n.section]));
  const goTo = (moduleId) => {
    const segment = data.segments.find((s) => s.modules.includes(moduleId));
    const link = el("a", "", moduleId);
    link.href = "#";
    link.onclick = (event) => { event.preventDefault(); if (segment) selectPath(segment.file); };
    return link;
  };
  for (const group of violations.cycles || []) {
    const line = el("div", "source", "Cyklus: ");
    group.forEach((id, i) => { if (i) line.append(" → "); line.append(goTo(id)); });
    block.append(line);
  }
  for (const edge of violations.forbidden || []) {
    const line = el("div", "source", "Zakázaný směr vrstev: ");
    line.append(goTo(edge.from), " (" + edge.from_layer + ") → ", goTo(edge.to), " (" + edge.to_layer + ")");
    block.append(line);
  }
  for (const item of violations.drift || []) {
    const line = el("div", "source", "Drift @depends: ");
    line.append(goTo(item.module), " · " + item.file + " · chybí v @depends: " + (item.missing || []).join(", ") +
      " · navíc v @depends: " + (item.extra || []).join(", "));
    block.append(line);
  }
  if (!count) block.append(el("div", "empty", "Žádné porušení."));
  panel.append(block);
  // Tabulka "zavisi na / pouzivaji ho" (stejny tvar jako zalozka Knihovna).
  const tableBlock = el("details", "related");
  tableBlock.append(el("summary", "", "Moduly: závisí na / používají ho (" + data.nodes.length + ")"));
  const search = document.createElement("input");
  search.placeholder = "Hledat modul…";
  const wrap = el("div", "md-table-wrap");
  const fill = () => {
    const needle = search.value.toLowerCase();
    const table = el("table", "md-table repo-table");
    const head = el("tr");
    for (const label of ["Modul", "Úsek", "Vrstva", "Závisí na", "Používají ho", "ithaca-lib"]) head.append(el("th", "", label));
    table.append(head);
    for (const node of data.nodes) {
      const text = [node.id, node.section, node.layer, ...node.depends_on, ...node.used_by, ...node.library].join(" ").toLowerCase();
      if (needle && !text.includes(needle)) continue;
      const row = el("tr");
      const name = el("td");
      const link = el("a", "", node.id);
      link.href = "#";
      link.onclick = (event) => { event.preventDefault(); openModule(node.id, segmentOf.get(node.id) || ""); };
      name.append(link);
      row.append(name, el("td", "", node.section), el("td", "", node.layer), el("td", "", node.depends_on.join(", ")),
        el("td", "", node.used_by.join(", ")), el("td", "", node.library.join(", ")));
      table.append(row);
    }
    wrap.replaceChildren(table);
  };
  search.oninput = fill;
  fill();
  tableBlock.append(search, wrap);
  panel.append(tableBlock);
  return panel;
}

// --- Zalozka Poznamky: rychle poznamky a odkazy uzivatele (posts kind=note, links) ---

const notesState = { section: "", search: "", hideDone: true, editing: "" };

// Klikatelny je jen odkaz http(s); jine schema (javascript:, file:, ...) zustane textem.
function safeLink(url, label) {
  let parsed = null;
  try { parsed = new URL(url); } catch (error) { parsed = null; }
  if (!parsed || !["http:", "https:"].includes(parsed.protocol)) return el("span", "note-url", label || url);
  const link = el("a", "note-url", label || url);
  link.href = parsed.href;
  link.target = "_blank";
  link.rel = "noopener noreferrer";
  return link;
}

function notesForm() {
  const form = el("form", "mockup-form notes-form");
  form.id = "notes-form";
  const text = document.createElement("textarea");
  text.name = "text";
  text.placeholder = "Poznámka (text) – např. co si zapamatovat, odkaz na stránku projektu…";
  const url = document.createElement("input");
  url.name = "url";
  url.placeholder = "URL (volitelně; s URL se uloží jako odkaz)";
  const title = document.createElement("input");
  title.name = "title";
  title.placeholder = "Název odkazu (volitelně)";
  const section = document.createElement("select");
  section.name = "section";
  fillSelect(section, state.meta.sections, state.meta.project.default_section, null);
  const save = el("button", "primary", "Uložit poznámku");
  save.type = "submit";
  const status = el("span", "hint", "");
  const warning = el("div", "notes-warning", "Sem nepatří hesla, klíče ani tokeny – poznámky nejde smazat.");
  form.append(warning, text, url, title, section, save, status);
  form.onsubmit = async (event) => {
    event.preventDefault();
    const body = { section: section.value };
    const link = url.value.trim();
    if (!text.value.trim() && !link) { status.textContent = "Chybí text nebo URL."; return; }
    try {
      if (link) await api("POST", "links", Object.assign(body, { title: title.value.trim() || link, url: link, text: text.value.trim(), author: "user" }));
      else await api("POST", "posts", Object.assign(body, { kind: "note", text: text.value.trim(), author: "user" }));
      text.value = ""; url.value = ""; title.value = "";
      await refresh();
    } catch (error) {
      status.textContent = "Chyba: " + error.message;
    }
  };
  return form;
}

function noteCard(item) {
  const key = item.resource + ":" + item.row.id;
  const row = item.row;
  const done = row.status === "done";
  const card = el("article", "card" + (done ? " note-done" : ""));
  card.id = "note-" + item.resource + "-" + row.id;
  const head = el("div", "head");
  head.append(el("span", "tag section", row.section), el("span", "tag", item.resource === "links" ? "odkaz" : "poznámka"));
  if (row.pinned) head.append(el("span", "tag pinned", "📌 připnuto"));
  if (done) head.append(el("span", "tag s-done", "hotovo"));
  head.append(el("span", "meta", row.created_at + " · " + (row.author || "")));
  card.append(head);
  if (item.resource === "links") {
    const line = el("div", "note-link");
    line.append(safeLink(row.url, row.title));
    if (row.title && row.title !== row.url) line.append(el("span", "hint", " " + row.url));
    card.append(line);
  }
  const patch = async (body) => {
    try { await api("PATCH", item.resource + "/" + row.id, body); notesState.editing = ""; await refresh(); }
    catch (error) { card.append(el("div", "source", "Chyba: " + error.message)); }
  };
  if (notesState.editing === key) {
    const editor = document.createElement("textarea");
    editor.value = row.text || "";
    editor.defaultValue = row.text || "";
    const save = el("button", "primary", "Uložit text");
    save.type = "button";
    save.onclick = () => patch({ text: editor.value });
    const cancel = el("button", "", "Zrušit");
    cancel.type = "button";
    cancel.onclick = () => { notesState.editing = ""; renderNotes(); };
    card.append(editor, save, cancel);
    return card;
  }
  if (row.text) card.append(el("div", "note-text", row.text));
  const actions = el("div", "actions");
  const edit = el("button", "", "Upravit text");
  edit.type = "button";
  edit.onclick = () => { notesState.editing = key; renderNotes(); };
  const toggle = el("button", "", done ? "Znovu aktivní" : "Hotovo");
  toggle.type = "button";
  toggle.onclick = () => patch({ status: done ? (item.resource === "links" ? "active" : "new") : "done" });
  const pin = el("button", "", row.pinned ? "Odepnout" : "Připnout");
  pin.type = "button";
  pin.onclick = () => patch({ pinned: row.pinned ? 0 : 1 });
  actions.append(edit, toggle, pin);
  card.append(actions);
  return card;
}

async function renderNotes() {
  const content = $("content");
  const [posts, links] = await Promise.all([api("GET", "posts?kind=note&limit=1000"), api("GET", "links?limit=1000")]);
  // Formular se zachova i pri prekresleni seznamu (rozepsany text se neztrati).
  let form = $("notes-form");
  if (!form || !content.contains(form)) {
    content.replaceChildren();
    form = notesForm();
    content.append(form);
  }
  let bar = $("notes-bar");
  if (!bar) {
    bar = el("div", "codemap-bar");
    bar.id = "notes-bar";
    const section = document.createElement("select");
    fillSelect(section, state.meta.sections, notesState.section, "všechny úseky");
    section.onchange = () => { notesState.section = section.value; renderNotes(); };
    const search = document.createElement("input");
    search.placeholder = "Hledat…";
    search.value = notesState.search;
    search.defaultValue = notesState.search;  // hledani neni rozepsany text (neblokuje obnoveni)
    search.oninput = () => { notesState.search = search.value; search.defaultValue = search.value; renderNotes(); };
    const hide = el("label", "", " skrýt hotové");
    const box = document.createElement("input");
    box.type = "checkbox";
    box.checked = notesState.hideDone;
    box.onchange = () => { notesState.hideDone = box.checked; renderNotes(); };
    hide.prepend(box);
    bar.append(section, search, hide);
    content.append(bar);
  }
  let list = $("notes-list");
  if (!list) {
    list = el("div");
    list.id = "notes-list";
    content.append(list);
  }
  const needle = notesState.search.toLowerCase();
  const items = posts.map((row) => ({ resource: "posts", row })).concat(links.map((row) => ({ resource: "links", row })))
    .filter(({ row }) => !notesState.section || row.section === notesState.section)
    .filter(({ row }) => !notesState.hideDone || row.status !== "done")
    .filter(({ row }) => !needle || [row.text, row.title, row.url].join(" ").toLowerCase().includes(needle))
    .sort((a, b) => (b.row.pinned || 0) - (a.row.pinned || 0) ||
      (b.row.created_at || "").localeCompare(a.row.created_at || "") || b.row.id - a.row.id);
  const cards = items.map(noteCard);
  if (!cards.length) cards.push(el("div", "empty", "Žádné poznámky."));
  list.replaceChildren(...cards);
}

// --- Zalozka GUI design: dokumenty designu, zavazny mockup, obrazovky a shoda GUI ---

const guiState = { app: "", screen: "" };

// Ukazka design systemu: stranka ze serveru (design-tokens.css zavazneho mockupu) v iframe bez allow-same-origin.
function guiShowcase(app) {
  const block = el("details", "related gui-showcase");
  block.open = true;
  block.append(el("summary", "", "Design systém " + app.title + " – živá ukázka (" + (app.design.source || "–") + ")"));
  if (!app.design.tokens) {
    block.append(el("div", "empty", "design-tokens.css ve složce závazného mockupu " + (app.mockup || "–") + " není zkopírován (spusť generátor orchestrator/mockups.py)."));
    return block;
  }
  const frame = el("iframe", "gui-showcase-frame");
  frame.setAttribute("sandbox", "allow-scripts");
  frame.setAttribute("title", "Design systém " + app.title);
  frame.src = "/api/gui/" + encodeURIComponent(app.id) + "/tokens";
  block.append(frame);
  return block;
}

// Dokumenty zalozky GUI design: pismo mockupu (--nm-font-sans/mono) a vzorek u kazde barvy.
function guiDocumentStyle(container, design) {
  const fonts = (design && design.fonts) || {};
  if (fonts.sans) container.style.setProperty("--gui-font-sans", fonts.sans);
  if (fonts.mono) container.style.setProperty("--gui-font-mono", fonts.mono);
}

function guiDocument(document_) {
  const block = el("details", "related");
  block.open = document_.exists;
  block.append(el("summary", "", document_.title + (document_.exists ? "" : " – připravuje se")));
  if (!document_.exists) {
    block.append(el("div", "empty", "Dokument se připravuje (" + document_.path + ")."));
    return block;
  }
  const article = el("article", "doc-article");
  renderMarkdown(document_.markdown, article, null);
  if (window.ColorChips) window.ColorChips.addChips(article);
  block.append(el("div", "md-source", document_.path), article);
  return block;
}

function guiConformance(screens) {
  const totals = {};
  for (const screen of screens) {
    for (const [platform, cell] of Object.entries(screen.cells)) {
      const bucket = totals[platform] || (totals[platform] = { match: 0, deviation: 0, missing: 0, pending: 0, stale: 0 });
      bucket[cell.state] = (bucket[cell.state] || 0) + 1;
    }
  }
  const line = el("div", "goal-line", "Shoda GUI: ");
  const parts = Object.entries(totals).map(([platform, b]) =>
    platform + " – shoda " + b.match + ", odchylka " + b.deviation + ", chybí snímek " + b.missing + ", čeká na revizi " + (b.pending + b.stale));
  line.append(parts.length ? parts.join(" · ") : "žádné obrazovky v katalogu");
  return line;
}

async function renderGui() {
  const content = $("content");
  content.replaceChildren();
  const [data, screenData, mockupData] = await Promise.all([api("GET", "gui"), api("GET", "screens"), api("GET", "mockups")]);
  for (const warning of data.warnings) content.append(el("div", "source", "⚠ " + warning));
  if (!data.applications.length) { content.append(el("div", "empty", "Žádná aplikace v gui.applications (project.json).")); return; }
  if (!data.applications.some((a) => a.id === guiState.app)) guiState.app = data.applications[0].id;
  const app = data.applications.find((a) => a.id === guiState.app);
  const bar = el("div", "codemap-bar");
  for (const item of data.applications) {
    const button = el("button", item.id === app.id ? "primary" : "", item.title);
    button.type = "button";
    button.onclick = () => { guiState.app = item.id; guiState.screen = ""; renderGui(); };
    bar.append(button);
  }
  const archive = el("a", "", "Archiv variant (nezávazné) →");
  archive.href = "#";
  archive.onclick = (event) => { event.preventDefault(); openSection(app.section, "mockups"); };
  const page = el("a", "", "Úsek " + app.section + " →");
  page.href = "#";
  page.onclick = (event) => { event.preventDefault(); openSection(app.section); };
  bar.append(archive, page);
  content.append(bar);
  const screens = screenData.screens.filter((s) => s.section === app.section || s.application === app.id);
  content.append(guiConformance(screens));
  if (app.design) content.append(guiShowcase(app));

  const layout = el("div", "gui-layout");
  const left = el("div", "gui-mockup");
  // Stav otevreni pohledu nad mockupem (po kliknuti na obrazovku se stranka posune k mockupu).
  const openStatus = el("div", "hint", "");
  openStatus.id = "gui-open-status";
  const copied = mockupData.mockups.find((m) => m.variant + "/" + m.page === app.mockup && m.copied);
  if (app.mockup && copied) {
    left.append(el("div", "source", "Závazný mockup " + app.mockup + (copied.binding ? "" : " (POZOR: v mockups není označen jako závazný)")));
    left.append(openStatus);
    const [variant, file] = app.mockup.split("/");
    mockupState.frame = mockupFrame(variant, file, app.section);
    left.append(mockupState.frame);
  } else {
    left.append(el("div", "empty", "Mockup " + (app.mockup || "–") + " není zkopírován (spusť generátor orchestrator/mockups.py)."));
  }
  const right = el("div", "gui-screens");
  right.append(el("h2", "", "Obrazovky (" + screens.length + ")"));
  if (!screens.length) right.append(el("div", "empty", "Katalog obrazovek je prázdný (docs/screens.md)."));
  // Karty obrazovek pod mockupem v mrizce (mockup ma celou sirku).
  const cards = el("div", "gui-screen-cards");
  right.append(cards);
  for (const screen of screens) {
    const card = el("article", "card" + (screen.id === guiState.screen ? " selected" : ""));
    const head = el("div", "head");
    head.append(el("span", "title", screen.id + " · " + screen.title));
    for (const [platform, cell] of Object.entries(screen.cells)) head.append(el("span", "tag feature g-" + cell.state, platform + ": " + (SCREEN_STATES[cell.state] || cell.state)));
    card.append(head);
    card.append(el("div", "source", "Pohled: " + [screen.view, screen.mode, screen.theme].filter(Boolean).join(" · ") +
      " · mockup " + screen.mockup));
    if (screen.features.length) card.append(el("div", "source", "Funkce: " + screen.features.join(", ")));
    if (screen.modules.length) {
      const line = el("div", "source", "Moduly: ");
      screen.modules.forEach((id, index) => {
        if (index) line.append(", ");
        const link = el("a", "", id);
        link.href = "#";
        link.onclick = (event) => { event.preventDefault(); event.stopPropagation(); openModule(id, app.section); };
        line.append(link);
      });
      card.append(line);
    }
    card.onclick = () => {
      guiState.screen = screen.id;
      for (const other of right.querySelectorAll(".card")) other.classList.remove("selected");
      card.classList.add("selected");
      openStatus.textContent = "Otevírám pohled „" + screen.view + "“ v mockupu…";
      if (mockupState.frame && screen.mockup === app.mockup) {
        mockupState.frame.contentWindow.postMessage({ type: "ithaca-mockup-open", payload: { view: screen.view, mode: screen.mode, theme: screen.theme } }, "*");
        left.scrollIntoView({ behavior: "smooth", block: "start" });
      } else {
        openStatus.textContent = "Obrazovka je v jiném mockupu (" + screen.mockup + "); otevřete ho v archivu variant.";
      }
    };
    cards.append(card);
  }
  layout.append(left, right);
  content.append(layout);
  content.append(el("h2", "", "Dokumenty designu"));
  const docs = el("div", "gui-docs");
  guiDocumentStyle(docs, app.design);
  for (const document_ of data.documents.concat(app.documents)) docs.append(guiDocument(document_));
  content.append(docs);
}

// --- Zalozka Dokumentace ------------------------------------------------------

const documents = { list: null, root: "", path: "", filter: "" };

function joinRelative(base, relative) {
  const parts = base.split("/").slice(0, -1);
  for (const part of relative.split("/")) {
    if (part === "..") parts.pop();
    else if (part && part !== ".") parts.push(part);
  }
  return parts.join("/");
}

async function showDocument(article) {
  article.replaceChildren(el("div", "empty", "Načítám…"));
  const entry = (documents.list || []).find((d) => d.root === documents.root && d.path === documents.path);
  if (entry && entry.kind === "html") {
    // HTML jen v iframe se sandboxem bez skriptu; server navic posila CSP sandbox.
    const frame = document.createElement("iframe");
    frame.className = "doc-frame";
    frame.setAttribute("sandbox", "");
    frame.setAttribute("referrerpolicy", "no-referrer");
    frame.src = "/api/documents/" + encodeURIComponent(documents.root) + "/raw?" + new URLSearchParams({ path: documents.path }).toString();
    article.replaceChildren(el("div", "md-source", documents.root + " / " + documents.path + " (HTML, bez skriptů)"), frame);
    return;
  }
  try {
    const params = new URLSearchParams({ path: documents.path });
    const data = await api("GET", "documents/" + encodeURIComponent(documents.root) + "?" + params.toString());
    article.replaceChildren(el("div", "md-source", documents.root + " / " + data.path));
    const context = {
      open: (relative) => {
        documents.path = joinRelative(documents.path, relative);
        showDocument(article);
        markActiveDocument();
      },
    };
    renderMarkdown(data.markdown, article, context);
  } catch (error) {
    article.replaceChildren(el("div", "empty", "Dokument nelze otevřít: " + error.message));
  }
}

function markActiveDocument() {
  for (const node of document.querySelectorAll(".doc-list button")) {
    node.classList.toggle("active", node.dataset.root === documents.root && node.dataset.path === documents.path);
  }
}

async function renderDocuments() {
  const content = $("content");
  content.replaceChildren();
  documents.list = await api("GET", "documents");
  if (!documents.list.length) {
    content.append(el("div", "empty", "Žádná dokumentace (zkontroluj document_roots v project.json)."));
    return;
  }
  if (!documents.list.some((d) => d.root === documents.root && d.path === documents.path)) {
    documents.root = documents.list[0].root;
    documents.path = documents.list[0].path;
  }
  const layout = el("div", "doc-layout");
  const side = el("aside", "doc-list");
  const filter = document.createElement("input");
  filter.placeholder = "Hledat v názvech…";
  filter.value = documents.filter;
  const holder = el("div");
  const article = el("article", "doc-article");
  const fillList = () => {
    holder.replaceChildren();
    const needle = documents.filter.toLowerCase();
    let root = null;
    for (const item of documents.list) {
      const label = item.title + " " + item.path;
      if (needle && !label.toLowerCase().includes(needle)) continue;
      if (item.root !== root) { root = item.root; holder.append(el("h2", "", root)); }
      const button = el("button", "", item.title);
      button.type = "button";
      button.title = item.path;
      button.dataset.root = item.root;
      button.dataset.path = item.path;
      button.onclick = () => { documents.root = item.root; documents.path = item.path; markActiveDocument(); showDocument(article); };
      holder.append(button);
    }
    markActiveDocument();
  };
  filter.oninput = () => { documents.filter = filter.value; fillList(); };
  side.append(filter, holder);
  layout.append(side, article);
  content.append(layout);
  fillList();
  await showDocument(article);
}

// --- Zalozka Plachty: velke SVG mapy s posunem a zoomem ------------------------

const diagrams = { list: null, path: "", zoom: 1, x: 0, y: 0 };

function applyDiagramView(image, label) {
  image.style.transform = "translate(" + diagrams.x + "px, " + diagrams.y + "px) scale(" + diagrams.zoom + ")";
  label.textContent = Math.round(diagrams.zoom * 100) + " %";
}

async function renderDiagrams() {
  const content = $("content");
  content.replaceChildren();
  diagrams.list = await api("GET", "diagrams");
  if (!diagrams.list.length) {
    content.append(el("div", "empty", "Žádná plachta. SVG mapy patří do <data-dir>/diagrams/ (viz import projektu)."));
    return;
  }
  diagrams.list.sort((a, b) => Number(b.path.startsWith("sails/")) - Number(a.path.startsWith("sails/")));
  if (!diagrams.list.some((d) => d.path === diagrams.path)) diagrams.path = diagrams.list[0].path;
  const bar = el("div", "codemap-bar");
  const select = document.createElement("select");
  let group = null;
  let groupName = null;
  for (const item of diagrams.list) {
    // Plachty podle standardu (sails/) zvlast, ostatni jsou archiv stareho kodu.
    const folder = item.path.startsWith("sails/") ? "Standard – nový kód" : "Archiv – starý kód: " + (item.path.includes("/") ? item.path.split("/")[0] : "přehled");
    if (folder !== groupName) {
      groupName = folder;
      group = document.createElement("optgroup");
      group.label = folder;
      select.append(group);
    }
    const option = el("option", "", item.path + " (" + Math.round(item.size / 1024) + " kB)");
    option.value = item.path;
    group.append(option);
  }
  select.value = diagrams.path;
  const viewport = el("div", "diagram-viewport");
  const image = document.createElement("img");
  image.alt = diagrams.path;
  image.draggable = false;
  viewport.append(image);
  const zoomLabel = el("span", "", "100 %");
  const fileUrl = () => "/api/diagrams/file?" + new URLSearchParams({ path: diagrams.path }).toString();
  const fit = () => {
    const width = image.naturalWidth || 1;
    const height = image.naturalHeight || 1;
    diagrams.zoom = Math.min(viewport.clientWidth / width, viewport.clientHeight / height, 1);
    diagrams.x = (viewport.clientWidth - width * diagrams.zoom) / 2;
    diagrams.y = (viewport.clientHeight - height * diagrams.zoom) / 2;
    applyDiagramView(image, zoomLabel);
  };
  const zoomAt = (factor, pointX, pointY) => {
    const next = Math.min(8, Math.max(0.05, diagrams.zoom * factor));
    diagrams.x = pointX - (pointX - diagrams.x) * (next / diagrams.zoom);
    diagrams.y = pointY - (pointY - diagrams.y) * (next / diagrams.zoom);
    diagrams.zoom = next;
    applyDiagramView(image, zoomLabel);
  };
  const load = () => {
    image.onload = fit;
    image.onerror = () => viewport.replaceChildren(el("div", "empty", "Plachtu nelze načíst: " + diagrams.path));
    image.src = fileUrl();
    open.href = fileUrl();
  };
  const button = (label, handler) => {
    const node = el("button", "", label);
    node.type = "button";
    node.onclick = handler;
    return node;
  };
  const open = el("a", "", "Otevřít samostatně");
  open.target = "_blank";
  open.rel = "noopener noreferrer";
  select.onchange = () => { diagrams.path = select.value; load(); };
  const center = () => [viewport.clientWidth / 2, viewport.clientHeight / 2];
  bar.append(select, button("−", () => zoomAt(1 / 1.25, ...center())), zoomLabel,
    button("+", () => zoomAt(1.25, ...center())), button("Celá", fit),
    button("1:1", () => zoomAt(1 / diagrams.zoom, ...center())), open,
    el("span", "hint", "Kolečko = zoom, tažení = posun."), button("Mapy kódu (Mermaid) →", () => { state.tab = "codemap"; refresh(); }));
  viewport.onwheel = (event) => {
    event.preventDefault();
    const box = viewport.getBoundingClientRect();
    zoomAt(event.deltaY < 0 ? 1.15 : 1 / 1.15, event.clientX - box.left, event.clientY - box.top);
  };
  viewport.onpointerdown = (event) => {
    const startX = event.clientX - diagrams.x;
    const startY = event.clientY - diagrams.y;
    viewport.setPointerCapture(event.pointerId);
    viewport.onpointermove = (move) => {
      diagrams.x = move.clientX - startX;
      diagrams.y = move.clientY - startY;
      applyDiagramView(image, zoomLabel);
    };
  };
  viewport.onpointerup = () => { viewport.onpointermove = null; };
  content.append(bar, viewport);
  load();
  const panel = await sailsPanel((path) => { diagrams.path = path; renderDiagrams(); });
  content.append(panel);
}
