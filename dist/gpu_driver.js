// Thin WebGL2 driver executing render commands produced by the C++ Wasm renderer.
import { parseGlbToRoamingMesh } from './gltf_loader.js';

export class GpuDriver {
  constructor(canvas, wasmExports, readCStr) {
    this.canvas = canvas;
    this.wasm = wasmExports;
    this.readCStr = readCStr;

    const gl = canvas.getContext('webgl2', {
      antialias: false,
      alpha: false,
      powerPreference: 'high-performance',
      preserveDrawingBuffer: true
    });
    if (!gl) throw new Error('WebGL2 stöds inte i denna webbläsare.');
    this.gl = gl;

    // Try float/half-float HDR render target with graceful RGBA8 fallback for Firefox/Chrome compatibility
    this.floatExt = gl.getExtension('EXT_color_buffer_float');
    this.useHdr = !!this.floatExt;
    this.shadowSize = 2048;
    this.shadowSizeNear = 1536;
    this.quality = 1;
    this.lastGrassVersion = 0;
    this.defaultMeshes = new Map();

    this._initShaders();
    this._initBuffers();
    this._initShadowMap();
    this._initPbrTextures();
    this._initSceneFbo(1280, 720);
    this._uploadAllMeshes();
  }

  _compile(type, src, label) {
    const gl = this.gl;
    const s = gl.createShader(type);
    gl.shaderSource(s, src);
    gl.compileShader(s);
    if (!gl.getShaderParameter(s, gl.COMPILE_STATUS)) {
      const log = gl.getShaderInfoLog(s);
      console.error(`Shader error (${label}):`, log);
      throw new Error(`Shaderfel (${label}): ${log}`);
    }
    return s;
  }

  _link(vsId, fsId, label) {
    const gl = this.gl;
    const vs = this._compile(gl.VERTEX_SHADER, this.readCStr(this.wasm.get_shader(vsId)), `${label}.vs`);
    const fs = this._compile(gl.FRAGMENT_SHADER, this.readCStr(this.wasm.get_shader(fsId)), `${label}.fs`);
    const p = gl.createProgram();
    gl.attachShader(p, vs);
    gl.attachShader(p, fs);
    gl.linkProgram(p);
    if (!gl.getProgramParameter(p, gl.LINK_STATUS)) {
      throw new Error(`Länkfel (${label}): ${gl.getProgramInfoLog(p)}`);
    }
    gl.deleteShader(vs);
    gl.deleteShader(fs);
    return p;
  }

  _initShaders() {
    const gl = this.gl;
    this.progShadowStatic = this._link(0, 2, 'shadowStatic');
    this.progShadowInst = this._link(1, 2, 'shadowInst');
    this.progWorldStatic = this._link(3, 5, 'worldStatic');
    this.progWorldInst = this._link(4, 5, 'worldInst');
    this.progGrass = this._link(6, 7, 'grass');
    this.progWater = this._link(8, 9, 'water');
    this.progSky = this._link(10, 11, 'sky');
    this.progParticle = this._link(12, 13, 'particle');
    this.progPost = this._link(14, 15, 'post');
    this.progCottage = this._link(16, 17, 'cottage');

    const getU = (p, names) => {
      const out = {};
      for (const n of names) out[n] = gl.getUniformLocation(p, n);
      return out;
    };
    const worldNames = ['uViewProj', 'uLightVP', 'uLightVPNear', 'uShadowMap', 'uShadowMapNear', 'uPbrAlbedo', 'uPbrNormal', 'uCamPos', 'uPlayerPos', 'uSunDir', 'uTime', 'uQuality', 'uRealmBlend', 'uCaveFactor', 'uVolcanoGlow', 'uSnowStorm', 'uPointLights', 'uPointLightCount'];
    this.uShadowStatic = getU(this.progShadowStatic, ['uLightVP']);
    this.uShadowInst = getU(this.progShadowInst, ['uLightVP']);
    this.uWorldStatic = getU(this.progWorldStatic, worldNames);
    this.uWorldInst = getU(this.progWorldInst, worldNames);
    this.uCottage = getU(this.progCottage, worldNames);
    this.uGrass = getU(this.progGrass, ['uViewProj', 'uLightVP', 'uLightVPNear', 'uShadowMap', 'uShadowMapNear', 'uCamPos', 'uSunDir', 'uPlayerPos', 'uTime', 'uRealmBlend', 'uCaveFactor', 'uVolcanoGlow', 'uSnowStorm', 'uPointLights', 'uPointLightCount']);
    this.uWater = getU(this.progWater, ['uViewProj', 'uCamPos', 'uSunDir', 'uTime', 'uQuality', 'uRealmBlend', 'uCaveFactor', 'uPlayerPos', 'uBobberPos', 'uSceneColor', 'uSceneDepth', 'uResolution', 'uVolcanoGlow', 'uSnowStorm']);
    this.uSky = getU(this.progSky, ['uInvViewProj', 'uCamPos', 'uSunDir', 'uTime', 'uRealmBlend', 'uCaveFactor', 'uVolcanoGlow', 'uSnowStorm']);
    this.uParticle = getU(this.progParticle, ['uViewProj', 'uCamRight', 'uCamUp']);
    this.uPost = getU(this.progPost, ['uScene', 'uDepth', 'uTexelSize', 'uWakeFade', 'uQuality', 'uSunScreen', 'uRealmBlend', 'uCaveFactor', 'uVolcanoGlow', 'uSnowStorm', 'uTime']);
  }

  _initBuffers() {
    const gl = this.gl;
    this.instanceVbo = gl.createBuffer();
    gl.bindBuffer(gl.ARRAY_BUFFER, this.instanceVbo);
    gl.bufferData(gl.ARRAY_BUFFER, 6144 * 80, gl.DYNAMIC_DRAW);

    this.grassVbo = gl.createBuffer();
    gl.bindBuffer(gl.ARRAY_BUFFER, this.grassVbo);
    gl.bufferData(gl.ARRAY_BUFFER, 30000 * 32, gl.DYNAMIC_DRAW);

    this.particleVbo = gl.createBuffer();
    gl.bindBuffer(gl.ARRAY_BUFFER, this.particleVbo);
    gl.bufferData(gl.ARRAY_BUFFER, 1600 * 32, gl.DYNAMIC_DRAW);

    this.emptyVao = gl.createVertexArray();
  }

