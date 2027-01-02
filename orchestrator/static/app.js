// @component orchestrator/gui
// @purpose WebGUI tabule: zalozky, formulare, galerie, mapa kodu.
// @depends -
//
// WebGUI orchestratoru: cisty JavaScript bez build kroku.
// Stranka jen cte a zapisuje pres REST API; agenty nespousti.
// Veskery text z databaze se vklada pres textContent (zadne innerHTML), aby nesel podstrcit HTML.

"use strict";

// Zalozky: klic -> popis. "resource" odpovida ceste /api/<resource>.
const TABS = {
  overview: { label: "Přehled" },
  streams: { label: "Roadmapa", resource: "streams", title: "title", extraFilter: "status", add: ["section", "title", "text", "status", "agent", "progress"] },
  journal: { label: "Deník", resource: "journal", title: "task", extraFilter: "agent", add: ["agent", "section", "task", "status", "text"] },
  posts: { label: "Posty", resource: "posts", title: null, extraFilter: "kind", add: ["kind", "section", "text"] },
  backlog: { label: "Úkoly a otázky", resource: "backlog", title: "title", extraFilter: "status", add: ["kind", "section", "title", "text", "priority", "blocking"] },
  "api-items": { label: "API a rizika", resource: "api-items", title: "title", extraFilter: "kind", add: ["section", "kind", "title", "text"] },
  decisions: { label: "Rozhodnutí", resource: "decisions", title: "title", extraFilter: "kind", add: ["kind", "section", "decided_by", "supersedes", "title", "text"] },
  previews: { label: "Náhledy", resource: "previews", title: "title", extraFilter: null, add: ["section", "step", "title", "path", "text", "metrics"] },
  links: { label: "Odkazy", resource: "links", title: "title", extraFilter: null, add: ["section", "title", "url", "text"] },
  codemap: { label: "Mapa kódu" },
  docs: { label: "Dokumentace API" },
};

const LABELS = {
  agent: "Agent", section: "Úsek", task: "Úkol", status: "Stav", text: "Text", kind: "Druh",
  step: "Krok", path: "Cesta k obrázku (absolutní)", metrics: "Čísla (před → po)",
  url: "Adresa (URL nebo cesta)", title: "Název", priority: "Priorita (1 = nejvyšší)", blocking: "Blokující (0/1)",
  decided_by: "Rozhodl", supersedes: "Nahrazuje rozhodnutí č. (volitelně)",
};

// Zdroje, u kterych stitek a filtr stavu ukazuji cesky popisek (RefreshLogic.statusLabel).
const LABELED_STATUS = ["backlog", "findings"];
// Karty s rozbalovaci historii zmen (GET /api/<zdroj>/<id>/history).
const HISTORY_RESOURCES = ["backlog", "contracts", "findings", "feedback"];

const state = { tab: "overview", meta: null, counts: {}, section: "", extra: "" };

const $ = (id) => document.getElementById(id);

// Vytvori prvek s textem a tridou.
function el(tag, className, text) {
  const node = document.createElement(tag);
  if (className) node.className = className;
  if (text !== undefined && text !== null) node.textContent = String(text);
  return node;
}

// Volani API; zapisy z GUI se oznacuji jako "user", aby je poznal klient "wait".
async function api(method, path, body) {
  const response = await fetch("/api/" + path, {
    method,
    headers: { "Content-Type": "application/json", "X-Actor": "user" },
    body: body === undefined ? undefined : JSON.stringify(body),
  });
  const data = await response.json();
  if (!response.ok) throw new Error(data.error || response.statusText);
  return data;
}

