// @component orchestrator
// @purpose Bezpecne automaticke obnoveni webGUI (neprekreslit pri psani, zachovat scroll, rozbaleni a rozepsany text) a ciste funkce stavu zaznamu.
// @depends -
//
// Pravidla:
// - polling prekresli obsah jen kdyz se zmenila data (last_event_id) a uzivatel nepise:
//   fokus v poli, otevreny formular nebo neodeslany text = jen znacka "nova data - obnovit",
// - pri prekresleni se zachova scroll okna i vnitrnich kontejneru, rozbalene <details> a fokus,
// - rozepsany text se pri prechodu mezi zalozkami drzi v pameti podle klice pole.
// Stavy zaznamu (otevrena prace, popisky, akce uzivatele, radky historie) jsou tu take: jsou to ciste funkce
// bez DOM, ktere pouziva app.js i project.js.
// Ciste funkce jsou exportovane pro jednotkove testy v Node (tests/test_refresh.js).

(function (root) {
  const FIELD_TAGS = ["INPUT", "TEXTAREA", "SELECT"];
  const TEXT_INPUTS = ["", "text", "search", "number", "email", "url", "tel"];

  // Smi polling prekreslit obsah? Vstupy jsou jednoduche hodnoty, aby sly testovat bez DOM.
  function mayRedraw(view) {
    if (view.focusedField) return false;
    if (view.openForm) return false;
    if (view.dirtyFields > 0) return false;
    return true;
  }

  // Zmenila se data od posledniho vykresleni? (kazdy zapis vytvori udalost)
  function dataChanged(previousEventId, currentEventId) {
    return previousEventId === null || previousEventId === undefined || previousEventId !== currentEventId;
  }

  // Klic rozbalovaci polozky: text souhrnu bez poctu v zavorce na konci ("Nálezy (12)" -> "Nálezy").
  function detailsKey(summaryText) {
    return String(summaryText || "").replace(/\s*\(\d+\)\s*$/, "").trim();
  }

  function draftKey(parts) {
    return parts.map((part) => (part === null || part === undefined ? "" : String(part))).join("|");
  }

  // Klic rozbalovaci polozky v DOM: vlastni klic (data-key) ma prednost pred textem souhrnu.
  // Karty maji stejny souhrn "Historie", proto nesou klic se zdrojem a cislem zaznamu.
  function detailsNodeKey(details) {
    const own = details && details.dataset && details.dataset.key;
    if (own) return "key:" + own;
    const summary = details && details.querySelector ? details.querySelector("summary") : null;
    return detailsKey(summary && summary.textContent);
  }

  // --- Stavy zaznamu -------------------------------------------------------------

  // Otevrena prace v backlogu: vse ostatni (i neznamy stav starsiho radku) je uzavrene.
  const OPEN_WORK = ["open", "in_progress", "handed_over"];
  // Kdyz ukol nema commit, uzivatel ho ve webu prijima s timto vyslovnym textem.
  const NO_COMMIT = "bez commitu: přijato uživatelem ve webu";

  const STATUS_LABELS = {
    backlog: {
      open: "otevřeno", in_progress: "v práci", handed_over: "předáno", accepted: "přijato",
      answered: "zodpovězeno", rejected: "zamítnuto", duplicate: "duplicita",
    },
    findings: {
      open: "otevřeno", in_progress: "v práci", partial: "částečně", fixed: "opraveno", verified: "ověřeno",
      regressed: "regrese", refuted: "vyvráceno", wontfix: "neopravovat", duplicate: "duplicita",
    },
  };
  const DECIDED_BY = { user: "uživatel", coordinator: "koordinátor", agent: "agent" };

  function isOpenWork(status) {
    return OPEN_WORK.includes(status);
  }

  // Popisek stavu pro stitek a filtr; neznamy stav se ukaze tak, jak je ulozen.
  function statusLabel(resource, status) {
    const labels = STATUS_LABELS[resource];
    return (labels && labels[status]) || String(status === null || status === undefined ? "" : status);
  }

  // Otevrene ukoly (ne otazky) pro prehled: predane napred (cekaji na prijeti), pak blokujici a priorita.
  function openTasks(rows) {
    const rank = (row) => (row.status === "handed_over" ? 0 : 1);
    return (rows || []).filter((row) => row.kind !== "question" && isOpenWork(row.status))
      .sort((a, b) => rank(a) - rank(b) || (b.blocking || 0) - (a.blocking || 0) ||
        (a.priority || 0) - (b.priority || 0) || a.id - b.id);
  }

  // Telo PATCH pro prijeti ukolu: ulozeny commit, jinak vyslovne "bez commitu".
  function acceptBody(row) {
    const commit = String((row && row.commit) || "").trim();
    return { status: "accepted", commit: commit || NO_COMMIT };
  }

  // Tlacitka uzivatele na karte backlogu: seznam { label, body, primary }.
  // Otazka se neprijima (uzavira ji odpoved), proto nema "V práci" ani "Přijmout".
  function backlogActions(row) {
    const actions = [];
    const open = isOpenWork(row.status);
    const question = row.kind === "question";
    if (!question && row.status === "open") actions.push({ label: "V práci", body: { status: "in_progress" } });
    if (!question && open) actions.push({ label: "Přijmout", body: acceptBody(row), primary: row.status === "handed_over" });
    if (open) actions.push({ label: "Zamítnout", body: { status: "rejected" } });
    if (!open || row.status === "handed_over") actions.push({ label: "Znovu otevřít", body: { status: "open" } });
    return actions;
  }

  // Otazka prijima odpoved, dokud neni uzavrena jinak nez odpovedi (odpoved jde opravit).
  function acceptsAnswer(row) {
    return row.kind === "question" && (isOpenWork(row.status) || row.status === "answered");
  }

  // Kratke texty k novym polim; prazdny text = pole chybi (starsi radek) a nic se neukaze.
  function replacedText(row) {
    return Number(row && row.replaced_by) > 0 ? "nahrazeno #" + Number(row.replaced_by) : "";
  }

  function supersedesText(row) {
    return Number(row && row.supersedes) > 0 ? "nahrazuje #" + Number(row.supersedes) : "";
  }

  function supersededText(row) {
    return Number(row && row.superseded_by) > 0 ? "nahrazeno #" + Number(row.superseded_by) : "";
  }

  function decidedByText(row) {
    const who = row && row.decided_by;
    return who ? "rozhodl: " + (DECIDED_BY[who] || who) : "";
  }

  // "vetev @ commit" jako v zahlavi; chybejici cast se vynecha.
  function originText(row) {
    return [row && row.branch, row && row.commit].filter(Boolean).join(" @ ");
  }

  // Jeden radek historie zmen: "cas · kdo · pole: stare → nove".
  function historyLine(change) {
    const show = (value) => (value === null || value === undefined || value === "" ? "∅" : String(value));
    return [change.created_at, change.actor, change.field + ": " + show(change.old) + " → " + show(change.new)]
      .filter(Boolean).join(" · ");
  }

  // --- DOM ---------------------------------------------------------------------

  function isTextField(node) {
    if (!node || !FIELD_TAGS.includes(node.tagName)) return false;
    if (node.tagName === "INPUT") return TEXT_INPUTS.includes((node.getAttribute("type") || "").toLowerCase());
    return node.tagName === "TEXTAREA";
  }

  // Neodeslany text: hodnota se lisi od vychozi (defaultValue nastavuje kod, ne uzivatel).
  function dirtyFields(scope) {
    return [...scope.querySelectorAll("input, textarea")].filter((node) => isTextField(node) && node.value !== node.defaultValue && node.value.trim() !== "");
  }

  function describe(document) {
    const active = document.activeElement;
    const addForm = document.getElementById("add-form");
    return {
      focusedField: Boolean(active && (FIELD_TAGS.includes(active.tagName) || active.isContentEditable)),
      openForm: Boolean((addForm && !addForm.hidden) || document.querySelector("dialog[open]")),
      dirtyFields: dirtyFields(document).length,
    };
  }

  // Stabilni klic prvku: id, jinak cesta indexu od #content.
  function pathKey(node, stop) {
    if (node.id) return "#" + node.id;
    const parts = [];
    while (node && node !== stop && node.parentElement) {
      parts.unshift([...node.parentElement.children].indexOf(node));
      node = node.parentElement;
    }
    return parts.join(".");
  }

  function fieldKey(state, node, content) {
    const owner = node.closest("[id]");
    const label = node.name || node.placeholder || node.getAttribute("aria-label") || "";
    const same = [...content.querySelectorAll(node.tagName)].filter((other) => (other.name || other.placeholder || "") === label);
    return draftKey([state.tab, state.pageSection, owner && owner !== content ? owner.id : "", node.tagName, label, same.indexOf(node)]);
  }

  // Snimek pred prekreslenim: scroll, rozbalene polozky, fokus.
  function capture(document) {
    const content = document.getElementById("content");
    const scrolled = [];
    for (const node of content ? content.querySelectorAll("*") : []) {
      if (node.scrollTop > 0 || node.scrollLeft > 0) scrolled.push([pathKey(node, content), node.scrollTop, node.scrollLeft]);
    }
    const open = new Set();
    const closed = new Set();
    for (const details of content ? content.querySelectorAll("details") : []) {
      (details.open ? open : closed).add(detailsNodeKey(details));
    }
    const active = document.activeElement;
    return {
      x: root.scrollX || 0, y: root.scrollY || 0, scrolled, open, closed,
      focus: active && content && content.contains(active) ? pathKey(active, content) : null,
    };
  }

  function restore(document, snapshot) {
    const content = document.getElementById("content");
    if (!content || !snapshot) return;
    for (const details of content.querySelectorAll("details")) {
      const key = detailsNodeKey(details);
      if (snapshot.open.has(key)) details.open = true;
      else if (snapshot.closed.has(key)) details.open = false;
    }
    const byKey = new Map();
    for (const node of content.querySelectorAll("*")) byKey.set(pathKey(node, content), node);
    for (const [key, top, left] of snapshot.scrolled) {
      const node = byKey.get(key);
      if (node) { node.scrollTop = top; node.scrollLeft = left; }
    }
    if (snapshot.focus && byKey.get(snapshot.focus) && byKey.get(snapshot.focus).focus) byKey.get(snapshot.focus).focus({ preventScroll: true });
    root.scrollTo(snapshot.x, snapshot.y);
  }

  // Rozepsany text podle klice pole (prechod mezi zalozkami, prekresleni).
  const drafts = new Map();

  function rememberDrafts(document, state) {
    const content = document.getElementById("content");
    if (!content) return;
    for (const node of dirtyFields(content)) drafts.set(fieldKey(state, node, content), node.value);
  }

  // Vrati rozepsany text do prazdnych poli; vraceny koncept se z pameti vymaze (pole ho uz drzi).
  function restoreDrafts(document, state) {
    const content = document.getElementById("content");
    if (!content || !drafts.size) return;
    for (const node of content.querySelectorAll("input, textarea")) {
      if (!isTextField(node) || node.value) continue;
      const key = fieldKey(state, node, content);
      if (drafts.has(key)) {
        node.value = drafts.get(key);
        drafts.delete(key);
      }
    }
  }

  // Radek zahlavi o pracovisti: repozitar, slozka, vetev a commit, porty aplikaci projektu.
  // Bezici aplikace ma za portem "●", nebezici "○". Bez udaju vraci prazdny text.
  function workplaceLine(workplace) {
    if (!workplace) return "";
    const parts = [];
    if (workplace.repository) parts.push(workplace.repository);
    if (workplace.folder) parts.push(workplace.folder);
    if (workplace.branch || workplace.commit) {
      parts.push([workplace.branch, workplace.commit].filter(Boolean).join(" @ "));
    }
    for (const app of workplace.applications || []) {
      parts.push(app.name + " :" + app.port + " " + (app.listening ? "●" : "○"));
    }
    return parts.join(" · ");
  }

  const api = {
    mayRedraw, dataChanged, detailsKey, detailsNodeKey, draftKey, describe, capture, restore, rememberDrafts, restoreDrafts, drafts, workplaceLine,
    OPEN_WORK, NO_COMMIT, isOpenWork, statusLabel, openTasks, acceptBody, backlogActions, acceptsAnswer,
    replacedText, supersedesText, supersededText, decidedByText, originText, historyLine,
  };
  if (typeof module !== "undefined" && module.exports) module.exports = api;
  else root.RefreshLogic = api;
})(typeof window !== "undefined" ? window : globalThis);
