#pragma once
#include "core.hpp"
#include "math.hpp"
#include "mesh_gen.hpp"

namespace ra {

static constexpr uint32_t MAX_INSTANCE_DATA = 6144;
static constexpr uint32_t MAX_GRASS_INSTANCES = 30000;
static constexpr uint32_t MAX_PARTICLES = 1600;
static constexpr uint32_t MAX_TERRAIN_DRAWS = 64;

struct FrameUniforms {
    float viewProj[16];
    float invViewProj[16];
    float lightViewProj[16];
    float camPos[4];
    float camRight[4];
    float camUp[4];
    float sunDir[4];
    float playerPos[4];
    float time;
    float aspect;
    float quality;
    float wakeFade;
    float sunScreen[4]; // xy = UV, z = facing strength, w = outdoor visibility
    float realmBlend;   // 0=Gröna dalen, 1=Glöddalen
    float caveFactor;   // 0=outside, 1=deep cave
    float volcanoGlow;  // 0=far, 1=right beside volcano
    float snowStorm;    // 0=calm, 1=howling summit blizzard
};
static_assert(sizeof(FrameUniforms) == 320, "FrameUniforms must be 320 bytes");

struct InstanceData {
    float model[16];
    float tint[4]; // rgb multiplier, a = shimmer boost
};

struct InstanceBatch {
    uint32_t meshId;
    uint32_t start;
    uint32_t count;
    uint32_t castShadow;
};

struct GrassInstance {
    float x, y, z, yaw;
    float scale, flower, cut, seed;
};

struct ParticleInstance {
    float x, y, z, size;
    float r, g, b, a;
};

struct ActiveParticle {
    Vec3 pos;
    Vec3 vel;
    float size;
    float growRate;
    float life;
    float maxLife;
    float r, g, b, a;
    float gravity;
};

struct Renderer {
    static constexpr uint32_t MAX_POINT_LIGHTS = 8;

    FrameUniforms uniforms{};
    float lightViewProjNear[16]{};
    float pointLights[MAX_POINT_LIGHTS * 4]{}; // xyz=world pos, w=radius
    uint32_t pointLightCount = 0;
    float waterBobber[4]{}; // xyz=jig/ripple pos, w=ripple strength

    uint32_t terrainDraws[MAX_TERRAIN_DRAWS];
    uint32_t terrainDrawCount = 0;
    uint32_t nearTerrainDraws[MAX_TERRAIN_DRAWS];
    uint32_t nearTerrainDrawCount = 0;

    InstanceBatch batches[MESH_COUNT];
    uint32_t batchCount = 0;

    InstanceData* instances = nullptr;
    uint32_t instanceCount = 0;

    GrassInstance* grass = nullptr;
    uint32_t grassCount = 0;
    uint32_t grassVersion = 0;
    Vec3 lastGrassFocus{1e9f, 0, 1e9f};
    Vec3 lastGrassCamPos{1e9f, 0, 1e9f};
    Vec2 lastGrassFwd{0, 0};
    float lastGrassQuality = -1.0f;
    uint32_t lastGrassCutVer = 0;
    uint32_t lastGrassRealm = 999u;

    ParticleInstance* particleOut = nullptr;
    uint32_t particleOutCount = 0;

    ActiveParticle* activeParticles = nullptr;
    uint32_t activeParticleCount = 0;

    // Temporary per-frame scratch list before sorting into batches
    struct PendingInstance {
        uint16_t meshId;
        uint8_t castShadow;
        uint8_t pad;
        InstanceData data;
    };
    PendingInstance* pending = nullptr;
    uint32_t pendingCount = 0;

    // Camera state passed to renderer
    Vec3 camPos{0, 22, 12};
    Vec3 camTarget{0, 18, 0};
    Vec3 camRight{1, 0, 0};
    Vec3 camUp{0, 1, 0};
    Vec3 sunDir{-0.72f, 0.44f, -0.53f};
    Mat4 viewProj{};
    Mat4 invViewProj{};
    Mat4 lightViewProj{};
    Frustum frustum{};
    float fovRad = 60.0f * DEG2RAD;
    float aspect = 16.0f / 9.0f;
    float time = 0.0f;
    float quality = 1.0f; // 0=low, 1=medium, 2=high
    float wakeFade = 1.0f;
    Rng particleRng;

    void init(Arena& arena);
    void beginFrame(const Vec3& camPos_, const Vec3& camTarget_, const Vec3& playerPos_, float aspect_, float time_, float quality_, float wakeFade_, float realmBlend_ = 0.0f, float caveFactor_ = 0.0f, float volcanoGlow_ = 0.0f, float snowStorm_ = 0.0f);
    void submitInstance(uint16_t meshId, const Mat4& model, const Vec3& tint = {1, 1, 1}, float shimmer = 0.0f, bool castShadow = true);
    void cullTerrain(const MeshLibrary& lib);
    void finalizeBatches();
    void streamGrass(const WorldData& world, const MeshLibrary& lib, const Vec3& focusPos, uint32_t cutVersion);

    void spawnParticle(const Vec3& pos, const Vec3& vel, float size, float life, const Vec3& col, float alpha, float gravity = 0.0f, float growRate = 0.0f);
    void updateParticles(float dt, const WorldData& world);
    void buildParticleOutput();
};

} // namespace ra