function renderTabs() {
  const nav = $("tabs");
  nav.replaceChildren();
  // Globalni navigace je uzsi (state.nav, viz applyProject); ostatni zalozky jsou na strance useku.
  for (const key of state.nav) {
    const tab = TABS[key];
    const active = key === "sections" ? Boolean(state.pageSection) || state.tab === "sections" : !state.pageSection && (key === state.tab || (key === "diagrams" && state.tab === "codemap"));
    const button = el("button", (active ? "active" : "") + (tab.highlight ? " nav-highlight" : ""), tab.label);
    button.type = "button";
    if (tab.resource && state.counts[tab.resource] !== undefined) {
      button.append(el("span", "count", state.counts[tab.resource]));
    }
    button.onclick = () => {
      RefreshLogic.rememberDrafts(document, state);
      if (state.pageSection) { state.pageSection = ""; state.section = ""; }
      state.tab = key; state.extra = ""; $("add-form").hidden = true; if (window.ITHACA_HUD3D) window.ITHACA_HUD3D.initControls();
      refresh();
    };
    nav.append(button);
  }
}

// labelOf (volitelne): popisek hodnoty; hodnota volby zustava surova.
function fillSelect(select, values, current, allLabel, labelOf) {
  select.replaceChildren();
  if (allLabel) {
    const all = el("option", "", allLabel);
    all.value = "";
    select.append(all);
  }
  for (const value of values) {
    const option = el("option", "", labelOf ? labelOf(value) : value);
    option.value = value;
    select.append(option);
  }
  select.value = current;
}

function renderToolbar() {
  const tab = TABS[state.tab];
  $("toolbar").hidden = !tab.resource;
  if (!tab.resource) return;
  fillSelect($("filter-section"), state.meta.sections, state.section, "všechny");
  // Na strance useku je usek dany strankou.
  $("filter-section").parentElement.hidden = Boolean(state.pageSection);
  // Zdroje plnene jen generatory (brany) nemaji formular.
  $("add-button").hidden = !tab.add || !tab.add.length;
  // U useku ukazat i vlastnika (agenta).
  const owners = state.meta.project.owners;
  for (const option of $("filter-section").options) if (owners[option.value]) option.textContent += " · " + owners[option.value];
  const enums = state.meta.resources[tab.resource].enums;
  const values = enums[tab.extraFilter];
  $("filter-extra-label").hidden = !values;
  if (values) {
    $("filter-extra-name").textContent = LABELS[tab.extraFilter] || tab.extraFilter;
    const labeled = tab.extraFilter === "status" && LABELED_STATUS.includes(tab.resource);
    fillSelect($("filter-extra"), values, state.extra, "vše", labeled ? (value) => RefreshLogic.statusLabel(tab.resource, value) : null);
  }
}

// Formular pro novy zaznam se sklada z popisu poli (meta), aby drzel krok se serverem.
function renderAddForm() {
  const tab = TABS[state.tab];
  const form = $("add-form");
  form.replaceChildren();
  const enums = state.meta.resources[tab.resource].enums;
  const row = el("div", "row");
  let textArea = null;
  for (const field of tab.add) {
    const label = el("label", field === "text" || field === "title" ? "wide" : "", LABELS[field] || field);
    let input;
    if (enums[field]) {
      input = document.createElement("select");
      // Stav "duplicate" ve formulari neni: server k nemu vyzaduje replaced_by.
      const choices = field === "status" ? enums[field].filter((value) => value !== "duplicate") : enums[field];
      const labeled = field === "status" && LABELED_STATUS.includes(tab.resource);
      fillSelect(input, choices, choices[0], null, labeled ? (value) => RefreshLogic.statusLabel(tab.resource, value) : null);
      if (field === "section" && state.section) input.value = state.section;
      // Rozhodnuti zapsane ve webu udelal uzivatel (pole jde nastavit jen pri vytvoreni).
      if (field === "decided_by" && enums[field].includes("user")) input.value = "user";
    } else if (field === "text") {
      input = document.createElement("textarea");
      textArea = input;
    } else {
      input = document.createElement("input");
      if (field === "priority") input.value = "2";
      if (field === "blocking") input.value = "0";
      if (field === "agent" || field === "decided_by") input.value = "user";
    }
    input.name = field;
    label.append(input);
    row.append(label);
  }
  form.append(row);
  const buttons = el("div", "row");
  const save = el("button", "primary", "Uložit");
  save.type = "submit";
  const cancel = el("button", "", "Zrušit");
  cancel.type = "button";
  cancel.onclick = () => { form.hidden = true; };
  buttons.append(save, cancel);
  form.append(buttons);
  form.onsubmit = async (event) => {
    event.preventDefault();
    const body = {};
    for (const field of tab.add) {
      const value = form.elements[field].value;
      // Nepovinny odkaz na nahrazovane rozhodnuti: prazdne pole se neposila.
      if (field === "supersedes" && !value.trim()) continue;
      body[field] = ["priority", "blocking", "supersedes", "progress"].includes(field) ? Number(value) : value;
    }
    if (["backlog", "api-items", "decisions", "links", "previews", "findings", "contracts", "feedback", "checks"].includes(tab.resource)) body.author = "user";
    try {
      await api("POST", tab.resource, body);
      form.hidden = true;
      if (window.ITHACA_HUD3D) window.ITHACA_HUD3D.initControls();
refresh();
    } catch (error) {
      alertInline(form, error.message);
    }
  };
  if (textArea) textArea.focus();
}

