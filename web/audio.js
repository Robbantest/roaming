// Procedural Web Audio API soundscape (zero external audio files needed).
export class SoundEngine {
  constructor() {
    this.ctx = null;
    this.muted = false;
    this.windGain = null;
  }

  unlock() {
    if (this.ctx) {
      if (this.ctx.state === 'suspended') this.ctx.resume().catch(() => {});
      return;
    }
    const AC = window.AudioContext || window.webkitAudioContext;
    if (!AC) return;
    this.ctx = new AC();
    this._startWindAmbience();
  }

  setMuted(m) {
    this.muted = !!m;
    if (this.windGain && this.ctx) {
      this.windGain.gain.setTargetAtTime(this.muted ? 0 : 0.032, this.ctx.currentTime, 0.15);
    }
  }

  _startWindAmbience() {
    const ctx = this.ctx;
    const buf = ctx.createBuffer(1, ctx.sampleRate * 3, ctx.sampleRate);
    const d = buf.getChannelData(0);
    for (let i = 0; i < d.length; ++i) d[i] = (Math.random() * 2 - 1) * 0.4;
    const src = ctx.createBufferSource();
    src.buffer = buf;
    src.loop = true;
    const filt = ctx.createBiquadFilter();
    filt.type = 'lowpass';
    filt.frequency.value = 420;
    const g = ctx.createGain();
    g.gain.value = this.muted ? 0 : 0.032;
    src.connect(filt);
    filt.connect(g);
    g.connect(ctx.destination);
    src.start();
    this.windGain = g;
  }

  _tone(freq, dur, type = 'sine', vol = 0.12, endFreq = null) {
    if (!this.ctx || this.muted) return;
    const t = this.ctx.currentTime;
    const o = this.ctx.createOscillator();
    const g = this.ctx.createGain();
    o.type = type;
    o.frequency.setValueAtTime(freq, t);
    if (endFreq !== null) o.frequency.exponentialRampToValueAtTime(Math.max(20, endFreq), t + dur);
    g.gain.setValueAtTime(0.001, t);
    g.gain.linearRampToValueAtTime(vol, t + 0.015);
    g.gain.exponentialRampToValueAtTime(0.0008, t + dur);
    o.connect(g);
    g.connect(this.ctx.destination);
    o.start(t);
    o.stop(t + dur + 0.02);
  }

  _noiseBurst(dur, freq, vol = 0.08) {
    if (!this.ctx || this.muted) return;
    const ctx = this.ctx;
    const len = Math.floor(ctx.sampleRate * dur);
    const buf = ctx.createBuffer(1, len, ctx.sampleRate);
    const d = buf.getChannelData(0);
    for (let i = 0; i < len; ++i) d[i] = (Math.random() * 2 - 1) * (1 - i / len);
    const s = ctx.createBufferSource();
    s.buffer = buf;
    const f = ctx.createBiquadFilter();
    f.type = 'bandpass';
    f.frequency.value = freq;
    const g = ctx.createGain();
    g.gain.value = vol;
    s.connect(f);
    f.connect(g);
    g.connect(ctx.destination);
    s.start();
  }

  play(ev) {
    if (!this.ctx || this.muted) return;
    switch (ev) {
      case 1: this._noiseBurst(0.07, 460, 0.045); break; // step
      case 2: this._noiseBurst(0.09, 260, 0.09); this._tone(110, 0.06, 'triangle', 0.06, 70); break; // gallop
      case 3: this._tone(210, 0.14, 'triangle', 0.08, 420); break; // jump
      case 4: this._noiseBurst(0.14, 1400, 0.09); break; // swing sword
      case 5: this._noiseBurst(0.16, 2200, 0.11); break; // cut grass
      case 6: this._tone(155, 0.12, 'triangle', 0.14, 65); this._noiseBurst(0.1, 700, 0.09); break; // chop tree
      case 7: this._tone(100, 0.45, 'sawtooth', 0.07, 40); this._noiseBurst(0.4, 340, 0.12); break; // tree fall
      case 8: this._noiseBurst(0.22, 480, 0.13); break; // dig
      case 9: // chest open chime!
        this._tone(523, 0.28, 'triangle', 0.11);
        setTimeout(() => this._tone(659, 0.30, 'triangle', 0.11), 80);
        setTimeout(() => this._tone(784, 0.42, 'triangle', 0.12), 160);
        setTimeout(() => this._tone(1046, 0.55, 'sine', 0.10), 250);
        break;
      case 10: this._noiseBurst(0.28, 1200, 0.09); this._tone(380, 0.25, 'sine', 0.06, 720); break; // mug fill
      case 11: this._tone(320, 0.14, 'sine', 0.09, 520); setTimeout(() => this._tone(420, 0.18, 'sine', 0.08, 640), 110); break; // drink
      case 12: this._tone(240, 0.2, 'triangle', 0.1, 380); break; // mount
      case 13: this._tone(320, 0.18, 'triangle', 0.09, 190); break; // dismount
      case 14: this._tone(587, 0.22, 'sine', 0.11); setTimeout(() => this._tone(880, 0.32, 'sine', 0.11), 100); break; // pickup
      case 15: // peaceful discovery chord
        [392, 494, 587, 784].forEach((f, i) => setTimeout(() => this._tone(f, 0.85, 'sine', 0.085), i * 110));
        break;
      case 16: this._tone(440, 0.18, 'sine', 0.07, 554); break; // NPC wave
      case 17: this._tone(190, 0.14, 'square', 0.025, 130); break; // frog ribbit
      case 18: this._tone(180, 0.16, 'triangle', 0.08, 130); break; // empty mug deny
    }
  }
}
