// @component orchestrator
// @purpose Jednotkove testy logiky automatickeho obnoveni webGUI (static/refresh.js).
// @depends -
// Spousti tests/test_refresh_js.py (node); samostatne: node tests/test_refresh.js
const assert = require("assert");
const logic = require("../static/refresh.js");

// Smi se prekreslit: jen kdyz nikdo nepise a neni otevreny formular.
assert.strictEqual(logic.mayRedraw({ focusedField: false, openForm: false, dirtyFields: 0 }), true);
assert.strictEqual(logic.mayRedraw({ focusedField: true, openForm: false, dirtyFields: 0 }), false);
assert.strictEqual(logic.mayRedraw({ focusedField: false, openForm: true, dirtyFields: 0 }), false);
assert.strictEqual(logic.mayRedraw({ focusedField: false, openForm: false, dirtyFields: 2 }), false);

// Zmena dat: bez nove udalosti se nic neprekresli.
assert.strictEqual(logic.dataChanged(12, 12), false);
assert.strictEqual(logic.dataChanged(12, 13), true);
assert.strictEqual(logic.dataChanged(null, 0), true);

// Klic rozbaleni nezavisi na poctu v zavorce.
assert.strictEqual(logic.detailsKey("Nálezy a opravy (12)"), "Nálezy a opravy");
assert.strictEqual(logic.detailsKey(" Úkoly "), "Úkoly");
assert.strictEqual(logic.draftKey(["backlog", "", "card-3", "TEXTAREA", "Odpověď", 0]), "backlog||card-3|TEXTAREA|Odpověď|0");

// Radek zahlavi o pracovisti: repozitar, slozka, vetev @ commit, aplikace s portem a znackou behu.
assert.strictEqual(logic.workplaceLine(null), "");
assert.strictEqual(logic.workplaceLine({ repository: null, folder: null, branch: null, commit: null, applications: [] }), "");
assert.strictEqual(
  logic.workplaceLine({ repository: "demo", folder: "/work/demo", branch: "main", commit: "abc1234",
    applications: [{ name: "api", port: 8080, listening: true }, { name: "web", port: 5173, listening: false }] }),
  "demo · /work/demo · main @ abc1234 · api :8080 ● · web :5173 ○");
assert.strictEqual(logic.workplaceLine({ repository: "demo", folder: "/work/demo", branch: null, commit: "abc1234" }), "demo · /work/demo · abc1234");

// Klic rozbaleni v DOM: vlastni klic (data-key) ma prednost, jinak text souhrnu.
const fakeDetails = (key, text) => ({ dataset: key ? { key } : {}, querySelector: () => ({ textContent: text }) });
assert.strictEqual(logic.detailsNodeKey(fakeDetails("", "Nálezy (3)")), "Nálezy");
assert.strictEqual(logic.detailsNodeKey(fakeDetails("history:backlog:7", "Historie")), "key:history:backlog:7");
assert.notStrictEqual(logic.detailsNodeKey(fakeDetails("history:backlog:7", "Historie")),
  logic.detailsNodeKey(fakeDetails("history:findings:7", "Historie")));

// Otevrena prace: open, in_progress a handed_over; vse ostatni vcetne stareho "done" je uzavrene.
for (const status of ["open", "in_progress", "handed_over"]) assert.strictEqual(logic.isOpenWork(status), true, status);
for (const status of ["accepted", "answered", "rejected", "duplicate", "done", "", undefined]) assert.strictEqual(logic.isOpenWork(status), false, String(status));

// Popisky stavu: backlog cesky, neznamy stav a jine zdroje beze zmeny.
assert.strictEqual(logic.statusLabel("backlog", "handed_over"), "předáno");
assert.strictEqual(logic.statusLabel("backlog", "accepted"), "přijato");
assert.strictEqual(logic.statusLabel("backlog", "duplicate"), "duplicita");
assert.strictEqual(logic.statusLabel("backlog", "done"), "done");
assert.strictEqual(logic.statusLabel("findings", "duplicate"), "duplicita");
assert.strictEqual(logic.statusLabel("findings", "fixed"), "opraveno");
assert.strictEqual(logic.statusLabel("findings", "neznamy"), "neznamy");
assert.strictEqual(logic.statusLabel("journal", "done"), "done");
assert.strictEqual(logic.statusLabel("backlog", undefined), "");

// Prijeti ukolu: ulozeny commit, jinak vyslovny text "bez commitu".
assert.deepStrictEqual(logic.acceptBody({ commit: " abc1234 " }), { status: "accepted", commit: "abc1234" });
assert.deepStrictEqual(logic.acceptBody({ commit: "" }), { status: "accepted", commit: "bez commitu: přijato uživatelem ve webu" });
assert.deepStrictEqual(logic.acceptBody({}), { status: "accepted", commit: "bez commitu: přijato uživatelem ve webu" });

