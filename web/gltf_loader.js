// Zero-dependency binary glTF 2.0 (.glb) loader packing meshes to Roaming's 48-byte Vertex stride.
export const GLB_SLOTS = [
  { id: 78,  label: 'Träbro',           targetHeight: 2.2, defaultMat: 3.0 },
  { id: 79,  label: 'Stenbro',          targetHeight: 2.6, defaultMat: 2.0 },
  { id: 151, label: 'Skogsstuga',       targetHeight: 6.2, defaultMat: 12.0 },
  { id: 152, label: 'Trollstuga',       targetHeight: 5.8, defaultMat: 13.0 },
  { id: 75,  label: 'Timmerstuga',      targetHeight: 5.6, defaultMat: 12.0 },
  { id: 71,  label: 'Ek',               targetHeight: 8.5, defaultMat: 1.0 },
  { id: 72,  label: 'Tall',             targetHeight: 9.2, defaultMat: 1.0 },
  { id: 164, label: 'Ormbunke (strand)',targetHeight: 0.9, defaultMat: 1.0 },
];

function mat4Identity() {
  const m = new Float32Array(16);
  m[0] = 1; m[5] = 1; m[10] = 1; m[15] = 1;
  return m;
}

function mat4Mul(a, b) {
  const o = new Float32Array(16);
  for (let c = 0; c < 4; ++c) {
    for (let r = 0; r < 4; ++r) {
      o[c * 4 + r] =
        a[0 * 4 + r] * b[c * 4 + 0] +
        a[1 * 4 + r] * b[c * 4 + 1] +
        a[2 * 4 + r] * b[c * 4 + 2] +
        a[3 * 4 + r] * b[c * 4 + 3];
    }
  }
  return o;
}

function mat4FromTRS(t, q, s) {
  const x = q[0], y = q[1], z = q[2], w = q[3];
  const x2 = x + x, y2 = y + y, z2 = z + z;
  const xx = x * x2, xy = x * y2, xz = x * z2;
  const yy = y * y2, yz = y * z2, zz = z * z2;
  const wx = w * x2, wy = w * y2, wz = w * z2;
  const sx = s[0], sy = s[1], sz = s[2];
  const m = new Float32Array(16);
  m[0]  = (1 - (yy + zz)) * sx;
  m[1]  = (xy + wz) * sx;
  m[2]  = (xz - wy) * sx;
  m[3]  = 0;
  m[4]  = (xy - wz) * sy;
  m[5]  = (1 - (xx + zz)) * sy;
  m[6]  = (yz + wx) * sy;
  m[7]  = 0;
  m[8]  = (xz + wy) * sz;
  m[9]  = (yz - wx) * sz;
  m[10] = (1 - (xx + yy)) * sz;
  m[11] = 0;
  m[12] = t[0];
  m[13] = t[1];
  m[14] = t[2];
  m[15] = 1;
  return m;
}

function nodeLocalMatrix(node) {
  if (node && Array.isArray(node.matrix) && node.matrix.length === 16) {
    return Float32Array.from(node.matrix);
  }
  const t = (node && node.translation) || [0, 0, 0];
  const q = (node && node.rotation) || [0, 0, 0, 1];
  const s = (node && node.scale) || [1, 1, 1];
  return mat4FromTRS(t, q, s);
}

function compCount(type) {
  if (type === 'SCALAR') return 1;
  if (type === 'VEC2') return 2;
  if (type === 'VEC3') return 3;
  if (type === 'VEC4') return 4;
  return 0;
}

function compByteSize(ct) {
  if (ct === 5120 || ct === 5121) return 1;
  if (ct === 5122 || ct === 5123) return 2;
  if (ct === 5125 || ct === 5126) return 4;
  return 0;
}

