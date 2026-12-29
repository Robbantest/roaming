#include "renderer.hpp"

namespace ra {

void Renderer::init(Arena& arena) {
    instances = arena.alloc<InstanceData>(MAX_INSTANCE_DATA, 16);
    grass = arena.alloc<GrassInstance>(MAX_GRASS_INSTANCES, 16);
    particleOut = arena.alloc<ParticleInstance>(MAX_PARTICLES, 16);
    activeParticles = arena.alloc<ActiveParticle>(MAX_PARTICLES, 16);
    pending = arena.alloc<PendingInstance>(MAX_INSTANCE_DATA, 16);
    instanceCount = 0;
    grassCount = 0;
    particleOutCount = 0;
    activeParticleCount = 0;
    pendingCount = 0;
    terrainDrawCount = 0;
    batchCount = 0;
    fovRad = 60.0f * DEG2RAD;
    aspect = 16.0f / 9.0f;
    time = 0.0f;
    quality = 1.0f;
    wakeFade = 1.0f;
    particleRng.seed(90210u);
    sunDir = normalize({-0.72f, 0.44f, -0.53f});
}

void Renderer::beginFrame(const Vec3& camPos_, const Vec3& camTarget_, const Vec3& playerPos_, float aspect_, float time_, float quality_, float wakeFade_) {
    camPos = camPos_;
    camTarget = camTarget_;
    aspect = aspect_ > 0.1f ? aspect_ : 16.0f / 9.0f;
    time = time_;
    quality = quality_;
    wakeFade = wakeFade_;

    Vec3 fwd = normalize(camTarget - camPos);
    camRight = normalize(cross(fwd, {0, 1, 0}));
    camUp = normalize(cross(camRight, fwd));

    Mat4 view = Mat4::lookAt(camPos, camTarget, {0, 1, 0});
    Mat4 proj = Mat4::perspective(fovRad, aspect, 0.25f, 760.0f);
    viewProj = proj * view;
    invertMat4(viewProj, invViewProj);
    frustum.extract(viewProj);

    // Directional shadow frustum centered ahead of player/camera for crisp nearby shadows
    Vec3 focus = playerPos_ + fwd * 8.0f;
    Vec3 snapFocus{
        m_floorf(focus.x / 2.0f) * 2.0f,
        m_floorf(focus.y / 2.0f) * 2.0f,
        m_floorf(focus.z / 2.0f) * 2.0f
    };
    Vec3 lightEye = snapFocus + sunDir * 110.0f;
    Mat4 lightView = Mat4::lookAt(lightEye, snapFocus, {0, 1, 0});
    float shSize = quality < 0.5f ? 52.0f : 68.0f;
    Mat4 lightProj = Mat4::ortho(-shSize, shSize, -shSize, shSize, 10.0f, 240.0f);
    lightViewProj = lightProj * lightView;

    memcpy(uniforms.viewProj, viewProj.m, sizeof(uniforms.viewProj));
    memcpy(uniforms.invViewProj, invViewProj.m, sizeof(uniforms.invViewProj));
    memcpy(uniforms.lightViewProj, lightViewProj.m, sizeof(uniforms.lightViewProj));
    uniforms.camPos[0] = camPos.x; uniforms.camPos[1] = camPos.y; uniforms.camPos[2] = camPos.z; uniforms.camPos[3] = 1.0f;
    uniforms.camRight[0] = camRight.x; uniforms.camRight[1] = camRight.y; uniforms.camRight[2] = camRight.z; uniforms.camRight[3] = 0.0f;
    uniforms.camUp[0] = camUp.x; uniforms.camUp[1] = camUp.y; uniforms.camUp[2] = camUp.z; uniforms.camUp[3] = 0.0f;
    uniforms.sunDir[0] = sunDir.x; uniforms.sunDir[1] = sunDir.y; uniforms.sunDir[2] = sunDir.z; uniforms.sunDir[3] = 0.0f;
    uniforms.playerPos[0] = playerPos_.x; uniforms.playerPos[1] = playerPos_.y; uniforms.playerPos[2] = playerPos_.z; uniforms.playerPos[3] = 1.0f;
    uniforms.time = time;
    uniforms.aspect = aspect;
    uniforms.quality = quality;
    uniforms.wakeFade = wakeFade;

    pendingCount = 0;
    instanceCount = 0;
    batchCount = 0;
    terrainDrawCount = 0;
    grassCount = 0;
}

void Renderer::submitInstance(uint16_t meshId, const Mat4& model, const Vec3& tint, float shimmer, bool castShadow) {
    if (meshId >= MESH_COUNT || pendingCount >= MAX_INSTANCE_DATA) return;
    // Distance culling for small props/vegetation beyond horizon
    Vec3 p{model.m[12], model.m[13], model.m[14]};
    float d2 = (p - camPos).lenSq();
    if (meshId == MESH_FROG || meshId == MESH_BUTTERFLY_BODY || meshId == MESH_BUTTERFLY_WING_L || meshId == MESH_BUTTERFLY_WING_R) {
        if (d2 > 95.0f * 95.0f) return;
    } else if (meshId == MESH_TREE_PINE || meshId == MESH_TREE_OAK || meshId == MESH_STUMP) {
        if (d2 > 380.0f * 380.0f) return;
    }
    PendingInstance& pi = pending[pendingCount++];
    pi.meshId = meshId;
    pi.castShadow = castShadow ? 1 : 0;
    memcpy(pi.data.model, model.m, sizeof(pi.data.model));
    pi.data.tint[0] = tint.x;
    pi.data.tint[1] = tint.y;
    pi.data.tint[2] = tint.z;
    pi.data.tint[3] = shimmer;
}

void Renderer::cullTerrain(const MeshLibrary& lib) {
    terrainDrawCount = 0;
    for (uint32_t i = 0; i < CHUNK_GRID * CHUNK_GRID; ++i) {
        const MeshData& m = lib.meshes[MESH_TERRAIN_START + i];
        if (frustum.testSphere(m.boundCenter, m.boundRadius + 4.0f)) {
            terrainDraws[terrainDrawCount++] = MESH_TERRAIN_START + i;
        }
    }
}

void Renderer::finalizeBatches() {
    // Counting sort by meshId into contiguous GPU instance buffer (O(N), zero alloc!)
    uint32_t counts[MESH_COUNT]{};
    uint8_t shadows[MESH_COUNT]{};
    for (uint32_t i = 0; i < pendingCount; ++i) {
        uint16_t id = pending[i].meshId;
        counts[id]++;
        shadows[id] |= pending[i].castShadow;
    }

    uint32_t starts[MESH_COUNT]{};
    uint32_t cursor = 0;
    batchCount = 0;
    for (uint32_t id = 0; id < MESH_COUNT; ++id) {
        if (counts[id] == 0) continue;
        starts[id] = cursor;
        batches[batchCount++] = {id, cursor, counts[id], shadows[id]};
        cursor += counts[id];
    }

    uint32_t writePos[MESH_COUNT];
    memcpy(writePos, starts, sizeof(starts));
    for (uint32_t i = 0; i < pendingCount; ++i) {
        uint16_t id = pending[i].meshId;
        instances[writePos[id]++] = pending[i].data;
    }
    instanceCount = cursor;
}

void Renderer::streamGrass(const WorldData& world, const Vec3& focusPos) {
    grassCount = 0;
    float innerR = (quality < 0.5f) ? 20.0f : (quality < 1.5f ? 28.0f : 34.0f);
    float innerSp = (quality < 0.5f) ? 0.65f : (quality < 1.5f ? 0.52f : 0.44f);
    float outerR = (quality < 0.5f) ? 48.0f : (quality < 1.5f ? 64.0f : 78.0f);
    float outerSp = (quality < 0.5f) ? 1.45f : (quality < 1.5f ? 1.12f : 0.96f);
    uint32_t cap = (quality < 0.5f) ? 7500u : (quality < 1.5f ? 19500u : MAX_GRASS_INSTANCES);

    Vec2 camFwd2{camTarget.x - camPos.x, camTarget.z - camPos.z};
    float fl = camFwd2.len();
    if (fl > 1e-4f) { camFwd2.x /= fl; camFwd2.y /= fl; }
    else { camFwd2 = {0.0f, -1.0f}; }

    auto emitRing = [&](float minRad, float maxRad, float spacing, float scaleMul, float backCutoff) {
        int minX = static_cast<int>(m_floorf((focusPos.x - maxRad) / spacing));
        int maxX = static_cast<int>(m_ceilf((focusPos.x + maxRad) / spacing));
        int minZ = static_cast<int>(m_floorf((focusPos.z - maxRad) / spacing));
        int maxZ = static_cast<int>(m_ceilf((focusPos.z + maxRad) / spacing));
        float minR2 = minRad * minRad;
        float maxR2 = maxRad * maxRad;

        for (int gz = minZ; gz <= maxZ && grassCount < cap; ++gz) {
            for (int gx = minX; gx <= maxX && grassCount < cap; ++gx) {
                uint32_t h = hash2(gx + (minRad > 1.0f ? 4099 : 0), gz);
                float jx = (static_cast<float>(h & 0xFFu) / 255.0f - 0.5f) * spacing * 0.96f;
                float jz = (static_cast<float>((h >> 8) & 0xFFu) / 255.0f - 0.5f) * spacing * 0.96f;
                float wx = gx * spacing + jx;
                float wz = gz * spacing + jz;

                float dx = wx - focusPos.x;
                float dz = wz - focusPos.z;
                float d2 = dx * dx + dz * dz;
                if (d2 < minR2 || d2 > maxR2) continue;

                // Keep camera rear light so forward view gets maximum lush density!
                if (d2 > 10.0f * 10.0f) {
                    float dp = (dx * camFwd2.x + dz * camFwd2.y) / m_sqrtf(d2);
                    if (dp < backCutoff) continue;
                }

                if (!isGrassAllowed(wx, wz)) continue;
                float wy = terrainHeight(wx, wz) - 0.04f;
                float cut = getCutFactor(world, wx, wz);

                float density = static_cast<float>((h >> 16) & 0xFFu) / 255.0f;
                float yaw = static_cast<float>((h >> 20) & 0x3FFu) * (TWO_PI / 1024.0f);
                float dist = m_sqrtf(d2);
                float distFade = (minRad > 1.0f) ? (1.0f - m_smoothstep(maxRad * 0.68f, maxRad, dist)) : 1.0f;
                float scale = (0.86f + density * 0.44f) * scaleMul * m_maxf(0.32f, distFade);

                // Delicate scattered wildflowers (~12% of tufts!)
                float flower = 0.0f;
                float fr = static_cast<float>((h >> 4) & 0xFFu) / 255.0f;
                if (fr > 0.88f) flower = 1.0f + static_cast<float>((h >> 12) & 3u);

                grass[grassCount++] = {wx, wy, wz, yaw, scale, flower, cut, density};
            }
        }
    };

    // Ring 1: Unbroken dense Gladiator grass carpet around the knight
    emitRing(0.0f, innerR, innerSp, 1.04f, -0.30f);
    // Ring 2: Broader rolling hillside fill blending into the valley
    emitRing(innerR, outerR, outerSp, 1.38f, 0.02f);
}

void Renderer::spawnParticle(const Vec3& pos, const Vec3& vel, float size, float life, const Vec3& col, float alpha, float gravity, float growRate) {
    if (activeParticleCount >= MAX_PARTICLES) return;
    activeParticles[activeParticleCount++] = {pos, vel, size, growRate, life, life, col.x, col.y, col.z, alpha, gravity};
}

void Renderer::updateParticles(float dt, const WorldData& world) {
    // Update existing particles
    for (uint32_t i = 0; i < activeParticleCount; ) {
        ActiveParticle& p = activeParticles[i];
        p.life -= dt;
        if (p.life <= 0.0f) {
            activeParticles[i] = activeParticles[--activeParticleCount];
            continue;
        }
        p.vel.y -= p.gravity * dt;
        p.pos += p.vel * dt;
        p.size = m_maxf(0.05f, p.size + p.growRate * dt);
        ++i;
    }

    // Gentle ambient valley mist, cottage chimney smoke, and waterfall spray
    Rng& pRng = particleRng;
    if (pRng.next01() < dt * 8.0f && activeParticleCount < MAX_PARTICLES - 200) {
        // Chimney smoke from cottages
        for (uint32_t b = 0; b < world.buildingCount; ++b) {
            const Building& bld = world.buildings[b];
            if (!bld.hasChimneySmoke) continue;
            if ((bld.pos - camPos).lenSq() > 160.0f * 160.0f) continue;
            if (pRng.next01() < 0.35f) {
                Vec3 sp = bld.pos + Vec3{m_cosf(bld.yaw) * 1.8f, 5.8f * bld.scale, -m_sinf(bld.yaw) * 1.8f};
                spawnParticle(sp, {pRng.range(0.3f, 0.8f), pRng.range(1.2f, 2.0f), pRng.range(-0.3f, 0.3f)},
                    pRng.range(0.9f, 1.4f), pRng.range(3.5f, 5.5f), {0.90f, 0.92f, 0.88f}, 0.28f, -0.05f, 0.65f);
            }
        }
    }

    // Soft pale green-gold & luminous white-cyan valley mist banks drifting around Twin Peaks & Ancient Tower!
    if (pRng.next01() < dt * 7.5f && activeParticleCount < MAX_PARTICLES - 180) {
        float ang = pRng.range(0.0f, TWO_PI);
        float dist = pRng.range(24.0f, 125.0f);
        float mx = camPos.x + m_cosf(ang) * dist;
        float mz = camPos.z + m_sinf(ang) * dist;
        float my = terrainHeight(mx, mz) + pRng.range(0.8f, 4.5f);
        spawnParticle({mx, my, mz}, {pRng.range(0.5f, 1.4f), pRng.range(-0.06f, 0.14f), pRng.range(-0.5f, 0.5f)},
            pRng.range(8.5f, 18.0f), pRng.range(6.0f, 10.5f), {0.82f, 0.94f, 0.96f}, 0.19f, 0.0f, 0.55f);
    }

    // Billowing cloud wisps hugging the western valley floor & Twin Peaks canyon (bild.png & bild_2.png!)
    if (pRng.next01() < dt * 6.0f && activeParticleCount < MAX_PARTICLES - 120) {
        float bx = pRng.range(-315.0f, -110.0f);
        float bz = pRng.range(-95.0f, 55.0f);
        float by = m_maxf(terrainHeight(bx, bz) + 2.0f, pRng.range(16.0f, 46.0f));
        spawnParticle({bx, by, bz}, {pRng.range(-0.8f, 1.2f), pRng.range(0.1f, 0.45f), pRng.range(-0.8f, 0.8f)},
            pRng.range(18.0f, 36.0f), pRng.range(7.0f, 12.0f), {0.90f, 0.95f, 0.98f}, 0.24f, 0.0f, 0.85f);
    }

    // Glowing turquoise firefly motes & drifting white wind petals in foreground grass (bild_2.png!)
    if (pRng.next01() < dt * 11.0f && activeParticleCount < MAX_PARTICLES - 90) {
        Vec3 fp = camPos + Vec3{pRng.range(-18.0f, 18.0f), pRng.range(-2.5f, 2.5f), pRng.range(-18.0f, 18.0f)};
        float gy = terrainHeight(fp.x, fp.z);
        fp.y = gy + pRng.range(0.45f, 2.4f);
        if (pRng.next01() < 0.55f) {
            // Glowing cyan/turquoise fairy firefly
            spawnParticle(fp, {pRng.range(-0.4f, 0.4f), pRng.range(0.12f, 0.42f), pRng.range(-0.4f, 0.4f)},
                pRng.range(0.16f, 0.28f), pRng.range(2.2f, 4.2f), {0.32f, 0.95f, 1.0f}, 0.85f, 0.0f, 0.0f);
        } else {
            // Pale drifting wind petal / grass seed
            spawnParticle(fp, {pRng.range(1.6f, 3.2f), pRng.range(-0.2f, 0.35f), pRng.range(-0.8f, 0.8f)},
                pRng.range(0.18f, 0.30f), pRng.range(1.8f, 3.2f), {0.96f, 0.98f, 0.92f}, 0.72f, 0.0f, 0.0f);
        }
    }

    // Waterfall spray mist at Silverfallet
    if ((world.waterfallBottom - camPos).lenSq() < 220.0f * 220.0f && activeParticleCount < MAX_PARTICLES - 80) {
        if (pRng.next01() < dt * 16.0f) {
            Vec3 wp = world.waterfallBottom + Vec3{pRng.range(-4.5f, 4.5f), pRng.range(0.2f, 2.2f), pRng.range(-4.5f, 4.5f)};
            spawnParticle(wp, {pRng.range(-0.8f, 1.6f), pRng.range(0.8f, 2.6f), pRng.range(-0.8f, 1.6f)},
                pRng.range(3.2f, 6.2f), pRng.range(2.2f, 3.8f), {0.90f, 0.97f, 0.98f}, 0.34f, 0.0f, 1.2f);
        }
    }

    // Slow rising faint glittering wind motes inside the 3 updrafts ("uppåtvindar")!
    for (uint32_t u = 0; u < world.updraftCount; ++u) {
        const Updraft& up = world.updrafts[u];
        float d2 = (up.pos - camPos).lenSq();
        if (d2 > 320.0f * 320.0f || activeParticleCount >= MAX_PARTICLES - 120) continue;
        if (pRng.next01() < dt * 18.0f) {
            float ang = pRng.range(0.0f, TWO_PI);
            float rad = pRng.range(1.6f, up.radius * 0.85f);
            float h = pRng.range(0.5f, up.height * 0.72f);
            float sa, ca; m_sincosf(ang, sa, ca);
            Vec3 mp{up.pos.x + ca * rad, up.pos.y + h, up.pos.z + sa * rad};
            // Gentle tangential swirl + slow steady rise
            Vec3 mv{-sa * 1.1f, pRng.range(2.0f, 3.6f), ca * 1.1f};
            Vec3 mc = (pRng.next01() < 0.55f) ? Vec3{1.0f, 0.95f, 0.68f} : Vec3{0.88f, 0.96f, 1.0f};
            spawnParticle(mp, mv, pRng.range(0.32f, 0.65f), pRng.range(3.2f, 5.5f), mc, pRng.range(0.52f, 0.80f), 0.0f, 0.0f);
        }
    }

    // Crackling gold sparks rising continuously from grand chests!
    for (uint32_t c = 0; c < world.chestCount; ++c) {
        const Chest& ch = world.chests[c];
        if (!ch.goldSparkle || ch.state == CHEST_OPEN) continue;
        float d2 = (ch.pos - camPos).lenSq();
        if (d2 > 240.0f * 240.0f || activeParticleCount >= MAX_PARTICLES - 60) continue;
        float rate = (d2 < 80.0f * 80.0f) ? 26.0f : 12.0f;
        if (pRng.next01() < dt * rate) {
            Vec3 sp = ch.pos + Vec3{pRng.range(-0.9f, 0.9f) * ch.scale, 0.45f * ch.scale, pRng.range(-0.7f, 0.7f) * ch.scale};
            Vec3 sv{pRng.range(-2.2f, 2.2f), pRng.range(2.8f, 5.8f), pRng.range(-2.2f, 2.2f)};
            Vec3 sc = (pRng.next01() < 0.6f) ? Vec3{1.0f, 0.86f, 0.22f} : Vec3{1.0f, 0.96f, 0.58f};
            spawnParticle(sp, sv, pRng.range(0.20f, 0.38f), pRng.range(0.65f, 1.25f), sc, 0.95f, 4.2f, -0.10f);
        }
    }
}

void Renderer::buildParticleOutput() {
    particleOutCount = activeParticleCount;
    for (uint32_t i = 0; i < activeParticleCount; ++i) {
        const ActiveParticle& p = activeParticles[i];
        float lifeT = p.life / m_maxf(0.01f, p.maxLife);
        float fade = m_sinf(m_clampf(lifeT, 0.0f, 1.0f) * PI);
        particleOut[i] = {p.pos.x, p.pos.y, p.pos.z, p.size, p.r, p.g, p.b, p.a * fade};
    }
}

} // namespace ra
