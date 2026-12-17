// @component hud3d/holo-primitives
// @purpose Znovupouzitelne Three.js 3D holograficke prvky (Stark/JARVIS Cyan HUD):
//          CanvasTexture ramy, kruhove arc-gauges, rotujici JARVIS jadro, 3D panely, obrazkove karty a hloubkovy prostor.
// @depends three
"use strict";

(function (global) {
  function makeCanvasTexture(w, h, drawFn) {
    const cv = document.createElement("canvas");
    cv.width = w;
    cv.height = h;
    const ctx = cv.getContext("2d");
    drawFn(ctx, w, h);
    const tex = new THREE.CanvasTexture(cv);
    tex.anisotropy = 4;
    tex.needsUpdate = true;
    return tex;
  }

  function drawHoloFrame(ctx, w, h, title, accent) {
    ctx.clearRect(0, 0, w, h);
    ctx.fillStyle = "rgba(33, 31, 28, 0.96)";
    ctx.fillRect(6, 6, w - 12, h - 12);

    ctx.strokeStyle = accent || "#4a463f";
    ctx.lineWidth = 3;
    ctx.strokeRect(6, 6, w - 12, h - 12);

    if (title) {
      ctx.fillStyle = "rgba(255, 255, 255, 0.04)";
      ctx.fillRect(8, 8, w - 16, 44);
      ctx.fillStyle = "#ece8e1";
      ctx.font = "600 21px -apple-system, 'Segoe UI', sans-serif";
      ctx.fillText(title, 22, 38);
    }
  }

  // 1) Kruhovy 3D ukazatel v klidne palete orchestratoru
  function createArcGauge({ label, value, maxVal = 100, color = "#e08a5b", size = 0.86 }) {
    const tex = makeCanvasTexture(320, 320, (ctx, w, h) => {
      ctx.clearRect(0, 0, w, h);
      const cx = w / 2, cy = h / 2 - 12;
      ctx.fillStyle = "rgba(33, 31, 28, 0.95)";
      ctx.beginPath();
      ctx.arc(cx, cy, 128, 0, Math.PI * 2);
      ctx.fill();

      ctx.strokeStyle = "#37342f";
      ctx.lineWidth = 16;
      ctx.beginPath();
      ctx.arc(cx, cy, 96, 0, Math.PI * 2);
      ctx.stroke();

      const ratio = Math.max(0.10, Math.min(1, maxVal > 0 ? value / maxVal : 0.3));
      ctx.strokeStyle = color;
      ctx.lineWidth = 16;
      ctx.beginPath();
      ctx.arc(cx, cy, 96, -Math.PI / 2, -Math.PI / 2 + Math.PI * 2 * ratio);
      ctx.stroke();

      ctx.fillStyle = "#ece8e1";
      ctx.font = "700 56px -apple-system, 'Segoe UI', sans-serif";
      ctx.textAlign = "center";
      ctx.fillText(String(value), cx, cy + 18);

      ctx.fillStyle = "#9a958b";
      ctx.font = "600 22px -apple-system, 'Segoe UI', sans-serif";
      ctx.fillText(String(label), cx, h - 18);
    });
    return new THREE.Mesh(
      new THREE.PlaneGeometry(size, size),
      new THREE.MeshBasicMaterial({ map: tex, transparent: true, side: THREE.DoubleSide })
    );
  }

  // 2) Obecny 3D holograficky textovy / telemetricky panel
  function createHoloPanel({ width = 1.6, height = 1.0, texW = 640, texH = 400, title = "", accent = "#00f0ff", drawBody }) {
    const tex = makeCanvasTexture(texW, texH, (ctx, w, h) => {
      drawHoloFrame(ctx, w, h, title, accent);
      if (drawBody) drawBody(ctx, w, h);
    });
    return new THREE.Mesh(
      new THREE.PlaneGeometry(width, height),
      new THREE.MeshBasicMaterial({ map: tex, transparent: true, side: THREE.DoubleSide })
    );
  }

  // 3) 3D holograficka obrazkova karta s cyan rameckem
  function createHoloImageCard({ url, width = 0.95, height = 0.56, texLoader }) {
    const loader = texLoader || new THREE.TextureLoader();
    const tex = loader.load(url);
    tex.anisotropy = 4;
    const mesh = new THREE.Mesh(
      new THREE.PlaneGeometry(width, height),
      new THREE.MeshBasicMaterial({ map: tex, transparent: true, opacity: 0.95, side: THREE.DoubleSide })
    );
    const edges = new THREE.LineSegments(
      new THREE.EdgesGeometry(new THREE.PlaneGeometry(width + 0.02, height + 0.02)),
      new THREE.LineBasicMaterial({ color: 0x5c574f, transparent: true, opacity: 0.75 })
    );
    mesh.add(edges);
    return mesh;
  }

  // 4) Centralni 3D rotujici JARVIS jadro s prstenci v ruznych Z hloubkach
  function createJarvisCore({ alert = false } = {}) {
    const g = new THREE.Group();
    const specs = [
      { r: 0.92, tube: 0.018, z: -0.24, col: 0x00f0ff, op: 0.45, spd: 0.25 },
      { r: 0.78, tube: 0.028, z: -0.08, col: 0x00e5ff, op: 0.80, spd: -0.40 },
      { r: 0.62, tube: 0.022, z:  0.08, col: 0x5ff7ff, op: 0.72, spd: 0.55 },
      { r: 0.46, tube: 0.014, z:  0.20, col: alert ? 0xff3b5c : 0x00ff9d, op: 0.82, spd: -0.70 },
    ];
    const rings = [];
    for (const s of specs) {
      const mesh = new THREE.Mesh(
        new THREE.TorusGeometry(s.r, s.tube, 12, 72, Math.PI * 1.55),
        new THREE.MeshBasicMaterial({ color: s.col, transparent: true, opacity: s.op })
      );
      mesh.position.z = s.z;
      mesh.userData.spd = s.spd;
      g.add(mesh);
      rings.push(mesh);
    }
    const core = new THREE.Mesh(
      new THREE.IcosahedronGeometry(0.24, 1),
      new THREE.MeshBasicMaterial({ color: 0x00f0ff, wireframe: true, transparent: true, opacity: 0.75 })
    );
    core.position.z = 0.14;
    g.add(core);
    g.userData.update = (t) => {
      for (const r of rings) {
        r.rotation.z = t * r.userData.spd;
        r.rotation.x = Math.sin(t * 0.35 + r.position.z * 4) * 0.12;
      }
      core.rotation.y = t * 0.55;
      core.rotation.x = t * 0.32;
    };
    return g;
  }

  // 5) Hloubkova mrizka a prostorove castice pro okamzite chyceni 3D sterea
  function createDepthBackdrop({ particleCount = 120 } = {}) {
    const g = new THREE.Group();
    const grid = new THREE.GridHelper(16, 24, 0x47433c, 0x2b2824);
    grid.position.set(0, -1.85, -1.0);
    grid.material.transparent = true;
    grid.material.opacity = 0.30;
    g.add(grid);
    return g;
  }

  // Bezpecne uvolneni GPU geometrii a textur pri prestavbe sceny
  function disposeObject(obj) {
    if (!obj) return;
    obj.traverse((n) => {
      if (n.geometry) n.geometry.dispose();
      if (n.material) {
        const mats = Array.isArray(n.material) ? n.material : [n.material];
        for (const m of mats) {
          if (m.map) m.map.dispose();
          m.dispose();
        }
      }
    });
  }

  global.HoloPrimitives = {
    makeCanvasTexture,
    drawHoloFrame,
    createArcGauge,
    createHoloPanel,
    createHoloImageCard,
    createJarvisCore,
    createDepthBackdrop,
    disposeObject,
  };
})(window);