function readAccessorArray(gltf, binBytes, accIdx) {
  const acc = gltf.accessors[accIdx];
  const bv = gltf.bufferViews[acc.bufferView];
  const nComp = compCount(acc.type);
  const cSize = compByteSize(acc.componentType);
  const count = acc.count;
  const start = (bv.byteOffset || 0) + (acc.byteOffset || 0);
  const stride = bv.byteStride || (nComp * cSize);
  const dv = new DataView(binBytes.buffer, binBytes.byteOffset, binBytes.byteLength);
  const out = new Float32Array(count * nComp);
  const norm = !!acc.normalized;

  for (let i = 0; i < count; ++i) {
    const base = start + i * stride;
    for (let k = 0; k < nComp; ++k) {
      const p = base + k * cSize;
      let v = 0;
      if (acc.componentType === 5126) v = dv.getFloat32(p, true);
      else if (acc.componentType === 5121) { v = dv.getUint8(p); if (norm) v /= 255; }
      else if (acc.componentType === 5123) { v = dv.getUint16(p, true); if (norm) v /= 65535; }
      else if (acc.componentType === 5125) { v = dv.getUint32(p, true); }
      else if (acc.componentType === 5120) { v = dv.getInt8(p); if (norm) v = Math.max(v / 127, -1); }
      else if (acc.componentType === 5122) { v = dv.getInt16(p, true); if (norm) v = Math.max(v / 32767, -1); }
      out[i * nComp + k] = v;
    }
  }
  return { data: out, count, nComp };
}

function readIndices(gltf, binBytes, accIdx, fallbackCount) {
  if (accIdx === undefined || accIdx === null) {
    const seq = new Uint32Array(fallbackCount);
    for (let i = 0; i < fallbackCount; ++i) seq[i] = i;
    return seq;
  }
  const acc = gltf.accessors[accIdx];
  const bv = gltf.bufferViews[acc.bufferView];
  const cSize = compByteSize(acc.componentType);
  const start = (bv.byteOffset || 0) + (acc.byteOffset || 0);
  const stride = bv.byteStride || cSize;
  const dv = new DataView(binBytes.buffer, binBytes.byteOffset, binBytes.byteLength);
  const out = new Uint32Array(acc.count);
  for (let i = 0; i < acc.count; ++i) {
    const p = start + i * stride;
    if (acc.componentType === 5121) out[i] = dv.getUint8(p);
    else if (acc.componentType === 5123) out[i] = dv.getUint16(p, true);
    else out[i] = dv.getUint32(p, true);
  }
  return out;
}