  _initShadowMap() {
    const gl = this.gl;
    const makeShadow = (size) => {
      const tex = gl.createTexture();
      gl.bindTexture(gl.TEXTURE_2D, tex);
      gl.texImage2D(gl.TEXTURE_2D, 0, gl.DEPTH_COMPONENT24, size, size, 0, gl.DEPTH_COMPONENT, gl.UNSIGNED_INT, null);
      gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, gl.NEAREST);
      gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MAG_FILTER, gl.NEAREST);
      gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_S, gl.CLAMP_TO_EDGE);
      gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_T, gl.CLAMP_TO_EDGE);
      const fbo = gl.createFramebuffer();
      gl.bindFramebuffer(gl.FRAMEBUFFER, fbo);
      gl.framebufferTexture2D(gl.FRAMEBUFFER, gl.DEPTH_ATTACHMENT, gl.TEXTURE_2D, tex, 0);
      gl.drawBuffers([gl.NONE]);
      gl.readBuffer(gl.NONE);
      return { tex, fbo };
    };
    const far = makeShadow(this.shadowSize);
    this.shadowTex = far.tex;
    this.shadowFbo = far.fbo;
    const near = makeShadow(this.shadowSizeNear);
    this.shadowTexNear = near.tex;
    this.shadowFboNear = near.fbo;
    gl.bindFramebuffer(gl.FRAMEBUFFER, null);
  }

  _initPbrTextures() {
    const gl = this.gl;
    const S = 256;
    const LAYERS = 7;
    const albData = new Uint8Array(S * S * LAYERS * 4);
    const nrmData = new Uint8Array(S * S * LAYERS * 4);
    const height = new Float32Array(S * S);

    const hash2 = (x, y, p, s) => {
      const wx = ((x % p) + p) % p;
      const wy = ((y % p) + p) % p;
      let h = Math.imul(wx, 374761393) + Math.imul(wy, 668265263) + Math.imul(s, 1442695041);
      h = Math.imul(h ^ (h >>> 13), 1274126177);
      return ((h ^ (h >>> 16)) >>> 0) / 4294967295;
    };
    const vnoise = (u, v, p, s) => {
      const x = u * p, y = v * p;
      const xi = Math.floor(x), yi = Math.floor(y);
      const fx = x - xi, fy = y - yi;
      const sx = fx * fx * (3 - 2 * fx), sy = fy * fy * (3 - 2 * fy);
      const a = hash2(xi, yi, p, s), b = hash2(xi + 1, yi, p, s);
      const c = hash2(xi, yi + 1, p, s), d = hash2(xi + 1, yi + 1, p, s);
      return (a + (b - a) * sx) + ((c + (d - c) * sx) - (a + (b - a) * sx)) * sy;
    };
    const fbm = (u, v, baseP, s) => (
      vnoise(u, v, baseP, s) * 0.52 +
      vnoise(u, v, baseP * 2, s + 17) * 0.28 +
      vnoise(u, v, baseP * 4, s + 31) * 0.14 +
      vnoise(u, v, baseP * 8, s + 53) * 0.06
    );
    const clamp8 = (x) => Math.max(0, Math.min(255, Math.round(x * 255)));

    // Precompute tiled Voronoi site arrays (Layer 1 granite, Layer 3 pebbles, Layer 6 fieldstone)
    const granitePts = [];
    for (let i = 0; i < 28; ++i) {
      granitePts.push([hash2(i, 3, 997, 107), hash2(i, 5, 997, 193), 0.78 + hash2(i, 7, 997, 257) * 0.44]);
    }
    const pebblePts = [];
    for (let i = 0; i < 64; ++i) {
      pebblePts.push([hash2(i, 1, 997, 303), hash2(i, 2, 997, 409), 0.72 + hash2(i, 3, 997, 521) * 0.52]);
    }
    const fieldPts = [];
    for (let i = 0; i < 40; ++i) {
      fieldPts.push([hash2(i, 4, 997, 907), hash2(i, 6, 997, 941), 0.76 + hash2(i, 8, 997, 977) * 0.46]);
    }

    for (let layer = 0; layer < LAYERS; ++layer) {
      const baseOff = layer * S * S * 4;
      for (let y = 0; y < S; ++y) {
        const v = y / S;
        for (let x = 0; x < S; ++x) {
          const u = x / S;
          const idx = y * S + x;
          let r = 0.6, g = 0.6, b = 0.6, rough = 0.8, h = 0.5;

          if (layer === 0) {
            // Oak wood planks
            const plankN = 4;
            const py = v * plankN;
            const pRow = Math.floor(py);
            const pFrac = py - pRow;
            const seam = Math.min(pFrac, 1 - pFrac);
            const seamMask = Math.min(1, seam / 0.045);
            const endOff = hash2(pRow, 0, 17, 11) * 0.9;
            const endFrac = ((u + endOff) % 1 + 1) % 1;
            const endMask = Math.min(1, Math.min(endFrac, 1 - endFrac) / 0.025);
            const joint = seamMask * endMask;
            const grain = fbm(u * 1.0, v * 1.0 + Math.sin(u * Math.PI * 2 + pRow * 2.1) * 0.03, 12, 10 + pRow);
            const fine = vnoise(u, v, 32, 23);
            const tone = 0.82 + hash2(pRow, 7, 17, 91) * 0.30;
            h = (0.35 + grain * 0.45 + fine * 0.14) * (0.25 + 0.75 * joint);
            r = (0.44 + grain * 0.24) * tone * (0.38 + 0.62 * joint);
            g = (0.30 + grain * 0.17) * tone * (0.36 + 0.64 * joint);
            b = (0.18 + grain * 0.10) * tone * (0.34 + 0.66 * joint);
            rough = 0.64 + (1 - grain) * 0.18 + (1 - joint) * 0.12;
          } else if (layer === 1) {
            // Irregular fractured Voronoi granite & cliff rock (ZERO grid/checkered lines!)
            const warpU = (fbm(u, v, 4, 41) - 0.5) * 0.14;
            const warpV = (fbm(u, v, 4, 67) - 0.5) * 0.14;
            const wu = ((u + warpU) % 1 + 1) % 1;
            const wv = ((v + warpV) % 1 + 1) % 1;
            let d1 = 9, d2 = 9, gid = 0;
            for (let i = 0; i < granitePts.length; ++i) {
              const p = granitePts[i];
              let dx = Math.abs(wu - p[0]); if (dx > 0.5) dx = 1 - dx;
              let dy = Math.abs(wv - p[1]); if (dy > 0.5) dy = 1 - dy;
              const d = Math.hypot(dx, dy) / p[2];
              if (d < d1) { d2 = d1; d1 = d; gid = i; }
              else if (d < d2) d2 = d;
            }
            const crack = Math.max(0, Math.min(1, (d2 - d1) / 0.028));
            const ridge = 1 - Math.abs(fbm(u, v, 10, 131) * 2 - 1);
            const strata = Math.sin((v * 5 + u * 2 + fbm(u, v, 6, 157) * 1.45) * Math.PI * 2) * 0.5 + 0.5;
            const grain = vnoise(u, v, 32, 173);
            const idTone = hash2(gid, 11, 997, 223);
            const lichen = Math.max(0, Math.min(1, (fbm(u, v, 8, 199) - 0.62) * 3.2)) * crack;
            h = crack * (0.34 + 0.34 * ridge + 0.20 * strata + 0.12 * grain) + 0.05 * (1 - crack);
            const warm = idTone * 0.08;
            let rr = (0.36 + warm + strata * 0.12 + grain * 0.08 + ridge * 0.10) * (0.48 + 0.52 * crack);
            let rg = (0.35 + warm * 0.5 + strata * 0.11 + grain * 0.08 + ridge * 0.09) * (0.48 + 0.52 * crack);
            let rb = (0.34 - warm * 0.4 + strata * 0.10 + grain * 0.08 + ridge * 0.08) * (0.50 + 0.50 * crack);
            r = rr * (1 - lichen * 0.45) + 0.34 * lichen * 0.45;
            g = rg * (1 - lichen * 0.45) + 0.43 * lichen * 0.45;
            b = rb * (1 - lichen * 0.45) + 0.29 * lichen * 0.45;
            rough = 0.78 + (1 - ridge) * 0.10 + (1 - crack) * 0.08;
          } else if (layer === 2) {
            // Forest moss / meadow loam
            const f1 = fbm(u, v, 8, 211);
            const f2 = fbm(u, v, 20, 263);
            const turf = Math.max(0, Math.min(1, f1 * 0.62 + f2 * 0.38));
            h = turf * 0.85 + vnoise(u, v, 32, 277) * 0.15;
            r = 0.28 + turf * 0.22;
            g = 0.42 + turf * 0.28;
            b = 0.22 + turf * 0.12;
            rough = 0.78 + (1 - turf) * 0.18;
          } else if (layer === 3) {
            // Wet river pebbles (tiled Voronoi)
            let d1 = 9, d2 = 9, pid = 0;
            for (let i = 0; i < pebblePts.length; ++i) {
              const p = pebblePts[i];
              let dx = Math.abs(u - p[0]); if (dx > 0.5) dx = 1 - dx;
              let dy = Math.abs(v - p[1]); if (dy > 0.5) dy = 1 - dy;
              const d = Math.hypot(dx, dy) / p[2];
              if (d < d1) { d2 = d1; d1 = d; pid = i; }
              else if (d < d2) d2 = d;
            }
            const edge = Math.max(0, Math.min(1, (d2 - d1) / 0.032));
            const dome = Math.max(0, Math.min(1, 1 - d1 * 6.5));
            const tone = hash2(pid, 9, 997, 613);
            const speck = vnoise(u, v, 32, 617);
            h = edge * (0.25 + dome * 0.75);
            const pr = 0.24 + tone * 0.24 + speck * 0.08;
            const pg = 0.23 + tone * 0.20 + speck * 0.07;
            const pb = 0.21 + tone * 0.18 + speck * 0.06;
            r = 0.11 * (1 - edge) + pr * edge;
            g = 0.10 * (1 - edge) + pg * edge;
            b = 0.09 * (1 - edge) + pb * edge;
            rough = 0.16 + (1 - edge) * 0.34 + speck * 0.08;
          } else if (layer === 4) {
            // Thatch / fibrous bark
            const course = (v * 6) % 1;
            const strand = vnoise(u, v, 24, 701) * 0.65 + fbm(u, v * 0.5, 16, 733) * 0.35;
            const rib = 0.5 + 0.5 * Math.sin((u * 32 + strand * 1.4) * Math.PI * 2);
            h = (strand * 0.6 + rib * 0.25) * (0.45 + 0.55 * course);
            r = (0.48 + strand * 0.24) * (0.72 + 0.28 * course);
            g = (0.37 + strand * 0.18) * (0.72 + 0.28 * course);
            b = (0.22 + strand * 0.12) * (0.70 + 0.30 * course);
            rough = 0.78 + (1 - rib) * 0.16;
          } else if (layer === 5) {
            // Hand-troweled lime plaster
            const t1 = fbm(u, v, 6, 809);
            const t2 = fbm(u, v, 18, 829);
            const trowel = Math.sin((u * 3 + v * 2 + t1 * 1.6) * Math.PI * 2) * 0.5 + 0.5;
            h = t1 * 0.45 + t2 * 0.30 + trowel * 0.25;
            r = 0.74 + t1 * 0.14 + t2 * 0.06;
            g = 0.70 + t1 * 0.14 + t2 * 0.05;
            b = 0.62 + t1 * 0.12 + t2 * 0.04;
            rough = 0.74 + (1 - trowel) * 0.16;
          } else {
            // Layer 6: Organic fairytale fieldstone masonry (40 warped Voronoi cobble stones + mossy mortar!)
            const warpU = (fbm(u, v, 5, 853) - 0.5) * 0.065;
            const warpV = (fbm(u, v, 5, 877) - 0.5) * 0.065;
            const wu = ((u + warpU) % 1 + 1) % 1;
            const wv = ((v + warpV) % 1 + 1) % 1;
            let d1 = 9, d2 = 9, fid = 0;
            for (let i = 0; i < fieldPts.length; ++i) {
              const p = fieldPts[i];
              let dx = Math.abs(wu - p[0]); if (dx > 0.5) dx = 1 - dx;
              let dy = Math.abs(wv - p[1]); if (dy > 0.5) dy = 1 - dy;
              const d = Math.hypot(dx, dy) / p[2];
              if (d < d1) { d2 = d1; d1 = d; fid = i; }
              else if (d < d2) d2 = d;
            }
            const stone = Math.max(0, Math.min(1, (d2 - d1) / 0.036));
            const dome = Math.max(0, Math.min(1, 1 - d1 * 5.2));
            const tone = hash2(fid, 13, 997, 991);
            const warm = (hash2(fid, 17, 997, 953) - 0.5) * 0.10;
            const speck = fbm(u, v, 16, 919);
            const moss = Math.max(0, Math.min(1, (fbm(u, v, 6, 929) - 0.44) * 2.8)) * (1 - stone * 0.80);
            h = stone * (0.42 + dome * 0.34 + speck * 0.24) + 0.04 * (1 - stone);
            const sr = (0.40 + tone * 0.22 + warm) * (0.78 + speck * 0.36);
            const sg = (0.39 + tone * 0.20 + warm * 0.4) * (0.78 + speck * 0.36);
            const sb = (0.36 + tone * 0.18 - warm * 0.5) * (0.78 + speck * 0.34);
            const mr = 0.15 * (1 - moss) + 0.16 * moss;
            const mg = 0.16 * (1 - moss) + 0.34 * moss;
            const mb = 0.13 * (1 - moss) + 0.12 * moss;
            r = mr * (1 - stone) + sr * stone;
            g = mg * (1 - stone) + sg * stone;
            b = mb * (1 - stone) + sb * stone;
            rough = 0.66 + speck * 0.16 + (1 - stone) * 0.22 + moss * 0.06;
          }

          height[idx] = h;
          const o = baseOff + idx * 4;
          albData[o + 0] = clamp8(r);
          albData[o + 1] = clamp8(g);
          albData[o + 2] = clamp8(b);
          albData[o + 3] = clamp8(rough);
        }
      }

      // Wrapped 3x3 Sobel normal + cavity AO pass
      const hAt = (px, py) => height[(((py % S) + S) % S) * S + (((px % S) + S) % S)];
      const strength = (layer === 6) ? 3.6 : (layer === 1 ? 3.4 : (layer === 3 ? 3.2 : (layer === 0 || layer === 4 ? 2.6 : 1.7)));
      for (let y = 0; y < S; ++y) {
        for (let x = 0; x < S; ++x) {
          const tl = hAt(x - 1, y - 1), tc = hAt(x, y - 1), tr = hAt(x + 1, y - 1);
          const ml = hAt(x - 1, y),                        mr = hAt(x + 1, y);
          const bl = hAt(x - 1, y + 1), bc = hAt(x, y + 1), br = hAt(x + 1, y + 1);
          const dx = (tr + 2 * mr + br) - (tl + 2 * ml + bl);
          const dy = (bl + 2 * bc + br) - (tl + 2 * tc + tr);
          let nx = -dx * strength, ny = -dy * strength, nz = 1.0;
          const nl = Math.hypot(nx, ny, nz) || 1;
          nx /= nl; ny /= nl; nz /= nl;
          const avg = (tl + tc + tr + ml + mr + bl + bc + br) / 8;
          const ao = Math.max(0.45, Math.min(1.0, 0.88 + (hAt(x, y) - avg) * 1.4));
          const o = baseOff + (y * S + x) * 4;
          nrmData[o + 0] = clamp8(nx * 0.5 + 0.5);
          nrmData[o + 1] = clamp8(ny * 0.5 + 0.5);
          nrmData[o + 2] = clamp8(nz * 0.5 + 0.5);
          nrmData[o + 3] = clamp8(ao);
        }
      }
    }

    const uploadArr = (data) => {
      const tex = gl.createTexture();
      gl.bindTexture(gl.TEXTURE_2D_ARRAY, tex);
      gl.texImage3D(gl.TEXTURE_2D_ARRAY, 0, gl.RGBA8, S, S, LAYERS, 0, gl.RGBA, gl.UNSIGNED_BYTE, data);
      gl.texParameteri(gl.TEXTURE_2D_ARRAY, gl.TEXTURE_WRAP_S, gl.REPEAT);
      gl.texParameteri(gl.TEXTURE_2D_ARRAY, gl.TEXTURE_WRAP_T, gl.REPEAT);
      gl.texParameteri(gl.TEXTURE_2D_ARRAY, gl.TEXTURE_MIN_FILTER, gl.LINEAR_MIPMAP_LINEAR);
      gl.texParameteri(gl.TEXTURE_2D_ARRAY, gl.TEXTURE_MAG_FILTER, gl.LINEAR);
      gl.generateMipmap(gl.TEXTURE_2D_ARRAY);
      return tex;
    };
    this.pbrAlbedoTex = uploadArr(albData);
    this.pbrNormalTex = uploadArr(nrmData);
    gl.bindTexture(gl.TEXTURE_2D_ARRAY, null);
  }

  _initSceneFbo(w, h) {
    const gl = this.gl;
    if (this.sceneFbo) {
      gl.deleteFramebuffer(this.sceneFbo);
      gl.deleteTexture(this.sceneColor);
      if (this.sceneDepthTex) gl.deleteTexture(this.sceneDepthTex);
    }
    if (this.waterBgFbo) {
      gl.deleteFramebuffer(this.waterBgFbo);
      gl.deleteTexture(this.waterBgColor);
      gl.deleteTexture(this.waterBgDepth);
    }
    this.fboW = Math.max(1, w);
    this.fboH = Math.max(1, h);

    const makeColorTex = (hdr) => {
      const t = gl.createTexture();
      gl.bindTexture(gl.TEXTURE_2D, t);
      gl.texImage2D(gl.TEXTURE_2D, 0, hdr ? gl.RGBA16F : gl.RGBA8, this.fboW, this.fboH, 0, gl.RGBA, hdr ? gl.HALF_FLOAT : gl.UNSIGNED_BYTE, null);
      gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, gl.LINEAR);
      gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MAG_FILTER, gl.LINEAR);
      gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_S, gl.CLAMP_TO_EDGE);
      gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_T, gl.CLAMP_TO_EDGE);
      return t;
    };
    const makeDepthTex = () => {
      const t = gl.createTexture();
      gl.bindTexture(gl.TEXTURE_2D, t);
      gl.texImage2D(gl.TEXTURE_2D, 0, gl.DEPTH_COMPONENT24, this.fboW, this.fboH, 0, gl.DEPTH_COMPONENT, gl.UNSIGNED_INT, null);
      gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, gl.NEAREST);
      gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MAG_FILTER, gl.NEAREST);
      gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_S, gl.CLAMP_TO_EDGE);
      gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_T, gl.CLAMP_TO_EDGE);
      return t;
    };

    this.sceneColor = makeColorTex(this.useHdr);
    this.sceneDepthTex = makeDepthTex();

    this.sceneFbo = gl.createFramebuffer();
    gl.bindFramebuffer(gl.FRAMEBUFFER, this.sceneFbo);
    gl.framebufferTexture2D(gl.FRAMEBUFFER, gl.COLOR_ATTACHMENT0, gl.TEXTURE_2D, this.sceneColor, 0);
    gl.framebufferTexture2D(gl.FRAMEBUFFER, gl.DEPTH_ATTACHMENT, gl.TEXTURE_2D, this.sceneDepthTex, 0);

    if (gl.checkFramebufferStatus(gl.FRAMEBUFFER) !== gl.FRAMEBUFFER_COMPLETE && this.useHdr) {
      this.useHdr = false;
      gl.bindTexture(gl.TEXTURE_2D, this.sceneColor);
      gl.texImage2D(gl.TEXTURE_2D, 0, gl.RGBA8, this.fboW, this.fboH, 0, gl.RGBA, gl.UNSIGNED_BYTE, null);
    }

    // Matching background snapshot FBO blitted right before water pass for feedback-free refraction!
    this.waterBgColor = makeColorTex(this.useHdr);
    this.waterBgDepth = makeDepthTex();
    this.waterBgFbo = gl.createFramebuffer();
    gl.bindFramebuffer(gl.FRAMEBUFFER, this.waterBgFbo);
    gl.framebufferTexture2D(gl.FRAMEBUFFER, gl.COLOR_ATTACHMENT0, gl.TEXTURE_2D, this.waterBgColor, 0);
    gl.framebufferTexture2D(gl.FRAMEBUFFER, gl.DEPTH_ATTACHMENT, gl.TEXTURE_2D, this.waterBgDepth, 0);

    gl.bindTexture(gl.TEXTURE_2D, null);
    gl.bindFramebuffer(gl.FRAMEBUFFER, null);
  }

  resize(width, height, qualityScale = 1.0) {
    const rw = Math.max(320, Math.floor(width * qualityScale));
    const rh = Math.max(200, Math.floor(height * qualityScale));
    if (this.canvas.width !== rw || this.canvas.height !== rh) {
      this.canvas.width = rw;
      this.canvas.height = rh;
      this._initSceneFbo(rw, rh);
    }
    return rw / rh;
  }

  _uploadAllMeshes() {
    const gl = this.gl;
    const count = this.wasm.get_mesh_count();
    this.capeMeshId = this.wasm.get_dynamic_cape_mesh_id ? this.wasm.get_dynamic_cape_mesh_id() : 130;
    this.worldMeshVersion = this.wasm.get_world_mesh_version ? this.wasm.get_world_mesh_version() : 1;
    this.meshes = new Array(count);
    const mem = this.wasm.memory.buffer;

    for (let id = 0; id < count; ++id) {
      const vCount = this.wasm.get_mesh_vert_count(id);
      const iCount = this.wasm.get_mesh_index_count(id);
      if (vCount === 0 || iCount === 0) {
        this.meshes[id] = null;
        continue;
      }
      const vPtr = this.wasm.get_mesh_verts(id);
      const iPtr = this.wasm.get_mesh_indices(id);
      const verts = new Float32Array(mem, vPtr, vCount * 12);
      const indices = new Uint32Array(mem, iPtr, iCount);

      const vao = gl.createVertexArray();
      gl.bindVertexArray(vao);

      const vbo = gl.createBuffer();
      gl.bindBuffer(gl.ARRAY_BUFFER, vbo);
      const isDynamic = (id === this.capeMeshId || id < 68 || id === 116 || id === 166);
      gl.bufferData(gl.ARRAY_BUFFER, verts, isDynamic ? gl.DYNAMIC_DRAW : gl.STATIC_DRAW);

      const ibo = gl.createBuffer();
      gl.bindBuffer(gl.ELEMENT_ARRAY_BUFFER, ibo);
      gl.bufferData(gl.ELEMENT_ARRAY_BUFFER, indices, gl.STATIC_DRAW);

      // Base vertex attributes (stride 48 bytes)
      gl.enableVertexAttribArray(0); gl.vertexAttribPointer(0, 3, gl.FLOAT, false, 48, 0);
      gl.enableVertexAttribArray(1); gl.vertexAttribPointer(1, 3, gl.FLOAT, false, 48, 12);
      gl.enableVertexAttribArray(2); gl.vertexAttribPointer(2, 3, gl.FLOAT, false, 48, 24);
      gl.enableVertexAttribArray(3); gl.vertexAttribPointer(3, 3, gl.FLOAT, false, 48, 36);

      // Create instanced VAO sharing the same geometry VBO/IBO for non-terrain meshes
      let vaoInst = null;
      if (id >= 64 && id !== 113 && id !== 114 && id !== 116 && id !== 166) {
        vaoInst = gl.createVertexArray();
        gl.bindVertexArray(vaoInst);
        gl.bindBuffer(gl.ARRAY_BUFFER, vbo);
        gl.bindBuffer(gl.ELEMENT_ARRAY_BUFFER, ibo);
        gl.enableVertexAttribArray(0); gl.vertexAttribPointer(0, 3, gl.FLOAT, false, 48, 0);
        gl.enableVertexAttribArray(1); gl.vertexAttribPointer(1, 3, gl.FLOAT, false, 48, 12);
        gl.enableVertexAttribArray(2); gl.vertexAttribPointer(2, 3, gl.FLOAT, false, 48, 24);
        gl.enableVertexAttribArray(3); gl.vertexAttribPointer(3, 3, gl.FLOAT, false, 48, 36);

        gl.bindBuffer(gl.ARRAY_BUFFER, this.instanceVbo);
        for (let col = 0; col < 4; ++col) {
          gl.enableVertexAttribArray(4 + col);
          gl.vertexAttribPointer(4 + col, 4, gl.FLOAT, false, 80, col * 16);
          gl.vertexAttribDivisor(4 + col, 1);
        }
        gl.enableVertexAttribArray(8);
        gl.vertexAttribPointer(8, 4, gl.FLOAT, false, 80, 64);
        gl.vertexAttribDivisor(8, 1);
      }

      // Grass tuft instanced VAO (mesh 113)
      if (id === 113) {
        vaoInst = gl.createVertexArray();
        gl.bindVertexArray(vaoInst);
        gl.bindBuffer(gl.ARRAY_BUFFER, vbo);
        gl.bindBuffer(gl.ELEMENT_ARRAY_BUFFER, ibo);
        gl.enableVertexAttribArray(0); gl.vertexAttribPointer(0, 3, gl.FLOAT, false, 48, 0);
        gl.enableVertexAttribArray(1); gl.vertexAttribPointer(1, 3, gl.FLOAT, false, 48, 12);
        gl.enableVertexAttribArray(2); gl.vertexAttribPointer(2, 3, gl.FLOAT, false, 48, 24);
        gl.enableVertexAttribArray(3); gl.vertexAttribPointer(3, 3, gl.FLOAT, false, 48, 36);

        gl.bindBuffer(gl.ARRAY_BUFFER, this.grassVbo);
        gl.enableVertexAttribArray(4); gl.vertexAttribPointer(4, 4, gl.FLOAT, false, 32, 0); gl.vertexAttribDivisor(4, 1);
        gl.enableVertexAttribArray(5); gl.vertexAttribPointer(5, 4, gl.FLOAT, false, 32, 16); gl.vertexAttribDivisor(5, 1);
      }

      // Particle quad instanced VAO (mesh 114)
      if (id === 114) {
        vaoInst = gl.createVertexArray();
        gl.bindVertexArray(vaoInst);
        gl.bindBuffer(gl.ARRAY_BUFFER, vbo);
        gl.bindBuffer(gl.ELEMENT_ARRAY_BUFFER, ibo);
        gl.enableVertexAttribArray(0); gl.vertexAttribPointer(0, 3, gl.FLOAT, false, 48, 0);

        gl.bindBuffer(gl.ARRAY_BUFFER, this.particleVbo);
        gl.enableVertexAttribArray(4); gl.vertexAttribPointer(4, 4, gl.FLOAT, false, 32, 0); gl.vertexAttribDivisor(4, 1);
        gl.enableVertexAttribArray(5); gl.vertexAttribPointer(5, 4, gl.FLOAT, false, 32, 16); gl.vertexAttribDivisor(5, 1);
      }

      this.meshes[id] = { vao, vaoInst, indexCount: iCount, vbo, ibo };
    }
    gl.bindVertexArray(null);
  }

  _reuploadMeshVerts(id, mem) {
    const gl = this.gl;
    const m = this.meshes[id];
    if (!m || m.customGlb) return;
    const vCount = this.wasm.get_mesh_vert_count(id);
    if (vCount === 0) return;
    const vPtr = this.wasm.get_mesh_verts(id);
    gl.bindBuffer(gl.ARRAY_BUFFER, m.vbo);
    gl.bufferSubData(gl.ARRAY_BUFFER, 0, new Float32Array(mem, vPtr, vCount * 12));
  }

  replaceMeshFromGlb(meshId, arrayBuffer, opts = {}) {
    const gl = this.gl;
    const id = Number(meshId);
    if (!Number.isInteger(id) || id < 64 || id >= this.meshes.length || id === 113 || id === 114 || id === 116) {
      throw new Error(`Mesh-ID ${id} kan inte ersättas med .glb.`);
    }
    const parsed = parseGlbToRoamingMesh(arrayBuffer, opts);
    if (!this.defaultMeshes.has(id) && this.meshes[id]) {
      this.defaultMeshes.set(id, this.meshes[id]);
    }

    const vao = gl.createVertexArray();
    gl.bindVertexArray(vao);
    const vbo = gl.createBuffer();
    gl.bindBuffer(gl.ARRAY_BUFFER, vbo);
    gl.bufferData(gl.ARRAY_BUFFER, parsed.verts, gl.STATIC_DRAW);
    const ibo = gl.createBuffer();
    gl.bindBuffer(gl.ELEMENT_ARRAY_BUFFER, ibo);
    gl.bufferData(gl.ELEMENT_ARRAY_BUFFER, parsed.indices, gl.STATIC_DRAW);
    gl.enableVertexAttribArray(0); gl.vertexAttribPointer(0, 3, gl.FLOAT, false, 48, 0);
    gl.enableVertexAttribArray(1); gl.vertexAttribPointer(1, 3, gl.FLOAT, false, 48, 12);
    gl.enableVertexAttribArray(2); gl.vertexAttribPointer(2, 3, gl.FLOAT, false, 48, 24);
    gl.enableVertexAttribArray(3); gl.vertexAttribPointer(3, 3, gl.FLOAT, false, 48, 36);

    const vaoInst = gl.createVertexArray();
    gl.bindVertexArray(vaoInst);
    gl.bindBuffer(gl.ARRAY_BUFFER, vbo);
    gl.bindBuffer(gl.ELEMENT_ARRAY_BUFFER, ibo);
    gl.enableVertexAttribArray(0); gl.vertexAttribPointer(0, 3, gl.FLOAT, false, 48, 0);
    gl.enableVertexAttribArray(1); gl.vertexAttribPointer(1, 3, gl.FLOAT, false, 48, 12);
    gl.enableVertexAttribArray(2); gl.vertexAttribPointer(2, 3, gl.FLOAT, false, 48, 24);
    gl.enableVertexAttribArray(3); gl.vertexAttribPointer(3, 3, gl.FLOAT, false, 48, 36);
    gl.bindBuffer(gl.ARRAY_BUFFER, this.instanceVbo);
    for (let col = 0; col < 4; ++col) {
      gl.enableVertexAttribArray(4 + col);
      gl.vertexAttribPointer(4 + col, 4, gl.FLOAT, false, 80, col * 16);
      gl.vertexAttribDivisor(4 + col, 1);
    }
    gl.enableVertexAttribArray(8);
    gl.vertexAttribPointer(8, 4, gl.FLOAT, false, 80, 64);
    gl.vertexAttribDivisor(8, 1);
    gl.bindVertexArray(null);

    const prev = this.meshes[id];
    if (prev && prev.customGlb) {
      gl.deleteVertexArray(prev.vao);
      if (prev.vaoInst) gl.deleteVertexArray(prev.vaoInst);
      gl.deleteBuffer(prev.vbo);
      gl.deleteBuffer(prev.ibo);
    }
    this.meshes[id] = { vao, vaoInst, indexCount: parsed.indexCount, vbo, ibo, customGlb: true };
    return parsed;
  }

  restoreDefaultMesh(meshId) {
    const gl = this.gl;
    const id = Number(meshId);
    const orig = this.defaultMeshes.get(id);
    if (!orig) return false;
    const cur = this.meshes[id];
    if (cur && cur.customGlb) {
      gl.deleteVertexArray(cur.vao);
      if (cur.vaoInst) gl.deleteVertexArray(cur.vaoInst);
      gl.deleteBuffer(cur.vbo);
      gl.deleteBuffer(cur.ibo);
    }
    this.meshes[id] = orig;
    this.defaultMeshes.delete(id);
    return true;
  }

  render() {
    const gl = this.gl;
    const mem = this.wasm.memory.buffer;

    // Upload dynamic Verlet cape vertices BEFORE shadow pass so cape casts real-time moving shadows
    this._reuploadMeshVerts(this.capeMeshId, mem);

    // Zero-allocation in-place terrain/water re-upload when switching realms via Tvillinggrottan
    const wVer = this.wasm.get_world_mesh_version ? this.wasm.get_world_mesh_version() : this.worldMeshVersion;
    if (wVer !== this.worldMeshVersion) {
      this.worldMeshVersion = wVer;
      for (let id = 0; id < 68; ++id) this._reuploadMeshVerts(id, mem);
      this._reuploadMeshVerts(116, mem);
      this._reuploadMeshVerts(166, mem);
    }

    const uPtr = this.wasm.get_uniforms_ptr();
    const uF = new Float32Array(mem, uPtr, 80);
    const viewProj = uF.subarray(0, 16);
    const invViewProj = uF.subarray(16, 32);
    const lightVP = uF.subarray(32, 48);
    const camPos = uF.subarray(48, 51);
    const camRight = uF.subarray(52, 55);
    const camUp = uF.subarray(56, 59);
    const sunDir = uF.subarray(60, 63);
    const playerPos = uF.subarray(64, 67);
    const time = uF[68];
    const quality = uF[70];
    const wakeFade = uF[71];
    const sunScreen = uF.subarray(72, 76);
    const realmBlend = uF[76];
    const caveFactor = uF[77];
    const volcanoGlow = uF[78];
    const snowStorm = uF[79];
    const useNearCsm = (quality >= 0.5);
    const lightVPNear = (useNearCsm && this.wasm.get_light_vp_near_ptr)
      ? new Float32Array(mem, this.wasm.get_light_vp_near_ptr(), 16)
      : lightVP;

    const ptCount = this.wasm.get_point_light_count ? this.wasm.get_point_light_count() : 0;
    const ptData = this.wasm.get_point_lights_ptr
      ? new Float32Array(mem, this.wasm.get_point_lights_ptr(), 32)
      : new Float32Array(32);
    const bobberData = this.wasm.get_bobber_ptr
      ? new Float32Array(mem, this.wasm.get_bobber_ptr(), 4)
      : new Float32Array(4);

    const terrainCount = this.wasm.get_terrain_draw_count();
    const terrainDraws = new Uint32Array(mem, this.wasm.get_terrain_draws_ptr(), terrainCount);
    const nearTerrainCount = this.wasm.get_near_terrain_draw_count ? this.wasm.get_near_terrain_draw_count() : terrainCount;
    const nearTerrainDraws = this.wasm.get_near_terrain_draws_ptr
      ? new Uint32Array(mem, this.wasm.get_near_terrain_draws_ptr(), nearTerrainCount)
      : terrainDraws;

    const batchCount = this.wasm.get_batch_count();
    const batches = new Uint32Array(mem, this.wasm.get_batches_ptr(), batchCount * 4);
    const instCount = this.wasm.get_instance_count();
    const instData = new Float32Array(mem, this.wasm.get_instances_ptr(), instCount * 20);

    const grassCount = this.wasm.get_grass_count();
    const grassVer = this.wasm.get_grass_version ? this.wasm.get_grass_version() : -1;

    const partCount = this.wasm.get_particle_count();
    const partData = new Float32Array(mem, this.wasm.get_particles_ptr(), partCount * 8);

    // Upload dynamic per-frame streams (skip grassVbo upload when dirty version is unchanged!)
    if (instCount > 0) {
      gl.bindBuffer(gl.ARRAY_BUFFER, this.instanceVbo);
      gl.bufferSubData(gl.ARRAY_BUFFER, 0, instData);
    }
    if (grassCount > 0 && (grassVer < 0 || grassVer !== this.lastGrassVersion)) {
      const grassData = new Float32Array(mem, this.wasm.get_grass_ptr(), grassCount * 8);
      gl.bindBuffer(gl.ARRAY_BUFFER, this.grassVbo);
      gl.bufferSubData(gl.ARRAY_BUFFER, 0, grassData);
      this.lastGrassVersion = grassVer;
    }
    if (partCount > 0) {
      gl.bindBuffer(gl.ARRAY_BUFFER, this.particleVbo);
      gl.bufferSubData(gl.ARRAY_BUFFER, 0, partData);
    }

    const renderShadowCascade = (fbo, size, matVP, tDraws, tCount) => {
      gl.bindFramebuffer(gl.FRAMEBUFFER, fbo);
      gl.viewport(0, 0, size, size);
      gl.clear(gl.DEPTH_BUFFER_BIT);
      gl.enable(gl.DEPTH_TEST);
      gl.depthMask(true);
      gl.disable(gl.BLEND);
      gl.enable(gl.CULL_FACE);
      gl.cullFace(gl.BACK);

      gl.useProgram(this.progShadowStatic);
      gl.uniformMatrix4fv(this.uShadowStatic.uLightVP, false, matVP);
      for (let i = 0; i < tCount; ++i) {
        const m = this.meshes[tDraws[i]];
        if (!m) continue;
        gl.bindVertexArray(m.vao);
        gl.drawElements(gl.TRIANGLES, m.indexCount, gl.UNSIGNED_INT, 0);
      }

      gl.useProgram(this.progShadowInst);
      gl.uniformMatrix4fv(this.uShadowInst.uLightVP, false, matVP);
      gl.bindBuffer(gl.ARRAY_BUFFER, this.instanceVbo);
      for (let b = 0; b < batchCount; ++b) {
        const meshId = batches[b * 4 + 0];
        const start = batches[b * 4 + 1];
        const count = batches[b * 4 + 2];
        const castSh = batches[b * 4 + 3];
        if (!castSh) continue;
        const m = this.meshes[meshId];
        if (!m || !m.vaoInst) continue;
        gl.bindVertexArray(m.vaoInst);
        const off = start * 80;
        for (let col = 0; col < 4; ++col) gl.vertexAttribPointer(4 + col, 4, gl.FLOAT, false, 80, off + col * 16);
        gl.vertexAttribPointer(8, 4, gl.FLOAT, false, 80, off + 64);
        gl.drawElementsInstanced(gl.TRIANGLES, m.indexCount, gl.UNSIGNED_INT, 0, count);
      }
    };

    // 1. 2-Cascade Shadow Maps (Far 2048px wide + optional Near 1536px culled to nearTerrainDraws!)
    renderShadowCascade(this.shadowFbo, this.shadowSize, lightVP, terrainDraws, terrainCount);
    if (useNearCsm) {
      renderShadowCascade(this.shadowFboNear, this.shadowSizeNear, lightVPNear, nearTerrainDraws, nearTerrainCount);
    }

    // 2. Main Scene Pass
    gl.bindFramebuffer(gl.FRAMEBUFFER, this.sceneFbo);
    gl.viewport(0, 0, this.fboW, this.fboH);
    gl.clear(gl.COLOR_BUFFER_BIT | gl.DEPTH_BUFFER_BIT);

    // 2a. Sky Dome
    gl.disable(gl.DEPTH_TEST);
    gl.disable(gl.CULL_FACE);
    gl.useProgram(this.progSky);
    gl.uniformMatrix4fv(this.uSky.uInvViewProj, false, invViewProj);
    gl.uniform3fv(this.uSky.uCamPos, camPos);
    gl.uniform3fv(this.uSky.uSunDir, sunDir);
    gl.uniform1f(this.uSky.uTime, time);
    gl.uniform1f(this.uSky.uRealmBlend, realmBlend);
    gl.uniform1f(this.uSky.uCaveFactor, caveFactor);
    gl.uniform1f(this.uSky.uVolcanoGlow, volcanoGlow);
    gl.uniform1f(this.uSky.uSnowStorm, snowStorm);
    gl.bindVertexArray(this.emptyVao);
    gl.drawArrays(gl.TRIANGLES, 0, 3);

    // 2b. Terrain Chunks (bind CSM far=0, PBR albedo=3, PBR normal=4, CSM near=5)
    gl.enable(gl.DEPTH_TEST);
    gl.depthMask(true);
    gl.enable(gl.CULL_FACE);
    gl.activeTexture(gl.TEXTURE0);
    gl.bindTexture(gl.TEXTURE_2D, this.shadowTex);
    gl.activeTexture(gl.TEXTURE3);
    gl.bindTexture(gl.TEXTURE_2D_ARRAY, this.pbrAlbedoTex);
    gl.activeTexture(gl.TEXTURE4);
    gl.bindTexture(gl.TEXTURE_2D_ARRAY, this.pbrNormalTex);
    gl.activeTexture(gl.TEXTURE5);
    gl.bindTexture(gl.TEXTURE_2D, useNearCsm ? this.shadowTexNear : this.shadowTex);
    gl.activeTexture(gl.TEXTURE0);

    gl.useProgram(this.progWorldStatic);
    gl.uniformMatrix4fv(this.uWorldStatic.uViewProj, false, viewProj);
    gl.uniformMatrix4fv(this.uWorldStatic.uLightVP, false, lightVP);
    gl.uniformMatrix4fv(this.uWorldStatic.uLightVPNear, false, lightVPNear);
    gl.uniform1i(this.uWorldStatic.uShadowMap, 0);
    gl.uniform1i(this.uWorldStatic.uShadowMapNear, 5);
    gl.uniform1i(this.uWorldStatic.uPbrAlbedo, 3);
    gl.uniform1i(this.uWorldStatic.uPbrNormal, 4);
    gl.uniform3fv(this.uWorldStatic.uCamPos, camPos);
    gl.uniform3fv(this.uWorldStatic.uPlayerPos, playerPos);
    gl.uniform3fv(this.uWorldStatic.uSunDir, sunDir);
    gl.uniform1f(this.uWorldStatic.uTime, time);
    gl.uniform1f(this.uWorldStatic.uQuality, quality);
    gl.uniform1f(this.uWorldStatic.uRealmBlend, realmBlend);
    gl.uniform1f(this.uWorldStatic.uCaveFactor, caveFactor);
    gl.uniform1f(this.uWorldStatic.uVolcanoGlow, volcanoGlow);
    gl.uniform1f(this.uWorldStatic.uSnowStorm, snowStorm);
    gl.uniform4fv(this.uWorldStatic.uPointLights, ptData);
    gl.uniform1i(this.uWorldStatic.uPointLightCount, ptCount);

    for (let i = 0; i < terrainCount; ++i) {
      const m = this.meshes[terrainDraws[i]];
      if (!m) continue;
      gl.bindVertexArray(m.vao);
      gl.drawElements(gl.TRIANGLES, m.indexCount, gl.UNSIGNED_INT, 0);
    }

    // 2c. Instanced World Objects (rocks, trees, cottages, shore props, docks, rods, seaweed, fish, knight, cape, glider, wildlife, giants, NPCs)
    const bindWorldUniforms = (prog, u) => {
      gl.useProgram(prog);
      gl.uniformMatrix4fv(u.uViewProj, false, viewProj);
      gl.uniformMatrix4fv(u.uLightVP, false, lightVP);
      gl.uniformMatrix4fv(u.uLightVPNear, false, lightVPNear);
      gl.uniform1i(u.uShadowMap, 0);
      gl.uniform1i(u.uShadowMapNear, 5);
      gl.uniform1i(u.uPbrAlbedo, 3);
      gl.uniform1i(u.uPbrNormal, 4);
      gl.uniform3fv(u.uCamPos, camPos);
      gl.uniform3fv(u.uPlayerPos, playerPos);
      gl.uniform3fv(u.uSunDir, sunDir);
      gl.uniform1f(u.uTime, time);
      gl.uniform1f(u.uQuality, quality);
      gl.uniform1f(u.uRealmBlend, realmBlend);
      gl.uniform1f(u.uCaveFactor, caveFactor);
      gl.uniform1f(u.uVolcanoGlow, volcanoGlow);
      gl.uniform1f(u.uSnowStorm, snowStorm);
      gl.uniform4fv(u.uPointLights, ptData);
      gl.uniform1i(u.uPointLightCount, ptCount);
    };
    bindWorldUniforms(this.progCottage, this.uCottage);
    bindWorldUniforms(this.progWorldInst, this.uWorldInst);
    let curProg = this.progWorldInst;
    gl.bindBuffer(gl.ARRAY_BUFFER, this.instanceVbo);

    for (let b = 0; b < batchCount; ++b) {
      const meshId = batches[b * 4 + 0];
      const start = batches[b * 4 + 1];
      const count = batches[b * 4 + 2];
      const m = this.meshes[meshId];
      if (!m || !m.vaoInst) continue;
      const isCottage = (meshId === 75 || meshId === 76 || meshId === 133 || meshId === 151 || meshId === 152);
      const wantProg = isCottage ? this.progCottage : this.progWorldInst;
      if (wantProg !== curProg) {
        gl.useProgram(wantProg);
        curProg = wantProg;
      }
      gl.bindVertexArray(m.vaoInst);
      const off = start * 80;
      for (let col = 0; col < 4; ++col) gl.vertexAttribPointer(4 + col, 4, gl.FLOAT, false, 80, off + col * 16);
      gl.vertexAttribPointer(8, 4, gl.FLOAT, false, 80, off + 64);
      gl.drawElementsInstanced(gl.TRIANGLES, m.indexCount, gl.UNSIGNED_INT, 0, count);
    }

    // 2d. Swaying Tall Grass & Wildflowers (double-sided!)
    if (grassCount > 0) {
      const gm = this.meshes[113];
      if (gm && gm.vaoInst) {
        gl.disable(gl.CULL_FACE);
        gl.useProgram(this.progGrass);
        gl.uniformMatrix4fv(this.uGrass.uViewProj, false, viewProj);
        gl.uniformMatrix4fv(this.uGrass.uLightVP, false, lightVP);
        gl.uniformMatrix4fv(this.uGrass.uLightVPNear, false, lightVPNear);
        gl.uniform1i(this.uGrass.uShadowMap, 0);
        gl.uniform1i(this.uGrass.uShadowMapNear, 5);
        gl.uniform3fv(this.uGrass.uCamPos, camPos);
        gl.uniform3fv(this.uGrass.uSunDir, sunDir);
        gl.uniform3fv(this.uGrass.uPlayerPos, playerPos);
        gl.uniform1f(this.uGrass.uTime, time);
        gl.uniform1f(this.uGrass.uRealmBlend, realmBlend);
        gl.uniform1f(this.uGrass.uCaveFactor, caveFactor);
        gl.uniform1f(this.uGrass.uVolcanoGlow, volcanoGlow);
        gl.uniform1f(this.uGrass.uSnowStorm, snowStorm);
        gl.uniform4fv(this.uGrass.uPointLights, ptData);
        gl.uniform1i(this.uGrass.uPointLightCount, ptCount);
        gl.bindVertexArray(gm.vaoInst);
        gl.drawElementsInstanced(gl.TRIANGLES, gm.indexCount, gl.UNSIGNED_INT, 0, grassCount);
      }
    }

    // Blit opaque scene (color + depth) to waterBgFbo for feedback-free screen-space refraction, caustics & SSR!
    gl.bindFramebuffer(gl.READ_FRAMEBUFFER, this.sceneFbo);
    gl.bindFramebuffer(gl.DRAW_FRAMEBUFFER, this.waterBgFbo);
    gl.blitFramebuffer(0, 0, this.fboW, this.fboH, 0, 0, this.fboW, this.fboH, gl.COLOR_BUFFER_BIT | gl.DEPTH_BUFFER_BIT, gl.NEAREST);
    gl.bindFramebuffer(gl.FRAMEBUFFER, this.sceneFbo);

    // 2e. Custom Realistic Water Engine (Gerstner waves, flow-maps, refraction, caustics, SSR, Beer-Lambert, Fresnel, foam)
    gl.enable(gl.BLEND);
    gl.blendFunc(gl.SRC_ALPHA, gl.ONE_MINUS_SRC_ALPHA);
    gl.depthMask(false);
    gl.disable(gl.CULL_FACE);
    gl.activeTexture(gl.TEXTURE1);
    gl.bindTexture(gl.TEXTURE_2D, this.waterBgColor);
    gl.activeTexture(gl.TEXTURE2);
    gl.bindTexture(gl.TEXTURE_2D, this.waterBgDepth);
    gl.useProgram(this.progWater);
    gl.uniformMatrix4fv(this.uWater.uViewProj, false, viewProj);
    gl.uniform3fv(this.uWater.uCamPos, camPos);
    gl.uniform3fv(this.uWater.uSunDir, sunDir);
    gl.uniform3fv(this.uWater.uPlayerPos, playerPos);
    gl.uniform4fv(this.uWater.uBobberPos, bobberData);
    gl.uniform1i(this.uWater.uSceneColor, 1);
    gl.uniform1i(this.uWater.uSceneDepth, 2);
    gl.uniform2f(this.uWater.uResolution, this.fboW, this.fboH);
    gl.uniform1f(this.uWater.uTime, time);
    gl.uniform1f(this.uWater.uQuality, quality);
    gl.uniform1f(this.uWater.uRealmBlend, realmBlend);
    gl.uniform1f(this.uWater.uCaveFactor, caveFactor);
    gl.uniform1f(this.uWater.uVolcanoGlow, volcanoGlow);
    gl.uniform1f(this.uWater.uSnowStorm, snowStorm);
    for (const wid of [64, 65, 66, 67, 116, 166]) {
      const wm = this.meshes[wid];
      if (!wm) continue;
      gl.bindVertexArray(wm.vao);
      gl.drawElements(gl.TRIANGLES, wm.indexCount, gl.UNSIGNED_INT, 0);
    }
    gl.activeTexture(gl.TEXTURE2);
    gl.bindTexture(gl.TEXTURE_2D, null);
    gl.activeTexture(gl.TEXTURE1);
    gl.bindTexture(gl.TEXTURE_2D, null);
    gl.activeTexture(gl.TEXTURE0);

    // 2f. Soft Particles, Valley Mist, Chimney Smoke, Waterfall Spray, Volcano Sparks & Blizzard Snow
    if (partCount > 0) {
      const pm = this.meshes[114];
      if (pm && pm.vaoInst) {
        gl.useProgram(this.progParticle);
        gl.uniformMatrix4fv(this.uParticle.uViewProj, false, viewProj);
        gl.uniform3fv(this.uParticle.uCamRight, camRight);
        gl.uniform3fv(this.uParticle.uCamUp, camUp);
        gl.bindVertexArray(pm.vaoInst);
        gl.drawElementsInstanced(gl.TRIANGLES, pm.indexCount, gl.UNSIGNED_INT, 0, partCount);
      }
    }

    gl.disable(gl.BLEND);
    gl.depthMask(true);

    // 3. Post-Process SSAO + Volumetric God Rays + ACES Tone Mapping & Bloom Pass
    gl.bindFramebuffer(gl.FRAMEBUFFER, null);
    gl.viewport(0, 0, this.fboW, this.fboH);
    gl.disable(gl.DEPTH_TEST);
    gl.useProgram(this.progPost);
    gl.activeTexture(gl.TEXTURE0);
    gl.bindTexture(gl.TEXTURE_2D, this.sceneColor);
    gl.activeTexture(gl.TEXTURE1);
    gl.bindTexture(gl.TEXTURE_2D, this.sceneDepthTex);
    gl.uniform1i(this.uPost.uScene, 0);
    gl.uniform1i(this.uPost.uDepth, 1);
    gl.uniform2f(this.uPost.uTexelSize, 1.0 / this.fboW, 1.0 / this.fboH);
    gl.uniform1f(this.uPost.uWakeFade, wakeFade);
    gl.uniform1f(this.uPost.uQuality, quality);
    gl.uniform4fv(this.uPost.uSunScreen, sunScreen);
    gl.uniform1f(this.uPost.uRealmBlend, realmBlend);
    gl.uniform1f(this.uPost.uCaveFactor, caveFactor);
    gl.uniform1f(this.uPost.uVolcanoGlow, volcanoGlow);
    gl.uniform1f(this.uPost.uSnowStorm, snowStorm);
    gl.uniform1f(this.uPost.uTime, time);
    gl.bindVertexArray(this.emptyVao);
    gl.drawArrays(gl.TRIANGLES, 0, 3);
    // Cleanly unbind all texture units (5..0) to prevent Firefox feedback-loop warnings
    gl.activeTexture(gl.TEXTURE5);
    gl.bindTexture(gl.TEXTURE_2D, null);
    gl.activeTexture(gl.TEXTURE4);
    gl.bindTexture(gl.TEXTURE_2D_ARRAY, null);
    gl.activeTexture(gl.TEXTURE3);
    gl.bindTexture(gl.TEXTURE_2D_ARRAY, null);
    gl.activeTexture(gl.TEXTURE2);
    gl.bindTexture(gl.TEXTURE_2D, null);
    gl.activeTexture(gl.TEXTURE1);
    gl.bindTexture(gl.TEXTURE_2D, null);
    gl.activeTexture(gl.TEXTURE0);
    gl.bindTexture(gl.TEXTURE_2D, null);
  }
}
