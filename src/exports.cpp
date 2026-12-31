#include "game.hpp"
#include "shaders.hpp"

#ifdef __wasm__
extern "C" {
void* memcpy(void* dst, const void* src, __SIZE_TYPE__ n) {
    auto* d = static_cast<unsigned char*>(dst);
    const auto* s = static_cast<const unsigned char*>(src);
    for (__SIZE_TYPE__ i = 0; i < n; ++i) d[i] = s[i];
    return dst;
}

void* memset(void* dst, int v, __SIZE_TYPE__ n) {
    auto* d = static_cast<unsigned char*>(dst);
    unsigned char b = static_cast<unsigned char>(v);
    for (__SIZE_TYPE__ i = 0; i < n; ++i) d[i] = b;
    return dst;
}

void* memmove(void* dst, const void* src, __SIZE_TYPE__ n) {
    auto* d = static_cast<unsigned char*>(dst);
    const auto* s = static_cast<const unsigned char*>(src);
    if (d < s) {
        for (__SIZE_TYPE__ i = 0; i < n; ++i) d[i] = s[i];
    } else if (d > s) {
        for (__SIZE_TYPE__ i = n; i > 0; --i) d[i - 1] = s[i - 1];
    }
    return dst;
}

__SIZE_TYPE__ strlen(const char* s) {
    __SIZE_TYPE__ n = 0;
    while (s[n] != '\0') ++n;
    return n;
}
}
#endif

namespace {
// Raw zero-initialized storage avoids .init_array C++ constructors so wasm-ld
// never wraps exported functions with __wasm_call_ctors that wipe state.
alignas(16) static uint8_t g_permMem[48 * 1024 * 1024];
alignas(16) static uint8_t g_bagMem[2 * 1024 * 1024];
alignas(ra::GameState) static uint8_t g_gameStorage[sizeof(ra::GameState)];
alignas(ra::InputState) static uint8_t g_inputStorage[sizeof(ra::InputState)];
static bool g_initialized = false;

inline ra::GameState& g_game() {
    return *reinterpret_cast<ra::GameState*>(g_gameStorage);
}

inline ra::InputState& g_input() {
    return *reinterpret_cast<ra::InputState*>(g_inputStorage);
}
}

GAME_EXPORT void game_init() {
    if (!g_initialized) {
        memset(g_gameStorage, 0, sizeof(g_gameStorage));
        memset(g_inputStorage, 0, sizeof(g_inputStorage));
        g_game().init(g_permMem, sizeof(g_permMem), g_bagMem, sizeof(g_bagMem));
        g_initialized = true;
    }
}

GAME_EXPORT void game_start_new() {
    if (!g_initialized) game_init();
    g_game().startNewGame();
}

GAME_EXPORT void game_set_mode(uint32_t m) {
    if (!g_initialized) game_init();
    if (m <= 3) g_game().setMode(static_cast<ra::GameMode>(m));
}

GAME_EXPORT void game_respawn_hilltop() {
    if (!g_initialized) return;
    g_game().respawnHilltop();
}

GAME_EXPORT void game_set_quality(float q) {
    g_game().qualityLevel = ra::m_clampf(q, 0.0f, 2.0f);
}

GAME_EXPORT void game_set_input(
    float moveX, float moveZ, float lookDX, float lookDY, float zoomDelta,
    uint32_t jump, uint32_t sprint, uint32_t interact, uint32_t useTool, uint32_t mount, uint32_t cycleTool
) {
    ra::InputState& in = g_input();
    in.moveX = moveX;
    in.moveZ = moveZ;
    in.lookDX = lookDX;
    in.lookDY = lookDY;
    in.zoomDelta = zoomDelta;
    in.jump = jump ? 1 : 0;
    in.sprint = sprint ? 1 : 0;
    in.interact = interact ? 1 : 0;
    in.useTool = useTool ? 1 : 0;
    in.mount = mount ? 1 : 0;
    in.cycleTool = cycleTool ? 1 : 0;
}