function alertInline(parent, message) {
  const old = parent.querySelector(".tag.s-error");
  if (old) old.remove();
  parent.append(el("span", "tag s-error", message));
}

// Rozbalovaci historie zmen zaznamu; nacita se az po rozbaleni. Klic (data-key) drzi rozbaleni
// pri prekresleni u jedne karty, i kdyz maji vsechny karty stejny souhrn.
function historyBlock(resource, row) {
  const details = el("details", "labeled history");
  details.dataset.key = "history:" + resource + ":" + row.id;
  details.append(el("summary", "", "Historie"));
  const list = el("div", "history-list");
  details.append(list);
  details.ontoggle = async () => {
    if (!details.open) return;
    list.replaceChildren(el("div", "source", "načítám…"));
    try {
      const changes = await api("GET", resource + "/" + row.id + "/history");
      list.replaceChildren();
      if (!Array.isArray(changes) || !changes.length) { list.append(el("div", "source", "Zatím žádná změna.")); return; }
      for (const change of changes) list.append(el("div", "source", RefreshLogic.historyLine(change)));
    } catch (error) {
      list.replaceChildren(el("div", "source", "Historii nelze načíst: " + error.message));
    }
  };
  return details;
}

// Jedna karta zaznamu; akce se lisi podle zdroje. Nova pole (commit, replaced_by, decided_by, ...)
// se ukazuji jen kdyz je radek ma, aby se vykreslily i starsi radky.
function renderCard(resource, row) {
  const tab = TABS[resource];
  const superseded = RefreshLogic.supersededText(row);
  // "nahrazeno #N" jen u duplicity: znovu otevreny zaznam si replaced_by muze nechat, ale ztlumeny byt nema.
  const duplicate = row.status === "duplicate";
  const replaced = duplicate ? RefreshLogic.replacedText(row) : "";
  const muted = superseded || duplicate;
  const card = el("article", "card" + (row.blocking ? " blocking" : "") + (muted ? " superseded" : ""));
  const head = el("div", "head");
  head.append(el("span", "tag section", row.section));
  if (row.kind) head.append(el("span", "tag k-" + row.kind, row.kind));
  if (row.status) head.append(el("span", "tag s-" + row.status, LABELED_STATUS.includes(resource) ? RefreshLogic.statusLabel(resource, row.status) : row.status));
  if (row.blocking) head.append(el("span", "tag blocking", "blokuje"));
  if (row.agent) head.append(el("span", "tag", row.agent));
  if (resource === "decisions") {
    if (row.decided_by) head.append(el("span", "tag", RefreshLogic.decidedByText(row)));
    if (RefreshLogic.supersedesText(row)) head.append(el("span", "tag", RefreshLogic.supersedesText(row)));
    if (superseded) head.append(el("span", "tag s-duplicate", superseded));
  }
  if (replaced) head.append(el("span", "tag s-duplicate", replaced));
  if (tab.title && row[tab.title]) head.append(el("span", "title", row[tab.title]));
  const who = row.author ? row.author + " · " : "";
  head.append(el("span", "meta", "#" + row.id + " · " + who + row.created_at));
  card.append(head);
  if (resource === "previews") {
    // Obrazek nahledu; klik otevre plnou velikost v nove karte.
    if (row.step) head.insertBefore(el("span", "tag", row.step), head.children[1] || null);
    const link = document.createElement("a");
    link.href = "/api/previews/" + row.id + "/image";
    link.target = "_blank";
    const image = document.createElement("img");
    image.src = link.href;
    image.alt = row.title;
    image.loading = "lazy";
    link.append(image);
    card.append(link);
    if (row.metrics) card.append(el("div", "answer", row.metrics));
    card.append(el("code", "url", row.path));
  }
  if (row.url) {
    // Klikaci odkaz jen pro http(s); lokalni cesty a cokoli jineho se ukaze jako prosty text.
    const isWeb = /^https?:\/\//i.test(row.url);
    const link = el(isWeb ? "a" : "code", "url", row.url);
    if (isWeb) { link.href = row.url; link.target = "_blank"; link.rel = "noopener noreferrer"; }
    const line = el("div", "text");
    line.append(link);
    card.append(line);
  }
  if (row.text) card.append(el("div", "text", row.text));
  if (row.answer) card.append(el("div", "answer", "Odpověď: " + row.answer));
  // Denik: vetev a commit, ke kterym zaznam patri; backlog: commit, se kterym byl ukol predan nebo prijat.
  if (resource === "journal" && RefreshLogic.originText(row)) card.append(el("div", "source", "Větev a commit: " + RefreshLogic.originText(row)));
  if (resource === "backlog" && row.commit) card.append(el("div", "source", "Commit: " + row.commit));
  // Nalezy, testy, kontrakty a dalsi zdroje maji vlastni pole a akce, viz project.js.
  const projectActions = projectCardDetails(resource, row, card, head);

  const actions = el("div", "actions");
  const patch = async (body) => {
    try { await api("PATCH", resource + "/" + row.id, body); if (window.ITHACA_HUD3D) window.ITHACA_HUD3D.initControls();
refresh(); }
    catch (error) { alertInline(actions, error.message); }
  };
  const action = (label, body, primary) => {
    const button = el("button", primary ? "primary" : "", label);
    button.type = "button";
    button.onclick = () => patch(body);
    actions.append(button);
  };

  if (resource === "backlog") {
    if (RefreshLogic.acceptsAnswer(row)) {
      const input = document.createElement("input");
      input.placeholder = "Odpověď uživatele…";
      input.value = row.answer || "";
      const send = el("button", "primary", "Odpovědět");
      send.type = "button";
      send.onclick = () => { if (input.value.trim()) patch({ answer: input.value.trim() }); };
      actions.append(input, send);
      // Rychle odpovedi jednim klikem.
      for (const quick of ["Ano", "Ne"]) {
        const button = el("button", "", quick);
        button.type = "button";
        button.onclick = () => patch({ answer: quick });
        actions.append(button);
      }
    }
    // Stavy a tlacitka uzivatele: viz RefreshLogic.backlogActions (prijeti posila commit).
    for (const item of RefreshLogic.backlogActions(row)) action(item.label, item.body, item.primary);
  } else if (resource === "posts") {
    if (row.status === "new") action("Přečteno", { status: "seen" });
    if (row.status !== "done") action("Vyřízeno", { status: "done" });
    const toBacklog = el("button", "", "→ do backlogu");
    toBacklog.type = "button";
    toBacklog.onclick = async () => {
      try {
        await api("POST", "backlog", {
          kind: "task", section: row.section, title: row.text.split("\n")[0].slice(0, 100),
          text: row.text, author: "user", source_post_id: row.id,
        });
        await patch({ status: "seen" });
      } catch (error) { alertInline(actions, error.message); }
    };
    actions.append(toBacklog);
  } else if (resource === "api-items") {
    if (row.status === "open") action("Odsouhlasit", { status: "agreed" }, true);
    if (row.status !== "done") action("Hotovo", { status: "done" });
    if (row.status !== "rejected") action("Zamítnout", { status: "rejected" });
  }
  for (const [label, body] of projectActions) action(label, body);
  if (actions.childNodes.length) card.append(actions);
  if (HISTORY_RESOURCES.includes(resource)) card.append(historyBlock(resource, row));
  return card;
}

