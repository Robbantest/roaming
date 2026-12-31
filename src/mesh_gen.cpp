#include "mesh_gen.hpp"

namespace ra {

namespace {

static uint32_t g_meshOverflowCount = 0;

struct MeshBuilder {
    DynArray<Vertex> verts;
    DynArray<uint32_t> indices;
    bool overflowed = false;

    void init(Arena& scratch, uint32_t maxV, uint32_t maxI) {
        if (maxV < 26000u) maxV = 26000u;
        if (maxI < 120000u) maxI = 120000u;
        verts.init(scratch, maxV);
        indices.init(scratch, maxI);
        overflowed = false;
    }

    uint32_t addV(const Vec3& p, const Vec3& n, const Vec3& c, float mat = 6.0f, float wind = 0.0f, float ao = 1.0f) {
        uint32_t id = verts.count;
        if (!verts.push({p.x, p.y, p.z, n.x, n.y, n.z, c.x, c.y, c.z, mat, wind, ao})) {
            overflowed = true;
            return id > 0 ? id - 1 : 0;
        }
        return id;
    }

    void addTri(uint32_t a, uint32_t b, uint32_t c) {
        if (!indices.push(a) || !indices.push(b) || !indices.push(c)) overflowed = true;
    }

    void addQuad(uint32_t a, uint32_t b, uint32_t c, uint32_t d) {
        addTri(a, b, c);
        addTri(a, c, d);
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

    void addTiltedBoxZ(const Vec3& center, const Vec3& half, float rotZ, const Vec3& col, float mat = 3.0f, float wind = 0.0f, float aoBottom = 0.84f, float aoTop = 1.0f) {
        Mat4 r = Mat4::rotateZ(rotZ);
        uint32_t start = verts.count;
        addBox({0,0,0}, half, col, mat, wind, aoBottom, aoTop);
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

    struct LoftRing {
        Vec3 center;
        float rx;
        float ryTop;
        float ryBot;
        Vec3 colTop;
        Vec3 colBot;
        float wind;
    };

    // Seamless watertight loft with asymmetric vertical ellipses, rounded end caps, and smooth area-weighted normals.
    // Right-handed frame {R, U, T} guarantees strictly outward CCW winding for all tubes, bodies, necks, tails & limbs.
    void addLoft(const LoftRing* rings, int ringCount, int segs, float mat = 6.0f,
                 float startCap = 0.14f, float endCap = 0.14f, bool paintCoat = false) {
        if (ringCount < 2 || segs < 4) return;
        uint32_t startVert = verts.count;
        uint32_t startIdx = indices.count;

        auto frameFor = [&](int r, Vec3& outR, Vec3& outU, Vec3& outT) {
            Vec3 t;
            if (r == 0) t = rings[1].center - rings[0].center;
            else if (r == ringCount - 1) t = rings[ringCount - 1].center - rings[ringCount - 2].center;
            else t = rings[r + 1].center - rings[r - 1].center;
            outT = t.lenSq() > 1e-6f ? normalize(t) : Vec3{0, 0, 1};
            Vec3 refX = m_fabsf(outT.x) < 0.90f ? Vec3{1, 0, 0} : Vec3{0, 0, 1};
            outR = normalize(refX - outT * dot(refX, outT));
            outU = normalize(cross(outT, outR)); // cross(R, U) == +T
        };

        auto emitRing = [&](const Vec3& center, const Vec3& R, const Vec3& U,
                            float rx, float ryTop, float ryBot,
                            const Vec3& colTop, const Vec3& colBot, float wind, float rNorm) {
            uint32_t base = verts.count;
            for (int s = 0; s < segs; ++s) {
                float a = static_cast<float>(s) / segs * TWO_PI;
                float sa, ca; m_sincosf(a, sa, ca);
                float ry = sa >= 0.0f ? ryTop : ryBot;
                Vec3 p = center + R * (ca * rx) + U * (sa * ry);
                float tV = sa * 0.5f + 0.5f;
                Vec3 col = lerp(colBot, colTop, tV);
                if (paintCoat) {
                    // Authentic Zelda: Breath of the Wild pinto/spotted cream patches across rump, flank & crest
                    float n1 = fbm2(p.z * 2.5f + 1.7f, p.y * 2.9f + m_fabsf(p.x) * 1.8f, 3);
                    float n2 = fbm2(p.z * 5.2f - 3.1f, p.x * 4.4f + p.y * 2.3f, 2);
                    col *= (0.91f + 0.18f * n1);
                    float sideMask = m_smoothstep(0.06f, 0.24f, m_fabsf(p.x));
                    float zoneRump = m_smoothstep(-0.98f, -0.58f, p.z) * (1.0f - m_smoothstep(-0.18f, 0.22f, p.z));
                    float zoneShoulder = m_smoothstep(0.18f, 0.42f, p.z) * (1.0f - m_smoothstep(0.62f, 0.85f, p.z)) * m_smoothstep(1.22f, 1.55f, p.y);
                    float patchRump = m_smoothstep(0.46f, 0.66f, n1 * 0.78f + n2 * 0.34f) * zoneRump * sideMask;
                    float patchSh = m_smoothstep(0.54f, 0.72f, n2 * 0.82f + n1 * 0.26f) * zoneShoulder * sideMask;
                    float patch = m_clampf(m_maxf(patchRump, patchSh * 0.85f), 0.0f, 1.0f);
                    col = lerp(col, Vec3{0.93f, 0.90f, 0.83f}, patch * 0.94f);
                }
                float ao = m_lerp(0.76f, 1.04f, tV) * m_lerp(0.92f, 1.0f, m_sinf(rNorm * PI));
                addV(p, normalize(R * ca + U * sa), col, mat, wind, ao);
            }
            return base;
        };

        Vec3 R0, U0, T0;
        frameFor(0, R0, U0, T0);
        Vec3 RL, UL, TL;
        frameFor(ringCount - 1, RL, UL, TL);

        // Start pole + rounded bevel ring
        uint32_t pStart = addV(rings[0].center - T0 * startCap, -T0, lerp(rings[0].colBot, rings[0].colTop, 0.5f), mat, rings[0].wind, 0.88f);
        uint32_t capStartRing = emitRing(rings[0].center - T0 * (startCap * 0.45f), R0, U0,
            rings[0].rx * 0.62f, rings[0].ryTop * 0.62f, rings[0].ryBot * 0.62f,
            rings[0].colTop, rings[0].colBot, rings[0].wind, 0.0f);

        uint32_t firstMain = verts.count;
        for (int r = 0; r < ringCount; ++r) {
            Vec3 R, U, T;
            frameFor(r, R, U, T);
            float rNorm = ringCount > 1 ? static_cast<float>(r) / (ringCount - 1) : 0.5f;
            emitRing(rings[r].center, R, U, rings[r].rx, rings[r].ryTop, rings[r].ryBot,
                rings[r].colTop, rings[r].colBot, rings[r].wind, rNorm);
        }

        // End rounded bevel ring + pole
        uint32_t capEndRing = emitRing(rings[ringCount - 1].center + TL * (endCap * 0.45f), RL, UL,
            rings[ringCount - 1].rx * 0.62f, rings[ringCount - 1].ryTop * 0.62f, rings[ringCount - 1].ryBot * 0.62f,
            rings[ringCount - 1].colTop, rings[ringCount - 1].colBot, rings[ringCount - 1].wind, 1.0f);
        uint32_t pEnd = addV(rings[ringCount - 1].center + TL * endCap, TL, lerp(rings[ringCount - 1].colBot, rings[ringCount - 1].colTop, 0.5f), mat, rings[ringCount - 1].wind, 0.90f);

        auto bridgeRings = [&](uint32_t rA, uint32_t rB) {
            for (int s = 0; s < segs; ++s) {
                int ns = (s + 1) % segs;
                addQuad(rA + s, rA + ns, rB + ns, rB + s);
            }
        };

        for (int s = 0; s < segs; ++s) {
            int ns = (s + 1) % segs;
            addTri(pStart, capStartRing + ns, capStartRing + s);
        }
        bridgeRings(capStartRing, firstMain);
        for (int r = 0; r < ringCount - 1; ++r) {
            bridgeRings(firstMain + r * segs, firstMain + (r + 1) * segs);
        }
        bridgeRings(firstMain + (ringCount - 1) * segs, capEndRing);
        for (int s = 0; s < segs; ++s) {
            int ns = (s + 1) % segs;
            addTri(pEnd, capEndRing + s, capEndRing + ns);
        }

        computeSmoothNormals(startVert, startIdx);
    }

    // Cleaved-plane natural craggy boulder builder: strictly outward watertight manifold with unpredictable organic asymmetry & flat base.
    void addCragRock(const Vec3& center, float rx, float ry, float rz, const Vec3& colBase, uint32_t seed, float flatTop = 0.0f, float matType = 2.0f, int stacks = 11, int slices = 15) {
        uint32_t startVert = verts.count;
        uint32_t startIdx = indices.count;
        Rng rr;
        rr.seed(seed * 7919u + 313u);

        constexpr int PLANE_COUNT = 10;
        Vec3 planeN[PLANE_COUNT];
        float planeD[PLANE_COUNT];
        for (int i = 0; i < PLANE_COUNT; ++i) {
            float theta = rr.range(0.0f, TWO_PI);
            float z = rr.range(-0.68f, 0.94f);
            float r = m_sqrtf(m_maxf(0.0f, 1.0f - z * z));
            planeN[i] = normalize({r * m_cosf(theta), z, r * m_sinf(theta)});
            planeD[i] = rr.range(0.54f, 0.86f);
        }
        float twist = rr.range(-0.32f, 0.32f);
        float leanX = rr.range(-0.18f, 0.18f);
        float leanZ = rr.range(-0.18f, 0.18f);

        for (int st = 0; st <= stacks; ++st) {
            float phi = static_cast<float>(st) / stacks * PI;
            float sp, cp; m_sincosf(phi, sp, cp);
            for (int sl = 0; sl <= slices; ++sl) {
                float theta = static_cast<float>(sl) / slices * TWO_PI;
                float st_, ct; m_sincosf(theta, st_, ct);
                Vec3 dir{sp * ct, cp, sp * st_};

                // Domain-warped organic direction for irregular, unpredictable lobe bulges
                float wx = (fbm2(dir.x * 2.1f + seed * 1.1f, dir.z * 2.1f + dir.y * 1.7f, 2) - 0.5f) * 0.36f;
                float wz = (fbm2(dir.z * 2.1f - seed * 0.9f, dir.x * 2.1f - dir.y * 1.5f, 2) - 0.5f) * 0.36f;
                Vec3 wDir = normalize({dir.x + wx, dir.y, dir.z + wz});

                // Multi-plane cleavage carving + horizontal sedimentary strata ridges
                float rad = 1.0f;
                for (int p = 0; p < PLANE_COUNT; ++p) {
                    float dp = dot(wDir, planeN[p]);
                    if (dp > planeD[p] * 0.70f) {
                        float cut = (dp - planeD[p] * 0.70f) / m_maxf(0.18f, 1.0f - planeD[p] * 0.70f);
                        rad -= cut * 0.20f;
                    }
                }
                float strata = m_sinf(dir.y * 8.0f + fbm2(wDir.x * 3.0f + seed, wDir.z * 3.0f, 2) * 3.2f) * 0.048f;
                float rough = (fbm2(wDir.x * 2.8f + seed * 1.3f, wDir.z * 2.8f + dir.y * 2.1f, 3) - 0.5f) * 0.24f;
                rad = m_clampf(rad + strata + rough, 0.58f, 1.22f);

                float pX = dir.x * rx * rad;
                float pY = dir.y * ry * rad;
                float pZ = dir.z * rz * rad;
                // Subtle asymmetric vertical twist & rock lean
                float twA = dir.y * twist;
                float ts, tc; m_sincosf(twA, ts, tc);
                float rxP = pX * tc - pZ * ts + dir.y * ry * leanX;
                float rzP = pX * ts + pZ * tc + dir.y * ry * leanZ;
                Vec3 p{rxP, pY, rzP};
                if (flatTop > 0.0f && p.y > ry * flatTop) {
                    p.y = m_lerp(p.y, ry * flatTop, 0.58f);
                }
                if (p.y < -ry * 0.36f) {
                    p.y = m_lerp(p.y, -ry * 0.36f, 0.62f);
                }
                Vec3 col = colBase * (0.82f + 0.32f * m_clampf(dir.y * 0.5f + 0.5f, 0.0f, 1.0f) + strata * 1.2f);
                float ao = m_lerp(0.60f, 1.06f, m_clampf(dir.y * 0.5f + 0.5f, 0.0f, 1.0f));
                addV(center + p, dir, col, matType, 0.0f, ao);
            }
        }
        int stride = slices + 1;
        for (int st = 0; st < stacks; ++st) {
            for (int sl = 0; sl < slices; ++sl) {
                uint32_t a = startVert + st * stride + sl;
                uint32_t b = a + stride;
                addQuad(a, a + 1, b + 1, b);
            }
        }
        computeSmoothNormals(startVert, startIdx);
    }

    // Right-handed oriented box (det = +1 guaranteed) for rune strokes, Viking knee braces & cross-spokes
    void addOrientedBox(const Vec3& center, const Vec3& half, const Vec3& ax, const Vec3& ay, const Vec3& az,
                        const Vec3& col, float mat = 5.0f, float aoBottom = 0.86f, float aoTop = 1.0f) {
        Vec3 xA = normalize(ax);
        Vec3 zA = cross(xA, ay);
        if (zA.lenSq() < 1e-6f) zA = az;
        zA = normalize(zA);
        Vec3 yA = normalize(cross(zA, xA));
        uint32_t start = verts.count;
        addBox({0, 0, 0}, half, col, mat, 0.0f, aoBottom, aoTop);
        for (uint32_t i = start; i < verts.count; ++i) {
            Vertex& v = verts[i];
            Vec3 np = center + xA * v.px + yA * v.py + zA * v.pz;
            Vec3 nn = normalize(xA * v.nx + yA * v.ny + zA * v.nz);
            v.px = np.x; v.py = np.y; v.pz = np.z;
            v.nx = nn.x; v.ny = nn.y; v.nz = nn.z;
        }
    }

    // Raised glowing rune bar carved along face plane (right, up) protruding outward along normal
    void addRuneBar(const Vec3& origin, const Vec3& right, const Vec3& up, const Vec3& normal,
                    float x0, float y0, float x1, float y1, float thick, float depth, const Vec3& col, float mat = 5.0f) {
        Vec3 p0 = origin + right * x0 + up * y0;
        Vec3 p1 = origin + right * x1 + up * y1;
        Vec3 d = p1 - p0;
        float len = d.len();
        if (len < 1e-4f) return;
        Vec3 dir = d * (1.0f / len);
        Vec3 side = normalize(cross(normal, dir));
        addOrientedBox((p0 + p1) * 0.5f + normal * (depth * 0.5f),
                       {len * 0.5f + thick * 0.22f, thick * 0.5f, depth * 0.5f},
                       dir, side, normal, col, mat, 0.95f, 1.0f);
    }

    // Valheim Elder Futhark carved crimson-red glowing runes (0=Algiz,1=Tiwaz,2=Othala,3=Ansuz,4=Sowilo,5=Fehu,6=Bindrune)
    void addElderFutharkRune(const Vec3& center, const Vec3& right, const Vec3& up, const Vec3& normal,
                             float scale, int glyph, const Vec3& col, float mat = 5.0f) {
        float th = 0.088f * scale;
        float dp = 0.042f;
        auto bar = [&](float x0, float y0, float x1, float y1) {
            addRuneBar(center, right, up, normal, x0 * scale, y0 * scale, x1 * scale, y1 * scale, th, dp, col, mat);
        };
        switch (glyph % 7) {
            case 0: // Algiz (ᛉ)
                bar(0.0f, -0.52f, 0.0f, 0.52f);
                bar(0.0f, 0.08f, -0.34f, 0.44f);
                bar(0.0f, 0.08f,  0.34f, 0.44f);
                break;
            case 1: // Tiwaz (ᛏ)
                bar(0.0f, -0.52f, 0.0f, 0.52f);
                bar(0.0f, 0.50f, -0.34f, 0.16f);
                bar(0.0f, 0.50f,  0.34f, 0.16f);
                break;
            case 2: // Othala (ᛟ)
                bar(0.0f, 0.52f, -0.32f, 0.14f);
                bar(0.0f, 0.52f,  0.32f, 0.14f);
                bar(-0.32f, 0.14f, 0.30f, -0.48f);
                bar( 0.32f, 0.14f,-0.30f, -0.48f);
                break;
            case 3: // Ansuz (ᚨ)
                bar(-0.22f, -0.52f, -0.22f, 0.52f);
                bar(-0.22f, 0.48f, 0.28f, 0.18f);
                bar(-0.22f, 0.10f, 0.28f, -0.20f);
                break;
            case 4: // Sowilo (ᛊ)
                bar(0.24f, 0.50f, -0.22f, 0.06f);
                bar(-0.22f, 0.06f, 0.24f, -0.06f);
                bar(0.24f, -0.06f, -0.24f, -0.50f);
                break;
            case 5: // Fehu (ᚠ)
                bar(-0.22f, -0.52f, -0.22f, 0.52f);
                bar(-0.22f, 0.44f, 0.30f, 0.14f);
                bar(-0.22f, 0.06f, 0.26f, -0.18f);
                break;
            default: // Bindrune diamond + stave (keystone emblem!)
                bar(0.0f, -0.60f, 0.0f, 0.60f);
                bar(0.0f, 0.48f, -0.38f, 0.0f);
                bar(-0.38f, 0.0f, 0.0f, -0.48f);
                bar(0.0f, -0.48f, 0.38f, 0.0f);
                bar(0.38f, 0.0f, 0.0f, 0.48f);
                bar(-0.24f, 0.24f, 0.24f, -0.24f);
                bar(-0.24f, -0.24f, 0.24f, 0.24f);
                break;
        }
    }

    MeshData finalize(Arena& arena) {
        if (overflowed) ++g_meshOverflowCount;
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

static void fillTerrainChunkVerts(MeshData& mesh, int cx, int cz, uint32_t realm, const WorldData* world = nullptr) {
    constexpr int N = 56;
    float x0 = -WORLD_HALF + cx * CHUNK_SIZE;
    float z0 = -WORLD_HALF + cz * CHUNK_SIZE;
    float x1 = x0 + CHUNK_SIZE;
    float z1 = z0 + CHUNK_SIZE;
    float step = CHUNK_SIZE / N;
    Vec3 sunD = normalize({-0.66f, 0.35f, 0.62f});
    const float shDists[5] = {10.0f, 24.0f, 48.0f, 90.0f, 150.0f};

    // Gather chunk-local trees & solid buildings so distant silhouettes cast grounded soft shadows on hills!
    struct ShadowCaster { float x, z, r, h, str; };
    ShadowCaster casters[220];
    int casterCount = 0;
    if (world) {
        for (uint32_t i = 0; i < world->treeCount && casterCount < 220; ++i) {
            const Tree& t = world->trees[i];
            if (t.state == 2) continue;
            if (t.pos.x < x0 - 26.0f || t.pos.x > x1 + 26.0f || t.pos.z < z0 - 26.0f || t.pos.z > z1 + 26.0f) continue;
            float r = (t.kind == TREE_HERO_OAK ? 4.8f : (t.kind == TREE_ANCIENT_PINE ? 3.2f : (t.kind == TREE_OAK ? 3.0f : 2.3f))) * t.scale;
            float h = (t.kind == TREE_HERO_OAK ? 10.5f : (t.kind == TREE_ANCIENT_PINE ? 11.0f : 6.8f)) * t.scale;
            casters[casterCount++] = {t.pos.x, t.pos.z, r, h, 0.44f};
        }
        for (uint32_t i = 0; i < world->buildingCount && casterCount < 220; ++i) {
            const Building& b = world->buildings[i];
            if (b.kind == BLD_BUSH || b.kind == BLD_FISHING_DOCK || b.kind == BLD_BRIDGE_WOOD || b.kind == BLD_BRIDGE_STONE
                || b.kind == BLD_CAVE_TUNNEL || b.kind == BLD_FENCE || b.kind == BLD_LANTERN_POST || b.kind == BLD_CHOPPING_BLOCK) continue;
            if (b.pos.x < x0 - 24.0f || b.pos.x > x1 + 24.0f || b.pos.z < z0 - 24.0f || b.pos.z > z1 + 24.0f) continue;
            float r = m_maxf(2.0f, b.collRadius * 1.15f);
            float h = 5.4f * b.scale;
            casters[casterCount++] = {b.pos.x, b.pos.z, r, h, 0.48f};
        }
    }

    Vec3 mn{1e9f, 1e9f, 1e9f}, mx{-1e9f, -1e9f, -1e9f};
    uint32_t cursor = 0;

    for (int iz = 0; iz <= N; ++iz) {
        float z = z0 + iz * step;
        for (int ix = 0; ix <= N; ++ix) {
            float x = x0 + ix * step;
            float y = terrainHeight(x, z);
            Vec3 n = terrainNormal(x, z);
            BiomeSample bs = sampleBiome(x, z);
            float tm = trailMask(x, z);

            // Long-range directional mountain/hillside cast shadows baked cleanly into vertex AO!
            float maxOcc = 0.0f;
            for (int k = 0; k < 5; ++k) {
                float d = shDists[k];
                float shH = terrainHeight(x + sunD.x * d, z + sunD.z * d);
                float rayH = y + sunD.y * d;
                float diff = shH - rayH;
                if (diff > 0.6f) {
                    maxOcc = m_maxf(maxOcc, m_clampf((diff - 0.6f) / (6.0f + d * 0.14f), 0.0f, 1.0f));
                }
            }
            // Soft directional tree & cottage cast shadow footprint (keeps far trees visually grounded!)
            float castOcc = 0.0f;
            for (int c = 0; c < casterCount; ++c) {
                const ShadowCaster& sc = casters[c];
                // Offset shadow down-sun (away from sunD.xz) by ~0.55x caster height
                float sx = sc.x - sunD.x * (sc.h * 0.85f);
                float sz = sc.z - sunD.z * (sc.h * 0.85f);
                float dx = x - sx, dz = z - sz;
                float rr = sc.r * 1.45f;
                float d2 = dx * dx + dz * dz;
                if (d2 < rr * rr) {
                    float fall = 1.0f - m_smoothstep(sc.r * 0.35f, rr, m_sqrtf(d2));
                    castOcc = m_maxf(castOcc, fall * sc.str);
                } else {
                    // Direct base contact AO under canopy/cottage
                    float bx = x - sc.x, bz = z - sc.z;
                    float br = sc.r * 1.05f;
                    float bd2 = bx * bx + bz * bz;
                    if (bd2 < br * br) {
                        float bFall = 1.0f - m_smoothstep(sc.r * 0.25f, br, m_sqrtf(bd2));
                        castOcc = m_maxf(castOcc, bFall * (sc.str * 0.68f));
                    }
                }
            }

            Vec3 col{};
            float mat = 0.0f;
            if (realm == 1u) {
                // Glöddalen: dramatic east->west gradient from GOLDEN-YELLOW -> CRIMSON-RED -> WINE-RED/BURGUNDY!
                float band = realm1ColorBand(x, z);
                float tY = m_clampf(band * 2.0f, 0.0f, 1.0f);         // 0..1 across yellow -> red
                float tW = m_clampf((band - 0.5f) * 2.0f, 0.0f, 1.0f);// 0..1 across red -> wine-red
                float fNoise = fbm2(x * 0.025f, z * 0.025f, 3);

                Vec3 mY = lerp({0.88f, 0.72f, 0.18f}, {0.95f, 0.80f, 0.24f}, fNoise);
                Vec3 mR = lerp({0.76f, 0.22f, 0.12f}, {0.84f, 0.30f, 0.14f}, fNoise);
                Vec3 mW = lerp({0.38f, 0.07f, 0.14f}, {0.50f, 0.10f, 0.19f}, fNoise);
                Vec3 meadowCol = lerp(lerp(mY, mR, tY), mW, tW);

                Vec3 forestCol = lerp(lerp({0.68f, 0.48f, 0.12f}, {0.54f, 0.13f, 0.09f}, tY), {0.26f, 0.05f, 0.11f}, tW);
                Vec3 marshCol  = lerp(lerp({0.72f, 0.52f, 0.16f}, {0.58f, 0.18f, 0.11f}, tY), {0.30f, 0.08f, 0.13f}, tW);
                Vec3 sandCol   = lerp(lerp({0.88f, 0.70f, 0.28f}, {0.74f, 0.36f, 0.20f}, tY), {0.48f, 0.16f, 0.20f}, tW);
                Vec3 rockBase  = lerp(lerp({0.84f, 0.62f, 0.24f}, {0.68f, 0.20f, 0.14f}, tY), {0.36f, 0.08f, 0.16f}, tW);
                Vec3 rockCol   = lerp(rockBase * 0.78f, rockBase * 1.12f, fbm2(x * 0.032f, z * 0.032f, 3));
                Vec3 snowCol{0.92f, 0.95f, 0.99f};
                Vec3 iceCol{0.46f, 0.78f, 0.97f};
                Vec3 basaltCol = lerp({0.12f, 0.10f, 0.11f}, {0.26f, 0.17f, 0.14f}, fbm2(x * 0.045f, z * 0.045f, 3));

                col = meadowCol;
                col = lerp(col, forestCol, bs.forest * 0.72f);
                col = lerp(col, marshCol, bs.marsh * 0.58f);
                col = lerp(col, sandCol, bs.sand * 0.85f);
                Vec3 ochreTurf = lerp(lerp({0.82f, 0.62f, 0.22f}, {0.64f, 0.24f, 0.12f}, tY), {0.34f, 0.09f, 0.15f}, tW);
                float turfBand = m_smoothstep(0.10f, 0.45f, bs.rock) * (1.0f - m_smoothstep(0.48f, 0.86f, bs.rock));
                col = lerp(col, ochreTurf, turfBand * 0.65f);
                col = lerp(col, rockCol, m_smoothstep(0.25f, 0.86f, bs.rock));
                col = lerp(col, snowCol, bs.snow);
                col = lerp(col, iceCol, bs.ice * 0.88f);
                col = lerp(col, basaltCol, bs.volcano);
                Vec3 trailR1 = lerp(lerp({0.90f, 0.76f, 0.36f}, {0.72f, 0.42f, 0.24f}, tY), {0.48f, 0.22f, 0.24f}, tW);
                col = lerp(col, trailR1, tm * (1.0f - m_maxf(bs.rock * 0.5f, bs.snow * 0.75f)));
            } else {
                // Gröna dalen: richer darker emerald hills harmonizing seamlessly with nearby grass blades!
                Vec3 meadowCol = lerp({0.095f, 0.255f, 0.068f}, {0.185f, 0.375f, 0.095f}, fbm2(x * 0.025f, z * 0.025f, 3));
                Vec3 forestCol{0.07f, 0.19f, 0.08f};
                Vec3 marshCol{0.10f, 0.24f, 0.11f};
                Vec3 sandCol{0.52f, 0.44f, 0.30f};
                Vec3 alpineTurf{0.18f, 0.30f, 0.13f};
                Vec3 rockCol = lerp({0.24f, 0.33f, 0.42f}, {0.50f, 0.42f, 0.36f}, fbm2(x * 0.032f, z * 0.032f, 3));
                Vec3 snowCol{0.92f, 0.95f, 0.99f};
                Vec3 iceCol{0.46f, 0.78f, 0.97f};
                Vec3 basaltCol = lerp({0.12f, 0.10f, 0.11f}, {0.26f, 0.17f, 0.14f}, fbm2(x * 0.045f, z * 0.045f, 3));

                col = meadowCol;
                col = lerp(col, forestCol, bs.forest * 0.72f);
                col = lerp(col, marshCol, bs.marsh * 0.65f);
                col = lerp(col, sandCol, bs.sand * 0.85f);
                float turfBand = m_smoothstep(0.12f, 0.48f, bs.rock) * (1.0f - m_smoothstep(0.50f, 0.85f, bs.rock));
                col = lerp(col, alpineTurf, turfBand * 0.72f);
                col = lerp(col, rockCol, m_smoothstep(0.28f, 0.88f, bs.rock));
                col = lerp(col, snowCol, bs.snow);
                col = lerp(col, iceCol, bs.ice * 0.88f);
                col = lerp(col, basaltCol, bs.volcano);
                Vec3 trailCol = lerp({0.54f, 0.44f, 0.29f}, {0.40f, 0.41f, 0.44f}, m_smoothstep(26.0f, 48.0f, y));
                col = lerp(col, trailCol, tm * (1.0f - m_maxf(bs.rock * 0.62f, bs.snow * 0.78f)));
            }

            if (bs.volcano > 0.25f) {
                mat = 8.0f;
                float dxV = x - twinPeakVolcanoCenterX();
                float dzV = z + 52.0f;
                float dv = m_sqrtf(dxV * dxV + dzV * dzV);
                float lavaPool = 1.0f - m_smoothstep(5.5f, 11.8f, dv);
                float ang = m_atan2f(dzV, dxV);
                if (realm == 1u) ang = m_atan2f(dzV, -dxV); // mirror flows into Glöddalen valley
                float flowMask = m_smoothstep(8.0f, 16.0f, dv) * (1.0f - m_smoothstep(34.0f, 46.0f, dv));
                float wobble = m_sinf(dv * 0.28f) * 0.16f;
                float s1 = 1.0f - m_smoothstep(0.06f, 0.17f, m_fabsf(ang - (0.22f + wobble)));
                float s2 = 1.0f - m_smoothstep(0.05f, 0.15f, m_fabsf(ang - (-0.32f - wobble)));
                float s3 = 1.0f - m_smoothstep(0.05f, 0.14f, m_fabsf(ang - (0.76f + wobble * 0.8f)));
                float lava = m_maxf(lavaPool, m_maxf(s1, m_maxf(s2, s3)) * flowMask);
                if (lava > 0.35f) {
                    col = lerp({0.98f, 0.32f, 0.04f}, {1.0f, 0.68f, 0.14f}, m_clampf((lava - 0.35f) * 1.6f, 0.0f, 1.0f));
                    mat = 5.0f;
                }
            } else if (bs.snow > 0.45f || bs.ice > 0.30f) {
                mat = 7.0f;
            } else {
                mat = 9.0f + m_clampf(bs.rock, 0.0f, 1.0f);
            }

            // Encode genuine underwater depth (<0) vs dry shore wetness/pebble/glitter proximity (>0) in vertex windWeight!
            float waterInfo = 0.0f;
            bool hasW = false;
            float wl = waterLevelAt(x, z, hasW);
            if (hasW && y < wl - 0.03f) {
                waterInfo = -m_clampf(wl - y, 0.05f, 4.0f);
            } else {
                float wetness = 0.0f;
                float rwy = 0.0f, bDist = 100.0f;
                if (isInRiver(x, z, rwy, bDist) || bDist < 5.5f) {
                    if (bDist > -0.5f && bDist < 5.5f && y >= rwy - 0.03f && y - rwy < 1.35f) {
                        wetness = m_maxf(wetness, (1.0f - m_smoothstep(0.0f, 5.5f, m_maxf(0.0f, bDist))) * (1.0f - m_smoothstep(0.0f, 0.85f, y - rwy)));
                    }
                }
                float dMarsh = m_sqrtf((x + 132.0f) * (x + 132.0f) + (z - 122.0f) * (z - 122.0f));
                if (dMarsh > 18.0f && dMarsh < 29.0f && y >= 5.22f && y < 6.45f) {
                    wetness = m_maxf(wetness, (1.0f - m_smoothstep(20.0f, 29.0f, dMarsh)) * (1.0f - m_smoothstep(5.22f, 6.10f, y)));
                }
                float dLag = m_sqrtf((x + 178.0f) * (x + 178.0f) + (z + 158.0f) * (z + 158.0f));
                if (dLag > 18.0f && dLag < 30.0f && y >= 10.57f && y < 11.85f) {
                    wetness = m_maxf(wetness, (1.0f - m_smoothstep(20.5f, 30.0f, dLag)) * (1.0f - m_smoothstep(10.57f, 11.45f, y)));
                }
                float dSp = m_sqrtf((x + 205.0f) * (x + 205.0f) + (z + 185.0f) * (z + 185.0f));
                if (dSp > 8.0f && dSp < 15.5f && y >= 36.15f && y < 37.5f) {
                    wetness = m_maxf(wetness, (1.0f - m_smoothstep(9.5f, 15.5f, dSp)) * (1.0f - m_smoothstep(36.15f, 37.05f, y)));
                }
                for (int e = 0; e < 2; ++e) {
                    float lx, lz, rx, rz, lwy;
                    getRiverTerminalLake(realm, e, lx, lz, rx, rz, lwy);
                    float nd = evalTerminalLakeNormDist(x, z, lx, lz, rx, rz);
                    if (nd > 0.96f && nd < 1.24f && y >= lwy - 0.03f && y < lwy + 1.25f) {
                        wetness = m_maxf(wetness, (1.0f - m_smoothstep(1.0f, 1.24f, nd)) * (1.0f - m_smoothstep(lwy, lwy + 0.85f, y)));
                    }
                }
                waterInfo = m_clampf(wetness, 0.0f, 1.0f);
            }

            float baseAo = m_clampf(0.84f + n.y * 0.20f - bs.waterDepth * 0.12f - tm * 0.06f, 0.55f, 1.05f);
            float ao = m_clampf(baseAo * (1.0f - maxOcc * 0.56f) * (1.0f - castOcc), 0.36f, 1.05f);
            mesh.verts[cursor++] = {x, y, z, n.x, n.y, n.z, col.x, col.y, col.z, mat, waterInfo, ao};

            mn.x = m_minf(mn.x, x); mn.y = m_minf(mn.y, y); mn.z = m_minf(mn.z, z);
            mx.x = m_maxf(mx.x, x); mx.y = m_maxf(mx.y, y); mx.z = m_maxf(mx.z, z);
        }
    }
    mesh.boundCenter = (mn + mx) * 0.5f;
    mesh.boundRadius = (mx - mn).len() * 0.5f;
}

void buildTerrainChunk(MeshLibrary& lib, Arena& arena, Arena& scratch, int cx, int cz, const WorldData* world) {
    constexpr int N = 56;
    MeshBuilder mb;
    scratch.reset();
    mb.init(scratch, (N + 1) * (N + 1) + 10, N * N * 6 + 10);

    for (int i = 0; i < (N + 1) * (N + 1); ++i) mb.addV({0, 0, 0}, {0, 1, 0}, {1, 1, 1}, 0.0f, 0.0f, 1.0f);
    int stride = N + 1;
    for (int iz = 0; iz < N; ++iz) {
        for (int ix = 0; ix < N; ++ix) {
            uint32_t a = iz * stride + ix;
            uint32_t b = a + stride;
            mb.addQuad(a, b, b + 1, a + 1);
        }
    }
    MeshData md = mb.finalize(arena);
    fillTerrainChunkVerts(md, cx, cz, getActiveRealm(), world);
    lib.meshes[MESH_TERRAIN_START + cz * CHUNK_GRID + cx] = md;
}

static void fillWaterAndUpdraftVerts(MeshLibrary& lib, uint32_t realm) {
    Vec3 fallCol  = (realm == 1u) ? Vec3{0.92f, 0.78f, 0.52f} : Vec3{0.58f, 0.86f, 0.96f};
    Vec3 updCol   = (realm == 1u) ? Vec3{1.0f, 0.82f, 0.46f}  : Vec3{0.90f, 0.96f, 1.0f};
    const Vec3 calmFlow{0.5f, 0.5f, 0.18f};

    // River ribbon (mesh 64) — extended into both terminal lakes + smooth continuous rapids transition!
    {
        MeshData& m = lib.meshes[MESH_WATER_RIVER];
        constexpr int COLS = 8;
        constexpr int SEGS = 140;
        if (m.verts && m.vertCount == (SEGS + 1) * (COLS + 1)) {
            float zStart = -275.0f, zEnd = 245.0f;
            for (int i = 0; i <= SEGS; ++i) {
                float t = static_cast<float>(i) / SEGS;
                float z = m_lerp(zStart, zEnd, t);
                float cx = riverCenterX(z);
                float dcx = riverCenterX(z + 1.0f) - riverCenterX(z - 1.0f);
                float fl = m_sqrtf(dcx * dcx + 4.0f);
                float fx = dcx / fl, fz = 2.0f / fl;
                float hw = riverHalfWidth(z) + 0.55f;
                float y = riverWaterHeight(z);
                // Smooth bell-curve rapids (ZERO abrupt bright white block edges!)
                float rapid = m_smoothstep(34.0f, 56.0f, z) * (1.0f - m_smoothstep(86.0f, 110.0f, z)) * 0.92f;
                for (int c = 0; c <= COLS; ++c) {
                    float u = static_cast<float>(c) / COLS;
                    float x = m_lerp(cx - hw, cx + hw, u);
                    float flowSpd = (0.45f + 0.55f * m_sinf(u * PI)) * m_lerp(0.55f, 1.0f, rapid);
                    m.verts[i * (COLS + 1) + c] = {x, y, z, 0, 1, 0, fx * 0.5f + 0.5f, fz * 0.5f + 0.5f, flowSpd, rapid, u, t};
                }
            }
        }
    }
    auto tintMeshCol = [&](MeshId id, const Vec3& c) {
        MeshData& m = lib.meshes[id];
        if (!m.verts) return;
        for (uint32_t i = 0; i < m.vertCount; ++i) {
            m.verts[i].r = c.x; m.verts[i].g = c.y; m.verts[i].b = c.z;
        }
    };
    tintMeshCol(MESH_WATER_MARSH, calmFlow);
    tintMeshCol(MESH_WATER_LAGOON, calmFlow);
    // Dynamic organic shoreline vertex fill for North & South Terminal River Lakes (mesh 166)
    {
        MeshData& m = lib.meshes[MESH_WATER_LAKES];
        constexpr int RINGS = 6;
        constexpr int SEGS = 36;
        constexpr int PER_LAKE = 1 + RINGS * (SEGS + 1);
        if (m.verts && m.vertCount == 2u * PER_LAKE) {
            for (int e = 0; e < 2; ++e) {
                float lx, lz, rx, rz, lwy;
                getRiverTerminalLake(realm, e, lx, lz, rx, rz, lwy);
                uint32_t cur = static_cast<uint32_t>(e * PER_LAKE);
                m.verts[cur++] = {lx, lwy, lz, 0, 1, 0, calmFlow.x, calmFlow.y, calmFlow.z, 0.0f, 0.5f, 0.5f};
                for (int r = 1; r <= RINGS; ++r) {
                    float frac = static_cast<float>(r) / RINGS;
                    for (int i = 0; i <= SEGS; ++i) {
                        float a = static_cast<float>(i) / SEGS * TWO_PI;
                        float sa, ca; m_sincosf(a, sa, ca);
                        float wob = 1.0f + 0.12f * m_sinf(3.0f * a + 0.6f) + 0.07f * m_cosf(5.0f * a - 0.9f);
                        float ex = rx * wob * 1.06f;
                        float ez = rz * wob * 1.06f;
                        m.verts[cur++] = {lx + ca * ex * frac, lwy, lz + sa * ez * frac,
                                          0, 1, 0, calmFlow.x, calmFlow.y, calmFlow.z,
                                          0.0f, ca * 0.5f * frac + 0.5f, sa * 0.5f * frac + 0.5f};
                    }
                }
            }
        }
    }
    // Calm pool & spillway get flow-map vector; waterfall cascade (mat >= 1.5) keeps foam/tint color!
    {
        MeshData& m = lib.meshes[MESH_WATERFALL];
        if (m.verts) {
            for (uint32_t i = 0; i < m.vertCount; ++i) {
                Vec3 c = (m.verts[i].matType < 1.5f) ? calmFlow : fallCol;
                m.verts[i].r = c.x; m.verts[i].g = c.y; m.verts[i].b = c.z;
            }
        }
    }

    // Updraft ribbons (mesh 116) synced via getUpdraftSite!
    {
        MeshData& m = lib.meshes[MESH_UPDRAFT];
        constexpr int RIBBONS = 4;
        constexpr int SEGS = 28;
        constexpr float HEIGHT = 56.0f;
        uint32_t expected = 3u * RIBBONS * (SEGS + 1) * 2u;
        if (m.verts && m.vertCount == expected) {
            uint32_t cur = 0;
            for (int s = 0; s < 3; ++s) {
                float bx = 0.0f, bz = 0.0f;
                getUpdraftSite(realm, s, bx, bz);
                float by = terrainHeight(bx, bz) + 0.5f;
                for (int r = 0; r < RIBBONS; ++r) {
                    float baseAng = r * (TWO_PI / RIBBONS) + s * 0.7f;
                    for (int k = 0; k <= SEGS; ++k) {
                        float t = static_cast<float>(k) / SEGS;
                        float ang = baseAng + t * TWO_PI * 2.2f;
                        float rad = m_lerp(2.4f, 5.8f, t);
                        float y = by + t * HEIGHT;
                        float sa, ca; m_sincosf(ang, sa, ca);
                        Vec3 c{bx + ca * rad, y, bz + sa * rad};
                        Vec3 n = normalize({ca, 0.2f, sa});
                        float halfW = m_lerp(0.65f, 1.45f, t);
                        Vec3 tang{-sa * halfW * 0.45f, halfW * 0.9f, ca * halfW * 0.45f};
                        Vec3 p0 = c - tang, p1 = c + tang;
                        m.verts[cur++] = {p0.x, p0.y, p0.z, n.x, n.y, n.z, updCol.x, updCol.y, updCol.z, 3.0f, 0.0f, t};
                        m.verts[cur++] = {p1.x, p1.y, p1.z, n.x, n.y, n.z, updCol.x, updCol.y, updCol.z, 3.0f, 1.0f, t};
                    }
                }
            }
        }
    }
}

void buildWaterMeshes(MeshLibrary& lib, Arena& arena, Arena& scratch) {
    {
        scratch.reset();
        MeshBuilder mb;
        constexpr int COLS = 8;
        constexpr int SEGS = 140;
        mb.init(scratch, (SEGS + 1) * (COLS + 1) + 8, SEGS * COLS * 6 + 8);
        for (int i = 0; i <= SEGS; ++i) {
            float t = static_cast<float>(i) / SEGS;
            for (int c = 0; c <= COLS; ++c) {
                float u = static_cast<float>(c) / COLS;
                mb.addV({0, 0, 0}, {0, 1, 0}, {0.10f, 0.52f, 0.68f}, 0.0f, u, t);
            }
        }
        for (int i = 0; i < SEGS; ++i) {
            for (int c = 0; c < COLS; ++c) {
                uint32_t a = i * (COLS + 1) + c;
                mb.addQuad(a, a + COLS + 1, a + COLS + 2, a + 1);
            }
        }
        lib.meshes[MESH_WATER_RIVER] = mb.finalize(arena);
    }

    auto buildDisc = [&](MeshId id, const Vec3& center, float rx, float rz, const Vec3& col) {
        scratch.reset();
        MeshBuilder mb;
        constexpr int RINGS = 6;
        constexpr int SEGS = 36;
        mb.init(scratch, RINGS * (SEGS + 1) + 8, RINGS * SEGS * 6 + 8);
        uint32_t c = mb.addV(center, {0, 1, 0}, col, 0.0f, 0.5f, 0.5f);
        for (int r = 1; r <= RINGS; ++r) {
            float frac = static_cast<float>(r) / RINGS;
            for (int i = 0; i <= SEGS; ++i) {
                float a = static_cast<float>(i) / SEGS * TWO_PI;
                float sa, ca; m_sincosf(a, sa, ca);
                mb.addV({center.x + ca * rx * frac, center.y, center.z + sa * rz * frac}, {0, 1, 0}, col, 0.0f, ca * 0.5f * frac + 0.5f, sa * 0.5f * frac + 0.5f);
            }
        }
        for (int i = 0; i < SEGS; ++i) mb.addTri(c, c + 1 + i + 1, c + 1 + i);
        int stride = SEGS + 1;
        for (int r = 0; r < RINGS - 1; ++r) {
            uint32_t r0 = c + 1 + r * stride;
            uint32_t r1 = r0 + stride;
            for (int i = 0; i < SEGS; ++i) {
                mb.addQuad(r0 + i, r0 + i + 1, r1 + i + 1, r1 + i);
            }
        }
        lib.meshes[id] = mb.finalize(arena);
    };
    buildDisc(MESH_WATER_MARSH,  {-132.0f, 5.25f, 122.0f}, 24.0f, 22.0f, {0.14f, 0.44f, 0.42f});
    buildDisc(MESH_WATER_LAGOON, {-178.0f, 10.6f, -158.0f}, 24.5f, 21.5f, {0.10f, 0.60f, 0.76f});

    // North & South Terminal River Lakes (mesh 166) — vertex positions filled dynamically per realm!
    {
        scratch.reset();
        MeshBuilder mb;
        constexpr int RINGS = 6;
        constexpr int SEGS = 36;
        constexpr int PER_LAKE = 1 + RINGS * (SEGS + 1);
        mb.init(scratch, 2 * PER_LAKE + 8, 2 * RINGS * SEGS * 6 + 8);
        for (int e = 0; e < 2; ++e) {
            uint32_t c = mb.addV({0, 0, 0}, {0, 1, 0}, {0.5f, 0.5f, 0.18f}, 0.0f, 0.5f, 0.5f);
            for (int r = 1; r <= RINGS; ++r) {
                for (int i = 0; i <= SEGS; ++i) {
                    mb.addV({0, 0, 0}, {0, 1, 0}, {0.5f, 0.5f, 0.18f}, 0.0f, 0.5f, 0.5f);
                }
            }
            for (int i = 0; i < SEGS; ++i) mb.addTri(c, c + 1 + i + 1, c + 1 + i);
            int stride = SEGS + 1;
            for (int r = 0; r < RINGS - 1; ++r) {
                uint32_t r0 = c + 1 + r * stride;
                uint32_t r1 = r0 + stride;
                for (int i = 0; i < SEGS; ++i) mb.addQuad(r0 + i, r0 + i + 1, r1 + i + 1, r1 + i);
            }
        }
        lib.meshes[MESH_WATER_LAKES] = mb.finalize(arena);
    }

    // Complete Waterfall System: Upper Mountain Spring Pool (mat=0) + Spillway Channel (mat=1)
    // + Sculpted 3D Curved Cylindrical/Parabolic Multi-Stream Cascade (mat=2) + Soft Radial Plunge Pool!
    {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 3600, 12000);
        const Vec3 waterCol{0.58f, 0.86f, 0.96f};
        const Vec3 poolCol{0.10f, 0.60f, 0.76f};

        // 1. Upper Mountain Spring Pool Disc ("Källsjön", mat=0 calm Gerstner water)
        {
            Vec3 sc{-205.0f, 36.2f, -185.0f};
            constexpr int RINGS = 4;
            constexpr int SEGS = 28;
            uint32_t ctr = mb.addV(sc, {0, 1, 0}, poolCol, 0.0f, 0.5f, 0.5f);
            for (int r = 1; r <= RINGS; ++r) {
                float frac = static_cast<float>(r) / RINGS;
                for (int i = 0; i <= SEGS; ++i) {
                    float a = static_cast<float>(i) / SEGS * TWO_PI;
                    float sa, ca; m_sincosf(a, sa, ca);
                    mb.addV({sc.x + ca * 11.4f * frac, sc.y, sc.z + sa * 10.8f * frac}, {0, 1, 0}, poolCol, 0.0f, ca * 0.5f * frac + 0.5f, sa * 0.5f * frac + 0.5f);
                }
            }
            for (int i = 0; i < SEGS; ++i) mb.addTri(ctr, ctr + 1 + i + 1, ctr + 1 + i);
            int stride = SEGS + 1;
            for (int r = 0; r < RINGS - 1; ++r) {
                uint32_t r0 = ctr + 1 + r * stride, r1 = r0 + stride;
                for (int i = 0; i < SEGS; ++i) mb.addQuad(r0 + i, r0 + i + 1, r1 + i + 1, r1 + i);
            }
        }

        Vec3 top{-192.5f, 36.0f, -172.5f};
        Vec3 bot{-179.0f, 10.2f, -159.0f};
        Vec3 fwdHor = normalize({bot.x - top.x, 0.0f, bot.z - top.z});
        Vec3 right = normalize(cross(fwdHor, {0, 1, 0}));

        // 2. Smooth Rushing Rock Spillway Channel rounding into the waterfall brow (mat=1 rapids water)
        {
            Vec3 ch0{-200.8f, 36.18f, -180.8f};
            Vec3 ch1{-191.2f, 35.82f, -171.2f};
            constexpr int CSEGS = 10;
            uint32_t baseV = mb.verts.count;
            for (int r = 0; r <= CSEGS; ++r) {
                float t = static_cast<float>(r) / CSEGS;
                Vec3 p = lerp(ch0, ch1, t);
                p.y -= t * t * 0.36f; // subtle parabolic drop easing into lip
                float hw = m_lerp(3.4f, 5.1f, t);
                mb.addV(p - right * hw, {0, 1, 0}, poolCol, 1.0f, 0.0f, t);
                mb.addV(p + right * hw, {0, 1, 0}, poolCol, 1.0f, 1.0f, t);
            }
            for (int r = 0; r < CSEGS; ++r) {
                uint32_t a = baseV + r * 2;
                mb.addQuad(a, a + 2, a + 3, a + 1);
            }
        }

        // 3. Sculpted 3D Curved Cylindrical/Parabolic Main Cascade + 2 Staggered Side Rivulets
        auto emitCurvedCascade = [&](float xOff, float baseHalfW, float bulgeAmt, float arcOut, float yTopOff, int cols, int rows) {
            uint32_t start = mb.verts.count;
            Vec3 cTop = top + right * xOff + Vec3{0.0f, yTopOff, 0.0f};
            Vec3 cBot = bot + right * (xOff * 1.12f);
            for (int r = 0; r <= rows; ++r) {
                float t = static_cast<float>(r) / rows;
                // Smooth parabolic trajectory over rounded brow (zero 90-degree crease!)
                float yDrop = m_powf(t, 1.48f);
                float horiz = m_sqrtf(m_maxf(0.0f, t)) * 0.38f + t * 0.62f;
                Vec3 spine = {
                    m_lerp(cTop.x, cBot.x, horiz),
                    m_lerp(cTop.y, cBot.y, yDrop),
                    m_lerp(cTop.z, cBot.z, horiz)
                };
                float arc = m_sinf(t * PI) * arcOut + m_sinf(t * PI * 3.0f + xOff * 0.45f) * 0.42f;
                spine += fwdHor * (arc + 0.65f);
                float hw = baseHalfW * m_lerp(0.84f, 1.24f, t);
                for (int c = 0; c <= cols; ++c) {
                    float u = static_cast<float>(c) / cols;
                    float bulge = m_sinf(u * PI) * bulgeAmt * m_lerp(0.45f, 1.15f, t);
                    Vec3 p = spine + right * ((u - 0.5f) * 2.0f * hw) + fwdHor * bulge;
                    float th = terrainHeight(p.x, p.z);
                    if (p.y < th + 0.42f && t < 0.90f) {
                        p += fwdHor * m_minf(5.0f, (th + 0.42f - p.y) * 0.65f + 0.85f);
                    }
                    Vec3 nCurv = normalize(fwdHor * (0.72f + 0.28f * m_sinf(u * PI)) + right * ((u - 0.5f) * 1.25f) + Vec3{0.0f, 0.22f, 0.0f});
                    mb.addV(p, nCurv, waterCol, 2.0f, u, t);
                }
            }
            int stride = cols + 1;
            for (int r = 0; r < rows; ++r) {
                for (int c = 0; c < cols; ++c) {
                    uint32_t a = start + r * stride + c;
                    mb.addQuad(a, a + stride, a + stride + 1, a + 1);
                }
            }
        };

        // Main broad cylindrical curved cascade (10x28)
        emitCurvedCascade( 0.0f, 5.2f, 1.45f, 2.4f,  0.0f, 10, 28);
        // Two staggered narrower side cascade streams weaving around cliff boulders
        emitCurvedCascade(-4.8f, 1.8f, 0.80f, 3.0f, -0.5f,  5, 20);
        emitCurvedCascade( 4.9f, 1.7f, 0.78f, 2.8f, -0.6f,  5, 20);

        // 4. Multi-ring soft radial foaming plunge pool disc sitting cleanly on lagoon surface
        {
            Vec3 pc{-178.0f, 10.68f, -158.0f};
            constexpr int PRINGS = 3;
            constexpr int PSEGS = 28;
            uint32_t pCenter = mb.addV(pc, {0, 1, 0}, {0.92f, 0.98f, 1.0f}, 2.0f, 0.0f, 0.96f);
            for (int r = 1; r <= PRINGS; ++r) {
                float rf = static_cast<float>(r) / PRINGS;
                for (int i = 0; i <= PSEGS; ++i) {
                    float a = static_cast<float>(i) / PSEGS * TWO_PI;
                    float sa, ca; m_sincosf(a, sa, ca);
                    float rad = (10.2f + m_sinf(a * 5.0f) * 1.1f) * rf;
                    mb.addV({pc.x + ca * rad, pc.y, pc.z + sa * rad}, {0, 1, 0}, {0.88f, 0.96f, 1.0f}, 2.0f, rf, 0.94f);
                }
            }
            for (int i = 0; i < PSEGS; ++i) mb.addTri(pCenter, pCenter + 1 + i + 1, pCenter + 1 + i);
            int pStride = PSEGS + 1;
            for (int r = 0; r < PRINGS - 1; ++r) {
                uint32_t r0 = pCenter + 1 + r * pStride;
                uint32_t r1 = r0 + pStride;
                for (int i = 0; i < PSEGS; ++i) mb.addQuad(r0 + i, r0 + i + 1, r1 + i + 1, r1 + i);
            }
        }

        lib.meshes[MESH_WATERFALL] = mb.finalize(arena);
    }
}

void buildRockMeshes(MeshLibrary& lib, Arena& arena, Arena& scratch) {
    // 5 natural cleaved-plane craggy boulder archetypes (eliminates egg-smooth round rocks!)
    // 0: stepped granite ledge + side outcrop
    {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 1200, 3600);
        mb.addCragRock({0.0f, 0.48f, 0.0f}, 1.08f, 0.72f, 0.94f, {0.42f, 0.48f, 0.51f}, 11u, 0.62f);
        mb.addCragRock({0.54f, 0.28f, 0.28f}, 0.58f, 0.44f, 0.54f, {0.37f, 0.44f, 0.48f}, 23u, 0.0f);
        lib.meshes[MESH_ROCK_0] = mb.finalize(arena);
    }
    // 1: tall leaning split monolith
    {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 1200, 3600);
        mb.addCragRock({-0.08f, 0.68f, 0.04f}, 0.78f, 1.18f, 0.72f, {0.48f, 0.44f, 0.39f}, 47u, 0.0f);
        mb.addCragRock({0.42f, 0.38f, -0.22f}, 0.46f, 0.62f, 0.48f, {0.42f, 0.39f, 0.35f}, 61u, 0.0f);
        lib.meshes[MESH_ROCK_1] = mb.finalize(arena);
    }
    // 2: wide flat mossy erratic slab
    {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 1200, 3600);
        mb.addCragRock({0.0f, 0.36f, 0.0f}, 1.32f, 0.54f, 1.02f, {0.36f, 0.44f, 0.47f}, 83u, 0.48f);
        mb.addCragRock({-0.55f, 0.24f, 0.32f}, 0.66f, 0.36f, 0.62f, {0.33f, 0.41f, 0.43f}, 97u, 0.45f);
        lib.meshes[MESH_ROCK_2] = mb.finalize(arena);
    }
    // 3: triple jagged talus cluster
    {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 1400, 4200);
        mb.addCragRock({-0.32f, 0.44f, -0.18f}, 0.72f, 0.66f, 0.62f, {0.45f, 0.43f, 0.40f}, 127u, 0.0f);
        mb.addCragRock({0.46f, 0.32f, 0.16f}, 0.62f, 0.48f, 0.56f, {0.39f, 0.42f, 0.45f}, 149u, 0.0f);
        mb.addCragRock({0.04f, 0.26f, 0.44f}, 0.48f, 0.40f, 0.52f, {0.49f, 0.45f, 0.39f}, 163u, 0.0f);
        lib.meshes[MESH_ROCK_3] = mb.finalize(arena);
    }
    // 4: overhanging craggy cliff spur
    {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 1200, 3600);
        mb.addCragRock({0.0f, 0.52f, -0.10f}, 0.96f, 0.88f, 0.74f, {0.41f, 0.45f, 0.48f}, 191u, 0.58f);
        mb.addCragRock({0.18f, 0.84f, 0.28f}, 0.72f, 0.42f, 0.62f, {0.47f, 0.44f, 0.41f}, 223u, 0.55f);
        lib.meshes[MESH_ROCK_4] = mb.finalize(arena);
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

