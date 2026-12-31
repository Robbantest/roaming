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
    sunDir = normalize({-0.66f, 0.42f, 0.62f});
}

void Renderer::beginFrame(const Vec3& camPos_, const Vec3& camTarget_, const Vec3& playerPos_, float aspect_, float time_, float quality_, float wakeFade_, float realmBlend_, float caveFactor_, float volcanoGlow_, float snowStorm_) {
    camPos = camPos_;
    camTarget = camTarget_;
    aspect = aspect_ > 0.1f ? aspect_ : 16.0f / 9.0f;
    time = time_;
    quality = quality_;
    wakeFade = wakeFade_;

    // Dynamic epic golden-hour BotW-style sun drift creating longer shadows & dramatic sunbeams
    float sunAngle = 0.16f * m_sinf(time * 0.018f);
    float cs = m_cosf(sunAngle), sn = m_sinf(sunAngle);
    Vec3 baseSun{-0.66f, 0.33f + 0.08f * m_sinf(time * 0.013f + 0.7f), 0.62f};
    sunDir = normalize({baseSun.x * cs - baseSun.z * sn, m_clampf(baseSun.y, 0.24f, 0.44f), baseSun.x * sn + baseSun.z * cs});

    Vec3 fwd = normalize(camTarget - camPos);
    camRight = normalize(cross(fwd, {0, 1, 0}));
    camUp = normalize(cross(camRight, fwd));

    Mat4 view = Mat4::lookAt(camPos, camTarget, {0, 1, 0});
    Mat4 proj = Mat4::perspective(fovRad, aspect, 0.25f, 1050.0f);
    viewProj = proj * view;
    invertMat4(viewProj, invViewProj);
    frustum.extract(viewProj);

    // 2-Cascade Shadow Maps (CSM):
    // Cascade 0 (Near — razor-sharp across bridges, railings, cottage eaves & ferns!)
    Vec3 nearFocus = playerPos_ + fwd * 12.0f;
    Vec3 nearSnap{
        m_floorf(nearFocus.x / 0.5f) * 0.5f,
        m_floorf(nearFocus.y / 0.5f) * 0.5f,
        m_floorf(nearFocus.z / 0.5f) * 0.5f
    };
    Vec3 nearEye = nearSnap + sunDir * 85.0f;
    Mat4 nearView = Mat4::lookAt(nearEye, nearSnap, {0, 1, 0});
    Mat4 nearProj = Mat4::ortho(-28.0f, 28.0f, -28.0f, 28.0f, 5.0f, 190.0f);
    Mat4 nearVP = nearProj * nearView;
    memcpy(lightViewProjNear, nearVP.m, sizeof(lightViewProjNear));

    // Cascade 1 (Far — wide landscape coverage for distant trees & hills!)
    Vec3 focus = playerPos_ + fwd * 52.0f;
    Vec3 snapFocus{
        m_floorf(focus.x / 2.0f) * 2.0f,
        m_floorf(focus.y / 2.0f) * 2.0f,
        m_floorf(focus.z / 2.0f) * 2.0f
    };
    Vec3 lightEye = snapFocus + sunDir * 170.0f;
    Mat4 lightView = Mat4::lookAt(lightEye, snapFocus, {0, 1, 0});
    float shSize = quality < 0.5f ? 92.0f : (quality < 1.5f ? 115.0f : 138.0f);
    Mat4 lightProj = Mat4::ortho(-shSize, shSize, -shSize, shSize, 10.0f, 390.0f);
    lightViewProj = lightProj * lightView;

    // Project distant sun position into screen UV for volumetric god rays
    Vec3 sunW = camPos + sunDir * 420.0f;
    const float* vp = viewProj.m;
    float cx = vp[0] * sunW.x + vp[4] * sunW.y + vp[8]  * sunW.z + vp[12];
    float cy = vp[1] * sunW.x + vp[5] * sunW.y + vp[9]  * sunW.z + vp[13];
    float cw = vp[3] * sunW.x + vp[7] * sunW.y + vp[11] * sunW.z + vp[15];
    float suvX = 0.5f, suvY = 0.5f, facing = 0.0f;
    if (cw > 0.001f) {
        suvX = (cx / cw) * 0.5f + 0.5f;
        suvY = (cy / cw) * 0.5f + 0.5f;
        float outDist = m_maxf(m_maxf(-suvX, suvX - 1.0f), m_maxf(-suvY, suvY - 1.0f));
        float edgeFade = 1.0f - m_smoothstep(0.0f, 0.88f, m_maxf(0.0f, outDist));
        facing = m_smoothstep(-0.18f, 0.62f, dot(fwd, sunDir)) * edgeFade;
    }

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
    uniforms.sunScreen[0] = suvX;
    uniforms.sunScreen[1] = suvY;
    uniforms.sunScreen[2] = facing;
    uniforms.sunScreen[3] = m_clampf(1.0f - caveFactor_, 0.0f, 1.0f);
    uniforms.realmBlend = m_clampf(realmBlend_, 0.0f, 1.0f);
    uniforms.caveFactor = m_clampf(caveFactor_, 0.0f, 1.0f);
    uniforms.volcanoGlow = m_clampf(volcanoGlow_, 0.0f, 1.0f);
    uniforms.snowStorm = m_clampf(snowStorm_, 0.0f, 1.0f);

    pendingCount = 0;
    instanceCount = 0;
    batchCount = 0;
    terrainDrawCount = 0;
    nearTerrainDrawCount = 0;
}