async function renderList() {
  const tab = TABS[state.tab];
  const params = new URLSearchParams();
  if (state.section) params.set("section", state.section);
  if (state.extra) params.set(tab.extraFilter, state.extra);
  if (tab.order) params.set("order", tab.order);
  if (tab.limit) params.set("limit", tab.limit);
  const rows = await api("GET", tab.resource + "?" + params.toString());
  const content = $("content");
  content.replaceChildren();
  if (!rows.length) content.append(el("div", "empty", "Zatím tu nic není."));
  const holder = tab.resource === "previews" ? el("div", "gallery") : content;
  if (holder !== content) content.append(holder);
  for (const row of rows) holder.append(renderCard(tab.resource, row));
}

async function renderOverview(summary) {
  const content = $("content");
  content.replaceChildren();
  // Nahore monitoring stavu (faze, bezici agenti, co ceka na rozhodnuti), viz project.js.
  const backlog = await renderProjectStatus(content);
  const grid = el("div", "grid");
  for (const [key, tab] of Object.entries(TABS)) {
    if (!tab.resource) continue;
    const stat = el("div", "stat");
    stat.append(el("b", "", summary.counts[key] ?? 0), el("span", "", tab.label));
    grid.append(stat);
  }
  content.append(grid);

  content.append(el("h2", "", "Otázky na uživatele"));
  if (!summary.open_questions.length) content.append(el("div", "empty", "Žádná otevřená otázka."));
  for (const row of summary.open_questions) content.append(renderCard("backlog", row));

  // Otevrene ukoly (open, in_progress, handed_over); predane cekaji na prijeti a jsou prvni.
  const tasks = RefreshLogic.openTasks(backlog);
  const taskCount = typeof summary.open_tasks === "number" ? summary.open_tasks : tasks.length;
  content.append(el("h2", "", "Otevřené úkoly (" + taskCount + ")"));
  if (!tasks.length) content.append(el("div", "empty", "Žádný otevřený úkol."));
  for (const row of tasks) content.append(renderCard("backlog", row));

  content.append(el("h2", "", "Poslední záznamy deníku"));
  const journal = await api("GET", "journal?limit=8");
  const previews = await api("GET", "previews?limit=6");
  if (window.ITHACA_HUD3D) window.ITHACA_HUD3D.updateData(summary, journal, previews);
  if (!journal.length) content.append(el("div", "empty", "Deník je prázdný."));
  for (const row of journal) content.append(renderCard("journal", row));
}