// Tlacitka na karte backlogu podle stavu a druhu.
const labels = (row) => logic.backlogActions(row).map((a) => a.label);
assert.deepStrictEqual(labels({ kind: "task", status: "open" }), ["V práci", "Přijmout", "Zamítnout"]);
assert.deepStrictEqual(labels({ kind: "task", status: "in_progress" }), ["Přijmout", "Zamítnout"]);
assert.deepStrictEqual(labels({ kind: "bug", status: "handed_over" }), ["Přijmout", "Zamítnout", "Znovu otevřít"]);
for (const status of ["accepted", "answered", "rejected", "duplicate", "done"]) {
  assert.deepStrictEqual(labels({ kind: "task", status }), ["Znovu otevřít"], status);
}
assert.deepStrictEqual(labels({ kind: "question", status: "open" }), ["Zamítnout"]);
assert.deepStrictEqual(labels({ kind: "question", status: "answered" }), ["Znovu otevřít"]);
const handed = logic.backlogActions({ kind: "task", status: "handed_over", commit: "abc1234" });
assert.deepStrictEqual(handed[0], { label: "Přijmout", body: { status: "accepted", commit: "abc1234" }, primary: true });
assert.strictEqual(logic.backlogActions({ kind: "task", status: "open" })[1].primary, false);
assert.deepStrictEqual(logic.backlogActions({ kind: "task", status: "rejected" })[0].body, { status: "open" });
assert.strictEqual(logic.backlogActions({ kind: "task", status: "open" }).some((a) => a.body.status === "done"), false);

// Odpoved: jen otazka, ktera je otevrena nebo zodpovezena.
assert.strictEqual(logic.acceptsAnswer({ kind: "question", status: "open" }), true);
assert.strictEqual(logic.acceptsAnswer({ kind: "question", status: "handed_over" }), true);
assert.strictEqual(logic.acceptsAnswer({ kind: "question", status: "answered" }), true);
assert.strictEqual(logic.acceptsAnswer({ kind: "question", status: "rejected" }), false);
assert.strictEqual(logic.acceptsAnswer({ kind: "question", status: "duplicate" }), false);
assert.strictEqual(logic.acceptsAnswer({ kind: "task", status: "open" }), false);

// Otevrene ukoly pro prehled: bez otazek a uzavrenych; predane napred, pak blokujici a priorita.
const tasks = logic.openTasks([
  { id: 1, kind: "task", status: "open", priority: 2, blocking: 0 },
  { id: 2, kind: "question", status: "open", priority: 1, blocking: 1 },
  { id: 3, kind: "bug", status: "handed_over", priority: 3, blocking: 0 },
  { id: 4, kind: "task", status: "accepted", priority: 1, blocking: 0 },
  { id: 5, kind: "idea", status: "in_progress", priority: 1, blocking: 0 },
  { id: 6, kind: "task", status: "open", priority: 3, blocking: 1 },
]);
assert.deepStrictEqual(tasks.map((row) => row.id), [3, 6, 5, 1]);
assert.deepStrictEqual(logic.openTasks(undefined), []);

// Nova pole: chybejici pole (starsi radek) da prazdny text.
assert.strictEqual(logic.replacedText({ replaced_by: 12 }), "nahrazeno #12");
assert.strictEqual(logic.replacedText({ replaced_by: 0 }), "");
assert.strictEqual(logic.replacedText({}), "");
assert.strictEqual(logic.supersedesText({ supersedes: 4 }), "nahrazuje #4");
assert.strictEqual(logic.supersedesText({}), "");
assert.strictEqual(logic.supersededText({ superseded_by: 9 }), "nahrazeno #9");
assert.strictEqual(logic.supersededText({ superseded_by: 0 }), "");
assert.strictEqual(logic.decidedByText({ decided_by: "user" }), "rozhodl: uživatel");
assert.strictEqual(logic.decidedByText({ decided_by: "coordinator" }), "rozhodl: koordinátor");
assert.strictEqual(logic.decidedByText({}), "");
assert.strictEqual(logic.originText({ branch: "main", commit: "abc1234" }), "main @ abc1234");
assert.strictEqual(logic.originText({ branch: "", commit: "abc1234" }), "abc1234");
assert.strictEqual(logic.originText({}), "");

// Radek historie zmen: prazdna hodnota se ukaze jako "∅".
assert.strictEqual(
  logic.historyLine({ id: 1, created_at: "2026-01-02 10:00:00", resource: "backlog", row_id: 7, field: "status", old: "open", new: "handed_over", actor: "agent-core" }),
  "2026-01-02 10:00:00 · agent-core · status: open → handed_over");
assert.strictEqual(logic.historyLine({ created_at: "2026-01-02 10:00:00", field: "commit", old: "", new: "abc1234", actor: "" }),
  "2026-01-02 10:00:00 · commit: ∅ → abc1234");
assert.strictEqual(logic.historyLine({ created_at: "", field: "replaced_by", old: 0, new: 5, actor: "user" }), "user · replaced_by: 0 → 5");
console.log("refresh.js: OK");