    // Graceful Nordic Silver Birch (MESH_TREE_BIRCH = 144): slender white bark w/ dark knots & airy golden-green crown
    {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 2600, 7600);
        Vec2 bProf[6] = { {0.28f, 0.0f}, {0.19f, 0.8f}, {0.15f, 2.4f}, {0.12f, 4.2f}, {0.09f, 5.8f}, {0.05f, 7.1f} };
        mb.addLathe(bProf, 6, 9, {0,0,0}, {0.82f, 0.80f, 0.76f}, {0.94f, 0.92f, 0.88f}, 3.0f, 0.0f, 0.06f);
        // Subtle dark birch bark bands
        for (int k = 0; k < 5; ++k) {
            float ky = 0.75f + k * 1.15f;
            float kr = m_lerp(0.19f, 0.095f, static_cast<float>(k) / 4.0f) + 0.008f;
            mb.addCapsule({-kr * 0.6f, ky, 0.0f}, {kr * 0.6f, ky + 0.04f, kr * 0.4f}, 0.055f, 0.040f, 5, 2, {0.18f, 0.16f, 0.15f}, {0.26f, 0.22f, 0.20f}, 3.0f);
        }
        Vec3 bDark{0.34f, 0.50f, 0.14f};
        Vec3 bLit{0.66f, 0.76f, 0.24f};
        Vec3 bTips[4] = {
            { 1.15f, 5.55f,  0.55f},
            {-1.05f, 5.95f, -0.45f},
            { 0.35f, 6.45f, -1.05f},
            {-0.42f, 6.85f,  0.88f},
        };
        for (int i = 0; i < 4; ++i) {
            Vec3 bStart{0.0f, 3.8f + i * 0.48f, 0.0f};
            mb.addCapsule(bStart, bTips[i], 0.075f, 0.032f, 6, 3, {0.82f, 0.80f, 0.75f}, {0.90f, 0.88f, 0.84f}, 3.0f, 0.03f, 0.12f);
            mb.addFoliageCloud(bTips[i] + Vec3{0, 0.28f, 0}, 1.25f, 1.02f, 1.18f, bDark, bLit, 0.58f, 89u + i * 19u);
        }
        mb.addFoliageCloud({0.0f, 7.65f, 0.0f}, 1.52f, 1.38f, 1.44f, bDark, bLit, 0.56f, 131u);
        lib.meshes[MESH_TREE_BIRCH] = mb.finalize(arena);
    }