async function renderDocs() {
  const data = await api("GET", "docs");
  const content = $("content");
  content.replaceChildren();
  // Prirucka ma dva dokumenty (REST API a webGUI); starsi server vraci jen "markdown".
  const documents = (data.documents && data.documents.length) ? data.documents : [{ markdown: data.markdown }];
  for (const item of documents) {
    content.append(el("pre", "docs", item.markdown || "Dokumentace chybí (orchestrator/docs/api.md, web.md)."));
  }
}

// --- Streamy: pracovni proudy ve sloupcich podle useku --------------------

const STREAM_STATUS = { planned: "plánováno", active: "běží", waiting: "čeká", done: "hotovo" };

async function renderStreams() {
  const params = new URLSearchParams({ order: "asc", limit: "500" });
  if (state.section) params.set("section", state.section);
  if (state.extra) params.set("status", state.extra);
  const [streams, journal, backlog] = await Promise.all([
    api("GET", "streams?" + params.toString()),
    api("GET", "journal?limit=1000"),
    api("GET", "backlog?limit=1000"),
  ]);
  const content = $("content");
  content.replaceChildren();
  if (!streams.length) { content.append(el("div", "empty", "Zatím žádný stream.")); return; }
  const board = el("div", "board");
  for (const section of state.meta.sections) {
    const mine = streams.filter((s) => s.section === section);
    if (!mine.length) continue;
    const column = el("div", "column");
    column.append(el("h2", "", section));
    mine.sort((a, b) => a.position - b.position || a.id - b.id);
    for (const stream of mine) {
      const card = el("article", "card stream st-" + stream.status);
      const head = el("div", "head");
      head.append(el("span", "tag s-" + (stream.status === "active" ? "in_progress" : stream.status === "waiting" ? "open" : stream.status), STREAM_STATUS[stream.status]));
      if (stream.agent) head.append(el("span", "tag", stream.agent));
      head.append(el("span", "meta", "#" + stream.id));
      card.append(head, el("div", "title", stream.title));
      if (stream.progress !== undefined) card.append(progressBar(stream.progress));
      if (stream.text) card.append(el("div", "text", stream.text));
      const entries = journal.filter((j) => j.stream === stream.id).slice(0, 3);
      for (const entry of entries) {
        const line = el("div", "stream-line");
        line.append(el("span", "tag s-" + entry.status, entry.status), el("span", "", entry.created_at.slice(5, 16) + " " + entry.text));
        card.append(line);
      }
      const open = backlog.filter((b) => b.stream === stream.id && RefreshLogic.isOpenWork(b.status));
      for (const item of open) {
        const line = el("div", "stream-line");
        line.append(el("span", "tag " + (item.blocking ? "blocking" : "k-" + item.kind), item.kind === "question" ? "otázka" : "úkol"));
        // Predany ukol je porad otevreny (ceka na prijeti), proto ma vlastni stitek.
        if (item.status === "handed_over") line.append(el("span", "tag s-handed_over", RefreshLogic.statusLabel("backlog", item.status)));
        line.append(el("span", "", item.title));
        card.append(line);
      }
      const actions = el("div", "actions");
      for (const [value, label] of Object.entries(STREAM_STATUS)) {
        if (value === stream.status) continue;
        const button = el("button", "", label);
        button.type = "button";
        button.onclick = async () => { await api("PATCH", "streams/" + stream.id, { status: value }); if (window.ITHACA_HUD3D) window.ITHACA_HUD3D.initControls();
refresh(); };
        actions.append(button);
      }
      card.append(actions);
      column.append(card);
    }
    board.append(column);
  }
  content.append(board);
}

