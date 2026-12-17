// @component orchestrator/gui3d
// @purpose Tenky adapter orchestratoru nad znovupouzitelnymi komponentami hud3d/{sbs_stereo_stage,holo_primitives,holo_chat}.js.
// @depends three, hud3d/sbs-stereo-stage, hud3d/holo-primitives, hud3d/holo-chat
"use strict";

(function () {
  let stage = null;
  let core = null;
  let chat = null;
  let texLoader = null;
  let cached = { summary: null, journal: [], previews: [] };

  const $ = (id) => document.getElementById(id);

  function setHint(focused) {
    const txt = focused
      ? ("FOKUS: " + focused.userData.title + " (klik znovu / Esc = zpět)")
      : "KLIK NA 3D PRVEK = PŘIBLÍŽIT | CHAT = PŘISUNOUT";
    ["hud3d-hint-L", "hud3d-hint-R"].forEach((id) => {
      const n = $(id);
      if (n) n.textContent = txt;
    });
  }

  function buildOrchestratorPanels() {
    if (!stage) return;
    const P = window.HoloPrimitives;
    stage.clearClickables();
    const c = (cached.summary && cached.summary.counts) || {};

    // 1. Left Wing: 4 Circular 3D Arc-Gauges
    const gauges = [
      { label: "Deník",   value: c.journal ?? 0,  maxVal: Math.max(200, c.journal ?? 1),  color: "#7fb2dc", pos: [-2.35,  0.65,  0.25], ry: 0.34 },
      { label: "Náhledy", value: c.previews ?? 0, maxVal: Math.max(250, c.previews ?? 1), color: "#6cc08b", pos: [-1.45,  0.80, -0.05], ry: 0.20 },
      { label: "Backlog", value: c.backlog ?? 0,  maxVal: Math.max(50,  c.backlog ?? 1),  color: "#e0b04a", pos: [-2.35, -0.35,  0.35], ry: 0.34 },
      { label: "Streamy", value: c.streams ?? 0,  maxVal: Math.max(12,  c.streams ?? 1),  color: "#e08a5b", pos: [-1.45, -0.25,  0.05], ry: 0.20 },
    ];
    for (const g of gauges) {
      const mesh = P.createArcGauge(g);
      mesh.position.set(g.pos[0], g.pos[1], g.pos[2]);
      mesh.rotation.y = g.ry;
      stage.addClickable(mesh, { title: g.label });
    }

    // 2. Right Wing Top: Journal 3D Holo-Panel
    const jMesh = P.createHoloPanel({
      width: 1.75, height: 1.20, texW: 640, texH: 440, title: "Poslední záznamy deníku", accent: "#4a463f",
      drawBody(ctx, w) {
        let y = 78;
        const rows = (cached.journal || []).slice(0, 6);
        if (!rows.length) {
          ctx.fillStyle = "#9a958b";
          ctx.font = "500 20px -apple-system, sans-serif";
          ctx.fillText("Žádné záznamy deníku.", 24, y);
          return;
        }
        for (const r of rows) {
          ctx.fillStyle = r.status === "done" ? "#6cc08b" : (r.status === "error" || r.status === "blocked") ? "#f0776e" : "#7fb2dc";
          ctx.font = "700 16px ui-monospace, Menlo, monospace";
          ctx.fillText("[" + String(r.status || "info").toUpperCase() + "]", 22, y);
          ctx.fillStyle = "#ece8e1";
          ctx.font = "600 18px -apple-system, sans-serif";
          ctx.fillText(String(r.task || r.text || "").slice(0, 42), 132, y);
          ctx.fillStyle = "#9a958b";
          ctx.font = "400 15px -apple-system, sans-serif";
          ctx.fillText(String(r.text || "").replace(/\s+/g, " ").slice(0, 62), 22, y + 22);
          ctx.strokeStyle = "#37342f";
          ctx.lineWidth = 1;
          ctx.beginPath(); ctx.moveTo(20, y + 34); ctx.lineTo(w - 20, y + 34); ctx.stroke();
          y += 58;
        }
      },
    });
    jMesh.position.set(1.95, 0.52, 0.22);
    jMesh.rotation.y = -0.30;
    stage.addClickable(jMesh, { title: "Deník" });

    // 3. Right Wing Bottom: System Summary 3D Panel
    const alerts = (cached.summary && cached.summary.open_questions ? cached.summary.open_questions.length : 0);
    const sMesh = P.createHoloPanel({
      width: 1.55, height: 0.88, texW: 560, texH: 320,
      title: "Přehled orchestrátoru",
      accent: alerts > 0 ? "#e0b04a" : "#6cc08b",
      drawBody(ctx, w) {
        const lines = [
          ["Port", String((cached.summary && cached.summary.state && cached.summary.state.port) || 7277)],
          ["Otevřené otázky", String(alerts)],
          ["Deník / Náhledy", (c.journal ?? 0) + " / " + (c.previews ?? 0)],
          ["Backlog / Streamy", (c.backlog ?? 0) + " / " + (c.streams ?? 0)],
          ["Rozhodnutí / Posty", (c.decisions ?? 0) + " / " + (c.posts ?? 0)],
        ];
        let y = 92;
        for (const [k, v] of lines) {
          ctx.fillStyle = "#9a958b"; ctx.font = "500 19px -apple-system, sans-serif"; ctx.fillText(k, 26, y);
          ctx.fillStyle = "#ece8e1"; ctx.font = "700 20px -apple-system, sans-serif"; ctx.textAlign = "right";
          ctx.fillText(v, w - 26, y); ctx.textAlign = "left";
          y += 42;
        }
      },
    });
    sMesh.position.set(1.92, -0.62, 0.32);
    sMesh.rotation.y = -0.30;
    stage.addClickable(sMesh, { title: "Telemetrie" });

    // 4. Bottom Floating 3D Preview Cards
    (cached.previews || []).slice(0, 3).forEach((p, idx) => {
      const card = P.createHoloImageCard({ url: "/api/previews/" + p.id + "/image", texLoader });
      card.position.set(-0.95 + idx * 0.95, -1.08, 0.35 + (idx === 1 ? 0.10 : 0));
      card.rotation.x = -0.14;
      card.rotation.y = (1 - idx) * 0.14;
      stage.addClickable(card, { title: p.title || ("Náhled #" + p.id) });
    });
  }

  async function refreshChat() {
    if (!chat) return;
    try {
      const res = await fetch("/api/posts?limit=6");
      if (res.ok) chat.setMessages(await res.json());
    } catch (_) {}
  }

  function ensureStage() {
    if (stage) return;
    const P = window.HoloPrimitives;
    texLoader = new THREE.TextureLoader();
    stage = new window.SbsStereoStage($("hud3d-canvas-wrap"), {
      ipd: parseFloat($("hud3d-ipd").value) || 0.24,
      onFocusChange: setHint,
      onFrame(t) {
        if (core) {
          core.userData.update(t);
          const tz = stage.focused ? -1.1 : (chat && chat.active ? -0.95 : -0.15);
          core.position.z += (tz - core.position.z) * 0.08;
        }
        if (chat) chat.update();
      },
    });
    stage.addStatic(P.createDepthBackdrop());
    core = null;

    chat = new window.HoloChat3D({
      stage,
      chatL: $("hud3d-chat-L"), chatR: $("hud3d-chat-R"),
      logL: $("hud3d-chat-log-L"), logR: $("hud3d-chat-log-R"),
      inputL: $("hud3d-input-L"), inputR: $("hud3d-input-R"),
      sendL: $("hud3d-send-L"), sendR: $("hud3d-send-R"),
      async onSend(text) {
        await fetch("/api/posts", {
          method: "POST",
          headers: { "Content-Type": "application/json", "X-Actor": "user" },
          body: JSON.stringify({ kind: "note", section: "general", text }),
        });
        await refreshChat();
      },
    });
  }

  function set3DMode(enabled) {
    document.body.classList.toggle("mode-3d", enabled);
    $("hud3d-stage").hidden = !enabled;
    $("hud3d-controls").hidden = !enabled;
    if (enabled) {
      if (typeof THREE === "undefined") { alert("Three.js není načteno."); return; }
      ensureStage();
      buildOrchestratorPanels();
      refreshChat();
      setHint(null);
      stage.start();
    } else if (stage) {
      stage.stop();
      stage.setFocus(null);
    }
  }

  window.ITHACA_HUD3D = {
    updateData(summary, journal, previews) {
      cached = { summary, journal: journal || [], previews: previews || [] };
      if (stage && stage.running && !stage.focused) buildOrchestratorPanels();
    },
    initControls() {
      const toggle = $("toggle-3d");
      const ipd = $("hud3d-ipd");
      const swap = $("hud3d-swap");
      const fsBtn = $("hud3d-fs");
      if (toggle) toggle.onchange = () => set3DMode(toggle.checked);
      if (ipd) ipd.oninput = () => { if (stage) stage.ipd = parseFloat(ipd.value) || 0.24; };
      if (swap) swap.onclick = () => {
        if (!stage) return;
        stage.swapLR = !stage.swapLR;
        swap.classList.toggle("active", stage.swapLR);
      };
      if (fsBtn) {
        fsBtn.onclick = () => {
          if (!document.fullscreenElement) document.documentElement.requestFullscreen().catch(() => {});
          else document.exitFullscreen().catch(() => {});
        };
      }
      document.addEventListener("keydown", (e) => {
        if (stage && stage.running && e.key === "Escape" && (!chat || !chat.active)) stage.setFocus(null);
      });
    },
  };
})();