    // Towering Ancient Nordic Pine (MESH_TREE_ANCIENT_PINE = 145): tall reddish trunk, bare lower boughs & asymmetrical wide crown
    {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 3400, 9800);
        Vec2 aProf[7] = { {0.58f, 0.0f}, {0.42f, 0.9f}, {0.34f, 3.2f}, {0.28f, 6.0f}, {0.22f, 8.8f}, {0.14f, 11.4f}, {0.06f, 13.0f} };
        mb.addLathe(aProf, 7, 10, {0,0,0}, {0.28f, 0.16f, 0.10f}, {0.46f, 0.27f, 0.15f}, 3.0f, 0.0f, 0.05f);
        Vec3 nDark{0.05f, 0.16f, 0.11f};
        Vec3 nLit{0.14f, 0.34f, 0.18f};
        // Gnarled high spreading branches holding layered ancient pine pads
        Vec3 padPos[6] = {
            { 2.15f,  7.4f,  0.65f},
            {-1.95f,  8.1f, -0.85f},
            { 0.55f,  9.2f, -2.05f},
            {-1.25f,  9.8f,  1.65f},
            { 1.45f, 10.9f, -0.55f},
            { 0.05f, 12.6f,  0.15f},
        };
        float padR[6] = { 1.75f, 1.65f, 1.55f, 1.52f, 1.38f, 1.72f };
        for (int i = 0; i < 6; ++i) {
            if (i < 5) {
                Vec3 attach{0.0f, padPos[i].y - 0.85f, 0.0f};
                mb.addCapsule(attach, padPos[i], 0.14f, 0.055f, 6, 3, {0.32f, 0.18f, 0.11f}, {0.44f, 0.26f, 0.15f}, 3.0f, 0.04f, 0.18f);
            }
            mb.addFoliageCloud(padPos[i] + Vec3{0, 0.22f, 0}, padR[i], padR[i] * 0.42f, padR[i] * 0.90f, nDark, nLit, 0.62f, 191u + i * 31u);
        }
        lib.meshes[MESH_TREE_ANCIENT_PINE] = mb.finalize(arena);
    }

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
    // Cozy fairytale half-timbered cottage w/ deep fieldstone plinth, sagging 3-seg thatch roof, porch lantern & lush base border
    {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 16000, 48000);
        const Vec3 stoneD{0.34f, 0.36f, 0.35f};
        const Vec3 stoneM{0.46f, 0.48f, 0.45f};
        const Vec3 plaster{0.79f, 0.72f, 0.57f};
        const Vec3 oakD{0.25f, 0.17f, 0.11f};
        const Vec3 thatchD{0.46f, 0.35f, 0.19f};
        const Vec3 thatchL{0.62f, 0.49f, 0.28f};
        const Vec3 glow{1.0f, 0.79f, 0.40f};
        const Vec3 moss{0.18f, 0.40f, 0.14f};
        const Vec3 mossL{0.26f, 0.49f, 0.17f};
        const Vec3 bloom{0.92f, 0.44f, 0.32f};

        // Deep sunken fieldstone plinth (-0.60..0.55) so sloped terrain never exposes floating corners
        mb.addBox({0.0f, -0.025f, 0.0f}, {3.28f, 0.575f, 2.58f}, stoneD, 2.0f);
        // Subtle protruding base corner boulders hugging the plinth
        for (int sx = -1; sx <= 1; sx += 2) {
            for (int sz = -1; sz <= 1; sz += 2) {
                mb.addCragRock({sx * 3.16f, 0.18f, sz * 2.46f}, 0.44f, 0.46f, 0.42f, (sx * sz > 0) ? stoneM : stoneD, 801u + (sx + 1) * 7u + (sz + 1) * 13u, 0.0f, 2.0f, 6, 8);
            }
        }
        // Cream wattle-and-daub plaster main body
        mb.addBox({0.0f, 1.92f, 0.0f}, {2.96f, 1.38f, 2.24f}, plaster, 11.0f);

        // Dark-oak half-timber framing posts, rails & diagonal braces
        for (int sx = -1; sx <= 1; sx += 2) {
            for (int sz = -1; sz <= 1; sz += 2) {
                mb.addCapsule({sx * 2.95f, 0.52f, sz * 2.24f}, {sx * 2.95f, 3.30f, sz * 2.24f}, 0.16f, 0.15f, 8, 4, oakD, oakD * 1.12f, 12.0f);
            }
        }
        for (int sz = -1; sz <= 1; sz += 2) {
            float z = sz * 2.26f;
            mb.addBox({0.0f, 0.58f, z}, {3.04f, 0.11f, 0.11f}, oakD, 12.0f);
            mb.addBox({0.0f, 1.94f, z}, {3.04f, 0.10f, 0.10f}, oakD, 12.0f);
            mb.addBox({0.0f, 3.22f, z}, {3.04f, 0.12f, 0.12f}, oakD, 12.0f);
            mb.addBox({-0.88f, 1.92f, z}, {0.10f, 1.32f, 0.10f}, oakD, 12.0f);
            mb.addBox({ 0.88f, 1.92f, z}, {0.10f, 1.32f, 0.10f}, oakD, 12.0f);
            // Diagonal braces on outer bays
            mb.addOrientedBox({-2.08f, 2.58f, z}, {0.68f, 0.08f, 0.08f}, normalize({0.78f, 0.62f, 0.0f}), {0, 0, 1}, normalize({-0.62f, 0.78f, 0.0f}), oakD, 12.0f);
            mb.addOrientedBox({ 2.08f, 2.58f, z}, {0.68f, 0.08f, 0.08f}, normalize({-0.78f, 0.62f, 0.0f}), {0, 0, 1}, normalize({-0.62f, -0.78f, 0.0f}), oakD, 12.0f);
        }
        // Solid triangular gable fills (watertight oriented prisms)
        mb.addOrientedBox({-2.90f, 3.68f, 0.0f}, {0.14f, 1.12f, 1.12f}, {1, 0, 0}, normalize({0, 0.707f, 0.707f}), normalize({0, -0.707f, 0.707f}), plaster, 11.0f);
        mb.addOrientedBox({ 2.90f, 3.68f, 0.0f}, {0.14f, 1.12f, 1.12f}, {1, 0, 0}, normalize({0, 0.707f, 0.707f}), normalize({0, -0.707f, 0.707f}), plaster, 11.0f);

        // 3-segment curved sagging golden-brown thatched gable roof (mat=13)
        for (int sz = -1; sz <= 1; sz += 2) {
            float s = static_cast<float>(sz);
            mb.addRotatedBox({0.0f, 4.78f, s * 0.68f}, {3.78f, 0.24f, 0.86f}, s * 0.56f, 0.0f, thatchL, 13.0f);
            mb.addRotatedBox({0.0f, 3.92f, s * 1.56f}, {3.86f, 0.25f, 0.94f}, s * 0.68f, 0.0f, (sz > 0) ? thatchL : thatchD, 13.0f);
            mb.addRotatedBox({0.0f, 3.12f, s * 2.40f}, {3.92f, 0.22f, 0.82f}, s * 0.44f, 0.0f, thatchD, 13.0f);
        }
        // Thick rounded thatch ridge + subtle organic roof moss puffs (mat=14)
        mb.addCapsule({-3.78f, 5.28f, 0.0f}, {3.78f, 5.28f, 0.0f}, 0.30f, 0.30f, 8, 4, thatchD, thatchL, 13.0f);
        mb.addSphere({-1.95f, 4.96f,  0.55f}, 0.62f, 0.20f, 0.45f, 5, 8, moss,  14.0f, 0.0f, 0.16f, 821u);
        mb.addSphere({ 1.15f, 4.88f, -0.60f}, 0.68f, 0.22f, 0.48f, 5, 8, mossL, 14.0f, 0.0f, 0.16f, 827u);
        mb.addSphere({-0.65f, 4.18f,  1.45f}, 0.52f, 0.18f, 0.40f, 5, 8, mossL, 14.0f, 0.0f, 0.16f, 833u);

        // Tall mossy fieldstone chimney (mat=2)
        mb.addCragRock({1.90f, 3.70f, -1.05f}, 0.66f, 1.85f, 0.64f, stoneD, 841u, 0.0f, 2.0f, 6, 8);
        mb.addCragRock({1.90f, 5.45f, -1.05f}, 0.56f, 0.82f, 0.54f, stoneM, 847u, 0.42f, 2.0f, 6, 8);
        mb.addBox({1.90f, 6.18f, -1.05f}, {0.54f, 0.12f, 0.52f}, stoneD, 2.0f);

        // Timber entrance porch + arched oak door + warm glowing doorway lantern (mat=15)
        mb.addCapsule({-0.84f, 0.20f, 3.12f}, {-0.84f, 2.38f, 3.12f}, 0.10f, 0.09f, 7, 3, oakD, oakD * 1.1f, 12.0f);
        mb.addCapsule({ 0.84f, 0.20f, 3.12f}, { 0.84f, 2.38f, 3.12f}, 0.10f, 0.09f, 7, 3, oakD, oakD * 1.1f, 12.0f);
        mb.addRotatedBox({0.0f, 2.66f, 2.86f}, {1.18f, 0.16f, 0.86f}, 0.46f, 0.0f, thatchL, 13.0f);
        mb.addBox({0.0f, 1.32f, 2.26f}, {0.54f, 0.90f, 0.09f}, {0.32f, 0.20f, 0.11f}, 12.0f);
        mb.addBox({0.0f, 2.22f, 2.28f}, {0.60f, 0.09f, 0.12f}, oakD, 12.0f);
        // Hanging warm lantern beside porch post
        mb.addBox({0.84f, 2.08f, 3.30f}, {0.04f, 0.14f, 0.04f}, oakD, 12.0f);
        mb.addBox({0.84f, 1.88f, 3.30f}, {0.11f, 0.14f, 0.11f}, glow, 15.0f);
        mb.addBox({0.84f, 2.00f, 3.30f}, {0.14f, 0.04f, 0.14f}, oakD, 12.0f);

        // Flagstone front steps curving out from the porch
        mb.addCragRock({0.0f, 0.14f, 2.95f}, 0.88f, 0.16f, 0.46f, stoneM, 853u, 0.50f, 2.0f, 6, 8);
        mb.addCragRock({0.06f, 0.05f, 3.68f}, 0.72f, 0.11f, 0.38f, stoneD, 859u, 0.50f, 2.0f, 6, 8);
        mb.addCragRock({-0.12f, 0.03f, 4.30f}, 0.54f, 0.09f, 0.34f, stoneM, 863u, 0.50f, 2.0f, 6, 8);

        // Leaded mullioned glowing windows w/ flowerboxes
        auto addWin = [&](const Vec3& p, float sideZ) {
            mb.addBox(p, {0.48f, 0.48f, 0.05f}, oakD, 12.0f);
            mb.addBox(p + Vec3{0.0f, 0.0f, sideZ * 0.03f}, {0.38f, 0.38f, 0.04f}, glow, 15.0f);
            mb.addBox(p + Vec3{0.0f, 0.0f, sideZ * 0.065f}, {0.035f, 0.40f, 0.03f}, oakD, 12.0f);
            mb.addBox(p + Vec3{0.0f, 0.0f, sideZ * 0.065f}, {0.40f, 0.035f, 0.03f}, oakD, 12.0f);
            // Window flowerbox w/ foliage & blossoms
            mb.addBox(p + Vec3{0.0f, -0.50f, sideZ * 0.16f}, {0.46f, 0.09f, 0.14f}, oakD, 12.0f);
            mb.addSphere(p + Vec3{0.0f, -0.37f, sideZ * 0.18f}, 0.42f, 0.12f, 0.15f, 4, 7, moss, 1.0f);
            mb.addSphere(p + Vec3{-0.16f, -0.28f, sideZ * 0.20f}, 0.08f, 0.07f, 0.08f, 4, 6, bloom, 1.0f);
            mb.addSphere(p + Vec3{ 0.15f, -0.29f, sideZ * 0.20f}, 0.07f, 0.06f, 0.07f, 4, 6, {0.98f, 0.84f, 0.34f}, 1.0f);
        };
        addWin({ 1.78f, 2.02f,  2.26f},  1.0f);
        addWin({-1.78f, 2.02f,  2.26f},  1.0f);
        addWin({ 0.0f,  2.02f, -2.26f}, -1.0f);
        // Side gable glowing windows
        mb.addBox({-2.98f, 2.00f, 0.0f}, {0.06f, 0.38f, 0.36f}, glow, 15.0f);
        mb.addBox({ 2.98f, 2.00f, 0.0f}, {0.06f, 0.38f, 0.36f}, glow, 15.0f);

        // Lush base fern & shrub border hugging the plinth (mat=1)
        mb.addSphere({-2.35f, 0.38f,  2.72f}, 0.78f, 0.42f, 0.48f, 5, 8, mossL, 1.0f, 0.0f, 0.14f, 877u);
        mb.addSphere({ 2.35f, 0.36f,  2.70f}, 0.74f, 0.38f, 0.46f, 5, 8, moss,  1.0f, 0.0f, 0.14f, 881u);
        mb.addSphere({-3.38f, 0.44f,  0.45f}, 0.50f, 0.42f, 0.92f, 5, 8, moss,  1.0f, 0.0f, 0.14f, 883u);
        mb.addSphere({ 3.38f, 0.42f, -0.65f}, 0.48f, 0.40f, 0.86f, 5, 8, mossL, 1.0f, 0.0f, 0.14f, 887u);
        mb.addSphere({-1.80f, 0.36f, -2.74f}, 0.84f, 0.44f, 0.50f, 5, 8, moss,  1.0f, 0.0f, 0.14f, 899u);
        lib.meshes[MESH_COTTAGE] = mb.finalize(arena);
    }

    // Fairytale cobblestone Mill Cabin w/ steep mossy 3-seg saddle roof, granite arch door, lantern & mossy waterwheel
    {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 16000, 48000);
        const Vec3 stoneD{0.34f, 0.37f, 0.37f};
        const Vec3 stoneM{0.48f, 0.50f, 0.48f};
        const Vec3 oakD{0.26f, 0.18f, 0.11f};
        const Vec3 oakM{0.40f, 0.27f, 0.16f};
        const Vec3 mossD{0.16f, 0.34f, 0.12f};
        const Vec3 mossL{0.25f, 0.48f, 0.16f};
        const Vec3 glow{1.0f, 0.77f, 0.38f};

        // Deep sunken cobblestone masonry core (-0.65..3.80) so riverbanks never show gaps
        mb.addBox({0.0f, 1.58f, 0.0f}, {3.32f, 2.23f, 2.42f}, stoneD, 2.0f);
        // Protruding cleaved fieldstone quoins on all four corners
        for (int sx = -1; sx <= 1; sx += 2) {
            for (int sz = -1; sz <= 1; sz += 2) {
                for (int r = 0; r < 4; ++r) {
                    float y = 0.25f + r * 0.96f;
                    float w = (r & 1) ? 0.52f : 0.38f;
                    mb.addCragRock({sx * 3.24f, y, sz * 2.34f}, w, 0.40f, (r & 1) ? 0.34f : 0.46f, (r & 1) ? stoneM : stoneD, 907u + r * 11u + (sx + 1) * 5u + (sz + 1) * 17u, 0.0f, 2.0f, 6, 8);
                }
            }
        }
        // Solid triangular masonry gables (watertight oriented prisms)
        mb.addOrientedBox({-3.22f, 4.02f, 0.0f}, {0.18f, 1.38f, 1.38f}, {1, 0, 0}, normalize({0, 0.707f, 0.707f}), normalize({0, -0.707f, 0.707f}), stoneM, 2.0f);
        mb.addOrientedBox({ 3.22f, 4.02f, 0.0f}, {0.18f, 1.38f, 1.38f}, {1, 0, 0}, normalize({0, 0.707f, 0.707f}), normalize({0, -0.707f, 0.707f}), stoneM, 2.0f);

        // Granite-arched oak entrance doorway + stepping stones + doorway lantern
        mb.addBox({0.0f, 1.30f, 2.46f}, {0.62f, 1.06f, 0.12f}, oakM, 12.0f);
        for (int a = 0; a < 7; ++a) {
            float ang = static_cast<float>(a) / 6.0f * PI;
            mb.addCragRock({m_cosf(ang) * 0.80f, 1.62f + m_sinf(ang) * 0.86f, 2.50f}, 0.25f, 0.24f, 0.22f, (a & 1) ? stoneM : stoneD, 941u + a * 7u, 0.0f, 2.0f, 6, 8);
        }
        mb.addBox({0.98f, 2.24f, 2.66f}, {0.06f, 0.06f, 0.18f}, oakD, 12.0f);
        mb.addBox({0.98f, 2.02f, 2.74f}, {0.11f, 0.14f, 0.11f}, glow, 15.0f);
        mb.addCragRock({0.0f, 0.12f, 3.05f}, 0.92f, 0.15f, 0.44f, stoneM, 971u, 0.50f, 2.0f, 6, 8);
        mb.addCragRock({-0.08f, 0.04f, 3.74f}, 0.74f, 0.10f, 0.36f, stoneD, 977u, 0.50f, 2.0f, 6, 8);

        // Leaded warm glowing windows (front, rear, upper gable)
        auto addMillWin = [&](const Vec3& p, float sideZ) {
            mb.addBox(p, {0.48f, 0.46f, 0.06f}, oakD, 12.0f);
            mb.addBox(p + Vec3{0.0f, 0.0f, sideZ * 0.03f}, {0.38f, 0.36f, 0.04f}, glow, 15.0f);
            mb.addBox(p + Vec3{0.0f, 0.0f, sideZ * 0.065f}, {0.035f, 0.38f, 0.03f}, oakD, 12.0f);
            mb.addBox(p + Vec3{0.0f, 0.0f, sideZ * 0.065f}, {0.40f, 0.035f, 0.03f}, oakD, 12.0f);
        };
        addMillWin({ 1.80f, 2.15f,  2.44f},  1.0f);
        addMillWin({-1.80f, 2.15f,  2.44f},  1.0f);
        addMillWin({ 0.0f,  2.20f, -2.44f}, -1.0f);
        mb.addBox({-3.36f, 4.10f, 0.0f}, {0.07f, 0.38f, 0.34f}, glow, 15.0f);

        // Steep sweeping 3-segment mossy saddle roof (mat=14)
        for (int sz = -1; sz <= 1; sz += 2) {
            float s = static_cast<float>(sz);
            mb.addRotatedBox({0.0f, 5.26f, s * 0.72f}, {4.10f, 0.25f, 0.90f}, s * 0.60f, 0.0f, mossL, 14.0f);
            mb.addRotatedBox({0.0f, 4.35f, s * 1.62f}, {4.18f, 0.26f, 0.98f}, s * 0.72f, 0.0f, (sz > 0) ? mossD : mossL, 14.0f);
            mb.addRotatedBox({0.0f, 3.48f, s * 2.48f}, {4.24f, 0.22f, 0.86f}, s * 0.44f, 0.0f, mossD, 14.0f);
        }
        mb.addCapsule({-4.18f, 5.76f, 0.0f}, {4.18f, 5.76f, 0.0f}, 0.28f, 0.28f, 8, 4, mossD, mossL, 14.0f);
        // Thick mossy roof carpet puffs
        for (int i = 0; i < 6; ++i) {
            float x = -2.8f + i * 1.12f;
            mb.addSphere({x, 5.05f,  0.98f}, 0.82f, 0.28f, 0.68f, 5, 8, (i & 1) ? mossL : mossD, 14.0f, 0.0f, 0.16f, 983u + i * 7u);
            mb.addSphere({x, 5.05f, -0.98f}, 0.82f, 0.28f, 0.68f, 5, 8, (i & 1) ? mossD : mossL, 14.0f, 0.0f, 0.16f, 1009u + i * 7u);
        }

        // Craggy stone chimney
        mb.addCragRock({-2.05f, 4.10f, -0.85f}, 0.64f, 1.80f, 0.60f, stoneD, 1031u, 0.0f, 2.0f, 6, 8);
        mb.addCragRock({-2.05f, 5.78f, -0.85f}, 0.54f, 0.80f, 0.52f, stoneM, 1039u, 0.40f, 2.0f, 6, 8);
        mb.addBox({-2.05f, 6.45f, -0.85f}, {0.52f, 0.12f, 0.50f}, stoneD, 2.0f);

        // Timber waterwheel w/ rim & moss-tinted paddles on right side
        mb.addCapsule({3.22f, 1.38f, 0.0f}, {4.18f, 1.38f, 0.0f}, 0.24f, 0.22f, 8, 3, oakD, oakM, 12.0f);
        for (int i = 0; i < 8; ++i) {
            float a = i * (PI / 4.0f);
            float sa, ca; m_sincosf(a, sa, ca);
            mb.addRotatedBox({3.82f, 1.38f, 0.0f}, {0.16f, 1.98f, 0.16f}, a, 0.0f, oakM, 12.0f);
            mb.addRotatedBox({3.82f, 1.38f + ca * 1.92f, sa * 1.92f}, {0.34f, 0.10f, 0.30f}, a, 0.0f, (i & 1) ? mossD : oakD, (i & 1) ? 14.0f : 12.0f);
        }

        // Hugging base shrubs & mossy foundation boulders
        mb.addSphere({-2.45f, 0.40f,  2.84f}, 0.88f, 0.44f, 0.52f, 5, 8, mossL, 1.0f, 0.0f, 0.14f, 1049u);
        mb.addSphere({ 2.25f, 0.38f,  2.82f}, 0.80f, 0.40f, 0.48f, 5, 8, mossD, 1.0f, 0.0f, 0.14f, 1051u);
        mb.addSphere({-3.68f, 0.46f, -0.55f}, 0.54f, 0.44f, 0.98f, 5, 8, mossD, 1.0f, 0.0f, 0.14f, 1061u);
        mb.addCragRock({-3.42f, 0.22f, 1.75f}, 0.52f, 0.42f, 0.48f, stoneM, 1063u, 0.0f, 2.0f, 6, 8);
        mb.addCragRock({ 2.85f, 0.18f, -2.55f}, 0.58f, 0.46f, 0.52f, stoneD, 1069u, 0.0f, 2.0f, 6, 8);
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

    // Wooden Bridge (arched dark weathered oak inspired by bild_2.png, curved continuous railings matching exact deck arch!)
    {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 4200, 14000);
        const float halfSpan = bridgeHalfSpanLocal(BLD_BRIDGE_WOOD); // 8.2m
        const float deckHalfZ = bridgeDeckHalfZLocal(BLD_BRIDGE_WOOD); // 2.15m
        const float railZ = bridgeRailCenterZLocal(BLD_BRIDGE_WOOD); // 2.02m
        auto archY = [&](float x) -> float { return bridgeArchYLocal(BLD_BRIDGE_WOOD, x / halfSpan); };

        const Vec3 beamCol{0.27f, 0.18f, 0.11f};
        const Vec3 postCol{0.31f, 0.21f, 0.13f};
        const Vec3 railCol{0.37f, 0.26f, 0.16f};
        const Vec3 railCapCol{0.33f, 0.22f, 0.14f};

        // 3 continuous curved under-deck stringer beams (16 segments)
        const int segs = 16;
        for (int s = 0; s < segs; ++s) {
            float x0 = m_lerp(-halfSpan, halfSpan, static_cast<float>(s) / segs);
            float x1 = m_lerp(-halfSpan, halfSpan, static_cast<float>(s + 1) / segs);
            float y0 = archY(x0), y1 = archY(x1);
            float cx = 0.5f * (x0 + x1);
            float cy = 0.5f * (y0 + y1) - 0.14f;
            float dx = x1 - x0, dy = y1 - y0;
            float segLen = m_sqrtf(dx * dx + dy * dy);
            float rotZ = m_atan2f(dy, dx);
            static const float kStrZ[3] = {-1.78f, 0.0f, 1.78f};
            for (int zi = 0; zi < 3; ++zi) {
                mb.addTiltedBoxZ({cx, cy, kStrZ[zi]}, {segLen * 0.53f, 0.14f, 0.16f}, rotZ, beamCol, 3.0f, 0.0f, 0.72f, 0.94f);
            }
        }

        // Sturdy timber pilings & abutments plunging deeply into riverbed
        static const float kPileX[4] = {-7.6f, -5.2f, 5.2f, 7.6f};
        static const float kPileZ[2] = {-1.78f, 1.78f};
        for (int xi = 0; xi < 4; ++xi) {
            float px = kPileX[xi];
            float pyTop = archY(px) + 0.04f;
            for (int zi = 0; zi < 2; ++zi) {
                mb.addCylinder({px, -2.4f, kPileZ[zi]}, 0.20f, 0.18f, pyTop - (-2.4f), 8, {0.22f, 0.15f, 0.10f}, beamCol, 3.0f, 0.0f, 0.0f, true, true);
            }
        }

        // 26 closely fitted arched dark-oak deck planks tilted smoothly to arch tangent (top surface at archY + 0.14f)
        const int nPlanks = 26;
        for (int i = 0; i < nPlanks; ++i) {
            float t0 = static_cast<float>(i) / nPlanks;
            float t1 = static_cast<float>(i + 1) / nPlanks;
            float x0 = m_lerp(-8.05f, 8.05f, t0);
            float x1 = m_lerp(-8.05f, 8.05f, t1);
            float y0 = archY(x0), y1 = archY(x1);
            float cx = 0.5f * (x0 + x1);
            float cy = 0.5f * (y0 + y1) + 0.07f;
            float rotZ = m_atan2f(y1 - y0, x1 - x0);
            float shade = 0.88f + 0.18f * m_fract(m_sinf(static_cast<float>(i) * 12.9898f) * 43758.5453f);
            Vec3 pCol{0.39f * shade, 0.27f * shade, 0.17f * shade};
            mb.addTiltedBoxZ({cx, cy, 0.0f}, {0.285f, 0.07f, deckHalfZ}, rotZ, pCol, 3.0f, 0.0f, 0.80f, 1.0f);
        }

        // Subtle curved end threshold aprons flush with leveled banks
        mb.addTiltedBoxZ({-8.25f, 0.04f, 0.0f}, {0.42f, 0.08f, deckHalfZ + 0.04f},  0.14f, {0.34f, 0.24f, 0.15f}, 3.0f, 0.0f, 0.80f, 0.96f);
        mb.addTiltedBoxZ({ 8.25f, 0.04f, 0.0f}, {0.42f, 0.08f, deckHalfZ + 0.04f}, -0.14f, {0.34f, 0.24f, 0.15f}, 3.0f, 0.0f, 0.80f, 0.96f);

        // Curved arched railings on BOTH sides (z = ±2.02f) matching bridgeArchYLocal & bridgeRailTopYLocal!
        for (int side = -1; side <= 1; side += 2) {
            float rz = side * railZ;
            // 9 sturdy chamfered vertical posts per side with dark caps
            for (int i = -4; i <= 4; ++i) {
                float px = i * 1.95f;
                float py = archY(px);
                mb.addBox({px, py + 0.50f, rz}, {0.105f, 0.68f, 0.105f}, postCol, 3.0f, 0.0f, 0.78f, 0.98f);
                mb.addBox({px, py + 1.20f, rz}, {0.135f, 0.045f, 0.135f}, beamCol, 3.0f, 0.0f, 0.88f, 1.0f);
            }
            // 16-segment continuous curved top handrail, mid rail & edge kick-curb
            for (int s = 0; s < segs; ++s) {
                float x0 = m_lerp(-8.0f, 8.0f, static_cast<float>(s) / segs);
                float x1 = m_lerp(-8.0f, 8.0f, static_cast<float>(s + 1) / segs);
                float y0 = archY(x0), y1 = archY(x1);
                float cx = 0.5f * (x0 + x1);
                float yMid = 0.5f * (y0 + y1);
                float dx = x1 - x0, dy = y1 - y0;
                float segLen = m_sqrtf(dx * dx + dy * dy);
                float rotZ = m_atan2f(dy, dx);
                // Top handrail: top surface right at archY + 1.195f (exact bridgeRailTopYLocal = archY + 1.19f!)
                mb.addTiltedBoxZ({cx, yMid + 1.14f, rz}, {segLen * 0.52f, 0.055f, 0.085f}, rotZ, railCapCol, 3.0f, 0.0f, 0.88f, 1.0f);
                // Mid rail
                mb.addTiltedBoxZ({cx, yMid + 0.62f, rz}, {segLen * 0.52f, 0.045f, 0.065f}, rotZ, railCol, 3.0f, 0.0f, 0.82f, 0.98f);
                // Edge kick-curb
                mb.addTiltedBoxZ({cx, yMid + 0.22f, rz}, {segLen * 0.52f, 0.065f, 0.075f}, rotZ, postCol, 3.0f, 0.0f, 0.78f, 0.96f);
            }
        }
        lib.meshes[MESH_BRIDGE_WOOD] = mb.finalize(arena);
    }

    // Stone Bridge (Trollbron & Bärnstensfloden — arched granite vault, curved parapets & coping caps!)
    {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 4200, 14000);
        const float halfSpan = bridgeHalfSpanLocal(BLD_BRIDGE_STONE); // 8.8m
        const float deckHalfZ = bridgeDeckHalfZLocal(BLD_BRIDGE_STONE); // 2.60m
        const float railZ = bridgeRailCenterZLocal(BLD_BRIDGE_STONE); // 2.38m
        auto archY = [&](float x) -> float { return bridgeArchYLocal(BLD_BRIDGE_STONE, x / halfSpan); };

        const Vec3 stoneDeck{0.47f, 0.49f, 0.48f};
        const Vec3 stoneWall{0.41f, 0.43f, 0.42f};
        const Vec3 stoneDark{0.34f, 0.36f, 0.36f};
        const Vec3 stoneCap{0.53f, 0.55f, 0.52f};

        const int segs = 16;
        for (int s = 0; s < segs; ++s) {
            float x0 = m_lerp(-halfSpan, halfSpan, static_cast<float>(s) / segs);
            float x1 = m_lerp(-halfSpan, halfSpan, static_cast<float>(s + 1) / segs);
            float y0 = archY(x0), y1 = archY(x1);
            float cx = 0.5f * (x0 + x1);
            float yMid = 0.5f * (y0 + y1);
            float dx = x1 - x0, dy = y1 - y0;
            float segLen = m_sqrtf(dx * dx + dy * dy);
            float rotZ = m_atan2f(dy, dx);
            float shade = 0.94f + 0.12f * m_fract(m_sinf(static_cast<float>(s) * 9.73f) * 43758.5453f);

            // Arched granite roadway (top surface at archY + 0.90f!)
            mb.addTiltedBoxZ({cx, yMid + 0.45f, 0.0f}, {segLen * 0.53f, 0.45f, deckHalfZ}, rotZ, stoneDeck * shade, 2.0f, 0.0f, 0.78f, 1.0f);
            // Arched underside masonry vault trim
            mb.addTiltedBoxZ({cx, yMid - 0.10f, 0.0f}, {segLen * 0.53f, 0.18f, deckHalfZ - 0.18f}, rotZ, stoneDark, 2.0f, 0.0f, 0.66f, 0.88f);

            // Curved stone parapets & beveled coping caps on BOTH sides (top at archY + 1.85f = exact bridgeRailTopYLocal!)
            for (int side = -1; side <= 1; side += 2) {
                float rz = side * railZ;
                mb.addTiltedBoxZ({cx, yMid + 1.32f, rz}, {segLen * 0.53f, 0.42f, 0.24f}, rotZ, stoneWall * shade, 2.0f, 0.0f, 0.80f, 0.98f);
                mb.addTiltedBoxZ({cx, yMid + 1.79f, rz}, {segLen * 0.54f, 0.06f, 0.28f}, rotZ, stoneCap * shade, 2.0f, 0.0f, 0.88f, 1.0f);
            }
        }

        // Heavy stone abutment piers plunging into riverbed
        static const float kPierX[2] = {-6.6f, 6.6f};
        for (int xi = 0; xi < 2; ++xi) {
            float px = kPierX[xi];
            float pyTop = archY(px) + 0.35f;
            mb.addBox({px, 0.5f * (-2.8f + pyTop), 0.0f}, {1.65f, 0.5f * (pyTop - (-2.8f)), deckHalfZ + 0.18f}, stoneDark, 2.0f, 0.0f, 0.68f, 0.92f);
        }

        // 4 carved stone corner bollards framing bridge entrances
        static const float kBollardX[2] = {-8.6f, 8.6f};
        for (int xi = 0; xi < 2; ++xi) {
            float bx = kBollardX[xi];
            float by = archY(bx);
            for (int side = -1; side <= 1; side += 2) {
                float bz = side * railZ;
                mb.addBox({bx, by + 1.48f, bz}, {0.34f, 0.62f, 0.34f}, stoneWall, 2.0f, 0.0f, 0.78f, 0.98f);
                mb.addBox({bx, by + 2.15f, bz}, {0.38f, 0.08f, 0.38f}, stoneCap, 2.0f, 0.0f, 0.90f, 1.0f);
            }
        }
        lib.meshes[MESH_BRIDGE_STONE] = mb.finalize(arena);
    }

    // MESH_RUIN_PILLAR (80): Valheim Standing Runestone ("Runsten") with craggy Nordic granite, moss & glowing crimson Elder Futhark runes
    {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 4200, 15000);
        const Vec3 granD{0.34f, 0.37f, 0.40f};
        const Vec3 granM{0.42f, 0.45f, 0.47f};
        const Vec3 slabC{0.27f, 0.30f, 0.34f};
        const Vec3 mossC{0.18f, 0.39f, 0.14f};
        const Vec3 runeCol{0.96f, 0.22f, 0.11f};

        // 4 mossy foundation boulders grounding the monolith firmly into the terrain
        mb.addCragRock({-0.68f, 0.08f,  0.34f}, 0.56f, 0.42f, 0.48f, granD, 301u, 0.35f);
        mb.addCragRock({ 0.66f, 0.06f, -0.28f}, 0.52f, 0.38f, 0.46f, granD, 307u, 0.30f);
        mb.addCragRock({-0.25f, 0.05f, -0.52f}, 0.62f, 0.36f, 0.44f, granD * 0.94f, 311u, 0.25f);
        mb.addCragRock({ 0.28f, 0.04f,  0.50f}, 0.54f, 0.34f, 0.42f, granD * 0.96f, 313u, 0.30f);

        // Tall tapering rough-hewn granite monolith (3 stacked cleaved tiers)
        mb.addCragRock({ 0.00f, 1.05f, 0.00f}, 0.86f, 1.45f, 0.54f, granD, 317u, 0.0f);
        mb.addCragRock({-0.06f, 2.55f, 0.02f}, 0.78f, 1.25f, 0.48f, granM, 331u, 0.0f);
        mb.addCragRock({ 0.04f, 3.85f,-0.02f}, 0.54f, 0.88f, 0.38f, granM, 337u, 0.0f);

        // Chiseled dark-slate rune face tablet cleanly facing both +Z and -Z
        mb.addBox({0.0f, 2.28f, 0.0f}, {0.36f, 1.24f, 0.46f}, slabC, 2.0f, 0.0f, 0.82f, 0.96f);
        // Subtle carved granite frame borders on front & back
        mb.addBox({-0.38f, 2.28f, 0.0f}, {0.06f, 1.28f, 0.50f}, granD * 0.85f, 2.0f);
        mb.addBox({ 0.38f, 2.28f, 0.0f}, {0.06f, 1.28f, 0.50f}, granD * 0.85f, 2.0f);
        mb.addBox({ 0.00f, 3.54f, 0.0f}, {0.42f, 0.07f, 0.50f}, granD * 0.85f, 2.0f);

        // 3 vertical glowing crimson Elder Futhark runes (ᛉ, ᛟ, ᛏ) on BOTH front (+Z) and back (-Z) faces
        const int glyphs[3] = {0, 2, 1};
        for (int s = -1; s <= 1; s += 2) {
            float sz = static_cast<float>(s);
            Vec3 nrm{0.0f, 0.0f, sz};
            Vec3 rgt{sz, 0.0f, 0.0f};
            for (int g = 0; g < 3; ++g) {
                float gy = 3.05f - g * 0.78f;
                mb.addElderFutharkRune({0.0f, gy, sz * 0.465f}, rgt, {0.0f, 1.0f, 0.0f}, nrm, 0.56f, glyphs[g], runeCol, 5.0f);
            }
        }

        // Lush Valheim moss cushions draped on shoulder & base crevices
        mb.addSphere({-0.38f, 3.62f,  0.04f}, 0.46f, 0.24f, 0.36f, 5, 8, mossC, 1.0f, 0.0f, 0.18f, 347u);
        mb.addSphere({ 0.18f, 4.30f, -0.05f}, 0.34f, 0.18f, 0.28f, 5, 8, mossC * 1.08f, 1.0f, 0.0f, 0.18f, 349u);
        mb.addSphere({-0.55f, 0.38f,  0.42f}, 0.42f, 0.22f, 0.34f, 5, 8, mossC * 0.92f, 1.0f, 0.0f, 0.18f, 353u);
        lib.meshes[MESH_RUIN_PILLAR] = mb.finalize(arena);
    }

    // MESH_RUIN_ARCH (81): Valheim Viking Dolmen & Runic Portal Archway
    {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 7600, 29000);
        const Vec3 granD{0.33f, 0.36f, 0.39f};
        const Vec3 granM{0.43f, 0.46f, 0.47f};
        const Vec3 slabC{0.26f, 0.29f, 0.33f};
        const Vec3 oakC{0.25f, 0.17f, 0.11f};
        const Vec3 ironC{0.20f, 0.22f, 0.25f};
        const Vec3 mossC{0.18f, 0.38f, 0.14f};
        const Vec3 runeCol{0.96f, 0.22f, 0.11f};
        const Vec3 emberCol{1.0f, 0.44f, 0.14f};

        // Two massive tapering craggy granite monolith pillars leaning subtly inward
        const int leftGlyphs[3]  = {5, 0, 1}; // ᚠ ᛉ ᛏ
        const int rightGlyphs[3] = {3, 2, 4}; // ᚨ ᛟ ᛊ
        for (int side = -1; side <= 1; side += 2) {
            float sx = static_cast<float>(side);
            float px = sx * 2.55f;
            uint32_t sd = (side < 0) ? 401u : 461u;

            // Grounding skirt boulders around pillar foot
            mb.addCragRock({px - sx * 0.68f, 0.05f,  0.48f}, 0.72f, 0.56f, 0.64f, granD, sd + 1u, 0.35f);
            mb.addCragRock({px + sx * 0.45f, 0.02f, -0.58f}, 0.68f, 0.52f, 0.60f, granD * 0.94f, sd + 3u, 0.30f);
            mb.addCragRock({px - sx * 0.18f, 0.00f,  0.76f}, 0.58f, 0.42f, 0.52f, granD * 0.96f, sd + 5u, 0.32f);

            // 3 stacked cleaved granite tiers (sunk to y=-0.45, rising to y=5.15)
            mb.addCragRock({px,              0.95f, 0.00f}, 1.06f, 1.48f, 0.94f, granD, sd + 7u, 0.0f);
            mb.addCragRock({px - sx * 0.07f, 2.72f, 0.02f}, 0.96f, 1.38f, 0.86f, granM, sd + 11u, 0.0f);
            mb.addCragRock({px - sx * 0.14f, 4.25f,-0.02f}, 0.90f, 1.02f, 0.82f, granM, sd + 13u, 0.45f);

            // Chiseled dark-granite rune panel facing both +Z and -Z
            float rpx = px - sx * 0.07f;
            mb.addBox({rpx, 2.68f, 0.0f}, {0.42f, 1.48f, 0.84f}, slabC, 2.0f, 0.0f, 0.80f, 0.95f);
            const int* gl = (side < 0) ? leftGlyphs : rightGlyphs;
            for (int f = -1; f <= 1; f += 2) {
                float fz = static_cast<float>(f);
                Vec3 nrm{0.0f, 0.0f, fz};
                Vec3 rgt{fz, 0.0f, 0.0f};
                for (int g = 0; g < 3; ++g) {
                    mb.addElderFutharkRune({rpx, 3.60f - g * 0.90f, fz * 0.845f}, rgt, {0.0f, 1.0f, 0.0f}, nrm, 0.62f, gl[g], runeCol, 5.0f);
                }
            }

            // Weathered Viking tarred-oak corbel beam + iron collar strap + diagonal knee brace
            mb.addBox({px - sx * 0.22f, 4.78f, 0.0f}, {1.05f, 0.22f, 0.96f}, oakC, 3.0f);
            mb.addBox({px - sx * 0.20f, 4.78f, 0.0f}, {0.14f, 0.26f, 1.00f}, ironC, 2.0f);
            mb.addOrientedBox({px - sx * 0.82f, 4.22f, 0.0f}, {0.68f, 0.14f, 0.18f},
                              normalize({-sx * 0.72f, 0.69f, 0.0f}), {0.0f, 0.0f, 1.0f}, normalize({sx * 0.69f, 0.72f, 0.0f}), oakC, 3.0f);

            // Sweeping Norse dragon-prow/horn timber finials rising outward from lintel ends
            mb.addOrientedBox({sx * 3.72f, 6.28f, 0.0f}, {0.82f, 0.18f, 0.20f},
                              normalize({sx * 0.78f, 0.62f, 0.0f}), {0.0f, 0.0f, 1.0f}, normalize({-sx * 0.62f, 0.78f, 0.0f}), oakC, 3.0f);
            mb.addOrientedBox({sx * 4.28f, 6.98f, 0.0f}, {0.58f, 0.13f, 0.15f},
                              normalize({sx * 0.44f, 0.90f, 0.0f}), {0.0f, 0.0f, 1.0f}, normalize({-sx * 0.90f, 0.44f, 0.0f}), oakC * 0.92f, 3.0f);
            mb.addBox({sx * 3.45f, 6.02f, 0.0f}, {0.16f, 0.26f, 0.24f}, ironC, 2.0f);

            // Two low iron-ringed Viking stone hearth braziers flanking inner pillar bases
            float bx = sx * 1.62f, bz = 0.65f;
            mb.addCylinder({bx, 0.0f, bz}, 0.46f, 0.54f, 0.48f, 10, granD, granM, 2.0f, 0, 0, true, true);
            mb.addCylinder({bx, 0.36f, bz}, 0.56f, 0.56f, 0.10f, 10, ironC, ironC, 2.0f, 0, 0, true, true);
            mb.addSphere({bx, 0.50f, bz}, 0.36f, 0.16f, 0.36f, 5, 8, emberCol, 5.0f, 0.0f, 0.14f, sd + 23u);

            // Moss draping at pillar base
            mb.addSphere({px - sx * 0.45f, 0.48f, 0.72f}, 0.55f, 0.26f, 0.42f, 5, 8, mossC, 1.0f, 0.0f, 0.18f, sd + 29u);
        }

        // Heavy overhanging craggy granite dolmen lintel/capstone (3 interlocking slabs)
        mb.addCragRock({-2.05f, 5.56f,  0.04f}, 1.98f, 0.78f, 1.18f, granD, 503u, 0.55f);
        mb.addCragRock({ 0.00f, 5.72f, -0.02f}, 2.15f, 0.88f, 1.28f, granM, 509u, 0.60f);
        mb.addCragRock({ 2.05f, 5.56f, -0.04f}, 1.98f, 0.78f, 1.18f, granD, 521u, 0.55f);

        // Central carved Runic Keystone slab with prominent glowing crimson Bindrune (glyph 6) on both sides
        mb.addBox({0.0f, 5.66f, 0.0f}, {0.92f, 0.82f, 1.16f}, slabC, 2.0f, 0.0f, 0.82f, 0.98f);
        mb.addBox({0.0f, 6.48f, 0.0f}, {1.00f, 0.09f, 1.22f}, granD * 0.85f, 2.0f);
        for (int f = -1; f <= 1; f += 2) {
            float fz = static_cast<float>(f);
            mb.addElderFutharkRune({0.0f, 5.66f, fz * 1.165f}, {fz, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, fz}, 0.92f, 6, runeCol, 5.0f);
        }

        // Thick olive-emerald moss blankets across dolmen crown
        mb.addSphere({-1.65f, 6.18f,  0.18f}, 1.15f, 0.34f, 0.78f, 5, 10, mossC, 1.0f, 0.0f, 0.18f, 523u);
        mb.addSphere({ 1.45f, 6.12f, -0.14f}, 1.28f, 0.36f, 0.82f, 5, 10, mossC * 1.06f, 1.0f, 0.0f, 0.18f, 541u);
        mb.addSphere({-0.12f, 6.58f,  0.08f}, 0.72f, 0.24f, 0.56f, 5, 8, mossC * 0.95f, 1.0f, 0.0f, 0.18f, 547u);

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

    // MESH_STONE_ARCH (83): Monumental Valheim Megalithic Archway ("Stenvalvet" / "Soltemplet")
    {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 7600, 29000);
        const Vec3 granD{0.35f, 0.39f, 0.41f};
        const Vec3 granM{0.44f, 0.47f, 0.48f};
        const Vec3 slabC{0.26f, 0.29f, 0.33f};
        const Vec3 mossC{0.18f, 0.40f, 0.14f};
        const Vec3 runeCol{0.96f, 0.22f, 0.11f};

        constexpr int SEG = 12;
        for (int i = 0; i <= SEG; ++i) {
            float t = static_cast<float>(i) / SEG;
            float a = t * PI;
            float x = m_cosf(a) * 14.0f;
            float y = m_sinf(a) * 16.5f;
            float sx = (i == 0 || i == SEG) ? 4.4f : 3.25f;
            float sy = (i == SEG / 2) ? 2.85f : 3.35f;
            Vec3 col = (i & 1) ? granM : granD;
            mb.addCragRock({x, y, 0}, sx, sy, 4.15f, col, 601u + i * 11u, (i == SEG / 2 ? 0.55f : 0.0f));
            if (i == 0 || i == SEG) {
                // Stepped megalithic buttress boulders anchoring each foot
                float sgn = (i == 0) ? 1.0f : -1.0f;
                mb.addCragRock({x + sgn * 3.1f, -0.4f,  1.8f}, 2.8f, 2.5f, 2.6f, granD * 0.92f, 641u + i * 7u, 0.35f);
                mb.addCragRock({x + sgn * 2.5f, -0.6f, -2.0f}, 2.6f, 2.2f, 2.4f, granD * 0.95f, 653u + i * 7u, 0.30f);
            } else if (i >= 2 && i <= SEG - 2 && (i % 2 == 0)) {
                mb.addSphere({x, y + sy * 0.86f, (i & 2) ? 0.45f : -0.45f}, 2.1f, 0.72f, 1.9f, 5, 8, mossC, 1.0f, 0.0f, 0.18f, 661u + i * 5u);
            }
        }
        // Central carved Bindrune keystone slab facing both sides
        mb.addBox({0.0f, 16.4f, 0.0f}, {2.3f, 2.1f, 3.65f}, slabC, 2.0f, 0.0f, 0.82f, 0.98f);
        for (int f = -1; f <= 1; f += 2) {
            float fz = static_cast<float>(f);
            mb.addElderFutharkRune({0.0f, 16.4f, fz * 3.66f}, {fz, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, fz}, 2.15f, 6, runeCol, 5.0f);
        }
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
    // MESH_SHRINE_CAIRN (86): Valheim Viking Runic Altar & Hearth ("Offeraltare" / "Runröse")
    {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 4800, 18000);
        const Vec3 granD{0.34f, 0.37f, 0.40f};
        const Vec3 granM{0.44f, 0.47f, 0.49f};
        const Vec3 slabC{0.25f, 0.28f, 0.32f};
        const Vec3 ironC{0.19f, 0.21f, 0.24f};
        const Vec3 mossC{0.18f, 0.39f, 0.14f};
        const Vec3 runeCol{0.96f, 0.22f, 0.11f};
        const Vec3 emberCol{1.0f, 0.46f, 0.14f};

        // Stepped circular dark-granite dais slab + 8 rough-hewn cleaved fieldstones encircling it
        mb.addCylinder({0, 0.0f, 0}, 1.85f, 1.72f, 0.28f, 14, granD, slabC, 2.0f, 0, 0, true, true);
        for (int i = 0; i < 8; ++i) {
            float a = i * (TWO_PI / 8.0f) + 0.15f;
            float sa, ca; m_sincosf(a, sa, ca);
            float rad = 1.56f + ((i & 1) ? 0.10f : -0.06f);
            mb.addCragRock({ca * rad, 0.26f, sa * rad}, 0.56f, 0.42f + (i % 3) * 0.08f, 0.48f, (i & 1) ? granM : granD, 701u + i * 13u, 0.40f);
            if (i % 2 == 0) {
                mb.addSphere({ca * (rad + 0.15f), 0.34f, sa * (rad + 0.15f)}, 0.36f, 0.18f, 0.30f, 5, 8, mossC, 1.0f, 0.0f, 0.18f, 751u + i * 7u);
            }
        }

        // Central Viking altar pedestal (cleaved stone core + flat chiseled altar table)
        mb.addCragRock({0.0f, 0.58f, 0.0f}, 0.92f, 0.62f, 0.78f, granD, 761u, 0.55f);
        mb.addBox({0.0f, 0.88f, 0.0f}, {0.98f, 0.18f, 0.82f}, slabC, 2.0f, 0.0f, 0.80f, 0.98f);

        // Glowing crimson runes on front & back faces of the altar slab
        mb.addElderFutharkRune({0.0f, 0.88f,  0.825f}, { 1.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f,  1.0f}, 0.28f, 2, runeCol, 5.0f);
        mb.addElderFutharkRune({0.0f, 0.88f, -0.825f}, {-1.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, -1.0f}, 0.28f, 0, runeCol, 5.0f);

        // Short carved standing waystone at rear edge (-Z) with Bindrune
        mb.addCragRock({0.0f, 1.48f, -0.52f}, 0.56f, 0.74f, 0.28f, granM, 773u, 0.0f);
        mb.addBox({0.0f, 1.48f, -0.44f}, {0.30f, 0.44f, 0.18f}, slabC, 2.0f);
        mb.addElderFutharkRune({0.0f, 1.48f, -0.255f}, {1.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 1.0f}, 0.42f, 6, runeCol, 5.0f);

        // Iron-rimmed stone fire-bowl filled with glowing amber-crimson embers at y ~ 1.25
        mb.addCylinder({0.0f, 1.06f, 0.16f}, 0.46f, 0.56f, 0.22f, 10, ironC, ironC, 2.0f, 0, 0, true, true);
        mb.addSphere({0.0f, 1.26f, 0.16f}, 0.40f, 0.20f, 0.40f, 5, 10, emberCol, 5.0f, 0.0f, 0.16f, 787u);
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

    // 3 Faintly Glittering Slow Spiraling Updrafts ("uppåtvindar") synced via getUpdraftSite!
    {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 2400, 7200);
        constexpr int RIBBONS = 4;
        constexpr int SEGS = 28;
        constexpr float HEIGHT = 56.0f;
        for (int s = 0; s < 3; ++s) {
            float bx = 0.0f, bz = 0.0f;
            getUpdraftSite(getActiveRealm(), s, bx, bz);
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

    // MESH_ANCIENT_RELIC (117): Valheim Carved Viking Sun-Wheel Stone Ring ("Solkors-sten")
    {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 6000, 22000);
        const Vec3 granD{0.31f, 0.35f, 0.37f};
        const Vec3 granM{0.41f, 0.44f, 0.46f};
        const Vec3 slabC{0.25f, 0.28f, 0.32f};
        const Vec3 mossC{0.18f, 0.42f, 0.15f};
        const Vec3 runeCol{0.96f, 0.22f, 0.11f};

        // Craggy mossy granite mound + 4 perimeter offering stones
        mb.addCragRock({0.0f, 0.48f, 0.0f}, 2.15f, 1.05f, 1.55f, granD, 809u, 0.50f);
        for (int i = 0; i < 4; ++i) {
            float a = i * HALF_PI + 0.55f;
            float sa, ca; m_sincosf(a, sa, ca);
            mb.addCragRock({ca * 1.95f, 0.18f, sa * 1.45f}, 0.58f, 0.44f, 0.50f, granM, 821u + i * 11u, 0.35f);
        }
        // Tapered cleaved granite pedestal shaft
        mb.addCragRock({-0.08f, 1.55f, 0.0f}, 0.92f, 1.15f, 0.62f, granD, 829u, 0.0f);
        mb.addCragRock({ 0.02f, 2.65f, 0.0f}, 0.72f, 0.85f, 0.52f, granM, 839u, 0.0f);

        // Rugged Viking Sun-Cross Stone Ring (14 cleaved granite segments around {0, 3.85, 0})
        Vec3 rc{0.0f, 3.85f, 0.0f};
        constexpr int RSEGS = 14;
        for (int i = 0; i < RSEGS; ++i) {
            float a = static_cast<float>(i) / RSEGS * TWO_PI;
            Vec3 segC = rc + Vec3{0.0f, m_sinf(a) * 1.05f, m_cosf(a) * 1.05f};
            mb.addCragRock(segC, 0.38f, 0.32f, 0.34f, (i & 1) ? granM : granD, 853u + i * 7u, 0.0f);
        }
        // 4 sturdy inner stone cross-spokes meeting a central glowing crimson rune hub boss
        mb.addOrientedBox(rc, {0.22f, 0.98f, 0.18f}, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}, slabC, 2.0f);
        mb.addOrientedBox(rc, {0.22f, 0.18f, 0.98f}, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}, slabC, 2.0f);
        mb.addBox(rc, {0.29f, 0.34f, 0.34f}, slabC, 2.0f);
        // Glowing crimson rune hub & cardinal ring emblems on +X and -X faces
        for (int s = -1; s <= 1; s += 2) {
            float sx = static_cast<float>(s);
            Vec3 nrm{sx, 0.0f, 0.0f};
            Vec3 rgt{0.0f, 0.0f, -sx};
            mb.addElderFutharkRune(rc + Vec3{sx * 0.295f, 0.0f, 0.0f}, rgt, {0, 1, 0}, nrm, 0.44f, 6, runeCol, 5.0f);
            mb.addElderFutharkRune(rc + Vec3{sx * 0.36f, 1.05f, 0.0f}, rgt, {0, 1, 0}, nrm, 0.28f, 1, runeCol, 5.0f);
            mb.addElderFutharkRune(rc + Vec3{sx * 0.36f,-1.05f, 0.0f}, rgt, {0, 1, 0}, nrm, 0.28f, 2, runeCol, 5.0f);
        }
        // Lush Valheim moss cushions draped over mound & crown
        mb.addSphere({ 0.95f, 1.25f,  0.85f}, 0.78f, 0.44f, 0.68f, 5, 8, mossC, 1.0f, 0.08f, 0.18f, 881u);
        mb.addSphere({-0.90f, 1.10f, -0.70f}, 0.84f, 0.48f, 0.72f, 5, 8, mossC * 0.92f, 1.0f, 0.08f, 0.18f, 883u);
        mb.addSphere({ 0.00f, 4.98f,  0.00f}, 0.56f, 0.28f, 0.54f, 5, 8, mossC * 1.08f, 1.0f, 0.08f, 0.16f, 887u);
        lib.meshes[MESH_ANCIENT_RELIC] = mb.finalize(arena);
    }

    // MESH_VIKING_MENHIR (150): Valheim Tall Crooked Standing Stone ("Bautasten")
    {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 3800, 14000);
        const Vec3 granD{0.33f, 0.36f, 0.39f};
        const Vec3 granM{0.43f, 0.46f, 0.47f};
        const Vec3 slabC{0.26f, 0.29f, 0.33f};
        const Vec3 mossC{0.18f, 0.39f, 0.14f};
        const Vec3 runeCol{0.96f, 0.22f, 0.11f};

        // 3 mossy base stones anchoring monolith cleanly into hillside terrain
        mb.addCragRock({-0.58f, 0.02f,  0.32f}, 0.58f, 0.44f, 0.50f, granD, 907u, 0.35f);
        mb.addCragRock({ 0.55f, 0.00f, -0.34f}, 0.54f, 0.40f, 0.48f, granD * 0.93f, 911u, 0.30f);
        mb.addCragRock({ 0.04f,-0.04f, -0.62f}, 0.60f, 0.38f, 0.44f, granD * 0.95f, 919u, 0.28f);

        // Tall (~5.5m) narrow, organically leaning/curved rough Nordic granite spire (sunk to y=-0.50)
        mb.addCragRock({ 0.00f, 0.95f, 0.00f}, 0.88f, 1.55f, 0.58f, granD, 929u, 0.0f);
        mb.addCragRock({ 0.08f, 2.75f, 0.14f}, 0.72f, 1.48f, 0.46f, granM, 937u, 0.0f);
        mb.addCragRock({ 0.14f, 4.45f, 0.34f}, 0.44f, 1.18f, 0.32f, granM, 941u, 0.0f);

        // Single chiseled stone rune face halfway up +Z bearing glowing crimson Elder Futhark rune (ᛊ)
        mb.addBox({0.06f, 2.48f, 0.20f}, {0.32f, 0.62f, 0.38f}, slabC, 2.0f, 0.0f, 0.82f, 0.96f);
        mb.addElderFutharkRune({0.06f, 2.48f, 0.585f}, {1.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 1.0f}, 0.74f, 4, runeCol, 5.0f);

        // Thick olive-emerald moss draped over sloping upper back & base
        mb.addSphere({-0.06f, 3.85f, -0.06f}, 0.50f, 0.28f, 0.38f, 5, 8, mossC, 1.0f, 0.0f, 0.18f, 947u);
        mb.addSphere({ 0.12f, 5.05f,  0.24f}, 0.32f, 0.22f, 0.26f, 5, 8, mossC * 1.08f, 1.0f, 0.0f, 0.18f, 953u);
        mb.addSphere({-0.42f, 0.36f,  0.42f}, 0.44f, 0.24f, 0.34f, 5, 8, mossC * 0.92f, 1.0f, 0.0f, 0.18f, 967u);
        lib.meshes[MESH_VIKING_MENHIR] = mb.finalize(arena);
    }

    // Lush Painterly Bush
    {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 1200, 3200);
        mb.addFoliageCloud({0, 0.55f, 0}, 1.08f, 0.72f, 0.98f, {0.10f, 0.29f, 0.11f}, {0.29f, 0.56f, 0.16f}, 0.35f, 211u);
        lib.meshes[MESH_BUSH] = mb.finalize(arena);
    }

    // Mysterious, Darker, Craggy, Winding Mountain Cave ("Tvillinggrottan", x in [-24..+24], buried under mountain ridge!)
    {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 3800, 12000);
        constexpr int RINGS = 22;
        constexpr int SEGS = 20;
        constexpr float X0 = -24.0f, X1 = 24.0f;

        auto tunnelPt = [&](int ri, int si, bool outer, Vec3& outP, Vec3& outN) {
            float tx = static_cast<float>(ri) / (RINGS - 1);
            float x = m_lerp(X0, X1, tx);
            float cz = caveLocalZ(x);
            float a = static_cast<float>(si) / SEGS * TWO_PI;
            float sa, ca; m_sincosf(a, sa, ca);
            float swell = m_sinf(tx * PI);
            float rockJOuter = (fbm2(x * 0.14f + sa * 2.3f, ca * 2.5f + 5.7f, 3) - 0.45f) * 3.2f;
            float rockJInner = (fbm2(x * 0.28f + sa * 3.4f, ca * 3.1f + 2.1f, 3) - 0.50f) * 1.25f;

            // Outer overburden swells into a full 22-25m mountain ridge seamlessly arching over the cave & hugging both portals!
            float w = outer ? (10.5f + swell * 13.0f + rockJOuter) : m_clampf(4.25f + rockJInner, 3.65f, 4.95f);
            float h = outer ? (8.6f + swell * 17.5f + rockJOuter * 0.85f) : m_clampf(4.65f + rockJInner * 0.85f, 4.05f, 5.45f);
            float cy = outer ? (3.2f + swell * 4.5f) : 2.55f;
            float y = cy + sa * h;
            float z = cz + ca * w;
            float floorY = outer ? -3.8f : -0.25f;
            if (y < floorY) y = floorY;
            outP = {x, y, z};
            outN = outer ? normalize({0.0f, sa, ca}) : normalize({0.0f, -sa, -ca});
            if (y <= floorY + 0.02f) outN = outer ? Vec3{0, -1, 0} : Vec3{0, 1, 0};
        };

        // 1. Outer mountain-ridge rock shell (cool Everest slate on +Z flank, dark basalt on -Z flank)
        uint32_t outerStart = mb.verts.count;
        uint32_t outerIdx = mb.indices.count;
        for (int r = 0; r < RINGS; ++r) {
            for (int s = 0; s < SEGS; ++s) {
                Vec3 p, n; tunnelPt(r, s, true, p, n);
                float shade = 0.78f + 0.28f * fbm2(p.x * 0.14f + 2.0f, p.z * 0.18f + p.y * 0.16f, 3);
                float sideMix = m_smoothstep(-4.0f, 4.0f, p.z - caveLocalZ(p.x));
                Vec3 col = lerp({0.17f, 0.15f, 0.15f}, {0.30f, 0.36f, 0.43f}, sideMix) * shade;
                if (p.y > 14.0f) col = lerp(col, {0.56f, 0.64f, 0.72f}, m_smoothstep(14.0f, 22.0f, p.y) * 0.5f * sideMix);
                mb.addV(p, n, col, 2.0f, 0.0f, m_clampf(0.62f + (p.y + 2.0f) * 0.025f, 0.48f, 1.0f));
            }
        }
        for (int r = 0; r < RINGS - 1; ++r) {
            for (int s = 0; s < SEGS; ++s) {
                int ns = (s + 1) % SEGS;
                uint32_t o0 = outerStart + r * SEGS;
                uint32_t o1 = outerStart + (r + 1) * SEGS;
                mb.addQuad(o0 + s, o1 + s, o1 + ns, o0 + ns);
            }
        }
        mb.computeSmoothNormals(outerStart, outerIdx);

        // 2. Dark moody craggy inner cavern shell
        uint32_t innerStart = mb.verts.count;
        uint32_t innerIdx = mb.indices.count;
        for (int r = 0; r < RINGS; ++r) {
            for (int s = 0; s < SEGS; ++s) {
                Vec3 p, n; tunnelPt(r, s, false, p, n);
                float shade = 0.68f + 0.32f * fbm2(p.x * 0.32f, p.z * 0.38f + p.y * 0.25f, 3);
                Vec3 col = Vec3{0.11f, 0.12f, 0.15f} * shade;
                mb.addV(p, n, col, 2.0f, 0.0f, 0.65f);
            }
        }
        for (int r = 0; r < RINGS - 1; ++r) {
            for (int s = 0; s < SEGS; ++s) {
                int ns = (s + 1) % SEGS;
                uint32_t i0 = innerStart + r * SEGS;
                uint32_t i1 = innerStart + (r + 1) * SEGS;
                mb.addQuad(i0 + s, i0 + ns, i1 + ns, i1 + s);
            }
        }
        mb.computeSmoothNormals(innerStart, innerIdx);

        // 3. Front portal rim (x = -24, normal -X)
        uint32_t fOut = mb.verts.count;
        for (int s = 0; s < SEGS; ++s) {
            Vec3 p, n; tunnelPt(0, s, true, p, n);
            mb.addV(p, {-1, 0, 0}, {0.20f, 0.21f, 0.24f}, 2.0f, 0.0f, 0.78f);
        }
        uint32_t fIn = mb.verts.count;
        for (int s = 0; s < SEGS; ++s) {
            Vec3 p, n; tunnelPt(0, s, false, p, n);
            mb.addV(p, {-1, 0, 0}, {0.13f, 0.14f, 0.16f}, 2.0f, 0.0f, 0.72f);
        }
        for (int s = 0; s < SEGS; ++s) {
            int ns = (s + 1) % SEGS;
            mb.addQuad(fOut + s, fOut + ns, fIn + ns, fIn + s);
        }

        // 4. Back portal rim (x = +24, normal +X)
        uint32_t bOut = mb.verts.count;
        for (int s = 0; s < SEGS; ++s) {
            Vec3 p, n; tunnelPt(RINGS - 1, s, true, p, n);
            mb.addV(p, {1, 0, 0}, {0.20f, 0.21f, 0.24f}, 2.0f, 0.0f, 0.78f);
        }
        uint32_t bIn = mb.verts.count;
        for (int s = 0; s < SEGS; ++s) {
            Vec3 p, n; tunnelPt(RINGS - 1, s, false, p, n);
            mb.addV(p, {1, 0, 0}, {0.13f, 0.14f, 0.16f}, 2.0f, 0.0f, 0.72f);
        }
        for (int s = 0; s < SEGS; ++s) {
            int ns = (s + 1) % SEGS;
            mb.addQuad(bOut + s, bIn + s, bIn + ns, bOut + ns);
        }

        // Hanging rock stalactites, edge stalagmites & dim mystical cyan/amber crystals hugging the curved walls!
        for (int i = 0; i < 9; ++i) {
            float fx = m_lerp(-19.5f, 19.5f, static_cast<float>(i) / 8.0f);
            float fz = caveLocalZ(fx);
            float off = (i & 1) ? 1.55f : -1.55f;
            // Hanging stalactite (watertight capsule tapering down from ceiling)
            mb.addCapsule({fx, 6.2f, fz + off}, {fx, 4.15f + (i % 3) * 0.25f, fz + off}, 0.42f, 0.06f, 6, 3, {0.14f, 0.15f, 0.19f}, {0.18f, 0.20f, 0.24f}, 2.0f);
            // Edge stalagmite tucked clear of the center path
            float side = (i & 1) ? -3.45f : 3.45f;
            mb.addCapsule({fx + 0.8f, -0.35f, fz + side}, {fx + 0.8f, 1.35f + (i % 2) * 0.45f, fz + side}, 0.48f, 0.10f, 6, 3, {0.12f, 0.13f, 0.16f}, {0.17f, 0.18f, 0.22f}, 2.0f);
            // Subtle mystical glowing crystal cluster (alternating cyan-blue & warm amber)
            if (i % 2 == 0) {
                Vec3 cCol = (i % 4 == 0) ? Vec3{0.24f, 0.62f, 0.85f} : Vec3{0.85f, 0.52f, 0.16f};
                float cSide = (i % 4 == 0) ? 3.55f : -3.55f;
                mb.addCapsule({fx, 0.15f, fz + cSide}, {fx, 1.05f, fz + cSide * 0.94f}, 0.18f, 0.04f, 6, 3, cCol * 0.7f, cCol, 5.0f);
                mb.addCapsule({fx + 0.26f, 0.10f, fz + cSide}, {fx + 0.34f, 0.72f, fz + cSide * 0.95f}, 0.13f, 0.03f, 6, 3, cCol * 0.6f, cCol * 0.9f, 5.0f);
            }
        }
        lib.meshes[MESH_CAVE_TUNNEL] = mb.finalize(arena);
    }

    // MESH_TROLL_COTTAGE (133): crooked mossy stone/turf deep-forest troll dwelling with round glowing door & mushrooms!
    {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 16000, 48000);
        // Craggy stone foundation ring of mossy boulders
        for (int i = 0; i < 8; ++i) {
            float a = i * (TWO_PI / 8.0f);
            float sa, ca; m_sincosf(a, sa, ca);
            mb.addCragRock({ca * 2.55f, 0.42f, sa * 2.40f}, 0.92f, 0.68f, 0.84f, {0.31f, 0.36f, 0.30f}, 401u + i * 19u, 0.0f, 2.0f, 6, 8);
        }
        // Squat curved plaster-and-cobble walls (capped solidly & sunk into terrain so slopes never expose gaps)
        mb.addCylinder({0, -0.65f, 0}, 2.75f, 2.48f, 3.30f, 14, {0.42f, 0.36f, 0.28f}, {0.54f, 0.46f, 0.34f}, 11.0f, 0, 0, true, true);
        // Gnarled timber framing beams
        for (int i = 0; i < 6; ++i) {
            float a = i * (TWO_PI / 6.0f) + 0.2f;
            float sa, ca; m_sincosf(a, sa, ca);
            mb.addCapsule({ca * 2.76f, 0.25f, sa * 2.76f}, {ca * 2.44f, 2.75f, sa * 2.44f}, 0.18f, 0.14f, 7, 4, {0.22f, 0.15f, 0.10f}, {0.26f, 0.18f, 0.12f}, 12.0f);
        }
        // Lush overhanging rounded mossy carpet roof dome (dedicated cottage moss shader mat=14)
        mb.addSphere({0.0f, 2.65f, 0.0f}, 3.45f, 2.10f, 3.28f, 9, 14, {0.16f, 0.34f, 0.13f}, 14.0f, 0.12f, 0.16f, 521u);
        mb.addSphere({-1.1f, 3.45f, 0.6f}, 1.65f, 0.95f, 1.45f, 6, 10, {0.20f, 0.40f, 0.15f}, 14.0f, 0.10f, 0.14f, 541u);
        mb.addSphere({ 1.2f, 3.25f,-0.5f}, 1.45f, 0.85f, 1.55f, 6, 10, {0.14f, 0.30f, 0.12f}, 14.0f, 0.10f, 0.14f, 563u);
        // Crooked stone chimney
        mb.addCapsule({1.35f, 3.2f, -0.75f}, {1.62f, 5.25f, -0.92f}, 0.56f, 0.44f, 9, 4, {0.34f, 0.36f, 0.34f}, {0.42f, 0.43f, 0.40f}, 2.0f);
        // Round arched troll door + softly glowing ember porthole window
        mb.addSphere({0.0f, 1.15f, 2.62f}, 0.88f, 1.00f, 0.24f, 6, 10, {0.26f, 0.16f, 0.10f}, 12.0f);
        mb.addSphere({0.0f, 1.15f, 2.74f}, 0.74f, 0.86f, 0.18f, 6, 10, {0.36f, 0.22f, 0.12f}, 12.0f);
        mb.addSphere({0.0f, 1.42f, 2.90f}, 0.26f, 0.26f, 0.08f, 5, 8, {1.0f, 0.74f, 0.34f}, 15.0f);
        // Cozy softly glowing round side windows
        mb.addSphere({-2.05f, 1.65f, 1.65f}, 0.36f, 0.36f, 0.14f, 5, 8, {1.0f, 0.76f, 0.36f}, 15.0f);
        mb.addSphere({ 2.05f, 1.65f, 1.65f}, 0.36f, 0.36f, 0.14f, 5, 8, {1.0f, 0.76f, 0.36f}, 15.0f);
        // Giant red-capped forest mushrooms sprouting beside the doorway
        auto addMushroom = [&](float mx, float mz, float h, float capR) {
            mb.addCapsule({mx, 0.0f, mz}, {mx, h, mz}, capR * 0.26f, capR * 0.18f, 7, 3, {0.86f, 0.80f, 0.68f}, {0.92f, 0.87f, 0.76f}, 6.0f);
            mb.addSphere({mx, h, mz}, capR, capR * 0.56f, capR, 6, 10, {0.78f, 0.18f, 0.14f}, 6.0f);
            mb.addSphere({mx + capR * 0.35f, h + capR * 0.32f, mz + capR * 0.2f}, capR * 0.14f, capR * 0.08f, capR * 0.14f, 4, 6, {0.96f, 0.94f, 0.88f}, 6.0f);
            mb.addSphere({mx - capR * 0.30f, h + capR * 0.30f, mz - capR * 0.25f}, capR * 0.12f, capR * 0.08f, capR * 0.12f, 4, 6, {0.96f, 0.94f, 0.88f}, 6.0f);
        };
        addMushroom(-1.75f, 2.85f, 0.72f, 0.46f);
        addMushroom( 1.90f, 2.70f, 0.56f, 0.38f);
        addMushroom(-2.35f, 2.15f, 0.42f, 0.30f);
        lib.meshes[MESH_TROLL_COTTAGE] = mb.finalize(arena);
    }

    // MESH_GLACIER_SPIRE (134): crystalline faceted Everest glacier ice spire formation (mat=7.0 icy Fresnel)
    {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 1800, 5600);
        mb.addCragRock({0.0f, 0.55f, 0.0f}, 1.85f, 0.95f, 1.65f, {0.42f, 0.74f, 0.96f}, 701u, 0.35f, 7.0f);
        // Cluster of 3 angled crystalline spires using watertight LoftRings
        struct SpireSpec { Vec3 base; Vec3 tip; float rBase; float rMid; };
        const SpireSpec spires[3] = {
            {{ 0.00f, 0.20f,  0.00f}, { 0.42f, 6.60f, -0.25f}, 1.05f, 0.62f},
            {{-1.05f, 0.10f,  0.48f}, {-1.85f, 4.45f,  0.92f}, 0.76f, 0.44f},
            {{ 0.96f, 0.10f, -0.35f}, { 1.72f, 3.85f, -0.78f}, 0.68f, 0.38f},
        };
        for (int i = 0; i < 3; ++i) {
            const SpireSpec& sp = spires[i];
            const MeshBuilder::LoftRing rings[4] = {
                {sp.base, sp.rBase, sp.rBase * 0.92f, sp.rBase * 0.88f, {0.32f, 0.68f, 0.95f}, {0.26f, 0.60f, 0.90f}, 0.0f},
                {lerp(sp.base, sp.tip, 0.38f), sp.rMid * 1.15f, sp.rMid, sp.rMid * 0.92f, {0.56f, 0.84f, 0.99f}, {0.40f, 0.74f, 0.96f}, 0.0f},
                {lerp(sp.base, sp.tip, 0.76f), sp.rMid * 0.56f, sp.rMid * 0.52f, sp.rMid * 0.48f, {0.80f, 0.94f, 1.00f}, {0.66f, 0.88f, 0.99f}, 0.0f},
                {sp.tip, 0.08f, 0.07f, 0.07f, {0.95f, 0.99f, 1.00f}, {0.88f, 0.96f, 1.00f}, 0.0f},
            };
            mb.addLoft(rings, 4, 6, 7.0f, 0.12f, 0.28f, false);
        }
        lib.meshes[MESH_GLACIER_SPIRE] = mb.finalize(arena);
    }
}

