#include "mesh_gen.hpp"

namespace ra {

namespace {

struct MeshBuilder {
    DynArray<Vertex> verts;
    DynArray<uint32_t> indices;

    void init(Arena& scratch, uint32_t maxV, uint32_t maxI) {
        verts.init(scratch, maxV);
        indices.init(scratch, maxI);
    }

    uint32_t addV(const Vec3& p, const Vec3& n, const Vec3& c, float mat = 6.0f, float wind = 0.0f, float ao = 1.0f) {
        uint32_t id = verts.count;
        verts.push({p.x, p.y, p.z, n.x, n.y, n.z, c.x, c.y, c.z, mat, wind, ao});
        return id;
    }

    void addTri(uint32_t a, uint32_t b, uint32_t c) {
        indices.push(a); indices.push(b); indices.push(c);
    }

    void addQuad(uint32_t a, uint32_t b, uint32_t c, uint32_t d) {
        indices.push(a); indices.push(b); indices.push(c);
        indices.push(a); indices.push(c); indices.push(d);
    }

    void addBox(const Vec3& center, const Vec3& half, const Vec3& col, float mat = 6.0f, float wind = 0.0f, float aoBottom = 0.84f, float aoTop = 1.0f) {
        Vec3 p[8] = {
            center + Vec3{-half.x, -half.y, -half.z},
            center + Vec3{ half.x, -half.y, -half.z},
            center + Vec3{ half.x,  half.y, -half.z},
            center + Vec3{-half.x,  half.y, -half.z},
            center + Vec3{-half.x, -half.y,  half.z},
            center + Vec3{ half.x, -half.y,  half.z},
            center + Vec3{ half.x,  half.y,  half.z},
            center + Vec3{-half.x,  half.y,  half.z},
        };
        auto face = [&](int i0, int i1, int i2, int i3, Vec3 n, float a0, float a1, float a2, float a3) {
            uint32_t b = verts.count;
            addV(p[i0], n, col, mat, wind, a0);
            addV(p[i1], n, col, mat, wind, a1);
            addV(p[i2], n, col, mat, wind, a2);
            addV(p[i3], n, col, mat, wind, a3);
            addQuad(b, b+1, b+2, b+3);
        };
        face(4, 5, 6, 7, { 0, 0, 1}, aoBottom, aoBottom, aoTop, aoTop);
        face(1, 0, 3, 2, { 0, 0,-1}, aoBottom, aoBottom, aoTop, aoTop);
        face(0, 4, 7, 3, {-1, 0, 0}, aoBottom, aoBottom, aoTop, aoTop);
        face(5, 1, 2, 6, { 1, 0, 0}, aoBottom, aoBottom, aoTop, aoTop);
        face(7, 6, 2, 3, { 0, 1, 0}, aoTop, aoTop, aoTop, aoTop);
        face(0, 1, 5, 4, { 0,-1, 0}, aoBottom, aoBottom, aoBottom, aoBottom);
    }

    void addRotatedBox(const Vec3& center, const Vec3& half, float rotX, float rotY, const Vec3& col, float mat = 6.0f, float wind = 0.0f) {
        Mat4 r = Mat4::rotateY(rotY) * Mat4::rotateX(rotX);
        uint32_t start = verts.count;
        addBox({0,0,0}, half, col, mat, wind);
        for (uint32_t i = start; i < verts.count; ++i) {
            Vertex& v = verts[i];
            Vec3 np = r.transformDir({v.px, v.py, v.pz}) + center;
            Vec3 nn = normalize(r.transformDir({v.nx, v.ny, v.nz}));
            v.px = np.x; v.py = np.y; v.pz = np.z;
            v.nx = nn.x; v.ny = nn.y; v.nz = nn.z;
        }
    }

    void addCylinder(const Vec3& base, float rBot, float rTop, float h, int segs, const Vec3& colBot, const Vec3& colTop, float mat = 3.0f, float windBot = 0.0f, float windTop = 0.0f, bool capTop = true, bool capBot = false) {
        uint32_t start = verts.count;
        for (int i = 0; i <= segs; ++i) {
            float t = static_cast<float>(i) / segs;
            float a = t * TWO_PI;
            float sa, ca; m_sincosf(a, sa, ca);
            Vec3 n = normalize({ca, (rBot - rTop) / m_maxf(0.1f, h), sa});
            addV({base.x + ca * rBot, base.y,     base.z + sa * rBot}, n, colBot, mat, windBot, 0.85f);
            addV({base.x + ca * rTop, base.y + h, base.z + sa * rTop}, n, colTop, mat, windTop, 1.0f);
        }
        for (int i = 0; i < segs; ++i) {
            uint32_t a = start + i * 2;
            addQuad(a, a + 1, a + 3, a + 2);
        }
        if (capTop && rTop > 0.005f) {
            uint32_t c = addV({base.x, base.y + h, base.z}, {0, 1, 0}, colTop, mat, windTop, 1.0f);
            uint32_t ring = verts.count;
            for (int i = 0; i <= segs; ++i) {
                float a = static_cast<float>(i) / segs * TWO_PI;
                float sa, ca; m_sincosf(a, sa, ca);
                addV({base.x + ca * rTop, base.y + h, base.z + sa * rTop}, {0, 1, 0}, colTop, mat, windTop, 0.96f);
            }
            for (int i = 0; i < segs; ++i) addTri(c, ring + i + 1, ring + i);
        }
        if (capBot && rBot > 0.005f) {
            uint32_t c = addV({base.x, base.y, base.z}, {0, -1, 0}, colBot, mat, windBot, 0.72f);
            uint32_t ring = verts.count;
            for (int i = 0; i <= segs; ++i) {
                float a = static_cast<float>(i) / segs * TWO_PI;
                float sa, ca; m_sincosf(a, sa, ca);
                addV({base.x + ca * rBot, base.y, base.z + sa * rBot}, {0, -1, 0}, colBot, mat, windBot, 0.72f);
            }
            for (int i = 0; i < segs; ++i) addTri(c, ring + i, ring + i + 1);
        }
    }

    void addCone(const Vec3& base, float r, float h, int segs, const Vec3& colBot, const Vec3& colTop, float mat = 1.0f, float windBot = 0.25f, float windTop = 0.7f) {
        addCylinder(base, r, 0.0f, h, segs, colBot, colTop, mat, windBot, windTop, false, true);
    }

    // Smooth revolved surface from profile points {radius, y}. Eliminates boxy primitives!
    void addLathe(const Vec2* prof, int count, int segs, const Vec3& offset, const Vec3& colBot, const Vec3& colTop,
                  float mat = 6.0f, float windBot = 0.0f, float windTop = 0.0f, float scaleX = 1.0f, float scaleZ = 1.0f) {
        uint32_t start = verts.count;
        int stride = segs + 1;
        for (int p = 0; p < count; ++p) {
            float t = count > 1 ? static_cast<float>(p) / (count - 1) : 0.0f;
            float r = prof[p].x;
            float y = prof[p].y;
            float rPrev = p > 0 ? prof[p - 1].x : r;
            float yPrev = p > 0 ? prof[p - 1].y : y;
            float rNext = p + 1 < count ? prof[p + 1].x : r;
            float yNext = p + 1 < count ? prof[p + 1].y : y;
            float dr = rNext - rPrev;
            float dy = yNext - yPrev;
            Vec3 col = lerp(colBot, colTop, t);
            float w = m_lerp(windBot, windTop, t);
            float ao = m_lerp(0.80f, 1.04f, t);

            for (int s = 0; s <= segs; ++s) {
                float a = static_cast<float>(s) / segs * TWO_PI;
                float sa, ca; m_sincosf(a, sa, ca);
                Vec3 pos{offset.x + ca * r * scaleX, offset.y + y, offset.z + sa * r * scaleZ};
                Vec3 nrm = normalize({ca * dy / m_maxf(0.15f, scaleX), -dr, sa * dy / m_maxf(0.15f, scaleZ)});
                if (nrm.lenSq() < 0.01f) nrm = {ca, 0.2f, sa};
                addV(pos, nrm, col, mat, w, ao);
            }
        }
        for (int p = 0; p < count - 1; ++p) {
            for (int s = 0; s < segs; ++s) {
                uint32_t a = start + p * stride + s;
                uint32_t b = a + stride;
                addQuad(a, b, b + 1, a + 1);
            }
        }
    }

    // Smooth tapered capsule connecting point a to b (great for limbs, necks, tails, branches, torsos!)
    void addCapsule(const Vec3& a, const Vec3& b, float rA, float rB, int segs, int rings,
                    const Vec3& colA, const Vec3& colB, float mat = 6.0f, float windA = 0.0f, float windB = 0.0f,
                    float scaleX = 1.0f, float scaleZ = 1.0f) {
        Vec3 axis = b - a;
        float len = axis.len();
        Vec3 up = len > 1e-4f ? axis * (1.0f / len) : Vec3{0, 1, 0};
        Vec3 ref = m_fabsf(up.y) < 0.92f ? Vec3{0, 1, 0} : Vec3{1, 0, 0};
        Vec3 side = normalize(cross(up, ref));
        Vec3 fwd = normalize(cross(side, up));

        uint32_t start = verts.count;
        int stride = segs + 1;
        for (int ir = 0; ir <= rings; ++ir) {
            float t = static_cast<float>(ir) / rings;
            Vec3 c;
            float rad;
            float nY = 0.0f;
            if (ir == 0) {
                c = a - up * (rA * 0.55f); rad = 0.002f; nY = -1.0f;
            } else if (ir == rings) {
                c = b + up * (rB * 0.55f); rad = 0.002f; nY = 1.0f;
            } else {
                float u = static_cast<float>(ir - 1) / m_maxf(1, rings - 2);
                c = lerp(a, b, u);
                // Slightly fuller organic mid-section
                float bulge = 1.0f + m_sinf(u * PI) * 0.08f;
                rad = m_lerp(rA, rB, u) * bulge;
                nY = (rA - rB) * 0.35f;
            }
            Vec3 col = lerp(colA, colB, t);
            float w = m_lerp(windA, windB, t);
            float ao = m_lerp(0.80f, 1.03f, t);

            for (int s = 0; s <= segs; ++s) {
                float ang = static_cast<float>(s) / segs * TWO_PI;
                float sa, ca; m_sincosf(ang, sa, ca);
                Vec3 dir = side * (ca * scaleX) + fwd * (sa * scaleZ);
                Vec3 p = c + dir * rad;
                Vec3 nrm = normalize(dir + up * nY);
                addV(p, nrm, col, mat, w, ao);
            }
        }
        for (int ir = 0; ir < rings; ++ir) {
            for (int s = 0; s < segs; ++s) {
                uint32_t i0 = start + ir * stride + s;
                uint32_t i1 = i0 + stride;
                addQuad(i0, i1, i1 + 1, i0 + 1);
            }
        }
    }

