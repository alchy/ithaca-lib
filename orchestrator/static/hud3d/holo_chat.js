// @component hud3d/holo-chat
// @purpose Znovupouzitelny 3D holograficky stereo chat: Three.js 3D podklad + zrcadleny dual-eye DOM overlay,
//          ktery se pri aktivaci pole (focus) plynule prisune smerem k pozorovateli.
// @depends three
"use strict";

(function (global) {
  class HoloChat3D {
    constructor({ stage, chatL, chatR, logL, logR, inputL, inputR, sendL, sendR, onSend }) {
      this.stage = stage;
      this.chatL = chatL;
      this.chatR = chatR;
      this.logL = logL;
      this.logR = logR;
      this.inputL = inputL;
      this.inputR = inputR;
      this.onSend = onSend;
      this.active = false;
      this.anim = 0;

      // Three.js 3D backing plate that glides forward in Z on chat focus
      const g = new THREE.Group();
      const plate = new THREE.Mesh(
        new THREE.PlaneGeometry(2.35, 0.72),
        new THREE.MeshBasicMaterial({ color: 0x211f1c, transparent: true, opacity: 0.85, side: THREE.DoubleSide })
      );
      const border = new THREE.LineSegments(
        new THREE.EdgesGeometry(new THREE.PlaneGeometry(2.38, 0.75)),
        new THREE.LineBasicMaterial({ color: 0xe08a5b, transparent: true, opacity: 0.85 })
      );
      g.add(plate, border);
      g.position.set(0, -1.35, -0.65);
      this.mesh = stage.addStatic(g);

      this._wireInputs(sendL, sendR);
    }

    _wireInputs(sendL, sendR) {
      const pair = [this.inputL, this.inputR].filter(Boolean);
      const submit = async () => {
        const text = String((this.inputL && this.inputL.value) || (this.inputR && this.inputR.value) || "").trim();
        if (!text || !this.onSend) return;
        for (const inp of pair) inp.value = "";
        await this.onSend(text);
      };
      for (const inp of pair) {
        inp.addEventListener("focus", () => {
          this.active = true;
          this.stage.recedeAll = true;
        });
        inp.addEventListener("blur", () => {
          setTimeout(() => {
            const ae = document.activeElement;
            if (ae !== this.inputL && ae !== this.inputR) {
              this.active = false;
              this.stage.recedeAll = false;
            }
          }, 80);
        });
        inp.addEventListener("input", () => {
          for (const other of pair) {
            if (other !== inp) other.value = inp.value;
          }
        });
        inp.addEventListener("keydown", (e) => {
          if (e.key === "Enter") { e.preventDefault(); submit(); }
          else if (e.key === "Escape") { inp.blur(); this.active = false; this.stage.recedeAll = false; }
        });
      }
      if (sendL) sendL.onclick = submit;
      if (sendR) sendR.onclick = submit;
    }

    setMessages(items) {
      const slice = (items || []).slice(0, 4).reverse();
      [this.logL, this.logR].filter(Boolean).forEach((box) => {
        box.replaceChildren();
        for (const m of slice) {
          const line = document.createElement("div");
          line.className = "c-line";
          const tag = document.createElement("span");
          tag.className = "c-tag";
          tag.textContent = "[" + (m.kind || "msg") + "] ";
          const txt = document.createElement("span");
          txt.textContent = m.text || "";
          line.append(tag, txt);
          box.append(line);
        }
      });
    }

    update() {
      const target = this.active ? 1.0 : 0.0;
      this.anim += (target - this.anim) * 0.10;
      if (this.mesh) {
        this.mesh.position.z = -0.65 + this.anim * 2.45;
        this.mesh.position.y = -1.35 + this.anim * 0.65;
        const s = 0.92 + this.anim * 0.28;
        this.mesh.scale.set(s, s, s);
      }
      const scale = 0.88 + this.anim * 0.24;
      const ty = (1 - this.anim) * 26;
      const px = (this.anim * 16 - 4) * (this.stage.ipd / 0.24) * (this.stage.swapLR ? -1 : 1);
      if (this.chatL) {
        this.chatL.style.transform = `translate3d(${px.toFixed(1)}px, ${ty.toFixed(1)}px, 0) scale(${scale.toFixed(3)})`;
        this.chatL.classList.toggle("approached", this.anim > 0.35);
      }
      if (this.chatR) {
        this.chatR.style.transform = `translate3d(${(-px).toFixed(1)}px, ${ty.toFixed(1)}px, 0) scale(${scale.toFixed(3)})`;
        this.chatR.classList.toggle("approached", this.anim > 0.35);
      }
    }
  }

  global.HoloChat3D = HoloChat3D;
})(window);
