// @component hud3d/sbs-stereo-stage
// @purpose Znovupouzitelny Three.js Side-by-Side (SBS) 3D stereo renderer pro 3D bryle:
//          rozdeli platno 50/50 (leve | prave oko), dual-eye raycaster, plynule priblizeni kliknuteho 3D objektu.
// @depends three, hud3d/holo-primitives
"use strict";

(function (global) {
  class SbsStereoStage {
    constructor(containerEl, opts = {}) {
      this.container = containerEl;
      this.ipd = opts.ipd ?? 0.24;
      this.swapLR = !!opts.swapLR;
      this.camZ = opts.camZ ?? 4.15;
      this.focusZ = opts.focusZ ?? 1.75;
      this.onFocusChange = opts.onFocusChange || null;
      this.onFrame = opts.onFrame || null;

      this.renderer = new THREE.WebGLRenderer({ antialias: true, alpha: true });
      this.renderer.setPixelRatio(Math.min(window.devicePixelRatio || 1, 2));
      this.renderer.setScissorTest(true);
      this.renderer.setClearColor(0x171614, 1);
      this.container.appendChild(this.renderer.domElement);

      this.scene = new THREE.Scene();
      this.scene.fog = new THREE.FogExp2(0x171614, 0.06);

      this.camL = new THREE.PerspectiveCamera(48, 1, 0.1, 40);
      this.camR = new THREE.PerspectiveCamera(48, 1, 0.1, 40);
      this.pointer = new THREE.Vector2();
      this.raycaster = new THREE.Raycaster();

      this.clickables = [];
      this.focused = null;
      this.recedeAll = false;
      this.running = false;
      this.rafId = 0;
      this.startTime = performance.now();

      this._onPointerDown = (e) => this._handleClick(e);
      this._onResize = () => this.resize();
      this.renderer.domElement.addEventListener("pointerdown", this._onPointerDown);
      window.addEventListener("resize", this._onResize);
      this.resize();
    }

    resize() {
      const w = Math.max(2, this.container.clientWidth);
      const h = Math.max(2, this.container.clientHeight);
      this.renderer.setSize(w, h, false);
    }

    addStatic(obj) {
      this.scene.add(obj);
      return obj;
    }

    addClickable(mesh, meta = {}) {
      mesh.userData = Object.assign({}, mesh.userData, meta, {
        basePos: mesh.position.clone(),
        baseRot: mesh.rotation.clone(),
      });
      this.scene.add(mesh);
      this.clickables.push(mesh);
      return mesh;
    }

    clearClickables() {
      for (const m of this.clickables) {
        this.scene.remove(m);
        if (global.HoloPrimitives) global.HoloPrimitives.disposeObject(m);
      }
      this.clickables = [];
      this.setFocus(null);
    }

    setFocus(mesh) {
      this.focused = mesh || null;
      if (this.onFocusChange) this.onFocusChange(this.focused);
    }

    _handleClick(ev) {
      if (!this.running) return;
      const rect = this.renderer.domElement.getBoundingClientRect();
      const rx = ev.clientX - rect.left;
      const ry = ev.clientY - rect.top;
      const halfW = rect.width * 0.5;
      const isRightHalf = rx >= halfW;
      const localX = isRightHalf ? (rx - halfW) : rx;

      this.pointer.x = (localX / halfW) * 2 - 1;
      this.pointer.y = -(ry / rect.height) * 2 + 1;

      const cam = (isRightHalf !== this.swapLR) ? this.camR : this.camL;
      this.raycaster.setFromCamera(this.pointer, cam);
      const hits = this.raycaster.intersectObjects(this.clickables, false);
      if (hits.length > 0) {
        const hit = hits[0].object;
        this.setFocus(this.focused === hit ? null : hit);
      } else {
        this.setFocus(null);
      }
    }

    start() {
      if (this.running) return;
      this.running = true;
      this.resize();
      const loop = () => {
        if (!this.running) return;
        this.rafId = requestAnimationFrame(loop);
        this._step();
      };
      loop();
    }

    stop() {
      this.running = false;
      cancelAnimationFrame(this.rafId);
    }

    _step() {
      const t = (performance.now() - this.startTime) * 0.001;

      // Smooth lerp approach for clicked 3D objects
      for (const m of this.clickables) {
        const isFocus = (m === this.focused);
        const bp = m.userData.basePos;
        const br = m.userData.baseRot;
        let tx = bp.x, ty = bp.y, tz = bp.z, rx = br.x, ry = br.y, sc = 1.0;
        if (isFocus) {
          tx = 0.0;
          ty = 0.14;
          tz = this.focusZ;
          rx = 0.0;
          ry = 0.0;
          sc = 1.38;
        } else if (this.focused) {
          tz = bp.z - 0.75;
          sc = 0.90;
        } else if (this.recedeAll) {
          tz = bp.z - 0.45;
        }
        m.position.x += (tx - m.position.x) * 0.10;
        m.position.y += (ty - m.position.y) * 0.10;
        m.position.z += (tz - m.position.z) * 0.10;
        m.rotation.x += (rx - m.rotation.x) * 0.10;
        m.rotation.y += (ry - m.rotation.y) * 0.10;
        const ns = m.scale.x + (sc - m.scale.x) * 0.10;
        m.scale.set(ns, ns, ns);
      }

      if (this.onFrame) this.onFrame(t);

      // Dual-eye Side-by-Side (SBS) Stereo render
      const dom = this.renderer.domElement;
      const w = dom.clientWidth;
      const h = dom.clientHeight;
      if (w < 2 || h < 2) return;
      const halfW = Math.floor(w / 2);
      const aspect = halfW / h;
      const halfIpd = this.ipd * 0.5 * (this.swapLR ? -1 : 1);

      this.camL.aspect = aspect;
      this.camL.position.set(-halfIpd, 0.05, this.camZ);
      this.camL.lookAt(0, 0, 0);
      this.camL.updateProjectionMatrix();

      this.camR.aspect = aspect;
      this.camR.position.set(halfIpd, 0.05, this.camZ);
      this.camR.lookAt(0, 0, 0);
      this.camR.updateProjectionMatrix();

      this.renderer.setViewport(0, 0, halfW, h);
      this.renderer.setScissor(0, 0, halfW, h);
      this.renderer.render(this.scene, this.camL);

      this.renderer.setViewport(halfW, 0, w - halfW, h);
      this.renderer.setScissor(halfW, 0, w - halfW, h);
      this.renderer.render(this.scene, this.camR);
    }
  }

  global.SbsStereoStage = SbsStereoStage;
})(window);