export function parseGlbToRoamingMesh(arrayBuffer, opts = {}) {
  const bytes = new Uint8Array(arrayBuffer);
  if (bytes.byteLength < 20) throw new Error('Ogiltig GLB-fil (för liten).');
  const dv = new DataView(bytes.buffer, bytes.byteOffset, bytes.byteLength);
  const magic = dv.getUint32(0, true);
  const version = dv.getUint32(4, true);
  if (magic !== 0x46546C67) throw new Error('Ogiltig GLB-signatur (förväntar glTF 2.0 .glb).');
  if (version !== 2) throw new Error(`Ostödd glTF-version: ${version}.`);

  let offset = 12;
  let gltf = null;
  let binBytes = null;
  while (offset + 8 <= bytes.byteLength) {
    const chunkLen = dv.getUint32(offset, true);
    const chunkType = dv.getUint32(offset + 4, true);
    const cStart = offset + 8;
    const cEnd = Math.min(bytes.byteLength, cStart + chunkLen);
    if (chunkType === 0x4E4F534A) {
      const jsonText = new TextDecoder('utf-8').decode(bytes.subarray(cStart, cEnd));
      gltf = JSON.parse(jsonText);
    } else if (chunkType === 0x004E4942) {
      binBytes = bytes.subarray(cStart, cEnd);
    }
    offset = cStart + chunkLen;
  }
  if (!gltf || !binBytes) throw new Error('GLB-filen saknar JSON- eller BIN-block.');
  if (!Array.isArray(gltf.meshes) || gltf.meshes.length === 0) throw new Error('GLB-filen innehåller inga mesh-objekt.');

  const defaultMat = opts.defaultMat !== undefined ? Number(opts.defaultMat) : 2.0;
  const vertChunks = [];
  const idxChunks = [];
  let totalVerts = 0;
  let totalIdx = 0;

  const pushPrimitive = (prim, worldM) => {
    if (!prim.attributes || prim.attributes.POSITION === undefined) return;
    if (prim.mode !== undefined && prim.mode !== 4) return; // TRIANGLES only
    const pos = readAccessorArray(gltf, binBytes, prim.attributes.POSITION);
    const norm = prim.attributes.NORMAL !== undefined ? readAccessorArray(gltf, binBytes, prim.attributes.NORMAL) : null;
    const colAttr = prim.attributes.COLOR_0 !== undefined ? readAccessorArray(gltf, binBytes, prim.attributes.COLOR_0) : null;
    const rawIdx = readIndices(gltf, binBytes, prim.indices, pos.count);

    let matFactor = [0.74, 0.72, 0.68];
    if (prim.material !== undefined && gltf.materials && gltf.materials[prim.material]) {
      const pbr = gltf.materials[prim.material].pbrMetallicRoughness;
      if (pbr && Array.isArray(pbr.baseColorFactor)) {
        matFactor = [pbr.baseColorFactor[0], pbr.baseColorFactor[1], pbr.baseColorFactor[2]];
      }
    }

    const vBase = totalVerts;
    const verts = new Float32Array(pos.count * 12);
    const m0 = worldM[0], m1 = worldM[1], m2 = worldM[2];
    const m4 = worldM[4], m5 = worldM[5], m6 = worldM[6];
    const m8 = worldM[8], m9 = worldM[9], m10 = worldM[10];
    const m12 = worldM[12], m13 = worldM[13], m14 = worldM[14];

    for (let i = 0; i < pos.count; ++i) {
      const px = pos.data[i * 3], py = pos.data[i * 3 + 1], pz = pos.data[i * 3 + 2];
      const wx = m0 * px + m4 * py + m8 * pz + m12;
      const wy = m1 * px + m5 * py + m9 * pz + m13;
      const wz = m2 * px + m6 * py + m10 * pz + m14;

      let nx = 0, ny = 1, nz = 0;
      if (norm) {
        const lnx = norm.data[i * 3], lny = norm.data[i * 3 + 1], lnz = norm.data[i * 3 + 2];
        nx = m0 * lnx + m4 * lny + m8 * lnz;
        ny = m1 * lnx + m5 * lny + m9 * lnz;
        nz = m2 * lnx + m6 * lny + m10 * lnz;
        const nl = Math.hypot(nx, ny, nz) || 1;
        nx /= nl; ny /= nl; nz /= nl;
      }

      let cr = matFactor[0], cg = matFactor[1], cb = matFactor[2];
      if (colAttr) {
        cr *= colAttr.data[i * colAttr.nComp + 0];
        cg *= colAttr.data[i * colAttr.nComp + 1];
        cb *= colAttr.data[i * colAttr.nComp + 2];
      }

      const o = i * 12;
      verts[o + 0] = wx; verts[o + 1] = wy; verts[o + 2] = wz;
      verts[o + 3] = nx; verts[o + 4] = ny; verts[o + 5] = nz;
      verts[o + 6] = cr; verts[o + 7] = cg; verts[o + 8] = cb;
      verts[o + 9] = defaultMat;
      verts[o + 10] = 0.0; // windWeight
      verts[o + 11] = 0.92; // ao
    }

    const idx = new Uint32Array(rawIdx.length);
    for (let i = 0; i < rawIdx.length; ++i) idx[i] = vBase + rawIdx[i];

    // Auto-compute smooth vertex normals if GLB lacked NORMAL
    if (!norm) {
      for (let t = 0; t + 2 < rawIdx.length; t += 3) {
        const a = rawIdx[t] * 12, b = rawIdx[t + 1] * 12, c = rawIdx[t + 2] * 12;
        const ux = verts[b] - verts[a], uy = verts[b + 1] - verts[a + 1], uz = verts[b + 2] - verts[a + 2];
        const vx = verts[c] - verts[a], vy = verts[c + 1] - verts[a + 1], vz = verts[c + 2] - verts[a + 2];
        const fx = uy * vz - uz * vy, fy = uz * vx - ux * vz, fz = ux * vy - uy * vx;
        verts[a + 3] += fx; verts[a + 4] += fy; verts[a + 5] += fz;
        verts[b + 3] += fx; verts[b + 4] += fy; verts[b + 5] += fz;
        verts[c + 3] += fx; verts[c + 4] += fy; verts[c + 5] += fz;
      }
      for (let i = 0; i < pos.count; ++i) {
        const o = i * 12;
        const nl = Math.hypot(verts[o + 3], verts[o + 4], verts[o + 5]) || 1;
        verts[o + 3] /= nl; verts[o + 4] /= nl; verts[o + 5] /= nl;
      }
    }

    vertChunks.push(verts);
    idxChunks.push(idx);
    totalVerts += pos.count;
    totalIdx += idx.length;
  };

  const visitNode = (nodeIdx, parentM) => {
    const node = gltf.nodes[nodeIdx];
    const worldM = mat4Mul(parentM, nodeLocalMatrix(node));
    if (node.mesh !== undefined && gltf.meshes[node.mesh]) {
      for (const prim of gltf.meshes[node.mesh].primitives) {
        pushPrimitive(prim, worldM);
      }
    }
    if (Array.isArray(node.children)) {
      for (const ch of node.children) visitNode(ch, worldM);
    }
  };

  if (Array.isArray(gltf.nodes) && gltf.nodes.length > 0) {
    const sceneIdx = gltf.scene !== undefined ? gltf.scene : 0;
    const roots = gltf.scenes && gltf.scenes[sceneIdx] && gltf.scenes[sceneIdx].nodes
      ? gltf.scenes[sceneIdx].nodes
      : [0];
    for (const r of roots) visitNode(r, mat4Identity());
  } else {
    for (const m of gltf.meshes) {
      for (const prim of m.primitives) pushPrimitive(prim, mat4Identity());
    }
  }

  if (totalVerts === 0 || totalIdx === 0) throw new Error('Ingen triangelgeometri hittades i GLB-filen.');

  const verts = new Float32Array(totalVerts * 12);
  let vo = 0;
  for (const ch of vertChunks) { verts.set(ch, vo); vo += ch.length; }

  const indices = new Uint32Array(totalIdx);
  let io = 0;
  for (const ch of idxChunks) { indices.set(ch, io); io += ch.length; }

  // Compute bounds, optional centering/grounding/scaling
  let minX = Infinity, minY = Infinity, minZ = Infinity;
  let maxX = -Infinity, maxY = -Infinity, maxZ = -Infinity;
  for (let i = 0; i < totalVerts; ++i) {
    const o = i * 12;
    const x = verts[o], y = verts[o + 1], z = verts[o + 2];
    if (x < minX) minX = x; if (x > maxX) maxX = x;
    if (y < minY) minY = y; if (y > maxY) maxY = y;
    if (z < minZ) minZ = z; if (z > maxZ) maxZ = z;
  }
  const cx = opts.centerXZ !== false ? (minX + maxX) * 0.5 : 0;
  const cz = opts.centerXZ !== false ? (minZ + maxZ) * 0.5 : 0;
  const oy = opts.groundToZero !== false ? minY : 0;
  const curH = Math.max(0.001, maxY - minY);
  const scale = opts.targetHeight ? (Number(opts.targetHeight) / curH) : 1.0;

  if (cx !== 0 || cz !== 0 || oy !== 0 || scale !== 1.0) {
    for (let i = 0; i < totalVerts; ++i) {
      const o = i * 12;
      verts[o + 0] = (verts[o + 0] - cx) * scale;
      verts[o + 1] = (verts[o + 1] - oy) * scale;
      verts[o + 2] = (verts[o + 2] - cz) * scale;
    }
  }

  return {
    verts,
    indices,
    vertCount: totalVerts,
    indexCount: totalIdx,
    bounds: { minX, minY, minZ, maxX, maxY, maxZ, scale }
  };
}
