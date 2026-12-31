// Unified Keyboard + Mouse + Gamepad input manager with live rebinding & localStorage persistence.

export const DEFAULT_BINDINGS = {
  forward:   { label: 'Gå framåt',          key: 'KeyW',       pad: -1 },
  back:      { label: 'Gå bakåt',           key: 'KeyS',       pad: -1 },
  left:      { label: 'Gå vänster',         key: 'KeyA',       pad: -1 },
  right:     { label: 'Gå höger',           key: 'KeyD',       pad: -1 },
  jump:      { label: 'Hoppa',              key: 'Space',      pad: 0  }, // A
  sprint:    { label: 'Springa',            key: 'ShiftLeft',  pad: 4  }, // LB
  interact:  { label: 'Interagera / Gräva', key: 'KeyE',       pad: 2  }, // X
  useTool:   { label: 'Använd verktyg',     key: 'Mouse0',     pad: 7  }, // RT
  mount:     { label: 'Rida / Stiga av',    key: 'KeyF',       pad: 1  }, // B
  sneak:     { label: 'Smyga (på/av)',      key: 'KeyC',       pad: 10 }, // L3
  whistle:   { label: 'Vissla på riddjur',  key: 'KeyG',       pad: 13 }, // Ner
  bag:       { label: 'Öppna ryggsäck',     key: 'KeyB',       pad: 3  }, // Y
  cycleTool: { label: 'Byt verktyg',        key: 'KeyQ',       pad: 5  }, // RB
  soothe:    { label: 'Klappa / Lugna riddjur', key: 'KeyR',   pad: 2  }, // X
  pause:     { label: 'Paus / Meny',        key: 'Escape',     pad: 9  }, // Start
};

const STORAGE_KEY = 'roaming_controls_v1';

export function prettyKey(code) {
  if (!code) return '—';
  if (code === 'Mouse0') return 'Vänsterklick';
  if (code === 'Mouse2') return 'Högerklick';
  if (code === 'Space') return 'Mellanslag';
  if (code === 'Escape') return 'Esc';
  if (code === 'ShiftLeft' || code === 'ShiftRight') return 'Shift';
  if (code.startsWith('Key')) return code.slice(3);
  if (code.startsWith('Digit')) return code.slice(5);
  return code;
}

export function prettyPad(btn) {
  if (btn === undefined || btn < 0) return '—';
  const names = {
    0: 'A / Kryss', 1: 'B / Cirkel', 2: 'X / Fyrkant', 3: 'Y / Triangel',
    4: 'LB / L1', 5: 'RB / R1', 6: 'LT / L2', 7: 'RT / R2',
    8: 'Select', 9: 'Start', 10: 'L3', 11: 'R3',
    12: 'Upp', 13: 'Ner', 14: 'Vänster', 15: 'Höger'
  };
  return names[btn] || `Knapp ${btn}`;
}

export class InputManager {
  constructor(canvas, callbacks) {
    this.canvas = canvas;
    this.cb = callbacks;
    this.keys = new Set();
    this.mouseButtons = new Set();
    this.lookDX = 0;
    this.lookDY = 0;
    this.zoomDelta = 0;
    this.pointerLocked = false;
    this.draggingOrbit = false;
    this.lastMouseX = 0;
    this.lastMouseY = 0;
    this.prevPadPause = false;
    this.prevPadBag = false;
    this.prevPadSneak = false;
    this.sneakToggled = false;
    this.prevPadButtons = [];
    this.rebindTarget = null; // { action, kind: 'key'|'pad', onDone }
    this.activeDevice = 'Tangentbord & Mus';

    this.settings = {
      mouseSens: 1.0,
      padSens: 1.0,
      invertY: false,
    };
    this.bindings = structuredClone(DEFAULT_BINDINGS);
    this.load();
    this._bindEvents();
  }

  load() {
    try {
      const raw = localStorage.getItem(STORAGE_KEY);
      if (!raw) return;
      const parsed = JSON.parse(raw);
      if (parsed.settings) Object.assign(this.settings, parsed.settings);
      if (parsed.bindings) {
        for (const k of Object.keys(DEFAULT_BINDINGS)) {
          if (parsed.bindings[k]) {
            this.bindings[k].key = parsed.bindings[k].key ?? DEFAULT_BINDINGS[k].key;
            this.bindings[k].pad = parsed.bindings[k].pad ?? DEFAULT_BINDINGS[k].pad;
          }
        }
        // Migrate old saves where cycleTool used KeyR before soothe existed
        if (!parsed.bindings.soothe && parsed.bindings.cycleTool?.key === 'KeyR') {
          this.bindings.cycleTool.key = 'KeyQ';
          this.bindings.soothe.key = 'KeyR';
          this.save();
        }
      }
    } catch (_) {}
  }