// --- Mapa kodu: diagram Mermaid na velkem posuvnem platne ------------------

const codemap = { list: null, repo: "", name: "", zoom: 1, baseWidth: 0, counter: 0 };

// Knihovna Mermaid (2,5 MB) se nacte az pri prvnim otevreni zalozky, z lokalni kopie v 3rd-party.
function loadMermaid() {
  if (window.mermaid) return Promise.resolve();
  return new Promise((resolve, reject) => {
    const script = document.createElement("script");
    script.src = "/vendor/mermaid.min.js";
    script.onload = () => {
      window.mermaid.initialize({
        startOnLoad: false,
        securityLevel: "strict",
        theme: window.matchMedia("(prefers-color-scheme: dark)").matches ? "dark" : "default",
        maxTextSize: 4000000,
        maxEdges: 20000,
        flowchart: { useMaxWidth: false, htmlLabels: true, curve: "basis" },
      });
      resolve();
    };
    script.onerror = () => reject(new Error("nelze nacist /vendor/mermaid.min.js"));
    document.head.append(script);
  });
}

function applyZoom() {
  const svg = document.querySelector("#codemap-canvas svg");
  if (!svg) return;
  svg.style.maxWidth = "none";
  svg.style.width = Math.round(codemap.baseWidth * codemap.zoom) + "px";
  svg.style.height = "auto";
  $("codemap-zoom").textContent = Math.round(codemap.zoom * 100) + " %";
}