    void addSphere(const Vec3& center, float rx, float ry, float rz, int stacks, int slices, const Vec3& col,
                   float mat = 6.0f, float wind = 0.0f, float displace = 0.0f, uint32_t seed = 1u) {
        uint32_t start = verts.count;
        for (int st = 0; st <= stacks; ++st) {
            float v = static_cast<float>(st) / stacks;
            float phi = v * PI;
            float sp, cp; m_sincosf(phi, sp, cp);
            for (int sl = 0; sl <= slices; ++sl) {
                float u = static_cast<float>(sl) / slices;
                float theta = u * TWO_PI;
                float st_, ct; m_sincosf(theta, st_, ct);
                Vec3 dir{sp * ct, cp, sp * st_};
                float disp = 1.0f;
                if (displace > 0.0f) {
                    float n = fbm2(dir.x * 2.1f + seed * 1.7f, dir.z * 2.1f + dir.y * 1.8f, 3);
                    disp = 1.0f + (n - 0.5f) * 2.0f * displace;
                }
                Vec3 p = center + Vec3{dir.x * rx * disp, dir.y * ry * disp, dir.z * rz * disp};
                Vec3 nrm = normalize({dir.x / m_maxf(0.1f, rx), dir.y / m_maxf(0.1f, ry), dir.z / m_maxf(0.1f, rz)});
                float ao = m_lerp(0.68f, 1.04f, dir.y * 0.5f + 0.5f);
                addV(p, nrm, col, mat, wind * m_clampf(dir.y * 0.5f + 0.5f, 0.0f, 1.0f), ao);
            }
        }
        int stride = slices + 1;
        for (int st = 0; st < stacks; ++st) {
            for (int sl = 0; sl < slices; ++sl) {
                uint32_t a = start + st * stride + sl;
                uint32_t b = a + stride;
                addQuad(a, a + 1, b + 1, b);
            }
        }
    }

    // Zelda BotW painterly leafy canopy puff: multi-lobe volume whose normals smoothly radiate
    // outward from the canopy center so cel-shading wraps softly like a Studio Ghibli / BotW painting!
    void addFoliageCloud(const Vec3& center, float rx, float ry, float rz, const Vec3& colDark, const Vec3& colLit,
                         float wind, uint32_t seed) {
        uint32_t start = verts.count;
        Rng lr;
        lr.seed(seed * 7919u + 131u);
        addSphere(center, rx, ry, rz, 7, 10, colLit, 1.0f, wind, 0.17f, seed);
        for (int i = 0; i < 4; ++i) {
            float a = i * HALF_PI + lr.range(-0.35f, 0.35f);
            float sa, ca; m_sincosf(a, sa, ca);
            Vec3 sub = center + Vec3{ca * rx * 0.52f, lr.range(-ry * 0.25f, ry * 0.28f), sa * rz * 0.52f};
            addSphere(sub, rx * 0.56f, ry * 0.54f, rz * 0.56f, 5, 8, (i & 1) ? colLit : colDark, 1.0f, wind * 1.15f, 0.15f, seed + i * 17u);
        }
        // Transfer smooth spherical normals outward from canopy crown center!
        for (uint32_t i = start; i < verts.count; ++i) {
            Vertex& v = verts[i];
            Vec3 d{(v.px - center.x) / m_maxf(0.1f, rx), (v.py - center.y) / m_maxf(0.1f, ry) + 0.38f, (v.pz - center.z) / m_maxf(0.1f, rz)};
            Vec3 n = normalize(d);
            v.nx = n.x; v.ny = n.y; v.nz = n.z;
            float topT = m_clampf((v.py - (center.y - ry * 0.7f)) / (ry * 1.55f), 0.0f, 1.0f);
            Vec3 c = lerp(colDark, colLit, topT);
            v.r = c.x; v.g = c.y; v.b = c.z;
            v.ao = m_lerp(0.68f, 1.08f, topT);
        }
    }

    // Smooth area-weighted vertex normals for sculpted weathered boulders & stone arch
    void computeSmoothNormals(uint32_t startVert, uint32_t startIdx) {
        for (uint32_t i = startVert; i < verts.count; ++i) {
            verts[i].nx = verts[i].ny = verts[i].nz = 0.0f;
        }
        for (uint32_t i = startIdx; i + 2 < indices.count; i += 3) {
            Vertex& a = verts[indices[i]];
            Vertex& b = verts[indices[i + 1]];
            Vertex& c = verts[indices[i + 2]];
            Vec3 e1{b.px - a.px, b.py - a.py, b.pz - a.pz};
            Vec3 e2{c.px - a.px, c.py - a.py, c.pz - a.pz};
            Vec3 n = cross(e1, e2); // area-weighted
            a.nx += n.x; a.ny += n.y; a.nz += n.z;
            b.nx += n.x; b.ny += n.y; b.nz += n.z;
            c.nx += n.x; c.ny += n.y; c.nz += n.z;
        }
        for (uint32_t i = startVert; i < verts.count; ++i) {
            Vec3 n = normalize({verts[i].nx, verts[i].ny, verts[i].nz});
            verts[i].nx = n.x; verts[i].ny = n.y; verts[i].nz = n.z;
        }
    }

    MeshData finalize(Arena& arena) {
        MeshData out{};
        out.vertCount = verts.count;
        out.indexCount = indices.count;
        if (out.vertCount == 0 || out.indexCount == 0) return out;
        out.verts = arena.alloc<Vertex>(out.vertCount, 16);
        out.indices = arena.alloc<uint32_t>(out.indexCount, 16);
        memcpy(out.verts, verts.data, sizeof(Vertex) * out.vertCount);
        memcpy(out.indices, indices.data, sizeof(uint32_t) * out.indexCount);

        Vec3 mn{1e9f, 1e9f, 1e9f}, mx{-1e9f, -1e9f, -1e9f};
        for (uint32_t i = 0; i < out.vertCount; ++i) {
            const Vertex& v = out.verts[i];
            mn.x = m_minf(mn.x, v.px); mn.y = m_minf(mn.y, v.py); mn.z = m_minf(mn.z, v.pz);
            mx.x = m_maxf(mx.x, v.px); mx.y = m_maxf(mx.y, v.py); mx.z = m_maxf(mx.z, v.pz);
        }
        out.boundCenter = (mn + mx) * 0.5f;
        out.boundRadius = (mx - mn).len() * 0.5f;
        return out;
    }
};

void buildTerrainChunk(MeshLibrary& lib, Arena& arena, Arena& scratch, int cx, int cz) {
    constexpr int N = 40; // Smoother rolling hills
    MeshBuilder mb;
    scratch.reset();
    mb.init(scratch, (N + 1) * (N + 1) + 10, N * N * 6 + 10);

    float x0 = -WORLD_HALF + cx * CHUNK_SIZE;
    float z0 = -WORLD_HALF + cz * CHUNK_SIZE;
    float step = CHUNK_SIZE / N;

    for (int iz = 0; iz <= N; ++iz) {
        float z = z0 + iz * step;
        for (int ix = 0; ix <= N; ++ix) {
            float x = x0 + ix * step;
            float y = terrainHeight(x, z);
            Vec3 n = terrainNormal(x, z);
            BiomeSample bs = sampleBiome(x, z);

            // Rich painterly emerald-olive meadow blending seamlessly into sunlit ochre trails & Twin Peaks cliffs!
            Vec3 meadowCol = lerp({0.14f, 0.36f, 0.09f}, {0.30f, 0.54f, 0.13f}, fbm2(x * 0.025f, z * 0.025f, 3));
            Vec3 forestCol{0.09f, 0.24f, 0.10f};
            Vec3 marshCol{0.13f, 0.30f, 0.14f};
            Vec3 sandCol{0.58f, 0.49f, 0.33f};
            Vec3 rockCol = lerp({0.25f, 0.34f, 0.44f}, {0.52f, 0.44f, 0.38f}, fbm2(x * 0.032f, z * 0.032f, 3));
            Vec3 snowCol{0.86f, 0.91f, 0.94f};

            float tm = trailMask(x, z);
            Vec3 col = meadowCol;
            col = lerp(col, forestCol, bs.forest * 0.72f);
            col = lerp(col, marshCol, bs.marsh * 0.65f);
            col = lerp(col, sandCol, bs.sand * 0.85f);
            col = lerp(col, rockCol, bs.rock);
            col = lerp(col, snowCol, bs.snow);
            col = lerp(col, {0.60f, 0.50f, 0.34f}, tm * (1.0f - bs.rock * 0.5f));

            float mat = bs.rock > 0.52f ? 2.0f : 0.0f;
            float ao = m_clampf(0.84f + n.y * 0.20f - bs.waterDepth * 0.12f - tm * 0.06f, 0.55f, 1.05f);
            mb.addV({x, y, z}, n, col, mat, 0.0f, ao);
        }
    }

    int stride = N + 1;
    for (int iz = 0; iz < N; ++iz) {
        for (int ix = 0; ix < N; ++ix) {
            uint32_t a = iz * stride + ix;
            uint32_t b = a + stride;
            mb.addQuad(a, b, b + 1, a + 1);
        }
    }

    lib.meshes[MESH_TERRAIN_START + cz * CHUNK_GRID + cx] = mb.finalize(arena);
}

void buildWaterMeshes(MeshLibrary& lib, Arena& arena, Arena& scratch) {
    {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 400, 1200);
        constexpr int SEGS = 120;
        float zStart = -265.0f, zEnd = 235.0f;
        for (int i = 0; i <= SEGS; ++i) {
            float t = static_cast<float>(i) / SEGS;
            float z = m_lerp(zStart, zEnd, t);
            float cx = riverCenterX(z);
            float hw = riverHalfWidth(z) + 1.4f;
            float y = riverWaterHeight(z);
            float rapid = (z > 45.0f && z < 98.0f) ? 1.0f : 0.0f;
            mb.addV({cx - hw, y, z}, {0, 1, 0}, {0.10f, 0.52f, 0.68f}, rapid, 0.0f, t);
            mb.addV({cx + hw, y, z}, {0, 1, 0}, {0.10f, 0.52f, 0.68f}, rapid, 1.0f, t);
        }
        for (int i = 0; i < SEGS; ++i) {
            uint32_t a = i * 2;
            mb.addQuad(a, a + 2, a + 3, a + 1);
        }
        lib.meshes[MESH_WATER_RIVER] = mb.finalize(arena);
    }

    auto buildDisc = [&](MeshId id, const Vec3& center, float rx, float rz, const Vec3& col) {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 80, 200);
        uint32_t c = mb.addV(center, {0, 1, 0}, col, 0.0f, 0.5f, 0.5f);
        constexpr int SEGS = 32;
        for (int i = 0; i <= SEGS; ++i) {
            float a = static_cast<float>(i) / SEGS * TWO_PI;
            float sa, ca; m_sincosf(a, sa, ca);
            mb.addV({center.x + ca * rx, center.y, center.z + sa * rz}, {0, 1, 0}, col, 0.0f, ca * 0.5f + 0.5f, sa * 0.5f + 0.5f);
        }
        for (int i = 0; i < SEGS; ++i) mb.addTri(c, c + 1 + i + 1, c + 1 + i);
        lib.meshes[id] = mb.finalize(arena);
    };
    buildDisc(MESH_WATER_MARSH,  {-132.0f, 5.25f, 122.0f}, 21.5f, 20.5f, {0.14f, 0.44f, 0.42f});
    buildDisc(MESH_WATER_LAGOON, {-178.0f, 10.6f, -158.0f}, 16.5f, 15.5f, {0.10f, 0.60f, 0.76f});

