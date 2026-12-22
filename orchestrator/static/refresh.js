// @component orchestrator
// @purpose Bezpecne automaticke obnoveni webGUI: neprekreslit pri psani, zachovat scroll, rozbaleni a rozepsany text.
// @depends -
//
// Pravidla (plati ve vychozim rezimu i s projektem):
// - polling prekresli obsah jen kdyz se zmenila data (last_event_id) a uzivatel nepise:
//   fokus v poli, otevreny formular nebo neodeslany text = jen znacka "nova data - obnovit",
// - pri prekresleni se zachova scroll okna i vnitrnich kontejneru, rozbalene <details> a fokus,
// - rozepsany text se pri prechodu mezi zalozkami drzi v pameti podle klice pole.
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
      const summary = details.querySelector("summary");
      (details.open ? open : closed).add(detailsKey(summary && summary.textContent));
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
      const summary = details.querySelector("summary");
      const key = detailsKey(summary && summary.textContent);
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

  const api = { mayRedraw, dataChanged, detailsKey, draftKey, describe, capture, restore, rememberDrafts, restoreDrafts, drafts, workplaceLine };
  if (typeof module !== "undefined" && module.exports) module.exports = api;
  else root.RefreshLogic = api;
})(typeof window !== "undefined" ? window : globalThis);
