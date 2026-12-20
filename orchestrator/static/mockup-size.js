// @component orchestrator
// @purpose Vyska ramce mockupu podle obsahu: minimum podle rezimu, strop a ochrana proti cyklu rustu.
// @depends -
//
// Shim v kopii mockupu posila ithaca-mockup-size {height, mode}; project.js nastavi iframe vysku z next().
// Mockup s obsahem "100vh + k" by s kazdym zvetsenim ramce rostl dal: rychle po sobe jdouci zvetseni
// se pocitaji a po MAX_GROWS se dalsi rust zastavi (citac se nuluje po klidu QUIET_MS nebo pri zmenseni).
// Ciste funkce jsou exportovane pro testy v Node (tests/test_mockup_size.js).

(function (root) {
  const MAX_HEIGHT = 4000;
  const MIN_MOBILE = 960;
  const MIN_DESKTOP = 1000;
  const TOLERANCE = 8;
  const MAX_GROWS = 5;
  const QUIET_MS = 1500;

  function minimum(mode) {
    return String(mode || "").trim().toLowerCase().startsWith("mobil") ? MIN_MOBILE : MIN_DESKTOP;
  }

  // state = {height, grows, lastGrow}; vraci {height: nova vyska nebo null (beze zmeny), state}.
  function next(state, payload, now) {
    const current = state && state.height ? state.height : 0;
    let grows = state && state.grows ? state.grows : 0;
    const lastGrow = state && state.lastGrow ? state.lastGrow : 0;
    const content = Math.round(Number(payload && payload.height) || 0);
    if (content <= 0) return { height: null, state: { height: current, grows, lastGrow } };
    const wanted = Math.min(MAX_HEIGHT, Math.max(minimum(payload.mode), content + 2));
    if (Math.abs(wanted - current) < TOLERANCE) return { height: null, state: { height: current, grows, lastGrow } };
    if (wanted < current) return { height: wanted, state: { height: wanted, grows: 0, lastGrow: 0 } };
    if (now - lastGrow > QUIET_MS) grows = 0;
    if (current && grows >= MAX_GROWS) return { height: null, state: { height: current, grows, lastGrow: now } };
    return { height: wanted, state: { height: wanted, grows: current ? grows + 1 : 0, lastGrow: now } };
  }

  const api = { next, minimum, MAX_HEIGHT, MIN_MOBILE, MIN_DESKTOP, MAX_GROWS, QUIET_MS };
  if (typeof module !== "undefined" && module.exports) module.exports = api;
  else root.MockupSize = api;
})(typeof window !== "undefined" ? window : globalThis);
