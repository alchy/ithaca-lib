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
console.log("refresh.js: OK");