async function drawCodemap() {
  const canvas = $("codemap-canvas");
  const notes = $("codemap-notes");
  canvas.replaceChildren(el("div", "empty", "Kreslím…"));
  try {
    const data = await api("GET", "codemaps/" + codemap.repo + "/" + codemap.name);
    await loadMermaid();
    codemap.counter += 1;
    const result = await window.mermaid.render("codemap-svg-" + codemap.counter, data.mermaid);
    // Vyjimka z pravidla "zadne innerHTML": SVG vyrabi Mermaid v rezimu strict z mapy,
    // kterou generuje nas nastroj z kodu; texty z databaze sem nevstupuji.
    canvas.innerHTML = result.svg;
    const svg = canvas.querySelector("svg");
    const box = svg.viewBox && svg.viewBox.baseVal;
    codemap.baseWidth = box && box.width ? box.width : svg.getBoundingClientRect().width;
    applyZoom();
    notes.textContent = data.markdown;
  } catch (error) {
    canvas.replaceChildren(el("div", "empty", "Mapu nelze vykreslit: " + error.message));
  }
}

async function renderCodemap() {
  const content = $("content");
  content.replaceChildren();
  codemap.list = await api("GET", "codemaps");
  if (!codemap.list.length) {
    content.append(el("div", "empty", "Žádná mapa kódu. Vygeneruj ji: python3 orchestrator/codemap.py --root <repozitář>"));
    return;
  }
  const bar = el("div", "codemap-bar");
  const repoSelect = document.createElement("select");
  const mapSelect = document.createElement("select");
  const repos = [...new Set(codemap.list.map((m) => m.repo))];
  if (!repos.includes(codemap.repo)) codemap.repo = repos[0];
  for (const repo of repos) {
    const option = el("option", "", codemap.list.find((m) => m.repo === repo).project);
    option.value = repo;
    repoSelect.append(option);
  }
  repoSelect.value = codemap.repo;
  const fillMaps = () => {
    const maps = codemap.list.filter((m) => m.repo === codemap.repo);
    if (!maps.some((m) => m.name === codemap.name)) codemap.name = maps[0].name;
    mapSelect.replaceChildren();
    for (const map of maps) {
      const option = el("option", "", map.title);
      option.value = map.name;
      mapSelect.append(option);
    }
    mapSelect.value = codemap.name;
  };
  fillMaps();
  repoSelect.onchange = () => { codemap.repo = repoSelect.value; codemap.name = ""; fillMaps(); drawCodemap(); };
  mapSelect.onchange = () => { codemap.name = mapSelect.value; drawCodemap(); };
  const zoomButton = (label, factor) => {
    const button = el("button", "", label);
    button.type = "button";
    button.onclick = () => {
      codemap.zoom = factor === 0 ? 1 : Math.min(4, Math.max(0.2, codemap.zoom * factor));
      applyZoom();
    };
    return button;
  };
  const zoomLabel = el("span", "", "100 %");
  zoomLabel.id = "codemap-zoom";
  bar.append(repoSelect, mapSelect, zoomButton("−", 1 / 1.25), zoomLabel, zoomButton("+", 1.25), zoomButton("1:1", 0),
    el("span", "hint", "Plátno se posouvá vodorovně i svisle; barva = komponenta."));
  const canvas = el("div", "");
  canvas.id = "codemap-canvas";
  const notes = el("pre", "docs");
  notes.id = "codemap-notes";
  content.append(bar, canvas, notes);
  await drawCodemap();
}

// Prekresli aktualni zalozku. Rozepsany formular ani odpoved neprepisuje (viz timer nize).
const WIDE_TABS = ["gui", "mockups", "trees"];