void buildChestsAndKnight(MeshLibrary& lib, Arena& arena, Arena& scratch) {
    // Chest Base, Hinged Rounded Lid, Clearer Buried Chest Dirt Mound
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
        mb.init(scratch, 900, 2600);
        // Distinct darker freshly dug mound + ring of 6 pale pebbles + peeking gold-banded chest corner!
        uint32_t mIdx = mb.indices.count;
        mb.addSphere({0, 0.06f, 0}, 1.32f, 0.48f, 1.24f, 8, 12, {0.34f, 0.21f, 0.12f}, 0.0f, 0.0f, 0.15f, 99u);
        mb.computeSmoothNormals(0, mIdx);
        for (int i = 0; i < 6; ++i) {
            float a = i * (TWO_PI / 6.0f) + 0.3f;
            float sa, ca; m_sincosf(a, sa, ca);
            float rad = 0.92f + (i & 1) * 0.18f;
            mb.addSphere({ca * rad, 0.12f, sa * rad}, 0.16f, 0.11f, 0.14f, 5, 7, {0.66f, 0.64f, 0.58f}, 2.0f);
        }
        // Tilted peeking chest corner & gleaming gold strap breaking through the soil!
        mb.addRotatedBox({0.14f, 0.42f, 0.08f}, {0.34f, 0.22f, 0.26f}, -0.32f, 0.42f, {0.48f, 0.28f, 0.13f}, 3.0f);
        mb.addRotatedBox({0.28f, 0.48f, 0.14f}, {0.065f, 0.24f, 0.28f}, -0.32f, 0.42f, {0.98f, 0.80f, 0.24f}, 4.0f);
        mb.addRotatedBox({0.14f, 0.50f, 0.26f}, {0.09f, 0.09f, 0.05f}, -0.32f, 0.42f, {1.00f, 0.88f, 0.34f}, 4.0f);
        lib.meshes[MESH_DIRT_MOUND] = mb.finalize(arena);
    }

    // Gleaming Polished Knight Torso (NO static cape — dynamic Verlet MESH_KNIGHT_CAPE attaches separately; NO backpack!)
    {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 1300, 3200);
        // Sculpted flared royal-blue tunic skirt + tapered waist
        Vec2 skirtProf[5] = { {0.31f, 0.50f}, {0.27f, 0.68f}, {0.21f, 0.80f}, {0.24f, 0.90f}, {0.28f, 1.08f} };
        mb.addLathe(skirtProf, 5, 14, {0,0,0}, {0.14f, 0.33f, 0.68f}, {0.21f, 0.44f, 0.82f}, 6.0f, 0.08f, 0.0f, 1.05f, 0.78f);

        // Bright gleaming polished steel cuirass
        Vec2 chestProf[5] = { {0.22f, 0.84f}, {0.28f, 1.02f}, {0.31f, 1.18f}, {0.25f, 1.32f}, {0.14f, 1.38f} };
        mb.addLathe(chestProf, 5, 14, {0,0,0}, {0.82f, 0.86f, 0.93f}, {0.94f, 0.96f, 1.00f}, 4.0f, 0.0f, 0.0f, 1.08f, 0.76f);

        // Belt, gold collar gorget & buckle
        Vec2 beltProf[3] = { {0.245f, 0.77f}, {0.258f, 0.81f}, {0.245f, 0.85f} };
        mb.addLathe(beltProf, 3, 14, {0,0,0}, {0.36f, 0.24f, 0.12f}, {0.42f, 0.28f, 0.14f}, 3.0f, 0.0f, 0.0f, 1.06f, 0.80f);
        Vec2 collarProf[3] = { {0.20f, 1.30f}, {0.23f, 1.34f}, {0.17f, 1.39f} };
        mb.addLathe(collarProf, 3, 14, {0,0,0}, {0.92f, 0.74f, 0.24f}, {1.00f, 0.88f, 0.38f}, 4.0f, 0.0f, 0.0f, 1.08f, 0.82f);
        mb.addSphere({0, 0.81f, 0.20f}, 0.075f, 0.065f, 0.045f, 5, 8, {0.98f, 0.84f, 0.32f}, 4.0f);

        // Gleaming beveled shoulder pauldrons with gold trim
        mb.addSphere({-0.32f, 1.24f, 0}, 0.17f, 0.14f, 0.19f, 7, 10, {0.90f, 0.93f, 0.98f}, 4.0f);
        mb.addSphere({ 0.32f, 1.24f, 0}, 0.17f, 0.14f, 0.19f, 7, 10, {0.90f, 0.93f, 0.98f}, 4.0f);
        mb.addSphere({-0.34f, 1.18f, 0}, 0.15f, 0.04f, 0.18f, 4, 8, {0.96f, 0.80f, 0.28f}, 4.0f);
        mb.addSphere({ 0.34f, 1.18f, 0}, 0.15f, 0.04f, 0.18f, 4, 8, {0.96f, 0.80f, 0.28f}, 4.0f);

        lib.meshes[MESH_KNIGHT_TORSO] = mb.finalize(arena);
    }

    // Gleaming Polished Sallet/Armet Helmet + gold brow band + arching feather plume
    {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 1100, 2800);
        Vec2 helmProf[6] = { {0.15f, -0.02f}, {0.20f, 0.06f}, {0.22f, 0.18f}, {0.20f, 0.30f}, {0.13f, 0.38f}, {0.01f, 0.41f} };
        mb.addLathe(helmProf, 6, 14, {0,0,0}, {0.84f, 0.88f, 0.95f}, {0.95f, 0.97f, 1.00f}, 4.0f, 0.0f, 0.0f, 0.95f, 1.08f);
        Vec2 browProf[3] = { {0.215f, 0.21f}, {0.228f, 0.23f}, {0.215f, 0.25f} };
        mb.addLathe(browProf, 3, 14, {0,0,0}, {0.94f, 0.78f, 0.26f}, {1.00f, 0.88f, 0.36f}, 4.0f, 0.0f, 0.0f, 0.96f, 1.09f);
        mb.addSphere({0, 0.18f, 0.19f}, 0.14f, 0.032f, 0.05f, 4, 8, {0.10f, 0.13f, 0.18f}, 4.0f);
        Vec3 p0{0, 0.37f,  0.04f};
        Vec3 p1{0, 0.48f, -0.08f};
        Vec3 p2{0, 0.44f, -0.26f};
        Vec3 p3{0, 0.28f, -0.40f};
        mb.addCapsule(p0, p1, 0.045f, 0.065f, 6, 4, {0.90f, 0.24f, 0.18f}, {0.94f, 0.30f, 0.20f}, 6.0f, 0.05f, 0.28f, 0.65f, 1.0f);
        mb.addCapsule(p1, p2, 0.065f, 0.055f, 6, 4, {0.94f, 0.30f, 0.20f}, {0.98f, 0.44f, 0.22f}, 6.0f, 0.28f, 0.58f, 0.60f, 1.0f);
        mb.addCapsule(p2, p3, 0.055f, 0.015f, 6, 4, {0.98f, 0.44f, 0.22f}, {1.00f, 0.68f, 0.28f}, 6.0f, 0.58f, 0.92f, 0.55f, 1.0f);
        lib.meshes[MESH_KNIGHT_HEAD] = mb.finalize(arena);
    }

    // 2-Segment Articulated Knight Arms (Upper arm + Elbow cop / Forearm vambrace + Gauntlet)
    {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 420, 1000);
        mb.addCapsule({0, 0.0f, 0}, {0, -0.24f, 0}, 0.095f, 0.082f, 8, 4, {0.84f, 0.88f, 0.94f}, {0.78f, 0.82f, 0.90f}, 4.0f);
        mb.addSphere({0, -0.24f, 0.01f}, 0.086f, 0.072f, 0.086f, 5, 8, {0.92f, 0.94f, 0.99f}, 4.0f);
        lib.meshes[MESH_KNIGHT_ARM] = mb.finalize(arena);
    }
    {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 420, 1000);
        mb.addCapsule({0, 0.0f, 0}, {0, -0.22f, 0}, 0.078f, 0.068f, 8, 4, {0.84f, 0.88f, 0.95f}, {0.76f, 0.80f, 0.88f}, 4.0f);
        mb.addSphere({0, -0.24f, 0.01f}, 0.072f, 0.074f, 0.076f, 5, 8, {0.38f, 0.25f, 0.16f}, 3.0f);
        lib.meshes[MESH_KNIGHT_FOREARM] = mb.finalize(arena);
    }

    // 2-Segment Articulated Knight Legs (Thigh + Steel Knee Cop / Greave Shin + Boot)
    {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 420, 1000);
        mb.addCapsule({0, 0.0f, 0}, {0, -0.32f, 0}, 0.116f, 0.094f, 8, 4, {0.22f, 0.30f, 0.44f}, {0.76f, 0.80f, 0.88f}, 4.0f);
        mb.addSphere({0, -0.32f, 0.03f}, 0.095f, 0.078f, 0.092f, 5, 8, {0.90f, 0.93f, 0.98f}, 4.0f);
        lib.meshes[MESH_KNIGHT_LEG] = mb.finalize(arena);
    }
    {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 460, 1100);
        mb.addCapsule({0, 0.0f, 0}, {0, -0.28f, 0}, 0.090f, 0.076f, 8, 4, {0.86f, 0.89f, 0.96f}, {0.74f, 0.78f, 0.86f}, 4.0f);
        mb.addCapsule({0, -0.30f, -0.02f}, {0, -0.30f, 0.13f}, 0.082f, 0.068f, 8, 4, {0.30f, 0.20f, 0.13f}, {0.24f, 0.16f, 0.11f}, 3.0f);
        lib.meshes[MESH_KNIGHT_SHIN] = mb.finalize(arena);
    }

    // Pre-built Watertight Double-Sided Dynamic Verlet Cloth Cape (6x7 grid = 42 outer + 42 inner = 84 verts!)
    {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 100, 1200);
        constexpr int ROWS = 6, COLS = 7, N = ROWS * COLS;
        for (int r = 0; r < ROWS; ++r) {
            float t = static_cast<float>(r) / (ROWS - 1);
            Vec3 cCol = (r == ROWS - 1) ? Vec3{0.96f, 0.78f, 0.26f} : lerp({0.10f, 0.26f, 0.62f}, {0.20f, 0.44f, 0.84f}, t);
            float mat = (r == ROWS - 1) ? 4.0f : 6.0f;
            for (int c = 0; c < COLS; ++c) {
                float u = static_cast<float>(c) / (COLS - 1);
                float x = (u - 0.5f) * 2.0f * m_lerp(0.28f, 0.45f, t);
                float y = m_lerp(1.31f, 0.30f, t);
                Vec3 eOut{0, 0, 0};
                if (r == 0) eOut.y += 1.0f;
                if (r == ROWS - 1) eOut.y -= 1.0f;
                if (c == 0) eOut.x -= 1.0f;
                if (c == COLS - 1) eOut.x += 1.0f;
                Vec3 oN = normalize(Vec3{0, 0, -1} + (eOut.lenSq() > 0.0f ? normalize(eOut) * 0.42f : Vec3{0, 0, 0}));
                mb.addV({x, y, -0.26f - t * 0.22f}, oN, cCol, mat, 0.0f, m_lerp(0.95f, 0.76f, t));
            }
        }
        for (int r = 0; r < ROWS; ++r) {
            float t = static_cast<float>(r) / (ROWS - 1);
            Vec3 cCol = (r == ROWS - 1) ? Vec3{0.92f, 0.72f, 0.22f} : lerp({0.08f, 0.20f, 0.50f}, {0.15f, 0.34f, 0.68f}, t);
            float mat = (r == ROWS - 1) ? 4.0f : 6.0f;
            for (int c = 0; c < COLS; ++c) {
                float u = static_cast<float>(c) / (COLS - 1);
                float x = (u - 0.5f) * 2.0f * m_lerp(0.28f, 0.45f, t);
                float y = m_lerp(1.31f, 0.30f, t);
                Vec3 eOut{0, 0, 0};
                if (r == 0) eOut.y += 1.0f;
                if (r == ROWS - 1) eOut.y -= 1.0f;
                if (c == 0) eOut.x -= 1.0f;
                if (c == COLS - 1) eOut.x += 1.0f;
                Vec3 iN = normalize(Vec3{0, 0, 1} + (eOut.lenSq() > 0.0f ? normalize(eOut) * 0.42f : Vec3{0, 0, 0}));
                mb.addV({x, y, -0.22f - t * 0.22f}, iN, cCol, mat, 0.0f, 0.78f);
            }
        }
        // Outer (-Z) & Inner (+Z) grid quads
        for (int r = 0; r < ROWS - 1; ++r) {
            for (int c = 0; c < COLS - 1; ++c) {
                uint32_t o0 = r * COLS + c;
                uint32_t o1 = o0 + COLS;
                mb.addQuad(o0, o0 + 1, o1 + 1, o1);
                uint32_t i0 = N + o0;
                uint32_t i1 = N + o1;
                mb.addQuad(i0, i1, i1 + 1, i0 + 1);
            }
        }
        // Watertight perimeter border rim quads
        for (int c = 0; c < COLS - 1; ++c) {
            mb.addQuad(c, N + c, N + c + 1, c + 1); // top edge
            uint32_t br = (ROWS - 1) * COLS + c;
            mb.addQuad(br, br + 1, N + br + 1, N + br); // bottom hem
        }
        for (int r = 0; r < ROWS - 1; ++r) {
            uint32_t lc = r * COLS;
            mb.addQuad(lc, lc + COLS, N + lc + COLS, N + lc); // left edge
            uint32_t rc = r * COLS + (COLS - 1);
            mb.addQuad(rc, N + rc, N + rc + COLS, rc + COLS); // right edge
        }
        lib.meshes[MESH_KNIGHT_CAPE] = mb.finalize(arena);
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

    // Classic Delta Hang Glider (wingspan 3.6m, pivot {0,0,0} at knight's raised control bar grip!)
    {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 900, 2600);
        // Oak A-frame control bar + central keel spar
        mb.addCapsule({-0.44f, 0.0f, 0.0f}, {0.44f, 0.0f, 0.0f}, 0.028f, 0.028f, 6, 3, {0.46f, 0.30f, 0.16f}, {0.46f, 0.30f, 0.16f}, 3.0f);
        mb.addCapsule({-0.40f, 0.0f, 0.0f}, {0.0f, 0.56f, 0.08f}, 0.024f, 0.024f, 6, 3, {0.42f, 0.27f, 0.14f}, {0.42f, 0.27f, 0.14f}, 3.0f);
        mb.addCapsule({ 0.40f, 0.0f, 0.0f}, {0.0f, 0.56f, 0.08f}, 0.024f, 0.024f, 6, 3, {0.42f, 0.27f, 0.14f}, {0.42f, 0.27f, 0.14f}, 3.0f);
        mb.addCapsule({0.0f, 0.56f, -0.78f}, {0.0f, 0.56f, 0.72f}, 0.036f, 0.032f, 6, 4, {0.38f, 0.24f, 0.12f}, {0.48f, 0.32f, 0.18f}, 3.0f);

        // Twin gently cambered crimson-and-cream delta wing sails + wooden leading-edge spars
        Vec3 sailC{0.96f, 0.90f, 0.74f};
        Vec3 sailR{0.84f, 0.24f, 0.16f};
        for (int s = -1; s <= 1; s += 2) {
            float sx = static_cast<float>(s);
            mb.addCapsule({0.0f, 0.58f, 0.68f}, {sx * 1.82f, 0.44f, -0.64f}, 0.032f, 0.022f, 6, 4, {0.36f, 0.22f, 0.12f}, {0.46f, 0.30f, 0.16f}, 3.0f);
            uint32_t ws = mb.verts.count;
            uint32_t wi = mb.indices.count;
            Vec3 pNose{0.0f, 0.62f, 0.68f};
            Vec3 pMidL{sx * 0.92f, 0.66f, 0.04f};
            Vec3 pTip{sx * 1.84f, 0.48f, -0.66f};
            Vec3 pTailMid{sx * 0.92f, 0.58f, -0.44f};
            Vec3 pTailC{0.0f, 0.58f, -0.76f};
            float thick = 0.038f;
            Vec3 pts[5] = {pNose, pMidL, pTip, pTailMid, pTailC};
            Vec3 cols[5] = {sailR, sailC, sailR, sailC, sailR};
            for (int k = 0; k < 5; ++k) mb.addV(pts[k] + Vec3{0, thick, 0}, {0, 1, 0}, cols[k], 6.0f, 0.04f * k, 1.0f);
            for (int k = 0; k < 5; ++k) mb.addV(pts[k] - Vec3{0, thick, 0}, {0, -1, 0}, cols[k] * 0.86f, 6.0f, 0.04f * k, 0.8f);
            if (s > 0) {
                mb.addTri(ws+0, ws+3, ws+4); mb.addTri(ws+0, ws+1, ws+3); mb.addTri(ws+1, ws+2, ws+3);
                mb.addTri(ws+5, ws+9, ws+8); mb.addTri(ws+5, ws+8, ws+6); mb.addTri(ws+6, ws+8, ws+7);
            } else {
                mb.addTri(ws+0, ws+4, ws+3); mb.addTri(ws+0, ws+3, ws+1); mb.addTri(ws+1, ws+3, ws+2);
                mb.addTri(ws+5, ws+8, ws+9); mb.addTri(ws+5, ws+6, ws+8); mb.addTri(ws+6, ws+7, ws+8);
            }
            mb.computeSmoothNormals(ws, wi);
            // Dedicated outward-normal rim quads for crisp wing edges without normal bleed
            for (int k = 0; k < 5; ++k) {
                int nk = (k + 1) % 5;
                Vec3 aT = pts[k] + Vec3{0, thick, 0};
                Vec3 aB = pts[k] - Vec3{0, thick, 0};
                Vec3 bB = pts[nk] - Vec3{0, thick, 0};
                Vec3 bT = pts[nk] + Vec3{0, thick, 0};
                Vec3 eN = (s > 0) ? normalize(cross(aB - aT, bB - aT)) : normalize(cross(bB - bT, aB - bT));
                uint32_t rs = mb.verts.count;
                mb.addV(aT, eN, cols[k], 6.0f, 0.04f * k, 0.90f);
                mb.addV(aB, eN, cols[k] * 0.86f, 6.0f, 0.04f * k, 0.85f);
                mb.addV(bB, eN, cols[nk] * 0.86f, 6.0f, 0.04f * nk, 0.85f);
                mb.addV(bT, eN, cols[nk], 6.0f, 0.04f * nk, 0.90f);
                if (s > 0) mb.addQuad(rs + 0, rs + 1, rs + 2, rs + 3);
                else       mb.addQuad(rs + 3, rs + 2, rs + 1, rs + 0);
            }
        }
        lib.meshes[MESH_GLIDER] = mb.finalize(arena);
    }
}

