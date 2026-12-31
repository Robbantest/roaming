#pragma once
#include "core.hpp"
#include "math.hpp"

namespace ra {

static constexpr float WORLD_SIZE = 1280.0f;
static constexpr float WORLD_HALF = 640.0f;
static constexpr int   CHUNK_GRID = 8;
static constexpr float CHUNK_SIZE = WORLD_SIZE / CHUNK_GRID; // 160m
static constexpr int   CUT_GRID_RES = 256;
static constexpr float CUT_WORLD_SPAN = 768.0f; // [-384, +384] dense playable center
static constexpr float CUT_CELL_SIZE = CUT_WORLD_SPAN / CUT_GRID_RES; // 3.0m

static constexpr int MAX_DISCOVERY_ZONES = 16;
static constexpr int MAX_BUILDINGS = 380;
static constexpr int MAX_WELLS = 8;
static constexpr int MAX_TREES = 900;
static constexpr int MAX_ROCKS = 420;
static constexpr int MAX_CHESTS = 36;
static constexpr int MAX_PICKUPS = 8;
static constexpr int MAX_ANIMALS = 148;
static constexpr int MAX_NPCS = 28;
static constexpr int MAX_DOCKS = 4;
static constexpr int MAX_SEAWEED = 180;
static constexpr int MAX_SHORE_PROPS = 760;

enum ItemKind : uint8_t {
    ITEM_NONE = 0,
    ITEM_CRYSTAL,
    ITEM_PINECONE,
    ITEM_JEWELRY,
    ITEM_CURIO,
    ITEM_SWORD,
    ITEM_AXE,
    ITEM_MUG,
    ITEM_GLIDER,
    ITEM_FISH
};

enum ToolId : uint8_t {
    TOOL_NONE = 0,
    TOOL_SWORD = 1,
    TOOL_AXE = 2,
    TOOL_MUG = 3,
    TOOL_GLIDER = 4
};

enum ColorId : uint8_t {
    COL_NONE = 0,
    COL_RED,
    COL_BLUE,
    COL_GREEN,
    COL_PURPLE,
    COL_GOLD,
    COL_CYAN,
    COL_PINK,
    COL_BROWN,
    COL_SILVER
};

enum BuildingKind : uint8_t {
    BLD_COTTAGE = 0,
    BLD_MILL_CABIN,
    BLD_WELL,
    BLD_BRIDGE_WOOD,
    BLD_BRIDGE_STONE,
    BLD_RUIN_PILLAR,
    BLD_RUIN_ARCH,
    BLD_MINE_ENTRANCE,
    BLD_STONE_ARCH,
    BLD_LANTERN_POST,
    BLD_CHOPPING_BLOCK,
    BLD_SHRINECAIRN,
    BLD_FENCE,
    BLD_ANCIENT_TOWER,
    BLD_ANCIENT_RELIC,
    BLD_BUSH,
    BLD_CAVE_TUNNEL,
    BLD_TROLL_COTTAGE,
    BLD_GLACIER_SPIRE,
    BLD_FISHING_DOCK,
    BLD_VIKING_MENHIR,
    BLD_FOREST_COTTAGE_A,
    BLD_FOREST_COTTAGE_B
};

enum TreeKind : uint8_t {
    TREE_PINE = 0,
    TREE_OAK = 1,
    TREE_HERO_OAK = 2,
    TREE_BIRCH = 3,
    TREE_ANCIENT_PINE = 4
};

enum AnimalKind : uint8_t {
    ANIMAL_HORSE = 0,
    ANIMAL_WOLF = 1,
    ANIMAL_BEAR = 2,
    ANIMAL_FROG = 3,
    ANIMAL_BUTTERFLY = 4,
    ANIMAL_DINO_TRICERATOPS = 5,
    ANIMAL_DINO_STEGOSAURUS = 6,
    ANIMAL_DINO_BRACHIOSAURUS = 7,
    ANIMAL_DINO_PARASAUROLOPHUS = 8
};

enum NpcKind : uint8_t {
    NPC_GNOME = 0,
    NPC_HUMAN = 1,
    NPC_TROLL = 2,
    NPC_GIANT = 3,
    NPC_VALHEIM_TROLL = 4
};

enum ChestState : uint8_t {
    CHEST_BURIED = 0,
    CHEST_CLOSED = 1,
    CHEST_OPEN   = 2
};

struct BiomeSample {
    float meadow = 0.0f;
    float forest = 0.0f;
    float rock = 0.0f;
    float sand = 0.0f;
    float marsh = 0.0f;
    float snow = 0.0f;
    float waterDepth = 0.0f;
    float ice = 0.0f;
    float volcano = 0.0f;
};

struct DiscoveryZone {
    const char* name;
    const char* subtitle;
    float x, z;
    float radius;
    bool discovered;
};

struct Building {
    BuildingKind kind;
    Vec3 pos;
    float yaw;
    float scale;
    uint8_t variant;
    uint8_t hasChimneySmoke;
    float flatRadius;
    float collRadius;
};

struct Well {
    Vec3 pos;
    float radius;
};

struct Tree {
    TreeKind kind;
    Vec3 pos;
    float yaw;
    float scale;
    uint8_t hp;
    uint8_t state; // 0=standing, 1=falling, 2=stump
    float fallTimer;
    float fallAngle;
    float shakeTimer;
};

struct Rock {
    Vec3 pos;
    float yaw;
    float sx, sy, sz;
    uint8_t variant;
    float pitch = 0.0f;
    float roll = 0.0f;
};

struct LootEntry {
    ItemKind kind;
    ColorId color;
    uint8_t count;
};

struct Chest {
    Vec3 pos;
    float yaw;
    ChestState state;
    float digProgress; // 0 buried -> 1 surfaced
    float lidAngle;    // 0 closed -> 1.85 rad open
    uint8_t lootCount;
    LootEntry loot[3];
    uint8_t shimmerPhase;
    float scale;
    uint8_t goldSparkle;
};

struct WorldPickup {
    ToolId tool;
    Vec3 pos;
    float yaw;
    bool collected;
};

struct Animal {
    AnimalKind kind;
    Vec3 pos;
    Vec3 home;
    float yaw;
    float speed;
    float targetYaw;
    float stateTimer;
    float animPhase;
    float hopHeight;
    float wanderRadius;
    uint8_t variant;
    uint8_t moving;
    bool mounted;
    bool tamed;
    float bond;
    float spookTimer;
    bool calledByWhistle;
};

struct Npc {
    NpcKind kind;
    const char* name;
    const char* greeting;
    Vec3 pos;
    float homeYaw;
    float yaw;
    float waveAmount;
    float wavePhase;
    uint8_t variant;
    Vec3 home{};
    float walkPhase = 0.0f;
    float patrolRadius = 0.0f;
    float patrolAngle = 0.0f;
    float moveSpeed = 0.0f;
};

struct Updraft {
    Vec3 pos;
    float radius;
    float height;
};

struct WaterBody {
    Vec3 pos;
    float rx, rz;
    float y;
    uint8_t kind; // 0=pond/marsh, 1=lagoon, 2=stream_seg
};

struct FishingDock {
    Vec3 pos;
    float yaw;
    Vec3 rodPos;
    Vec3 waterDir;
};

struct Seaweed {
    Vec3 pos;
    float yaw;
    float scale;
};

struct ShoreProp {
    Vec3 pos;
    float yaw;
    float scale;
    uint8_t kind; // 0 = lush forest fern cluster, 1 = smooth mossy river boulder cluster
};

struct WorldData {
    DiscoveryZone zones[MAX_DISCOVERY_ZONES];
    uint32_t zoneCount = 0;