async function refresh() {
  const status = $("status");
  try {
    if (!state.meta) {
      state.meta = await api("GET", "meta");
      applyProject(state.meta);
    }
    const summary = await api("GET", "summary");
    state.counts = summary.counts;
    state.lastEventId = summary.last_event_id;
    setPending(false);
    // DOM menit jen pri zmene (polling bez zmeny dat nesmi nic prekreslit).
    const line = "port " + summary.state.port + " · běží od " + summary.state.started_at;
    if (status.className) status.className = "";
    if (status.textContent !== line) status.textContent = line;
    // Zahlavi: ke kteremu repozitari a slozce portal patri a jake dalsi aplikace projektu bezi.
    const place = RefreshLogic.workplaceLine(summary.workplace);
    if ($("workplace").textContent !== place) $("workplace").textContent = place;
    renderTabs();
    // Siroka stranka pro zalozky s mockupem (desktopovy rezim potrebuje misto).
    document.querySelector("main").classList.toggle("wide-page", WIDE_TABS.includes(state.tab));
    renderSectionBar();
    renderToolbar();
    if (state.tab === "overview") await renderOverview(summary);
    else if (state.tab === "docs") await renderDocs();
    else if (state.tab === "codemap") await renderCodemap();
    else if (state.tab === "streams") await renderStreams();
    else if (state.tab === "sections") await renderSections();
    else if (state.tab === "glossary") await renderGlossary();
    else if (state.tab === "features") await renderFeatures();
    else if (state.tab === "rules") await renderRules();
    else if (state.tab.startsWith("page-")) await renderPage();
    else if (state.tab === "notes") await renderNotes();
    else if (state.tab === "gui") await renderGui();
    else if (state.tab === "mockups") await renderMockups();
    else if (state.tab === "screens") await renderScreens();
    else if (state.tab === "modules") await renderModules();
    else if (state.tab === "gates") await renderGates();
    else if (state.tab === "repository") await renderRepository();
    else if (state.tab === "library") await renderLibrary();
    else if (state.tab === "documents") await renderDocuments();
    else if (state.tab === "diagrams") await renderDiagrams();
    else if (state.tab === "trees") await Trees.render();
    else await renderList();
    RefreshLogic.restoreDrafts(document, state);
  } catch (error) {
    status.className = "down";
    status.textContent = "server neodpovídá: " + error.message;
  }
}

$("filter-section").onchange = (event) => { state.section = event.target.value; if (window.ITHACA_HUD3D) window.ITHACA_HUD3D.initControls();
refresh(); };
$("filter-extra").onchange = (event) => { state.extra = event.target.value; if (window.ITHACA_HUD3D) window.ITHACA_HUD3D.initControls();
refresh(); };
$("add-button").onclick = () => {
  const form = $("add-form");
  form.hidden = !form.hidden;
  if (!form.hidden) renderAddForm();
};

// Znacka "nova data - obnovit": data se zmenila, ale uzivatel prave pise.
function setPending(on) {
  let badge = $("refresh-pending");
  if (!on) { if (badge) badge.hidden = true; return; }
  if (!badge) {
    badge = el("button", "", "nová data – obnovit");
    badge.id = "refresh-pending";
    badge.type = "button";
    badge.onclick = () => redrawPreserving();
    $("status").after(badge);
  }
  badge.hidden = false;
}

// Prekresleni se zachovanim scrollu, rozbalenych polozek, fokusu a rozepsaneho textu.
async function redrawPreserving() {
  const snapshot = RefreshLogic.capture(document);
  RefreshLogic.rememberDrafts(document, state);
  if (window.ITHACA_HUD3D) window.ITHACA_HUD3D.initControls();
  await refresh();
  RefreshLogic.restore(document, snapshot);
}

// Automaticke obnoveni po 5 s: jen pri zmene dat a jen kdyz uzivatel nepise.
// Dokumenty a platna (mapa kodu, plachty, mockupy) se neobnovuji: prekresleni by zahodilo zoom a posun.
const STILL_TABS = ["docs", "codemap", "documents", "diagrams", "modules", "repository", "library", "glossary", "features",
  "mockups", "screens", "rules", "gui", "trees"];
let polling = false;
setInterval(async () => {
  if (polling || STILL_TABS.includes(state.tab) || !state.meta) return;
  polling = true;
  try {
    const summary = await api("GET", "summary");
    const pending = Boolean($("refresh-pending") && !$("refresh-pending").hidden);
    if (!RefreshLogic.dataChanged(state.lastEventId, summary.last_event_id) && !pending) return;
    if (!RefreshLogic.mayRedraw(RefreshLogic.describe(document))) { setPending(true); return; }
    await redrawPreserving();
  } catch (error) {
    $("status").className = "down";
    $("status").textContent = "server neodpovídá: " + error.message;
  } finally {
    polling = false;
  }
}, 5000);

if (window.ITHACA_HUD3D) window.ITHACA_HUD3D.initControls();
refresh();