void buildAnimalsAndNpcs(MeshLibrary& lib, Arena& arena, Arena& scratch) {
    // Sturdy, muscular, naturally sculpted BotW-style Horse (both solid coat and pinto/spotted!)
    auto buildHorseBody = [&](MeshId id, bool pinto) {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 4200, 14000);

        const Vec3 coatD{0.62f, 0.56f, 0.50f};
        const Vec3 coatM{0.76f, 0.70f, 0.64f};
        const Vec3 coatB{0.84f, 0.79f, 0.73f};
        // Note: neutral-warm base coat multiplied by per-instance BotW horseTint() gives rich solid & pinto variety!
        const Vec3 maneL{0.92f, 0.89f, 0.82f};
        const Vec3 maneD{0.66f, 0.61f, 0.54f};

        // 1. Continuous 17-ring loft: broad croup -> strong hindquarters -> concave back -> deep ribcage -> graceful BotW arched neck
        const MeshBuilder::LoftRing bodyRings[17] = {
            {{0.0f, 1.44f, -0.95f}, 0.205f, 0.165f, 0.180f, coatD, coatM, 0.00f},
            {{0.0f, 1.43f, -0.82f}, 0.350f, 0.285f, 0.305f, coatD, coatM, 0.00f},
            {{0.0f, 1.38f, -0.66f}, 0.435f, 0.345f, 0.380f, coatD, coatB, 0.00f},
            {{0.0f, 1.33f, -0.49f}, 0.415f, 0.320f, 0.345f, coatD, coatB, 0.00f},
            {{0.0f, 1.30f, -0.34f}, 0.370f, 0.295f, 0.320f, coatM, coatB, 0.00f},
            {{0.0f, 1.27f, -0.18f}, 0.395f, 0.300f, 0.395f, coatM, coatB, 0.00f},
            {{0.0f, 1.25f, -0.02f}, 0.420f, 0.320f, 0.445f, coatM, coatB, 0.00f},
            {{0.0f, 1.25f,  0.14f}, 0.445f, 0.355f, 0.470f, coatM, coatB, 0.00f},
            {{0.0f, 1.26f,  0.29f}, 0.445f, 0.395f, 0.465f, coatD, coatM, 0.00f},
            {{0.0f, 1.32f,  0.44f}, 0.405f, 0.425f, 0.425f, coatD, coatM, 0.00f},
            {{0.0f, 1.40f,  0.56f}, 0.340f, 0.385f, 0.350f, coatD, coatM, 0.01f},
            {{0.0f, 1.50f,  0.65f}, 0.290f, 0.325f, 0.290f, coatD, coatM, 0.02f},
            {{0.0f, 1.62f,  0.73f}, 0.252f, 0.285f, 0.240f, coatD, coatM, 0.04f},
            {{0.0f, 1.75f,  0.80f}, 0.220f, 0.248f, 0.205f, coatD, coatM, 0.06f},
            {{0.0f, 1.88f,  0.86f}, 0.185f, 0.215f, 0.175f, coatD, coatM, 0.08f},
            {{0.0f, 1.97f,  0.91f}, 0.160f, 0.180f, 0.155f, coatD, coatD, 0.09f},
            {{0.0f, 2.02f,  0.95f}, 0.145f, 0.155f, 0.138f, coatD, coatD, 0.10f},
        };
        mb.addLoft(bodyRings, 17, 18, 6.0f, 0.18f, 0.10f, pinto);

        // Broad muscular shoulder & haunch pads seating wider articulated legs cleanly
        for (int s = -1; s <= 1; s += 2) {
            float sx = static_cast<float>(s);
            const MeshBuilder::LoftRing shoulder[4] = {
                {{sx * 0.22f, 1.38f, 0.36f}, 0.175f, 0.20f, 0.20f, coatD, coatM, 0.0f},
                {{sx * 0.26f, 1.26f, 0.44f}, 0.190f, 0.21f, 0.21f, coatM, coatM, 0.0f},
                {{sx * 0.27f, 1.15f, 0.49f}, 0.175f, 0.20f, 0.20f, coatM, coatD, 0.0f},
                {{sx * 0.26f, 1.04f, 0.50f}, 0.150f, 0.16f, 0.16f, coatD, coatD, 0.0f},
            };
            mb.addLoft(shoulder, 4, 12, 6.0f, 0.11f, 0.09f, pinto);

            const MeshBuilder::LoftRing haunch[4] = {
                {{sx * 0.21f, 1.48f, -0.52f}, 0.200f, 0.225f, 0.225f, coatD, coatM, 0.0f},
                {{sx * 0.26f, 1.32f, -0.58f}, 0.215f, 0.250f, 0.250f, coatM, coatB, 0.0f},
                {{sx * 0.28f, 1.17f, -0.60f}, 0.200f, 0.225f, 0.225f, coatM, coatD, 0.0f},
                {{sx * 0.27f, 1.04f, -0.58f}, 0.165f, 0.185f, 0.185f, coatD, coatD, 0.0f},
            };
            mb.addLoft(haunch, 4, 12, 6.0f, 0.11f, 0.09f, pinto);
        }

        // Flowing wind-animated BotW mane: continuous crest ridge + 6 wider overlapping locks
        const MeshBuilder::LoftRing maneCrest[7] = {
            {{0.01f, 2.16f, 0.95f}, 0.068f, 0.062f, 0.062f, maneL, maneD, 0.08f},
            {{0.02f, 2.10f, 0.86f}, 0.084f, 0.075f, 0.072f, maneL, maneD, 0.11f},
            {{0.02f, 2.02f, 0.78f}, 0.088f, 0.080f, 0.075f, maneL, maneD, 0.14f},
            {{0.02f, 1.92f, 0.69f}, 0.090f, 0.082f, 0.075f, maneL, maneD, 0.16f},
            {{0.02f, 1.81f, 0.60f}, 0.085f, 0.078f, 0.070f, maneL, maneD, 0.15f},
            {{0.01f, 1.70f, 0.51f}, 0.072f, 0.066f, 0.062f, maneL, maneD, 0.12f},
            {{0.01f, 1.60f, 0.42f}, 0.054f, 0.048f, 0.048f, maneD, maneD, 0.08f},
        };
        mb.addLoft(maneCrest, 7, 10, 6.0f, 0.04f, 0.05f, false);

        struct ManeLock { Vec3 p0, p1, p2; float w0, w1; };
        const ManeLock locks[6] = {
            {{0.04f, 2.11f, 0.85f}, {0.14f, 1.98f, 0.80f}, {0.20f, 1.82f, 0.74f}, 0.078f, 0.026f},
            {{0.04f, 2.02f, 0.78f}, {0.15f, 1.88f, 0.72f}, {0.22f, 1.71f, 0.66f}, 0.085f, 0.028f},
            {{0.04f, 1.93f, 0.70f}, {0.16f, 1.78f, 0.64f}, {0.23f, 1.61f, 0.58f}, 0.088f, 0.028f},
            {{0.04f, 1.83f, 0.62f}, {0.16f, 1.69f, 0.56f}, {0.23f, 1.53f, 0.50f}, 0.085f, 0.028f},
            {{0.03f, 1.74f, 0.54f}, {0.15f, 1.61f, 0.48f}, {0.21f, 1.46f, 0.43f}, 0.078f, 0.026f},
            {{0.03f, 1.66f, 0.46f}, {0.13f, 1.54f, 0.41f}, {0.18f, 1.42f, 0.36f}, 0.066f, 0.022f},
        };
        for (int i = 0; i < 6; ++i) {
            const ManeLock& L = locks[i];
            const MeshBuilder::LoftRing mr[4] = {
                {L.p0, L.w0 * 0.78f, L.w0 * 1.15f, L.w0 * 0.90f, maneL, maneD, 0.08f},
                {lerp(L.p0, L.p1, 0.6f), L.w0 * 0.80f, L.w0 * 1.05f, L.w0 * 0.82f, maneL, maneD, 0.18f},
                {L.p1, L.w0 * 0.62f, L.w0 * 0.86f, L.w0 * 0.66f, maneL, maneD, 0.30f},
                {L.p2, L.w1, L.w1 * 1.2f, L.w1 * 0.95f, maneD, maneD, 0.46f},
            };
            mb.addLoft(mr, 4, 8, 6.0f, 0.035f, 0.055f, false);
        }

        // Lush sweeping thick tail + 2 layered side wisps
        const MeshBuilder::LoftRing tailMain[7] = {
            {{0.0f, 1.46f, -0.92f}, 0.090f, 0.092f, 0.088f, maneL, maneD, 0.06f},
            {{0.0f, 1.42f, -1.06f}, 0.112f, 0.118f, 0.108f, maneL, maneD, 0.14f},
            {{0.0f, 1.28f, -1.17f}, 0.135f, 0.145f, 0.125f, maneL, maneD, 0.28f},
            {{0.0f, 1.07f, -1.21f}, 0.148f, 0.156f, 0.136f, maneL, maneD, 0.44f},
            {{0.0f, 0.86f, -1.22f}, 0.128f, 0.135f, 0.118f, maneD, maneD, 0.60f},
            {{0.0f, 0.68f, -1.21f}, 0.088f, 0.094f, 0.082f, maneD, maneD, 0.72f},
            {{0.0f, 0.56f, -1.19f}, 0.044f, 0.048f, 0.042f, maneD, maneD, 0.82f},
        };
        mb.addLoft(tailMain, 7, 10, 6.0f, 0.06f, 0.07f, false);
        for (int s = -1; s <= 1; s += 2) {
            float sx = static_cast<float>(s);
            const MeshBuilder::LoftRing wisp[4] = {
                {{sx * 0.06f, 1.36f, -1.09f}, 0.062f, 0.066f, 0.060f, maneL, maneD, 0.18f},
                {{sx * 0.10f, 1.12f, -1.19f}, 0.076f, 0.080f, 0.070f, maneL, maneD, 0.40f},
                {{sx * 0.085f, 0.86f, -1.24f}, 0.062f, 0.064f, 0.056f, maneD, maneD, 0.62f},
                {{sx * 0.05f, 0.66f, -1.25f}, 0.028f, 0.032f, 0.026f, maneD, maneD, 0.80f},
            };
            mb.addLoft(wisp, 4, 8, 6.0f, 0.035f, 0.055f, false);
        }

        lib.meshes[id] = mb.finalize(arena);
    };
    buildHorseBody(MESH_HORSE_BODY, false);
    buildHorseBody(MESH_HORSE_BODY_PINTO, true);

    // 2. Articulated Fuller BotW Horse Head (pivot at poll/neck junction {0,0,0})
    {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 2200, 7000);

        const Vec3 coatD{0.62f, 0.56f, 0.50f};
        const Vec3 coatM{0.75f, 0.69f, 0.63f};
        const Vec3 muzzleC{0.30f, 0.24f, 0.20f};
        const Vec3 muzzleL{0.46f, 0.37f, 0.31f};
        const Vec3 maneL{0.92f, 0.89f, 0.82f};
        const Vec3 maneD{0.66f, 0.61f, 0.54f};

        uint32_t headStart = mb.verts.count;
        const MeshBuilder::LoftRing headRings[10] = {
            {{0.0f,  0.04f, -0.06f}, 0.132f, 0.136f, 0.136f, coatD, coatD, 0.0f},
            {{0.0f,  0.03f,  0.02f}, 0.154f, 0.150f, 0.178f, coatD, coatM, 0.0f},
            {{0.0f, -0.02f,  0.10f}, 0.165f, 0.146f, 0.204f, coatM, coatM, 0.0f},
            {{0.0f, -0.08f,  0.18f}, 0.142f, 0.128f, 0.160f, coatM, coatM, 0.0f},
            {{0.0f, -0.14f,  0.26f}, 0.114f, 0.108f, 0.120f, coatM, coatM, 0.0f},
            {{0.0f, -0.19f,  0.34f}, 0.104f, 0.098f, 0.106f, coatM, coatD, 0.0f},
            {{0.0f, -0.24f,  0.42f}, 0.098f, 0.096f, 0.098f, coatD, muzzleL, 0.0f},
            {{0.0f, -0.28f,  0.48f}, 0.104f, 0.098f, 0.100f, muzzleL, muzzleC, 0.0f},
            {{0.0f, -0.30f,  0.52f}, 0.106f, 0.096f, 0.098f, muzzleC, muzzleC, 0.0f},
            {{0.0f, -0.31f,  0.55f}, 0.078f, 0.070f, 0.068f, muzzleC, muzzleC, 0.0f},
        };
        mb.addLoft(headRings, 10, 14, 6.0f, 0.09f, 0.062f, false);
        for (uint32_t i = headStart; i < mb.verts.count; ++i) {
            Vertex& v = mb.verts[i];
            if (v.pz > 0.04f && v.pz < 0.45f && v.ny > 0.30f) {
                float w = 1.0f - m_smoothstep(0.020f, 0.052f, m_fabsf(v.px));
                float fade = m_smoothstep(0.04f, 0.12f, v.pz) * (1.0f - m_smoothstep(0.36f, 0.45f, v.pz));
                float b = w * fade * 0.90f;
                v.r = m_lerp(v.r, 0.96f, b);
                v.g = m_lerp(v.g, 0.94f, b);
                v.b = m_lerp(v.b, 0.89f, b);
            }
        }

        mb.addSphere({-0.130f, -0.012f, 0.135f}, 0.029f, 0.031f, 0.036f, 6, 10, {0.06f, 0.05f, 0.05f}, 4.0f);
        mb.addSphere({ 0.130f, -0.012f, 0.135f}, 0.029f, 0.031f, 0.036f, 6, 10, {0.06f, 0.05f, 0.05f}, 4.0f);

        for (int s = -1; s <= 1; s += 2) {
            float sx = static_cast<float>(s);
            const MeshBuilder::LoftRing ear[5] = {
                {{sx * 0.084f, 0.13f, 0.015f}, 0.044f, 0.032f, 0.026f, coatD, coatM, 0.0f},
                {{sx * 0.100f, 0.18f, 0.028f}, 0.050f, 0.031f, 0.021f, coatD, {0.72f, 0.58f, 0.50f}, 0.02f},
                {{sx * 0.108f, 0.23f, 0.042f}, 0.043f, 0.026f, 0.018f, coatD, {0.64f, 0.49f, 0.42f}, 0.04f},
                {{sx * 0.105f, 0.275f, 0.054f}, 0.028f, 0.019f, 0.014f, {0.36f, 0.26f, 0.20f}, {0.42f, 0.30f, 0.24f}, 0.06f},
                {{sx * 0.098f, 0.305f, 0.062f}, 0.013f, 0.011f, 0.009f, {0.26f, 0.19f, 0.15f}, {0.28f, 0.21f, 0.16f}, 0.08f},
            };
            mb.addLoft(ear, 5, 8, 6.0f, 0.022f, 0.028f, false);
        }

        const MeshBuilder::LoftRing forelock[4] = {
            {{0.0f, 0.15f, 0.02f}, 0.066f, 0.050f, 0.044f, maneL, maneD, 0.08f},
            {{0.01f, 0.13f, 0.10f}, 0.062f, 0.044f, 0.038f, maneL, maneD, 0.20f},
            {{0.02f, 0.06f, 0.17f}, 0.046f, 0.032f, 0.028f, maneL, maneD, 0.36f},
            {{0.03f, -0.02f, 0.20f}, 0.022f, 0.018f, 0.016f, maneD, maneD, 0.52f},
        };
        mb.addLoft(forelock, 4, 8, 6.0f, 0.035f, 0.035f, false);

        lib.meshes[MESH_HORSE_HEAD] = mb.finalize(arena);
    }

    // 3. Sturdy Front Upper Leg (pivot {0,0,0} at shoulder, knee joint at {0, -0.52, 0.02})
    {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 650, 2000);
        const Vec3 cTop{0.75f, 0.69f, 0.63f};
        const Vec3 cMid{0.66f, 0.60f, 0.54f};
        const Vec3 cLow{0.56f, 0.50f, 0.44f};
        const MeshBuilder::LoftRing rings[7] = {
            {{0.0f,  0.06f, -0.01f}, 0.158f, 0.195f, 0.195f, cTop, cTop, 0.0f},
            {{0.0f, -0.05f,  0.00f}, 0.152f, 0.182f, 0.182f, cTop, cMid, 0.0f},
            {{0.0f, -0.16f,  0.00f}, 0.134f, 0.152f, 0.148f, cMid, cMid, 0.0f},
            {{0.0f, -0.27f,  0.01f}, 0.112f, 0.125f, 0.122f, cMid, cLow, 0.0f},
            {{0.0f, -0.38f,  0.01f}, 0.096f, 0.105f, 0.105f, cLow, cLow, 0.0f},
            {{0.0f, -0.46f,  0.02f}, 0.088f, 0.096f, 0.096f, cLow, cLow, 0.0f},
            {{0.0f, -0.52f,  0.02f}, 0.084f, 0.090f, 0.090f, cLow, cLow, 0.0f},
        };
        mb.addLoft(rings, 7, 12, 6.0f, 0.07f, 0.06f, false);
        lib.meshes[MESH_HORSE_LEG] = mb.finalize(arena);
    }

    // 4. Sturdy Front Lower Leg + BotW Fetlock Feathering + Hoof
    {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 900, 2800);
        const Vec3 cKnee{0.56f, 0.50f, 0.44f};
        const Vec3 cCan{0.46f, 0.40f, 0.35f};
        const Vec3 cFet{0.84f, 0.80f, 0.72f};
        const Vec3 cHoof{0.20f, 0.17f, 0.15f};
        const Vec3 cHoofD{0.14f, 0.12f, 0.11f};
        const MeshBuilder::LoftRing rings[9] = {
            {{0.0f,  0.03f, 0.000f}, 0.078f, 0.086f, 0.084f, cKnee, cKnee, 0.0f},
            {{0.0f, -0.06f, 0.000f}, 0.069f, 0.076f, 0.074f, cKnee, cCan, 0.0f},
            {{0.0f, -0.16f, 0.000f}, 0.063f, 0.072f, 0.070f, cCan, cCan, 0.0f},
            {{0.0f, -0.26f, 0.000f}, 0.062f, 0.072f, 0.070f, cCan, cCan, 0.0f},
            {{0.0f, -0.35f, -0.010f}, 0.078f, 0.088f, 0.086f, cFet, cCan, 0.0f},
            {{0.0f, -0.41f,  0.018f}, 0.072f, 0.078f, 0.076f, cFet, cFet, 0.0f},
            {{0.0f, -0.46f,  0.048f}, 0.068f, 0.074f, 0.072f, cHoof, cFet, 0.0f},
            {{0.0f, -0.50f,  0.062f}, 0.079f, 0.086f, 0.084f, cHoof, cHoof, 0.0f},
            {{0.0f, -0.545f, 0.075f}, 0.088f, 0.095f, 0.092f, cHoofD, cHoofD, 0.0f},
        };
        mb.addLoft(rings, 9, 12, 6.0f, 0.045f, 0.015f, false);
        // Classic BotW feather tuft draping behind fetlock
        mb.addCapsule({0.0f, -0.31f, -0.055f}, {0.0f, -0.48f, -0.025f}, 0.058f, 0.028f, 6, 3, cFet, cFet * 0.92f, 6.0f);
        lib.meshes[MESH_HORSE_FRONT_LOWER] = mb.finalize(arena);
    }

    // 5. Sturdy Hind Upper Leg (pivot {0,0,0}, hock at {0,-0.56,-0.14})
    {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 650, 2000);
        const Vec3 cTop{0.75f, 0.69f, 0.63f};
        const Vec3 cMid{0.66f, 0.60f, 0.54f};
        const Vec3 cLow{0.56f, 0.50f, 0.44f};
        const MeshBuilder::LoftRing rings[7] = {
            {{0.0f,  0.06f,  0.00f}, 0.195f, 0.258f, 0.246f, cTop, cTop, 0.0f},
            {{0.0f, -0.06f,  0.03f}, 0.190f, 0.235f, 0.228f, cTop, cMid, 0.0f},
            {{0.0f, -0.17f,  0.04f}, 0.168f, 0.204f, 0.190f, cMid, cMid, 0.0f},
            {{0.0f, -0.29f, -0.02f}, 0.135f, 0.158f, 0.152f, cMid, cLow, 0.0f},
            {{0.0f, -0.40f, -0.07f}, 0.110f, 0.132f, 0.125f, cLow, cLow, 0.0f},
            {{0.0f, -0.49f, -0.11f}, 0.095f, 0.114f, 0.108f, cLow, cLow, 0.0f},
            {{0.0f, -0.56f, -0.14f}, 0.084f, 0.104f, 0.098f, cLow, cLow, 0.0f},
        };
        mb.addLoft(rings, 7, 12, 6.0f, 0.07f, 0.06f, false);
        lib.meshes[MESH_HORSE_HIND_UPPER] = mb.finalize(arena);
    }

    // 6. Sturdy Hind Lower Leg + Hock + BotW Fetlock Feathering + Hoof
    {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 900, 2800);
        const Vec3 cHock{0.56f, 0.50f, 0.44f};
        const Vec3 cCan{0.46f, 0.40f, 0.35f};
        const Vec3 cFet{0.84f, 0.80f, 0.72f};
        const Vec3 cHoof{0.20f, 0.17f, 0.15f};
        const Vec3 cHoofD{0.14f, 0.12f, 0.11f};
        const MeshBuilder::LoftRing rings[9] = {
            {{0.0f,  0.03f, 0.000f}, 0.078f, 0.096f, 0.086f, cHock, cHock, 0.0f},
            {{0.0f, -0.05f, 0.008f}, 0.069f, 0.082f, 0.074f, cHock, cCan, 0.0f},
            {{0.0f, -0.15f, 0.015f}, 0.063f, 0.072f, 0.070f, cCan, cCan, 0.0f},
            {{0.0f, -0.25f, 0.020f}, 0.062f, 0.072f, 0.070f, cCan, cCan, 0.0f},
            {{0.0f, -0.34f, 0.010f}, 0.078f, 0.088f, 0.086f, cFet, cCan, 0.0f},
            {{0.0f, -0.39f, 0.035f}, 0.072f, 0.078f, 0.076f, cFet, cFet, 0.0f},
            {{0.0f, -0.43f, 0.060f}, 0.068f, 0.074f, 0.072f, cHoof, cFet, 0.0f},
            {{0.0f, -0.47f, 0.076f}, 0.079f, 0.086f, 0.084f, cHoof, cHoof, 0.0f},
            {{0.0f, -0.505f, 0.090f}, 0.088f, 0.095f, 0.092f, cHoofD, cHoofD, 0.0f},
        };
        mb.addLoft(rings, 9, 12, 6.0f, 0.045f, 0.015f, false);
        mb.addCapsule({0.0f, -0.30f, -0.042f}, {0.0f, -0.45f, -0.015f}, 0.058f, 0.028f, 6, 3, cFet, cFet * 0.92f, 6.0f);
        lib.meshes[MESH_HORSE_HIND_LOWER] = mb.finalize(arena);
    }

    // MESH_FISH (135): sleek sculpted jumping trout/salmon along +Z
    {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 900, 2600);
        const Vec3 backC{0.22f, 0.42f, 0.56f};
        const Vec3 bellyC{0.90f, 0.93f, 0.96f};
        const Vec3 finC{0.44f, 0.58f, 0.68f};
        const MeshBuilder::LoftRing body[10] = {
            {{0.0f, 0.00f, -0.36f}, 0.018f, 0.042f, 0.040f, backC, bellyC, 0.0f},
            {{0.0f, 0.00f, -0.26f}, 0.032f, 0.062f, 0.056f, backC, bellyC, 0.0f},
            {{0.0f, 0.00f, -0.15f}, 0.052f, 0.095f, 0.088f, backC, bellyC, 0.0f},
            {{0.0f, 0.00f, -0.02f}, 0.068f, 0.125f, 0.118f, backC, bellyC, 0.0f},
            {{0.0f, 0.00f,  0.10f}, 0.072f, 0.130f, 0.120f, backC, bellyC, 0.0f},
            {{0.0f, 0.00f,  0.20f}, 0.064f, 0.112f, 0.102f, backC, bellyC, 0.0f},
            {{0.0f, 0.00f,  0.28f}, 0.050f, 0.086f, 0.076f, backC, bellyC, 0.0f},
            {{0.0f, 0.00f,  0.34f}, 0.032f, 0.056f, 0.048f, backC, bellyC, 0.0f},
            {{0.0f, 0.00f,  0.38f}, 0.018f, 0.032f, 0.026f, backC, bellyC, 0.0f},
            {{0.0f, 0.00f,  0.40f}, 0.008f, 0.014f, 0.012f, backC, bellyC, 0.0f},
        };
        mb.addLoft(body, 10, 10, 4.0f, 0.04f, 0.03f, false);
        // Forked tail fin (upper & lower watertight swept lobes)
        mb.addCapsule({0.0f, 0.01f, -0.34f}, {0.0f,  0.12f, -0.52f}, 0.022f, 0.010f, 6, 3, backC, finC, 4.0f);
        mb.addCapsule({0.0f,-0.01f, -0.34f}, {0.0f, -0.11f, -0.52f}, 0.022f, 0.010f, 6, 3, backC, finC, 4.0f);
        // Dorsal fin & twin pectoral fins
        mb.addCapsule({0.0f, 0.10f,  0.08f}, {0.0f,  0.20f, -0.06f}, 0.018f, 0.008f, 6, 3, backC, finC, 4.0f);
        mb.addCapsule({-0.06f,-0.04f, 0.16f}, {-0.14f,-0.08f, 0.04f}, 0.016f, 0.008f, 6, 3, finC, bellyC, 4.0f);
        mb.addCapsule({ 0.06f,-0.04f, 0.16f}, { 0.14f,-0.08f, 0.04f}, 0.016f, 0.008f, 6, 3, finC, bellyC, 4.0f);
        lib.meshes[MESH_FISH] = mb.finalize(arena);
    }

    // Realistic Layered-Fur Articulated Wolf (BODY, HEAD=137, upper LEG, LOWER_LEG=146, TAIL=147)
    {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 2400, 7200);
        const Vec3 dorsal{0.34f, 0.35f, 0.38f};
        const Vec3 flank{0.58f, 0.57f, 0.55f};
        const Vec3 belly{0.84f, 0.82f, 0.78f};
        const MeshBuilder::LoftRing body[12] = {
            {{0.0f, 0.86f, -0.62f}, 0.12f, 0.13f, 0.11f, dorsal, flank, 0.0f},
            {{0.0f, 0.88f, -0.48f}, 0.21f, 0.23f, 0.20f, dorsal, belly, 0.0f},
            {{0.0f, 0.87f, -0.32f}, 0.22f, 0.24f, 0.20f, dorsal, belly, 0.0f},
            {{0.0f, 0.85f, -0.16f}, 0.19f, 0.23f, 0.17f, dorsal, belly, 0.0f}, // tucked athletic waist
            {{0.0f, 0.84f,  0.00f}, 0.22f, 0.25f, 0.24f, dorsal, belly, 0.0f},
            {{0.0f, 0.84f,  0.16f}, 0.26f, 0.28f, 0.29f, dorsal, belly, 0.0f}, // deep muscular ribcage
            {{0.0f, 0.86f,  0.30f}, 0.29f, 0.31f, 0.30f, dorsal, belly, 0.0f},
            {{0.0f, 0.89f,  0.42f}, 0.31f, 0.33f, 0.29f, dorsal * 0.9f, flank, 0.0f}, // fuller shaggy shoulder ruff
            {{0.0f, 0.94f,  0.52f}, 0.29f, 0.31f, 0.27f, flank, belly, 0.0f}, // thick neck ruff
            {{0.0f, 0.98f,  0.60f}, 0.22f, 0.23f, 0.21f, dorsal, belly, 0.0f},
            {{0.0f, 1.01f,  0.66f}, 0.17f, 0.18f, 0.17f, dorsal, flank, 0.0f},
            {{0.0f, 1.02f,  0.70f}, 0.13f, 0.13f, 0.13f, dorsal, flank, 0.0f},
        };
        mb.addLoft(body, 12, 14, 6.0f, 0.13f, 0.09f, false);
        // Sculpted cheek/chest hackles & spine crest for 3D fur silhouette
        mb.addSphere({0.0f, 0.86f, 0.44f}, 0.27f, 0.24f, 0.22f, 5, 9, flank, 6.0f);
        mb.addCapsule({0.0f, 1.12f, 0.12f}, {0.0f, 1.18f, 0.44f}, 0.09f, 0.07f, 6, 3, dorsal * 0.82f, dorsal * 0.95f, 6.0f);
        lib.meshes[MESH_WOLF_BODY] = mb.finalize(arena);
    }
    // MESH_WOLF_TAIL (147): articulated bushy plumed tail pivoted at rump {0,0,0}
    {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 420, 1200);
        const Vec3 dorsal{0.34f, 0.35f, 0.38f};
        const Vec3 flank{0.58f, 0.57f, 0.55f};
        const Vec3 belly{0.84f, 0.82f, 0.78f};
        const MeshBuilder::LoftRing tail[6] = {
            {{0.0f,  0.00f,  0.00f}, 0.082f, 0.082f, 0.082f, dorsal, flank, 0.0f},
            {{0.0f, -0.05f, -0.18f}, 0.120f, 0.130f, 0.115f, dorsal, flank, 0.0f},
            {{0.0f, -0.14f, -0.36f}, 0.142f, 0.152f, 0.130f, dorsal, belly, 0.0f},
            {{0.0f, -0.24f, -0.54f}, 0.128f, 0.135f, 0.118f, dorsal * 0.85f, flank, 0.0f},
            {{0.0f, -0.32f, -0.68f}, 0.090f, 0.095f, 0.084f, dorsal * 0.65f, dorsal * 0.75f, 0.0f},
            {{0.0f, -0.36f, -0.78f}, 0.038f, 0.040f, 0.036f, dorsal * 0.48f, dorsal * 0.48f, 0.0f},
        };
        mb.addLoft(tail, 6, 10, 6.0f, 0.06f, 0.04f, false);
        lib.meshes[MESH_WOLF_TAIL] = mb.finalize(arena);
    }
    // MESH_WOLF_HEAD (137): pivot at neck junction {0,0,0}
    {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 1300, 3800);
        const Vec3 dorsal{0.34f, 0.35f, 0.38f};
        const Vec3 flank{0.62f, 0.61f, 0.58f};
        const Vec3 belly{0.86f, 0.84f, 0.80f};
        const MeshBuilder::LoftRing head[8] = {
            {{0.0f,  0.00f, -0.06f}, 0.17f, 0.17f, 0.16f, dorsal, flank, 0.0f},
            {{0.0f,  0.02f,  0.04f}, 0.23f, 0.19f, 0.18f, dorsal, belly, 0.0f}, // broader furry cheek ruffs
            {{0.0f,  0.01f,  0.14f}, 0.18f, 0.16f, 0.15f, dorsal, belly, 0.0f},
            {{0.0f, -0.02f,  0.22f}, 0.115f, 0.105f, 0.10f, flank, belly, 0.0f},
            {{0.0f, -0.04f,  0.30f}, 0.090f, 0.082f, 0.076f, flank, belly, 0.0f},
            {{0.0f, -0.05f,  0.38f}, 0.074f, 0.067f, 0.062f, dorsal, flank, 0.0f},
            {{0.0f, -0.05f,  0.44f}, 0.055f, 0.049f, 0.047f, {0.10f, 0.10f, 0.12f}, {0.12f, 0.12f, 0.14f}, 0.0f},
            {{0.0f, -0.05f,  0.47f}, 0.032f, 0.028f, 0.028f, {0.08f, 0.08f, 0.10f}, {0.08f, 0.08f, 0.10f}, 0.0f},
        };
        mb.addLoft(head, 8, 12, 6.0f, 0.08f, 0.03f, false);
        mb.addSphere({-0.098f, 0.058f, 0.18f}, 0.022f, 0.020f, 0.022f, 4, 7, {0.96f, 0.72f, 0.22f}, 5.0f);
        mb.addSphere({ 0.098f, 0.058f, 0.18f}, 0.022f, 0.020f, 0.022f, 4, 7, {0.96f, 0.72f, 0.22f}, 5.0f);
        for (int s = -1; s <= 1; s += 2) {
            float sx = static_cast<float>(s);
            const MeshBuilder::LoftRing ear[4] = {
                {{sx * 0.105f, 0.12f, 0.03f}, 0.058f, 0.044f, 0.038f, dorsal, flank, 0.0f},
                {{sx * 0.125f, 0.21f, 0.05f}, 0.048f, 0.036f, 0.030f, dorsal, belly, 0.0f},
                {{sx * 0.135f, 0.28f, 0.06f}, 0.028f, 0.021f, 0.017f, dorsal * 0.8f, flank, 0.0f},
                {{sx * 0.135f, 0.32f, 0.07f}, 0.010f, 0.008f, 0.008f, dorsal * 0.6f, dorsal * 0.6f, 0.0f},
            };
            mb.addLoft(ear, 4, 8, 6.0f, 0.02f, 0.02f, false);
        }
        lib.meshes[MESH_WOLF_HEAD] = mb.finalize(arena);
    }
    // MESH_WOLF_LEG (upper thigh/shoulder pivot {0,0,0} -> knee {0,-0.32,0})
    {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 340, 960);
        const Vec3 top{0.46f, 0.46f, 0.48f};
        const Vec3 mid{0.58f, 0.57f, 0.55f};
        const MeshBuilder::LoftRing leg[4] = {
            {{0.0f,  0.04f,  0.00f}, 0.112f, 0.134f, 0.128f, top, top, 0.0f},
            {{0.0f, -0.10f,  0.01f}, 0.095f, 0.112f, 0.108f, top, mid, 0.0f},
            {{0.0f, -0.22f, -0.01f}, 0.076f, 0.088f, 0.086f, top, mid, 0.0f},
            {{0.0f, -0.32f, -0.01f}, 0.068f, 0.074f, 0.072f, mid, mid, 0.0f},
        };
        mb.addLoft(leg, 4, 10, 6.0f, 0.05f, 0.03f, false);
        lib.meshes[MESH_WOLF_LEG] = mb.finalize(arena);
    }
    // MESH_WOLF_LOWER_LEG (146): knee pivot {0,0,0} -> paw {0,-0.34,0.08}
    {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 340, 960);
        const Vec3 mid{0.58f, 0.57f, 0.55f};
        const Vec3 paw{0.78f, 0.76f, 0.72f};
        const MeshBuilder::LoftRing leg[4] = {
            {{0.0f,  0.02f,  0.00f}, 0.068f, 0.072f, 0.070f, mid, paw, 0.0f},
            {{0.0f, -0.16f, -0.01f}, 0.056f, 0.062f, 0.060f, paw, paw, 0.0f},
            {{0.0f, -0.28f,  0.04f}, 0.064f, 0.058f, 0.052f, paw, paw, 0.0f},
            {{0.0f, -0.33f,  0.08f}, 0.072f, 0.040f, 0.034f, paw * 0.8f, paw * 0.8f, 0.0f},
        };
        mb.addLoft(leg, 4, 10, 6.0f, 0.04f, 0.02f, false);
        lib.meshes[MESH_WOLF_LOWER_LEG] = mb.finalize(arena);
    }

    // Realistic Heavy Articulated Bear (BODY, HEAD=138, upper LEG, LOWER_LEG=148)
    {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 2400, 7200);
        const Vec3 coatD{0.34f, 0.24f, 0.16f};
        const Vec3 coatM{0.48f, 0.34f, 0.22f};
        const Vec3 coatL{0.58f, 0.44f, 0.30f};
        const MeshBuilder::LoftRing body[12] = {
            {{0.0f, 1.10f, -0.82f}, 0.30f, 0.30f, 0.28f, coatD, coatM, 0.0f},
            {{0.0f, 1.16f, -0.64f}, 0.48f, 0.46f, 0.44f, coatD, coatM, 0.0f},
            {{0.0f, 1.20f, -0.44f}, 0.56f, 0.52f, 0.51f, coatM, coatL, 0.0f},
            {{0.0f, 1.18f, -0.22f}, 0.58f, 0.51f, 0.58f, coatM, coatL, 0.0f},
            {{0.0f, 1.18f,  0.00f}, 0.60f, 0.55f, 0.60f, coatM, coatL, 0.0f},
            {{0.0f, 1.24f,  0.22f}, 0.63f, 0.62f, 0.59f, coatD, coatM, 0.0f}, // thicker shoulder hump
            {{0.0f, 1.29f,  0.40f}, 0.65f, 0.65f, 0.58f, coatD, coatM, 0.0f}, // peak grizzly hump!
            {{0.0f, 1.30f,  0.56f}, 0.58f, 0.59f, 0.51f, coatD, coatM, 0.0f},
            {{0.0f, 1.30f,  0.70f}, 0.48f, 0.48f, 0.42f, coatD, coatM, 0.0f},
            {{0.0f, 1.30f,  0.80f}, 0.38f, 0.38f, 0.34f, coatD, coatM, 0.0f},
            {{0.0f, 1.30f,  0.87f}, 0.31f, 0.31f, 0.29f, coatD, coatM, 0.0f},
            {{0.0f, 1.30f,  0.92f}, 0.27f, 0.27f, 0.25f, coatD, coatM, 0.0f},
        };
        mb.addLoft(body, 12, 14, 6.0f, 0.15f, 0.11f, false);
        mb.addSphere({0.0f, 1.48f, 0.40f}, 0.36f, 0.26f, 0.32f, 5, 10, coatD, 6.0f); // fur ruff crown
        mb.addSphere({0.0f, 1.14f, -0.92f}, 0.15f, 0.14f, 0.17f, 5, 8, coatD, 6.0f);
        lib.meshes[MESH_BEAR_BODY] = mb.finalize(arena);
    }
    // MESH_BEAR_HEAD (138): pivot at neck {0,0,0}
    {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 1100, 3200);
        const Vec3 coatD{0.34f, 0.24f, 0.16f};
        const Vec3 coatM{0.48f, 0.34f, 0.22f};
        const Vec3 muzzle{0.68f, 0.52f, 0.36f};
        const MeshBuilder::LoftRing head[7] = {
            {{0.0f,  0.00f, -0.06f}, 0.32f, 0.30f, 0.30f, coatD, coatM, 0.0f},
            {{0.0f,  0.02f,  0.08f}, 0.38f, 0.34f, 0.34f, coatM, coatM, 0.0f},
            {{0.0f,  0.00f,  0.22f}, 0.32f, 0.27f, 0.27f, coatM, muzzle, 0.0f},
            {{0.0f, -0.04f,  0.34f}, 0.22f, 0.19f, 0.18f, muzzle, muzzle, 0.0f},
            {{0.0f, -0.06f,  0.46f}, 0.16f, 0.14f, 0.13f, muzzle, muzzle * 0.85f, 0.0f},
            {{0.0f, -0.07f,  0.54f}, 0.12f, 0.10f, 0.095f, {0.10f, 0.08f, 0.07f}, {0.12f, 0.10f, 0.09f}, 0.0f},
            {{0.0f, -0.08f,  0.58f}, 0.07f, 0.06f, 0.06f, {0.08f, 0.07f, 0.06f}, {0.08f, 0.07f, 0.06f}, 0.0f},
        };
        mb.addLoft(head, 7, 12, 6.0f, 0.10f, 0.04f, false);
        mb.addSphere({-0.19f, 0.10f, 0.24f}, 0.036f, 0.036f, 0.036f, 4, 7, {0.06f, 0.05f, 0.05f}, 4.0f);
        mb.addSphere({ 0.19f, 0.10f, 0.24f}, 0.036f, 0.036f, 0.036f, 4, 7, {0.06f, 0.05f, 0.05f}, 4.0f);
        mb.addSphere({-0.26f, 0.29f, 0.08f}, 0.12f, 0.12f, 0.090f, 5, 8, coatD, 6.0f);
        mb.addSphere({ 0.26f, 0.29f, 0.08f}, 0.12f, 0.12f, 0.090f, 5, 8, coatD, 6.0f);
        lib.meshes[MESH_BEAR_HEAD] = mb.finalize(arena);
    }
    // MESH_BEAR_LEG (upper heavy leg pivot {0,0,0} -> elbow/knee {0,-0.40,0})
    {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 360, 1020);
        const Vec3 coatD{0.34f, 0.24f, 0.16f};
        const Vec3 coatM{0.44f, 0.31f, 0.20f};
        const MeshBuilder::LoftRing leg[4] = {
            {{0.0f,  0.06f, 0.00f}, 0.24f, 0.26f, 0.26f, coatM, coatM, 0.0f},
            {{0.0f, -0.10f, 0.01f}, 0.22f, 0.23f, 0.23f, coatM, coatD, 0.0f},
            {{0.0f, -0.26f, 0.00f}, 0.19f, 0.20f, 0.20f, coatD, coatD, 0.0f},
            {{0.0f, -0.40f, 0.00f}, 0.18f, 0.19f, 0.19f, coatD, coatD, 0.0f},
        };
        mb.addLoft(leg, 4, 10, 6.0f, 0.08f, 0.05f, false);
        lib.meshes[MESH_BEAR_LEG] = mb.finalize(arena);
    }
    // MESH_BEAR_LOWER_LEG (148): elbow/knee pivot {0,0,0} -> broad clawed paw {0,-0.38,0.16}
    {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 360, 1020);
        const Vec3 coatD{0.34f, 0.24f, 0.16f};
        const Vec3 claw{0.16f, 0.14f, 0.12f};
        const MeshBuilder::LoftRing leg[4] = {
            {{0.0f,  0.03f, 0.00f}, 0.18f, 0.19f, 0.19f, coatD, coatD, 0.0f},
            {{0.0f, -0.24f, 0.02f}, 0.17f, 0.18f, 0.18f, coatD, coatD, 0.0f},
            {{0.0f, -0.34f, 0.09f}, 0.19f, 0.13f, 0.11f, coatD * 0.85f, coatD * 0.85f, 0.0f},
            {{0.0f, -0.38f, 0.17f}, 0.21f, 0.09f, 0.07f, claw, claw, 0.0f},
        };
        mb.addLoft(leg, 4, 10, 6.0f, 0.06f, 0.03f, false);
        lib.meshes[MESH_BEAR_LOWER_LEG] = mb.finalize(arena);
    }

    // Authentic Crouched Frog body (hind legs moved to MESH_FROG_LEG = 149 so they kick back during hops!)
    {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 760, 2200);
        const Vec3 back{0.20f, 0.56f, 0.20f};
        const Vec3 spot{0.12f, 0.36f, 0.14f};
        const Vec3 belly{0.82f, 0.86f, 0.62f};
        const MeshBuilder::LoftRing body[6] = {
            {{0.0f, 0.11f, -0.22f}, 0.12f, 0.09f, 0.08f, spot, belly, 0.0f},
            {{0.0f, 0.16f, -0.10f}, 0.20f, 0.13f, 0.11f, back, belly, 0.0f},
            {{0.0f, 0.21f,  0.04f}, 0.21f, 0.13f, 0.12f, back, belly, 0.0f},
            {{0.0f, 0.24f,  0.16f}, 0.17f, 0.11f, 0.10f, back, belly, 0.0f},
            {{0.0f, 0.24f,  0.24f}, 0.11f, 0.07f, 0.06f, back, belly, 0.0f},
            {{0.0f, 0.23f,  0.28f}, 0.06f, 0.04f, 0.04f, spot, belly, 0.0f},
        };
        mb.addLoft(body, 6, 12, 6.0f, 0.04f, 0.03f, false);
        mb.addSphere({-0.115f, 0.335f, 0.17f}, 0.064f, 0.064f, 0.064f, 5, 8, {0.96f, 0.88f, 0.24f}, 5.0f);
        mb.addSphere({ 0.115f, 0.335f, 0.17f}, 0.064f, 0.064f, 0.064f, 5, 8, {0.96f, 0.88f, 0.24f}, 5.0f);
        for (int s = -1; s <= 1; s += 2) {
            float sx = static_cast<float>(s);
            mb.addCapsule({sx * 0.15f, 0.16f, 0.12f}, {sx * 0.18f, 0.04f, 0.20f}, 0.038f, 0.025f, 6, 3, back, belly, 6.0f);
        }
        lib.meshes[MESH_FROG] = mb.finalize(arena);
    }
    // MESH_FROG_LEG (149): single hind Z-folded kicking leg pivoted at hip {0,0,0}
    {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 260, 760);
        const Vec3 back{0.20f, 0.56f, 0.20f};
        const Vec3 spot{0.12f, 0.36f, 0.14f};
        const Vec3 belly{0.82f, 0.86f, 0.62f};
        mb.addCapsule({0.0f, 0.00f, 0.00f}, {0.0f, -0.02f, -0.18f}, 0.080f, 0.068f, 7, 3, back, spot, 6.0f);
        mb.addCapsule({0.0f, -0.02f, -0.18f}, {0.0f, -0.10f, 0.02f}, 0.058f, 0.042f, 7, 3, back, belly, 6.0f);
        mb.addCapsule({0.0f, -0.10f, 0.02f}, {0.0f, -0.12f, 0.13f}, 0.038f, 0.022f, 6, 3, spot, spot, 6.0f);
        lib.meshes[MESH_FROG_LEG] = mb.finalize(arena);
    }

    // Butterfly (body + arched scalloped patterned veined wings)
    {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 120, 260);
        mb.addCapsule({0, 0, -0.12f}, {0, 0, 0.12f}, 0.026f, 0.030f, 6, 3, {0.14f, 0.11f, 0.09f}, {0.14f, 0.11f, 0.09f}, 6.0f);
        lib.meshes[MESH_BUTTERFLY_BODY] = mb.finalize(arena);
    }
    auto buildWing = [&](MeshId id, float sign) {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 96, 192);
        // Arched forewing panel with subtle vein ridges & scalloped dark margin
        uint32_t a = mb.addV({0, 0, 0.02f}, {0, 1, 0}, {0.95f, 0.85f, 0.45f}, 5.0f);
        uint32_t b = mb.addV({sign * 0.20f, 0.045f, 0.17f}, {0, 1, 0}, {1.0f, 0.96f, 0.72f}, 5.0f);
        uint32_t c = mb.addV({sign * 0.26f, 0.052f, 0.03f}, {0, 1, 0}, {1.0f, 0.90f, 0.50f}, 5.0f);
        uint32_t d = mb.addV({sign * 0.14f, 0.025f, -0.03f}, {0, 1, 0}, {0.92f, 0.78f, 0.36f}, 5.0f);
        mb.addQuad(a, b, c, d);
        mb.addQuad(d, c, b, a);
        uint32_t b2 = mb.addV({sign * 0.29f, 0.032f, 0.21f}, {0, 1, 0}, {0.20f, 0.18f, 0.18f}, 5.0f);
        uint32_t c2 = mb.addV({sign * 0.35f, 0.036f, 0.02f}, {0, 1, 0}, {0.24f, 0.22f, 0.22f}, 5.0f);
        mb.addQuad(b, b2, c2, c);
        mb.addQuad(c, c2, b2, b);
        // Fine raised wing veins
        mb.addCapsule({0, 0.01f, 0.02f}, {sign * 0.23f, 0.045f, 0.12f}, 0.008f, 0.004f, 4, 2, {0.16f, 0.14f, 0.14f}, {0.16f, 0.14f, 0.14f}, 4.0f);
        mb.addCapsule({0, 0.01f, 0.01f}, {sign * 0.24f, 0.042f, 0.02f}, 0.007f, 0.004f, 4, 2, {0.16f, 0.14f, 0.14f}, {0.16f, 0.14f, 0.14f}, 4.0f);
        // Rounded scalloped hindwing
        uint32_t e = mb.addV({0, 0, -0.02f}, {0, 1, 0}, {0.96f, 0.82f, 0.38f}, 5.0f);
        uint32_t f = mb.addV({sign * 0.21f, 0.030f, -0.06f}, {0, 1, 0}, {1.0f, 0.92f, 0.56f}, 5.0f);
        uint32_t g = mb.addV({sign * 0.16f, 0.015f, -0.23f}, {0, 1, 0}, {0.26f, 0.22f, 0.22f}, 5.0f);
        uint32_t h = mb.addV({0, 0, -0.15f}, {0, 1, 0}, {0.92f, 0.80f, 0.36f}, 5.0f);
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

    // Peaceful ~3.9m World of Warcraft-style Mountain/Stone Giant (stocky hunched silhouette, craggy boulder pauldrons, rune belt, braided beard, huge forearms/fists!)
    {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 3000, 9600);
        const Vec3 stone{0.58f, 0.62f, 0.66f};
        const Vec3 stoneD{0.36f, 0.40f, 0.45f};
        const Vec3 moss{0.26f, 0.42f, 0.24f};
        const Vec3 belt{0.40f, 0.26f, 0.14f};
        const Vec3 beard{0.82f, 0.85f, 0.88f};

        // Massive stocky hunched barrel chest leaning forward (+Z)
        const MeshBuilder::LoftRing torso[8] = {
            {{0.0f, 1.42f, 0.00f}, 0.68f, 0.48f, 0.48f, stoneD, stoneD, 0.0f},
            {{0.0f, 1.72f, 0.04f}, 0.72f, 0.54f, 0.50f, belt, belt, 0.0f},
            {{0.0f, 2.08f, 0.10f}, 0.84f, 0.64f, 0.58f, stone, stoneD, 0.0f},
            {{0.0f, 2.48f, 0.18f}, 0.96f, 0.74f, 0.64f, stone, stone, 0.0f},
            {{0.0f, 2.86f, 0.22f}, 1.02f, 0.76f, 0.66f, stone, moss, 0.0f},
            {{0.0f, 3.12f, 0.20f}, 0.86f, 0.64f, 0.56f, stone, stone, 0.0f},
            {{0.0f, 3.24f, 0.22f}, 0.52f, 0.44f, 0.42f, stoneD, stone, 0.0f},
            {{0.0f, 3.30f, 0.26f}, 0.42f, 0.36f, 0.36f, stone, stone, 0.0f},
        };
        mb.addLoft(torso, 8, 14, 2.0f, 0.12f, 0.10f, false);
        // Rune belt buckle & stone loincloth skirt
        mb.addBox({0.0f, 1.72f, 0.58f}, {0.22f, 0.18f, 0.08f}, {0.86f, 0.72f, 0.32f}, 4.0f);
        const MeshBuilder::LoftRing loin[4] = {
            {{0.0f, 1.62f, 0.02f}, 0.76f, 0.54f, 0.54f, stoneD, stoneD, 0.0f},
            {{0.0f, 1.38f, 0.02f}, 0.80f, 0.58f, 0.58f, stoneD, stoneD, 0.0f},
            {{0.0f, 1.18f, 0.02f}, 0.76f, 0.56f, 0.56f, stoneD * 0.85f, stoneD * 0.85f, 0.0f},
            {{0.0f, 1.06f, 0.02f}, 0.70f, 0.50f, 0.50f, stoneD * 0.78f, stoneD * 0.78f, 0.0f},
        };
        mb.addLoft(loin, 4, 12, 2.0f, 0.06f, 0.06f, false);

        // Iconic oversized WoW craggy boulder shoulder pauldrons!
        mb.addCragRock({-1.05f, 3.05f, 0.14f}, 0.56f, 0.44f, 0.52f, stone, 809u, 0.0f, 2.0f);
        mb.addCragRock({ 1.05f, 3.05f, 0.14f}, 0.56f, 0.44f, 0.52f, stone, 821u, 0.0f, 2.0f);

        // Heavy hunched stone head (max py ~3.92m!), deep brow, glowing eyes & braided beard
        mb.addSphere({0.0f, 3.42f, 0.34f}, 0.44f, 0.42f, 0.44f, 8, 12, stone, 2.0f, 0.0f, 0.06f, 307u);
        mb.addBox({0.0f, 3.55f, 0.70f}, {0.32f, 0.08f, 0.12f}, stoneD, 2.0f);
        mb.addSphere({-0.16f, 3.48f, 0.72f}, 0.065f, 0.055f, 0.05f, 4, 7, {1.0f, 0.82f, 0.38f}, 5.0f);
        mb.addSphere({ 0.16f, 3.48f, 0.72f}, 0.065f, 0.055f, 0.05f, 4, 7, {1.0f, 0.82f, 0.38f}, 5.0f);
        const MeshBuilder::LoftRing beardR[4] = {
            {{0.0f, 3.28f, 0.62f}, 0.32f, 0.18f, 0.18f, beard, beard, 0.04f},
            {{0.0f, 2.94f, 0.72f}, 0.34f, 0.20f, 0.18f, beard, beard, 0.10f},
            {{0.0f, 2.58f, 0.76f}, 0.24f, 0.16f, 0.15f, beard * 0.9f, beard * 0.9f, 0.18f},
            {{0.0f, 2.28f, 0.75f}, 0.11f, 0.09f, 0.09f, beard * 0.8f, beard * 0.8f, 0.26f},
        };
        mb.addLoft(beardR, 4, 10, 6.0f, 0.05f, 0.07f, false);

        lib.meshes[MESH_GIANT_BODY] = mb.finalize(arena);
    }
    {
        // Oversized heavy WoW mountain giant forearm & granite fist (pivot {0,0,0} at shoulder, length ~1.72m)
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 750, 2200);
        const Vec3 stone{0.58f, 0.62f, 0.66f};
        const Vec3 stoneD{0.34f, 0.38f, 0.43f};
        const MeshBuilder::LoftRing armR[6] = {
            {{0.0f,  0.08f, 0.00f}, 0.28f, 0.28f, 0.28f, stone, stone, 0.0f},
            {{0.0f, -0.34f, 0.02f}, 0.26f, 0.26f, 0.26f, stone, stone, 0.0f},
            {{0.0f, -0.78f, 0.05f}, 0.28f, 0.28f, 0.28f, stoneD, stoneD, 0.0f},
            {{0.0f, -1.16f, 0.08f}, 0.32f, 0.32f, 0.32f, stoneD, stoneD, 0.0f}, // oversized forearm!
            {{0.0f, -1.48f, 0.12f}, 0.34f, 0.34f, 0.34f, stone, stone, 0.0f},   // giant rocky fist!
            {{0.0f, -1.68f, 0.14f}, 0.28f, 0.26f, 0.26f, stone * 0.9f, stone * 0.9f, 0.0f},
        };
        mb.addLoft(armR, 6, 10, 2.0f, 0.08f, 0.10f, false);
        lib.meshes[MESH_GIANT_ARM] = mb.finalize(arena);
    }
    {
        // Short thick stone pillar legs with carved shin plates (pivot {0,0,0} at hip y=1.48, foot bottom y=-1.48)
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 650, 1900);
        const Vec3 stone{0.52f, 0.56f, 0.60f};
        const Vec3 stoneD{0.34f, 0.38f, 0.42f};
        const MeshBuilder::LoftRing legR[6] = {
            {{0.0f,  0.10f, 0.00f}, 0.34f, 0.36f, 0.36f, stoneD, stoneD, 0.0f},
            {{0.0f, -0.32f, 0.02f}, 0.32f, 0.34f, 0.34f, stoneD, stoneD, 0.0f},
            {{0.0f, -0.74f, 0.00f}, 0.30f, 0.32f, 0.32f, stone, stone, 0.0f},
            {{0.0f, -1.12f, 0.02f}, 0.32f, 0.34f, 0.34f, stone, stone, 0.0f},
            {{0.0f, -1.36f, 0.08f}, 0.34f, 0.28f, 0.28f, stoneD, stoneD, 0.0f},
            {{0.0f, -1.44f, 0.18f}, 0.35f, 0.18f, 0.16f, stoneD * 0.85f, stoneD * 0.85f, 0.0f},
        };
        mb.addLoft(legR, 6, 10, 2.0f, 0.08f, 0.04f, false);
        lib.meshes[MESH_GIANT_LEG] = mb.finalize(arena);
    }
}

