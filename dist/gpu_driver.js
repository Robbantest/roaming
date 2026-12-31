// Thin WebGL2 driver executing render commands produced by the C++ Wasm renderer.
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
    this.quality = 1;

    this._initShaders();
    this._initBuffers();
    this._initShadowMap();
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
    const worldNames = ['uViewProj', 'uLightVP', 'uShadowMap', 'uCamPos', 'uPlayerPos', 'uSunDir', 'uTime', 'uQuality', 'uRealmBlend', 'uCaveFactor', 'uVolcanoGlow', 'uSnowStorm', 'uPointLights', 'uPointLightCount'];
    this.uShadowStatic = getU(this.progShadowStatic, ['uLightVP']);
    this.uShadowInst = getU(this.progShadowInst, ['uLightVP']);
    this.uWorldStatic = getU(this.progWorldStatic, worldNames);
    this.uWorldInst = getU(this.progWorldInst, worldNames);
    this.uCottage = getU(this.progCottage, worldNames);
    this.uGrass = getU(this.progGrass, ['uViewProj', 'uLightVP', 'uShadowMap', 'uCamPos', 'uSunDir', 'uPlayerPos', 'uTime', 'uRealmBlend', 'uCaveFactor', 'uVolcanoGlow', 'uSnowStorm', 'uPointLights', 'uPointLightCount']);
    this.uWater = getU(this.progWater, ['uViewProj', 'uCamPos', 'uSunDir', 'uTime', 'uRealmBlend', 'uCaveFactor', 'uPlayerPos', 'uBobberPos', 'uSceneColor', 'uSceneDepth', 'uResolution', 'uVolcanoGlow', 'uSnowStorm']);
    this.uSky = getU(this.progSky, ['uInvViewProj', 'uCamPos', 'uSunDir', 'uTime', 'uRealmBlend', 'uCaveFactor', 'uVolcanoGlow', 'uSnowStorm']);
    this.uParticle = getU(this.progParticle, ['uViewProj', 'uCamRight', 'uCamUp']);
    this.uPost = getU(this.progPost, ['uScene', 'uDepth', 'uTexelSize', 'uWakeFade', 'uQuality', 'uSunScreen', 'uRealmBlend', 'uCaveFactor', 'uVolcanoGlow', 'uSnowStorm', 'uTime']);
  }

  _initBuffers() {
    const gl = this.gl;
    this.instanceVbo = gl.createBuffer();
    gl.bindBuffer(gl.ARRAY_BUFFER, this.instanceVbo);
    gl.bufferData(gl.ARRAY_BUFFER, 4096 * 80, gl.DYNAMIC_DRAW);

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
    this.shadowTex = gl.createTexture();
    gl.bindTexture(gl.TEXTURE_2D, this.shadowTex);
    gl.texImage2D(gl.TEXTURE_2D, 0, gl.DEPTH_COMPONENT24, this.shadowSize, this.shadowSize, 0, gl.DEPTH_COMPONENT, gl.UNSIGNED_INT, null);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, gl.NEAREST);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MAG_FILTER, gl.NEAREST);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_S, gl.CLAMP_TO_EDGE);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_T, gl.CLAMP_TO_EDGE);

    this.shadowFbo = gl.createFramebuffer();
    gl.bindFramebuffer(gl.FRAMEBUFFER, this.shadowFbo);
    gl.framebufferTexture2D(gl.FRAMEBUFFER, gl.DEPTH_ATTACHMENT, gl.TEXTURE_2D, this.shadowTex, 0);
    gl.drawBuffers([gl.NONE]);
    gl.readBuffer(gl.NONE);
    gl.bindFramebuffer(gl.FRAMEBUFFER, null);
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
      const isDynamic = (id === this.capeMeshId || id < 68 || id === 116);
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
      if (id >= 64 && id !== 113 && id !== 114 && id !== 116) {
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
    if (!m) return;
    const vCount = this.wasm.get_mesh_vert_count(id);
    if (vCount === 0) return;
    const vPtr = this.wasm.get_mesh_verts(id);
    gl.bindBuffer(gl.ARRAY_BUFFER, m.vbo);
    gl.bufferSubData(gl.ARRAY_BUFFER, 0, new Float32Array(mem, vPtr, vCount * 12));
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

    const ptCount = this.wasm.get_point_light_count ? this.wasm.get_point_light_count() : 0;
    const ptData = this.wasm.get_point_lights_ptr
      ? new Float32Array(mem, this.wasm.get_point_lights_ptr(), 32)
      : new Float32Array(32);
    const bobberData = this.wasm.get_bobber_ptr
      ? new Float32Array(mem, this.wasm.get_bobber_ptr(), 4)
      : new Float32Array(4);

    const terrainCount = this.wasm.get_terrain_draw_count();
    const terrainDraws = new Uint32Array(mem, this.wasm.get_terrain_draws_ptr(), terrainCount);

    const batchCount = this.wasm.get_batch_count();
    const batches = new Uint32Array(mem, this.wasm.get_batches_ptr(), batchCount * 4);
    const instCount = this.wasm.get_instance_count();
    const instData = new Float32Array(mem, this.wasm.get_instances_ptr(), instCount * 20);

    const grassCount = this.wasm.get_grass_count();
    const grassData = new Float32Array(mem, this.wasm.get_grass_ptr(), grassCount * 8);

    const partCount = this.wasm.get_particle_count();
    const partData = new Float32Array(mem, this.wasm.get_particles_ptr(), partCount * 8);

    // Upload dynamic per-frame streams
    if (instCount > 0) {
      gl.bindBuffer(gl.ARRAY_BUFFER, this.instanceVbo);
      gl.bufferSubData(gl.ARRAY_BUFFER, 0, instData);
    }
    if (grassCount > 0) {
      gl.bindBuffer(gl.ARRAY_BUFFER, this.grassVbo);
      gl.bufferSubData(gl.ARRAY_BUFFER, 0, grassData);
    }
    if (partCount > 0) {
      gl.bindBuffer(gl.ARRAY_BUFFER, this.particleVbo);
      gl.bufferSubData(gl.ARRAY_BUFFER, 0, partData);
    }

    // 1. Shadow Pass
    gl.bindFramebuffer(gl.FRAMEBUFFER, this.shadowFbo);
    gl.viewport(0, 0, this.shadowSize, this.shadowSize);
    gl.clear(gl.DEPTH_BUFFER_BIT);
    gl.enable(gl.DEPTH_TEST);
    gl.depthMask(true);
    gl.disable(gl.BLEND);
    gl.enable(gl.CULL_FACE);
    gl.cullFace(gl.BACK);

    gl.useProgram(this.progShadowStatic);
    gl.uniformMatrix4fv(this.uShadowStatic.uLightVP, false, lightVP);
    for (let i = 0; i < terrainCount; ++i) {
      const m = this.meshes[terrainDraws[i]];
      if (!m) continue;
      gl.bindVertexArray(m.vao);
      gl.drawElements(gl.TRIANGLES, m.indexCount, gl.UNSIGNED_INT, 0);
    }

    gl.useProgram(this.progShadowInst);
    gl.uniformMatrix4fv(this.uShadowInst.uLightVP, false, lightVP);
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

    // 2b. Terrain Chunks
    gl.enable(gl.DEPTH_TEST);
    gl.depthMask(true);
    gl.enable(gl.CULL_FACE);
    gl.activeTexture(gl.TEXTURE0);
    gl.bindTexture(gl.TEXTURE_2D, this.shadowTex);

    gl.useProgram(this.progWorldStatic);
    gl.uniformMatrix4fv(this.uWorldStatic.uViewProj, false, viewProj);
    gl.uniformMatrix4fv(this.uWorldStatic.uLightVP, false, lightVP);
    gl.uniform1i(this.uWorldStatic.uShadowMap, 0);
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

    // 2c. Instanced World Objects (rocks, trees, cottages, docks, rods, seaweed, fish, knight, cape, glider, wildlife, giants, NPCs)
    const bindWorldUniforms = (prog, u) => {
      gl.useProgram(prog);
      gl.uniformMatrix4fv(u.uViewProj, false, viewProj);
      gl.uniformMatrix4fv(u.uLightVP, false, lightVP);
      gl.uniform1i(u.uShadowMap, 0);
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
        gl.uniform1i(this.uGrass.uShadowMap, 0);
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

    // Blit opaque scene (color + depth) to waterBgFbo for feedback-free screen-space refraction & caustics!
    gl.bindFramebuffer(gl.READ_FRAMEBUFFER, this.sceneFbo);
    gl.bindFramebuffer(gl.DRAW_FRAMEBUFFER, this.waterBgFbo);
    gl.blitFramebuffer(0, 0, this.fboW, this.fboH, 0, 0, this.fboW, this.fboH, gl.COLOR_BUFFER_BIT | gl.DEPTH_BUFFER_BIT, gl.NEAREST);
    gl.bindFramebuffer(gl.FRAMEBUFFER, this.sceneFbo);

    // 2e. Custom Realistic Water Engine (Gerstner waves, refraction, caustics, Beer-Lambert, Fresnel, contact foam)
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
    gl.uniform1f(this.uWater.uRealmBlend, realmBlend);
    gl.uniform1f(this.uWater.uCaveFactor, caveFactor);
    gl.uniform1f(this.uWater.uVolcanoGlow, volcanoGlow);
    gl.uniform1f(this.uWater.uSnowStorm, snowStorm);
    for (const wid of [64, 65, 66, 67, 116]) {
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
    gl.activeTexture(gl.TEXTURE2);
    gl.bindTexture(gl.TEXTURE_2D, null);
    gl.activeTexture(gl.TEXTURE1);
    gl.bindTexture(gl.TEXTURE_2D, null);
    gl.activeTexture(gl.TEXTURE0);
    gl.bindTexture(gl.TEXTURE_2D, null);
  }
}
