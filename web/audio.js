// Procedural Web Audio API soundscape (zero external audio files needed).
export class SoundEngine {
  constructor() {
    this.ctx = null;
    this.muted = false;
    this.windGain = null;
    this.windFilter = null;
    this.birdTimer = null;
    this.motifTimer = null;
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
    this._scheduleBirdsong();
    this._scheduleLydianMotif();
  }

  setMuted(m) {
    this.muted = !!m;
    if (this.windGain && this.ctx) {
      this.windGain.gain.setTargetAtTime(this.muted ? 0 : 0.032, this.ctx.currentTime, 0.18);
    }
  }

  _startWindAmbience() {
    const ctx = this.ctx;
    const len = ctx.sampleRate * 4;
    const buf = ctx.createBuffer(1, len, ctx.sampleRate);
    const d = buf.getChannelData(0);
    // Soft pink-ish filtered noise for warmer natural meadow breeze
    let b0 = 0, b1 = 0, b2 = 0;
    for (let i = 0; i < len; ++i) {
      const white = Math.random() * 2 - 1;
      b0 = 0.997 * b0 + white * 0.029;
      b1 = 0.985 * b1 + white * 0.032;
      b2 = 0.950 * b2 + white * 0.048;
      d[i] = (b0 + b1 + b2 + white * 0.015) * 1.4;
    }

    const src = ctx.createBufferSource();
    src.buffer = buf;
    src.loop = true;

    const filt = ctx.createBiquadFilter();
    filt.type = 'lowpass';
    filt.frequency.value = 450;
    filt.Q.value = 0.8;

    // LFO gently swells wind filter cutoff (260–640 Hz) and volume
    const lfo = ctx.createOscillator();
    lfo.type = 'sine';
    lfo.frequency.value = 0.09;

    const filtDepth = ctx.createGain();
    filtDepth.gain.value = 190;
    lfo.connect(filtDepth);
    filtDepth.connect(filt.frequency);

    const g = ctx.createGain();
    g.gain.value = this.muted ? 0 : 0.032;

    const gainDepth = ctx.createGain();
    gainDepth.gain.value = 0.012;
    lfo.connect(gainDepth);
    gainDepth.connect(g.gain);

    src.connect(filt);
    filt.connect(g);
    g.connect(ctx.destination);
    src.start();
    lfo.start();
    this.windGain = g;
    this.windFilter = filt;
  }

  _scheduleBirdsong() {
    const next = () => {
      const delay = 5000 + Math.random() * 5000;
      this.birdTimer = setTimeout(() => {
        if (this.ctx && !this.muted && this.ctx.state === 'running') this._playBirdChirp();
        next();
      }, delay);
    };
    next();
  }

  _playBirdChirp() {
    const ctx = this.ctx;
    const now = ctx.currentTime;
    const pan = ctx.createStereoPanner ? ctx.createStereoPanner() : null;
    if (pan) {
      pan.pan.value = Math.random() * 1.4 - 0.7;
      pan.connect(ctx.destination);
    }
    const out = pan || ctx.destination;
    const base = 1850 + Math.random() * 950;
    const chirps = Math.random() < 0.7 ? 2 : 3;
    for (let i = 0; i < chirps; ++i) {
      const t = now + i * (0.14 + Math.random() * 0.05);
      const o = ctx.createOscillator();
      const g = ctx.createGain();
      o.type = 'sine';
      o.frequency.setValueAtTime(base * (0.95 + i * 0.08), t);
      o.frequency.exponentialRampToValueAtTime(base * (1.28 + Math.random() * 0.12), t + 0.055);
      o.frequency.exponentialRampToValueAtTime(base * 0.92, t + 0.11);
      g.gain.setValueAtTime(0.0005, t);
      g.gain.linearRampToValueAtTime(0.018, t + 0.02);
      g.gain.exponentialRampToValueAtTime(0.0005, t + 0.12);
      o.connect(g);
      g.connect(out);
      o.start(t);
      o.stop(t + 0.14);
    }
  }

  _scheduleLydianMotif() {
    // Gentle F-Lydian / C-major pentatonic open-world piano/harp notes
    const scale = [349.23, 392.00, 440.00, 493.88, 523.25, 587.33, 659.25, 783.99];
    const next = () => {
      const delay = 13000 + Math.random() * 8000;
      this.motifTimer = setTimeout(() => {
        if (this.ctx && !this.muted && this.ctx.state === 'running') {
          const count = Math.random() < 0.55 ? 2 : 3;
          for (let i = 0; i < count; ++i) {
            const f = scale[Math.floor(Math.random() * scale.length)];
            setTimeout(() => this._pluck(f, 2.1, 0.032, (Math.random() - 0.5) * 0.5), i * (420 + Math.random() * 280));
          }
        }
        next();
      }, delay);
    };
    next();
  }