void buildGrassAndQuad(MeshLibrary& lib, Arena& arena, Arena& scratch) {
    // Gladiator-style natural meadow cluster:
    // 7 slender, gracefully arching 3-segment stalks + 2 delicate optional wildflowers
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

            // 3 segments curving smoothly outward with lifted root brightness so blades melt seamlessly into the meadow!
            float t[4] = {0.0f, 0.34f, 0.69f, 1.0f};
            float w[4] = {wBase, wBase * 0.78f, wBase * 0.42f, 0.0f};
            Vec3 col[4] = {
                {0.065f, 0.195f, 0.055f}, // deep meadow-matched root blending invisibly into shaded ground
                {0.115f, 0.285f, 0.075f}, // rich natural emerald mid blade
                {0.210f, 0.390f, 0.105f}, // sunlit olive-emerald upper blade
                {0.380f, 0.480f, 0.150f}, // soft warm sun-touched tip
            };

            uint32_t rowL[3], rowR[3];
            for (int k = 0; k < 3; ++k) {
                float u = t[k];
                float bend = u * u * curveOut;
                float py = u * h - u * u * curveOut * 0.18f;
                Vec3 center{ox + fwd.x * bend, py, oz + fwd.z * bend};
                float ao = m_lerp(0.64f, 1.06f, u);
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

void buildFishingAndSeaweedMeshes(MeshLibrary& lib, Arena& arena, Arena& scratch) {
    // MESH_SEAWEED (139): swaying multi-ribbon underwater kelp / seagrass cluster
    {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 360, 720);
        const Vec3 baseCol{0.05f, 0.24f, 0.14f};
        const Vec3 tipCol{0.18f, 0.52f, 0.26f};
        constexpr int BLADES = 7;
        constexpr int SEGS = 4;
        for (int b = 0; b < BLADES; ++b) {
            float ang = static_cast<float>(b) / BLADES * TWO_PI + 0.3f;
            float sa, ca; m_sincosf(ang, sa, ca);
            float rad = (b == 0) ? 0.0f : 0.16f + (b % 3) * 0.08f;
            float bx = ca * rad;
            float bz = sa * rad;
            float bh = 1.05f + (b % 4) * 0.28f;
            float hw0 = 0.085f;
            Vec3 side{-sa, 0.0f, ca};
            uint32_t start = mb.verts.count;
            for (int s = 0; s <= SEGS; ++s) {
                float t = static_cast<float>(s) / SEGS;
                float curve = m_sinf(t * 2.4f + b * 1.1f) * 0.18f * t;
                Vec3 c{bx + ca * curve, t * bh, bz + sa * curve};
                float hw = hw0 * (1.0f - t * 0.72f);
                Vec3 col = lerp(baseCol, tipCol, t);
                Vec3 n = normalize({ca * 0.35f, 0.85f, sa * 0.35f});
                float ww = t * 0.85f;
                float ao = m_lerp(0.62f, 1.0f, t);
                mb.addV(c - side * hw, n, col, 1.0f, ww, ao);
                mb.addV(c + side * hw, n, col, 1.0f, ww, ao);
            }
            for (int s = 0; s < SEGS; ++s) {
                uint32_t i0 = start + s * 2;
                mb.addQuad(i0, i0 + 1, i0 + 3, i0 + 2);
                mb.addQuad(i0, i0 + 2, i0 + 3, i0 + 1);
            }
        }
        lib.meshes[MESH_SEAWEED] = mb.finalize(arena);
    }

    // MESH_FISHING_DOCK (140): rustic wooden pier along +X [-0.6 .. 6.6], deck top y = 0.52
    {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 1800, 5200);
        const Vec3 plankA{0.38f, 0.25f, 0.14f};
        const Vec3 plankB{0.31f, 0.20f, 0.11f};
        const Vec3 beam{0.24f, 0.16f, 0.09f};
        const Vec3 postCol{0.26f, 0.17f, 0.10f};
        const Vec3 ropeCol{0.62f, 0.52f, 0.34f};
        // Cross stringer beams underneath planks
        mb.addBox({3.0f, 0.36f, -1.05f}, {3.65f, 0.10f, 0.12f}, beam, 3.0f);
        mb.addBox({3.0f, 0.36f,  1.05f}, {3.65f, 0.10f, 0.12f}, beam, 3.0f);
        // Wide sloped wooden shore approach ramp [-2.45 .. -0.45] meeting the deck cleanly at y=0.52
        Vec3 rAxis = normalize({2.00f, 0.54f, 0.0f});
        Vec3 rUp = normalize({-0.54f, 2.00f, 0.0f});
        mb.addOrientedBox({-1.45f, 0.09f, -1.05f}, {1.06f, 0.09f, 0.12f}, rAxis, rUp, {0, 0, 1}, beam, 3.0f);
        mb.addOrientedBox({-1.45f, 0.09f,  1.05f}, {1.06f, 0.09f, 0.12f}, rAxis, rUp, {0, 0, 1}, beam, 3.0f);
        for (int r = 0; r < 6; ++r) {
            float t = static_cast<float>(r) / 5.0f;
            float rx = m_lerp(-2.35f, -0.75f, t);
            float ry = m_lerp(-0.08f, 0.42f, t);
            mb.addOrientedBox({rx, ry, 0.0f}, {0.17f, 0.045f, 1.38f}, rAxis, rUp, {0, 0, 1}, (r & 1) ? plankA : plankB, 3.0f);
        }
        // Individual weathered deck planks
        for (int i = 0; i < 18; ++i) {
            float px = -0.45f + i * 0.40f;
            Vec3 pCol = (i & 1) ? plankA : plankB;
            float wJitter = (i % 3 == 0) ? 0.02f : 0.0f;
            mb.addBox({px, 0.48f, 0.0f}, {0.175f, 0.04f, 1.32f + wJitter}, pCol, 3.0f);
        }
        // Deep sturdy timber pilings reaching riverbed/lakebed (y = -4.2) + rope cleats
        const float pxPos[4] = {0.2f, 2.3f, 4.4f, 6.35f};
        for (int i = 0; i < 4; ++i) {
            float topY = (i == 0 || i == 3) ? 1.48f : 1.24f;
            for (int s = -1; s <= 1; s += 2) {
                float pz = s * 1.18f;
                mb.addCylinder({pxPos[i], -4.2f, pz}, 0.14f, 0.115f, topY + 4.2f, 8, postCol, postCol, 3.0f);
                // Rope collar wrap near top of post
                mb.addCylinder({pxPos[i], topY - 0.24f, pz}, 0.135f, 0.135f, 0.12f, 8, ropeCol, ropeCol, 3.0f);
            }
        }
        // Gentle sagging dockside rope rail on one side (+Z) leaving +X end completely clear
        for (int i = 0; i < 3; ++i) {
            Vec3 p0{pxPos[i], (i == 0 ? 1.24f : 1.00f), 1.18f};
            Vec3 p1{pxPos[i + 1], (i == 2 ? 1.24f : 1.00f), 1.18f};
            Vec3 pm = (p0 + p1) * 0.5f + Vec3{0, -0.14f, 0};
            mb.addCapsule(p0, pm, 0.032f, 0.032f, 6, 2, ropeCol, ropeCol, 3.0f);
            mb.addCapsule(pm, p1, 0.032f, 0.032f, 6, 2, ropeCol, ropeCol, 3.0f);
        }
        // Small resting wood rod-fork holder at end of pier
        mb.addCylinder({5.75f, 0.52f, -0.58f}, 0.045f, 0.035f, 0.52f, 6, beam, beam, 3.0f);
        lib.meshes[MESH_FISHING_DOCK] = mb.finalize(arena);
    }

    // MESH_FISHING_ROD (141): wooden handle, brass reel, tapering flexible shaft along +Z
    {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 420, 1200);
        const Vec3 cork{0.66f, 0.48f, 0.28f};
        const Vec3 rodDark{0.30f, 0.19f, 0.11f};
        const Vec3 rodTip{0.62f, 0.44f, 0.22f};
        const Vec3 brass{0.84f, 0.68f, 0.26f};
        // Handle & cork grip
        mb.addCapsule({0.0f, 0.0f, -0.22f}, {0.0f, 0.04f, 0.34f}, 0.032f, 0.028f, 7, 2, cork, cork, 3.0f);
        // Spinning reel housing & spool
        mb.addSphere({0.0f, -0.045f, 0.26f}, 0.055f, 0.055f, 0.068f, 5, 8, brass, 4.0f);
        // Tapering curved blank extending forward (+Z)
        mb.addCapsule({0.0f, 0.04f, 0.34f}, {0.0f, 0.16f, 1.15f}, 0.024f, 0.017f, 6, 3, rodDark, rodDark, 3.0f);
        mb.addCapsule({0.0f, 0.16f, 1.15f}, {0.0f, 0.28f, 2.02f}, 0.017f, 0.011f, 6, 3, rodDark, rodTip, 3.0f);
        mb.addCapsule({0.0f, 0.28f, 2.02f}, {0.0f, 0.36f, 2.86f}, 0.011f, 0.005f, 5, 3, rodTip, rodTip, 3.0f);
        lib.meshes[MESH_FISHING_ROD] = mb.finalize(arena);
    }

    // MESH_FISHING_JIG (142): gleaming red-gold fishing jig lure + feathered tail & bobber collar
    {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 240, 680);
        mb.addSphere({0.0f, 0.04f, 0.0f}, 0.095f, 0.105f, 0.095f, 6, 10, {0.96f, 0.22f, 0.14f}, 5.0f);
        mb.addSphere({0.0f, -0.05f, 0.0f}, 0.075f, 0.065f, 0.075f, 5, 8, {0.98f, 0.94f, 0.88f}, 5.0f);
        mb.addCapsule({0.0f, -0.08f, 0.0f}, {0.0f, -0.26f, -0.06f}, 0.032f, 0.012f, 6, 3, {0.98f, 0.78f, 0.22f}, {0.98f, 0.78f, 0.22f}, 5.0f);
        lib.meshes[MESH_FISHING_JIG] = mb.finalize(arena);
    }

    // MESH_FISHING_LINE (143): thin solid unit segment along +Z [0 .. 1]
    {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 36, 60);
        mb.addBox({0.0f, 0.0f, 0.5f}, {0.014f, 0.014f, 0.5f}, {0.92f, 0.95f, 0.98f}, 5.0f);
        lib.meshes[MESH_FISHING_LINE] = mb.finalize(arena);
    }
}

} // namespace