    Building buildings[MAX_BUILDINGS];
    uint32_t buildingCount = 0;

    Well wells[MAX_WELLS];
    uint32_t wellCount = 0;

    Tree trees[MAX_TREES];
    uint32_t treeCount = 0;

    Rock rocks[MAX_ROCKS];
    uint32_t rockCount = 0;

    Chest chests[MAX_CHESTS];
    uint32_t chestCount = 0;

    WorldPickup pickups[MAX_PICKUPS];
    uint32_t pickupCount = 0;

    Animal animals[MAX_ANIMALS];
    uint32_t animalCount = 0;

    Npc npcs[MAX_NPCS];
    uint32_t npcCount = 0;

    WaterBody waterBodies[8];
    uint32_t waterBodyCount = 0;

    Updraft updrafts[4];
    uint32_t updraftCount = 0;

    FishingDock docks[MAX_DOCKS];
    uint32_t dockCount = 0;

    Seaweed seaweeds[MAX_SEAWEED];
    uint32_t seaweedCount = 0;

    ShoreProp shoreProps[MAX_SHORE_PROPS];
    uint32_t shorePropCount = 0;

    // Persistent sword-cut tall grass map (0=tall, 1=cut stubble)
    uint8_t cutGrid[CUT_GRID_RES * CUT_GRID_RES];
    uint32_t cutGridVersion = 1;