    {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 120, 300);
        Vec3 top{-192.0f, 38.5f, -172.0f};
        Vec3 bot{-179.0f, 10.4f, -159.0f};
        Vec3 right = normalize(cross(bot - top, {0, 1, 0}));
        float halfW = 5.4f;
        constexpr int ROWS = 16;
        for (int r = 0; r <= ROWS; ++r) {
            float t = static_cast<float>(r) / ROWS;
            Vec3 p = lerp(top, bot, t);
            p.x += m_sinf(t * PI) * 2.4f;
            p.z += m_sinf(t * PI) * 2.4f;
            Vec3 n = normalize({0.7f, 0.2f, 0.7f});
            mb.addV(p - right * halfW, n, {0.62f, 0.88f, 0.96f}, 2.0f, 0.0f, t);
            mb.addV(p + right * halfW, n, {0.62f, 0.88f, 0.96f}, 2.0f, 1.0f, t);
        }
        for (int r = 0; r < ROWS; ++r) {
            uint32_t a = r * 2;
            mb.addQuad(a, a + 2, a + 3, a + 1);
        }
        lib.meshes[MESH_WATERFALL] = mb.finalize(arena);
    }
}

void buildRockMeshes(MeshLibrary& lib, Arena& arena, Arena& scratch) {
    // Sculpted smooth weathered boulders (NO harsh triangle faceting!)
    for (int v = 0; v < 3; ++v) {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 900, 2600);
        Vec3 col = (v == 0) ? Vec3{0.40f, 0.48f, 0.51f} : (v == 1 ? Vec3{0.50f, 0.46f, 0.41f} : Vec3{0.35f, 0.44f, 0.48f});
        mb.addSphere({0, 0.52f, 0}, 1.05f, 0.74f, 0.92f, 10, 14, col, 2.0f, 0.0f, 0.24f, 11u + v * 37u);
        mb.addSphere({0.42f, 0.34f, 0.25f}, 0.62f, 0.50f, 0.58f, 8, 12, col * 0.94f, 2.0f, 0.0f, 0.20f, 71u + v * 13u);
        mb.computeSmoothNormals(0, 0);
        lib.meshes[MESH_ROCK_0 + v] = mb.finalize(arena);
    }
}

void buildTreeMeshes(MeshLibrary& lib, Arena& arena, Arena& scratch) {
    // Dramatic dark alpine silhouette pine (9 irregular branch tiers like bild_2.png!)
    {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 3400, 9600);
        mb.addCapsule({0, 0, 0}, {0.06f, 7.6f, -0.04f}, 0.34f, 0.09f, 8, 6,
            {0.20f, 0.14f, 0.09f}, {0.28f, 0.19f, 0.12f}, 3.0f, 0.0f, 0.05f);

        auto addPineSkirt = [&](float yBase, float rOuter, float height, float droop, int lobes, float twist, const Vec3& colDark, const Vec3& colLit, float wBase, float wTip) {
            constexpr int SEGS = 22;
            uint32_t start = mb.verts.count;
            Vec3 crownCenter{0, yBase + height * 0.2f, 0};
            for (int s = 0; s <= SEGS; ++s) {
                float a = static_cast<float>(s) / SEGS * TWO_PI + twist;
                float sa, ca; m_sincosf(a, sa, ca);
                Vec3 p{ca * rOuter * 0.16f, yBase + height, sa * rOuter * 0.16f};
                Vec3 n = normalize({ca * 0.7f, 0.7f, sa * 0.7f});
                mb.addV(p, n, colLit, 1.0f, wBase, 0.92f);
            }
            for (int s = 0; s <= SEGS; ++s) {
                float a = static_cast<float>(s) / SEGS * TWO_PI + twist;
                float sa, ca; m_sincosf(a, sa, ca);
                float scallop = 1.0f + 0.26f * m_sinf(a * lobes);
                float r = rOuter * 0.62f * scallop;
                Vec3 p{ca * r, yBase + height * 0.42f, sa * r};
                Vec3 n = normalize(p - crownCenter + Vec3{0, 0.55f, 0});
                mb.addV(p, n, lerp(colDark, colLit, 0.58f), 1.0f, (wBase + wTip) * 0.5f, 0.84f);
            }
            for (int s = 0; s <= SEGS; ++s) {
                float a = static_cast<float>(s) / SEGS * TWO_PI + twist;
                float sa, ca; m_sincosf(a, sa, ca);
                float scallop = 1.0f + 0.36f * m_sinf(a * lobes) + 0.12f * m_cosf(a * (lobes * 2 - 1));
                float r = rOuter * scallop;
                float dy = droop * (0.55f + 0.45f * m_sinf(a * lobes));
                Vec3 p{ca * r, yBase - dy, sa * r};
                Vec3 n = normalize(p - crownCenter + Vec3{0, 0.4f, 0});
                mb.addV(p, n, colDark, 1.0f, wTip, 0.62f);
            }
            int st = SEGS + 1;
            for (int r = 0; r < 2; ++r) {
                for (int s = 0; s < SEGS; ++s) {
                    uint32_t i0 = start + r * st + s;
                    uint32_t i1 = i0 + st;
                    mb.addQuad(i0, i0 + 1, i1 + 1, i1);
                }
            }
            uint32_t centerIdx = mb.addV({0, yBase + height * 0.10f, 0}, {0, -1, 0}, colDark * 0.65f, 1.0f, wBase * 0.5f, 0.48f);
            uint32_t rimStart = start + st * 2;
            for (int s = 0; s < SEGS; ++s) mb.addTri(centerIdx, rimStart + s, rimStart + s + 1);
        };

        Vec3 dCol{0.05f, 0.16f, 0.10f};
        Vec3 lCol{0.15f, 0.35f, 0.16f};
        addPineSkirt(1.45f, 2.15f, 1.45f, 0.52f, 7, 0.00f, dCol, lCol, 0.16f, 0.42f);
        addPineSkirt(2.35f, 1.92f, 1.42f, 0.46f, 6, 0.52f, dCol, lCol * 1.03f, 0.22f, 0.49f);
        addPineSkirt(3.22f, 1.68f, 1.38f, 0.40f, 7, 1.04f, dCol * 1.04f, lCol * 1.06f, 0.29f, 0.56f);
        addPineSkirt(4.06f, 1.44f, 1.34f, 0.34f, 6, 1.56f, dCol * 1.08f, lCol * 1.09f, 0.36f, 0.64f);
        addPineSkirt(4.86f, 1.20f, 1.30f, 0.28f, 6, 2.08f, dCol * 1.12f, lCol * 1.12f, 0.44f, 0.72f);
        addPineSkirt(5.62f, 0.96f, 1.24f, 0.22f, 5, 2.60f, dCol * 1.18f, lCol * 1.16f, 0.54f, 0.80f);
        addPineSkirt(6.34f, 0.74f, 1.18f, 0.16f, 5, 3.12f, dCol * 1.24f, lCol * 1.20f, 0.64f, 0.88f);
        addPineSkirt(7.00f, 0.52f, 1.10f, 0.12f, 5, 3.64f, dCol * 1.30f, lCol * 1.25f, 0.74f, 0.94f);
        addPineSkirt(7.62f, 0.30f, 1.05f, 0.06f, 4, 4.16f, dCol * 1.35f, lCol * 1.32f, 0.84f, 1.00f);

        lib.meshes[MESH_TREE_PINE] = mb.finalize(arena);
    }

    // Zelda painterly branching Oak with smooth spherical foliage-cloud normals!
    auto buildOak = [&](MeshId id, float trunkH, float canopyR, const Vec3& leafDark, const Vec3& leafLit, uint32_t seed) {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 4200, 12000);
        // Sculpted flared trunk
        Vec2 trunkProf[5] = { {0.72f, 0.0f}, {0.48f, 0.65f}, {0.36f, trunkH * 0.5f}, {0.30f, trunkH * 0.88f}, {0.24f, trunkH} };
        mb.addLathe(trunkProf, 5, 10, {0,0,0}, {0.25f, 0.18f, 0.11f}, {0.36f, 0.26f, 0.16f}, 3.0f, 0.0f, 0.04f);

        // Organic spreading branches reaching into foliage clouds
        Vec3 bTop{0, trunkH * 0.82f, 0};
        Vec3 tips[4] = {
            { canopyR * 0.62f, trunkH + canopyR * 0.26f,  canopyR * 0.30f},
            {-canopyR * 0.66f, trunkH + canopyR * 0.32f, -canopyR * 0.24f},
            {-canopyR * 0.22f, trunkH + canopyR * 0.72f,  canopyR * 0.40f},
            { canopyR * 0.20f, trunkH + canopyR * 0.38f, -canopyR * 0.62f},
        };
        for (int i = 0; i < 4; ++i) {
            mb.addCapsule(bTop, tips[i], 0.21f, 0.10f, 7, 4, {0.28f, 0.20f, 0.13f}, {0.36f, 0.26f, 0.16f}, 3.0f, 0.03f, 0.12f);
            mb.addFoliageCloud(tips[i] + Vec3{0, canopyR * 0.22f, 0}, canopyR * 0.72f, canopyR * 0.56f, canopyR * 0.68f, leafDark, leafLit, 0.55f, seed + i * 29u);
        }
        // Main crown puff uniting all branches
        mb.addFoliageCloud({0, trunkH + canopyR * 0.62f, 0}, canopyR * 1.12f, canopyR * 0.80f, canopyR * 1.04f, leafDark, leafLit, 0.48f, seed);

        lib.meshes[id] = mb.finalize(arena);
    };
    buildOak(MESH_TREE_OAK,      3.1f, 2.35f, {0.15f, 0.38f, 0.13f}, {0.36f, 0.64f, 0.17f}, 17u);
    buildOak(MESH_TREE_HERO_OAK, 3.8f, 3.05f, {0.16f, 0.41f, 0.13f}, {0.42f, 0.68f, 0.18f}, 43u);

    // Rounded organic Tree Stump
    {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 260, 700);
        Vec2 stProf[4] = { {0.60f, 0.0f}, {0.48f, 0.18f}, {0.40f, 0.58f}, {0.38f, 0.66f} };
        mb.addLathe(stProf, 4, 12, {0,0,0}, {0.26f, 0.18f, 0.11f}, {0.36f, 0.26f, 0.15f}, 3.0f);
        mb.addCylinder({0, 0.64f, 0}, 0.38f, 0.38f, 0.03f, 12, {0.66f, 0.51f, 0.32f}, {0.72f, 0.56f, 0.35f}, 3.0f, 0, 0, true);
        lib.meshes[MESH_STUMP] = mb.finalize(arena);
    }
}

