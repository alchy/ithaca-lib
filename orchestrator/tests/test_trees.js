// @component orchestrator
// @purpose Jednotkove testy rozlozeni a sbalovani stromu webGUI (static/trees.js).
// @depends -
// Spousti tests/test_trees_js.py (node); samostatne: node tests/test_trees.js
const assert = require("assert");
const trees = require("../static/trees.js");

const node = (key, label, children = [], extra = {}) =>
  Object.assign({ key, label, kind: "module", state: "built", purpose: "", children }, extra);
const tree = node("root", "projekt", [node("l:core", "core", [node("m:a", "a", [node("m:a/f()", "f()", [], { kind: "function" })]), node("m:b", "b")])]);

// Po nacteni jsou videt vrstvy a moduly, obsah modulu ne; sbaleny uzel rekne, kolik toho skryva.
const open = trees.defaultOpen(tree);
let plan = trees.layout(tree, open);
assert.deepStrictEqual(plan.items.map((i) => i.node.label), ["projekt", "core", "a", "b"]);
assert.strictEqual(plan.items[2].note, "(1)");
// Rodic stoji uprostred deti, listy maji vlastni radky.
assert.deepStrictEqual(plan.items.map((i) => i.row), [0.5, 0.5, 0, 1]);
assert.ok(plan.items[2].x > plan.items[1].x && plan.items[1].x > plan.items[0].x);

plan = trees.layout(tree, trees.allKeys(tree));
assert.strictEqual(plan.items.length, 5);

// Popis chybi jen u veci, ktere ho mit maji.
assert.strictEqual(trees.described(node("x", "x")), true);
assert.strictEqual(trees.described(node("x", "x", [], { kind: "function" })), false);
assert.strictEqual(trees.short("Prvni veta. Druha."), "Prvni veta");

const modules = [
  { id: "a", section: "main", state: "built", purpose: "A", depends_on: [{ id: "b", state: "built" }, { id: "ithaca:core", state: "built" }], used_by: [{ id: "b", state: "planned" }] },
  { id: "b", section: "core", state: "planned", purpose: "B", depends_on: [{ id: "a", state: "planned" }], used_by: [{ id: "a", state: "built" }] },
];
// Zavislosti: kruh se neprochazi, externi zavislost je list.
const deps = trees.dependencyTree(modules, "a", false, "projekt");
assert.deepStrictEqual(deps.children.map((c) => c.label), ["b", "ithaca:core"]);
assert.strictEqual(deps.children[0].children[0].label, "a ↻");
assert.strictEqual(deps.children[0].children[0].children.length, 0);
assert.strictEqual(trees.dependencyTree(modules, "b", true, "projekt").children[0].label, "a");
assert.strictEqual(trees.dependencyTree(modules, "", false, "projekt").children.length, 2);

// Filtr useku necha jen jeho moduly a vrstvy, ktere neco maji.
assert.deepStrictEqual(trees.filterSection(tree, [{ id: "a", section: "main" }, { id: "b", section: "core" }], "core")
  .children[0].children.map((c) => c.label), ["b"]);
assert.strictEqual(trees.filterSection(tree, [], "app").children.length, 0);

// Katalog klicu filtrem useku neprojde pryc; klic bez popisu ma prazdny krouzek.
const withCatalog = { key: "data", children: [{ key: "k:x", label: "klíče: x", kind: "catalog", children: [{ key: "k:x/a", children: [] }] }] };
assert.strictEqual(trees.filterSection(withCatalog, [], "core").children.length, 1);
assert.strictEqual(trees.described({ kind: "key", purpose: "" }), false);

console.log("OK");