GAME_EXPORT void game_update(float dt) {
    if (!g_initialized) game_init();
    ra::InputState& in = g_input();
    g_game().update(dt, in);
    in.lookDX = 0.0f;
    in.lookDY = 0.0f;
    in.zoomDelta = 0.0f;
}

GAME_EXPORT void game_render(float aspect) {
    if (!g_initialized) game_init();
    g_game().buildRenderFrame(aspect);
}

GAME_EXPORT uint32_t game_click_ray(float ndcX, float ndcY) {
    return g_game().tryClickRay(ndcX, ndcY) ? 1u : 0u;
}

GAME_EXPORT uint32_t game_interact() {
    return g_game().tryInteract() ? 1u : 0u;
}

GAME_EXPORT uint32_t game_use_tool() {
    return g_game().tryUseTool() ? 1u : 0u;
}

GAME_EXPORT uint32_t game_toggle_mount() {
    return g_game().tryToggleMount() ? 1u : 0u;
}

GAME_EXPORT uint32_t game_equip_tool(uint32_t toolId) {
    return g_game().equipTool(static_cast<ra::ToolId>(toolId)) ? 1u : 0u;
}

GAME_EXPORT void game_set_extra_input(uint32_t sneak, uint32_t whistle, uint32_t soothe, uint32_t reel) {
    ra::InputState& in = g_input();
    in.sneak = sneak ? 1 : 0;
    in.whistle = whistle ? 1 : 0;
    in.soothe = soothe ? 1 : 0;
    in.reel = reel ? 1 : 0;
}

GAME_EXPORT uint32_t game_whistle() {
    return g_game().tryWhistle() ? 1u : 0u;
}

// --- Zero-copy Renderer Pointers ---
GAME_EXPORT const char* get_shader(uint32_t id) {
    switch (id) {
        case 0: return ra::shaders::kShadowStaticVS;
        case 1: return ra::shaders::kShadowInstancedVS;
        case 2: return ra::shaders::kShadowFS;
        case 3: return ra::shaders::kWorldStaticVS;
        case 4: return ra::shaders::kWorldInstancedVS;
        case 5: return ra::shaders::kWorldFS;
        case 6: return ra::shaders::kGrassVS;
        case 7: return ra::shaders::kGrassFS;
        case 8: return ra::shaders::kWaterVS;
        case 9: return ra::shaders::kWaterFS;
        case 10: return ra::shaders::kSkyVS;
        case 11: return ra::shaders::kSkyFS;
        case 12: return ra::shaders::kParticleVS;
        case 13: return ra::shaders::kParticleFS;
        case 14: return ra::shaders::kPostVS;
        case 15: return ra::shaders::kPostFS;
        case 16: return ra::shaders::kCottageVS;
        case 17: return ra::shaders::kCottageFS;
        default: return "";
    }
}

GAME_EXPORT uint32_t get_mesh_count() { return ra::MESH_COUNT; }
GAME_EXPORT const void* get_mesh_verts(uint32_t id) { return id < ra::MESH_COUNT ? g_game().meshes.meshes[id].verts : nullptr; }
GAME_EXPORT uint32_t get_mesh_vert_count(uint32_t id) { return id < ra::MESH_COUNT ? g_game().meshes.meshes[id].vertCount : 0; }
GAME_EXPORT const void* get_mesh_indices(uint32_t id) { return id < ra::MESH_COUNT ? g_game().meshes.meshes[id].indices : nullptr; }
GAME_EXPORT uint32_t get_mesh_index_count(uint32_t id) { return id < ra::MESH_COUNT ? g_game().meshes.meshes[id].indexCount : 0; }
GAME_EXPORT uint32_t get_world_mesh_version() { return g_game().worldMeshVersion; }
GAME_EXPORT uint32_t get_dynamic_cape_mesh_id() { return ra::MESH_KNIGHT_CAPE; }