void buildBuildingsAndProps(MeshLibrary& lib, Arena& arena, Arena& scratch) {
    // Cozy cottage with overhanging flared roof eaves & framed glowing windows
    {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 1100, 2600);
        mb.addBox({0, 0.35f, 0}, {3.22f, 0.36f, 2.52f}, {0.40f, 0.42f, 0.42f}, 2.0f);
        mb.addBox({0, 1.95f, 0}, {2.9f, 1.35f, 2.2f}, {0.76f, 0.67f, 0.52f}, 3.0f);
        for (int sx = -1; sx <= 1; sx += 2) {
            for (int sz = -1; sz <= 1; sz += 2) {
                mb.addCapsule({sx * 2.92f, 0.65f, sz * 2.22f}, {sx * 2.92f, 3.30f, sz * 2.22f}, 0.17f, 0.16f, 8, 4, {0.28f, 0.20f, 0.13f}, {0.32f, 0.22f, 0.14f}, 3.0f);
            }
        }
        // Overhanging shingled roof
        mb.addRotatedBox({0, 3.82f,  1.52f}, {3.62f, 0.19f, 2.12f},  0.65f, 0.0f, {0.48f, 0.23f, 0.15f}, 3.0f);
        mb.addRotatedBox({0, 3.82f, -1.52f}, {3.62f, 0.19f, 2.12f}, -0.65f, 0.0f, {0.48f, 0.23f, 0.15f}, 3.0f);
        // Rounded ridge beam
        mb.addCapsule({-3.6f, 5.18f, 0}, {3.6f, 5.18f, 0}, 0.18f, 0.18f, 8, 4, {0.34f, 0.18f, 0.12f}, {0.34f, 0.18f, 0.12f}, 3.0f);
        Vec3 wallCol{0.72f, 0.62f, 0.48f};
        for (int sx = -1; sx <= 1; sx += 2) {
            float x = sx * 2.9f;
            Vec3 n{static_cast<float>(sx), 0, 0};
            uint32_t a = mb.addV({x, 3.3f, -2.2f}, n, wallCol, 3.0f);
            uint32_t b = mb.addV({x, 3.3f,  2.2f}, n, wallCol, 3.0f);
            uint32_t c = mb.addV({x, 5.12f, 0.0f}, n, wallCol, 3.0f);
            if (sx > 0) mb.addTri(b, a, c); else mb.addTri(a, b, c);
        }
        mb.addCapsule({1.8f, 3.2f, -0.8f}, {1.8f, 5.65f, -0.8f}, 0.56f, 0.46f, 10, 4, {0.42f, 0.42f, 0.42f}, {0.48f, 0.47f, 0.45f}, 2.0f);
        mb.addBox({0.0f, 1.25f, 2.24f}, {0.56f, 0.92f, 0.09f}, {0.31f, 0.19f, 0.11f}, 3.0f);
        Vec3 glow{1.0f, 0.80f, 0.36f};
        Vec3 trim{0.30f, 0.20f, 0.12f};
        auto addWindow = [&](const Vec3& p) {
            mb.addBox(p, {0.50f, 0.50f, 0.05f}, trim, 3.0f);
            mb.addBox(p + Vec3{0, 0, p.z > 0 ? 0.03f : -0.03f}, {0.39f, 0.39f, 0.04f}, glow, 5.0f);
        };
        addWindow({ 1.55f, 2.0f, 2.22f});
        addWindow({-1.55f, 2.0f, 2.22f});
        addWindow({ 0.0f,  2.0f,-2.22f});
        lib.meshes[MESH_COTTAGE] = mb.finalize(arena);
    }

    // Mill cabin
    {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 1200, 2800);
        mb.addBox({0, 0.4f, 0}, {3.6f, 0.4f, 2.7f}, {0.40f, 0.42f, 0.42f}, 2.0f);
        mb.addBox({0, 2.2f, 0}, {3.3f, 1.6f, 2.4f}, {0.54f, 0.41f, 0.29f}, 3.0f);
        mb.addRotatedBox({0, 4.35f,  1.58f}, {3.95f, 0.19f, 2.18f},  0.66f, 0.0f, {0.30f, 0.25f, 0.22f}, 3.0f);
        mb.addRotatedBox({0, 4.35f, -1.58f}, {3.95f, 0.19f, 2.18f}, -0.66f, 0.0f, {0.30f, 0.25f, 0.22f}, 3.0f);
        mb.addCapsule({-2.0f, 3.6f, -0.7f}, {-2.0f, 6.0f, -0.7f}, 0.52f, 0.44f, 10, 4, {0.42f, 0.42f, 0.42f}, {0.48f, 0.48f, 0.46f}, 2.0f);
        mb.addBox({ 0.0f, 1.35f, 2.44f}, {0.6f, 0.95f, 0.08f}, {0.29f, 0.19f, 0.11f}, 3.0f);
        mb.addBox({ 1.65f, 2.15f, 2.44f}, {0.46f, 0.42f, 0.06f}, {1.0f, 0.80f, 0.36f}, 5.0f);
        for (int i = 0; i < 6; ++i) {
            float a = i * (PI / 3.0f);
            mb.addRotatedBox({3.75f, 1.3f, 0.0f}, {0.22f, 1.85f, 0.18f}, a, 0.0f, {0.36f, 0.25f, 0.15f}, 3.0f);
        }
        lib.meshes[MESH_MILL_CABIN] = mb.finalize(arena);
    }

    // Smooth cobbled Stone Well
    {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 750, 1800);
        Vec2 wProf[4] = { {1.30f, 0.0f}, {1.26f, 0.35f}, {1.22f, 0.88f}, {1.32f, 0.98f} };
        mb.addLathe(wProf, 4, 16, {0,0,0}, {0.40f, 0.43f, 0.45f}, {0.54f, 0.56f, 0.54f}, 2.0f);
        mb.addCylinder({0, 0.94f, 0}, 1.05f, 1.05f, 0.06f, 16, {0.14f, 0.62f, 0.78f}, {0.22f, 0.78f, 0.90f}, 5.0f, 0, 0, true);
        mb.addCapsule({-1.10f, 0.85f, 0}, {-1.10f, 2.52f, 0}, 0.12f, 0.11f, 8, 3, {0.36f, 0.24f, 0.15f}, {0.40f, 0.27f, 0.16f}, 3.0f);
        mb.addCapsule({ 1.10f, 0.85f, 0}, { 1.10f, 2.52f, 0}, 0.12f, 0.11f, 8, 3, {0.36f, 0.24f, 0.15f}, {0.40f, 0.27f, 0.16f}, 3.0f);
        mb.addRotatedBox({0, 2.75f,  0.58f}, {1.52f, 0.11f, 0.86f},  0.60f, 0.0f, {0.48f, 0.26f, 0.17f}, 3.0f);
        mb.addRotatedBox({0, 2.75f, -0.58f}, {1.52f, 0.11f, 0.86f}, -0.60f, 0.0f, {0.48f, 0.26f, 0.17f}, 3.0f);
        lib.meshes[MESH_WELL] = mb.finalize(arena);
    }

    // Wooden Bridge
    {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 560, 1300);
        for (int i = -6; i <= 6; ++i) {
            float x = i * 1.1f;
            float arch = (1.0f - (i / 6.0f) * (i / 6.0f)) * 1.25f;
            mb.addBox({x, arch, 0}, {0.5f, 0.14f, 2.2f}, {0.46f, 0.33f, 0.20f}, 3.0f);
        }
        for (int s = -1; s <= 1; s += 2) {
            for (int i = -5; i <= 5; i += 2) {
                float x = i * 1.1f;
                float arch = (1.0f - (i / 6.0f) * (i / 6.0f)) * 1.25f;
                mb.addCapsule({x, arch, s * 2.05f}, {x, arch + 1.25f, s * 2.05f}, 0.12f, 0.11f, 6, 3, {0.35f, 0.24f, 0.15f}, {0.38f, 0.26f, 0.16f}, 3.0f);
            }
            mb.addBox({0, 1.5f, s * 2.05f}, {6.2f, 0.1f, 0.1f}, {0.38f, 0.26f, 0.16f}, 3.0f);
        }
        lib.meshes[MESH_BRIDGE_WOOD] = mb.finalize(arena);
    }

    // Stone Bridge (Trollbron)
    {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 500, 1200);
        mb.addBox({0, 0.65f, 0}, {7.5f, 0.5f, 2.6f}, {0.48f, 0.50f, 0.49f}, 2.0f);
        mb.addBox({0, 1.35f,  2.4f}, {7.5f, 0.5f, 0.32f}, {0.45f, 0.47f, 0.46f}, 2.0f);
        mb.addBox({0, 1.35f, -2.4f}, {7.5f, 0.5f, 0.32f}, {0.45f, 0.47f, 0.46f}, 2.0f);
        mb.addBox({-6.2f, -1.2f, 0}, {1.6f, 1.8f, 2.7f}, {0.39f, 0.42f, 0.42f}, 2.0f);
        mb.addBox({ 6.2f, -1.2f, 0}, {1.6f, 1.8f, 2.7f}, {0.39f, 0.42f, 0.42f}, 2.0f);
        lib.meshes[MESH_BRIDGE_STONE] = mb.finalize(arena);
    }

    // Smooth Ruin Pillar & Ruin Arch
    {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 360, 850);
        mb.addBox({0, 0.4f, 0}, {0.85f, 0.4f, 0.85f}, {0.50f, 0.52f, 0.49f}, 2.0f);
        mb.addCylinder({0, 0.8f, 0}, 0.55f, 0.48f, 3.6f, 14, {0.54f, 0.56f, 0.52f}, {0.48f, 0.52f, 0.46f}, 2.0f, 0, 0, true);
        lib.meshes[MESH_RUIN_PILLAR] = mb.finalize(arena);
    }
    {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 400, 900);
        mb.addBox({-2.5f, 2.5f, 0}, {0.75f, 2.5f, 0.75f}, {0.50f, 0.52f, 0.49f}, 2.0f);
        mb.addBox({ 2.5f, 2.5f, 0}, {0.75f, 2.5f, 0.75f}, {0.50f, 0.52f, 0.49f}, 2.0f);
        mb.addBox({ 0.0f, 5.3f, 0}, {3.5f, 0.65f, 0.85f}, {0.46f, 0.50f, 0.44f}, 2.0f);
        lib.meshes[MESH_RUIN_ARCH] = mb.finalize(arena);
    }

    // Mine Entrance
    {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 900, 2200);
        mb.addBox({-3.6f, 2.8f, 0}, {1.6f, 3.2f, 4.5f}, {0.32f, 0.34f, 0.36f}, 2.0f);
        mb.addBox({ 3.6f, 2.8f, 0}, {1.6f, 3.2f, 4.5f}, {0.32f, 0.34f, 0.36f}, 2.0f);
        mb.addBox({ 0.0f, 5.6f, 0}, {5.2f, 1.4f, 4.5f}, {0.34f, 0.36f, 0.37f}, 2.0f);
        mb.addCapsule({-2.1f, 0.0f, 3.8f}, {-2.1f, 4.6f, 3.8f}, 0.32f, 0.30f, 8, 3, {0.36f, 0.24f, 0.14f}, {0.36f, 0.24f, 0.14f}, 3.0f);
        mb.addCapsule({ 2.1f, 0.0f, 3.8f}, { 2.1f, 4.6f, 3.8f}, 0.32f, 0.30f, 8, 3, {0.36f, 0.24f, 0.14f}, {0.36f, 0.24f, 0.14f}, 3.0f);
        mb.addBox({ 0.0f, 4.45f, 3.8f}, {2.6f, 0.3f, 0.35f}, {0.36f, 0.24f, 0.14f}, 3.0f);
        mb.addBox({ 0.0f, 2.3f, -4.1f}, {2.4f, 2.3f, 0.4f}, {0.10f, 0.11f, 0.13f}, 2.0f);
        mb.addCone({-1.3f, 0.0f, -1.8f}, 0.42f, 1.4f, 6, {0.42f, 0.22f, 0.78f}, {0.72f, 0.50f, 1.0f}, 5.0f, 0, 0);
        mb.addCone({ 1.4f, 0.0f, -2.5f}, 0.38f, 1.2f, 6, {0.18f, 0.72f, 0.85f}, {0.55f, 0.96f, 1.0f}, 5.0f, 0, 0);
        mb.addBox({-1.85f, 3.4f, 4.05f}, {0.22f, 0.32f, 0.22f}, {1.0f, 0.78f, 0.30f}, 5.0f);
        mb.addBox({ 1.85f, 3.4f, 4.05f}, {0.22f, 0.32f, 0.22f}, {1.0f, 0.78f, 0.30f}, 5.0f);
        lib.meshes[MESH_MINE_ENTRANCE] = mb.finalize(arena);
    }

    // Smooth Natural Stone Arch (echoing bild.png!)
    {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 2200, 6200);
        constexpr int SEG = 13;
        for (int i = 0; i <= SEG; ++i) {
            float t = static_cast<float>(i) / SEG;
            float a = t * PI;
            float x = m_cosf(a) * 14.0f;
            float y = m_sinf(a) * 16.5f;
            float sx = (i == 0 || i == SEG) ? 4.4f : 3.1f;
            float sy = (i == SEG / 2) ? 2.7f : 3.3f;
            mb.addSphere({x, y, 0}, sx, sy, 4.0f, 7, 10, {0.42f, 0.46f, 0.45f}, 2.0f, 0.0f, 0.20f, 51u + i * 7u);
        }
        mb.computeSmoothNormals(0, 0);
        lib.meshes[MESH_STONE_ARCH] = mb.finalize(arena);
    }

    // Lantern Post, Chopping Block, Shrine Cairn, Fence, Crystal Cluster
    {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 280, 700);
        mb.addCapsule({0, 0, 0}, {0, 3.1f, 0}, 0.14f, 0.10f, 8, 4, {0.30f, 0.21f, 0.14f}, {0.36f, 0.25f, 0.16f}, 3.0f);
        mb.addCapsule({0, 2.95f, 0}, {0.72f, 2.95f, 0}, 0.08f, 0.07f, 6, 3, {0.32f, 0.22f, 0.14f}, {0.34f, 0.24f, 0.15f}, 3.0f);
        mb.addSphere({0.68f, 2.55f, 0}, 0.22f, 0.28f, 0.22f, 6, 8, {1.0f, 0.82f, 0.36f}, 5.0f);
        lib.meshes[MESH_LANTERN_POST] = mb.finalize(arena);
    }
    {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 200, 500);
        mb.addCylinder({0, 0, 0}, 0.58f, 0.52f, 0.78f, 12, {0.30f, 0.21f, 0.13f}, {0.68f, 0.54f, 0.34f}, 3.0f, 0, 0, true);
        lib.meshes[MESH_CHOPPING_BLOCK] = mb.finalize(arena);
    }
    {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 400, 900);
        mb.addBox({0, 0.4f, 0}, {1.4f, 0.4f, 1.4f}, {0.46f, 0.48f, 0.46f}, 2.0f);
        mb.addBox({0, 1.2f, 0}, {0.95f, 0.45f, 0.95f}, {0.50f, 0.52f, 0.48f}, 2.0f);
        mb.addCone({0, 1.65f, 0}, 0.55f, 1.85f, 6, {0.30f, 0.78f, 0.90f}, {0.75f, 0.96f, 1.0f}, 5.0f, 0, 0);
        lib.meshes[MESH_SHRINE_CAIRN] = mb.finalize(arena);
    }
    {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 280, 700);
        for (int i = -1; i <= 1; ++i) {
            mb.addCapsule({i * 1.8f, 0.0f, 0}, {i * 1.8f, 1.28f, 0}, 0.11f, 0.10f, 6, 3, {0.42f, 0.31f, 0.20f}, {0.46f, 0.34f, 0.22f}, 3.0f);
        }
        mb.addBox({0, 0.95f, 0}, {2.1f, 0.08f, 0.07f}, {0.48f, 0.36f, 0.23f}, 3.0f);
        mb.addBox({0, 0.45f, 0}, {2.1f, 0.08f, 0.07f}, {0.48f, 0.36f, 0.23f}, 3.0f);
        lib.meshes[MESH_FENCE] = mb.finalize(arena);
    }
    {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 220, 500);
        mb.addCone({0, 0, 0}, 0.28f, 0.95f, 6, {0.25f, 0.75f, 0.92f}, {0.70f, 0.97f, 1.0f}, 5.0f, 0, 0);
        mb.addCone({0.25f, 0, 0.12f}, 0.18f, 0.62f, 6, {0.58f, 0.32f, 0.92f}, {0.86f, 0.65f, 1.0f}, 5.0f, 0, 0);
        mb.addCone({-0.22f, 0, -0.10f}, 0.20f, 0.70f, 6, {0.95f, 0.72f, 0.20f}, {1.0f, 0.92f, 0.55f}, 5.0f, 0, 0);
        lib.meshes[MESH_CRYSTAL_CLUSTER] = mb.finalize(arena);
    }

    // 3 Faintly Glittering Slow Spiraling Updrafts ("uppåtvindar") rendered via transparent kWaterFS!
    {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 2400, 7200);
        const float sites[3][2] = { {-148.0f, -36.0f}, {-52.0f, -255.0f}, {188.0f, -148.0f} };
        constexpr int RIBBONS = 4;
        constexpr int SEGS = 28;
        constexpr float HEIGHT = 56.0f;
        for (int s = 0; s < 3; ++s) {
            float bx = sites[s][0];
            float bz = sites[s][1];
            float by = terrainHeight(bx, bz) + 0.5f;
            for (int r = 0; r < RIBBONS; ++r) {
                float baseAng = r * (TWO_PI / RIBBONS) + s * 0.7f;
                uint32_t start = mb.verts.count;
                for (int k = 0; k <= SEGS; ++k) {
                    float t = static_cast<float>(k) / SEGS;
                    float ang = baseAng + t * TWO_PI * 2.2f;
                    float rad = m_lerp(2.4f, 5.8f, t);
                    float y = by + t * HEIGHT;
                    float sa, ca; m_sincosf(ang, sa, ca);
                    Vec3 c{bx + ca * rad, y, bz + sa * rad};
                    // Ribbon normal pointing outward, width tilted slightly along spiral
                    Vec3 n{ca, 0.2f, sa};
                    float halfW = m_lerp(0.65f, 1.45f, t);
                    Vec3 tang{-sa * halfW * 0.45f, halfW * 0.9f, ca * halfW * 0.45f};
                    Vec3 col{0.90f, 0.96f, 1.0f};
                    mb.addV(c - tang, normalize(n), col, 3.0f, 0.0f, t);
                    mb.addV(c + tang, normalize(n), col, 3.0f, 1.0f, t);
                }
                for (int k = 0; k < SEGS; ++k) {
                    uint32_t a = start + k * 2;
                    mb.addQuad(a, a + 2, a + 3, a + 1);
                }
            }
        }
        lib.meshes[MESH_UPDRAFT] = mb.finalize(arena);
    }

    // Overgrown Mossy Ancient Relic with iconic ring crown (bild.png left foreground!)
    {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 1400, 3600);
        // Broad weathered ancient stone body
        mb.addSphere({0, 0.85f, 0}, 2.25f, 1.35f, 1.55f, 8, 12, {0.28f, 0.34f, 0.32f}, 2.0f, 0, 0.20f, 131u);
        // Curved shoulder & neck pedestal
        mb.addCapsule({-0.3f, 0.8f, 0}, {0.0f, 3.1f, 0}, 1.15f, 0.82f, 10, 5, {0.26f, 0.32f, 0.30f}, {0.34f, 0.40f, 0.36f}, 2.0f);
        // Iconic circular carved stone ring crown at top
        constexpr int RSEGS = 18;
        Vec3 rc{0.0f, 3.85f, 0.0f};
        for (int i = 0; i < RSEGS; ++i) {
            float a0 = static_cast<float>(i) / RSEGS * TWO_PI;
            float a1 = static_cast<float>(i + 1) / RSEGS * TWO_PI;
            Vec3 p0 = rc + Vec3{0.0f, m_sinf(a0) * 0.72f, m_cosf(a0) * 0.72f};
            Vec3 p1 = rc + Vec3{0.0f, m_sinf(a1) * 0.72f, m_cosf(a1) * 0.72f};
            mb.addCapsule(p0, p1, 0.28f, 0.28f, 6, 3, {0.32f, 0.38f, 0.36f}, {0.38f, 0.44f, 0.40f}, 2.0f);
        }
        // Subtle glowing ancient cyan seam + emerald moss drapes
        mb.addSphere({0.95f, 1.45f, 0.85f}, 0.82f, 0.52f, 0.72f, 6, 8, {0.18f, 0.44f, 0.16f}, 1.0f, 0.08f, 0.18f, 19u);
        mb.addSphere({-0.9f, 1.25f, -0.7f}, 0.90f, 0.58f, 0.76f, 6, 8, {0.16f, 0.40f, 0.15f}, 1.0f, 0.08f, 0.18f, 29u);
        mb.addSphere({0.0f, 4.55f, 0.0f}, 0.65f, 0.30f, 0.52f, 5, 8, {0.20f, 0.46f, 0.17f}, 1.0f, 0.10f, 0.15f, 37u);
        mb.computeSmoothNormals(0, 0);
        lib.meshes[MESH_ANCIENT_RELIC] = mb.finalize(arena);
    }

    // Lush Painterly Bush
    {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 1200, 3200);
        mb.addFoliageCloud({0, 0.55f, 0}, 1.08f, 0.72f, 0.98f, {0.10f, 0.29f, 0.11f}, {0.29f, 0.56f, 0.16f}, 0.35f, 211u);
        lib.meshes[MESH_BUSH] = mb.finalize(arena);
    }
}