    // Special landmark coords
    Vec3 spawnPos;
    Vec3 heroTreePos;
    Vec3 waterfallTop;
    Vec3 waterfallBottom;
    Vec3 minePos;
    uint32_t realm = 0;
    Vec3 volcanoPos{};
    Vec3 everestSummit{};
    Vec3 caveEntryPos{};
};

// Analytic queries
void  setActiveRealm(uint32_t realm);
uint32_t getActiveRealm();
float riverCenterX(float z);
float riverHalfWidth(float z);
float riverWaterHeight(float z);
void  getRiverTerminalLake(uint32_t realm, int endIdx, float& outX, float& outZ, float& outRx, float& outRz, float& outWaterY);
float evalTerminalLakeNormDist(float x, float z, float cx, float cz, float rx, float rz);
bool  isInRiver(float x, float z, float& outWaterY, float& outBankDist);
bool  isInUpperSpring(float x, float z, float& outWaterY);
float mainTrailZ(uint32_t realm, float x);
float terrainHeight(float x, float z);
Vec3  terrainNormal(float x, float z);
BiomeSample sampleBiome(float x, float z);
float waterLevelAt(float x, float z, bool& outHasWater);
bool  isNearWaterSource(const WorldData& world, float x, float z, bool& outIsWell);
float trailMask(float x, float z);
bool  everestTrailEval(float x, float z, float& outDist, float& outY);
bool  isValidYetiSpot(float x, float z);
float volcanoMaskAt(float x, float z);
float twinPeakVolcanoCenterX();
float twinPeakEverestCenterX();
float realm1ColorBand(float x, float z);
float grassDensityAt(float x, float z);
float fastGrassDensityAt(float x, float z, float h, float ny);
float grassHeightScaleAt(float x, float z);
bool  isGrassAllowed(float x, float z);
float caveLocalZ(float lx);
void  getUpdraftSite(uint32_t realm, int idx, float& outX, float& outZ);
inline float bridgeHalfSpanLocal(BuildingKind k) {
    return (k == BLD_BRIDGE_WOOD) ? 8.2f : 8.8f;
}
inline float bridgeDeckHalfZLocal(BuildingKind k) {
    return (k == BLD_BRIDGE_WOOD) ? 2.15f : 2.60f;
}
inline float bridgeRailCenterZLocal(BuildingKind k) {
    return (k == BLD_BRIDGE_WOOD) ? 2.02f : 2.38f;
}
inline float bridgeRailHalfThickLocal(BuildingKind k) {
    return (k == BLD_BRIDGE_WOOD) ? 0.16f : 0.28f;
}
inline float bridgeArchYLocal(BuildingKind k, float lxNorm) {
    float u = m_clampf(lxNorm, -1.0f, 1.0f);
    return (1.0f - u * u) * ((k == BLD_BRIDGE_WOOD) ? 1.15f : 0.72f);
}
inline float bridgeDeckTopYLocal(BuildingKind k, float lxNorm) {
    return bridgeArchYLocal(k, lxNorm) + ((k == BLD_BRIDGE_WOOD) ? 0.14f : 0.90f);
}
inline float bridgeRailTopYLocal(BuildingKind k, float lxNorm) {
    return bridgeDeckTopYLocal(k, lxNorm) + ((k == BLD_BRIDGE_WOOD) ? 1.05f : 0.95f);
}

float bridgeDeckHeightAt(const WorldData& world, float x, float z, float refY = 1e9f);
float dockDeckHeightAt(const WorldData& world, float x, float z);
float rockTopHeightAt(const WorldData& world, float x, float z, float curY);
float getCutFactor(const WorldData& world, float x, float z);
void  cutGrassCone(WorldData& world, const Vec3& origin, const Vec3& forward, float radius, float cosHalfAngle, uint32_t& outCutCells);

void populateWorld(WorldData& world);

} // namespace ra