GAME_EXPORT const void* get_uniforms_ptr() { return &g_game().renderer.uniforms; }
GAME_EXPORT const float* get_light_vp_near_ptr() { return g_game().renderer.lightViewProjNear; }
GAME_EXPORT const float* get_point_lights_ptr() { return g_game().renderer.pointLights; }
GAME_EXPORT uint32_t get_point_light_count() { return g_game().renderer.pointLightCount; }
GAME_EXPORT const float* get_bobber_ptr() { return g_game().renderer.waterBobber; }
GAME_EXPORT const uint32_t* get_terrain_draws_ptr() { return g_game().renderer.terrainDraws; }
GAME_EXPORT uint32_t get_terrain_draw_count() { return g_game().renderer.terrainDrawCount; }
GAME_EXPORT const uint32_t* get_near_terrain_draws_ptr() { return g_game().renderer.nearTerrainDraws; }
GAME_EXPORT uint32_t get_near_terrain_draw_count() { return g_game().renderer.nearTerrainDrawCount; }

GAME_EXPORT const void* get_batches_ptr() { return g_game().renderer.batches; }
GAME_EXPORT uint32_t get_batch_count() { return g_game().renderer.batchCount; }
GAME_EXPORT const void* get_instances_ptr() { return g_game().renderer.instances; }
GAME_EXPORT uint32_t get_instance_count() { return g_game().renderer.instanceCount; }

GAME_EXPORT const void* get_grass_ptr() { return g_game().renderer.grass; }
GAME_EXPORT uint32_t get_grass_count() { return g_game().renderer.grassCount; }
GAME_EXPORT uint32_t get_grass_version() { return g_game().renderer.grassVersion; }

GAME_EXPORT const void* get_particles_ptr() { return g_game().renderer.particleOut; }
GAME_EXPORT uint32_t get_particle_count() { return g_game().renderer.particleOutCount; }

// --- HUD, Bag, Discovery Zones, NPCs, Audio Events ---
GAME_EXPORT const void* get_hud_ptr() { return &g_game().hud; }
GAME_EXPORT const void* get_bag_ptr() { return g_game().bag.data; }
GAME_EXPORT uint32_t get_bag_count() { return g_game().bag.count; }

GAME_EXPORT uint32_t get_zone_count() { return g_game().world.zoneCount; }
GAME_EXPORT uint32_t get_zone_discovered(uint32_t i) { return (i < g_game().world.zoneCount && g_game().world.zones[i].discovered) ? 1u : 0u; }
GAME_EXPORT const char* get_zone_name(uint32_t i) { return i < g_game().world.zoneCount ? g_game().world.zones[i].name : ""; }
GAME_EXPORT const char* get_zone_subtitle(uint32_t i) { return i < g_game().world.zoneCount ? g_game().world.zones[i].subtitle : ""; }
GAME_EXPORT float get_zone_x(uint32_t i) { return i < g_game().world.zoneCount ? g_game().world.zones[i].x : 0.0f; }
GAME_EXPORT float get_zone_z(uint32_t i) { return i < g_game().world.zoneCount ? g_game().world.zones[i].z : 0.0f; }

GAME_EXPORT const char* get_npc_name(uint32_t i) { return i < g_game().world.npcCount ? g_game().world.npcs[i].name : ""; }
GAME_EXPORT const char* get_npc_greeting(uint32_t i) { return i < g_game().world.npcCount ? g_game().world.npcs[i].greeting : ""; }

GAME_EXPORT const char* get_item_name(uint32_t kind) { return ra::itemKindName(static_cast<ra::ItemKind>(kind)); }
GAME_EXPORT const char* get_color_name(uint32_t color) { return ra::colorIdName(static_cast<ra::ColorId>(color)); }

GAME_EXPORT const uint32_t* get_audio_events_ptr() { return g_game().audioQueue; }
GAME_EXPORT uint32_t get_audio_event_count() { return g_game().audioQueueCount; }

// Native test helper hook (not required by browser driver)
ra::GameState& debug_get_game_state() { return g_game(); }