void Renderer::submitInstance(uint16_t meshId, const Mat4& model, const Vec3& tint, float shimmer, bool castShadow) {
    if (meshId >= MESH_COUNT || pendingCount >= MAX_INSTANCE_DATA) return;
    Vec3 p{model.m[12], model.m[13], model.m[14]};
    float d2 = (p - camPos).lenSq();
    if (meshId == MESH_FROG || meshId == MESH_FROG_LEG || meshId == MESH_BUTTERFLY_BODY || meshId == MESH_BUTTERFLY_WING_L || meshId == MESH_BUTTERFLY_WING_R) {
        if (d2 > 95.0f * 95.0f) return;
    } else if (meshId == MESH_SHORE_FERN) {
        if (d2 > 115.0f * 115.0f) return;
        if (!frustum.testSphere(p, 2.2f)) return;
    } else if (meshId == MESH_RIVER_PEBBLE) {
        if (d2 > 140.0f * 140.0f) return;
    } else if (meshId == MESH_SEAWEED) {
        if (d2 > 120.0f * 120.0f) return;
        if (!frustum.testSphere(p, 2.2f)) return;
    } else if (meshId == MESH_FISH) {
        if (!frustum.testSphere(p, 2.0f)) return;
    } else if (meshId == MESH_TREE_PINE || meshId == MESH_TREE_OAK || meshId == MESH_TREE_BIRCH || meshId == MESH_TREE_ANCIENT_PINE || meshId == MESH_STUMP) {
        if (d2 > 460.0f * 460.0f) return;
    } else if (meshId >= MESH_DINO_TRIC_BODY && meshId <= MESH_DINO_PARA_LEG) {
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
    nearTerrainDrawCount = 0;
    Vec3 playerFocus{uniforms.playerPos[0], uniforms.playerPos[1], uniforms.playerPos[2]};
    for (uint32_t i = 0; i < CHUNK_GRID * CHUNK_GRID; ++i) {
        const MeshData& m = lib.meshes[MESH_TERRAIN_START + i];
        if (frustum.testSphere(m.boundCenter, m.boundRadius + 4.0f)) {
            terrainDraws[terrainDrawCount++] = MESH_TERRAIN_START + i;
        }
        float nearR = m.boundRadius + 42.0f;
        Vec3 d = m.boundCenter - playerFocus;
        if (d.x * d.x + d.z * d.z <= nearR * nearR) {
            nearTerrainDraws[nearTerrainDrawCount++] = MESH_TERRAIN_START + i;
        }
    }
}

void Renderer::finalizeBatches() {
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

void Renderer::streamGrass(const WorldData& world, const MeshLibrary& lib, const Vec3& focusPos, uint32_t cutVersion) {
    Vec2 camFwd2{camTarget.x - camPos.x, camTarget.z - camPos.z};
    float fl = camFwd2.len();
    if (fl > 1e-4f) { camFwd2.x /= fl; camFwd2.y /= fl; }
    else { camFwd2 = {0.0f, -1.0f}; }

    // Dirty-cache: skip rebuilding ~20k tufts when camera/player barely moved & cut/realm/quality unchanged!
    Vec3 df = focusPos - lastGrassFocus;
    Vec3 dc = camPos - lastGrassCamPos;
    float fDot = camFwd2.x * lastGrassFwd.x + camFwd2.y * lastGrassFwd.y;
    if (grassVersion > 0 &&
        world.realm == lastGrassRealm &&
        cutVersion == lastGrassCutVer &&
        m_fabsf(quality - lastGrassQuality) < 0.01f &&
        (df.x * df.x + df.z * df.z) < 0.16f * 0.16f &&
        (dc.x * dc.x + dc.z * dc.z) < 0.16f * 0.16f &&
        fDot > 0.99988f) { // cos(0.015 rad) ~= 0.99988
        return;
    }

    lastGrassFocus = focusPos;
    lastGrassCamPos = camPos;
    lastGrassFwd = camFwd2;
    lastGrassQuality = quality;
    lastGrassCutVer = cutVersion;
    lastGrassRealm = world.realm;
    grassCount = 0;
    ++grassVersion;

    float camDistNow = m_sqrtf((focusPos.x - camPos.x) * (focusPos.x - camPos.x) +
                               (focusPos.z - camPos.z) * (focusPos.z - camPos.z));
    float zoomPad = m_maxf(0.0f, camDistNow - 7.0f);

    float innerR = ((quality < 0.5f) ? 22.0f : (quality < 1.5f ? 30.0f : 36.0f)) + zoomPad * 0.95f;
    float innerSp = (quality < 0.5f) ? 0.68f : (quality < 1.5f ? 0.54f : 0.46f);
    float outerR = ((quality < 0.5f) ? 56.0f : (quality < 1.5f ? 74.0f : 90.0f)) + zoomPad * 1.45f;
    float outerSp = (quality < 0.5f) ? 1.42f : (quality < 1.5f ? 1.10f : 0.95f);
    uint32_t cap = (quality < 0.5f) ? 8500u : (quality < 1.5f ? 21000u : MAX_GRASS_INSTANCES);

    // Anchor inner ring midway between camera and player so bottom-left & bottom-right corners are always lush!
    Vec3 innerCenter = lerp(camPos, focusPos, 0.52f);
    Vec3 outerCenter = focusPos + Vec3{camFwd2.x * (zoomPad * 0.6f), 0.0f, camFwd2.y * (zoomPad * 0.6f)};

    auto emitRing = [&](const Vec3& center, float minRad, float maxRad, float spacing, float scaleMul, bool isOuter) {
        int minX = static_cast<int>(m_floorf((center.x - maxRad) / spacing));
        int maxX = static_cast<int>(m_ceilf((center.x + maxRad) / spacing));
        int minZ = static_cast<int>(m_floorf((center.z - maxRad) / spacing));
        int maxZ = static_cast<int>(m_ceilf((center.z + maxRad) / spacing));
        float minR2 = minRad * minRad;
        float maxR2 = maxRad * maxRad;

        for (int gz = minZ; gz <= maxZ && grassCount < cap; ++gz) {
            for (int gx = minX; gx <= maxX && grassCount < cap; ++gx) {
                uint32_t h = hash2(gx + (isOuter ? 4099 : 0), gz);
                float jx = (static_cast<float>(h & 0xFFu) / 255.0f - 0.5f) * spacing * 0.98f;
                float jz = (static_cast<float>((h >> 8) & 0xFFu) / 255.0f - 0.5f) * spacing * 0.98f;
                float wx = gx * spacing + jx;
                float wz = gz * spacing + jz;

                float dx = wx - center.x;
                float dz = wz - center.z;
                float d2 = dx * dx + dz * dz;
                if (d2 < minR2 || d2 > maxR2) continue;

                // Camera-relative generous +/-76 deg cone covers 16:9 & 21:9 foreground corners at any zoom!
                float cdx = wx - camPos.x;
                float cdz = wz - camPos.z;
                float cd2 = cdx * cdx + cdz * cdz;
                if (cd2 > 20.0f) {
                    float cdp = (cdx * camFwd2.x + cdz * camFwd2.y) / m_sqrtf(cd2);
                    if (cdp < 0.24f) continue;
                }

                float wy = 0.0f, ny = 1.0f;
                if (!sampleTerrainChunkFast(lib, wx, wz, wy, ny)) {
                    wy = terrainHeight(wx, wz);
                    ny = terrainNormal(wx, wz).y;
                }

                float edge = fastGrassDensityAt(wx, wz, wy, ny);
                if (edge <= 0.06f) continue;

                float density = static_cast<float>((h >> 16) & 0xFFu) / 255.0f;
                float dist = m_sqrtf(d2);
                float ringAlpha = 1.0f;
                if (!isOuter) {
                    ringAlpha = 1.0f - m_smoothstep(innerR * 0.72f, innerR, dist);
                } else {
                    ringAlpha = m_smoothstep(innerR * 0.72f, innerR * 1.04f, dist) * (1.0f - m_smoothstep(outerR * 0.54f, outerR, dist));
                }
                if (density > edge * m_maxf(0.18f, ringAlpha * 1.15f)) continue;

                float cut = getCutFactor(world, wx, wz);
                float yaw = static_cast<float>((h >> 20) & 0x3FFu) * (TWO_PI / 1024.0f);

                float distFade = isOuter ? (1.0f - m_smoothstep(outerR * 0.50f, outerR, dist)) : 1.0f;
                float edgeScale = m_lerp(0.28f, 1.0f, edge);
                float regionH = grassHeightScaleAt(wx, wz);
                float scale = (0.86f + density * 0.44f) * scaleMul * edgeScale * regionH * m_maxf(0.05f, distFade);

                float flower = 0.0f;
                float fr = static_cast<float>((h >> 4) & 0xFFu) / 255.0f;
                if (fr > 0.88f && edge > 0.55f) flower = 1.0f + static_cast<float>((h >> 12) & 3u);

                grass[grassCount++] = {wx, wy - 0.04f, wz, yaw, scale, flower, cut, density};
            }
        }
    };

    // Ring 1 (camera-anchored) & overlapping Ring 2 dissolve seamlessly into hillside terrain
    emitRing(innerCenter, 0.0f, innerR, innerSp, 1.04f, false);
    emitRing(outerCenter, innerR * 0.72f, outerR, outerSp, 1.32f, true);
}

void Renderer::spawnParticle(const Vec3& pos, const Vec3& vel, float size, float life, const Vec3& col, float alpha, float gravity, float growRate) {
    if (activeParticleCount >= MAX_PARTICLES) return;
    activeParticles[activeParticleCount++] = {pos, vel, size, growRate, life, life, col.x, col.y, col.z, alpha, gravity};
}

void Renderer::updateParticles(float dt, const WorldData& world) {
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

    Rng& pRng = particleRng;
    if (pRng.next01() < dt * 8.0f && activeParticleCount < MAX_PARTICLES - 200) {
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

    // Volcano charcoal smoke plume & gentle periodic lava spurts (BOTH realms!)
    if (world.volcanoPos.y > 0.0f && activeParticleCount < MAX_PARTICLES - 140) {
        float vd2 = (world.volcanoPos - camPos).lenSq();
        if (vd2 < 480.0f * 480.0f) {
            if (pRng.next01() < dt * 14.0f) {
                Vec3 vp = world.volcanoPos + Vec3{pRng.range(-6.0f, 6.0f), pRng.range(10.0f, 15.0f), pRng.range(-6.0f, 6.0f)};
                float shade = pRng.range(0.14f, 0.24f);
                spawnParticle(vp, {pRng.range(1.2f, 2.8f), pRng.range(5.5f, 8.5f), pRng.range(-1.4f, 1.0f)},
                    pRng.range(5.5f, 11.0f), pRng.range(7.5f, 11.5f), {shade, shade * 1.02f, shade * 1.08f}, 0.38f, -0.15f, 0.95f);
            }
            if (pRng.next01() < dt * 14.0f) {
                Vec3 ep = world.volcanoPos + Vec3{pRng.range(-8.0f, 8.0f), pRng.range(6.0f, 11.0f), pRng.range(-8.0f, 8.0f)};
                spawnParticle(ep, {pRng.range(-3.5f, 4.5f), pRng.range(6.0f, 12.0f), pRng.range(-3.5f, 3.5f)},
                    pRng.range(0.8f, 1.7f), pRng.range(2.0f, 4.0f), {1.0f, pRng.range(0.32f, 0.65f), 0.08f}, 0.95f, 3.2f, -0.05f);
            }
            float spurtPhase = m_smoothstep(0.65f, 0.95f, m_sinf(time * 1.15f) * 0.5f + 0.5f);
            if (spurtPhase > 0.02f && pRng.next01() < dt * (20.0f * spurtPhase)) {
                Vec3 lp = world.volcanoPos + Vec3{pRng.range(-3.5f, 3.5f), pRng.range(4.0f, 7.0f), pRng.range(-3.5f, 3.5f)};
                spawnParticle(lp, {pRng.range(-4.2f, 4.2f), pRng.range(8.0f, 14.5f), pRng.range(-4.2f, 4.2f)},
                    pRng.range(0.75f, 1.45f), pRng.range(1.6f, 2.8f), {1.0f, pRng.range(0.30f, 0.52f), 0.05f}, 0.98f, 13.5f, -0.08f);
            }
        }
    }

    // Sharply intensifying floating volcano sparks & ash flakes as player approaches volcano!
    if (uniforms.volcanoGlow > 0.02f && activeParticleCount < MAX_PARTICLES - 120) {
        float g = uniforms.volcanoGlow;
        float rate = 6.0f + g * g * 85.0f;
        int spawns = static_cast<int>(rate * dt);
        float rem = rate * dt - static_cast<float>(spawns);
        if (pRng.next01() < rem) ++spawns;
        spawns = m_clampi(spawns, 0, 8);
        for (int s = 0; s < spawns && activeParticleCount < MAX_PARTICLES - 90; ++s) {
            Vec3 mp = camPos + Vec3{pRng.range(-22.0f, 22.0f), pRng.range(-2.5f, 9.5f), pRng.range(-22.0f, 22.0f)};
            if (pRng.next01() < 0.72f) {
                spawnParticle(mp, {pRng.range(-1.2f, 1.8f), pRng.range(1.4f, 4.2f), pRng.range(-1.2f, 1.4f)},
                    pRng.range(0.14f, 0.34f + g * 0.22f), pRng.range(1.3f, 2.9f), {1.0f, pRng.range(0.22f, 0.58f), 0.08f},
                    0.45f + g * 0.52f, -0.25f, 0.02f);
            } else {
                float ash = pRng.range(0.10f, 0.20f);
                spawnParticle(mp, {pRng.range(-1.8f, 2.2f), pRng.range(0.4f, 1.5f), pRng.range(-1.6f, 1.6f)},
                    pRng.range(0.22f, 0.45f), pRng.range(2.2f, 4.0f), {ash, ash, ash * 1.05f},
                    0.35f + g * 0.42f, 0.0f, 0.06f);
            }
        }
    }

    // Progressive Everest snowstorm (scales smoothly from light flurries to howling dense whiteout!)
    if (uniforms.snowStorm > 0.02f && activeParticleCount < MAX_PARTICLES - 110) {
        float ss = uniforms.snowStorm;
        float rate = 14.0f + ss * 91.0f; // 14/s -> 105/s
        int spawns = static_cast<int>(rate * dt);
        float rem = rate * dt - static_cast<float>(spawns);
        if (pRng.next01() < rem) ++spawns;
        spawns = m_clampi(spawns, 0, 10);
        for (int s = 0; s < spawns && activeParticleCount < MAX_PARTICLES - 60; ++s) {
            Vec3 sp = camPos + Vec3{pRng.range(-24.0f, 18.0f), pRng.range(-3.0f, 12.0f), pRng.range(-22.0f, 22.0f)};
            float spd = 9.0f + ss * 7.0f;
            Vec3 sc = (pRng.next01() < 0.75f) ? Vec3{0.96f, 0.98f, 1.0f} : Vec3{0.80f, 0.92f, 1.0f};
            spawnParticle(sp, {spd + pRng.range(-1.8f, 2.2f), pRng.range(-2.6f, -0.4f), pRng.range(-3.2f, 3.2f)},
                pRng.range(0.16f, 0.36f + ss * 0.20f), pRng.range(1.1f, 2.3f), sc,
                0.55f + ss * 0.38f, 0.4f, 0.03f);
        }
    }

    // Everest summit glacier snow-crystal spindrift (BOTH realms!)
    if (world.everestSummit.y > 0.0f && activeParticleCount < MAX_PARTICLES - 90) {
        float ed2 = (world.everestSummit - camPos).lenSq();
        if (ed2 < 140.0f * 140.0f && pRng.next01() < dt * 28.0f) {
            Vec3 sp = world.everestSummit + Vec3{pRng.range(-26.0f, 26.0f), pRng.range(-3.0f, 10.0f), pRng.range(-26.0f, 26.0f)};
            Vec3 sc = (pRng.next01() < 0.65f) ? Vec3{0.94f, 0.98f, 1.0f} : Vec3{0.76f, 0.92f, 1.0f};
            spawnParticle(sp, {pRng.range(4.2f, 7.8f), pRng.range(-0.6f, 0.6f), pRng.range(-2.2f, 2.2f)},
                pRng.range(0.18f, 0.38f), pRng.range(1.5f, 2.8f), sc, 0.80f, 0.15f, 0.0f);
        }
    }

    // Cozy warm golden halo motes around nearby lantern posts & cottage windows
    if (activeParticleCount < MAX_PARTICLES - 120) {
        for (uint32_t b = 0; b < world.buildingCount; ++b) {
            const Building& bld = world.buildings[b];
            if (bld.kind != BLD_LANTERN_POST && bld.kind != BLD_COTTAGE && bld.kind != BLD_TROLL_COTTAGE && bld.kind != BLD_MILL_CABIN
                && bld.kind != BLD_FOREST_COTTAGE_A && bld.kind != BLD_FOREST_COTTAGE_B) continue;
            float d2 = (bld.pos - camPos).lenSq();
            if (d2 > 65.0f * 65.0f) continue;
            float rate = (bld.kind == BLD_LANTERN_POST) ? 4.2f : 2.6f;
            if (pRng.next01() < dt * rate) {
                Vec3 lp = bld.pos + Vec3{pRng.range(-0.6f, 0.6f), (bld.kind == BLD_LANTERN_POST ? 2.85f : 2.15f), pRng.range(-0.6f, 0.6f)};
                spawnParticle(lp, {pRng.range(-0.22f, 0.22f), pRng.range(0.18f, 0.55f), pRng.range(-0.22f, 0.22f)},
                    pRng.range(0.55f, 1.15f), pRng.range(1.2f, 2.2f), {1.0f, 0.78f, 0.34f}, 0.26f, 0.0f, 0.12f);
            }
        }
        // Subtle rising crimson-amber Viking rune/hearth embers around altars & dolmen portals
        for (uint32_t b = 0; b < world.buildingCount; ++b) {
            const Building& bld = world.buildings[b];
            if (bld.kind != BLD_SHRINECAIRN && bld.kind != BLD_RUIN_ARCH) continue;
            float d2 = (bld.pos - camPos).lenSq();
            if (d2 > 55.0f * 55.0f) continue;
            if (pRng.next01() < dt * 2.2f) {
                float offX = (bld.kind == BLD_RUIN_ARCH) ? ((pRng.next01() < 0.5f ? -1.62f : 1.62f) * bld.scale) : pRng.range(-0.35f, 0.35f);
                float offZ = (bld.kind == BLD_RUIN_ARCH) ? (0.65f * bld.scale) : pRng.range(-0.35f, 0.35f);
                float sc, cc; m_sincosf(bld.yaw, sc, cc);
                Vec3 ep = bld.pos + Vec3{offX * cc + offZ * sc, (bld.kind == BLD_SHRINECAIRN ? 1.35f : 0.75f) * bld.scale, -offX * sc + offZ * cc};
                spawnParticle(ep, {pRng.range(-0.28f, 0.28f), pRng.range(0.55f, 1.35f), pRng.range(-0.28f, 0.28f)},
                    pRng.range(0.16f, 0.30f), pRng.range(1.2f, 2.1f), {1.0f, 0.36f, 0.14f}, 0.82f, -0.18f, -0.02f);
            }
        }
    }

    // Soft valley mist banks drifting across the vista
    if (pRng.next01() < dt * 7.5f && activeParticleCount < MAX_PARTICLES - 180) {
        float ang = pRng.range(0.0f, TWO_PI);
        float dist = pRng.range(24.0f, 125.0f);
        float mx = camPos.x + m_cosf(ang) * dist;
        float mz = camPos.z + m_sinf(ang) * dist;
        float my = terrainHeight(mx, mz) + pRng.range(0.8f, 4.5f);
        Vec3 mistCol = (world.realm == 1) ? Vec3{1.0f, 0.78f, 0.52f} : Vec3{0.82f, 0.94f, 0.96f};
        spawnParticle({mx, my, mz}, {pRng.range(0.5f, 1.4f), pRng.range(-0.06f, 0.14f), pRng.range(-0.5f, 0.5f)},
            pRng.range(8.5f, 18.0f), pRng.range(6.0f, 10.5f), mistCol, 0.14f, 0.0f, 0.55f);
    }

    // Subtle cloud wisps hugging the western valley floor & Twin Peaks canyon
    if (world.realm == 0 && pRng.next01() < dt * 4.5f && activeParticleCount < MAX_PARTICLES - 120) {
        float bx = pRng.range(-315.0f, -110.0f);
        float bz = pRng.range(-95.0f, 55.0f);
        float by = m_maxf(terrainHeight(bx, bz) + 2.0f, pRng.range(16.0f, 46.0f));
        spawnParticle({bx, by, bz}, {pRng.range(-0.8f, 1.2f), pRng.range(0.1f, 0.45f), pRng.range(-0.8f, 0.8f)},
            pRng.range(18.0f, 34.0f), pRng.range(7.0f, 12.0f), {0.90f, 0.95f, 0.98f}, 0.11f, 0.0f, 0.80f);
    }

    // Synchronized wind direction cues: extra sunlit dust/pollen, leaves, petals & trailing breeze wisps
    const Vec3 windDir{0.75f, 0.0f, 0.66f};
    if (pRng.next01() < dt * 36.0f && activeParticleCount < MAX_PARTICLES - 110) {
        Vec3 fp = camPos + Vec3{pRng.range(-20.0f, 20.0f), pRng.range(-2.5f, 4.5f), pRng.range(-20.0f, 20.0f)};
        float gy = terrainHeight(fp.x, fp.z);
        fp.y = gy + pRng.range(0.45f, 3.6f);
        float pick = pRng.next01();
        if (world.realm == 1) {
            spawnParticle(fp, {windDir.x * pRng.range(1.6f, 3.6f), pRng.range(0.2f, 1.0f), windDir.z * pRng.range(1.6f, 3.6f)},
                pRng.range(0.16f, 0.34f), pRng.range(2.2f, 4.4f), {1.0f, pRng.range(0.48f, 0.82f), 0.18f}, 0.88f, 0.0f, 0.0f);
        } else if (pick < 0.48f) {
            // Cozy golden sunlit pollen/dust mote drifting with wind
            spawnParticle(fp, {windDir.x * pRng.range(0.8f, 2.0f), pRng.range(0.06f, 0.32f), windDir.z * pRng.range(0.8f, 2.0f)},
                pRng.range(0.14f, 0.28f), pRng.range(2.6f, 4.8f), {1.0f, 0.90f, 0.48f}, 0.84f, 0.0f, 0.0f);
        } else if (pick < 0.70f) {
            // Glowing turquoise fairy firefly
            spawnParticle(fp, {pRng.range(-0.4f, 0.4f), pRng.range(0.12f, 0.42f), pRng.range(-0.4f, 0.4f)},
                pRng.range(0.16f, 0.28f), pRng.range(2.2f, 4.2f), {0.32f, 0.95f, 1.0f}, 0.82f, 0.0f, 0.0f);
        } else {
            // Fast wind-carried leaf or pale petal
            Vec3 lc = (pick < 0.85f) ? Vec3{0.96f, 0.98f, 0.92f} : Vec3{0.62f, 0.82f, 0.34f};
            spawnParticle(fp, {windDir.x * pRng.range(2.6f, 4.8f), pRng.range(-0.22f, 0.36f), windDir.z * pRng.range(2.6f, 4.8f)},
                pRng.range(0.16f, 0.30f), pRng.range(1.6f, 2.8f), lc, 0.76f, 0.0f, 0.0f);
        }
    }

    // Brief 3-puff trailing breeze wisps sweeping past camera
    if (pRng.next01() < dt * 2.2f && activeParticleCount < MAX_PARTICLES - 100) {
        Vec3 base = camPos + Vec3{pRng.range(-18.0f, 10.0f), pRng.range(0.6f, 4.2f), pRng.range(-18.0f, 10.0f)};
        float wSpeed = pRng.range(5.2f, 8.2f);
        Vec3 vel = windDir * wSpeed + Vec3{0.0f, pRng.range(-0.15f, 0.25f), 0.0f};
        Vec3 wc = (world.realm == 1) ? Vec3{1.0f, 0.86f, 0.64f} : Vec3{0.92f, 0.97f, 1.0f};
        for (int k = 0; k < 3; ++k) {
            spawnParticle(base - windDir * (static_cast<float>(k) * 0.95f), vel,
                0.42f + static_cast<float>(k) * 0.14f, 1.05f + static_cast<float>(k) * 0.12f, wc, 0.22f - static_cast<float>(k) * 0.04f, 0.0f, 0.35f);
        }
    }

    // Waterfall ballistic splash droplets & billowing plunge mist
    if ((world.waterfallBottom - camPos).lenSq() < 220.0f * 220.0f && activeParticleCount < MAX_PARTICLES - 110) {
        Vec3 wc = (world.realm == 1) ? Vec3{1.0f, 0.90f, 0.68f} : Vec3{0.90f, 0.97f, 0.99f};
        if (pRng.next01() < dt * 24.0f) {
            Vec3 dp = world.waterfallBottom + Vec3{pRng.range(-3.6f, 3.6f), pRng.range(0.15f, 1.1f), pRng.range(-3.6f, 3.6f)};
            spawnParticle(dp, {pRng.range(-3.8f, 3.8f), pRng.range(3.2f, 7.2f), pRng.range(-3.8f, 3.8f)},
                pRng.range(0.24f, 0.52f), pRng.range(0.55f, 1.15f), wc, 0.88f, 11.5f, 0.08f);
        }
        if (pRng.next01() < dt * 16.0f) {
            Vec3 wp = world.waterfallBottom + Vec3{pRng.range(-4.8f, 4.8f), pRng.range(0.2f, 2.2f), pRng.range(-4.8f, 4.8f)};
            spawnParticle(wp, {pRng.range(-1.2f, 1.8f), pRng.range(0.6f, 1.8f), pRng.range(-1.2f, 1.8f)},
                pRng.range(4.2f, 8.5f), pRng.range(2.4f, 4.2f), wc, 0.28f, 0.0f, 1.6f);
        }
    }

    // Slow rising glittering wind motes inside the 3 updrafts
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
            Vec3 mv{-sa * 1.1f, pRng.range(2.0f, 3.6f), ca * 1.1f};
            Vec3 mc = (pRng.next01() < 0.55f) ? Vec3{1.0f, 0.95f, 0.68f} : ((world.realm == 1) ? Vec3{1.0f, 0.62f, 0.30f} : Vec3{0.88f, 0.96f, 1.0f});
            spawnParticle(mp, mv, pRng.range(0.32f, 0.65f), pRng.range(3.2f, 5.5f), mc, pRng.range(0.52f, 0.80f), 0.0f, 0.0f);
        }
    }

    // Crackling gold sparks rising from grand chests + subtle ground glint on buried chests
    for (uint32_t c = 0; c < world.chestCount; ++c) {
        const Chest& ch = world.chests[c];
        if (ch.state == CHEST_OPEN) continue;
        float d2 = (ch.pos - camPos).lenSq();
        if (activeParticleCount >= MAX_PARTICLES - 60) continue;
        if (ch.goldSparkle && d2 <= 240.0f * 240.0f) {
            float rate = (d2 < 80.0f * 80.0f) ? 26.0f : 12.0f;
            if (pRng.next01() < dt * rate) {
                Vec3 sp = ch.pos + Vec3{pRng.range(-0.9f, 0.9f) * ch.scale, 0.45f * ch.scale, pRng.range(-0.7f, 0.7f) * ch.scale};
                Vec3 sv{pRng.range(-2.2f, 2.2f), pRng.range(2.8f, 5.8f), pRng.range(-2.2f, 2.2f)};
                Vec3 sc = (pRng.next01() < 0.6f) ? Vec3{1.0f, 0.86f, 0.22f} : Vec3{1.0f, 0.96f, 0.58f};
                spawnParticle(sp, sv, pRng.range(0.20f, 0.38f), pRng.range(0.65f, 1.25f), sc, 0.95f, 4.2f, -0.10f);
            }
        } else if (ch.state == CHEST_BURIED && d2 <= 48.0f * 48.0f) {
            if (pRng.next01() < dt * 3.5f) {
                Vec3 gp = ch.pos + Vec3{pRng.range(-0.85f, 0.85f), 0.22f, pRng.range(-0.85f, 0.85f)};
                spawnParticle(gp, {pRng.range(-0.25f, 0.25f), pRng.range(0.6f, 1.3f), pRng.range(-0.25f, 0.25f)},
                    pRng.range(0.18f, 0.32f), pRng.range(0.7f, 1.35f), {1.0f, 0.88f, 0.32f}, 0.88f, 0.4f, -0.06f);
            }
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
