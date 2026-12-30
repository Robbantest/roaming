#include "world_gen.hpp"

namespace ra {

namespace {

struct FlatSite {
    float x, z;
    float radius;
    float blend;
    float targetY;
};

// Precomputed flat sites for buildings, ruins, and landmarks so nothing floats.
static const FlatSite kFlatSites[] = {
    {   0.0f,    0.0f, 10.0f, 22.0f, 18.2f }, // Solängskullen (spawn hill)
    { -54.0f,  -64.0f, 13.0f, 18.0f, 14.2f }, // Vindbrunnens Gård
    {  66.0f,  -48.0f, 12.0f, 18.0f, 13.5f }, // Skogshuggarens Glänta
    { -42.0f,   48.0f, 12.0f, 16.0f, 16.2f }, // Eko-ruinen
    { 138.0f, -108.0f, 16.0f, 20.0f, 15.0f }, // Gnomernas Glänta
    { 108.0f,   72.0f, 13.0f, 18.0f, 10.2f }, // Silverforsen mill
    {-132.0f,  122.0f, 24.0f, 22.0f,  5.6f }, // Smaragdträsket basin
    {-178.0f, -158.0f, 22.0f, 22.0f, 10.8f }, // Silverfallet lagoon
    {-198.0f, -188.0f, 16.0f, 18.0f, 39.5f }, // Silverfallet upper cliff
    { 210.0f,   12.0f, 15.0f, 20.0f, 17.8f }, // Djupskymningsgruvan entrance
    { 156.0f, -224.0f, 20.0f, 24.0f, 32.0f }, // Stenvalvet plateau
    {-188.0f,   22.0f, 14.0f, 20.0f, 16.4f }, // Dimskogen shrine
    { -62.0f, -218.0f, 14.0f, 18.0f, 12.5f }, // Trollbron
    { 245.0f, -238.0f, 14.0f, 24.0f, 52.0f }, // Gyllene Toppen summit
};

static constexpr int kFlatSiteCount = sizeof(kFlatSites) / sizeof(kFlatSites[0]);

inline float baseMountainMask(float x, float z) {
    float r = m_sqrtf(x * x + z * z);
    float outer = m_smoothstep(235.0f, 430.0f, r);
    // Open slightly to the south-west for bright horizon light, taller mountains north/east/west
    float northBoost = m_smoothstep(-80.0f, -290.0f, z) * 0.45f;
    float eastBoost  = m_smoothstep(140.0f, 330.0f, x) * 0.35f;
    float westBoost  = m_smoothstep(-160.0f, -340.0f, x) * 0.25f;
    return m_clampf(outer + (northBoost + eastBoost + westBoost) * m_smoothstep(140.0f, 290.0f, r), 0.0f, 1.35f);
}

inline float gaussianHill(float x, float z, float cx, float cz, float rx, float rz, float height) {
    float dx = (x - cx) / rx;
    float dz = (z - cz) / rz;
    float d2 = dx * dx + dz * dz;
    if (d2 > 9.0f) return 0.0f;
    return height * m_expf(-d2);
}

} // namespace

float riverCenterX(float z) {
    // Graceful S-curve running past Spegelbäcken (32, 34), Silverforsen (108, 72), and Trollbron (-62, -218)
    return 24.0f * m_sinf(z * 0.011f + 0.5f) + 18.0f * m_cosf(z * 0.0055f - 0.8f) + z * 0.14f + 22.0f;
}

float riverHalfWidth(float z) {
    return 6.2f + 1.8f * m_sinf(z * 0.025f) + (z > 40.0f && z < 110.0f ? 2.5f : 0.0f);
}

float riverWaterHeight(float z) {
    // Gentle downhill slope toward south-east marsh & rapids around Silverforsen
    float base = 8.4f;
    if (z > 45.0f) base -= m_smoothstep(45.0f, 95.0f, z) * 2.1f; // Rapids drop
    if (z < -120.0f) base += m_smoothstep(-120.0f, -240.0f, z) * 1.8f;
    return base;
}

bool isInRiver(float x, float z, float& outWaterY, float& outBankDist) {
    if (z < -265.0f || z > 240.0f) {
        outWaterY = 0.0f;
        outBankDist = 100.0f;
        return false;
    }
    float cx = riverCenterX(z);
    float hw = riverHalfWidth(z);
    float dist = m_fabsf(x - cx);
    outBankDist = dist - hw;
    outWaterY = riverWaterHeight(z);
    return dist < hw + 0.6f;
}

float terrainHeight(float x, float z) {
    // Rolling emerald valley base
    float n1 = fbm2(x * 0.0065f + 12.1f, z * 0.0065f - 4.3f, 4);
    float n2 = fbm2(x * 0.021f - 7.7f, z * 0.021f + 19.2f, 3);
    float h = 8.5f + n1 * 9.5f + (n2 - 0.5f) * 3.0f;

    // Solängskullen hero hilltop in the middle of the meadow
    h += gaussianHill(x, z, 0.0f, 0.0f, 34.0f, 30.0f, 6.2f);
    // Secondary rolling hills for rich layered silhouettes
    h += gaussianHill(x, z, -42.0f, 48.0f, 28.0f, 26.0f, 5.0f);
    h += gaussianHill(x, z, -82.0f, -15.0f, 40.0f, 35.0f, 6.5f);
    h += gaussianHill(x, z, 96.0f, -135.0f, 50.0f, 44.0f, 5.5f);
    h += gaussianHill(x, z, -125.0f, -95.0f, 42.0f, 38.0f, 7.2f);
    h += gaussianHill(x, z, 156.0f, -224.0f, 44.0f, 38.0f, 18.0f); // Stenvalvet plateau
    h += gaussianHill(x, z, 245.0f, -238.0f, 55.0f, 52.0f, 32.0f); // Gyllene Toppen

    // Dramatic mountain ring matching the distant peaks in bild.png
    float mMask = baseMountainMask(x, z);
    if (mMask > 0.001f) {
        float ridge = ridgeNoise2(x * 0.0075f + 3.2f, z * 0.0075f - 8.4f, 4);
        float detail = fbm2(x * 0.028f, z * 0.028f, 3);
        h += mMask * (18.0f + ridge * 58.0f + detail * 10.0f);
    }

    // Iconic Dueling Peaks ("Tvillingtopparna") towering across the western vista (bild.png!)
    {
        float pNorth = gaussianHill(x, z, -312.0f, -52.0f, 52.0f, 34.0f, 108.0f);
        float pSouth = gaussianHill(x, z, -312.0f,   4.0f, 48.0f, 32.0f,  98.0f);
        float shoulderN = gaussianHill(x, z, -304.0f, -92.0f, 42.0f, 38.0f, 46.0f);
        float shoulderS = gaussianHill(x, z, -306.0f,  46.0f, 40.0f, 34.0f, 42.0f);
        float twin = pNorth + pSouth + shoulderN + shoulderS;
        // Sharpen spire silhouettes
        twin = twin * (1.0f + 0.18f * ridgeNoise2(x * 0.022f, z * 0.022f, 3));
        // Carve dramatic vertical split chasm right between the two peaks along z ≈ -24!
        float dzGap = m_fabsf(z + 24.0f);
        float dxGap = m_fabsf(x + 312.0f);
        if (dxGap < 70.0f && dzGap < 20.0f) {
            float cutZ = 1.0f - m_smoothstep(4.5f, 20.0f, dzGap);
            float cutX = 1.0f - m_smoothstep(25.0f, 70.0f, dxGap);
            twin *= (1.0f - cutZ * cutX * 0.92f);
        }
        h += twin;
    }

    // Dramatic green-topped rocky bluffs flanking the western valley (bild.png left & bild_2.png center!)
    h += gaussianHill(x, z, -115.0f,  66.0f, 36.0f, 28.0f, 24.0f);
    h += gaussianHill(x, z, -135.0f, -96.0f, 38.0f, 30.0f, 22.0f);

    // Subtle terraced cliff banding on mid-altitude hills for crisp concept-art ledges
    if (h > 22.0f && h < 58.0f) {
        float terrace = m_sinf(h * 0.55f) * 0.55f;
        h += terrace * m_smoothstep(22.0f, 32.0f, h) * (1.0f - m_smoothstep(48.0f, 58.0f, h));
    }

    // Waterfall cliff wall north-west of Silverfallet
    h += gaussianHill(x, z, -206.0f, -198.0f, 32.0f, 28.0f, 28.0f);

    // Mine mountain bluff behind Djupskymningsgruvan
    h += gaussianHill(x, z, 248.0f, 12.0f, 34.0f, 48.0f, 26.0f);

    // Carve winding river channel
    float wy = 0.0f, bankDist = 100.0f;
    isInRiver(x, z, wy, bankDist);
    if (bankDist < 12.0f) {
        float carve = 1.0f - m_smoothstep(-3.0f, 12.0f, bankDist);
        float bedTarget = wy - 1.55f + (bankDist > 0.0f ? bankDist * 0.14f : 0.0f);
        h = m_lerp(h, m_minf(h, bedTarget), carve);
    }

    // Carve Smaragdträsket marsh pond basin
    float dMarsh = m_sqrtf((x + 132.0f) * (x + 132.0f) + (z - 122.0f) * (z - 122.0f));
    if (dMarsh < 34.0f) {
        float t = 1.0f - m_smoothstep(8.0f, 34.0f, dMarsh);
        float target = dMarsh < 17.0f ? 4.4f : 5.6f;
        h = m_lerp(h, target, t * 0.92f);
    }

    // Carve Silverfallet waterfall lagoon
    float dLag = m_sqrtf((x + 178.0f) * (x + 178.0f) + (z + 158.0f) * (z + 158.0f));
    if (dLag < 28.0f) {
        float t = 1.0f - m_smoothstep(8.0f, 28.0f, dLag);
        float target = dLag < 13.0f ? 9.1f : 11.2f;
        h = m_lerp(h, target, t * 0.95f);
    }

    // Blend flat building/landmark pads
    for (int i = 0; i < kFlatSiteCount; ++i) {
        const FlatSite& fs = kFlatSites[i];
        float dx = x - fs.x;
        float dz = z - fs.z;
        float d = m_sqrtf(dx * dx + dz * dz);
        if (d < fs.radius + fs.blend) {
            float t = 1.0f - m_smoothstep(fs.radius, fs.radius + fs.blend, d);
            h = m_lerp(h, fs.targetY, t);
        }
    }

    // Subtle steep valley boundary cliffs far out so players naturally stay in the valley
    float edgeDist = m_maxf(m_fabsf(x), m_fabsf(z));
    if (edgeDist > 400.0f) {
        h += m_smoothstep(400.0f, 475.0f, edgeDist) * 28.0f;
    }

    return h;
}

float trailMask(float x, float z) {
    float mask = 0.0f;
    // Main winding sunlit trail heading west from Solängskullen toward the Ancient Tower & Dueling Peaks!
    if (x < 4.0f && x > -285.0f) {
        float tz = 14.0f * m_sinf(x * 0.022f + 0.15f) - 2.0f + m_smoothstep(-8.0f, -150.0f, x) * -18.0f;
        float d = m_fabsf(z - tz);
        float w = 3.2f + 0.8f * m_sinf(x * 0.07f);
        float fadeEnd = (1.0f - m_smoothstep(-250.0f, -285.0f, x)) * m_smoothstep(4.0f, -6.0f, x);
        mask = m_maxf(mask, (1.0f - m_smoothstep(w * 0.45f, w, d)) * fadeEnd);
    }
    // Branch curving north-west from trail to Vindbrunnens Gård (-54, -64)
    if (z < 2.0f && z > -68.0f && x < -10.0f && x > -72.0f) {
        float t = m_clampf((-z) / 64.0f, 0.0f, 1.0f);
        float bx = m_lerp(-18.0f, -52.0f, t) + m_sinf(t * PI) * 8.0f;
        float d = m_fabsf(x - bx);
        mask = m_maxf(mask, (1.0f - m_smoothstep(1.2f, 2.8f, d)) * m_smoothstep(0.0f, 0.12f, t) * (1.0f - m_smoothstep(0.88f, 1.0f, t)));
    }
    return m_clampf(mask, 0.0f, 1.0f);
}

Vec3 terrainNormal(float x, float z) {
    float e = 0.75f;
    float hl = terrainHeight(x - e, z);
    float hr = terrainHeight(x + e, z);
    float hd = terrainHeight(x, z - e);
    float hu = terrainHeight(x, z + e);
    return normalize({hl - hr, 2.0f * e, hd - hu});
}

float waterLevelAt(float x, float z, bool& outHasWater) {
    outHasWater = false;
    float wy = 0.0f, bankDist = 100.0f;
    if (isInRiver(x, z, wy, bankDist) && bankDist < 1.8f) {
        outHasWater = true;
        return wy;
    }
    // Smaragdträsket marsh pond
    float dMarsh = m_sqrtf((x + 132.0f) * (x + 132.0f) + (z - 122.0f) * (z - 122.0f));
    if (dMarsh < 22.0f) {
        outHasWater = true;
        return 5.25f;
    }
    // Silverfallet lagoon
    float dLag = m_sqrtf((x + 178.0f) * (x + 178.0f) + (z + 158.0f) * (z + 158.0f));
    if (dLag < 16.5f) {
        outHasWater = true;
        return 10.6f;
    }
    return -100.0f;
}

BiomeSample sampleBiome(float x, float z) {
    BiomeSample b{};
    float h = terrainHeight(x, z);
    Vec3 n = terrainNormal(x, z);
    float slope = 1.0f - n.y;

    bool hasWater = false;
    float wl = waterLevelAt(x, z, hasWater);
    if (hasWater && h < wl + 0.1f) {
        b.waterDepth = wl - h;
        b.sand = 1.0f;
        return b;
    }

    float dMarsh = m_sqrtf((x + 132.0f) * (x + 132.0f) + (z - 122.0f) * (z - 122.0f));
    b.marsh = 1.0f - m_smoothstep(14.0f, 38.0f, dMarsh);

    // Forest patches (dense in Dimskogen, Gnomernas Glänta, Skogshuggarens Glänta, mountain foothills)
    float fNoise = fbm2(x * 0.011f + 50.0f, z * 0.011f - 30.0f, 3);
    float dimForest = 1.0f - m_smoothstep(18.0f, 75.0f, m_sqrtf((x + 188.0f)*(x + 188.0f) + (z - 22.0f)*(z - 22.0f)));
    float eastForest = 1.0f - m_smoothstep(18.0f, 75.0f, m_sqrtf((x - 120.0f)*(x - 120.0f) + (z + 90.0f)*(z + 90.0f)));
    b.forest = m_clampf(m_smoothstep(0.52f, 0.72f, fNoise) + dimForest * 0.85f + eastForest * 0.65f, 0.0f, 1.0f);

    // Keep Solängskullen open sunlit meadow
    float dSpawn = m_sqrtf(x * x + z * z);
    b.forest *= m_smoothstep(24.0f, 52.0f, dSpawn);

    // Rock on steep slopes or high altitude
    b.rock = m_clampf(m_smoothstep(0.14f, 0.34f, slope) + m_smoothstep(34.0f, 56.0f, h) * 0.75f, 0.0f, 1.0f);
    b.snow = m_smoothstep(58.0f, 76.0f, h) * (1.0f - m_smoothstep(0.32f, 0.55f, slope) * 0.4f);

    // Sand/pebble banks near river
    float wy = 0.0f, bankDist = 100.0f;
    isInRiver(x, z, wy, bankDist);
    if (bankDist < 3.6f) {
        b.sand = m_maxf(b.sand, 1.0f - m_smoothstep(-0.2f, 3.6f, bankDist));
    }

    b.meadow = m_clampf(1.0f - b.rock * 0.9f - b.sand * 0.8f - b.marsh * 0.7f - b.forest * 0.45f, 0.0f, 1.0f);
    return b;
}

bool isNearWaterSource(const WorldData& world, float x, float z, bool& outIsWell) {
    outIsWell = false;
    // Wells
    for (uint32_t i = 0; i < world.wellCount; ++i) {
        float dx = x - world.wells[i].pos.x;
        float dz = z - world.wells[i].pos.z;
        if (dx * dx + dz * dz < 4.5f * 4.5f) {
            outIsWell = true;
            return true;
        }
    }
    // River / clear stream / waterfall lagoon / pond
    float wy = 0.0f, bankDist = 100.0f;
    if (isInRiver(x, z, wy, bankDist) && bankDist < 4.5f) return true;
    float dLag = m_sqrtf((x + 178.0f) * (x + 178.0f) + (z + 158.0f) * (z + 158.0f));
    if (dLag < 19.5f) return true;
    float dMarsh = m_sqrtf((x + 132.0f) * (x + 132.0f) + (z - 122.0f) * (z - 122.0f));
    if (dMarsh < 22.0f) return true;
    return false;
}

bool isGrassAllowed(float x, float z) {
    if (m_fabsf(x) > 250.0f || m_fabsf(z) > 250.0f) return false;
    bool hasWater = false;
    float wl = waterLevelAt(x, z, hasWater);
    float h = terrainHeight(x, z);
    if (hasWater && h < wl + 0.35f) return false;
    Vec3 n = terrainNormal(x, z);
    if (n.y < 0.80f) return false;
    if (h > 44.0f) return false;
    if (trailMask(x, z) > 0.52f) return false;
    // Clear small dirt apron right inside cottages & well centers
    for (int i = 1; i < kFlatSiteCount; ++i) {
        if (i == 6 || i == 7 || i == 11) continue; // keep lush grass around marsh, lagoon, forest shrine
        float dx = x - kFlatSites[i].x;
        float dz = z - kFlatSites[i].z;
        if (dx * dx + dz * dz < 6.0f * 6.0f) return false;
    }
    return true;
}

float getCutFactor(const WorldData& world, float x, float z) {
    int gx = static_cast<int>((x + CUT_WORLD_SPAN * 0.5f) / CUT_CELL_SIZE);
    int gz = static_cast<int>((z + CUT_WORLD_SPAN * 0.5f) / CUT_CELL_SIZE);
    if (gx < 0 || gz < 0 || gx >= CUT_GRID_RES || gz >= CUT_GRID_RES) return 0.0f;
    return world.cutGrid[gz * CUT_GRID_RES + gx] ? 1.0f : 0.0f;
}

void cutGrassCone(WorldData& world, const Vec3& origin, const Vec3& forward, float radius, float cosHalfAngle, uint32_t& outCutCells) {
    outCutCells = 0;
    Vec2 fwd{forward.x, forward.z};
    float fl = fwd.len();
    if (fl > 1e-4f) { fwd.x /= fl; fwd.y /= fl; }
    else { fwd = {0.0f, -1.0f}; }

    int minX = m_clampi(static_cast<int>((origin.x - radius + CUT_WORLD_SPAN * 0.5f) / CUT_CELL_SIZE), 0, CUT_GRID_RES - 1);
    int maxX = m_clampi(static_cast<int>((origin.x + radius + CUT_WORLD_SPAN * 0.5f) / CUT_CELL_SIZE), 0, CUT_GRID_RES - 1);
    int minZ = m_clampi(static_cast<int>((origin.z - radius + CUT_WORLD_SPAN * 0.5f) / CUT_CELL_SIZE), 0, CUT_GRID_RES - 1);
    int maxZ = m_clampi(static_cast<int>((origin.z + radius + CUT_WORLD_SPAN * 0.5f) / CUT_CELL_SIZE), 0, CUT_GRID_RES - 1);

    for (int gz = minZ; gz <= maxZ; ++gz) {
        float cz = (gz + 0.5f) * CUT_CELL_SIZE - CUT_WORLD_SPAN * 0.5f;
        for (int gx = minX; gx <= maxX; ++gx) {
            float cx = (gx + 0.5f) * CUT_CELL_SIZE - CUT_WORLD_SPAN * 0.5f;
            float dx = cx - origin.x;
            float dz = cz - origin.z;
            float d = m_sqrtf(dx * dx + dz * dz);
            if (d > radius) continue;
            if (d > 0.6f) {
                float dp = (dx * fwd.x + dz * fwd.y) / d;
                if (dp < cosHalfAngle) continue;
            }
            if (!isGrassAllowed(cx, cz)) continue;
            uint8_t& cell = world.cutGrid[gz * CUT_GRID_RES + gx];
            if (cell == 0) {
                cell = 1;
                ++outCutCells;
            }
        }
    }
}

void populateWorld(WorldData& world) {
    memset(world.cutGrid, 0, sizeof(world.cutGrid));
    world.zoneCount = 0;
    world.buildingCount = 0;
    world.wellCount = 0;
    world.treeCount = 0;
    world.rockCount = 0;
    world.chestCount = 0;
    world.pickupCount = 0;
    world.animalCount = 0;
    world.npcCount = 0;
    world.waterBodyCount = 0;
    world.updraftCount = 0;

    Rng rng;
    rng.seed(20261229u);

    auto addZone = [&](const char* name, const char* sub, float x, float z, float r, bool disc = false) {
        if (world.zoneCount >= MAX_DISCOVERY_ZONES) return;
        world.zones[world.zoneCount++] = {name, sub, x, z, r, disc};
    };

    auto addBld = [&](BuildingKind k, float x, float z, float yaw, float scale, uint8_t var, uint8_t smoke, float collR, float yOff = 0.0f) {
        if (world.buildingCount >= MAX_BUILDINGS) return;
        float y = terrainHeight(x, z) + yOff;
        world.buildings[world.buildingCount++] = {k, {x, y, z}, yaw, scale, var, smoke, collR + 2.0f, collR};
    };

    auto addWell = [&](float x, float z) {
        float y = terrainHeight(x, z);
        if (world.wellCount < MAX_WELLS) world.wells[world.wellCount++] = {{x, y, z}, 1.35f};
        addBld(BLD_WELL, x, z, 0.2f, 1.0f, 0, 0, 1.25f);
    };

    auto addTree = [&](TreeKind k, float x, float z, float s) {
        if (world.treeCount >= MAX_TREES) return;
        world.trees[world.treeCount++] = {k, {x, terrainHeight(x, z) - 0.15f, z}, rng.range(0.0f, TWO_PI), s, 2, 0, 0.0f, 0.0f, 0.0f};
    };

    auto addRock = [&](float x, float z, float sx, float sy, float sz, uint8_t var, float yaw = -1.0f) {
        if (world.rockCount >= MAX_ROCKS) return;
        float ry = yaw < 0.0f ? rng.range(0.0f, TWO_PI) : yaw;
        world.rocks[world.rockCount++] = {{x, terrainHeight(x, z) - sy * 0.25f, z}, ry, sx, sy, sz, var};
    };

    auto addChest = [&](float x, float z, float yaw, bool buried, LootEntry l0, LootEntry l1 = {ITEM_NONE, COL_NONE, 0}, LootEntry l2 = {ITEM_NONE, COL_NONE, 0}, float scale = 1.0f, uint8_t goldSparkle = 0) {
        if (world.chestCount >= MAX_CHESTS) return;
        Chest c{};
        c.pos = {x, terrainHeight(x, z), z};
        c.yaw = yaw;
        c.state = buried ? CHEST_BURIED : CHEST_CLOSED;
        c.digProgress = buried ? 0.0f : 1.0f;
        c.lidAngle = 0.0f;
        c.loot[0] = l0; c.lootCount = 1;
        if (l1.kind != ITEM_NONE) c.loot[c.lootCount++] = l1;
        if (l2.kind != ITEM_NONE) c.loot[c.lootCount++] = l2;
        c.shimmerPhase = static_cast<uint8_t>(rng.rangeInt(0, 255));
        c.scale = scale;
        c.goldSparkle = goldSparkle;
        world.chests[world.chestCount++] = c;
    };

    auto addPickup = [&](ToolId t, float x, float z, float yaw) {
        if (world.pickupCount >= MAX_PICKUPS) return;
        world.pickups[world.pickupCount++] = {t, {x, terrainHeight(x, z), z}, yaw, false};
    };

    auto addNpc = [&](NpcKind k, const char* name, const char* greet, float x, float z, float yaw, uint8_t var) {
        if (world.npcCount >= MAX_NPCS) return;
        world.npcs[world.npcCount++] = {k, name, greet, {x, terrainHeight(x, z), z}, yaw, yaw, 0.0f, rng.range(0.0f, TWO_PI), var};
    };

    auto addAnimal = [&](AnimalKind k, float x, float z, float wanderR, uint8_t var) {
        if (world.animalCount >= MAX_ANIMALS) return;
        float y = terrainHeight(x, z);
        if (k == ANIMAL_BUTTERFLY) y += rng.range(1.2f, 3.0f);
        bool hasW = false;
        float wl = waterLevelAt(x, z, hasW);
        if (k == ANIMAL_FROG && hasW) y = m_maxf(y, wl + 0.05f);
        world.animals[world.animalCount++] = {
            k, {x, y, z}, {x, y, z}, rng.range(0.0f, TWO_PI), 0.0f, rng.range(0.0f, TWO_PI),
            rng.range(0.5f, 3.5f), rng.range(0.0f, TWO_PI), 0.0f, wanderR, var, 0, false, false, 0.0f, 0.0f, false
        };
    };

    // 14 named discoverable areas
    addZone("Solängskullen",       "En solig kulle mitt på ängen",                   0.0f,    0.0f, 22.0f, true);
    addZone("Vindbrunnens Gård",   "Stuga med stenbrunn och trädgård",             -54.0f,  -64.0f, 26.0f);
    addZone("Skogshuggarens Glänta","Vedskjul och gamla ekar",                      66.0f,  -48.0f, 26.0f);
    addZone("Eko-ruinen",          "Övervuxna stenar från forna dar",              -42.0f,   48.0f, 24.0f);
    addZone("Spegelbäcken",        "Klar bäck med träbro och grodor",               32.0f,   34.0f, 26.0f);
    addZone("Gnomernas Glänta",    "Små stugor bland blommor och fjärilar",        138.0f, -108.0f, 28.0f);
    addZone("Silverforsen",        "Brusande fors och gammal kvarnstuga",          108.0f,   72.0f, 30.0f);
    addZone("Smaragdträsket",      "Lugnt träsk fyllt av grodors sång",           -132.0f,  122.0f, 36.0f);
    addZone("Silverfallet",        "Högt vattenfall med klar lagun",              -178.0f, -158.0f, 36.0f);
    addZone("Djupskymningsgruvan", "Gruvgång i berget med kristaller",             210.0f,   12.0f, 32.0f);
    addZone("Stenvalvet",          "Storslagen stenbåge över dalen",               156.0f, -224.0f, 34.0f);
    addZone("Dimskogen",           "Djup granskog där vargar och björnar strövar",-188.0f,   22.0f, 40.0f);
    addZone("Trollbron",           "Stenbro över klyftan",                         -62.0f, -218.0f, 28.0f);
    addZone("Gyllene Toppen",      "Högsta utsiktsplatsen mot horisonten",         245.0f, -238.0f, 32.0f);

    // Landmarks & spawn
    world.spawnPos = {0.0f, terrainHeight(0.0f, 0.0f), 0.0f};
    world.heroTreePos = {0.4f, terrainHeight(0.4f, 2.8f) - 0.2f, 2.8f};
    world.waterfallTop = {-192.0f, 38.5f, -172.0f};
    world.waterfallBottom = {-179.0f, 10.6f, -159.0f};
    world.minePos = {216.0f, terrainHeight(216.0f, 12.0f), 12.0f};

    // Hero starting oak tree (knight naps right underneath it!)
    world.trees[world.treeCount++] = {TREE_HERO_OAK, world.heroTreePos, 0.6f, 1.55f, 99, 0, 0.0f, 0.0f, 0.0f};

    // Water bodies for rendering
    world.waterBodies[world.waterBodyCount++] = {{-132.0f, 5.25f, 122.0f}, 21.0f, 20.0f, 5.25f, 0};
    world.waterBodies[world.waterBodyCount++] = {{-178.0f, 10.6f, -158.0f}, 16.0f, 15.0f, 10.6f, 1};

    // Buildings across the valley
    // Vindbrunnens Gård (-54, -64)
    addBld(BLD_COTTAGE, -57.0f, -67.0f, 0.6f, 1.05f, 0, 1, 4.2f);
    addWell(-48.5f, -60.5f);
    addBld(BLD_FENCE, -47.0f, -69.0f, 0.55f, 1.0f, 0, 0, 1.0f);
    addBld(BLD_LANTERN_POST, -50.5f, -63.0f, 0.3f, 1.0f, 0, 0, 0.4f);

    // Skogshuggarens Glänta (66, -48)
    addBld(BLD_COTTAGE, 69.0f, -51.0f, -0.95f, 1.0f, 1, 1, 4.0f);
    addBld(BLD_CHOPPING_BLOCK, 61.5f, -45.5f, 0.4f, 1.0f, 0, 0, 0.7f);
    addBld(BLD_LANTERN_POST, 63.0f, -48.5f, 0.0f, 1.0f, 0, 0, 0.4f);

    // Eko-ruinen (-42, 48)
    addBld(BLD_RUIN_ARCH, -42.0f, 48.0f, 0.35f, 1.15f, 0, 0, 1.4f);
    addBld(BLD_RUIN_PILLAR, -47.5f, 46.0f, 0.1f, 1.1f, 0, 0, 0.9f);
    addBld(BLD_RUIN_PILLAR, -36.8f, 51.0f, 0.8f, 0.85f, 1, 0, 0.9f);

    // Spegelbäcken bridge over stream
    float brZ = 34.0f;
    float brX = riverCenterX(brZ);
    float brY = riverWaterHeight(brZ) + 0.55f;
    world.buildings[world.buildingCount++] = {BLD_BRIDGE_WOOD, {brX, brY, brZ}, 0.14f, 1.25f, 0, 0, 4.0f, 0.0f};

    // Gnomernas Glänta (138, -108)
    addBld(BLD_COTTAGE, 141.0f, -112.0f, -0.45f, 0.78f, 2, 1, 3.3f);
    addBld(BLD_COTTAGE, 132.0f, -105.0f, 0.85f, 0.72f, 2, 1, 3.0f);
    addWell(137.0f, -102.0f);
    addBld(BLD_LANTERN_POST, 136.0f, -109.0f, 0.0f, 0.85f, 0, 0, 0.4f);

    // Silverforsen mill cabin (108, 72)
    addBld(BLD_MILL_CABIN, 108.0f, 72.0f, -1.2f, 1.15f, 1, 1, 4.6f);
    addBld(BLD_LANTERN_POST, 102.0f, 71.0f, 0.0f, 1.0f, 0, 0, 0.4f);

    // Smaragdträsket reed hut (-132, 122)
    addBld(BLD_COTTAGE, -114.0f, 118.0f, -1.5f, 0.85f, 0, 1, 3.5f);
    addBld(BLD_LANTERN_POST, -119.0f, 119.5f, 0.0f, 1.0f, 0, 0, 0.4f);

    // Silverfallet cliffside cabin (-178, -158)
    addBld(BLD_COTTAGE, -162.0f, -148.0f, -2.1f, 0.95f, 1, 1, 3.8f);
    addBld(BLD_LANTERN_POST, -167.0f, -151.0f, 0.0f, 1.0f, 0, 0, 0.4f);

    // Djupskymningsgruvan mine entrance (210, 12)
    addBld(BLD_MINE_ENTRANCE, 214.0f, 12.0f, -HALF_PI, 1.25f, 0, 0, 2.2f);
    addBld(BLD_LANTERN_POST, 206.0f, 8.5f, 0.0f, 1.0f, 0, 0, 0.4f);
    addBld(BLD_LANTERN_POST, 206.0f, 15.5f, 0.0f, 1.0f, 0, 0, 0.4f);

    // Stenvalvet natural stone arch (156, -224)
    addBld(BLD_STONE_ARCH, 156.0f, -224.0f, 0.45f, 1.35f, 0, 0, 2.0f, -1.0f);

    // Dimskogen forest shrine (-188, 22)
    addBld(BLD_SHRINECAIRN, -188.0f, 22.0f, 0.2f, 1.2f, 0, 0, 1.5f);
    addBld(BLD_RUIN_PILLAR, -193.0f, 20.0f, 0.4f, 0.9f, 0, 0, 0.8f);
    addBld(BLD_RUIN_PILLAR, -183.0f, 25.0f, 1.2f, 0.9f, 1, 0, 0.8f);

    // Trollbron stone bridge (-62, -218)
    float tbX = riverCenterX(-218.0f);
    float tbY = riverWaterHeight(-218.0f) + 1.0f;
    world.buildings[world.buildingCount++] = {BLD_BRIDGE_STONE, {tbX, tbY, -218.0f}, 0.14f, 1.4f, 0, 0, 4.0f, 0.0f};
    addBld(BLD_LANTERN_POST, tbX - 7.0f, -214.0f, 0.0f, 1.0f, 0, 0, 0.4f);

    // Gyllene Toppen summit cairn
    addBld(BLD_SHRINECAIRN, 245.0f, -238.0f, 0.0f, 1.45f, 1, 0, 1.7f);

    // 3 Slow Glittering Updrafts ("uppåtvindar") with Grand Gold-Sparking Chests at their base!
    world.updrafts[world.updraftCount++] = {{-148.0f, terrainHeight(-148.0f,  -36.0f),  -36.0f}, 5.5f, 56.0f};
    world.updrafts[world.updraftCount++] = {{ -52.0f, terrainHeight( -52.0f, -255.0f), -255.0f}, 5.5f, 56.0f};
    world.updrafts[world.updraftCount++] = {{ 188.0f, terrainHeight( 188.0f, -148.0f), -148.0f}, 5.5f, 56.0f};
    addChest(-148.0f,  -36.0f, 1.35f, false, {ITEM_JEWELRY, COL_GOLD, 3},   {ITEM_CRYSTAL, COL_GOLD, 4},   {ITEM_CRYSTAL, COL_CYAN, 3},   1.72f, 1);
    addChest( -52.0f, -255.0f, 0.85f, false, {ITEM_JEWELRY, COL_SILVER, 3}, {ITEM_CRYSTAL, COL_BLUE, 4},   {ITEM_CRYSTAL, COL_PURPLE, 3}, 1.72f, 1);
    addChest( 188.0f, -148.0f, -0.4f, false, {ITEM_CRYSTAL, COL_RED, 3},    {ITEM_JEWELRY, COL_GOLD, 3},   {ITEM_CRYSTAL, COL_GREEN, 3},  1.72f, 1);

    // Overgrown Foreground Mossy Relic framing the left of the opening western vista (bild.png!)
    addBld(BLD_ANCIENT_RELIC, -15.5f, 6.2f, 1.15f, 1.12f, 0, 0, 1.4f, -0.15f);
    // Flanking foreground moss boulders & lush painterly bushes
    addBld(BLD_BUSH, -13.2f, 7.6f, 0.2f, 1.25f, 0, 0, 0.6f, -0.1f);
    addBld(BLD_BUSH, -17.4f, 4.8f, 1.4f, 1.05f, 1, 0, 0.6f, -0.1f);
    addBld(BLD_BUSH, -19.0f, -9.8f, 2.2f, 1.30f, 0, 0, 0.7f, -0.1f);
    addBld(BLD_BUSH, -22.5f, -11.4f, 0.8f, 1.05f, 1, 0, 0.6f, -0.1f);

    // Scatter ~65 lush painterly bushes around cottages, ruins, boulders, and hillside edges
    for (int i = 0; i < 62; ++i) {
        float bx = rng.range(-230.0f, 210.0f);
        float bz = rng.range(-210.0f, 190.0f);
        if (m_sqrtf(bx * bx + bz * bz) < 11.0f) continue;
        if (trailMask(bx, bz) > 0.35f) continue;
        bool hasW = false;
        waterLevelAt(bx, bz, hasW);
        if (hasW) continue;
        if (terrainHeight(bx, bz) > 36.0f) continue;
        addBld(BLD_BUSH, bx, bz, rng.range(0.0f, TWO_PI), rng.range(0.85f, 1.65f), static_cast<uint8_t>(i % 2), 0, 0.0f, -0.12f);
    }

    // Extra secluded cottage on a distant hill so vista looks alive
    addBld(BLD_COTTAGE, -98.0f, -18.0f, 1.2f, 0.95f, 0, 1, 3.8f);
    addWell(-92.0f, -13.0f);

    // World Tool Pickups
    addPickup(TOOL_SWORD, -18.0f, -22.0f, 0.6f);  // Near sunlit meadow stone downhill from Solängskullen
    addPickup(TOOL_AXE,    61.5f, -43.5f, 0.2f);  // Right beside Skogshuggarens Glänta chopping block
    addPickup(TOOL_MUG,   -49.5f, -58.8f, 0.9f);  // Right beside Vindbrunnens Gård stone well

    // Friendly NPCs near cottages & landmarks (ZERO enemies!)
    addNpc(NPC_HUMAN, "Anna",   "Hej riddare! Muggen vid brunnen går att fylla med klart vatten.", -52.0f, -61.5f, 0.9f, 0);
    addNpc(NPC_HUMAN, "Björn",  "Välkommen! Ta gärna yxan vid huggkubben om du vill hugga ner träd.", 63.0f, -47.0f, -0.7f, 1);
    addNpc(NPC_GNOME, "Pelle",  "God dag! Fjärilarna älskar våra blommor i gläntan.", 135.5f, -108.5f, -0.5f, 0);
    addNpc(NPC_GNOME, "Tilda",  "Hej! Det glimmar kristaller under stenar och kullar.", 139.0f, -103.5f, -0.2f, 1);
    addNpc(NPC_HUMAN, "Astrid", "Silverforsen sjunger vackert idag, tycker du inte?", 102.5f, 68.5f, -1.3f, 2);
    addNpc(NPC_GNOME, "Kotte",  "Psst! Grodorna vid Smaragdträsket sjunger bäst i solsken.", -116.5f, 121.0f, -1.5f, 2);
    addNpc(NPC_TROLL, "Mossa",  "Goddag lilla vän! Silverfallet ger frid i själen.", -165.5f, -152.5f, -2.0f, 0);
    addNpc(NPC_HUMAN, "Erik",   "Välkommen till Djupskymningsgruvan! Se upp för glittrande fynd.", 208.0f, 12.0f, -HALF_PI, 1);
    addNpc(NPC_TROLL, "Klippa", "Hej vandrare! Bron håller för både riddare och häst.", tbX - 9.0f, -216.0f, 0.8f, 1);
    addNpc(NPC_HUMAN, "Signe",  "Skönt att se en snäll riddare på kullen idag!", -94.0f, -16.0f, 1.1f, 0);

    // Hidden Treasure Chests (mix of buried & visible, with colored crystals, pinecones, jewelry, curios)
    addChest( -10.5f, -15.5f, 0.4f, true,  {ITEM_CRYSTAL, COL_BLUE, 2},   {ITEM_PINECONE, COL_BROWN, 1});
    addChest(  22.0f, -18.0f, 1.1f, false, {ITEM_CRYSTAL, COL_GOLD, 1},   {ITEM_JEWELRY, COL_GOLD, 1});
    addChest( -62.5f, -68.5f, 0.5f, true,  {ITEM_JEWELRY, COL_SILVER, 1}, {ITEM_CRYSTAL, COL_GREEN, 2});
    addChest(  74.0f, -54.0f, -0.8f,true,  {ITEM_PINECONE, COL_BROWN, 3}, {ITEM_CRYSTAL, COL_RED, 1});
    addChest( -44.0f,  52.0f, 0.3f, false, {ITEM_CRYSTAL, COL_PURPLE, 2}, {ITEM_JEWELRY, COL_BLUE, 1});
    addChest(  39.0f,  42.0f, -0.5f,true,  {ITEM_CURIO, COL_CYAN, 1},     {ITEM_CRYSTAL, COL_CYAN, 2});
    addChest( 144.0f, -114.0f,0.7f, true,  {ITEM_JEWELRY, COL_PINK, 1},   {ITEM_CRYSTAL, COL_PINK, 2});
    addChest( 130.0f, -98.0f, 1.5f, false, {ITEM_CURIO, COL_GOLD, 1},     {ITEM_PINECONE, COL_BROWN, 2});
    addChest( 112.0f,  76.0f, -1.1f,true,  {ITEM_CRYSTAL, COL_BLUE, 3},   {ITEM_JEWELRY, COL_SILVER, 1});
    addChest(-135.0f, 108.0f, 0.1f, true,  {ITEM_CRYSTAL, COL_GREEN, 3},  {ITEM_CURIO, COL_GREEN, 1});
    addChest(-110.0f, 124.0f, -1.6f,false, {ITEM_JEWELRY, COL_GOLD, 1},   {ITEM_CRYSTAL, COL_CYAN, 1});
    addChest(-170.0f, -146.0f,2.2f, false, {ITEM_CRYSTAL, COL_CYAN, 3},   {ITEM_JEWELRY, COL_CYAN, 1});
    addChest(-188.0f, -162.0f,0.6f, true,  {ITEM_CURIO, COL_SILVER, 1},   {ITEM_CRYSTAL, COL_BLUE, 2});
    addChest( 218.0f,  12.0f, -1.5f,false, {ITEM_CRYSTAL, COL_PURPLE, 3}, {ITEM_CRYSTAL, COL_RED, 2}, {ITEM_JEWELRY, COL_GOLD, 1});
    addChest( 203.0f,  18.0f, 0.9f, true,  {ITEM_CRYSTAL, COL_GOLD, 2},   {ITEM_CURIO, COL_RED, 1});
    addChest( 158.0f, -226.0f,0.4f, false, {ITEM_JEWELRY, COL_GOLD, 2},   {ITEM_CRYSTAL, COL_GOLD, 2});
    addChest( 148.0f, -214.0f,1.2f, true,  {ITEM_CRYSTAL, COL_PINK, 2},   {ITEM_PINECONE, COL_BROWN, 2});
    addChest(-190.0f,  26.0f, 0.3f, false, {ITEM_CRYSTAL, COL_GREEN, 2},  {ITEM_PINECONE, COL_BROWN, 3});
    addChest(-176.0f,  35.0f, -0.4f,true,  {ITEM_JEWELRY, COL_PURPLE, 1}, {ITEM_CRYSTAL, COL_PURPLE, 2});
    addChest( -72.0f, -222.0f,0.9f, true,  {ITEM_CURIO, COL_GOLD, 1},     {ITEM_CRYSTAL, COL_RED, 2});
    addChest( 245.0f, -234.0f,0.2f, false, {ITEM_JEWELRY, COL_GOLD, 3},   {ITEM_CRYSTAL, COL_GOLD, 3}, {ITEM_CRYSTAL, COL_CYAN, 2});
    addChest(  -8.0f,  72.0f, 1.4f, true,  {ITEM_CRYSTAL, COL_RED, 2},    {ITEM_CURIO, COL_BROWN, 1});
    addChest(  88.0f,   8.0f, -0.6f,true,  {ITEM_CRYSTAL, COL_BLUE, 2},   {ITEM_PINECONE, COL_BROWN, 2});
    addChest(-102.0f, -24.0f, 1.1f, true,  {ITEM_JEWELRY, COL_PINK, 1},   {ITEM_CURIO, COL_SILVER, 1});
    addChest(  18.0f, -124.0f,0.0f, true,  {ITEM_CRYSTAL, COL_GREEN, 2},  {ITEM_CRYSTAL, COL_GREEN, 1});
    addChest(  52.0f,  112.0f,-0.9f,true,  {ITEM_CRYSTAL, COL_PURPLE, 2}, {ITEM_PINECONE, COL_BROWN, 2});

    // Foreground & hillside rocks echoing bild.png
    addRock(  -8.5f,  -8.5f, 2.8f, 1.4f, 2.2f, 0, 0.55f);
    addRock(  -5.5f,  -7.2f, 1.3f, 0.9f, 1.1f, 1, 1.8f);
    addRock(  12.0f, -14.0f, 2.3f, 1.2f, 1.8f, 2, 0.2f);
    addRock( -20.5f, -21.0f, 2.1f, 1.5f, 1.8f, 0, 1.1f); // Rock beside starter sword
    addRock( -34.0f, -38.0f, 4.2f, 2.6f, 3.4f, 1, 0.7f);
    addRock(  42.0f, -28.0f, 3.6f, 2.0f, 2.8f, 2, 2.1f);
    addRock( -24.0f,  26.0f, 3.0f, 1.9f, 2.4f, 0, 1.4f);

    // Scatter scenic boulders across the valley & foothills
    for (int i = 0; i < 240; ++i) {
        float x = rng.range(-300.0f, 300.0f);
        float z = rng.range(-300.0f, 300.0f);
        if (m_sqrtf(x * x + z * z) < 15.0f) continue;
        bool hasW = false;
        waterLevelAt(x, z, hasW);
        if (hasW) continue;
        bool nearFlat = false;
        for (int s = 1; s < kFlatSiteCount; ++s) {
            float dx = x - kFlatSites[s].x, dz = z - kFlatSites[s].z;
            if (dx * dx + dz * dz < 11.0f * 11.0f) { nearFlat = true; break; }
        }
        if (nearFlat) continue;
        float sc = rng.range(1.1f, 4.4f);
        if (terrainHeight(x, z) > 28.0f) sc *= 1.45f;
        addRock(x, z, sc * rng.range(0.9f, 1.3f), sc * rng.range(0.55f, 1.0f), sc * rng.range(0.8f, 1.25f), static_cast<uint8_t>(rng.rangeInt(0, 2)));
    }

    // Curated dramatic silhouette pines framing western vista (leaving trail & Dueling Peaks open!)
    addTree(TREE_PINE, -26.0f, -18.0f, 1.35f);
    addTree(TREE_PINE, -32.0f,  15.0f, 1.45f);
    addTree(TREE_PINE, -38.0f,  19.0f, 1.20f);
    addTree(TREE_PINE,  28.0f, -22.0f, 1.25f);
    addTree(TREE_PINE,  33.0f, -19.0f, 1.05f);
    addTree(TREE_PINE,  36.0f, -27.0f, 1.40f);
    addTree(TREE_PINE,  42.0f, -21.0f, 1.15f);
    addTree(TREE_OAK,  -31.0f, -40.0f, 1.15f);
    addTree(TREE_OAK,  -26.0f,  16.0f, 1.10f);
    addTree(TREE_OAK,   19.0f,  18.0f, 1.00f);

    // Scatter choppable Pine & Oak trees across meadows & forests
    int attempts = 0;
    while (world.treeCount < 420 && attempts < 2400) {
        ++attempts;
        float x = rng.range(-290.0f, 290.0f);
        float z = rng.range(-290.0f, 290.0f);
        float dSpawn = m_sqrtf(x * x + z * z);
        if (dSpawn < 22.0f) continue;
        if (trailMask(x, z) > 0.25f) continue;

        bool hasW = false;
        waterLevelAt(x, z, hasW);
        if (hasW) continue;

        float h = terrainHeight(x, z);
        if (h > 42.0f) continue;
        Vec3 n = terrainNormal(x, z);
        if (n.y < 0.78f) continue;

        // Avoid crowding building pads
        bool blocked = false;
        for (uint32_t b = 0; b < world.buildingCount; ++b) {
            if (world.buildings[b].kind == BLD_BUSH) continue;
            float dx = x - world.buildings[b].pos.x;
            float dz = z - world.buildings[b].pos.z;
            if (dx * dx + dz * dz < (world.buildings[b].flatRadius + 2.5f) * (world.buildings[b].flatRadius + 2.5f)) {
                blocked = true; break;
            }
        }
        if (blocked) continue;

        BiomeSample bs = sampleBiome(x, z);
        float chance = 0.16f + bs.forest * 0.78f - bs.marsh * 0.12f;
        if (rng.next01() > chance) continue;

        // Avoid overlapping nearby trees
        bool overlap = false;
        for (uint32_t t = 0; t < world.treeCount; ++t) {
            float dx = x - world.trees[t].pos.x;
            float dz = z - world.trees[t].pos.z;
            if (dx * dx + dz * dz < 4.5f * 4.5f) { overlap = true; break; }
        }
        if (overlap) continue;

        TreeKind kind = (bs.forest > 0.45f || h > 21.0f || rng.next01() < 0.58f) ? TREE_PINE : TREE_OAK;
        addTree(kind, x, z, rng.range(0.85f, 1.48f));
    }

    // Wild Horses (meadows & hills — mountable +60 speed!)
    // Place a scenic pinto horse right along the sunlit western trail in the opening vista!
    addAnimal(ANIMAL_HORSE, -18.0f, -5.0f, 18.0f, 0);
    addAnimal(ANIMAL_HORSE,  16.0f, -26.0f, 24.0f, 1);
    addAnimal(ANIMAL_HORSE, -26.0f, -34.0f, 24.0f, 2);
    const float horseHerds[4][2] = {{45.0f, -85.0f}, {-85.0f, 40.0f}, {90.0f, -18.0f}, {20.0f, 115.0f}};
    for (int g = 0; g < 4; ++g) {
        for (int i = 0; i < 3; ++i) {
            addAnimal(ANIMAL_HORSE, horseHerds[g][0] + rng.range(-14.0f, 14.0f), horseHerds[g][1] + rng.range(-14.0f, 14.0f), 28.0f, static_cast<uint8_t>((g + i) % 4));
        }
    }

    // Wild Wolves (forests & rocky ridges — mountable +60 speed!)
    const float wolfSpots[10][2] = {
        {-155.0f, 15.0f}, {-175.0f, 38.0f}, {-198.0f, 12.0f}, {-142.0f, -45.0f},
        { 148.0f, -55.0f}, { 168.0f, -148.0f}, { 98.0f, -145.0f},
        { -92.0f, -148.0f}, { 182.0f, 52.0f}, { -48.0f, 118.0f}
    };
    for (int i = 0; i < 10; ++i) {
        addAnimal(ANIMAL_WOLF, wolfSpots[i][0], wolfSpots[i][1], 32.0f, static_cast<uint8_t>(i % 2));
    }

    // Wild Bears (deep forest & mountain clearings — mountable +60 speed!)
    const float bearSpots[6][2] = {
        {-195.0f, 48.0f}, {-215.0f, -18.0f}, { 172.0f, -88.0f},
        { -135.0f, -185.0f}, { 195.0f, -185.0f}, { 128.0f, 128.0f}
    };
    for (int i = 0; i < 6; ++i) {
        addAnimal(ANIMAL_BEAR, bearSpots[i][0], bearSpots[i][1], 28.0f, static_cast<uint8_t>(i % 2));
    }

    // Frogs (streams, rapids & Smaragdträsket marsh)
    for (int i = 0; i < 12; ++i) {
        float ang = rng.range(0.0f, TWO_PI);
        float rad = rng.range(10.0f, 22.0f);
        addAnimal(ANIMAL_FROG, -132.0f + m_cosf(ang) * rad, 122.0f + m_sinf(ang) * rad, 8.0f, static_cast<uint8_t>(i % 3));
    }
    for (int i = 0; i < 12; ++i) {
        float z = rng.range(-180.0f, 120.0f);
        float side = (i & 1) ? 1.0f : -1.0f;
        float x = riverCenterX(z) + side * (riverHalfWidth(z) + rng.range(0.2f, 2.5f));
        addAnimal(ANIMAL_FROG, x, z, 7.0f, static_cast<uint8_t>(i % 3));
    }

    // Butterflies (open meadows, cottage gardens, forest glades)
    const float bfCenters[7][2] = {
        {0.0f, -6.0f}, {-51.0f, -62.0f}, {64.0f, -46.0f},
        {136.0f, -106.0f}, {-42.0f, 48.0f}, {-165.0f, -150.0f}, {-188.0f, 22.0f}
    };
    for (int g = 0; g < 7; ++g) {
        int cnt = (g == 0 || g == 3) ? 8 : 5;
        for (int i = 0; i < cnt; ++i) {
            addAnimal(ANIMAL_BUTTERFLY,
                bfCenters[g][0] + rng.range(-12.0f, 12.0f),
                bfCenters[g][1] + rng.range(-12.0f, 12.0f),
                12.0f, static_cast<uint8_t>(rng.rangeInt(0, 3)));
        }
    }
}

} // namespace ra