  save() {
    try {
      localStorage.setItem(STORAGE_KEY, JSON.stringify({
        settings: this.settings,
        bindings: this.bindings
      }));
    } catch (_) {}
  }

  resetDefaults() {
    this.bindings = structuredClone(DEFAULT_BINDINGS);
    this.settings = { mouseSens: 1.0, padSens: 1.0, invertY: false };
    this.save();
  }

  startRebind(action, kind, onDone) {
    this.rebindTarget = { action, kind, onDone };
  }

  cancelRebind() {
    this.rebindTarget = null;
  }

  _isCodeDown(code) {
    if (!code) return false;
    if (code === 'Mouse0') return this.mouseButtons.has(0);
    if (code === 'Mouse2') return this.mouseButtons.has(2);
    return this.keys.has(code);
  }

  _bindEvents() {
    window.addEventListener('keydown', (e) => {
      if (this.rebindTarget && this.rebindTarget.kind === 'key') {
        e.preventDefault();
        this.bindings[this.rebindTarget.action].key = e.code;
        const done = this.rebindTarget.onDone;
        this.rebindTarget = null;
        this.save();
        if (done) done();
        return;
      }

      this.activeDevice = 'Tangentbord & Mus';
      this.keys.add(e.code);

      if (e.ctrlKey && ['KeyS', 'KeyA', 'KeyD', 'KeyF', 'KeyG', 'KeyE', 'KeyR', 'KeyQ'].includes(e.code)) {
        e.preventDefault();
      }
      if (e.code === this.bindings.sneak.key && !e.repeat) {
        this.sneakToggled = !this.sneakToggled;
      }
      if (e.code === this.bindings.pause.key || e.code === 'Escape') {
        e.preventDefault();
        this.cb.onPauseToggle();
        return;
      }
      if (e.code === this.bindings.bag.key || e.code === 'Tab') {
        e.preventDefault();
        this.cb.onBagToggle();
        return;
      }
      if (e.code === 'Digit1') this.cb.onEquipTool(1);
      if (e.code === 'Digit2') this.cb.onEquipTool(2);
      if (e.code === 'Digit3') this.cb.onEquipTool(3);

      if (e.code === 'Space') e.preventDefault();
    });

    window.addEventListener('keyup', (e) => {
      this.keys.delete(e.code);
    });

    window.addEventListener('blur', () => {
      this.keys.clear();
      this.mouseButtons.clear();
      this.draggingOrbit = false;
      this.sneakToggled = false;
    });

    document.addEventListener('pointerlockchange', () => {
      this.pointerLocked = (document.pointerLockElement === this.canvas);
    });

    this.canvas.addEventListener('contextmenu', (e) => e.preventDefault());

    this.canvas.addEventListener('mousedown', (e) => {
      if (this.rebindTarget && this.rebindTarget.kind === 'key') {
        const mc = e.button === 0 ? 'Mouse0' : (e.button === 2 ? 'Mouse2' : null);
        if (mc) {
          this.bindings[this.rebindTarget.action].key = mc;
          const done = this.rebindTarget.onDone;
          this.rebindTarget = null;
          this.save();
          if (done) done();
        }
        return;
      }
      this.activeDevice = 'Tangentbord & Mus';
      this.mouseButtons.add(e.button);

      if (e.button === 2) {
        this.draggingOrbit = true;
        this.lastMouseX = e.clientX;
        this.lastMouseY = e.clientY;
      } else if (e.button === 0) {
        const rect = this.canvas.getBoundingClientRect();
        const ndcX = this.pointerLocked ? 0 : ((e.clientX - rect.left) / rect.width) * 2 - 1;
        const ndcY = this.pointerLocked ? 0 : -(((e.clientY - rect.top) / rect.height) * 2 - 1);
        this.cb.onClickRay(ndcX, ndcY);
      }
    });

    window.addEventListener('mouseup', (e) => {
      this.mouseButtons.delete(e.button);
      if (e.button === 2) this.draggingOrbit = false;
    });

    window.addEventListener('mousemove', (e) => {
      const s = 0.0032 * this.settings.mouseSens;
      const inv = this.settings.invertY ? -1 : 1;
      if (this.pointerLocked) {
        this.lookDX += e.movementX * s;
        this.lookDY += e.movementY * s * inv;
      } else if (this.draggingOrbit) {
        this.lookDX += (e.clientX - this.lastMouseX) * s * 1.4;
        this.lookDY += (e.clientY - this.lastMouseY) * s * 1.4 * inv;
        this.lastMouseX = e.clientX;
        this.lastMouseY = e.clientY;
      }
    });

    this.canvas.addEventListener('wheel', (e) => {
      this.zoomDelta += e.deltaY * 0.006;
    }, { passive: true });
  }

