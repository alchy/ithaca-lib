// @component orchestrator
// @purpose Jednotkove testy skriptu vlozeneho do kopii mockupu: fetch bez site, ack ulozeni a seznam pripominek.
// @depends -
// Spousti tests/test_mockup_shim_js.py (node, telo skriptu z mockups.SHIM jako argument).
const assert = require("assert");
const fs = require("fs");
const code = fs.readFileSync(process.argv[2], "utf8");

function load(timer) {
  const sent = [];
  const listeners = [];
  const parent = { postMessage: (message) => sent.push(message) };
  const window = { localStorage: { getItem: () => null }, addEventListener: (type, fn) => listeners.push(fn) };
  const location = { pathname: "/api/mockups/v2/app.html" };
  const document = { querySelectorAll: () => [] };
  new Function("window", "parent", "location", "document", "Response", "setTimeout", "clearTimeout", code)(
    window, parent, location, document, Response, timer || setTimeout, clearTimeout);
  const deliver = (data, source) => listeners.forEach((fn) => fn({ source: source || parent, data }));
  return { window, sent, deliver };
}

(async () => {
  const shim = load();
  // Po nacteni se shim zepta rodice na seznam; prvni GET pocka na odpoved.
  assert.strictEqual(shim.sent.shift().type, "ithaca-mockup-feedback-list?");
  const first = shim.window.fetch("http://x/api/feedback");
  shim.deliver({ type: "ithaca-mockup-feedback-list", payload: [{ id: 2, text: "b", status: "done" }] });
  assert.deepStrictEqual((await (await first).json()).map((e) => e.id), [2]);
  shim.deliver({ type: "ithaca-mockup-feedback-list", payload: [{ id: 3, text: "a", status: "pending" }] });
  shim.deliver({ type: "ithaca-mockup-feedback-list", payload: [] }, {});  // cizi okno se ignoruje
  assert.deepStrictEqual((await (await shim.window.fetch("http://x/api/feedback", { cache: "no-store" })).json()).map((e) => e.id), [3]);

  // POST: zprava rodici a cekani na ack; ok -> Response 200 {id}.
  const body = JSON.stringify({ page: "app.html", view: "Chaty", text: "větší" });
  const saving = shim.window.fetch("http://x/api/feedback", { method: "POST", body });
  assert.strictEqual(shim.sent[0].type, "ithaca-mockup-feedback");
  assert.strictEqual(shim.sent[0].payload.text, "větší");
  shim.deliver({ type: "ithaca-mockup-feedback-ack", request: shim.sent[0].request, ok: true, id: 42 }, {});  // cizi okno
  shim.deliver({ type: "ithaca-mockup-feedback-ack", request: shim.sent[0].request, ok: true, id: 42 });
  const response = await saving;
  assert.strictEqual(response.ok, true);
  assert.deepStrictEqual(await response.json(), { id: 42 });

  // Chyba ze serveru -> fetch se zamitne s jejim textem.
  const failing = shim.window.fetch("http://x/api/feedback", { method: "post", body });
  shim.deliver({ type: "ithaca-mockup-feedback-ack", request: shim.sent[1].request, ok: false, error: "section: neznama hodnota" });
  await assert.rejects(failing, /section: neznama hodnota/);
  await assert.rejects(shim.window.fetch("x", { method: "POST", body: "{" }), /neplatná připomínka/);

  // Bez odpovedi rodice vyprsi cekani (timer zde vyprsi hned).
  const silent = load((fn) => { fn(); return 0; });
  assert.deepStrictEqual(await (await silent.window.fetch("x")).json(), []);  // bez seznamu po limitu prazdny
  await assert.rejects(silent.window.fetch("x", { method: "POST", body }), /neodpověděl/);
  console.log("mockup shim: OK");
})().catch((error) => { console.error(error); process.exit(1); });
