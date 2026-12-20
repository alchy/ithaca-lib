// @component orchestrator
// @purpose Jednotkove testy barev v textu, kontrastu WCAG a vyberu vzorku ukazky design systemu.
// @depends -
// Spousti tests/test_design_js.py (node); samostatne: node tests/test_design.js
const assert = require("assert");
const chips = require("../static/color-chips.js");
const showcase = require("../static/design-showcase.js");

// Rozpoznani barev: #RRGGBB, #RRGGBBAA, rgb(a) s carkami i mezerami; #RGB v textu ne (cisla ukolu).
assert.deepStrictEqual(chips.parseColor("#B8643B"), { r: 184, g: 100, b: 59, a: 1 });
assert.deepStrictEqual(chips.parseColor("rgba(94, 132, 181, 0.16)"), { r: 94, g: 132, b: 181, a: 0.16 });
assert.deepStrictEqual(chips.parseColor("rgb(10 20 30 / 50%)"), { r: 10, g: 20, b: 30, a: 0.5 });
assert.strictEqual(chips.parseColor("rgba(18, 25, 38, var(--surface-alpha))"), null);
assert.strictEqual(chips.parseColor("modra"), null);
const found = chips.findColors("Akcent #B8643B, plocha rgba(94, 132, 181, 0.16), úkol #123, hash #B8643Bx, #ABCDEF12.");
assert.deepStrictEqual(found.map((f) => f.value), ["#B8643B", "rgba(94, 132, 181, 0.16)", "#ABCDEF12"]);
assert.strictEqual(found[0].index, 7);

// Kontrast WCAG: cerna/bila 21, stejne barvy 1; prahy 4,5 a 3.
const black = chips.parseColor("#000000");
const white = chips.parseColor("#FFFFFF");
assert.strictEqual(Math.round(chips.contrastRatio(black, white)), 21);
assert.strictEqual(chips.contrastRatio(white, white), 1);
assert.strictEqual(chips.contrastRatio(chips.parseColor("#A1A1AA"), chips.parseColor("#17181C")).toFixed(2), "6.92");
assert.strictEqual(chips.ratioClass(4.5), "good");
assert.strictEqual(chips.ratioClass(3.2), "fair");
assert.strictEqual(chips.ratioClass(2.9), "poor");
// Pruhledne popredi se slozi na pozadi.
assert.deepStrictEqual(chips.composite({ r: 255, g: 255, b: 255, a: 0.5 }, black), { r: 128, g: 128, b: 128, a: 1 });
assert.strictEqual(chips.toHex({ r: 184, g: 100, b: 59, a: 1 }), "#B8643B");

// Ukazka: skupiny, cil kontrastu, vzorky jen pro definovane tridy.
assert.strictEqual(showcase.tokenGroup("--nm-graphite-950"), "--nm-graphite");
assert.strictEqual(showcase.tokenGroup("--bg-canvas"), "--bg");
const names = ["--bg-canvas", "--bg-surface", "--text-primary", "--bubble-in-bg", "--bubble-in-text", "--accent"];
assert.deepStrictEqual(showcase.contrastTarget("--accent", names), { kind: "on-bg", against: "--bg-canvas" });
assert.deepStrictEqual(showcase.contrastTarget("--bg-surface", names), { kind: "text-on", against: "--text-primary" });
assert.deepStrictEqual(showcase.contrastTarget("--bubble-in-text", names), { kind: "on-bg", against: "--bubble-in-bg" });
assert.deepStrictEqual(showcase.contrastTarget("--bg-canvas", names), { kind: "on-bg", against: "--bg-canvas" });
const samples = showcase.componentSamples(["nm-btn", "nm-btn-primary", "nm-pill", "nm-pill-online", "nm-input"]);
assert.deepStrictEqual(samples.map((s) => s.group), ["Tlačítka", "Štítky stavu", "Pole a přepínače"]);
assert.deepStrictEqual(samples[0].items.map((i) => i.cls), ["nm-btn", "nm-btn nm-btn-primary"]);
assert.deepStrictEqual(showcase.componentSamples([]), []);
console.log("design: OK");