static void buildForestCottagesAndCreatures(MeshLibrary& lib, Arena& arena, Arena& scratch) {
    // MESH_FOREST_COTTAGE_A (151): Half-timbered thatched woodland cottage w/ dormer, stone chimney, table, flowerboxes & koi pond (bild.png!)
    {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 22000, 68000);
        const Vec3 stoneD{0.34f, 0.36f, 0.35f};
        const Vec3 stoneM{0.44f, 0.46f, 0.43f};
        const Vec3 plaster{0.78f, 0.72f, 0.58f};
        const Vec3 oakD{0.25f, 0.17f, 0.11f};
        const Vec3 thatchD{0.46f, 0.35f, 0.19f};
        const Vec3 thatchL{0.62f, 0.49f, 0.28f};
        const Vec3 glow{1.0f, 0.78f, 0.38f};
        const Vec3 moss{0.18f, 0.40f, 0.14f};
        const Vec3 bloom{0.92f, 0.44f, 0.32f};

        // Deep sunken stone foundation plinth (-0.65..0.62) + cream wattle-and-daub plaster main hall
        mb.addBox({0.0f, -0.015f, 0.0f}, {3.68f, 0.635f, 2.58f}, stoneD, 2.0f);
        mb.addBox({0.0f, 1.85f, 0.0f}, {3.40f, 1.35f, 2.28f}, plaster, 11.0f);

        // Dark oak half-timber framing posts, horizontal rails & diagonal braces
        for (int ix = -1; ix <= 1; ++ix) {
            float x = ix * 3.36f;
            for (int iz = -1; iz <= 1; iz += 2) {
                mb.addBox({x, 1.85f, iz * 2.28f}, {0.14f, 1.38f, 0.14f}, oakD, 12.0f);
            }
        }
        for (int iz = -1; iz <= 1; iz += 2) {
            float z = iz * 2.30f;
            mb.addBox({0.0f, 0.62f, z}, {3.46f, 0.11f, 0.11f}, oakD, 12.0f);
            mb.addBox({0.0f, 1.88f, z}, {3.46f, 0.11f, 0.11f}, oakD, 12.0f);
            mb.addBox({0.0f, 3.12f, z}, {3.46f, 0.12f, 0.12f}, oakD, 12.0f);
            mb.addBox({-1.68f, 1.85f, z}, {0.11f, 1.34f, 0.11f}, oakD, 12.0f);
            mb.addBox({ 1.68f, 1.85f, z}, {0.11f, 1.34f, 0.11f}, oakD, 12.0f);
            // Softly glowing leaded-glass mullioned cottage windows (mat=15)
            mb.addBox({-1.05f, 1.68f, iz * 2.31f}, {0.42f, 0.44f, 0.08f}, glow, 15.0f);
            mb.addBox({ 2.45f, 1.68f, iz * 2.31f}, {0.42f, 0.44f, 0.08f}, glow, 15.0f);
            // Window framing cross-mullions & outer timber frames
            mb.addBox({-1.05f, 1.68f, iz * 2.36f}, {0.04f, 0.46f, 0.04f}, oakD, 12.0f);
            mb.addBox({ 2.45f, 1.68f, iz * 2.36f}, {0.04f, 0.46f, 0.04f}, oakD, 12.0f);
            // Window flower boxes w/ leafy tufts
            mb.addBox({-1.05f, 1.18f, iz * 2.44f}, {0.46f, 0.09f, 0.14f}, oakD, 12.0f);
            mb.addSphere({-1.05f, 1.31f, iz * 2.46f}, 0.44f, 0.12f, 0.16f, 4, 7, moss, 1.0f);
            mb.addBox({ 2.45f, 1.18f, iz * 2.44f}, {0.46f, 0.09f, 0.14f}, oakD, 12.0f);
            mb.addSphere({ 2.45f, 1.31f, iz * 2.46f}, 0.44f, 0.12f, 0.16f, 4, 7, moss, 1.0f);
        }
        // Subtle flower blossoms in front windowboxes
        mb.addSphere({-1.18f, 1.39f, 2.48f}, 0.08f, 0.07f, 0.08f, 4, 6, bloom, 1.0f);
        mb.addSphere({-0.88f, 1.40f, 2.48f}, 0.07f, 0.06f, 0.07f, 4, 6, {0.98f, 0.84f, 0.34f}, 1.0f);
        mb.addSphere({ 2.35f, 1.39f, 2.48f}, 0.08f, 0.07f, 0.08f, 4, 6, bloom, 1.0f);
        // Side gable glowing windows
        mb.addBox({-3.42f, 1.82f, 0.0f}, {0.07f, 0.40f, 0.38f}, glow, 15.0f);
        mb.addBox({ 3.42f, 1.82f, 0.0f}, {0.07f, 0.40f, 0.38f}, glow, 15.0f);
        // Diagonal timber braces on front corners
        mb.addOrientedBox({-2.55f, 2.45f, 2.31f}, {0.72f, 0.08f, 0.08f}, normalize({0.78f, 0.62f, 0.0f}), {0, 0, 1}, normalize({-0.62f, 0.78f, 0.0f}), oakD, 12.0f);
        mb.addOrientedBox({ 2.55f, 1.25f, 2.31f}, {0.72f, 0.08f, 0.08f}, normalize({-0.78f, 0.62f, 0.0f}), {0, 0, 1}, normalize({-0.62f, -0.78f, 0.0f}), oakD, 12.0f);

        // Front projecting entrance porch wing + arched wooden door
        mb.addBox({0.92f, 1.48f, 2.95f}, {1.05f, 1.25f, 0.78f}, plaster, 11.0f);
        mb.addBox({0.92f, 1.18f, 3.74f}, {0.48f, 0.88f, 0.08f}, {0.34f, 0.22f, 0.12f}, 12.0f);
        mb.addBox({0.92f, 2.15f, 3.74f}, {0.52f, 0.10f, 0.12f}, oakD, 12.0f);

        // Steep sculpted overhanging layered golden-brown thatched gable roof (mat=13)
        mb.addOrientedBox({0.0f, 4.18f,  1.45f}, {4.02f, 0.30f, 2.18f}, {1, 0, 0}, normalize({0, 0.78f, -0.62f}), normalize({0, 0.62f, 0.78f}), thatchL, 13.0f);
        mb.addOrientedBox({0.0f, 4.18f, -1.45f}, {4.02f, 0.30f, 2.18f}, {1, 0, 0}, normalize({0, 0.78f,  0.62f}), normalize({0,-0.62f, 0.78f}), thatchD, 13.0f);
        mb.addCapsule({-4.02f, 5.26f, 0.0f}, {4.02f, 5.26f, 0.0f}, 0.38f, 0.38f, 8, 3, thatchD, thatchL, 13.0f);
        // Solid triangular gable fill blocks
        mb.addOrientedBox({-3.36f, 3.65f, 0.0f}, {0.14f, 1.15f, 1.15f}, {1, 0, 0}, normalize({0, 0.707f, 0.707f}), normalize({0, -0.707f, 0.707f}), plaster, 11.0f);
        mb.addOrientedBox({ 3.36f, 3.65f, 0.0f}, {0.14f, 1.15f, 1.15f}, {1, 0, 0}, normalize({0, 0.707f, 0.707f}), normalize({0, -0.707f, 0.707f}), plaster, 11.0f);

        // Porch thatched roof & charming front dormer window
        mb.addOrientedBox({0.92f, 3.10f, 3.05f}, {1.32f, 0.24f, 1.10f}, {1, 0, 0}, normalize({0, 0.86f, -0.50f}), normalize({0, 0.50f, 0.86f}), thatchL, 13.0f);
        mb.addBox({-1.15f, 3.92f, 1.68f}, {0.58f, 0.52f, 0.62f}, plaster, 11.0f);
        mb.addBox({-1.15f, 3.92f, 2.31f}, {0.32f, 0.30f, 0.06f}, glow, 15.0f);
        mb.addOrientedBox({-1.15f, 4.46f, 1.72f}, {0.74f, 0.18f, 0.74f}, {1, 0, 0}, normalize({0, 0.90f, -0.44f}), normalize({0, 0.44f, 0.90f}), thatchL, 13.0f);

        // Tall craggy fieldstone chimney on right back edge
        mb.addCragRock({2.05f, 3.65f, -1.65f}, 0.68f, 1.95f, 0.68f, stoneD, 1101u, 0.0f, 2.0f, 6, 8);
        mb.addCragRock({2.05f, 5.55f, -1.65f}, 0.58f, 0.85f, 0.58f, stoneM, 1109u, 0.45f, 2.0f, 6, 8);
        mb.addBox({2.05f, 6.28f, -1.65f}, {0.56f, 0.12f, 0.56f}, stoneD, 2.0f);

        // Outdoor wooden garden table & benches beside porch
        mb.addBox({-1.15f, 0.72f, 3.85f}, {0.92f, 0.06f, 0.52f}, {0.42f, 0.29f, 0.17f}, 12.0f);
        mb.addBox({-1.85f, 0.36f, 3.85f}, {0.09f, 0.36f, 0.42f}, oakD, 12.0f);
        mb.addBox({-0.45f, 0.36f, 3.85f}, {0.09f, 0.36f, 0.42f}, oakD, 12.0f);
        mb.addBox({-1.15f, 0.42f, 4.58f}, {0.82f, 0.06f, 0.18f}, {0.42f, 0.29f, 0.17f}, 12.0f);

        // Flagstone garden stepping stones curving from porch past koi pond
        for (int s = 0; s < 5; ++s) {
            float sx = 1.05f + (s > 2 ? (s - 2) * 0.22f : 0.0f);
            float sz = 4.15f + s * 0.72f;
            mb.addCragRock({sx, 0.05f, sz}, 0.46f, 0.10f, 0.34f, (s & 1) ? stoneM : stoneD, 1181u + s * 7u, 0.4f, 2.0f, 6, 8);
        }

        // Charming stone-ringed garden lily/koi pond right in front (mat=4 animated water!)
        mb.addCylinder({-0.65f, 0.01f, 5.95f}, 1.38f, 1.38f, 0.08f, 12, {0.08f, 0.30f, 0.34f}, {0.12f, 0.42f, 0.46f}, 4.0f, 0, 0, true, true);
        for (int i = 0; i < 10; ++i) {
            float a = i * (TWO_PI / 10.0f);
            float sa, ca; m_sincosf(a, sa, ca);
            mb.addCragRock({-0.65f + ca * 1.44f, 0.08f, 5.95f + sa * 1.44f}, 0.32f, 0.22f, 0.28f, (i & 1) ? stoneM : stoneD, 1121u + i * 7u, 0.35f, 2.0f, 6, 8);
        }
        // Lily pads & tiny orange koi flecks
        mb.addCylinder({-0.95f, 0.09f, 5.75f}, 0.24f, 0.24f, 0.03f, 8, moss, moss * 1.1f, 1.0f, 0, 0, true, true);
        mb.addCylinder({-0.30f, 0.09f, 6.20f}, 0.22f, 0.22f, 0.03f, 8, moss * 0.95f, moss * 1.12f, 1.0f, 0, 0, true, true);
        mb.addSphere({-0.55f, 0.10f, 5.65f}, 0.10f, 0.04f, 0.05f, 4, 6, {0.98f, 0.48f, 0.14f}, 5.0f);
        mb.addSphere({-0.88f, 0.10f, 6.25f}, 0.09f, 0.04f, 0.05f, 4, 6, {0.98f, 0.72f, 0.20f}, 5.0f);

        // Roof edge moss accents (mat=14 lush velvet moss) + hanging corner ivy + warm porch lantern
        mb.addSphere({-2.25f, 4.95f,  0.42f}, 0.65f, 0.22f, 0.48f, 5, 8, moss, 14.0f, 0.0f, 0.18f, 1151u);
        mb.addSphere({ 1.85f, 4.88f, -0.52f}, 0.72f, 0.24f, 0.52f, 5, 8, moss * 1.06f, 14.0f, 0.0f, 0.18f, 1153u);
        mb.addSphere({-3.52f, 2.75f,  2.36f}, 0.28f, 0.62f, 0.22f, 4, 7, moss, 1.0f, 0.0f, 0.14f, 1163u);
        mb.addSphere({ 3.52f, 2.65f,  2.36f}, 0.26f, 0.58f, 0.22f, 4, 7, moss * 1.08f, 1.0f, 0.0f, 0.14f, 1167u);
        mb.addSphere({-3.48f, 2.72f, -2.36f}, 0.30f, 0.64f, 0.22f, 4, 7, moss, 1.0f, 0.0f, 0.14f, 1171u);
        mb.addBox({1.76f, 2.18f, 3.84f}, {0.05f, 0.05f, 0.18f}, oakD, 12.0f);
        mb.addBox({1.76f, 1.96f, 3.92f}, {0.11f, 0.14f, 0.11f}, glow, 15.0f);
        mb.addBox({1.76f, 2.09f, 3.92f}, {0.14f, 0.04f, 0.14f}, oakD, 12.0f);
        lib.meshes[MESH_FOREST_COTTAGE_A] = mb.finalize(arena);
    }

    // MESH_FOREST_COTTAGE_B (152): Mossy cobble-stone forest cottage w/ steep curved moss roof, gnarled tree & stone-arch steps (bild_2.png!)
    {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 22000, 68000);
        const Vec3 stoneD{0.34f, 0.37f, 0.38f};
        const Vec3 stoneM{0.48f, 0.50f, 0.48f};
        const Vec3 woodD{0.28f, 0.19f, 0.12f};
        const Vec3 woodM{0.40f, 0.27f, 0.15f};
        const Vec3 mossD{0.16f, 0.34f, 0.12f};
        const Vec3 mossL{0.25f, 0.48f, 0.16f};
        const Vec3 bark{0.26f, 0.21f, 0.15f};
        const Vec3 glow{1.0f, 0.76f, 0.36f};

        // Deep sunken cobblestone masonry core (-0.65..3.95) wrapped in protruding cleaved fieldstone blocks
        mb.addBox({0.0f, 1.65f, 0.0f}, {2.65f, 2.30f, 2.35f}, stoneD, 2.0f);
        for (int i = 0; i < 10; ++i) {
            float sx = -2.45f + (i % 5) * 1.22f;
            float sy = 0.75f + (i / 5) * 1.45f;
            mb.addCragRock({sx, sy,  2.35f}, 0.54f, 0.48f, 0.30f, (i & 1) ? stoneM : stoneD, 1201u + i * 7u, 0.0f, 2.0f, 6, 8);
            mb.addCragRock({sx, sy, -2.35f}, 0.54f, 0.48f, 0.30f, (i & 1) ? stoneD : stoneM, 1237u + i * 7u, 0.0f, 2.0f, 6, 8);
        }
        // High gable stone triangles
        mb.addOrientedBox({0.0f, 4.15f,  2.22f}, {1.62f, 1.62f, 0.24f}, normalize({0.707f, 0.707f, 0.0f}), normalize({-0.707f, 0.707f, 0.0f}), {0, 0, 1}, stoneM, 2.0f);
        mb.addOrientedBox({0.0f, 4.15f, -2.22f}, {1.62f, 1.62f, 0.24f}, normalize({0.707f, 0.707f, 0.0f}), normalize({-0.707f, 0.707f, 0.0f}), {0, 0, 1}, stoneM, 2.0f);

        // Recessed warm arched wooden door framed by rough granite voussoirs
        mb.addBox({0.58f, 1.15f, 2.40f}, {0.58f, 1.12f, 0.14f}, woodM, 12.0f);
        for (int a = 0; a < 7; ++a) {
            float ang = static_cast<float>(a) / 6.0f * PI;
            mb.addCragRock({0.58f + m_cosf(ang) * 0.78f, 1.55f + m_sinf(ang) * 0.85f, 2.48f}, 0.26f, 0.26f, 0.22f, stoneM, 1277u + a * 5u, 0.0f, 2.0f, 6, 8);
        }
        // Softly glowing leaded mullioned lower, rear & upper gable windows (mat=15)
        mb.addBox({-1.15f, 1.58f, 2.42f}, {0.48f, 0.48f, 0.09f}, glow, 15.0f);
        mb.addBox({-1.15f, 1.58f, 2.48f}, {0.04f, 0.50f, 0.04f}, woodD, 12.0f);
        mb.addBox({-1.15f, 1.58f, 2.48f}, {0.50f, 0.04f, 0.04f}, woodD, 12.0f);
        mb.addBox({ 0.0f,  4.05f, 2.42f}, {0.36f, 0.46f, 0.09f}, glow, 15.0f);
        mb.addBox({ 0.0f,  4.05f, 2.48f}, {0.04f, 0.48f, 0.04f}, woodD, 12.0f);
        mb.addBox({ 0.0f,  1.65f,-2.42f}, {0.44f, 0.44f, 0.08f}, glow, 15.0f);
        // Lush base fern & shrub border hugging cobblestone walls
        mb.addSphere({-1.85f, 0.45f,  2.72f}, 0.92f, 0.48f, 0.56f, 5, 8, mossL, 1.0f, 0.0f, 0.14f, 1291u);
        mb.addSphere({-2.75f, 0.52f,  1.25f}, 0.58f, 0.52f, 0.96f, 5, 8, mossD, 1.0f, 0.0f, 0.14f, 1293u);
        mb.addSphere({-2.75f, 0.48f, -1.40f}, 0.56f, 0.46f, 0.92f, 5, 8, mossL, 1.0f, 0.0f, 0.14f, 1297u);

        // Steep sweeping saddle gable roof thickly carpeted in fairytale moss (mat=14)
        mb.addOrientedBox({-1.65f, 4.78f, 0.0f}, {2.45f, 0.30f, 3.00f}, normalize({0.58f, 0.81f, 0.0f}), normalize({-0.81f, 0.58f, 0.0f}), {0, 0, 1}, mossD, 14.0f);
        mb.addOrientedBox({ 1.65f, 4.78f, 0.0f}, {2.45f, 0.30f, 3.00f}, normalize({-0.58f, 0.81f, 0.0f}), normalize({-0.81f, -0.58f, 0.0f}), {0, 0, 1}, mossD, 14.0f);
        mb.addCapsule({0.0f, 6.42f, -3.08f}, {0.0f, 6.42f, 3.08f}, 0.28f, 0.28f, 8, 3, mossD, mossL, 14.0f);
        // Thick mossy roof carpet puffs draped along both slopes
        for (int i = 0; i < 6; ++i) {
            float z = -2.2f + i * 0.88f;
            mb.addSphere({-1.35f, 5.25f, z}, 0.92f, 0.34f, 0.78f, 5, 8, (i & 1) ? mossL : mossD, 14.0f, 0.0f, 0.18f, 1301u + i * 5u);
            mb.addSphere({ 1.35f, 5.25f, z}, 0.92f, 0.34f, 0.78f, 5, 8, (i & 1) ? mossD : mossL, 14.0f, 0.0f, 0.18f, 1327u + i * 5u);
        }

        // Massive gnarled woodland tree trunk with flaring mossy roots hugging the right side!
        mb.addCapsule({2.95f, -0.2f, 0.55f}, {3.15f, 4.8f, 0.35f}, 0.78f, 0.52f, 10, 4, bark, bark * 1.15f, 12.0f);
        mb.addCapsule({3.15f, 4.6f, 0.35f}, {3.85f, 7.6f, -0.15f}, 0.44f, 0.24f, 8, 3, bark, bark * 1.12f, 12.0f);
        mb.addCapsule({3.05f, 4.5f, 0.45f}, {2.15f, 7.2f, 0.85f}, 0.36f, 0.18f, 8, 3, bark, bark * 1.10f, 12.0f);
        mb.addCapsule({2.95f, 0.45f, 0.55f}, {2.05f, -0.1f, 1.85f}, 0.32f, 0.14f, 6, 3, bark, mossD, 12.0f);
        mb.addCapsule({3.05f, 0.55f, 0.55f}, {3.95f, -0.1f, 1.65f}, 0.34f, 0.16f, 6, 3, bark, mossD, 12.0f);
        // Painterly multi-puff crown with strictly outward smooth normals
        uint32_t fV = mb.verts.count, fI = mb.indices.count;
        mb.addSphere({3.25f, 7.80f,  0.25f}, 2.15f, 1.48f, 1.98f, 7, 10, mossL, 1.0f, 0.20f, 0.09f, 1361u);
        mb.addSphere({2.05f, 7.35f,  0.92f}, 1.38f, 1.05f, 1.32f, 6, 9,  mossD, 1.0f, 0.22f, 0.08f, 1367u);
        mb.addSphere({4.32f, 7.45f, -0.35f}, 1.32f, 1.02f, 1.28f, 6, 9,  mossL, 1.0f, 0.22f, 0.08f, 1371u);
        mb.addSphere({3.45f, 8.65f,  0.10f}, 1.25f, 0.88f, 1.18f, 6, 9,  mossL, 1.0f, 0.24f, 0.07f, 1379u);
        mb.computeSmoothNormals(fV, fI);

        // Little mossy stone-arch footbridge / stepping stones leading up to the arched door
        for (int s = 0; s < 5; ++s) {
            float sz = 2.85f + s * 0.72f;
            float sy = 0.08f + m_sinf(s / 4.0f * PI) * 0.24f;
            mb.addCragRock({0.58f, sy, sz}, 0.88f, 0.18f, 0.36f, (s & 1) ? stoneM : stoneD, 1373u + s * 7u, 0.55f, 2.0f, 6, 8);
        }
        mb.addSphere({-0.38f, 0.28f, 4.10f}, 0.48f, 0.22f, 0.75f, 5, 8, mossL, 14.0f, 0.0f, 0.18f, 1381u);
        mb.addSphere({ 1.54f, 0.28f, 4.10f}, 0.48f, 0.22f, 0.75f, 5, 8, mossD, 14.0f, 0.0f, 0.18f, 1399u);
        // Hanging eave moss/ivy & warm doorway lantern beside stone arch
        mb.addSphere({-2.72f, 3.05f,  2.38f}, 0.30f, 0.72f, 0.24f, 4, 7, mossL, 1.0f, 0.0f, 0.14f, 1409u);
        mb.addSphere({-2.70f, 3.00f, -2.38f}, 0.28f, 0.66f, 0.24f, 4, 7, mossD, 1.0f, 0.0f, 0.14f, 1423u);
        mb.addSphere({ 2.66f, 3.02f, -2.38f}, 0.28f, 0.64f, 0.24f, 4, 7, mossL, 1.0f, 0.0f, 0.14f, 1427u);
        mb.addBox({1.52f, 2.02f, 2.58f}, {0.06f, 0.06f, 0.18f}, woodD, 12.0f);
        mb.addBox({1.52f, 1.80f, 2.66f}, {0.11f, 0.14f, 0.11f}, glow, 15.0f);
        mb.addBox({1.52f, 1.93f, 2.66f}, {0.14f, 0.04f, 0.14f}, woodD, 12.0f);
        lib.meshes[MESH_FOREST_COTTAGE_B] = mb.finalize(arena);
    }

    // Valheim Forest Troll (MESH_VTROLL_BODY=153, MESH_VTROLL_ARM=154, MESH_VTROLL_LEG=155 — ~5.4m tall hunched silhouette!)
    {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 2800, 9000);
        const Vec3 skinD{0.22f, 0.42f, 0.56f};
        const Vec3 skinM{0.30f, 0.53f, 0.69f};
        const Vec3 loinC{0.32f, 0.24f, 0.16f};
        const Vec3 hairC{0.20f, 0.16f, 0.12f};

        const MeshBuilder::LoftRing body[9] = {
            {{0.0f, 1.52f, -0.08f}, 0.88f, 0.76f, 0.72f, loinC, loinC, 0.0f}, // hips / tattered loincloth
            {{0.0f, 2.02f,  0.04f}, 1.02f, 0.88f, 0.82f, loinC, loinC * 1.1f, 0.0f}, // sagging potbelly base
            {{0.0f, 2.68f,  0.14f}, 1.06f, 0.90f, 0.88f, skinD, skinM, 0.0f}, // barrel belly
            {{0.0f, 3.35f,  0.18f}, 1.18f, 0.90f, 0.86f, skinM, skinD, 0.0f}, // massive chest
            {{0.0f, 3.92f,  0.22f}, 1.24f, 0.84f, 0.80f, skinM, skinD, 0.0f}, // hunched Valheim shoulders
            {{0.0f, 4.38f,  0.34f}, 0.82f, 0.68f, 0.64f, skinD, skinM, 0.0f}, // thick slouched neck
            {{0.0f, 4.78f,  0.54f}, 0.68f, 0.62f, 0.60f, skinM, skinD, 0.0f}, // heavy jaw/head
            {{0.0f, 5.15f,  0.58f}, 0.62f, 0.54f, 0.52f, skinM, skinD, 0.0f}, // brow crown
            {{0.0f, 5.38f,  0.52f}, 0.36f, 0.30f, 0.30f, hairC, hairC, 0.0f}, // skull top
        };
        mb.addLoft(body, 9, 14, 6.0f, 0.14f, 0.12f, false);
        // Bulbous drooping Valheim troll nose, heavy brow ridge & dark eyes
        mb.addCapsule({0.0f, 4.92f, 1.02f}, {0.0f, 4.52f, 1.28f}, 0.16f, 0.24f, 8, 3, skinM, skinD, 6.0f);
        mb.addBox({0.0f, 5.06f, 1.04f}, {0.42f, 0.11f, 0.18f}, skinD, 6.0f);
        mb.addSphere({-0.22f, 4.94f, 1.08f}, 0.08f, 0.07f, 0.07f, 5, 8, {0.06f, 0.07f, 0.09f}, 6.0f);
        mb.addSphere({ 0.22f, 4.94f, 1.08f}, 0.08f, 0.07f, 0.07f, 5, 8, {0.06f, 0.07f, 0.09f}, 6.0f);
        // Shaggy hanging mane of dark moss-brown hair cascading over back & shoulders
        mb.addSphere({ 0.0f, 5.18f, 0.32f}, 0.72f, 0.44f, 0.72f, 6, 10, hairC, 6.0f, 0.0f, 0.18f, 1409u);
        mb.addSphere({-0.54f, 4.55f, 0.14f}, 0.42f, 0.72f, 0.44f, 5, 8, hairC, 6.0f, 0.0f, 0.18f, 1423u);
        mb.addSphere({ 0.54f, 4.55f, 0.14f}, 0.42f, 0.72f, 0.44f, 5, 8, hairC, 6.0f, 0.0f, 0.18f, 1427u);
        mb.addSphere({ 0.0f, 4.25f, -0.32f}, 0.68f, 0.85f, 0.46f, 5, 10, hairC * 1.1f, 6.0f, 0.0f, 0.18f, 1429u);
        // Tattered loincloth apron flaps + rope belt
        mb.addBox({0.0f, 1.72f, 0.84f}, {0.58f, 0.46f, 0.14f}, loinC, 6.0f);
        mb.addBox({0.0f, 1.74f,-0.80f}, {0.62f, 0.48f, 0.14f}, loinC, 6.0f);
        lib.meshes[MESH_VTROLL_BODY] = mb.finalize(arena);
    }
    {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 900, 2800);
        const Vec3 skinM{0.30f, 0.53f, 0.69f};
        const Vec3 skinD{0.22f, 0.42f, 0.56f};
        const Vec3 hairC{0.20f, 0.16f, 0.12f};
        mb.addCapsule({0.0f,  0.00f, 0.0f}, {0.0f, -1.05f, 0.08f}, 0.36f, 0.28f, 10, 4, skinM, skinD, 6.0f);
        mb.addCapsule({0.0f, -1.05f, 0.08f}, {0.0f, -2.05f, 0.18f}, 0.28f, 0.32f, 10, 4, skinD, skinM, 6.0f);
        mb.addSphere({0.0f, -2.20f, 0.22f}, 0.34f, 0.30f, 0.30f, 6, 8, skinD, 6.0f); // knobby fist
        mb.addSphere({0.0f, -1.35f, -0.10f}, 0.28f, 0.36f, 0.22f, 5, 8, hairC, 6.0f, 0.0f, 0.18f, 1433u); // forearm hair
        lib.meshes[MESH_VTROLL_ARM] = mb.finalize(arena);
    }
    {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 900, 2600);
        const Vec3 skinM{0.30f, 0.53f, 0.69f};
        const Vec3 skinD{0.22f, 0.42f, 0.56f};
        mb.addCapsule({0.0f,  0.00f, 0.0f}, {0.0f, -0.92f, 0.06f}, 0.44f, 0.36f, 10, 4, skinD, skinM, 6.0f);
        mb.addCapsule({0.0f, -0.92f, 0.06f}, {0.0f, -1.68f, -0.02f}, 0.34f, 0.36f, 10, 4, skinM, skinD, 6.0f);
        mb.addSphere({0.0f, -1.78f, 0.20f}, 0.36f, 0.20f, 0.50f, 5, 8, skinD, 6.0f); // broad foot
        lib.meshes[MESH_VTROLL_LEG] = mb.finalize(arena);
    }

    // Shared Heavy Columnar Dinosaur Pillar Leg (MESH_DINO_LEG = 158, pivot at hip {0,0,0})
    {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 750, 2200);
        const Vec3 col{0.58f, 0.54f, 0.44f};
        mb.addCapsule({0.0f, 0.0f, 0.0f}, {0.0f, -0.62f, 0.02f}, 0.30f, 0.22f, 10, 4, col * 0.92f, col, 6.0f);
        mb.addCapsule({0.0f, -0.62f, 0.02f}, {0.0f, -1.10f, 0.0f}, 0.22f, 0.24f, 10, 4, col, col * 0.88f, 6.0f);
        mb.addSphere({0.0f, -1.14f, 0.12f}, 0.26f, 0.14f, 0.32f, 5, 8, col * 0.82f, 6.0f);
        lib.meshes[MESH_DINO_LEG] = mb.finalize(arena);
    }

    // Jurassic Park Triceratops (BODY=156, HEAD=157)
    {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 1800, 5600);
        const Vec3 hideD{0.34f, 0.32f, 0.26f};
        const Vec3 hideL{0.52f, 0.46f, 0.36f};
        const MeshBuilder::LoftRing body[10] = {
            {{0.0f, 0.88f, -2.55f}, 0.10f, 0.10f, 0.09f, hideD, hideD, 0.0f},
            {{0.0f, 1.05f, -1.85f}, 0.34f, 0.32f, 0.28f, hideD, hideL, 0.0f},
            {{0.0f, 1.24f, -1.05f}, 0.64f, 0.62f, 0.54f, hideD, hideL, 0.0f},
            {{0.0f, 1.40f, -0.35f}, 0.84f, 0.78f, 0.68f, hideL, hideD, 0.0f},
            {{0.0f, 1.44f,  0.30f}, 0.88f, 0.78f, 0.72f, hideL, hideD, 0.0f},
            {{0.0f, 1.38f,  0.90f}, 0.80f, 0.72f, 0.66f, hideD, hideL, 0.0f},
            {{0.0f, 1.30f,  1.32f}, 0.62f, 0.56f, 0.52f, hideD, hideL, 0.0f},
            {{0.0f, 1.24f,  1.62f}, 0.48f, 0.46f, 0.44f, hideD, hideD, 0.0f},
            {{0.0f, 1.22f,  1.80f}, 0.40f, 0.40f, 0.38f, hideD, hideD, 0.0f},
            {{0.0f, 1.22f,  1.92f}, 0.34f, 0.34f, 0.32f, hideD, hideD, 0.0f},
        };
        mb.addLoft(body, 10, 12, 6.0f, 0.06f, 0.10f, false);
        lib.meshes[MESH_DINO_TRIC_BODY] = mb.finalize(arena);
    }
    {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 1400, 4200);
        const Vec3 hideD{0.34f, 0.32f, 0.26f};
        const Vec3 hideL{0.56f, 0.48f, 0.36f};
        const Vec3 hornC{0.92f, 0.86f, 0.72f};
        // Skull + parrot-like beak
        mb.addSphere({0.0f, 0.0f, 0.45f}, 0.46f, 0.42f, 0.62f, 6, 10, hideL, 6.0f);
        mb.addCapsule({0.0f, -0.06f, 0.88f}, {0.0f, -0.22f, 1.42f}, 0.32f, 0.18f, 8, 3, hideD, hideD, 6.0f);
        // Iconic broad flared Triceratops frill behind brow
        mb.addSphere({0.0f, 0.46f, 0.06f}, 1.02f, 0.86f, 0.22f, 6, 12, hideD, 6.0f, 0.0f, 0.10f, 1451u);
        // 2 long forward-curving ivory brow horns + 1 nose horn
        mb.addCapsule({-0.30f, 0.30f, 0.42f}, {-0.38f, 0.56f, 1.42f}, 0.11f, 0.025f, 8, 4, hornC * 0.88f, hornC, 6.0f);
        mb.addCapsule({ 0.30f, 0.30f, 0.42f}, { 0.38f, 0.56f, 1.42f}, 0.11f, 0.025f, 8, 4, hornC * 0.88f, hornC, 6.0f);
        mb.addCapsule({ 0.0f,  0.04f, 1.24f}, { 0.0f,  0.34f, 1.48f}, 0.08f, 0.022f, 6, 3, hornC * 0.88f, hornC, 6.0f);
        lib.meshes[MESH_DINO_TRIC_HEAD] = mb.finalize(arena);
    }

    // Jurassic Park Stegosaurus (BODY=159 — arched back, alternating diamond plates, 4 tail spikes!)
    {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 2600, 8400);
        const Vec3 hideD{0.34f, 0.38f, 0.24f};
        const Vec3 hideL{0.50f, 0.52f, 0.30f};
        const Vec3 plateC{0.78f, 0.36f, 0.18f};
        const Vec3 spikeC{0.92f, 0.86f, 0.72f};
        const MeshBuilder::LoftRing body[11] = {
            {{0.0f, 1.00f, -2.95f}, 0.10f, 0.10f, 0.09f, hideD, hideD, 0.0f},
            {{0.0f, 1.15f, -2.15f}, 0.28f, 0.26f, 0.24f, hideD, hideL, 0.0f},
            {{0.0f, 1.38f, -1.35f}, 0.52f, 0.50f, 0.44f, hideD, hideL, 0.0f},
            {{0.0f, 1.62f, -0.55f}, 0.74f, 0.76f, 0.62f, hideL, hideD, 0.0f},
            {{0.0f, 1.66f,  0.15f}, 0.76f, 0.78f, 0.64f, hideL, hideD, 0.0f},
            {{0.0f, 1.46f,  0.85f}, 0.62f, 0.60f, 0.52f, hideD, hideL, 0.0f},
            {{0.0f, 1.24f,  1.45f}, 0.42f, 0.40f, 0.36f, hideD, hideL, 0.0f},
            {{0.0f, 1.14f,  1.95f}, 0.26f, 0.24f, 0.22f, hideD, hideD, 0.0f},
            {{0.0f, 1.10f,  2.35f}, 0.20f, 0.20f, 0.18f, hideD, hideD, 0.0f},
            {{0.0f, 1.06f,  2.65f}, 0.16f, 0.16f, 0.14f, hideD, hideD, 0.0f},
            {{0.0f, 1.04f,  2.85f}, 0.10f, 0.10f, 0.10f, hideD, hideD, 0.0f},
        };
        mb.addLoft(body, 11, 12, 6.0f, 0.06f, 0.06f, false);
        // 10 alternating diamond-shaped terracotta-amber dorsal plates!
        for (int p = 0; p < 10; ++p) {
            float t = static_cast<float>(p) / 9.0f;
            float pz = -1.65f + t * 2.85f;
            float px = (p & 1) ? 0.16f : -0.16f;
            float ph = 0.26f + m_sinf(t * PI) * 0.40f;
            float py = 1.62f + m_sinf(t * PI) * 0.72f + ph * 0.55f;
            mb.addOrientedBox({px, py, pz}, {0.06f, ph, ph * 0.68f}, {1, 0, 0}, normalize({0, 0.78f, 0.62f}), normalize({0, -0.62f, 0.78f}), plateC, 6.0f);
        }
        // 4 ivory thagomizer tail spikes
        mb.addCapsule({-0.14f, 1.08f, -2.55f}, {-0.62f, 1.48f, -2.95f}, 0.07f, 0.018f, 6, 3, spikeC * 0.86f, spikeC, 6.0f);
        mb.addCapsule({ 0.14f, 1.08f, -2.55f}, { 0.62f, 1.48f, -2.95f}, 0.07f, 0.018f, 6, 3, spikeC * 0.86f, spikeC, 6.0f);
        mb.addCapsule({-0.12f, 1.02f, -2.85f}, {-0.52f, 1.32f, -3.28f}, 0.06f, 0.016f, 6, 3, spikeC * 0.86f, spikeC, 6.0f);
        mb.addCapsule({ 0.12f, 1.02f, -2.85f}, { 0.52f, 1.32f, -3.28f}, 0.06f, 0.016f, 6, 3, spikeC * 0.86f, spikeC, 6.0f);
        lib.meshes[MESH_DINO_STEGO_BODY] = mb.finalize(arena);
    }

    // Jurassic Park Brachiosaurus (BODY=160, NECK=161 — graceful ~5.8m total height, moderate & majestic!)
    {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 1800, 5600);
        const Vec3 hideD{0.44f, 0.41f, 0.36f};
        const Vec3 hideL{0.58f, 0.53f, 0.45f};
        const MeshBuilder::LoftRing body[9] = {
            {{0.0f, 1.15f, -3.45f}, 0.10f, 0.10f, 0.09f, hideD, hideD, 0.0f},
            {{0.0f, 1.38f, -2.45f}, 0.34f, 0.32f, 0.28f, hideD, hideL, 0.0f},
            {{0.0f, 1.72f, -1.40f}, 0.62f, 0.60f, 0.52f, hideD, hideL, 0.0f},
            {{0.0f, 1.98f, -0.55f}, 0.82f, 0.78f, 0.68f, hideL, hideD, 0.0f},
            {{0.0f, 2.18f,  0.25f}, 0.90f, 0.84f, 0.76f, hideL, hideD, 0.0f},
            {{0.0f, 2.38f,  0.95f}, 0.86f, 0.80f, 0.74f, hideL, hideD, 0.0f},
            {{0.0f, 2.50f,  1.45f}, 0.68f, 0.66f, 0.60f, hideD, hideL, 0.0f},
            {{0.0f, 2.55f,  1.72f}, 0.50f, 0.50f, 0.46f, hideD, hideD, 0.0f},
            {{0.0f, 2.58f,  1.88f}, 0.38f, 0.38f, 0.36f, hideD, hideD, 0.0f},
        };
        mb.addLoft(body, 9, 12, 6.0f, 0.08f, 0.10f, false);
        lib.meshes[MESH_DINO_BRACH_BODY] = mb.finalize(arena);
    }
    {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 1500, 4600);
        const Vec3 hideD{0.44f, 0.41f, 0.36f};
        const Vec3 hideL{0.58f, 0.53f, 0.45f};
        // Pivot at shoulder {0,0,0} (~2.5m off ground), reaching y=+3.30m -> total head ~5.8m!
        const MeshBuilder::LoftRing neck[7] = {
            {{0.0f, 0.00f, 0.00f}, 0.42f, 0.42f, 0.40f, hideD, hideL, 0.0f},
            {{0.0f, 0.65f, 0.38f}, 0.36f, 0.36f, 0.34f, hideD, hideL, 0.0f},
            {{0.0f, 1.38f, 0.68f}, 0.31f, 0.31f, 0.29f, hideL, hideD, 0.0f},
            {{0.0f, 2.15f, 0.88f}, 0.27f, 0.27f, 0.25f, hideL, hideD, 0.0f},
            {{0.0f, 2.82f, 1.05f}, 0.24f, 0.24f, 0.22f, hideL, hideD, 0.0f},
            {{0.0f, 3.16f, 1.24f}, 0.23f, 0.25f, 0.22f, hideL, hideD, 0.0f},
            {{0.0f, 3.12f, 1.54f}, 0.19f, 0.18f, 0.16f, hideD, hideD, 0.0f},
        };
        mb.addLoft(neck, 7, 10, 6.0f, 0.10f, 0.08f, false);
        mb.addSphere({0.0f, 3.30f, 1.36f}, 0.20f, 0.22f, 0.24f, 5, 8, hideL, 6.0f); // domed nasal crest
        lib.meshes[MESH_DINO_BRACH_NECK] = mb.finalize(arena);
    }

    // Jurassic Park Parasaurolophus (BODY=162, LEG=163 — agile crested duck-billed herbivore!)
    {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 2000, 6200);
        const Vec3 hideD{0.46f, 0.44f, 0.24f};
        const Vec3 hideL{0.66f, 0.56f, 0.30f};
        const Vec3 crestC{0.72f, 0.28f, 0.16f};
        const MeshBuilder::LoftRing body[10] = {
            {{0.0f, 1.28f, -2.85f}, 0.08f, 0.08f, 0.07f, hideD, hideD, 0.0f},
            {{0.0f, 1.34f, -1.95f}, 0.24f, 0.22f, 0.20f, hideD, hideL, 0.0f},
            {{0.0f, 1.40f, -1.05f}, 0.42f, 0.40f, 0.36f, hideD, hideL, 0.0f},
            {{0.0f, 1.46f, -0.25f}, 0.56f, 0.52f, 0.48f, hideL, hideD, 0.0f},
            {{0.0f, 1.54f,  0.45f}, 0.52f, 0.48f, 0.44f, hideL, hideD, 0.0f},
            {{0.0f, 1.72f,  0.98f}, 0.34f, 0.32f, 0.30f, hideD, hideL, 0.0f},
            {{0.0f, 2.02f,  1.34f}, 0.24f, 0.23f, 0.22f, hideD, hideL, 0.0f},
            {{0.0f, 2.24f,  1.58f}, 0.22f, 0.22f, 0.20f, hideL, hideD, 0.0f},
            {{0.0f, 2.18f,  1.88f}, 0.18f, 0.16f, 0.15f, hideL, hideD, 0.0f},
            {{0.0f, 2.10f,  2.14f}, 0.14f, 0.10f, 0.10f, hideD, hideD, 0.0f},
        };
        mb.addLoft(body, 10, 12, 6.0f, 0.06f, 0.06f, false);
        // Unmistakable long backward-sweeping hollow crest
        mb.addCapsule({0.0f, 2.28f, 1.66f}, {0.0f, 2.74f, 0.62f}, 0.12f, 0.048f, 8, 4, crestC, crestC * 0.85f, 6.0f);
        // Small tucked forelimbs
        mb.addCapsule({-0.36f, 1.38f, 0.62f}, {-0.38f, 0.96f, 0.94f}, 0.11f, 0.07f, 6, 3, hideD, hideL, 6.0f);
        mb.addCapsule({ 0.36f, 1.38f, 0.62f}, { 0.38f, 0.96f, 0.94f}, 0.11f, 0.07f, 6, 3, hideD, hideL, 6.0f);
        lib.meshes[MESH_DINO_PARA_BODY] = mb.finalize(arena);
    }
    {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 800, 2400);
        const Vec3 hideD{0.46f, 0.44f, 0.24f};
        const Vec3 hideL{0.66f, 0.56f, 0.30f};
        mb.addCapsule({0.0f,  0.00f,  0.00f}, {0.0f, -0.68f,  0.18f}, 0.26f, 0.17f, 8, 4, hideD, hideL, 6.0f);
        mb.addCapsule({0.0f, -0.68f,  0.18f}, {0.0f, -1.28f, -0.06f}, 0.16f, 0.12f, 8, 4, hideL, hideD, 6.0f);
        mb.addSphere({0.0f, -1.32f, 0.16f}, 0.18f, 0.10f, 0.26f, 5, 8, hideD, 6.0f);
        lib.meshes[MESH_DINO_PARA_LEG] = mb.finalize(arena);
    }
}