  _pluck(freq, dur = 1.4, vol = 0.04, panVal = 0) {
    if (!this.ctx || this.muted) return;
    const ctx = this.ctx;
    const t = ctx.currentTime;
    const o = ctx.createOscillator();
    const o2 = ctx.createOscillator();
    const filt = ctx.createBiquadFilter();
    const g = ctx.createGain();
    o.type = 'triangle';
    o2.type = 'sine';
    o.frequency.setValueAtTime(freq, t);
    o2.frequency.setValueAtTime(freq * 2, t);
    filt.type = 'lowpass';
    filt.frequency.setValueAtTime(freq * 4.5, t);
    filt.frequency.exponentialRampToValueAtTime(freq * 1.1, t + dur);
    g.gain.setValueAtTime(0.0008, t);
    g.gain.linearRampToValueAtTime(vol, t + 0.016);
    g.gain.exponentialRampToValueAtTime(0.0005, t + dur);

    o.connect(filt);
    o2.connect(filt);
    filt.connect(g);
    if (ctx.createStereoPanner && Math.abs(panVal) > 0.01) {
      const p = ctx.createStereoPanner();
      p.pan.value = panVal;
      g.connect(p);
      p.connect(ctx.destination);
    } else {
      g.connect(ctx.destination);
    }
    o.start(t);
    o2.start(t);
    o.stop(t + dur + 0.04);
    o2.stop(t + dur + 0.04);
  }

  _tone(freq, dur, type = 'sine', vol = 0.12, endFreq = null, delay = 0) {
    if (!this.ctx || this.muted) return;
    const t = this.ctx.currentTime + delay;
    const o = this.ctx.createOscillator();
    const g = this.ctx.createGain();
    o.type = type;
    o.frequency.setValueAtTime(freq, t);
    if (endFreq !== null) o.frequency.exponentialRampToValueAtTime(Math.max(20, endFreq), t + dur);
    g.gain.setValueAtTime(0.0008, t);
    g.gain.linearRampToValueAtTime(vol, t + 0.014);
    g.gain.exponentialRampToValueAtTime(0.0006, t + dur);
    o.connect(g);
    g.connect(this.ctx.destination);
    o.start(t);
    o.stop(t + dur + 0.03);
  }

  _noiseBurst(dur, freq, vol = 0.08, q = 1.2, delay = 0) {
    if (!this.ctx || this.muted) return;
    const ctx = this.ctx;
    const t = ctx.currentTime + delay;
    const len = Math.max(16, Math.floor(ctx.sampleRate * dur));
    const buf = ctx.createBuffer(1, len, ctx.sampleRate);
    const d = buf.getChannelData(0);
    for (let i = 0; i < len; ++i) d[i] = (Math.random() * 2 - 1) * (1 - i / len);
    const s = ctx.createBufferSource();
    s.buffer = buf;
    const f = ctx.createBiquadFilter();
    f.type = 'bandpass';
    f.frequency.value = freq;
    f.Q.value = q;
    const g = ctx.createGain();
    g.gain.value = vol;
    s.connect(f);
    f.connect(g);
    g.connect(ctx.destination);
    s.start(t);
  }

  playUi(kind) {
    if (!this.ctx || this.muted) return;
    if (kind === 'click') {
      this._tone(660, 0.055, 'triangle', 0.045, 520);
    } else if (kind === 'bag') {
      this._noiseBurst(0.11, 950, 0.05, 1.4);
      this._tone(420, 0.12, 'sine', 0.04, 580);
    } else if (kind === 'hover') {
      this._tone(880, 0.03, 'sine', 0.015);
    }
  }