  sample(dt) {
    let moveX = 0, moveZ = 0;
    if (this._isCodeDown(this.bindings.forward.key) || this.keys.has('ArrowUp')) moveZ += 1;
    if (this._isCodeDown(this.bindings.back.key) || this.keys.has('ArrowDown')) moveZ -= 1;
    if (this._isCodeDown(this.bindings.right.key) || this.keys.has('ArrowRight')) moveX += 1;
    if (this._isCodeDown(this.bindings.left.key) || this.keys.has('ArrowLeft')) moveX -= 1;

    let jump = this._isCodeDown(this.bindings.jump.key) ? 1 : 0;
    let sprint = (this._isCodeDown(this.bindings.sprint.key) || this.keys.has('ShiftRight')) ? 1 : 0;
    let interact = this._isCodeDown(this.bindings.interact.key) ? 1 : 0;
    let useTool = (this.bindings.useTool.key !== 'Mouse0' && this._isCodeDown(this.bindings.useTool.key)) ? 1 : 0;
    let mount = this._isCodeDown(this.bindings.mount.key) ? 1 : 0;
    let cycleTool = this._isCodeDown(this.bindings.cycleTool.key) ? 1 : 0;
    let whistle = this._isCodeDown(this.bindings.whistle.key) ? 1 : 0;
    let soothe = this._isCodeDown(this.bindings.soothe.key) ? 1 : 0;

    // Gamepad API polling (works cleanly in Firefox & Chrome!)
    const pads = navigator.getGamepads ? navigator.getGamepads() : [];
    const pad = Array.from(pads).find(Boolean);
    if (pad) {
      const dead = (v) => (Math.abs(v) < 0.16 ? 0 : v);
      const lx = dead(pad.axes[0] || 0);
      const ly = dead(pad.axes[1] || 0);
      const rx = dead(pad.axes[2] || 0);
      const ry = dead(pad.axes[3] || 0);

      if (this.rebindTarget && this.rebindTarget.kind === 'pad') {
        for (let i = 0; i < pad.buttons.length; ++i) {
          const pressed = pad.buttons[i]?.pressed;
          if (pressed && !this.prevPadButtons[i]) {
            this.bindings[this.rebindTarget.action].pad = i;
            const done = this.rebindTarget.onDone;
            this.rebindTarget = null;
            this.save();
            if (done) done();
            break;
          }
        }
      } else {
        if (Math.abs(lx) > 0 || Math.abs(ly) > 0 || Math.abs(rx) > 0 || Math.abs(ry) > 0) {
          this.activeDevice = 'Kontroll';
        }
        moveX += lx;
        moveZ -= ly;
        const ps = 2.6 * this.settings.padSens * dt;
        const inv = this.settings.invertY ? -1 : 1;
        this.lookDX += rx * ps;
        this.lookDY += ry * ps * inv;

        const btn = (idx) => (idx >= 0 && pad.buttons[idx] && pad.buttons[idx].pressed);
        if (btn(this.bindings.jump.pad)) jump = 1;
        if (btn(this.bindings.sprint.pad)) sprint = 1;
        if (btn(this.bindings.interact.pad)) interact = 1;
        if (btn(this.bindings.useTool.pad)) useTool = 1;
        if (btn(this.bindings.mount.pad)) mount = 1;
        if (btn(this.bindings.whistle.pad)) whistle = 1;
        if (btn(this.bindings.cycleTool.pad)) cycleTool = 1;
        if (btn(this.bindings.soothe.pad)) soothe = 1;

        const padSneakNow = btn(this.bindings.sneak.pad);
        if (padSneakNow && !this.prevPadSneak) this.sneakToggled = !this.sneakToggled;
        this.prevPadSneak = padSneakNow;

        const pauseNow = btn(this.bindings.pause.pad) || btn(9);
        if (pauseNow && !this.prevPadPause) this.cb.onPauseToggle();
        this.prevPadPause = pauseNow;

        const bagNow = btn(this.bindings.bag.pad);
        if (bagNow && !this.prevPadBag) this.cb.onBagToggle();
        this.prevPadBag = bagNow;
      }

      this.prevPadButtons = pad.buttons.map((b) => !!b?.pressed);
    }

    if (sprint || jump || mount) this.sneakToggled = false;
    const sneak = this.sneakToggled ? 1 : 0;

    let reel = this.mouseButtons.has(0) ? 1 : 0;
    if (pad) {
      const rt = pad.buttons[7];
      if (rt && (rt.pressed || rt.value > 0.25)) reel = 1;
    }

    const out = {
      moveX: Math.max(-1, Math.min(1, moveX)),
      moveZ: Math.max(-1, Math.min(1, moveZ)),
      lookDX: this.lookDX,
      lookDY: this.lookDY,
      zoomDelta: this.zoomDelta,
      jump, sprint, interact, useTool, mount, cycleTool, sneak, whistle, soothe, reel
    };
    this.lookDX = 0;
    this.lookDY = 0;
    this.zoomDelta = 0;
    return out;
  }
}