static void buildShorePropMeshes(MeshLibrary& lib, Arena& arena, Arena& scratch) {
    // MESH_SHORE_FERN (164): lush riverside fern cluster — mossy crown + 12 arched 2-segment fronds (mat=1.0f)
    {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 1600, 4800);
        const Vec3 crownCol{0.16f, 0.30f, 0.11f};
        const Vec3 frondBase{0.18f, 0.40f, 0.13f};
        const Vec3 frondMid{0.28f, 0.56f, 0.17f};
        const Vec3 frondTip{0.38f, 0.64f, 0.20f};
        // Solid mossy crown at ground contact
        mb.addSphere({0.0f, 0.08f, 0.0f}, 0.18f, 0.11f, 0.18f, 5, 8, crownCol, 1.0f, 0.02f, 0.62f);

        static const float kFrondTierLen[12] = {0.92f, 0.84f, 0.96f, 0.78f, 0.88f, 0.74f, 0.62f, 0.56f, 0.66f, 0.54f, 0.60f, 0.50f};
        static const float kFrondTierH[12]   = {0.52f, 0.46f, 0.56f, 0.42f, 0.50f, 0.44f, 0.72f, 0.66f, 0.74f, 0.64f, 0.70f, 0.62f};
        static const float kFrondTierW[12]   = {0.17f, 0.16f, 0.18f, 0.15f, 0.16f, 0.15f, 0.13f, 0.12f, 0.13f, 0.12f, 0.13f, 0.12f};
        static const float kFrondAngOff[12]  = {0.00f, 1.02f, 2.12f, 3.16f, 4.18f, 5.26f, 0.48f, 1.56f, 2.64f, 3.66f, 4.72f, 5.74f};

        auto emitTriFace = [&](const Vec3& a, const Vec3& b, const Vec3& c,
                               const Vec3& ca, const Vec3& cb, const Vec3& cc,
                               float wa, float wb, float wc,
                               float aoa, float aob, float aoc) {
            Vec3 fn = normalize(cross(b - a, c - a));
            uint32_t ia = mb.addV(a, fn, ca, 1.0f, wa, aoa);
            uint32_t ib = mb.addV(b, fn, cb, 1.0f, wb, aob);
            uint32_t ic = mb.addV(c, fn, cc, 1.0f, wc, aoc);
            mb.addTri(ia, ib, ic);
        };

        auto emitQuadFace = [&](const Vec3& a, const Vec3& b, const Vec3& c, const Vec3& d,
                                const Vec3& col, float w0, float w1, float ao) {
            emitTriFace(a, b, c, col, col, col, w0, w1, w1, ao, ao, ao);
            emitTriFace(a, c, d, col, col, col, w0, w1, w0, ao, ao, ao);
        };

        for (int f = 0; f < 12; ++f) {
            float ang = kFrondAngOff[f];
            float sa, ca; m_sincosf(ang, sa, ca);
            float len = kFrondTierLen[f];
            float h = kFrondTierH[f];
            float w = kFrondTierW[f];
            Vec3 fwd{ca, 0.0f, sa};
            Vec3 side{-sa, 0.0f, ca};

            Vec3 p0 = fwd * 0.08f + Vec3{0.0f, 0.06f, 0.0f};
            Vec3 p1 = fwd * (len * 0.52f) + Vec3{0.0f, h, 0.0f};
            Vec3 p2 = fwd * len + Vec3{0.0f, h * 0.54f, 0.0f};

            Vec3 nUp = normalize(Vec3{0.0f, 1.0f, 0.0f} - fwd * 0.25f);
            Vec3 nTip = normalize(Vec3{0.0f, 0.85f, 0.0f} + fwd * 0.45f);
            // Ensure (b0l, b0r, b1r) has positive dot with nUp (flip side if needed)
            Vec3 b0l = p0 - side * (w * 0.42f);
            Vec3 b0r = p0 + side * (w * 0.42f);
            Vec3 b1l = p1 - side * w;
            Vec3 b1r = p1 + side * w;
            Vec3 b2  = p2;
            if (dot(cross(b0r - b0l, b1r - b0l), nUp) < 0.0f) {
                Vec3 tmp0 = b0l; b0l = b0r; b0r = tmp0;
                Vec3 tmp1 = b1l; b1l = b1r; b1r = tmp1;
            }
            float thick = 0.022f;
            Vec3 u0l = b0l - nUp * thick;
            Vec3 u0r = b0r - nUp * thick;
            Vec3 u1l = b1l - nUp * thick;
            Vec3 u1r = b1r - nUp * thick;
            Vec3 u2  = b2  - nTip * thick;

            // Closed outward-wound top surface
            emitTriFace(b0l, b0r, b1r, frondBase, frondBase, frondMid, 0.05f, 0.05f, 0.48f, 0.72f, 0.72f, 0.94f);
            emitTriFace(b0l, b1r, b1l, frondBase, frondMid,  frondMid, 0.05f, 0.48f, 0.48f, 0.72f, 0.94f, 0.94f);
            emitTriFace(b1l, b1r, b2,  frondMid,  frondMid,  frondTip, 0.48f, 0.48f, 0.85f, 0.94f, 0.94f, 1.00f);

            // Closed outward-wound bottom surface
            Vec3 baseUnder = frondBase * 0.72f;
            Vec3 midUnder  = frondMid * 0.74f;
            Vec3 tipUnder  = frondTip * 0.78f;
            emitTriFace(u0r, u0l, u1r, baseUnder, baseUnder, midUnder, 0.05f, 0.05f, 0.48f, 0.58f, 0.58f, 0.78f);
            emitTriFace(u0l, u1l, u1r, baseUnder, midUnder,  midUnder, 0.05f, 0.48f, 0.48f, 0.58f, 0.78f, 0.78f);
            emitTriFace(u1r, u1l, u2,  midUnder,  midUnder,  tipUnder, 0.48f, 0.48f, 0.85f, 0.78f, 0.78f, 0.84f);

            // Closed perimeter seam quads (CCW when viewed from outside)
            emitQuadFace(u0l, u0r, b0r, b0l, crownCol, 0.05f, 0.05f, 0.62f);
            emitQuadFace(u0r, u1r, b1r, b0r, frondBase, 0.05f, 0.48f, 0.76f);
            emitQuadFace(u1r, u2,  b2,  b1r, frondMid,  0.48f, 0.85f, 0.86f);
            emitQuadFace(u2,  u1l, b1l, b2,  frondMid,  0.85f, 0.48f, 0.86f);
            emitQuadFace(u1l, u0l, b0l, b1l, frondBase, 0.48f, 0.05f, 0.76f);
        }
        lib.meshes[MESH_SHORE_FERN] = mb.finalize(arena);
    }

    // MESH_RIVER_PEBBLE (165): 4 smooth rounded river stones (mat=2.0f) + 2 mossy cushions (mat=1.0f)
    {
        scratch.reset();
        MeshBuilder mb;
        mb.init(scratch, 1200, 3600);
        const Vec3 stoneA{0.34f, 0.35f, 0.36f};
        const Vec3 stoneB{0.42f, 0.40f, 0.38f};
        const Vec3 stoneC{0.28f, 0.31f, 0.33f};
        const Vec3 mossA{0.21f, 0.36f, 0.14f};
        const Vec3 mossB{0.26f, 0.41f, 0.16f};

        mb.addSphere({ 0.00f, 0.24f,  0.00f}, 0.58f, 0.36f, 0.48f, 7, 10, stoneA, 2.0f, 0.0f, 0.88f);
        mb.addSphere({ 0.42f, 0.17f,  0.22f}, 0.36f, 0.24f, 0.32f, 6,  9, stoneB, 2.0f, 0.0f, 0.84f);
        mb.addSphere({-0.36f, 0.15f, -0.24f}, 0.34f, 0.22f, 0.30f, 6,  9, stoneC, 2.0f, 0.0f, 0.80f);
        mb.addSphere({ 0.06f, 0.12f, -0.34f}, 0.28f, 0.17f, 0.26f, 5,  8, stoneB, 2.0f, 0.0f, 0.82f);

        mb.addSphere({-0.14f, 0.46f,  0.08f}, 0.30f, 0.11f, 0.24f, 5,  8, mossA, 1.0f, 0.0f, 0.94f);
        mb.addSphere({ 0.26f, 0.30f,  0.14f}, 0.20f, 0.08f, 0.18f, 5,  8, mossB, 1.0f, 0.0f, 0.90f);

        lib.meshes[MESH_RIVER_PEBBLE] = mb.finalize(arena);
    }
}

void buildAllMeshes(MeshLibrary& lib, Arena& arena, const WorldData* world) {
    g_meshOverflowCount = 0;
    uint8_t* scratchBuf = arena.alloc<uint8_t>(2 * 1024 * 1024, 16);
    Arena scratch;
    scratch.init(scratchBuf, 2 * 1024 * 1024);

    for (int cz = 0; cz < CHUNK_GRID; ++cz) {
        for (int cx = 0; cx < CHUNK_GRID; ++cx) {
            buildTerrainChunk(lib, arena, scratch, cx, cz, world);
        }
    }
    buildWaterMeshes(lib, arena, scratch);
    buildRockMeshes(lib, arena, scratch);
    buildTreeMeshes(lib, arena, scratch);
    buildBuildingsAndProps(lib, arena, scratch);
    buildChestsAndKnight(lib, arena, scratch);
    buildAnimalsAndNpcs(lib, arena, scratch);
    buildGrassAndQuad(lib, arena, scratch);
    buildFishingAndSeaweedMeshes(lib, arena, scratch);
    buildForestCottagesAndCreatures(lib, arena, scratch);
    buildShorePropMeshes(lib, arena, scratch);
    fillWaterAndUpdraftVerts(lib, getActiveRealm());
    lib.overflowCount = g_meshOverflowCount;
}

void rebuildRealmTerrainAndWater(MeshLibrary& lib, uint32_t realm, const WorldData* world) {
    for (int cz = 0; cz < CHUNK_GRID; ++cz) {
        for (int cx = 0; cx < CHUNK_GRID; ++cx) {
            fillTerrainChunkVerts(lib.meshes[MESH_TERRAIN_START + cz * CHUNK_GRID + cx], cx, cz, realm, world);
        }
    }
    fillWaterAndUpdraftVerts(lib, realm);
}

bool sampleTerrainChunkFast(const MeshLibrary& lib, float x, float z, float& outY, float& outNy) {
    constexpr int N = 56;
    constexpr int STRIDE = N + 1;
    float fx = (x + WORLD_HALF) / CHUNK_SIZE;
    float fz = (z + WORLD_HALF) / CHUNK_SIZE;
    if (fx < 0.0f || fz < 0.0f || fx >= static_cast<float>(CHUNK_GRID) || fz >= static_cast<float>(CHUNK_GRID)) return false;
    int cx = static_cast<int>(fx);
    int cz = static_cast<int>(fz);
    const MeshData& m = lib.meshes[MESH_TERRAIN_START + cz * CHUNK_GRID + cx];
    if (!m.verts || m.vertCount != static_cast<uint32_t>(STRIDE * STRIDE)) return false;
    float u = (fx - static_cast<float>(cx)) * static_cast<float>(N);
    float v = (fz - static_cast<float>(cz)) * static_cast<float>(N);
    int ix = m_clampi(static_cast<int>(u), 0, N - 1);
    int iz = m_clampi(static_cast<int>(v), 0, N - 1);
    float tx = u - static_cast<float>(ix);
    float tz = v - static_cast<float>(iz);
    const Vertex& v00 = m.verts[iz * STRIDE + ix];
    const Vertex& v10 = m.verts[iz * STRIDE + ix + 1];
    const Vertex& v01 = m.verts[(iz + 1) * STRIDE + ix];
    const Vertex& v11 = m.verts[(iz + 1) * STRIDE + ix + 1];
    float y0 = m_lerp(v00.py, v10.py, tx);
    float y1 = m_lerp(v01.py, v11.py, tx);
    outY = m_lerp(y0, y1, tz);
    float n0 = m_lerp(v00.ny, v10.ny, tx);
    float n1 = m_lerp(v01.ny, v11.ny, tx);
    outNy = m_lerp(n0, n1, tz);
    return true;
}

} // namespace ra