  play(ev) {
    if (!this.ctx || this.muted) return;
    const j = 0.88 + Math.random() * 0.24; // ±12% organic pitch variation
    switch (ev) {
      case 1: // footstep (soft turf thump + crisp grass rustle)
        this._tone(96 * j, 0.055, 'sine', 0.042, 48 * j);
        this._noiseBurst(0.065, 520 * j, 0.042, 1.1);
        break;
      case 2: // gallop (layered hoof thump + dirt crunch)
        this._tone(122 * j, 0.075, 'triangle', 0.075, 58 * j);
        this._noiseBurst(0.095, 310 * j, 0.085, 0.9);
        this._noiseBurst(0.07, 1150 * j, 0.032, 1.6, 0.018);
        break;
      case 3: // jump
        this._tone(210 * j, 0.16, 'triangle', 0.075, 440 * j);
        this._noiseBurst(0.09, 900, 0.03, 1.5);
        break;
      case 4: // swing sword
        this._noiseBurst(0.16, 1550 * j, 0.095, 1.8);
        this._tone(360 * j, 0.12, 'sine', 0.035, 170 * j);
        break;
      case 5: // cut grass
        this._noiseBurst(0.18, 2400 * j, 0.11, 1.6);
        this._noiseBurst(0.12, 3400 * j, 0.055, 2.0, 0.03);
        break;
      case 6: // chop tree (woody resonant thud)
        this._tone(175 * j, 0.14, 'triangle', 0.14, 68 * j);
        this._tone(340 * j, 0.08, 'sine', 0.05, 140 * j);
        this._noiseBurst(0.11, 780 * j, 0.095, 1.3);
        break;
      case 7: // tree fall (creak + earthy crash)
        this._tone(145, 0.34, 'sawtooth', 0.05, 62);
        this._tone(96, 0.48, 'triangle', 0.11, 34, 0.16);
        this._noiseBurst(0.48, 340, 0.14, 0.8, 0.18);
        break;
      case 8: // sandy dig
        this._noiseBurst(0.22, 460 * j, 0.12, 0.9);
        this._noiseBurst(0.16, 1100 * j, 0.06, 1.4, 0.05);
        break;
      case 9: // sparkling celesta major-9th chest fanfare
        [523.25, 659.25, 783.99, 987.77, 1174.66].forEach((f, i) => {
          this._pluck(f, 1.5, 0.085, (i - 2) * 0.22);
        });
        setTimeout(() => this._tone(1567.98, 0.95, 'sine', 0.055), 320);
        break;
      case 10: // bubbly ascending water-drop mug fill
        this._noiseBurst(0.32, 1300, 0.08, 1.1);
        [380, 510, 660, 820].forEach((f, i) => {
          this._tone(f * j, 0.11, 'sine', 0.05, f * 1.25 * j, i * 0.07);
        });
        break;
      case 11: // refreshing drink
        this._tone(310, 0.13, 'sine', 0.08, 490);
        this._tone(430, 0.15, 'sine', 0.075, 650, 0.11);
        this._pluck(784, 0.65, 0.032, 0);
        break;
      case 12: // mount
        this._tone(210, 0.18, 'triangle', 0.095, 360);
        this._noiseBurst(0.12, 420, 0.055, 1.0);
        break;
      case 13: // dismount
        this._tone(330, 0.17, 'triangle', 0.085, 175);
        this._noiseBurst(0.1, 380, 0.045, 1.0, 0.06);
        break;
      case 14: // pickup sparkle
        this._pluck(587.33, 0.7, 0.085, -0.15);
        setTimeout(() => this._pluck(880.00, 0.95, 0.085, 0.15), 90);
        break;
      case 15: // cinematic BotW discovery fifth + warm chime
        this._pluck(293.66, 2.2, 0.08, -0.25);
        setTimeout(() => this._pluck(440.00, 2.2, 0.075, 0.25), 95);
        setTimeout(() => this._pluck(587.33, 2.0, 0.065, -0.1), 210);
        setTimeout(() => this._tone(880.00, 1.4, 'sine', 0.055), 340);
        setTimeout(() => this._tone(1174.66, 1.3, 'sine', 0.04), 480);
        break;
      case 16: // friendly NPC harp-pip
        this._pluck(440.00, 0.55, 0.065, 0.1);
        setTimeout(() => this._pluck(554.37, 0.65, 0.06, 0.2), 95);
        break;
      case 17: // frog croak
        this._tone(185 * j, 0.12, 'sawtooth', 0.018, 125 * j);
        this._tone(175 * j, 0.11, 'triangle', 0.022, 118 * j, 0.14);
        break;
      case 18: // empty mug deny thud
        this._tone(170, 0.14, 'triangle', 0.075, 115);
        this._noiseBurst(0.06, 620, 0.035, 1.5);
        break;
      case 19: // AUDIO_SOOTHE: warm gentle pat + ascending heart chime
        this._noiseBurst(0.08, 420, 0.055, 1.0);
        this._pluck(523.25, 0.55, 0.055, -0.1);
        setTimeout(() => this._pluck(659.25, 0.65, 0.055, 0.1), 85);
        break;
      case 20: // AUDIO_BUCK: snorty pitch-bent whinny + heavy hoof thud
        this._tone(420, 0.28, 'sawtooth', 0.045, 760);
        this._tone(740, 0.22, 'triangle', 0.04, 340, 0.14);
        this._tone(108, 0.14, 'triangle', 0.095, 48, 0.06);
        this._noiseBurst(0.16, 480, 0.09, 0.9, 0.06);
        break;
      case 21: // AUDIO_WHISTLE: crisp 2-tone BotW whistle
        this._tone(1560, 0.16, 'sine', 0.065, 2090);
        this._tone(2090, 0.22, 'sine', 0.06, 1860, 0.15);
        this._noiseBurst(0.22, 2200, 0.018, 2.5);
        break;
      case 22: // AUDIO_SPUR: energetic air whoosh + double hoofbeat
        this._noiseBurst(0.18, 1250, 0.085, 1.2);
        this._tone(132 * j, 0.08, 'triangle', 0.09, 54 * j);
        this._tone(146 * j, 0.09, 'triangle', 0.085, 62 * j, 0.09);
        break;
      case 23: // AUDIO_GLIDE_OPEN: crisp sail snap + rising airy whoosh
        this._noiseBurst(0.14, 1650 * j, 0.12, 1.1);
        this._noiseBurst(0.32, 680 * j, 0.075, 0.7, 0.04);
        this._tone(180 * j, 0.24, 'sine', 0.06, 420 * j, 0.02);
        break;
      case 24: // AUDIO_REALM_SHIFT: warm resonant low chime + fifth harmonic swell
        this._tone(110, 1.6, 'sine', 0.09, 146.83);
        this._pluck(220.0, 2.2, 0.08, -0.2);
        setTimeout(() => this._pluck(329.63, 2.4, 0.075, 0.2), 140);
        setTimeout(() => this._pluck(440.0, 2.0, 0.06, 0), 280);
        break;
      case 25: // AUDIO_FISH_CAST: crisp whoosh + water plop
        this._noiseBurst(0.16, 1750 * j, 0.085, 1.3);
        this._tone(520 * j, 0.14, 'sine', 0.075, 190 * j, 0.18);
        this._noiseBurst(0.12, 920 * j, 0.065, 1.2, 0.18);
        break;
      case 26: // AUDIO_FISH_BITE: lively splash + bright alert chime
        this._noiseBurst(0.24, 1180 * j, 0.12, 1.0);
        this._tone(740, 0.14, 'triangle', 0.09, 988);
        this._tone(988, 0.18, 'sine', 0.08, 1318, 0.09);
        break;
      case 27: // AUDIO_FISH_REEL: subtle mechanical reel click
        this._tone(920 * j, 0.032, 'triangle', 0.028, 520 * j);
        break;
      case 28: // AUDIO_FISH_CATCH: joyful fanfare triad + splash
        this._noiseBurst(0.28, 1080, 0.10, 0.9);
        [523.25, 659.25, 783.99, 1046.5].forEach((f, i) => {
          this._pluck(f, 1.1, 0.085, (i - 1.5) * 0.2);
        });
        break;
      case 29: // AUDIO_SWIM: soft rhythmic water stroke splash
        this._noiseBurst(0.22, 680 * j, 0.065, 0.85);
        this._tone(160 * j, 0.14, 'sine', 0.032, 95 * j, 0.02);
        break;
    }
  }

  setAtmosphere(snowStorm, volcanoGlow) {
    if (!this.ctx || !this.windGain || !this.windFilter || this.muted) return;
    const t = this.ctx.currentTime;
    const ss = Math.max(0, Math.min(1, snowStorm || 0));
    const vg = Math.max(0, Math.min(1, volcanoGlow || 0));
    const targetGain = 0.032 + ss * 0.115 + vg * 0.048;
    const targetFreq = 450 + ss * 1150 - vg * 190;
    this.windGain.gain.setTargetAtTime(targetGain, t, 0.25);
    this.windFilter.frequency.setTargetAtTime(Math.max(160, targetFreq), t, 0.25);
    this.windFilter.Q.setTargetAtTime(0.8 + ss * 2.4 + vg * 1.4, t, 0.25);
  }
}