void buildChestsAndKnight(MeshLibrary& lib, Arena& arena, Arena& scratch) {
    // Chest Base, Hinged Rounded Lid, Dirt Mound
    {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 360, 850);
        mb.addBox({0, 0.30f, 0}, {0.62f, 0.30f, 0.44f}, {0.46f, 0.27f, 0.13f}, 3.0f);
        mb.addBox({-0.46f, 0.30f, 0}, {0.06f, 0.32f, 0.46f}, {0.92f, 0.74f, 0.22f}, 4.0f);
        mb.addBox({ 0.46f, 0.30f, 0}, {0.06f, 0.32f, 0.46f}, {0.92f, 0.74f, 0.22f}, 4.0f);
        mb.addBox({0, 0.42f, 0.46f}, {0.11f, 0.12f, 0.05f}, {0.96f, 0.82f, 0.28f}, 4.0f);
        lib.meshes[MESH_CHEST_BASE] = mb.finalize(arena);
    }
    {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 360, 850);
        mb.addCapsule({-0.60f, 0.08f, 0.44f}, {0.60f, 0.08f, 0.44f}, 0.43f, 0.43f, 10, 4, {0.48f, 0.29f, 0.15f}, {0.48f, 0.29f, 0.15f}, 3.0f, 0, 0, 1.0f, 0.55f);
        mb.addBox({-0.46f, 0.16f, 0.44f}, {0.06f, 0.16f, 0.46f}, {0.92f, 0.74f, 0.22f}, 4.0f);
        mb.addBox({ 0.46f, 0.16f, 0.44f}, {0.06f, 0.16f, 0.46f}, {0.92f, 0.74f, 0.22f}, 4.0f);
        lib.meshes[MESH_CHEST_LID] = mb.finalize(arena);
    }
    {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 500, 1300);
        mb.addSphere({0, 0.05f, 0}, 1.08f, 0.40f, 0.98f, 8, 12, {0.39f, 0.28f, 0.17f}, 0.0f, 0.0f, 0.14f, 99u);
        mb.computeSmoothNormals(0, 0);
        lib.meshes[MESH_DIRT_MOUND] = mb.finalize(arena);
    }

    // Resculpted Zelda-proportioned Knight with smooth armor, flared tunic & flowing cape (NO backpack!)
    {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 1600, 4200);
        // Sculpted flared royal-blue tunic skirt + tapered waist
        Vec2 skirtProf[5] = { {0.31f, 0.48f}, {0.27f, 0.68f}, {0.21f, 0.80f}, {0.24f, 0.90f}, {0.28f, 1.08f} };
        mb.addLathe(skirtProf, 5, 14, {0,0,0}, {0.13f, 0.31f, 0.64f}, {0.19f, 0.40f, 0.76f}, 6.0f, 0.08f, 0.0f, 1.05f, 0.78f);

        // Smooth contoured silver steel cuirass
        Vec2 chestProf[5] = { {0.22f, 0.84f}, {0.28f, 1.02f}, {0.31f, 1.18f}, {0.25f, 1.32f}, {0.14f, 1.38f} };
        mb.addLathe(chestProf, 5, 14, {0,0,0}, {0.66f, 0.71f, 0.79f}, {0.84f, 0.88f, 0.94f}, 4.0f, 0.0f, 0.0f, 1.08f, 0.76f);

        // Gold belt trim, collar gorget & buckle
        Vec2 beltProf[3] = { {0.245f, 0.77f}, {0.258f, 0.81f}, {0.245f, 0.85f} };
        mb.addLathe(beltProf, 3, 14, {0,0,0}, {0.36f, 0.24f, 0.12f}, {0.42f, 0.28f, 0.14f}, 3.0f, 0.0f, 0.0f, 1.06f, 0.80f);
        Vec2 collarProf[3] = { {0.20f, 1.30f}, {0.23f, 1.34f}, {0.17f, 1.39f} };
        mb.addLathe(collarProf, 3, 14, {0,0,0}, {0.88f, 0.70f, 0.20f}, {0.98f, 0.84f, 0.34f}, 4.0f, 0.0f, 0.0f, 1.08f, 0.82f);
        mb.addSphere({0, 0.81f, 0.20f}, 0.075f, 0.065f, 0.045f, 5, 8, {0.96f, 0.80f, 0.28f}, 4.0f);

        // Smooth beveled shoulder pauldrons with gold rim ridges
        mb.addSphere({-0.32f, 1.24f, 0}, 0.17f, 0.14f, 0.19f, 7, 10, {0.80f, 0.84f, 0.90f}, 4.0f);
        mb.addSphere({ 0.32f, 1.24f, 0}, 0.17f, 0.14f, 0.19f, 7, 10, {0.80f, 0.84f, 0.90f}, 4.0f);
        mb.addSphere({-0.34f, 1.18f, 0}, 0.15f, 0.04f, 0.18f, 4, 8, {0.94f, 0.76f, 0.24f}, 4.0f);
        mb.addSphere({ 0.34f, 1.18f, 0}, 0.15f, 0.04f, 0.18f, 4, 8, {0.94f, 0.76f, 0.24f}, 4.0f);

        // Richly draped heraldic royal-blue cape with golden bottom hem & shadow folds!
        uint32_t capeStart = mb.verts.count;
        constexpr int ROWS = 7, COLS = 10;
        for (int r = 0; r <= ROWS; ++r) {
            float t = static_cast<float>(r) / ROWS;
            float y = m_lerp(1.31f, 0.30f, t);
            float z = -0.19f - t * 0.28f - m_sinf(t * PI) * 0.06f;
            float halfW = m_lerp(0.28f, 0.45f, t);
            float w = t * t * 0.82f;
            Vec3 cCol = (r == ROWS) ? Vec3{0.92f, 0.74f, 0.24f} : lerp({0.10f, 0.26f, 0.58f}, {0.20f, 0.42f, 0.78f}, t);
            for (int c = 0; c <= COLS; ++c) {
                float u = static_cast<float>(c) / COLS;
                float x = (u - 0.5f) * 2.0f * halfW;
                float fold = m_sinf(u * PI * 4.0f) * 0.036f * t;
                float curve = (1.0f - (u - 0.5f) * (u - 0.5f) * 4.0f) * -0.055f;
                Vec3 vCol = cCol * (0.86f + 0.14f * (m_sinf(u * PI * 4.0f) * 0.5f + 0.5f));
                mb.addV({x, y, z + fold + curve}, normalize({x * 0.5f + m_cosf(u * PI * 4.0f) * 0.22f, 0.16f, -1.0f}), vCol, r == ROWS ? 4.0f : 6.0f, w, m_lerp(0.95f, 0.72f, t));
            }
        }
        int stride = COLS + 1;
        for (int r = 0; r < ROWS; ++r) {
            for (int c = 0; c < COLS; ++c) {
                uint32_t i0 = capeStart + r * stride + c;
                uint32_t i1 = i0 + stride;
                mb.addQuad(i0, i1, i1 + 1, i0 + 1);
                mb.addQuad(i0, i0 + 1, i1 + 1, i1);
            }
        }
        lib.meshes[MESH_KNIGHT_TORSO] = mb.finalize(arena);
    }

    // Sculpted rounded Sallet/Armet Helmet + gold brow band + arching feather plume!
    {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 1100, 2800);
        Vec2 helmProf[6] = { {0.15f, -0.02f}, {0.20f, 0.06f}, {0.22f, 0.18f}, {0.20f, 0.30f}, {0.13f, 0.38f}, {0.01f, 0.41f} };
        mb.addLathe(helmProf, 6, 14, {0,0,0}, {0.72f, 0.76f, 0.84f}, {0.88f, 0.91f, 0.96f}, 4.0f, 0.0f, 0.0f, 0.95f, 1.08f);
        Vec2 browProf[3] = { {0.215f, 0.21f}, {0.228f, 0.23f}, {0.215f, 0.25f} };
        mb.addLathe(browProf, 3, 14, {0,0,0}, {0.90f, 0.72f, 0.22f}, {0.98f, 0.84f, 0.32f}, 4.0f, 0.0f, 0.0f, 0.96f, 1.09f);
        // Subtle dark visor slit
        mb.addSphere({0, 0.18f, 0.19f}, 0.14f, 0.032f, 0.05f, 4, 8, {0.10f, 0.13f, 0.18f}, 4.0f);
        // Curved sweeping crimson-gold feather plume arching behind helmet
        Vec3 p0{0, 0.37f,  0.04f};
        Vec3 p1{0, 0.48f, -0.08f};
        Vec3 p2{0, 0.44f, -0.26f};
        Vec3 p3{0, 0.28f, -0.40f};
        mb.addCapsule(p0, p1, 0.045f, 0.065f, 6, 4, {0.90f, 0.24f, 0.18f}, {0.94f, 0.30f, 0.20f}, 6.0f, 0.05f, 0.28f, 0.65f, 1.0f);
        mb.addCapsule(p1, p2, 0.065f, 0.055f, 6, 4, {0.94f, 0.30f, 0.20f}, {0.98f, 0.44f, 0.22f}, 6.0f, 0.28f, 0.58f, 0.60f, 1.0f);
        mb.addCapsule(p2, p3, 0.055f, 0.015f, 6, 4, {0.98f, 0.44f, 0.22f}, {1.00f, 0.68f, 0.28f}, 6.0f, 0.58f, 0.92f, 0.55f, 1.0f);
        lib.meshes[MESH_KNIGHT_HEAD] = mb.finalize(arena);
    }

    // Smooth tapered Knight Arm & Leg
    {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 420, 1000);
        mb.addCapsule({0, 0.0f, 0}, {0, -0.42f, 0}, 0.095f, 0.075f, 8, 5, {0.72f, 0.76f, 0.84f}, {0.62f, 0.66f, 0.74f}, 4.0f);
        mb.addSphere({0, -0.45f, 0}, 0.078f, 0.082f, 0.082f, 5, 8, {0.36f, 0.24f, 0.15f}, 3.0f);
        lib.meshes[MESH_KNIGHT_ARM] = mb.finalize(arena);
    }
    {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 420, 1000);
        mb.addCapsule({0, 0.0f, 0}, {0, -0.52f, 0}, 0.115f, 0.088f, 8, 5, {0.22f, 0.30f, 0.42f}, {0.34f, 0.23f, 0.14f}, 6.0f);
        mb.addCapsule({0, -0.56f, -0.02f}, {0, -0.56f, 0.14f}, 0.088f, 0.072f, 8, 4, {0.30f, 0.20f, 0.13f}, {0.26f, 0.17f, 0.11f}, 3.0f);
        lib.meshes[MESH_KNIGHT_LEG] = mb.finalize(arena);
    }

    // Tools: Sword, Axe, Empty Mug, Filled Mug
    {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 300, 700);
        mb.addCapsule({0, -0.14f, 0}, {0, 0.16f, 0}, 0.036f, 0.042f, 7, 3, {0.34f, 0.22f, 0.12f}, {0.38f, 0.25f, 0.14f}, 3.0f);
        mb.addSphere({0, -0.16f, 0}, 0.055f, 0.055f, 0.055f, 5, 8, {0.92f, 0.74f, 0.22f}, 4.0f);
        mb.addCapsule({-0.21f, 0.17f, 0}, {0.21f, 0.17f, 0}, 0.036f, 0.036f, 6, 3, {0.92f, 0.74f, 0.22f}, {0.92f, 0.74f, 0.22f}, 4.0f);
        mb.addCapsule({0, 0.18f, 0}, {0, 1.08f, 0}, 0.058f, 0.022f, 6, 4, {0.86f, 0.90f, 0.96f}, {0.96f, 0.99f, 1.0f}, 4.0f, 0, 0, 1.0f, 0.35f);
        lib.meshes[MESH_TOOL_SWORD] = mb.finalize(arena);
    }
    {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 260, 600);
        mb.addCapsule({0, -0.10f, 0}, {0, 0.88f, 0}, 0.042f, 0.036f, 7, 4, {0.42f, 0.27f, 0.15f}, {0.48f, 0.32f, 0.18f}, 3.0f);
        mb.addBox({0.14f, 0.72f, 0}, {0.20f, 0.14f, 0.035f}, {0.72f, 0.76f, 0.82f}, 4.0f);
        mb.addBox({0.32f, 0.72f, 0}, {0.03f, 0.18f, 0.02f}, {0.92f, 0.96f, 1.0f}, 4.0f);
        lib.meshes[MESH_TOOL_AXE] = mb.finalize(arena);
    }
    auto buildMug = [&](MeshId id, bool filled) {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 300, 700);
        Vec2 mProf[4] = { {0.13f, 0.0f}, {0.15f, 0.10f}, {0.14f, 0.22f}, {0.15f, 0.29f} };
        mb.addLathe(mProf, 4, 12, {0,0,0}, {0.56f, 0.37f, 0.21f}, {0.68f, 0.48f, 0.28f}, 3.0f);
        mb.addCapsule({0.14f, 0.08f, 0}, {0.19f, 0.14f, 0}, 0.032f, 0.032f, 6, 3, {0.52f, 0.34f, 0.19f}, {0.52f, 0.34f, 0.19f}, 3.0f);
        mb.addCapsule({0.19f, 0.14f, 0}, {0.14f, 0.22f, 0}, 0.032f, 0.032f, 6, 3, {0.52f, 0.34f, 0.19f}, {0.52f, 0.34f, 0.19f}, 3.0f);
        if (filled) {
            mb.addCylinder({0, 0.26f, 0}, 0.12f, 0.12f, 0.035f, 12, {0.16f, 0.72f, 0.94f}, {0.48f, 0.90f, 1.0f}, 5.0f, 0, 0, true);
        }
        lib.meshes[id] = mb.finalize(arena);
    };
    buildMug(MESH_TOOL_MUG_EMPTY, false);
    buildMug(MESH_TOOL_MUG_WATER, true);
}

