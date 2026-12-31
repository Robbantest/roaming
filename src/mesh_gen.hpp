#pragma once
#include "core.hpp"
#include "math.hpp"
#include "world_gen.hpp"

namespace ra {

struct Vertex {
    float px, py, pz;
    float nx, ny, nz;
    float r, g, b;
    float matType;
    float windWeight;
    float ao;
};
static_assert(sizeof(Vertex) == 48, "Vertex must be 48 bytes");

enum MeshId : uint16_t {
    MESH_TERRAIN_START = 0, // 64 terrain chunks: 0..63
    MESH_WATER_RIVER = 64,
    MESH_WATER_MARSH = 65,
    MESH_WATER_LAGOON = 66,
    MESH_WATERFALL = 67,

    MESH_ROCK_0 = 68,
    MESH_ROCK_1 = 69,
    MESH_ROCK_2 = 70,

    MESH_TREE_PINE = 71,
    MESH_TREE_OAK = 72,
    MESH_TREE_HERO_OAK = 73,
    MESH_STUMP = 74,

    MESH_COTTAGE = 75,
    MESH_MILL_CABIN = 76,
    MESH_WELL = 77,
    MESH_BRIDGE_WOOD = 78,
    MESH_BRIDGE_STONE = 79,
    MESH_RUIN_PILLAR = 80,
    MESH_RUIN_ARCH = 81,
    MESH_MINE_ENTRANCE = 82,
    MESH_STONE_ARCH = 83,
    MESH_LANTERN_POST = 84,
    MESH_CHOPPING_BLOCK = 85,
    MESH_SHRINE_CAIRN = 86,
    MESH_FENCE = 87,

    MESH_CHEST_BASE = 88,
    MESH_CHEST_LID = 89,
    MESH_DIRT_MOUND = 90,

    // Knight articulated parts (NO backpack!)
    MESH_KNIGHT_TORSO = 91,
    MESH_KNIGHT_HEAD = 92,
    MESH_KNIGHT_ARM = 93,
    MESH_KNIGHT_LEG = 94,

    // Tools
    MESH_TOOL_SWORD = 95,
    MESH_TOOL_AXE = 96,
    MESH_TOOL_MUG_EMPTY = 97,
    MESH_TOOL_MUG_WATER = 98,

    // Animals (articulated)
    MESH_HORSE_BODY = 99,
    MESH_HORSE_LEG = 100,
    MESH_WOLF_BODY = 101,
    MESH_WOLF_LEG = 102,
    MESH_BEAR_BODY = 103,
    MESH_BEAR_LEG = 104,
    MESH_FROG = 105,
    MESH_BUTTERFLY_BODY = 106,
    MESH_BUTTERFLY_WING_L = 107,
    MESH_BUTTERFLY_WING_R = 108,

    // Friendly NPCs (body + separate waving arm)
    MESH_GNOME_BODY = 109,
    MESH_HUMAN_BODY = 110,
    MESH_TROLL_BODY = 111,
    MESH_NPC_ARM = 112,

    // Special meshes
    MESH_GRASS_TUFT = 113,
    MESH_UNIT_QUAD = 114,
    MESH_CRYSTAL_CLUSTER = 115,
    MESH_UPDRAFT = 116,
    MESH_ANCIENT_RELIC = 117,
    MESH_BUSH = 118,

    // Articulated organic horse parts (appended to keep IDs 0..118 stable)
    MESH_HORSE_HEAD = 119,
    MESH_HORSE_FRONT_LOWER = 120,
    MESH_HORSE_HIND_UPPER = 121,
    MESH_HORSE_HIND_LOWER = 122,

    // Giants, varied craggy rocks, articulated knight limbs, Verlet cape, cave tunnel & hang glider
    MESH_GIANT_BODY = 123,
    MESH_GIANT_ARM = 124,
    MESH_GIANT_LEG = 125,
    MESH_ROCK_3 = 126,
    MESH_ROCK_4 = 127,
    MESH_KNIGHT_SHIN = 128,
    MESH_KNIGHT_FOREARM = 129,
    MESH_KNIGHT_CAPE = 130,
    MESH_CAVE_TUNNEL = 131,
    MESH_GLIDER = 132,

    // 21-point overhaul additions (keep IDs 0..132 stable)
    MESH_TROLL_COTTAGE = 133,
    MESH_GLACIER_SPIRE = 134,
    MESH_FISH = 135,
    MESH_HORSE_BODY_PINTO = 136,
    MESH_WOLF_HEAD = 137,
    MESH_BEAR_HEAD = 138,

    // 13-point realism & fishing additions (keep IDs 0..138 stable)
    MESH_SEAWEED = 139,
    MESH_FISHING_DOCK = 140,
    MESH_FISHING_ROD = 141,
    MESH_FISHING_JIG = 142,
    MESH_FISHING_LINE = 143,
    MESH_TREE_BIRCH = 144,
    MESH_TREE_ANCIENT_PINE = 145,
    MESH_WOLF_LOWER_LEG = 146,
    MESH_WOLF_TAIL = 147,
    MESH_BEAR_LOWER_LEG = 148,
    MESH_FROG_LEG = 149,
    MESH_VIKING_MENHIR = 150,
    MESH_FOREST_COTTAGE_A = 151,
    MESH_FOREST_COTTAGE_B = 152,
    MESH_VTROLL_BODY = 153,
    MESH_VTROLL_ARM = 154,
    MESH_VTROLL_LEG = 155,
    MESH_DINO_TRIC_BODY = 156,
    MESH_DINO_TRIC_HEAD = 157,
    MESH_DINO_LEG = 158,
    MESH_DINO_STEGO_BODY = 159,
    MESH_DINO_BRACH_BODY = 160,
    MESH_DINO_BRACH_NECK = 161,
    MESH_DINO_PARA_BODY = 162,
    MESH_DINO_PARA_LEG = 163,
    MESH_SHORE_FERN = 164,
    MESH_RIVER_PEBBLE = 165,
    MESH_WATER_LAKES = 166,

    MESH_COUNT = 167
};

struct MeshData {
    Vertex* verts = nullptr;
    uint32_t* indices = nullptr;
    uint32_t vertCount = 0;
    uint32_t indexCount = 0;
    Vec3 boundCenter;
    float boundRadius = 1.0f;
};

struct MeshLibrary {
    MeshData meshes[MESH_COUNT];
    uint32_t count = MESH_COUNT;
    uint32_t overflowCount = 0;
};

void buildAllMeshes(MeshLibrary& lib, Arena& arena, const WorldData* world = nullptr);
void rebuildRealmTerrainAndWater(MeshLibrary& lib, uint32_t realm, const WorldData* world = nullptr);
bool sampleTerrainChunkFast(const MeshLibrary& lib, float x, float z, float& outY, float& outNy);

} // namespace ra
