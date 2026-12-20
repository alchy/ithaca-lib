// @component orchestrator
// @purpose Jednotkove testy vysky ramce mockupu (static/mockup-size.js): minimum, strop, ochrana proti cyklu.
// @depends -
// Spousti tests/test_mockup_size_js.py (node); samostatne: node tests/test_mockup_size.js
const assert = require("assert");
const size = require("../static/mockup-size.js");

// Minimum podle rezimu, strop 4000 px, nulova vyska se ignoruje.
assert.strictEqual(size.next(null, { height: 500, mode: "Mobil" }, 0).height, 960);
assert.strictEqual(size.next(null, { height: 500, mode: "Desktop" }, 0).height, 1000);
assert.strictEqual(size.next(null, { height: 1500, mode: "" }, 0).height, 1502);
assert.strictEqual(size.next(null, { height: 99999, mode: "Desktop" }, 0).height, 4000);
assert.strictEqual(size.next(null, { height: 0 }, 0).height, null);

// Mala zmena (pod toleranci) nic nemeni; zmenseni se prijme vzdy.
let step = size.next(null, { height: 1500 }, 0);
assert.strictEqual(size.next(step.state, { height: 1503 }, 10).height, null);
assert.strictEqual(size.next(step.state, { height: 1000 }, 10).height, 1002);

// Cyklus "100vh + 40": rychle zvetsovani se po MAX_GROWS zastavi.
let state = size.next(null, { height: 1000 }, 0).state;
let changes = 0;
for (let i = 1; i <= 20; i += 1) {
  const result = size.next(state, { height: state.height + 40 }, i * 50);
  state = result.state;
  if (result.height !== null) changes += 1;
}
assert.strictEqual(changes, size.MAX_GROWS);
// Po klidu (napr. uzivatel prepne pohled) muze ramec zase vyrust.
assert.notStrictEqual(size.next(state, { height: state.height + 300 }, 20 * 50 + size.QUIET_MS + 1).height, null);
console.log("mockup-size: OK");