void buildAnimalsAndNpcs(MeshLibrary& lib, Arena& arena, Arena& scratch) {
    // Richly sculpted Pinto/Painted Horse (echoing bild.png & bild_2.png!)
    {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 1800, 4400);
        mb.addCapsule({0, 1.24f, -0.62f}, {0, 1.30f, 0.56f}, 0.38f, 0.39f, 10, 6, {0.42f, 0.25f, 0.15f}, {0.46f, 0.28f, 0.16f}, 6.0f, 0, 0, 0.92f, 1.0f);
        // Sculpted cream-white pinto flank & rump markings
        mb.addSphere({0.26f, 1.30f, -0.45f}, 0.18f, 0.28f, 0.36f, 6, 8, {0.90f, 0.88f, 0.82f}, 6.0f);
        mb.addSphere({-0.25f, 1.28f, -0.35f}, 0.17f, 0.26f, 0.34f, 6, 8, {0.90f, 0.88f, 0.82f}, 6.0f);
        // Arched muscular neck
        mb.addCapsule({0, 1.34f, 0.56f}, {0, 1.98f, 0.94f}, 0.28f, 0.17f, 9, 5, {0.44f, 0.26f, 0.15f}, {0.42f, 0.24f, 0.14f}, 6.0f);
        // Sculpted horse head, muzzle & bridle straps
        mb.addCapsule({0, 2.02f, 0.92f}, {0, 1.88f, 1.44f}, 0.18f, 0.10f, 8, 5, {0.42f, 0.24f, 0.14f}, {0.30f, 0.18f, 0.11f}, 6.0f);
        mb.addCapsule({0, 1.94f, 1.18f}, {0, 1.89f, 1.34f}, 0.145f, 0.125f, 8, 3, {0.20f, 0.13f, 0.08f}, {0.20f, 0.13f, 0.08f}, 3.0f);
        mb.addCone({-0.09f, 2.13f, 0.88f}, 0.045f, 0.16f, 6, {0.42f, 0.24f, 0.14f}, {0.18f, 0.11f, 0.08f}, 6.0f, 0, 0);
        mb.addCone({ 0.09f, 2.13f, 0.88f}, 0.045f, 0.16f, 6, {0.42f, 0.24f, 0.14f}, {0.18f, 0.11f, 0.08f}, 6.0f, 0, 0);
        // Flowing cream mane & sweeping tail
        mb.addCapsule({0, 1.56f, 0.45f}, {0, 2.08f, 0.82f}, 0.075f, 0.065f, 6, 4, {0.88f, 0.84f, 0.74f}, {0.92f, 0.89f, 0.80f}, 6.0f, 0.12f, 0.28f);
        mb.addCapsule({0, 1.40f, -0.84f}, {0, 1.05f, -1.12f}, 0.095f, 0.115f, 7, 4, {0.88f, 0.84f, 0.74f}, {0.84f, 0.80f, 0.70f}, 6.0f, 0.08f, 0.36f);
        mb.addCapsule({0, 1.05f, -1.12f}, {0, 0.62f, -1.20f}, 0.115f, 0.04f, 7, 4, {0.84f, 0.80f, 0.70f}, {0.78f, 0.74f, 0.65f}, 6.0f, 0.36f, 0.72f);
        // Ornate royal saddle blanket + dark leather saddle
        mb.addSphere({0, 1.52f, -0.02f}, 0.43f, 0.14f, 0.38f, 5, 10, {0.14f, 0.30f, 0.56f}, 6.0f);
        mb.addSphere({0, 1.63f, -0.02f}, 0.34f, 0.08f, 0.26f, 5, 10, {0.26f, 0.16f, 0.10f}, 3.0f);
        lib.meshes[MESH_HORSE_BODY] = mb.finalize(arena);
    }
    {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 360, 900);
        mb.addCapsule({0, 0.0f, 0}, {0, -0.94f, 0}, 0.12f, 0.072f, 8, 5, {0.46f, 0.27f, 0.15f}, {0.32f, 0.19f, 0.11f}, 6.0f);
        mb.addCylinder({0, -1.04f, 0.02f}, 0.095f, 0.08f, 0.10f, 8, {0.16f, 0.12f, 0.10f}, {0.18f, 0.13f, 0.10f}, 6.0f, 0, 0, true, true);
        lib.meshes[MESH_HORSE_LEG] = mb.finalize(arena);
    }

    // Smooth sculpted Wolf
    {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 1100, 2800);
        mb.addCapsule({0, 0.84f, -0.46f}, {0, 0.88f, 0.42f}, 0.24f, 0.27f, 9, 5, {0.46f, 0.48f, 0.52f}, {0.54f, 0.56f, 0.60f}, 6.0f);
        mb.addSphere({0, 1.04f, 0.62f}, 0.21f, 0.19f, 0.24f, 7, 10, {0.52f, 0.54f, 0.58f}, 6.0f);
        mb.addCapsule({0, 0.99f, 0.78f}, {0, 0.95f, 1.06f}, 0.11f, 0.06f, 7, 4, {0.48f, 0.50f, 0.54f}, {0.22f, 0.24f, 0.28f}, 6.0f);
        mb.addCone({-0.12f, 1.18f, 0.58f}, 0.065f, 0.18f, 6, {0.42f, 0.44f, 0.48f}, {0.24f, 0.26f, 0.30f}, 6.0f, 0, 0);
        mb.addCone({ 0.12f, 1.18f, 0.58f}, 0.065f, 0.18f, 6, {0.42f, 0.44f, 0.48f}, {0.24f, 0.26f, 0.30f}, 6.0f, 0, 0);
        mb.addCapsule({0, 0.88f, -0.64f}, {0, 0.72f, -1.16f}, 0.08f, 0.12f, 7, 4, {0.42f, 0.44f, 0.48f}, {0.36f, 0.38f, 0.42f}, 6.0f, 0.1f, 0.45f);
        lib.meshes[MESH_WOLF_BODY] = mb.finalize(arena);
    }
    {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 260, 650);
        mb.addCapsule({0, 0, 0}, {0, -0.64f, 0}, 0.088f, 0.056f, 7, 4, {0.44f, 0.46f, 0.50f}, {0.34f, 0.36f, 0.40f}, 6.0f);
        lib.meshes[MESH_WOLF_LEG] = mb.finalize(arena);
    }

    // Smooth sculpted Bear
    {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 1100, 2800);
        mb.addCapsule({0, 1.12f, -0.58f}, {0, 1.22f, 0.50f}, 0.54f, 0.58f, 10, 6, {0.35f, 0.22f, 0.13f}, {0.40f, 0.26f, 0.16f}, 6.0f);
        mb.addSphere({0, 1.38f, 0.90f}, 0.37f, 0.34f, 0.38f, 7, 10, {0.36f, 0.23f, 0.14f}, 6.0f);
        mb.addCapsule({0, 1.30f, 1.08f}, {0, 1.25f, 1.38f}, 0.18f, 0.12f, 8, 4, {0.48f, 0.34f, 0.22f}, {0.26f, 0.18f, 0.12f}, 6.0f);
        mb.addSphere({-0.25f, 1.66f, 0.80f}, 0.11f, 0.11f, 0.09f, 5, 7, {0.30f, 0.19f, 0.12f}, 6.0f);
        mb.addSphere({ 0.25f, 1.66f, 0.80f}, 0.11f, 0.11f, 0.09f, 5, 7, {0.30f, 0.19f, 0.12f}, 6.0f);
        lib.meshes[MESH_BEAR_BODY] = mb.finalize(arena);
    }
    {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 260, 650);
        mb.addCapsule({0, 0, 0}, {0, -0.76f, 0}, 0.18f, 0.13f, 8, 4, {0.32f, 0.20f, 0.12f}, {0.26f, 0.16f, 0.10f}, 6.0f);
        lib.meshes[MESH_BEAR_LEG] = mb.finalize(arena);
    }

    // Smooth Frog
    {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 400, 950);
        mb.addSphere({0, 0.16f, 0}, 0.19f, 0.12f, 0.23f, 6, 9, {0.22f, 0.68f, 0.22f}, 6.0f);
        mb.addSphere({-0.11f, 0.27f, 0.14f}, 0.06f, 0.06f, 0.06f, 4, 7, {0.95f, 0.90f, 0.28f}, 5.0f);
        mb.addSphere({ 0.11f, 0.27f, 0.14f}, 0.06f, 0.06f, 0.06f, 4, 7, {0.95f, 0.90f, 0.28f}, 5.0f);
        mb.addCapsule({-0.16f, 0.10f, 0.02f}, {-0.23f, 0.08f, -0.18f}, 0.06f, 0.05f, 6, 3, {0.18f, 0.56f, 0.18f}, {0.16f, 0.48f, 0.16f}, 6.0f);
        mb.addCapsule({ 0.16f, 0.10f, 0.02f}, { 0.23f, 0.08f, -0.18f}, 0.06f, 0.05f, 6, 3, {0.18f, 0.56f, 0.18f}, {0.16f, 0.48f, 0.16f}, 6.0f);
        lib.meshes[MESH_FROG] = mb.finalize(arena);
    }

    // Butterfly (body + graceful scalloped double wings)
    {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 120, 260);
        mb.addCapsule({0, 0, -0.12f}, {0, 0, 0.12f}, 0.024f, 0.028f, 6, 3, {0.14f, 0.11f, 0.09f}, {0.14f, 0.11f, 0.09f}, 6.0f);
        lib.meshes[MESH_BUTTERFLY_BODY] = mb.finalize(arena);
    }
    auto buildWing = [&](MeshId id, float sign) {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 40, 80);
        // Forewing
        uint32_t a = mb.addV({0, 0, 0.02f}, {0, 1, 0}, {1.0f, 0.85f, 0.30f}, 5.0f);
        uint32_t b = mb.addV({sign * 0.24f, 0.02f, 0.18f}, {0, 1, 0}, {1.0f, 0.94f, 0.60f}, 5.0f);
        uint32_t c = mb.addV({sign * 0.30f, 0.03f, 0.02f}, {0, 1, 0}, {1.0f, 0.88f, 0.42f}, 5.0f);
        uint32_t d = mb.addV({sign * 0.14f, 0.01f,-0.04f}, {0, 1, 0}, {1.0f, 0.82f, 0.30f}, 5.0f);
        mb.addQuad(a, b, c, d);
        mb.addQuad(d, c, b, a);
        // Smaller rounded hindwing
        uint32_t e = mb.addV({0, 0, -0.02f}, {0, 1, 0}, {1.0f, 0.82f, 0.30f}, 5.0f);
        uint32_t f = mb.addV({sign * 0.20f, 0.01f, -0.06f}, {0, 1, 0}, {1.0f, 0.90f, 0.45f}, 5.0f);
        uint32_t g = mb.addV({sign * 0.14f, 0.0f, -0.20f}, {0, 1, 0}, {1.0f, 0.84f, 0.32f}, 5.0f);
        uint32_t h = mb.addV({0, 0, -0.14f}, {0, 1, 0}, {1.0f, 0.82f, 0.30f}, 5.0f);
        mb.addQuad(e, f, g, h);
        mb.addQuad(h, g, f, e);
        lib.meshes[id] = mb.finalize(arena);
    };
    buildWing(MESH_BUTTERFLY_WING_L, -1.0f);
    buildWing(MESH_BUTTERFLY_WING_R,  1.0f);

    // Friendly NPCs with smooth sculpted cloaks, hats & waving arms
    {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 850, 2200);
        Vec2 gProf[4] = { {0.28f, 0.0f}, {0.26f, 0.28f}, {0.21f, 0.54f}, {0.14f, 0.62f} };
        mb.addLathe(gProf, 4, 12, {0,0,0}, {0.16f, 0.40f, 0.66f}, {0.24f, 0.50f, 0.78f}, 6.0f);
        mb.addSphere({0, 0.72f, 0}, 0.19f, 0.19f, 0.19f, 6, 10, {0.92f, 0.74f, 0.60f}, 6.0f);
        mb.addCapsule({0, 0.66f, 0.14f}, {0, 0.38f, 0.18f}, 0.16f, 0.04f, 8, 4, {0.94f, 0.94f, 0.92f}, {0.96f, 0.96f, 0.94f}, 6.0f);
        Vec2 hatProf[5] = { {0.26f, 0.84f}, {0.21f, 0.98f}, {0.13f, 1.18f}, {0.06f, 1.38f}, {0.01f, 1.50f} };
        mb.addLathe(hatProf, 5, 12, {0,0,0}, {0.82f, 0.20f, 0.18f}, {0.94f, 0.30f, 0.24f}, 6.0f, 0.0f, 0.25f);
        lib.meshes[MESH_GNOME_BODY] = mb.finalize(arena);
    }
    {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 900, 2300);
        mb.addCapsule({-0.11f, 0.0f, 0}, {-0.11f, 0.68f, 0}, 0.085f, 0.105f, 8, 4, {0.26f, 0.20f, 0.15f}, {0.30f, 0.26f, 0.22f}, 6.0f);
        mb.addCapsule({ 0.11f, 0.0f, 0}, { 0.11f, 0.68f, 0}, 0.085f, 0.105f, 8, 4, {0.26f, 0.20f, 0.15f}, {0.30f, 0.26f, 0.22f}, 6.0f);
        Vec2 hProf[5] = { {0.28f, 0.56f}, {0.24f, 0.88f}, {0.26f, 1.16f}, {0.22f, 1.34f}, {0.12f, 1.40f} };
        mb.addLathe(hProf, 5, 12, {0,0,0}, {0.28f, 0.48f, 0.28f}, {0.38f, 0.60f, 0.34f}, 6.0f);
        mb.addSphere({0, 1.56f, 0}, 0.18f, 0.20f, 0.18f, 7, 10, {0.92f, 0.74f, 0.60f}, 6.0f);
        Vec2 brimProf[4] = { {0.32f, 1.70f}, {0.20f, 1.76f}, {0.16f, 1.90f}, {0.01f, 1.94f} };
        mb.addLathe(brimProf, 4, 12, {0,0,0}, {0.42f, 0.30f, 0.18f}, {0.50f, 0.38f, 0.22f}, 6.0f);
        lib.meshes[MESH_HUMAN_BODY] = mb.finalize(arena);
    }
    {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 950, 2400);
        mb.addCapsule({-0.38f, 0.0f, 0}, {-0.38f, 1.12f, 0}, 0.24f, 0.29f, 8, 4, {0.34f, 0.40f, 0.32f}, {0.38f, 0.45f, 0.35f}, 6.0f);
        mb.addCapsule({ 0.38f, 0.0f, 0}, { 0.38f, 1.12f, 0}, 0.24f, 0.29f, 8, 4, {0.34f, 0.40f, 0.32f}, {0.38f, 0.45f, 0.35f}, 6.0f);
        mb.addSphere({0, 1.72f, 0}, 0.88f, 0.82f, 0.66f, 8, 12, {0.40f, 0.50f, 0.36f}, 2.0f, 0.0f, 0.11f, 77u);
        mb.addSphere({0, 2.55f, 0.12f}, 0.46f, 0.44f, 0.44f, 7, 10, {0.46f, 0.55f, 0.40f}, 6.0f);
        mb.addSphere({0, 2.52f, 0.56f}, 0.14f, 0.13f, 0.19f, 5, 8, {0.50f, 0.56f, 0.42f}, 6.0f);
        lib.meshes[MESH_TROLL_BODY] = mb.finalize(arena);
    }
    {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 240, 600);
        mb.addCapsule({0, 0, 0}, {0, -0.44f, 0}, 0.09f, 0.072f, 8, 4, {0.86f, 0.70f, 0.56f}, {0.90f, 0.74f, 0.60f}, 6.0f);
        lib.meshes[MESH_NPC_ARM] = mb.finalize(arena);
    }
}

void buildGrassAndQuad(MeshLibrary& lib, Arena& arena, Arena& scratch) {
    // Gladiator-style natural meadow cluster:
    // 7 slender, gracefully arching 3-segment stalks + 1 delicate optional wildflower stem!
    {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 140, 280);

        Rng gr;
        gr.seed(44417u);

        auto addArchingBlade = [&](float ox, float oz, float angle, float h, float wBase, float curveOut) {
            float sa, ca; m_sincosf(angle, sa, ca);
            Vec3 r{ca, 0.0f, sa};
            Vec3 fwd{-sa, 0.0f, ca};
            Vec3 n = normalize({-sa * 0.45f, 0.85f, ca * 0.45f});

            // 3 segments curving smoothly outward like real Elysium / Gladiator tall grass!
            float t[4] = {0.0f, 0.34f, 0.69f, 1.0f};
            float w[4] = {wBase, wBase * 0.78f, wBase * 0.42f, 0.0f};
            Vec3 col[4] = {
                {0.06f, 0.19f, 0.05f}, // deep grounded painterly root AO
                {0.19f, 0.44f, 0.10f}, // lush mid blade
                {0.40f, 0.62f, 0.16f}, // sunlit olive-emerald upper blade
                {0.70f, 0.74f, 0.24f}, // sun-kissed golden-wheat tip!
            };

            uint32_t rowL[3], rowR[3];
            for (int k = 0; k < 3; ++k) {
                float u = t[k];
                float bend = u * u * curveOut;
                float py = u * h - u * u * curveOut * 0.18f;
                Vec3 center{ox + fwd.x * bend, py, oz + fwd.z * bend};
                float ao = m_lerp(0.32f, 1.04f, u);
                rowL[k] = mb.addV(center - r * w[k], n, col[k], 1.0f, u, ao);
                rowR[k] = mb.addV(center + r * w[k], n, col[k], 1.0f, u, ao);
            }
            float bendTip = curveOut;
            Vec3 tipPos{ox + fwd.x * bendTip, h - curveOut * 0.18f, oz + fwd.z * bendTip};
            uint32_t tip = mb.addV(tipPos, n, col[3], 1.0f, 1.0f, 1.12f);

            mb.addQuad(rowL[0], rowR[0], rowR[1], rowL[1]);
            mb.addQuad(rowL[1], rowR[1], rowR[2], rowL[2]);
            mb.addTri(rowL[2], rowR[2], tip);
        };

        // 7 naturally scattered slender blades radiating within a 0.42m patch
        for (int i = 0; i < 7; ++i) {
            float rad = gr.range(0.03f, 0.21f);
            float posA = i * (TWO_PI / 7.0f) + gr.range(-0.32f, 0.32f);
            float ox = m_cosf(posA) * rad;
            float oz = m_sinf(posA) * rad;
            float bladeAng = posA + gr.range(-0.55f, 0.55f);
            float h = gr.range(0.68f, 1.24f);
            float wb = gr.range(0.025f, 0.038f);
            float curve = gr.range(0.18f, 0.42f);
            addArchingBlade(ox, oz, bladeAng, h, wb, curve);
        }

        // 2 delicate offset wildflower blossom heads tagged matType=2.0 (hidden unless flower > 0.5!)
        auto addBlossom = [&](float fx, float fz, float fh, float rad) {
            Vec3 n{0, 1, 0};
            uint32_t fc = mb.addV({fx, fh, fz}, n, {1, 1, 1}, 2.0f, 0.96f, 1.08f);
            uint32_t ring[5];
            for (int p = 0; p < 5; ++p) {
                float a = p * (TWO_PI / 5.0f);
                ring[p] = mb.addV({fx + m_cosf(a) * rad, fh + 0.025f, fz + m_sinf(a) * rad}, n, {1, 1, 1}, 2.0f, 1.0f, 1.18f);
            }
            for (int p = 0; p < 5; ++p) mb.addTri(fc, ring[p], ring[(p + 1) % 5]);
        };
        addBlossom( 0.07f, -0.05f, 1.08f, 0.088f);
        addBlossom(-0.10f,  0.09f, 0.92f, 0.072f);

        lib.meshes[MESH_GRASS_TUFT] = mb.finalize(arena);
    }

    // Unit Quad for instanced particles
    {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 8, 12);
        uint32_t a = mb.addV({-0.5f, -0.5f, 0}, {0, 0, 1}, {1, 1, 1}, 0, 0, 0);
        uint32_t b = mb.addV({ 0.5f, -0.5f, 0}, {0, 0, 1}, {1, 1, 1}, 0, 1, 0);
        uint32_t c = mb.addV({ 0.5f,  0.5f, 0}, {0, 0, 1}, {1, 1, 1}, 0, 1, 1);
        uint32_t d = mb.addV({-0.5f,  0.5f, 0}, {0, 0, 1}, {1, 1, 1}, 0, 0, 1);
        mb.addQuad(a, b, c, d);
        lib.meshes[MESH_UNIT_QUAD] = mb.finalize(arena);
    }
}

} // namespace

void buildAllMeshes(MeshLibrary& lib, Arena& arena) {
    uint8_t* scratchBuf = arena.alloc<uint8_t>(2 * 1024 * 1024, 16);
    Arena scratch;
    scratch.init(scratchBuf, 2 * 1024 * 1024);

    for (int cz = 0; cz < CHUNK_GRID; ++cz) {
        for (int cx = 0; cx < CHUNK_GRID; ++cx) {
            buildTerrainChunk(lib, arena, scratch, cx, cz);
        }
    }
    buildWaterMeshes(lib, arena, scratch);
    buildRockMeshes(lib, arena, scratch);
    buildTreeMeshes(lib, arena, scratch);
    buildBuildingsAndProps(lib, arena, scratch);
    buildChestsAndKnight(lib, arena, scratch);
    buildAnimalsAndNpcs(lib, arena, scratch);
    buildGrassAndQuad(lib, arena, scratch);
}

} // namespace ra
