#include "../game.hpp"
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <initializer_list>

ra::GameState& debug_get_game_state();
extern "C" void game_init();
extern "C" const char* get_shader(uint32_t id);

static bool near(float a, float b, float eps = 1e-3f) {
    return std::fabs(a - b) <= eps;
}

int main() {
    // 1. Math accuracy vs <cmath>
    for (int i = -20; i <= 20; ++i) {
        float x = i * 0.37f;
        assert(near(ra::m_sinf(x), std::sin(x), 1e-4f));
        assert(near(ra::m_cosf(x), std::cos(x), 1e-4f));
        assert(near(ra::m_expf(ra::m_clampf(x, -4.0f, 4.0f)), std::exp(ra::m_clampf(x, -4.0f, 4.0f)), 1e-3f));
    }
    assert(near(ra::m_atan2f(1.0f, 1.0f), std::atan2(1.0f, 1.0f), 1e-4f));
    std::printf("[PASS] Math library accuracy\n");

    // 2. Initialize game & verify world generation
    game_init();
    ra::GameState& gs = debug_get_game_state();
    assert(gs.world.zoneCount == 16);
    assert(gs.world.treeCount > 200);
    assert(gs.world.rockCount > 150);
    assert(gs.world.chestCount >= 27);
    assert(gs.world.npcCount >= 8);
    assert(gs.world.updraftCount == 3);
    int towerCount = 0;
    for (uint32_t i = 0; i < gs.world.buildingCount; ++i) {
        if (gs.world.buildings[i].kind == ra::BLD_ANCIENT_TOWER) ++towerCount;
    }
    assert(towerCount == 0);
    int grandChestCount = 0;
    for (uint32_t i = 0; i < gs.world.chestCount; ++i) {
        if (gs.world.chests[i].scale > 1.5f && gs.world.chests[i].goldSparkle == 1) ++grandChestCount;
    }
    assert(grandChestCount == 3);
    assert(gs.meshes.meshes[ra::MESH_UPDRAFT].vertCount > 0);
    assert(gs.meshes.meshes[ra::MESH_TERRAIN_START].vertCount > 1000);
    assert(gs.meshes.meshes[ra::MESH_GRASS_TUFT].vertCount > 0);

    // Ensure wildlife includes horses, wolves, bears, frogs, and butterflies
    int cHorse = 0, cWolf = 0, cBear = 0, cFrog = 0, cBf = 0;
    for (uint32_t i = 0; i < gs.world.animalCount; ++i) {
        switch (gs.world.animals[i].kind) {
            case ra::ANIMAL_HORSE: ++cHorse; break;
            case ra::ANIMAL_WOLF: ++cWolf; break;
            case ra::ANIMAL_BEAR: ++cBear; break;
            case ra::ANIMAL_FROG: ++cFrog; break;
            case ra::ANIMAL_BUTTERFLY: ++cBf; break;
            default: break;
        }
    }
    assert(cHorse >= 10 && cWolf >= 6 && cBear >= 4 && cFrog >= 16 && cBf >= 30);
    std::printf("[PASS] World populated (%u trees, %u rocks, %u chests, %u NPCs, H=%d W=%d B=%d F=%d BF=%d)\n",
        gs.world.treeCount, gs.world.rockCount, gs.world.chestCount, gs.world.npcCount, cHorse, cWolf, cBear, cFrog, cBf);

    // 3. New game starts in wake-up under hero oak tree on Solängskullen hilltop
    gs.startNewGame();
    assert(gs.mode == ra::MODE_WAKEUP);
    float spawnDistToTree = (gs.playerPos - gs.world.heroTreePos).lenXZ();
    assert(spawnDistToTree < 4.5f);
    assert(gs.world.spawnPos.y > 16.0f);
    ra::InputState empty{};
    for (int i = 0; i < 100; ++i) gs.update(0.04f, empty);
    assert(gs.mode == ra::MODE_PLAYING);
    std::printf("[PASS] Wake-up sequence under oak tree on hilltop\n");

    // 4. Mount Horse, Wolf, and Bear each give EXACT +60 movement speed bonus!
    ra::AnimalKind mountKinds[3] = {ra::ANIMAL_HORSE, ra::ANIMAL_WOLF, ra::ANIMAL_BEAR};
    for (ra::AnimalKind mk : mountKinds) {
        int found = -1;
        for (uint32_t i = 0; i < gs.world.animalCount; ++i) {
            if (gs.world.animals[i].kind == mk) { found = static_cast<int>(i); break; }
        }
        assert(found >= 0);
        gs.playerPos = gs.world.animals[found].pos + ra::Vec3{1.2f, 0, 0};
        gs.update(0.016f, empty);
        assert(gs.hud.movementSpeed == 100 && gs.hud.speedBonus == 0);
        assert(gs.tryToggleMount());
        gs.update(0.016f, empty);
        assert(gs.hud.mounted == 1 && gs.hud.speedBonus == 60 && gs.hud.movementSpeed == 160);
        assert(gs.tryToggleMount());
        gs.update(0.016f, empty);
        assert(gs.hud.mounted == 0 && gs.hud.speedBonus == 0 && gs.hud.movementSpeed == 100);
    }
    std::printf("[PASS] Mounting horse/wolf/bear grants +60 movement speed\n");

    // 5. Unlimited stacking bag (identical & same-color items stack cleanly, > 150 distinct slots)
    gs.addItem(ra::ITEM_CRYSTAL, ra::COL_BLUE, 3);
    gs.addItem(ra::ITEM_CRYSTAL, ra::COL_BLUE, 5);
    gs.addItem(ra::ITEM_CRYSTAL, ra::COL_RED, 2);
    assert(gs.bag.count == 2);
    assert(gs.bag[0].count == 8 && gs.bag[1].count == 2);
    for (uint32_t k = 0; k < 180; ++k) {
        gs.addItem(static_cast<ra::ItemKind>(ra::ITEM_CRYSTAL + (k % 4)), static_cast<ra::ColorId>(k % 9), 1);
    }
    assert(gs.bag.count >= 30);
    std::printf("[PASS] Unlimited stacking bag (%u slots)\n", gs.bag.count);

    // 6. Buried chest: first interact digs up, second opens and adds loot
    int buriedIdx = -1;
    for (uint32_t i = 0; i < gs.world.chestCount; ++i) {
        if (gs.world.chests[i].state == ra::CHEST_BURIED) { buriedIdx = static_cast<int>(i); break; }
    }
    assert(buriedIdx >= 0);
    gs.playerPos = gs.world.chests[buriedIdx].pos + ra::Vec3{1.0f, 0, 0};
    uint32_t itemsBefore = 0;
    for (uint32_t i = 0; i < gs.bag.count; ++i) itemsBefore += gs.bag[i].count;
    assert(gs.tryInteract());
    assert(gs.world.chests[buriedIdx].state == ra::CHEST_CLOSED);
    assert(gs.tryInteract());
    assert(gs.world.chests[buriedIdx].state == ra::CHEST_OPEN);
    uint32_t itemsAfter = 0;
    for (uint32_t i = 0; i < gs.bag.count; ++i) itemsAfter += gs.bag[i].count;
    assert(itemsAfter > itemsBefore);
    std::printf("[PASS] Buried chest dig -> open -> loot stacked\n");

    // 7. Mug mechanic: cannot drink when empty -> fill at well -> drink -> empty again!
    gs.hasMug = true;
    gs.mugFilled = false;
    gs.equipTool(ra::TOOL_MUG);
    gs.playerPos = {10.0f, ra::terrainHeight(10.0f, 10.0f), 10.0f}; // dry hilltop
    gs.actionCooldown = 0.0f;
    assert(!gs.tryUseTool()); // refuses to drink empty mug away from water
    assert(!gs.mugFilled);
    gs.playerPos = gs.world.wells[0].pos + ra::Vec3{1.8f, 0, 0};
    gs.actionCooldown = 0.0f;
    assert(gs.tryUseTool()); // fills mug at well
    assert(gs.mugFilled);
    gs.actionCooldown = 0.0f;
    assert(gs.tryUseTool()); // drinks from mug
    assert(!gs.mugFilled);
    gs.playerPos = {10.0f, ra::terrainHeight(10.0f, 10.0f), 10.0f};
    gs.actionCooldown = 0.0f;
    assert(!gs.tryUseTool()); // must refill before drinking again!
    std::printf("[PASS] Mug fill -> drink -> empty -> refill required\n");

    // 8. Axe chops tree down -> falls -> stump + pinecone
    gs.hasAxe = true;
    gs.equipTool(ra::TOOL_AXE);
    int treeIdx = -1;
    for (uint32_t i = 0; i < gs.world.treeCount; ++i) {
        if (gs.world.trees[i].kind != ra::TREE_HERO_OAK) { treeIdx = static_cast<int>(i); break; }
    }
    assert(treeIdx >= 0);
    gs.playerPos = gs.world.trees[treeIdx].pos + ra::Vec3{1.6f, 0, 0};
    gs.actionCooldown = 0.0f;
    assert(gs.tryUseTool());
    assert(gs.world.trees[treeIdx].hp == 1);
    gs.actionCooldown = 0.0f;
    assert(gs.tryUseTool());
    assert(gs.world.trees[treeIdx].state == 1);
    for (int i = 0; i < 60; ++i) gs.update(0.03f, empty);
    assert(gs.world.trees[treeIdx].state == 2); // stump!
    std::printf("[PASS] Axe chops tree down into stump\n");

    // 9. Sword cuts tall grass
    gs.hasSword = true;
    gs.equipTool(ra::TOOL_SWORD);
    gs.playerPos = {2.0f, ra::terrainHeight(2.0f, -8.0f), -8.0f};
    gs.playerYaw = 0.0f;
    gs.actionCooldown = 0.0f;
    assert(gs.tryUseTool());
    uint32_t cutTotal = 0;
    for (uint32_t i = 0; i < ra::CUT_GRID_RES * ra::CUT_GRID_RES; ++i) cutTotal += gs.world.cutGrid[i];
    assert(cutTotal > 0);
    std::printf("[PASS] Sword cuts tall grass (%u cells cut)\n", cutTotal);

    // 10. Friendly NPCs wave when approached
    gs.playerPos = gs.world.npcs[0].pos + ra::Vec3{3.0f, 0, 0};
    for (int i = 0; i < 30; ++i) gs.update(0.03f, empty);
    assert(gs.world.npcs[0].waveAmount > 0.5f);
    std::printf("[PASS] Friendly NPC waves on approach\n");

    // 11. Render frame outputs valid batches & grass without overflow
    gs.buildRenderFrame(16.0f / 9.0f);
    assert(gs.renderer.terrainDrawCount > 0);
    assert(gs.renderer.batchCount > 0);
    assert(gs.renderer.instanceCount > 0);
    assert(gs.renderer.grassCount > 1000);
    double permMB = static_cast<double>(gs.permArena.offset) / (1024.0 * 1024.0);
    assert(permMB < 44.0);
    std::printf("[PASS] Renderer frame (%u terrain chunks, %u batches, %u instances, %u grass tufts, permArena %.2f / 48.0 MB)\n",
        gs.renderer.terrainDrawCount, gs.renderer.batchCount, gs.renderer.instanceCount, gs.renderer.grassCount, permMB);

    // 12. Outward triangle winding verification across solid meshes (prevents back-face culling see-through bugs!)
    {
        const ra::MeshId solidIds[] = {
            ra::MESH_ROCK_0, ra::MESH_ROCK_1, ra::MESH_ROCK_2, ra::MESH_ROCK_3, ra::MESH_ROCK_4,
            ra::MESH_TREE_PINE, ra::MESH_TREE_OAK, ra::MESH_TREE_HERO_OAK, ra::MESH_STUMP,
            ra::MESH_COTTAGE, ra::MESH_WELL, ra::MESH_STONE_ARCH, ra::MESH_ANCIENT_RELIC, ra::MESH_BUSH,
            ra::MESH_CHEST_BASE, ra::MESH_DIRT_MOUND,
            ra::MESH_KNIGHT_TORSO, ra::MESH_KNIGHT_HEAD, ra::MESH_KNIGHT_ARM, ra::MESH_KNIGHT_FOREARM,
            ra::MESH_KNIGHT_LEG, ra::MESH_KNIGHT_SHIN, ra::MESH_KNIGHT_CAPE,
            ra::MESH_CAVE_TUNNEL, ra::MESH_GLIDER,
            ra::MESH_TROLL_COTTAGE, ra::MESH_GLACIER_SPIRE, ra::MESH_FISH,
            ra::MESH_HORSE_BODY, ra::MESH_HORSE_BODY_PINTO, ra::MESH_HORSE_HEAD, ra::MESH_HORSE_LEG,
            ra::MESH_HORSE_FRONT_LOWER, ra::MESH_HORSE_HIND_UPPER, ra::MESH_HORSE_HIND_LOWER,
            ra::MESH_WOLF_BODY, ra::MESH_WOLF_HEAD, ra::MESH_WOLF_LOWER_LEG, ra::MESH_WOLF_TAIL,
            ra::MESH_BEAR_BODY, ra::MESH_BEAR_HEAD, ra::MESH_BEAR_LOWER_LEG,
            ra::MESH_FROG, ra::MESH_FROG_LEG, ra::MESH_GNOME_BODY, ra::MESH_HUMAN_BODY, ra::MESH_TROLL_BODY,
            ra::MESH_GIANT_BODY, ra::MESH_GIANT_ARM, ra::MESH_GIANT_LEG,
            ra::MESH_FISHING_DOCK, ra::MESH_FISHING_ROD, ra::MESH_FISHING_JIG, ra::MESH_FISHING_LINE,
            ra::MESH_TREE_BIRCH, ra::MESH_TREE_ANCIENT_PINE,
            ra::MESH_RUIN_PILLAR, ra::MESH_RUIN_ARCH, ra::MESH_SHRINE_CAIRN, ra::MESH_VIKING_MENHIR,
            ra::MESH_FOREST_COTTAGE_A, ra::MESH_FOREST_COTTAGE_B,
            ra::MESH_VTROLL_BODY, ra::MESH_VTROLL_ARM, ra::MESH_VTROLL_LEG,
            ra::MESH_DINO_TRIC_BODY, ra::MESH_DINO_TRIC_HEAD, ra::MESH_DINO_LEG,
            ra::MESH_DINO_STEGO_BODY, ra::MESH_DINO_BRACH_BODY, ra::MESH_DINO_BRACH_NECK,
            ra::MESH_DINO_PARA_BODY, ra::MESH_DINO_PARA_LEG,
            ra::MESH_SHORE_FERN, ra::MESH_RIVER_PEBBLE
        };
        const size_t meshCount = sizeof(solidIds) / sizeof(solidIds[0]);
        bool anyMeshFail = false;
        for (ra::MeshId mid : solidIds) {
            const ra::MeshData& m = gs.meshes.meshes[mid];
            uint32_t outTris = 0, totalTris = 0;
            double signedVol = 0.0;
            for (uint32_t i = 0; i + 2 < m.indexCount; i += 3) {
                const ra::Vertex& a = m.verts[m.indices[i]];
                const ra::Vertex& b = m.verts[m.indices[i + 1]];
                const ra::Vertex& c = m.verts[m.indices[i + 2]];
                ra::Vec3 pa{a.px, a.py, a.pz}, pb{b.px, b.py, b.pz}, pc{c.px, c.py, c.pz};
                ra::Vec3 fn = ra::cross(pb - pa, pc - pa);
                if (fn.lenSq() < 1e-10f) continue;
                ra::Vec3 vn{a.nx + b.nx + c.nx, a.ny + b.ny + c.ny, a.nz + b.nz + c.nz};
                if (ra::dot(fn, vn) > 0.0f) ++outTris;
                ++totalTris;
                signedVol += static_cast<double>(ra::dot(pa, ra::cross(pb, pc))) / 6.0;
            }
            double ratio = totalTris > 0 ? static_cast<double>(outTris) / totalTris : 1.0;
            bool isFoliage = (mid == ra::MESH_TREE_PINE || mid == ra::MESH_TREE_OAK || mid == ra::MESH_TREE_HERO_OAK ||
                              mid == ra::MESH_TREE_BIRCH || mid == ra::MESH_TREE_ANCIENT_PINE || mid == ra::MESH_BUSH);
            double minRatio = isFoliage ? 0.90 : 0.999;
            if (ratio < minRatio) {
                std::printf("[FAIL] Mesh %u outward ratio = %.3f (%u/%u), signedVol = %.3f\n",
                    static_cast<unsigned>(mid), ratio, outTris, totalTris, signedVol);
                anyMeshFail = true;
            }
            if (signedVol <= 0.0) {
                std::printf("[FAIL] Mesh %u signedVol = %.4f (expected > 0)\n", static_cast<unsigned>(mid), signedVol);
                anyMeshFail = true;
            }
        }
        assert(!anyMeshFail);
        assert(gs.meshes.overflowCount == 0);
        std::printf("[PASS] Solid mesh outward winding & positive volume (%zu meshes verified, 0 overflows)\n", meshCount);
    }

    // 13. BotW horse catching: mount -> soothe to tame -> spur burst -> dismount -> whistle summon!
    {
        int horseIdx = -1;
        for (uint32_t i = 0; i < gs.world.animalCount; ++i) {
            if (gs.world.animals[i].kind == ra::ANIMAL_HORSE) { horseIdx = static_cast<int>(i); break; }
        }
        assert(horseIdx >= 0);
        ra::Animal& h = gs.world.animals[horseIdx];
        h.tamed = false;
        h.bond = 0.0f;
        h.calledByWhistle = false;
        gs.lastTamedAnimalIdx = -1;
        gs.playerPos = h.pos + ra::Vec3{1.2f, 0, 0};
        assert(gs.tryToggleMount());
        assert(gs.mountedAnimalIdx == horseIdx && !h.tamed);

        // Soothe repeatedly until tamed
        for (int k = 0; k < 6 && !h.tamed; ++k) assert(gs.trySootheMount());
        assert(h.tamed && gs.lastTamedAnimalIdx == horseIdx);
        assert(gs.mountSpurs == 3);

        // Trigger a spur burst (edge press Shift)
        ra::InputState rideIn{};
        rideIn.moveZ = 1.0f;
        rideIn.sprint = 1;
        gs.prevInput = {};
        gs.update(0.016f, rideIn);
        assert(gs.mountSpurs == 2 && gs.mountSpurTimer > 0.0f);
        assert(gs.hud.movementSpeed == 190 && gs.hud.speedBonus == 60);

        // Dismount, walk 18m away, whistle -> horse runs toward player!
        assert(gs.tryToggleMount());
        gs.playerPos = h.pos + ra::Vec3{18.0f, 0, 0};
        float startDist = (gs.playerPos - h.pos).lenXZ();
        assert(gs.tryWhistle());
        assert(h.calledByWhistle);
        for (int s = 0; s < 25; ++s) gs.update(0.03f, empty);
        float endDist = (gs.playerPos - h.pos).lenXZ();
        assert(endDist < startDist - 3.0f);
        std::printf("[PASS] BotW horse taming, spurs (3->2), and whistle summon (%.1fm -> %.1fm)\n", startDist, endDist);
    }

    // 14. Twin Peaks: Everest snow/ice + switchback trail, Volcano ~half height from ground level concave caldera (snow-free)
    {
        ra::setActiveRealm(0u);
        float baseY = ra::terrainHeight(-225.0f, -24.0f);
        float evY = ra::terrainHeight(-310.0f, 4.0f);
        float volCenterY = ra::terrainHeight(-312.0f, -52.0f);
        float volRimY = volCenterY;
        for (int k = 0; k < 16; ++k) {
            float a = k * (ra::TWO_PI / 16.0f);
            float ry = ra::terrainHeight(-312.0f + std::cos(a) * 14.0f, -52.0f + std::sin(a) * 14.0f);
            if (ry > volRimY) volRimY = ry;
        }
        float ratio = (volRimY - baseY) / (evY - baseY);
        if (evY <= 95.0f || ratio < 0.45f || ratio > 0.55f || volRimY <= volCenterY + 8.0f) {
            std::printf("[FAIL] Twin Peaks baseY=%.2f evY=%.2f volCenterY=%.2f volRimY=%.2f ratio=%.3f\n", baseY, evY, volCenterY, volRimY, ratio);
            assert(false);
        }
        ra::BiomeSample bv = ra::sampleBiome(-312.0f, -52.0f);
        assert(bv.snow < 0.05f && bv.volcano > 0.5f);

        ra::BiomeSample beTop = ra::sampleBiome(-310.0f, 4.0f);
        ra::BiomeSample beMid = ra::sampleBiome(-290.0f, 22.0f);
        assert(beTop.snow > 0.5f && beTop.ice > 0.25f);
        assert((beMid.snow + beMid.ice) > 0.1f);

        float dTrail = 999.0f, yTrail = 0.0f;
        assert(ra::everestTrailEval(-308.0f, 12.0f, dTrail, yTrail));
        assert(dTrail < 5.0f && yTrail > 90.0f);
        std::printf("[PASS] Twin Peaks (base=%.1fm Everest=%.1fm snow=%.2f ice=%.2f, Volcano rim=%.1fm / crater=%.1fm ratio=%.2f)\n",
            baseY, evY, beTop.snow, beTop.ice, volRimY, volCenterY, ratio);
    }

    // 15. Peaceful patrolling Giants who wave on approach
    {
        int giantIdx = -1, giantCount = 0;
        for (uint32_t i = 0; i < gs.world.npcCount; ++i) {
            if (gs.world.npcs[i].kind == ra::NPC_GIANT) {
                if (giantIdx < 0) giantIdx = static_cast<int>(i);
                ++giantCount;
            }
        }
        assert(giantCount >= 5 && giantIdx >= 0);
        ra::Npc& g = gs.world.npcs[giantIdx];
        gs.playerPos = g.pos + ra::Vec3{60.0f, 0, 60.0f}; // keep player far so Giant patrols
        ra::Vec3 startPos = g.pos;
        for (int i = 0; i < 40; ++i) gs.update(0.05f, empty);
        float moved = (g.pos - startPos).lenXZ();
        assert(moved > 0.5f);

        // Approach closely -> Giant turns and waves peacefully
        gs.playerPos = g.pos + ra::Vec3{8.0f, 0, 0};
        for (int i = 0; i < 30; ++i) gs.update(0.03f, empty);
        assert(g.waveAmount > 0.4f);
        std::printf("[PASS] Peaceful Giants (%d in Realm 0, patrolled %.2fm, wave=%.2f)\n", giantCount, moved, g.waveAmount);
    }

    // 16. Hang Glider pickup, deploy in air, slow descent, updraft lift, auto-fold on landing
    {
        int gliderIdx = -1;
        for (uint32_t i = 0; i < gs.world.pickupCount; ++i) {
            if (gs.world.pickups[i].tool == ra::TOOL_GLIDER) { gliderIdx = static_cast<int>(i); break; }
        }
        assert(gliderIdx >= 0);
        gs.playerPos = gs.world.pickups[gliderIdx].pos + ra::Vec3{1.0f, 0, 0};
        assert(gs.tryInteract());
        assert(gs.hasGlider);

        // Launch high over dry hilltop & deploy glider
        gs.playerPos = {10.0f, ra::terrainHeight(10.0f, 10.0f) + 30.0f, 10.0f};
        gs.playerVel = {0, -1.0f, 0};
        gs.grounded = false;
        gs.airTime = 0.25f;
        gs.gliding = false;
        gs.prevInput = {};
        ra::InputState glideIn{};
        glideIn.jump = 1;
        glideIn.moveZ = 1.0f;
        gs.update(0.02f, glideIn);
        assert(gs.gliding);
        for (int i = 0; i < 30; ++i) gs.update(0.02f, empty);
        assert(gs.gliding && gs.playerVel.y >= -2.2f);

        // Move into updraft while gliding -> upward thermal lift
        const ra::Updraft& up = gs.world.updrafts[0];
        gs.playerPos = up.pos + ra::Vec3{0, 8.0f, 0};
        gs.playerVel.y = -1.2f;
        float vyBefore = gs.playerVel.y;
        gs.update(0.04f, empty);
        assert(gs.playerVel.y > vyBefore + 0.2f);

        // Touch down -> auto-folds glider
        gs.playerPos = {10.0f, ra::terrainHeight(10.0f, 10.0f) - 0.1f, 10.0f};
        gs.playerVel.y = -1.0f;
        gs.update(0.02f, empty);
        assert(gs.grounded && !gs.gliding);
        std::printf("[PASS] Hang Glider pickup, deploy, slow glide, updraft lift & auto-fold\n");
    }

    // 17. Dynamic Verlet cloth cape: moves organically, stays behind back-plane & above terrain
    {
        gs.playerPos = {0.0f, ra::terrainHeight(0.0f, 0.0f), 0.0f};
        gs.playerYaw = 0.0f;
        gs.grounded = true;
        gs.gliding = false;
        gs.resetCape();
        ra::Vec3 initHem = gs.capePos[(ra::GameState::CAPE_ROWS - 1) * ra::GameState::CAPE_COLS + 3];

        // Walk + turn + sneak
        for (int i = 0; i < 40; ++i) {
            ra::InputState mv{};
            mv.moveZ = 1.0f;
            mv.moveX = (i < 20) ? 0.4f : -0.4f;
            mv.sneak = (i >= 25) ? 1 : 0;
            gs.update(0.02f, mv);
        }
        ra::Vec3 movedHem = gs.capePos[(ra::GameState::CAPE_ROWS - 1) * ra::GameState::CAPE_COLS + 3];
        assert((movedHem - initHem).len() > 0.2f);

        // Mount horse & step 20 frames; check strict back-plane & terrain clearance on lower rows
        int hIdx = -1;
        for (uint32_t i = 0; i < gs.world.animalCount; ++i) {
            if (gs.world.animals[i].kind == ra::ANIMAL_HORSE) { hIdx = static_cast<int>(i); break; }
        }
        assert(hIdx >= 0);
        gs.world.animals[hIdx].tamed = true;
        gs.playerPos = gs.world.animals[hIdx].pos + ra::Vec3{1.2f, 0, 0};
        assert(gs.tryToggleMount());
        for (int i = 0; i < 20; ++i) {
            ra::InputState rd{}; rd.moveZ = 1.0f;
            gs.update(0.02f, rd);
            for (int r = 2; r < ra::GameState::CAPE_ROWS; ++r) {
                for (int c = 0; c < ra::GameState::CAPE_COLS; ++c) {
                    const ra::Vec3& p = gs.capePos[r * ra::GameState::CAPE_COLS + c];
                    assert(p.y >= ra::terrainHeight(p.x, p.z) - 0.01f);
                    if (gs.kTorsoUpW.y > 0.35f) {
                        ra::Vec3 rel = p - gs.kPelvisW;
                        float sh = ra::m_clampf(ra::dot(rel, gs.kTorsoUpW), -0.25f, 0.80f);
                        ra::Vec3 spine = gs.kPelvisW + gs.kTorsoUpW * sh;
                        float dFwd = ra::dot(p - spine, gs.kTorsoFwdW);
                        assert(dFwd <= -0.18f);
                    }
                }
            }
        }
        assert(gs.tryToggleMount());
        std::printf("[PASS] Verlet cloth cape collision (zero torso penetration, terrain-safe)\n");
    }

    // 18. Tvillinggrottan dual-realm transition: Realm 0 -> Glöddalen (Realm 1) -> Realm 0
    {
        uint32_t ver0 = gs.worldMeshVersion;
        uint32_t bagSlotsBefore = gs.bag.count;
        uint32_t bagItemsBefore = 0;
        for (uint32_t i = 0; i < gs.bag.count; ++i) bagItemsBefore += gs.bag[i].count;
        double permBeforeMB = static_cast<double>(gs.permArena.offset) / (1024.0 * 1024.0);

        gs.realmCooldown = 0.0f;
        float z0 = -24.0f + ra::caveLocalZ(-325.0f + 308.0f);
        gs.playerPos = {-325.0f, ra::terrainHeight(-325.0f, z0), z0};
        gs.playerVel = {-2.0f, 0, 0};
        gs.update(0.02f, empty);

        assert(gs.activeRealm == 1u && gs.world.realm == 1u);
        assert(gs.worldMeshVersion == ver0 + 1u);
        assert(gs.world.treeCount > 200 && gs.world.zoneCount >= 10);
        int g1 = 0;
        for (uint32_t i = 0; i < gs.world.npcCount; ++i) if (gs.world.npcs[i].kind == ra::NPC_GIANT) ++g1;
        assert(g1 >= 3);
        uint32_t bagItemsAfter = 0;
        for (uint32_t i = 0; i < gs.bag.count; ++i) bagItemsAfter += gs.bag[i].count;
        assert(gs.bag.count == bagSlotsBefore && bagItemsAfter == bagItemsBefore);
        double permAfterMB = static_cast<double>(gs.permArena.offset) / (1024.0 * 1024.0);
        assert(permAfterMB < 44.0 && std::fabs(permAfterMB - permBeforeMB) < 0.01);

        // Return through Realm 1 eastern cave back to Gröna dalen (Realm 0)
        gs.realmCooldown = 0.0f;
        float z1 = -24.0f + ra::caveLocalZ(325.0f - 308.0f);
        gs.playerPos = {325.0f, ra::terrainHeight(325.0f, z1), z1};
        gs.playerVel = {2.0f, 0, 0};
        gs.update(0.02f, empty);
        assert(gs.activeRealm == 0u && gs.world.realm == 0u);
        assert(gs.worldMeshVersion == ver0 + 2u);
        assert(static_cast<double>(gs.permArena.offset) / (1024.0 * 1024.0) == permBeforeMB);
        std::printf("[PASS] Dual-realm cave transition (0 -> Glöddalen [%d giants] -> 0, 0B alloc, permArena %.2f MB)\n", g1, permAfterMB);
    }

    // 19. Mounted R pats/soothes wild & tamed horses while E does NOT
    {
        int horseIdx = -1;
        for (uint32_t i = 0; i < gs.world.animalCount; ++i) {
            if (gs.world.animals[i].kind == ra::ANIMAL_HORSE) { horseIdx = static_cast<int>(i); break; }
        }
        assert(horseIdx >= 0);
        ra::Animal& h = gs.world.animals[horseIdx];
        h.tamed = false; h.bond = 0.0f;
        gs.playerPos = h.pos + ra::Vec3{1.2f, 0, 0};
        assert(gs.tryToggleMount());
        gs.patAnimTimer = 0.0f;
        float tameBefore = gs.tameProgress;

        ra::InputState eIn{}; eIn.interact = 1;
        gs.prevInput = {};
        gs.update(0.016f, eIn);
        assert(gs.tameProgress == tameBefore && gs.patAnimTimer == 0.0f);

        ra::InputState rIn{}; rIn.soothe = 1;
        gs.prevInput = {};
        gs.update(0.016f, rIn);
        assert(gs.tameProgress > tameBefore && gs.patAnimTimer > 0.0f);

        // Now test tamed horse: E does not increase bond, R does
        h.tamed = true; h.bond = 0.25f;
        gs.patAnimTimer = 0.0f;
        gs.prevInput = {};
        gs.update(0.016f, eIn);
        assert(near(h.bond, 0.25f, 1e-4f) && gs.patAnimTimer == 0.0f);
        gs.prevInput = {};
        gs.update(0.016f, rIn);
        assert(h.bond > 0.45f && gs.patAnimTimer > 0.0f);
        assert(gs.tryToggleMount());
        std::printf("[PASS] Mounted R pats/soothes while E does not\n");
    }

    // 20. Solid collision on small AND large rocks + standing on top after jumping onto them
    {
        int smallIdx = -1, largeIdx = -1;
        for (uint32_t i = 0; i < gs.world.rockCount; ++i) {
            if (smallIdx < 0 && gs.world.rocks[i].sy < 1.1f) smallIdx = static_cast<int>(i);
            if (largeIdx < 0 && gs.world.rocks[i].sy >= 1.8f) largeIdx = static_cast<int>(i);
        }
        assert(smallIdx >= 0 && largeIdx >= 0);
        for (int idx : {smallIdx, largeIdx}) {
            const ra::Rock& r = gs.world.rocks[idx];
            float rockTopY = r.pos.y + r.sy * 1.10f;
            // Side penetration must push player out horizontally
            gs.playerPos = {r.pos.x + 0.1f, r.pos.y + 0.1f, r.pos.z + 0.1f};
            gs.playerVel = {0, 0, 0};
            gs.grounded = true;
            gs.update(0.016f, empty);
            float dXZ = (gs.playerPos - r.pos).lenXZ();
            assert(dXZ >= std::min(r.sx, r.sz) * 0.85f);

            // Dropping from above rock center lands cleanly on top
            gs.playerPos = {r.pos.x, rockTopY + 0.25f, r.pos.z};
            gs.playerVel = {0, -4.0f, 0};
            gs.grounded = false;
            for (int f = 0; f < 15; ++f) gs.update(0.02f, empty);
            assert(gs.playerPos.y >= rockTopY - 0.05f);
        }
        std::printf("[PASS] Solid rock collision (small & large) + stand-on-top\n");
    }

    // 21. Level bridge banks + approach trails (both realms) & open flat updraft sites
    {
        for (uint32_t realm : {0u, 1u}) {
            gs.switchRealm(realm);
            for (uint32_t i = 0; i < gs.world.buildingCount; ++i) {
                const ra::Building& b = gs.world.buildings[i];
                if (b.kind != ra::BLD_BRIDGE_WOOD && b.kind != ra::BLD_BRIDGE_STONE) continue;
                float off = (b.kind == ra::BLD_BRIDGE_WOOD ? 8.2f : 8.6f) * b.scale;
                float ca = std::cos(b.yaw), sa = std::sin(b.yaw);
                float xL = b.pos.x - ca * off, zL = b.pos.z + sa * off;
                float xR = b.pos.x + ca * off, zR = b.pos.z - sa * off;
                float yL = ra::terrainHeight(xL, zL);
                float yR = ra::terrainHeight(xR, zR);
                float tL = ra::trailMask(xL, zL);
                float tR = ra::trailMask(xR, zR);
                if (std::fabs(yL - yR) >= 0.45f || tL <= 0.35f || tR <= 0.35f) {
                    std::printf("[FAIL] Realm %u bridge (%.1f,%.1f): |yL-yR|=%.2f tL=%.2f tR=%.2f\n",
                        realm, b.pos.x, b.pos.z, std::fabs(yL - yR), tL, tR);
                    assert(false);
                }
            }
            for (uint32_t u = 0; u < gs.world.updraftCount; ++u) {
                const ra::Updraft& up = gs.world.updrafts[u];
                ra::Vec3 n = ra::terrainNormal(up.pos.x, up.pos.z);
                assert(n.y > 0.90f);
                for (uint32_t t = 0; t < gs.world.treeCount; ++t) {
                    assert((gs.world.trees[t].pos - up.pos).lenXZ() >= 10.0f);
                }
                for (uint32_t r = 0; r < gs.world.rockCount; ++r) {
                    assert((gs.world.rocks[r].pos - up.pos).lenXZ() >= 10.0f);
                }
            }
        }
        gs.switchRealm(0u);
        std::printf("[PASS] Level bridge banks & trails (R0+R1) + open flat updrafts\n");
    }

    // 22. Inward curve lean for rider & mount when turning right
    {
        int hIdx = -1;
        for (uint32_t i = 0; i < gs.world.animalCount; ++i) {
            if (gs.world.animals[i].kind == ra::ANIMAL_HORSE) { hIdx = static_cast<int>(i); break; }
        }
        assert(hIdx >= 0);
        gs.world.animals[hIdx].tamed = true;
        gs.playerPos = gs.world.animals[hIdx].pos + ra::Vec3{1.0f, 0, 0};
        gs.playerYaw = 0.0f;
        gs.camYaw = 0.0f;
        gs.turnLean = 0.0f;
        assert(gs.tryToggleMount());
        ra::InputState turnR{};
        turnR.moveZ = 1.0f;
        turnR.moveX = 1.0f; // right turn
        for (int f = 0; f < 18; ++f) gs.update(0.02f, turnR);
        assert(gs.turnLean > 0.05f);
        // Right vector in world space = fwd x up = (cos(yaw), 0, -sin(yaw)) negated -> (-cos(yaw), 0, sin(yaw))
        ra::Vec3 rightDir{-std::cos(gs.playerYaw), 0.0f, std::sin(gs.playerYaw)};
        float leanProj = ra::dot(gs.kTorsoUpW, rightDir);
        assert(leanProj > 0.02f);
        assert(gs.tryToggleMount());
        std::printf("[PASS] Inward curve lean (turnLean=%.3f, torsoRightProj=%.3f)\n", gs.turnLean, leanProj);
    }

    // 23. Winding covered cave, volcanoGlow ramp, WoW Giant scale, and jumping fish breach
    {
        const ra::MeshData& cm = gs.meshes.meshes[ra::MESH_CAVE_TUNNEL];
        float caveMaxY = -1e9f;
        for (uint32_t i = 0; i < cm.vertCount; ++i) caveMaxY = std::max(caveMaxY, cm.verts[i].py);
        assert(caveMaxY > 18.0f);

        const ra::MeshData& gm = gs.meshes.meshes[ra::MESH_GIANT_BODY];
        float giantMaxY = -1e9f;
        for (uint32_t i = 0; i < gm.vertCount; ++i) giantMaxY = std::max(giantMaxY, gm.verts[i].py);
        assert(giantMaxY >= 3.4f && giantMaxY <= 4.3f);

        gs.activeRealm = 0u;
        ra::setActiveRealm(0u);
        gs.caveFactor = 0.0f;
        gs.playerPos = gs.world.spawnPos;
        gs.buildRenderFrame(16.0f / 9.0f);
        float glowSpawn = gs.renderer.uniforms.volcanoGlow;
        gs.playerPos = gs.world.volcanoPos + ra::Vec3{45.0f, 0, 0};
        gs.buildRenderFrame(16.0f / 9.0f);
        float glowNear = gs.renderer.uniforms.volcanoGlow;
        assert(glowSpawn < 0.05f && glowNear > 0.5f);

        // Stand beside river until a fish breaches!
        float rz = 20.0f;
        float rx = ra::riverCenterX(rz) + 6.0f;
        gs.playerPos = {rx, ra::terrainHeight(rx, rz), rz};
        bool sawFish = false;
        for (int f = 0; f < 400 && !sawFish; ++f) {
            gs.update(0.04f, empty);
            for (int k = 0; k < ra::GameState::MAX_FISH; ++k) {
                if (gs.fish[k].active && gs.fish[k].peakH > 0.8f) { sawFish = true; break; }
            }
        }
        assert(sawFish);
        std::printf("[PASS] Cave height=%.1fm, WoW Giant=%.2fm, volcanoGlow=%.2f->%.2f, jumping fish breached\n",
            caveMaxY, giantMaxY, glowSpawn, glowNear);
    }

    // 24. Outward NPC & Giant arm wave (arm tip swings away from torso centerline in +X)
    {
        gs.switchRealm(0u);
        int humanIdx = -1, giantIdx = -1;
        for (uint32_t i = 0; i < gs.world.npcCount; ++i) {
            if (humanIdx < 0 && gs.world.npcs[i].kind != ra::NPC_GIANT) humanIdx = static_cast<int>(i);
            if (giantIdx < 0 && gs.world.npcs[i].kind == ra::NPC_GIANT) giantIdx = static_cast<int>(i);
        }
        assert(humanIdx >= 0 && giantIdx >= 0);
        auto checkOutwardWave = [&](int idx, const char* label) {
            ra::Npc& n = gs.world.npcs[idx];
            n.waveAmount = 1.0f;
            n.wavePhase = 0.0f;
            n.yaw = 0.0f;
            float baseLift = (n.kind == ra::NPC_GIANT) ? 2.45f : 2.42f;
            ra::Mat4 armRot = ra::Mat4::rotateZ(baseLift);
            // Local hanging arm vector (0, -1, 0) rotated by armRot:
            // column-major Mat4 * (0,-1,0,0) = (-m[4], -m[5], -m[6])
            float tipX = -armRot.m[4];
            float tipY = -armRot.m[5];
            if (tipX <= 0.45f || tipY <= 0.50f) {
                std::printf("[FAIL] %s arm wave points inward/down (tipX=%.3f, tipY=%.3f)\n", label, tipX, tipY);
                assert(false);
            }
            gs.playerPos = n.pos + ra::Vec3{3.0f, 0, 0};
            for (int f = 0; f < 10; ++f) gs.update(0.03f, empty);
            assert(n.waveAmount > 0.5f);
            gs.buildRenderFrame(16.0f / 9.0f);
            ra::MeshId armMesh = (n.kind == ra::NPC_GIANT) ? ra::MESH_GIANT_ARM : ra::MESH_NPC_ARM;
            bool foundRaisedArm = false;
            ra::Vec3 rightAxis{std::cos(n.yaw), 0.0f, -std::sin(n.yaw)};
            for (uint32_t b = 0; b < gs.renderer.batchCount; ++b) {
                if (gs.renderer.batches[b].meshId != static_cast<uint32_t>(armMesh)) continue;
                uint32_t start = gs.renderer.batches[b].start;
                uint32_t count = gs.renderer.batches[b].count;
                for (uint32_t k = 0; k < count; ++k) {
                    const float* m = gs.renderer.instances[start + k].model;
                    ra::Vec3 origin{m[12], m[13], m[14]};
                    if ((origin - n.pos).lenXZ() > 2.0f) continue;
                    // Local (0,-1,0) mapped by 3x3 upper-left gives (-m[4], -m[5], -m[6])
                    ra::Vec3 armDir{-m[4], -m[5], -m[6]};
                    float projOut = ra::dot(armDir, rightAxis);
                    if (armDir.y > 0.45f && projOut > 0.35f) foundRaisedArm = true;
                }
            }
            assert(foundRaisedArm);
        };
        checkOutwardWave(humanIdx, "NPC");
        checkOutwardWave(giantIdx, "Giant");
        std::printf("[PASS] Outward NPC & Giant arm wave verified in render transforms\n");
    }

    // 25. Deep waterfall lagoon & submerged seaweed in both realms
    {
        for (uint32_t realm : {0u, 1u}) {
            gs.switchRealm(realm);
            float bedY = ra::terrainHeight(-178.0f, -158.0f);
            bool hasW = false;
            float waterY = ra::waterLevelAt(-178.0f, -158.0f, hasW);
            if (!hasW || bedY >= 9.0f || waterY < 10.4f) {
                std::printf("[FAIL] Realm %u lagoon: hasW=%d bedY=%.2f waterY=%.2f\n", realm, hasW ? 1 : 0, bedY, waterY);
                assert(false);
            }
            if (gs.world.seaweedCount < 80) {
                std::printf("[FAIL] Realm %u seaweedCount=%u (expected >= 80)\n", realm, gs.world.seaweedCount);
                assert(false);
            }
            for (uint32_t s = 0; s < gs.world.seaweedCount; ++s) {
                const ra::Seaweed& sw = gs.world.seaweeds[s];
                bool swW = false;
                float swY = ra::waterLevelAt(sw.pos.x, sw.pos.z, swW);
                assert(swW && sw.pos.y < swY - 0.1f);
            }
        }
        gs.switchRealm(0u);
        std::printf("[PASS] Deep waterfall lagoon (<9m under 10.6m water) & %u seaweed clusters (R0+R1)\n", gs.world.seaweedCount);
    }

    // 26. Everest summit launch plateau, progressive snowstorm & mirrored Twin Peaks (R0+R1)
    {
        gs.switchRealm(0u);
        float platY = ra::terrainHeight(-308.0f, 6.0f);
        float lipY = ra::terrainHeight(-302.5f, 6.0f);
        assert(std::fabs(platY - 106.0f) < 3.0f && std::fabs(lipY - platY) < 2.5f);
        bool foundGliderOnPlateau = false;
        for (uint32_t i = 0; i < gs.world.pickupCount; ++i) {
            if (gs.world.pickups[i].tool == ra::TOOL_GLIDER) {
                float d = (gs.world.pickups[i].pos - ra::Vec3{-302.5f, 0.0f, 6.0f}).lenXZ();
                if (d < 4.5f) foundGliderOnPlateau = true;
            }
        }
        assert(foundGliderOnPlateau);

        // Snowstorm ramps up strictly along the ascending Everest trail to the summit plateau
        gs.caveFactor = 0.0f;
        gs.playerPos = {-282.0f, ra::terrainHeight(-282.0f, 58.0f), 58.0f};
        gs.buildRenderFrame(16.0f / 9.0f);
        float stormLow = gs.renderer.uniforms.snowStorm;
        gs.playerPos = {-306.0f, ra::terrainHeight(-306.0f, 44.0f), 44.0f};
        gs.buildRenderFrame(16.0f / 9.0f);
        float stormMid = gs.renderer.uniforms.snowStorm;
        gs.playerPos = {-308.0f, platY, 6.0f};
        gs.buildRenderFrame(16.0f / 9.0f);
        float stormTop = gs.renderer.uniforms.snowStorm;
        if (!(stormLow < stormMid && stormMid < stormTop && stormTop > 0.7f)) {
            std::printf("[FAIL] snowStorm gradient low=%.3f mid=%.3f top=%.3f\n", stormLow, stormMid, stormTop);
            assert(false);
        }

        // Mirrored Twin Peaks in Realm 1 (Volcano ~half Everest height from ground level)
        gs.switchRealm(1u);
        float r1BaseY = ra::terrainHeight(225.0f, -24.0f);
        float r1EvY = ra::terrainHeight(308.0f, 6.0f);
        float r1VolRimY = ra::terrainHeight(312.0f, -52.0f);
        for (int k = 0; k < 16; ++k) {
            float a = k * (ra::TWO_PI / 16.0f);
            float ry = ra::terrainHeight(312.0f + std::cos(a) * 14.0f, -52.0f + std::sin(a) * 14.0f);
            if (ry > r1VolRimY) r1VolRimY = ry;
        }
        float r1Ratio = (r1VolRimY - r1BaseY) / (r1EvY - r1BaseY);
        if (r1EvY < 98.0f || r1Ratio < 0.45f || r1Ratio > 0.55f) {
            std::printf("[FAIL] R1 Twin Peaks base=%.1f ev=%.1f volRim=%.1f ratio=%.3f\n", r1BaseY, r1EvY, r1VolRimY, r1Ratio);
            assert(false);
        }
        gs.switchRealm(0u);
        std::printf("[PASS] Everest plateau (%.1fm), snowStorm (%.2f->%.2f->%.2f) & mirrored R1 peaks (ratio=%.2f)\n",
            platY, stormLow, stormMid, stormTop, r1Ratio);
    }

    // 27. Cozy lantern point lights & 4-species size-varied trees
    {
        gs.switchRealm(0u);
        bool hasLantern = false;
        ra::Vec3 lanternPos{};
        for (uint32_t i = 0; i < gs.world.buildingCount; ++i) {
            if (gs.world.buildings[i].kind == ra::BLD_LANTERN_POST) {
                lanternPos = gs.world.buildings[i].pos;
                hasLantern = true;
                break;
            }
        }
        assert(hasLantern);
        gs.playerPos = lanternPos + ra::Vec3{2.0f, 0.0f, 2.0f};
        gs.buildRenderFrame(16.0f / 9.0f);
        assert(gs.renderer.pointLightCount >= 3);

        int cPine = 0, cOak = 0, cBirch = 0, cAncient = 0;
        float minScale = 1e9f, maxScale = 0.0f;
        for (uint32_t i = 0; i < gs.world.treeCount; ++i) {
            const ra::Tree& t = gs.world.trees[i];
            if (t.kind == ra::TREE_PINE) ++cPine;
            else if (t.kind == ra::TREE_OAK) ++cOak;
            else if (t.kind == ra::TREE_BIRCH) ++cBirch;
            else if (t.kind == ra::TREE_ANCIENT_PINE) ++cAncient;
            if (t.scale < minScale) minScale = t.scale;
            if (t.scale > maxScale) maxScale = t.scale;
        }
        assert(cPine > 0 && cOak > 0 && cBirch > 0 && cAncient > 0);
        assert(maxScale / minScale >= 2.2f);
        std::printf("[PASS] Cozy point lights (%u active) & tree variety (P=%d O=%d B=%d AP=%d scale %.2f..%.2f)\n",
            gs.renderer.pointLightCount, cPine, cOak, cBirch, cAncient, minScale, maxScale);
    }

    // 28. Fishing dock end-to-end loop: enter -> rod NOT in bag -> cast -> bite -> reel fight -> fish stacks -> exit
    {
        gs.switchRealm(0u);
        assert(gs.world.dockCount >= 3);
        const ra::FishingDock& dk = gs.world.docks[0];
        uint32_t bagSlotsBefore = gs.bag.count;
        uint32_t fishBefore = 0;
        for (uint32_t i = 0; i < gs.bag.count; ++i) {
            if (gs.bag[i].itemKind == ra::ITEM_FISH) fishBefore += gs.bag[i].count;
        }
        gs.playerPos = dk.rodPos + ra::Vec3{0.4f, 0.0f, 0.0f};
        gs.playerPos.y = dk.pos.y;
        assert(gs.tryToggleFishing());
        assert(gs.fishingPhase == 1);
        // Rod is never added to the player's bag!
        assert(gs.bag.count == bagSlotsBefore);

        auto catchOneFish = [&]() {
            assert(gs.fishingPhase == 1);
            ra::InputState holdReel{}; holdReel.reel = 1;
            ra::InputState noReel{}; noReel.reel = 0;
            // Ensure button is released before charging next cast
            gs.update(0.03f, noReel);
            // Charge cast for 12 ticks then release
            for (int f = 0; f < 12; ++f) gs.update(0.03f, holdReel);
            if (gs.fishingPhase != 2) {
                std::printf("[FAIL] Fishing phase=%d (expected 2), mode=%d, dock=%d, prevReel=%.1f\n",
                    gs.fishingPhase, static_cast<int>(gs.mode), gs.fishingDockIdx, gs.fishingPrevReel);
                assert(false);
            }
            gs.update(0.03f, noReel);
            assert(gs.fishingPhase == 3);
            // Wait until fish strikes (fishingTimer 1.6..3.2s)
            for (int f = 0; f < 200 && gs.fishingPhase == 3; ++f) gs.update(0.03f, noReel);
            assert(gs.fishingPhase == 4);
            // Pulsed reeling keeps tension safely below 0.85 while landing the fish
            for (int f = 0; f < 600 && gs.fishingPhase == 4; ++f) {
                ra::InputState ri{};
                ri.reel = (gs.fishingTension < 0.72f) ? 1 : 0;
                gs.update(0.03f, ri);
            }
            if (gs.fishingPhase != 1) {
                std::printf("[FAIL] Fishing fight did not finish: phase=%d dist=%.2f tension=%.2f\n",
                    gs.fishingPhase, gs.fishingDist, gs.fishingTension);
                assert(false);
            }
        };

        catchOneFish();
        uint32_t fishAfter1 = 0;
        for (uint32_t i = 0; i < gs.bag.count; ++i) {
            if (gs.bag[i].itemKind == ra::ITEM_FISH) fishAfter1 += gs.bag[i].count;
        }
        assert(fishAfter1 == fishBefore + 1);

        catchOneFish();
        uint32_t fishAfter2 = 0;
        for (uint32_t i = 0; i < gs.bag.count; ++i) {
            if (gs.bag[i].itemKind == ra::ITEM_FISH) fishAfter2 += gs.bag[i].count;
        }
        assert(fishAfter2 == fishBefore + 2);

        // Exit fishing cleanly
        assert(gs.tryToggleFishing());
        assert(gs.fishingPhase == 0);
        std::printf("[PASS] Fishing dock end-to-end (non-collectible rod, 2 catches stacked: %u -> %u)\n",
            fishBefore, fishAfter2);
    }

    // 29. Valheim Viking stone structures: runes/stone/moss materials, stone circles in both realms & walk-through arch collision
    {
        const ra::MeshId vikingMeshes[6] = {
            ra::MESH_RUIN_ARCH, ra::MESH_RUIN_PILLAR, ra::MESH_VIKING_MENHIR,
            ra::MESH_SHRINE_CAIRN, ra::MESH_ANCIENT_RELIC, ra::MESH_STONE_ARCH
        };
        for (ra::MeshId mid : vikingMeshes) {
            const ra::MeshData& m = gs.meshes.meshes[mid];
            bool hasRune = false, hasStone = false, hasMoss = false;
            for (uint32_t i = 0; i < m.vertCount; ++i) {
                const ra::Vertex& v = m.verts[i];
                if (v.matType > 4.5f && v.matType < 5.5f && v.r > 0.75f) hasRune = true;
                if (v.matType > 1.5f && v.matType < 2.5f) hasStone = true;
                if (v.matType > 0.5f && v.matType < 1.5f) hasMoss = true;
            }
            if (!hasRune || !hasStone || !hasMoss) {
                std::printf("[FAIL] Viking mesh %u materials: rune=%d stone=%d moss=%d\n",
                    static_cast<unsigned>(mid), hasRune ? 1 : 0, hasStone ? 1 : 0, hasMoss ? 1 : 0);
                assert(false);
            }
        }

        // Verify standing stone circles populated in BOTH realms without overflowing MAX_BUILDINGS
        int mR0 = 0, pR0 = 0, mR1 = 0, pR1 = 0;
        gs.switchRealm(0u);
        assert(gs.world.zoneCount == 16);
        assert(gs.world.buildingCount < ra::MAX_BUILDINGS);
        for (uint32_t i = 0; i < gs.world.buildingCount; ++i) {
            if (gs.world.buildings[i].kind == ra::BLD_VIKING_MENHIR) ++mR0;
            if (gs.world.buildings[i].kind == ra::BLD_RUIN_PILLAR) ++pR0;
        }
        assert(mR0 >= 15 && pR0 >= 10);

        gs.switchRealm(1u);
        assert(gs.world.buildingCount < ra::MAX_BUILDINGS);
        for (uint32_t i = 0; i < gs.world.buildingCount; ++i) {
            if (gs.world.buildings[i].kind == ra::BLD_VIKING_MENHIR) ++mR1;
            if (gs.world.buildings[i].kind == ra::BLD_RUIN_PILLAR) ++pR1;
        }
        assert(mR1 >= 10 && pR1 >= 6);

        // Verify knight walks straight through Eko-ruinen BLD_RUIN_ARCH center while colliding against pillars
        gs.switchRealm(0u);
        const ra::Building* arch = nullptr;
        for (uint32_t i = 0; i < gs.world.buildingCount; ++i) {
            if (gs.world.buildings[i].kind == ra::BLD_RUIN_ARCH) { arch = &gs.world.buildings[i]; break; }
        }
        assert(arch != nullptr);
        gs.mode = ra::MODE_PLAYING;
        gs.playerPos = arch->pos;
        gs.playerVel = {0, 0, 0};
        gs.grounded = true;
        gs.update(0.016f, empty);
        assert((gs.playerPos - arch->pos).lenXZ() < 0.05f); // open walk-through doorway!

        float sa, ca; ra::m_sincosf(arch->yaw, sa, ca);
        for (int side = -1; side <= 1; side += 2) {
            float lx = side * 2.55f * arch->scale;
            ra::Vec3 pillarCenter{arch->pos.x + ca * lx, arch->pos.y, arch->pos.z - sa * lx};
            gs.playerPos = pillarCenter + ra::Vec3{0.05f, 0.0f, 0.0f};
            gs.playerVel = {0, 0, 0};
            gs.grounded = true;
            gs.update(0.016f, empty);
            float dXZ = (gs.playerPos - pillarCenter).lenXZ();
            assert(dXZ >= 0.95f * arch->scale + 0.30f); // pushed cleanly out of solid monolith pillar!
        }

        std::printf("[PASS] Valheim Viking stones & circles (R0: M=%d P=%d, R1: M=%d P=%d, walk-through arch verified)\n",
            mR0, pR0, mR1, pR1);
    }

    // 30. World expansion (1280m), forest cottages & branch trails, zero rocks on trails,
    //     Valheim Forest Trolls, Glöddalen yellow->red->wine-red gradient, Jurassic Park dinosaurs & rim highlands
    {
        assert(ra::WORLD_SIZE == 1280.0f);

        auto checkNoRocksOnTrails = [&](uint32_t realm) {
            gs.switchRealm(realm);
            int violations = 0;
            for (uint32_t i = 0; i < gs.world.rockCount; ++i) {
                const ra::Rock& r = gs.world.rocks[i];
                float tm = ra::trailMask(r.pos.x, r.pos.z);
                if (tm >= 0.06f) {
                    std::printf("[FAIL] Realm %u rock %u at (%.1f, %.1f) has trailMask=%.3f\n",
                        realm, i, r.pos.x, r.pos.z, tm);
                    ++violations;
                }
            }
            assert(violations == 0);
        };
        checkNoRocksOnTrails(0u);
        checkNoRocksOnTrails(1u);

        auto countCottagesAndCheckTrails = [&](uint32_t realm, int minCottages, int minTrolls) {
            gs.switchRealm(realm);
            int cottages = 0, nearTreesOk = 0;
            for (uint32_t i = 0; i < gs.world.buildingCount; ++i) {
                const ra::Building& b = gs.world.buildings[i];
                if (b.kind != ra::BLD_FOREST_COTTAGE_A && b.kind != ra::BLD_FOREST_COTTAGE_B) continue;
                ++cottages;
                float bestTrail = 0.0f;
                for (float dx = -22.0f; dx <= 22.0f; dx += 2.0f) {
                    for (float dz = -22.0f; dz <= 22.0f; dz += 2.0f) {
                        float tm = ra::trailMask(b.pos.x + dx, b.pos.z + dz);
                        if (tm > bestTrail) bestTrail = tm;
                    }
                }
                if (bestTrail <= 0.35f) {
                    std::printf("[FAIL] Realm %u cottage at (%.1f, %.1f) missing nearby trail (best=%.3f)\n",
                        realm, b.pos.x, b.pos.z, bestTrail);
                    assert(false);
                }
                int tc = 0;
                for (uint32_t t = 0; t < gs.world.treeCount; ++t) {
                    if ((gs.world.trees[t].pos - b.pos).lenXZ() < 34.0f) ++tc;
                }
                if (tc >= 4) ++nearTreesOk;
            }
            assert(cottages >= minCottages && nearTreesOk == cottages);

            int trolls = 0, trollIdx = -1;
            for (uint32_t i = 0; i < gs.world.npcCount; ++i) {
                if (gs.world.npcs[i].kind == ra::NPC_VALHEIM_TROLL) {
                    if (trollIdx < 0) trollIdx = static_cast<int>(i);
                    ++trolls;
                }
            }
            assert(trolls >= minTrolls && trollIdx >= 0);
            ra::Npc& tr = gs.world.npcs[trollIdx];
            tr.waveAmount = 0.0f;
            gs.mode = ra::MODE_PLAYING;
            gs.playerPos = tr.pos + ra::Vec3{6.0f, 0.0f, 0.0f};
            for (int f = 0; f < 16; ++f) gs.update(0.03f, empty);
            assert(tr.waveAmount > 0.5f);
            // Verify outward arm wave vector in render output
            gs.buildRenderFrame(16.0f / 9.0f);
            ra::Vec3 rightAxis{std::cos(tr.yaw), 0.0f, -std::sin(tr.yaw)};
            bool foundTrollWave = false;
            for (uint32_t b = 0; b < gs.renderer.batchCount; ++b) {
                if (gs.renderer.batches[b].meshId != static_cast<uint32_t>(ra::MESH_VTROLL_ARM)) continue;
                uint32_t start = gs.renderer.batches[b].start;
                uint32_t count = gs.renderer.batches[b].count;
                for (uint32_t k = 0; k < count; ++k) {
                    const float* m = gs.renderer.instances[start + k].model;
                    if ((ra::Vec3{m[12], m[13], m[14]} - tr.pos).lenXZ() > 2.5f) continue;
                    ra::Vec3 armDir{-m[4], -m[5], -m[6]};
                    if (armDir.y > 0.45f && ra::dot(armDir, rightAxis) > 0.35f) foundTrollWave = true;
                }
            }
            assert(foundTrollWave);
            return std::pair<int, int>{cottages, trolls};
        };

        auto ct0 = countCottagesAndCheckTrails(0u, 5, 3);
        // Ensure zero dinosaurs in Realm 0
        for (uint32_t i = 0; i < gs.world.animalCount; ++i) {
            assert(gs.world.animals[i].kind < ra::ANIMAL_DINO_TRICERATOPS);
        }

        auto ct1 = countCottagesAndCheckTrails(1u, 3, 2);

        // Glöddalen yellow (east) -> red (center) -> wine-red/burgundy (west) gradient
        float bEast = ra::realm1ColorBand(220.0f, 0.0f);
        float bMid  = ra::realm1ColorBand(-60.0f, 0.0f);
        float bWest = ra::realm1ColorBand(-360.0f, 0.0f);
        assert(bEast < bMid && bMid < bWest);
        assert(bEast < 0.25f && bWest > 0.80f);

        auto avgTerrainCol = [&](float tx, float tz) -> ra::Vec3 {
            ra::Vec3 sum{0, 0, 0};
            int cnt = 0;
            for (uint32_t c = 0; c < ra::CHUNK_GRID * ra::CHUNK_GRID; ++c) {
                const ra::MeshData& m = gs.meshes.meshes[ra::MESH_TERRAIN_START + c];
                for (uint32_t v = 0; v < m.vertCount; ++v) {
                    const ra::Vertex& vt = m.verts[v];
                    if (std::fabs(vt.px - tx) < 35.0f && std::fabs(vt.pz - tz) < 35.0f && vt.py < 36.0f) {
                        sum += {vt.r, vt.g, vt.b};
                        ++cnt;
                    }
                }
            }
            assert(cnt > 0);
            return sum * (1.0f / static_cast<float>(cnt));
        };
        ra::Vec3 cEast = avgTerrainCol(180.0f, 100.0f);
        ra::Vec3 cMid  = avgTerrainCol(-40.0f, 100.0f);
        ra::Vec3 cWest = avgTerrainCol(-340.0f, 60.0f);
        // Yellow east has much higher green than red center; burgundy west has darker red and blue > green or lower green/red ratio
        if (!(cEast.y > cMid.y + 0.12f && cMid.x > cWest.x && cWest.z >= cWest.y * 0.7f)) {
            std::printf("[FAIL] R1 gradient east=(%.2f,%.2f,%.2f) mid=(%.2f,%.2f,%.2f) west=(%.2f,%.2f,%.2f)\n",
                cEast.x, cEast.y, cEast.z, cMid.x, cMid.y, cMid.z, cWest.x, cWest.y, cWest.z);
            assert(false);
        }

        // Dinosaurs exclusively in Realm 1: all 4 species, moderate Brachiosaurus, mountable +60 speed
        int cTric = 0, cSteg = 0, cBrach = 0, cPara = 0;
        for (uint32_t i = 0; i < gs.world.animalCount; ++i) {
            switch (gs.world.animals[i].kind) {
                case ra::ANIMAL_DINO_TRICERATOPS: ++cTric; break;
                case ra::ANIMAL_DINO_STEGOSAURUS: ++cSteg; break;
                case ra::ANIMAL_DINO_BRACHIOSAURUS: ++cBrach; break;
                case ra::ANIMAL_DINO_PARASAUROLOPHUS: ++cPara; break;
                default: break;
            }
        }
        int totalDinos = cTric + cSteg + cBrach + cPara;
        assert(totalDinos >= 18 && cTric > 0 && cSteg > 0 && cBrach > 0 && cPara > 0);

        // Verify Brachiosaurus height stays moderate (<= 6.8m)
        float brachMaxY = 0.0f;
        for (uint32_t i = 0; i < gs.meshes.meshes[ra::MESH_DINO_BRACH_NECK].vertCount; ++i) {
            float y = 2.52f + gs.meshes.meshes[ra::MESH_DINO_BRACH_NECK].verts[i].py;
            if (y > brachMaxY) brachMaxY = y;
        }
        assert(brachMaxY > 4.5f && brachMaxY <= 6.8f);

        // Mount Triceratops, Stegosaurus & Parasaurolophus -> +60 speed
        for (ra::AnimalKind dk : {ra::ANIMAL_DINO_TRICERATOPS, ra::ANIMAL_DINO_STEGOSAURUS, ra::ANIMAL_DINO_PARASAUROLOPHUS}) {
            int idx = -1;
            for (uint32_t i = 0; i < gs.world.animalCount; ++i) {
                if (gs.world.animals[i].kind == dk) { idx = static_cast<int>(i); break; }
            }
            assert(idx >= 0);
            gs.playerPos = gs.world.animals[idx].pos + ra::Vec3{1.5f, 0, 0};
            gs.update(0.016f, empty);
            assert(gs.tryToggleMount());
            gs.update(0.016f, empty);
            assert(gs.hud.mounted == 1 && gs.hud.speedBonus == 60 && gs.hud.movementSpeed == 160);
            assert(gs.tryToggleMount());
        }

        // Elevated rim highlands along outer perimeter of BOTH realms (clearly elevated, strictly below Everest 106m)
        auto checkRimHighlands = [&](uint32_t realm) {
            gs.switchRealm(realm);
            float maxRim = 0.0f;
            float evX = (realm == 0u) ? -308.0f : 308.0f;
            for (float x = -580.0f; x <= 580.0f; x += 28.0f) {
                for (float z = -580.0f; z <= 580.0f; z += 28.0f) {
                    float dEdge = std::max(std::fabs(x), std::fabs(z));
                    float dEv = std::hypot(x - evX, z - 4.0f);
                    if (dEdge >= 410.0f && dEdge <= 575.0f && dEv > 110.0f) {
                        float y = ra::terrainHeight(x, z);
                        if (y > maxRim) maxRim = y;
                    }
                }
            }
            if (!(maxRim >= 58.0f && maxRim < 95.0f)) {
                std::printf("[FAIL] Realm %u rim highland max=%.2f (expected 58..95)\n", realm, maxRim);
                assert(false);
            }
            return maxRim;
        };
        float rim0 = checkRimHighlands(0u);
        float rim1 = checkRimHighlands(1u);
        gs.switchRealm(0u);

        std::printf("[PASS] World expansion 1280m (cottages R0=%d R1=%d, 0 rocks on trails, Trolls R0=%d R1=%d, dinos=%d [T=%d S=%d B=%d(%.1fm) P=%d], rim=%.1f/%.1fm)\n",
            ct0.first, ct1.first, ct0.second, ct1.second, totalDinos, cTric, cSteg, cBrach, brachMaxY, cPara, rim0, rim1);
    }

    // 31. Complete stump-houses (0 overflow), unobstructed dock ramps, camera-vs-building guard,
    //     zero NPCs in water, mountain-edge Yetis (y 28..74m), and 6 varied fish species
    {
        assert(gs.meshes.overflowCount == 0);
        const ra::MeshData& tc = gs.meshes.meshes[ra::MESH_TROLL_COTTAGE];
        float tcMaxY = -1e9f;
        for (uint32_t i = 0; i < tc.vertCount; ++i) tcMaxY = std::max(tcMaxY, tc.verts[i].py);
        assert(tc.vertCount > 1200 && tcMaxY > 4.5f);
        assert(gs.meshes.meshes[ra::MESH_FOREST_COTTAGE_B].vertCount > 1200);

        auto verifyRealmDocksNpcsYetis = [&](uint32_t realm) {
            gs.switchRealm(realm);
            // Walkable continuous ramp on every fishing dock + zero overlapping cottages/rocks
            for (uint32_t d = 0; d < gs.world.dockCount; ++d) {
                const ra::FishingDock& dk = gs.world.docks[d];
                float prevH = -1e9f;
                for (float lx = -2.4f; lx <= 6.2f; lx += 0.4f) {
                    float wx = dk.pos.x + dk.waterDir.x * lx;
                    float wz = dk.pos.z + dk.waterDir.z * lx;
                    float hy = ra::dockDeckHeightAt(gs.world, wx, wz);
                    if (hy <= -1e8f) {
                        std::printf("[FAIL] R%u dock %u missing deck/ramp at lx=%.2f\n", realm, d, lx);
                        assert(false);
                    }
                    if (prevH > -1e8f) assert(std::fabs(hy - prevH) < 0.25f);
                    prevH = hy;
                }
                ra::Vec3 rampPt = dk.pos - dk.waterDir * 2.0f;
                for (uint32_t b = 0; b < gs.world.buildingCount; ++b) {
                    const ra::Building& bld = gs.world.buildings[b];
                    if (bld.kind == ra::BLD_FISHING_DOCK || bld.kind == ra::BLD_LANTERN_POST || bld.kind == ra::BLD_BUSH || bld.kind == ra::BLD_CAVE_TUNNEL) continue;
                    float dDeck = (bld.pos - dk.pos).lenXZ();
                    float dRamp = (bld.pos - rampPt).lenXZ();
                    if (dDeck < 7.5f || dRamp < 7.5f) {
                        std::printf("[FAIL] R%u dock %u blocked by building kind=%d at dDeck=%.2f dRamp=%.2f\n",
                            realm, d, static_cast<int>(bld.kind), dDeck, dRamp);
                        assert(false);
                    }
                }
                for (uint32_t r = 0; r < gs.world.rockCount; ++r) {
                    const ra::Rock& rk = gs.world.rocks[r];
                    if ((rk.pos - dk.pos).lenXZ() < 7.5f || (rk.pos - rampPt).lenXZ() < 7.5f) {
                        std::printf("[FAIL] R%u dock %u blocked by rock %u\n", realm, d, r);
                        assert(false);
                    }
                }
            }

            // ZERO NPCs standing in water (must be dry land OR elevated dock/bridge deck >= waterY + 0.45m)
            int yetiCount = 0;
            for (uint32_t i = 0; i < gs.world.npcCount; ++i) {
                const ra::Npc& n = gs.world.npcs[i];
                bool hasW = false;
                float wy = ra::waterLevelAt(n.pos.x, n.pos.z, hasW);
                if (hasW && n.pos.y < wy + 0.45f) {
                    std::printf("[FAIL] R%u NPC '%s' standing in water at (%.1f, %.1f) y=%.2f < wy=%.2f+0.45\n",
                        realm, n.name, n.pos.x, n.pos.z, n.pos.y, wy);
                    assert(false);
                }
                if (n.kind == ra::NPC_GIANT) {
                    ++yetiCount;
                    if (n.pos.y < 28.0f || n.pos.y > 74.0f || hasW) {
                        std::printf("[FAIL] R%u Yeti '%s' out of mountain-edge band y=%.2f (expected 28..74)\n",
                            realm, n.name, n.pos.y);
                        assert(false);
                    }
                }
            }
            assert(yetiCount >= (realm == 0u ? 5 : 3));

            // Advance 80 patrol ticks and verify ALL Yetis stay inside [28..74m] & dry
            gs.mode = ra::MODE_PLAYING;
            gs.playerPos = {0, ra::terrainHeight(0, 0), 0};
            for (int t = 0; t < 80; ++t) gs.update(0.05f, empty);
            for (uint32_t i = 0; i < gs.world.npcCount; ++i) {
                const ra::Npc& n = gs.world.npcs[i];
                if (n.kind != ra::NPC_GIANT) continue;
                bool hasW = false;
                ra::waterLevelAt(n.pos.x, n.pos.z, hasW);
                if (n.pos.y < 28.0f || n.pos.y > 74.0f || hasW) {
                    std::printf("[FAIL] R%u Yeti '%s' drifted out of band after patrol: y=%.2f hasW=%d\n",
                        realm, n.name, n.pos.y, hasW ? 1 : 0);
                    assert(false);
                }
            }
            return yetiCount;
        };
        int y0 = verifyRealmDocksNpcsYetis(0u);
        int y1 = verifyRealmDocksNpcsYetis(1u);

        // Camera-vs-building clipping guard: camera positioned directly through BLD_TROLL_COTTAGE is pushed outside
        gs.switchRealm(0u);
        const ra::Building* tcBld = nullptr;
        for (uint32_t i = 0; i < gs.world.buildingCount; ++i) {
            if (gs.world.buildings[i].kind == ra::BLD_TROLL_COTTAGE) { tcBld = &gs.world.buildings[i]; break; }
        }
        assert(tcBld != nullptr);
        gs.mode = ra::MODE_PLAYING;
        gs.caveFactor = 0.0f;
        gs.mountedAnimalIdx = -1;
        gs.fishingPhase = 0;
        gs.camYaw = 0.0f;
        gs.camPitch = 0.12f;
        gs.camDist = 11.0f;
        gs.smoothCamDist = 11.0f;
        gs.playerPos = {tcBld->pos.x, ra::terrainHeight(tcBld->pos.x, tcBld->pos.z - 6.8f), tcBld->pos.z - 6.8f};
        gs.smoothCamY = gs.playerPos.y;
        gs.buildRenderFrame(16.0f / 9.0f);
        float camDistToHouse = (gs.renderer.camPos - tcBld->pos).lenXZ();
        assert(camDistToHouse >= tcBld->collRadius && camDistToHouse < 12.0f);

        // Multi-species fish variety: 24 ambient fish, all 6 species, varied size & speed
        assert(ra::GameState::MAX_AMBIENT_FISH >= 24);
        bool seenSp[6]{};
        float minSc = 1e9f, maxSc = 0.0f, minSpd = 1e9f, maxSpd = 0.0f;
        for (int i = 0; i < ra::GameState::MAX_AMBIENT_FISH; ++i) {
            const auto& f = gs.ambientFish[i];
            seenSp[f.species % 6] = true;
            minSc = std::min(minSc, f.scale);
            maxSc = std::max(maxSc, f.scale);
            minSpd = std::min(minSpd, f.speed);
            maxSpd = std::max(maxSpd, f.speed);
        }
        for (int s = 0; s < 6; ++s) assert(seenSp[s]);
        assert(maxSc / minSc >= 2.0f && maxSpd / minSpd >= 2.0f);

        std::printf("[PASS] Complete cottages (0 overflow, tcV=%u maxY=%.1fm), clear dock ramps, cam guard (%.2fm>=%.2fm), dry NPCs, Yetis R0=%d R1=%d (28..74m), 6 fish species (sz %.2f..%.2f, spd %.2f..%.2f)\n",
            tc.vertCount, tcMaxY, camDistToHouse, tcBld->collRadius, y0, y1, minSc, maxSc, minSpd, maxSpd);
    }

    // 32. 11-part polish: waterfall spring & volumetric mesh, cottage shaders 16/17 & materials,
    //     all docks facing open water (locked during fishing), swimming buoyancy (never on bridges/docks),
    //     baked terrain cast shadows, submerged caustics vs dry shore glitter encoding, and smooth trail junctions
    {
        const char* cotVS = get_shader(16);
        const char* cotFS = get_shader(17);
        assert(cotVS && cotVS[0] != '\0' && cotFS && cotFS[0] != '\0');
        assert(gs.meshes.overflowCount == 0);

        // Verify upper spring pool & rocky waterfall escarpment
        gs.switchRealm(0u);
        bool hasSp = false;
        float spY = ra::waterLevelAt(-205.0f, -185.0f, hasSp);
        float spBed = ra::terrainHeight(-205.0f, -185.0f);
        assert(hasSp && std::fabs(spY - 36.2f) < 0.35f && spBed < 35.0f);
        ra::BiomeSample bwLip = ra::sampleBiome(-192.5f, -172.5f);
        assert(bwLip.rock > 0.7f);

        // Verify volumetric MESH_WATERFALL contains pool (0), spillway (1), and column (2)
        const ra::MeshData& wf = gs.meshes.meshes[ra::MESH_WATERFALL];
        bool wf0 = false, wf1 = false, wf2 = false;
        for (uint32_t i = 0; i < wf.vertCount; ++i) {
            int mt = static_cast<int>(wf.verts[i].matType + 0.5f);
            if (mt == 0) wf0 = true;
            else if (mt == 1) wf1 = true;
            else if (mt == 2) wf2 = true;
        }
        assert(wf.vertCount > 400 && wf0 && wf1 && wf2);

        // Verify cottage meshes carry glowing window (15) + cobble/plaster/oak/thatch/moss sub-materials
        const ra::MeshId cotMeshes[5] = {
            ra::MESH_COTTAGE, ra::MESH_MILL_CABIN, ra::MESH_TROLL_COTTAGE,
            ra::MESH_FOREST_COTTAGE_A, ra::MESH_FOREST_COTTAGE_B
        };
        for (ra::MeshId cm : cotMeshes) {
            const ra::MeshData& m = gs.meshes.meshes[cm];
            bool hasWin = false, hasShell = false;
            for (uint32_t i = 0; i < m.vertCount; ++i) {
                int mt = static_cast<int>(m.verts[i].matType + 0.5f);
                if (mt == 15) hasWin = true;
                if (mt == 2 || mt == 11 || mt == 12 || mt == 13 || mt == 14) hasShell = true;
            }
            if (!hasWin || !hasShell) {
                std::printf("[FAIL] Cottage mesh %u missing materials: win=%d shell=%d\n",
                    static_cast<unsigned>(cm), hasWin ? 1 : 0, hasShell ? 1 : 0);
                assert(false);
            }
        }

        // Verify ALL docks in BOTH realms face open water & lock angler yaw toward water during fishing
        for (uint32_t realm : {0u, 1u}) {
            gs.switchRealm(realm);
            for (uint32_t d = 0; d < gs.world.dockCount; ++d) {
                const ra::FishingDock& dk = gs.world.docks[d];
                bool openW = false;
                ra::waterLevelAt(dk.pos.x + dk.waterDir.x * 10.0f, dk.pos.z + dk.waterDir.z * 10.0f, openW);
                if (!openW) {
                    std::printf("[FAIL] R%u dock %u does not face open water at +10m!\n", realm, d);
                    assert(false);
                }
                gs.mode = ra::MODE_PLAYING;
                gs.mountedAnimalIdx = -1;
                gs.fishingPhase = 0;
                gs.playerPos = dk.rodPos;
                gs.playerPos.y = dk.pos.y + 0.5f;
                assert(gs.tryToggleFishing());
                ra::Vec3 facing{std::sin(gs.playerYaw), 0.0f, std::cos(gs.playerYaw)};
                assert(ra::dot(facing, dk.waterDir) > 0.99f);
                // Force wrong yaw & run 20 fishing ticks -> stays locked toward water!
                gs.playerYaw += 2.4f;
                ra::InputState turnIn{}; turnIn.moveX = 1.0f; turnIn.lookDX = 0.5f;
                for (int t = 0; t < 20; ++t) gs.update(0.03f, turnIn);
                facing = {std::sin(gs.playerYaw), 0.0f, std::cos(gs.playerYaw)};
                assert(ra::dot(facing, dk.waterDir) > 0.99f);
                assert(gs.tryToggleFishing());
            }
        }

        // Verify swimming buoyancy in deep lagoon water, exit on dry land, and NEVER on dock/bridge
        gs.switchRealm(0u);
        gs.mode = ra::MODE_PLAYING;
        gs.mountedAnimalIdx = -1;
        gs.swimming = false;
        const ra::FishingDock& dk0 = gs.world.docks[0];
        ra::Vec3 deepPt = dk0.pos + dk0.waterDir * 11.0f;
        bool hasDw = false;
        float dwY = ra::waterLevelAt(deepPt.x, deepPt.z, hasDw);
        assert(hasDw);
        gs.playerPos = {deepPt.x, dwY - 1.1f, deepPt.z};
        gs.playerVel = {0, 0, 0};
        for (int t = 0; t < 25; ++t) gs.update(0.03f, empty);
        assert(gs.swimming);
        assert(std::fabs(gs.playerPos.y - (dwY - 0.95f)) < 0.25f);
        // Move to dry hilltop -> exits swimming
        gs.playerPos = {gs.world.spawnPos.x, gs.world.spawnPos.y, gs.world.spawnPos.z};
        gs.update(0.03f, empty);
        assert(!gs.swimming);
        // Stand directly on dock deck above water -> does NOT swim
        gs.playerPos = {dk0.pos.x + dk0.waterDir.x * 4.5f, dk0.pos.y + 0.55f, dk0.pos.z + dk0.waterDir.z * 4.5f};
        gs.playerVel = {0, 0, 0};
        for (int t = 0; t < 10; ++t) gs.update(0.03f, empty);
        assert(!gs.swimming);
        // Stand on a bridge deck -> does NOT swim
        for (uint32_t b = 0; b < gs.world.buildingCount; ++b) {
            const ra::Building& bld = gs.world.buildings[b];
            if (bld.kind == ra::BLD_BRIDGE_WOOD || bld.kind == ra::BLD_BRIDGE_STONE) {
                float bh = ra::bridgeDeckHeightAt(gs.world, bld.pos.x, bld.pos.z);
                if (bh > -1e8f) {
                    gs.playerPos = {bld.pos.x, bh + 0.05f, bld.pos.z};
                    gs.playerVel = {0, 0, 0};
                    for (int t = 0; t < 6; ++t) gs.update(0.03f, empty);
                    assert(!gs.swimming);
                    break;
                }
            }
        }

        // Verify baked terrain cast shadows (ao < 0.72), submerged caustics (windWeight < -0.05),
        // and dry shore glitter (windWeight > 0.05)
        float minAo = 1.0f;
        int nSubmerged = 0, nShoreGlitter = 0;
        for (uint32_t c = 0; c < ra::CHUNK_GRID * ra::CHUNK_GRID; ++c) {
            const ra::MeshData& m = gs.meshes.meshes[ra::MESH_TERRAIN_START + c];
            for (uint32_t i = 0; i < m.vertCount; ++i) {
                const ra::Vertex& v = m.verts[i];
                if (v.ao < minAo) minAo = v.ao;
                if (v.windWeight < -0.05f) ++nSubmerged;
                else if (v.windWeight > 0.05f) ++nShoreGlitter;
            }
        }
        assert(minAo < 0.72f && nSubmerged > 20 && nShoreGlitter > 20);

        // Smooth trail junctions check (continuous main trail mask + zero rocks on trails)
        float mainZ0 = ra::mainTrailZ(0u, 0.0f);
        assert(ra::trailMask(0.0f, mainZ0) > 0.85f);
        for (uint32_t i = 0; i < gs.world.rockCount; ++i) {
            assert(ra::trailMask(gs.world.rocks[i].pos.x, gs.world.rocks[i].pos.z) < 0.06f);
        }

        std::printf("[PASS] 11-part polish (spring=%.1fm bed=%.1fm rock=%.2f, wfV=%u, cottage shaders 16/17, docks water-facing, swim OK, minAO=%.2f sub=%d glitter=%d)\n",
            spY, spBed, bwLip.rock, wf.vertCount, minAo, nSubmerged, nShoreGlitter);
    }

    // 33. Rounded low riverbanks, smooth zero-spike bridge entry/exit, arched curved railings,
    //     railing side collision, and jumping onto railings
    {
        assert(gs.meshes.overflowCount == 0);
        // Check rounded, low riverbanks on both sides of R0 & R1 rivers
        float maxBankH5 = 0.0f;
        float minBankNy4 = 1.0f;
        for (uint32_t realm : {0u, 1u}) {
            gs.switchRealm(realm);
            for (float z = -140.0f; z <= 140.0f; z += 40.0f) {
                float cx = ra::riverCenterX(z);
                float hw = ra::riverHalfWidth(z);
                float wy = ra::riverWaterHeight(z);
                for (int side = -1; side <= 1; side += 2) {
                    float h15 = ra::terrainHeight(cx + side * (hw + 1.5f), z);
                    float h50 = ra::terrainHeight(cx + side * (hw + 5.0f), z);
                    ra::Vec3 n40 = ra::terrainNormal(cx + side * (hw + 4.0f), z);
                    if (h15 < wy + 0.35f) {
                        std::printf("[FAIL] R%u bank wet at z=%.0f side=%d: h=%.2f < wy=%.2f+0.35\n", realm, z, side, h15, wy);
                        assert(false);
                    }
                    if (h50 - wy >= 4.5f) {
                        std::printf("[FAIL] R%u bank too tall at z=%.0f side=%d: h-wy=%.2f\n", realm, z, side, h50 - wy);
                        assert(false);
                    }
                    if (n40.y <= 0.78f) {
                        std::printf("[FAIL] R%u bank too steep at z=%.0f side=%d: n.y=%.2f\n", realm, z, side, n40.y);
                        assert(false);
                    }
                    maxBankH5 = std::max(maxBankH5, h50 - wy);
                    minBankNy4 = std::min(minBankNy4, n40.y);
                }
            }
        }

        // Check zero sky-spike walking across EVERY bridge in R0 and R1
        float maxStepDelta = 0.0f;
        for (uint32_t realm : {0u, 1u}) {
            gs.switchRealm(realm);
            for (uint32_t i = 0; i < gs.world.buildingCount; ++i) {
                const ra::Building& b = gs.world.buildings[i];
                if (b.kind != ra::BLD_BRIDGE_WOOD && b.kind != ra::BLD_BRIDGE_STONE) continue;
                float halfLen = ra::bridgeHalfSpanLocal(b.kind) * b.scale;
                float s = std::sin(b.yaw), c = std::cos(b.yaw);
                float prevY = -1e9f;
                for (float lx = -13.0f; lx <= 13.0f; lx += 0.5f) {
                    float wx = b.pos.x + lx * c;
                    float wz = b.pos.z - lx * s;
                    float th = ra::terrainHeight(wx, wz);
                    float bh = ra::bridgeDeckHeightAt(gs.world, wx, wz, 0.0f);
                    if (std::fabs(lx) <= halfLen - 0.5f && bh > -1e8f) {
                        if (th > bh + 0.10f) {
                            std::printf("[FAIL] R%u bridge kind=%d terrain spike at lx=%.1f: th=%.2f > bh=%.2f\n",
                                realm, static_cast<int>(b.kind), lx, th, bh);
                            assert(false);
                        }
                    }
                    float gy = std::max(th, bh);
                    if (prevY > -1e8f) {
                        float dy = std::fabs(gy - prevY);
                        maxStepDelta = std::max(maxStepDelta, dy);
                        if (dy >= 0.35f) {
                            std::printf("[FAIL] R%u bridge kind=%d step jump at lx=%.1f: dy=%.2f (prev=%.2f cur=%.2f)\n",
                                realm, static_cast<int>(b.kind), lx, dy, prevY, gy);
                            assert(false);
                        }
                    }
                    prevY = gy;
                }
            }
        }

        // Verify arched curved railings on BOTH bridge meshes (center significantly higher than ends)
        auto checkCurvedRail = [&](ra::MeshId mid, float railZMin, float minArchRise) {
            const ra::MeshData& m = gs.meshes.meshes[mid];
            float maxCenterY = -1e9f, maxEndY = -1e9f;
            for (uint32_t i = 0; i < m.vertCount; ++i) {
                const ra::Vertex& v = m.verts[i];
                if (std::fabs(v.pz) < railZMin) continue;
                if (std::fabs(v.px) < 1.5f) maxCenterY = std::max(maxCenterY, v.py);
                if (std::fabs(v.px) > 6.5f && std::fabs(v.px) < 8.1f) maxEndY = std::max(maxEndY, v.py);
            }
            if (maxCenterY - maxEndY < minArchRise) {
                std::printf("[FAIL] Bridge mesh %u rail not arched: center=%.2f end=%.2f (rise=%.2f < %.2f)\n",
                    static_cast<unsigned>(mid), maxCenterY, maxEndY, maxCenterY - maxEndY, minArchRise);
                assert(false);
            }
            return maxCenterY - maxEndY;
        };
        float wRise = checkCurvedRail(ra::MESH_BRIDGE_WOOD, 1.90f, 0.70f);
        float sRise = checkCurvedRail(ra::MESH_BRIDGE_STONE, 2.20f, 0.35f);

        // Verify railing side collision & jump-on-top on R0 wood & stone bridges
        gs.switchRealm(0u);
        gs.mode = ra::MODE_PLAYING;
        gs.mountedAnimalIdx = -1;
        gs.swimming = false;
        for (ra::BuildingKind bk : {ra::BLD_BRIDGE_WOOD, ra::BLD_BRIDGE_STONE}) {
            const ra::Building* br = nullptr;
            for (uint32_t i = 0; i < gs.world.buildingCount; ++i) {
                if (gs.world.buildings[i].kind == bk) { br = &gs.world.buildings[i]; break; }
            }
            assert(br != nullptr);
            float sa = std::sin(br->yaw), ca = std::cos(br->yaw);
            float deckY = br->pos.y + ra::bridgeDeckTopYLocal(bk, 0.0f) * br->scale;
            float railZ = ra::bridgeRailCenterZLocal(bk) * br->scale;
            float railHT = ra::bridgeRailHalfThickLocal(bk) * br->scale;
            float railTopY = br->pos.y + ra::bridgeRailTopYLocal(bk, 0.0f) * br->scale;

            // Walk sideways (+local Z) from deck center into railing -> blocked cleanly inside!
            gs.playerPos = {br->pos.x, deckY, br->pos.z};
            gs.playerVel = {0, 0, 0};
            gs.grounded = true;
            gs.camYaw = br->yaw;
            // Drive directly along world (+local Z) = (sin(yaw), 0, cos(yaw))
            for (int f = 0; f < 40; ++f) {
                float step = 0.25f;
                gs.playerPos.x += sa * step;
                gs.playerPos.z += ca * step;
                gs.update(0.02f, empty);
            }
            float dx = gs.playerPos.x - br->pos.x, dz = gs.playerPos.z - br->pos.z;
            float lz = dx * sa + dz * ca;
            if (lz > railZ - railHT + 0.02f) {
                std::printf("[FAIL] Bridge kind=%d railing failed to block side walk: lz=%.2f > %.2f\n",
                    static_cast<int>(bk), lz, railZ - railHT);
                assert(false);
            }

            // Jump up onto railing top -> lands cleanly ON TOP & grounded!
            float dropX = br->pos.x + sa * railZ;
            float dropZ = br->pos.z + ca * railZ;
            gs.playerPos = {dropX, railTopY + 0.35f, dropZ};
            gs.playerVel = {0, 0.0f, 0};
            gs.grounded = false;
            for (int f = 0; f < 30; ++f) gs.update(0.02f, empty);
            if (!(gs.playerPos.y >= railTopY - 0.06f && gs.grounded)) {
                std::printf("[FAIL] Bridge kind=%d jump-on-top railing failed: y=%.2f railTop=%.2f grounded=%d\n",
                    static_cast<int>(bk), gs.playerPos.y, railTopY, gs.grounded ? 1 : 0);
                assert(false);
            }
        }

        std::printf("[PASS] Rounded riverbanks (maxH5=%.2fm minNy=%.2f), zero bridge spikes (maxStep=%.2fm), curved rails (W=+%.2fm S=+%.2fm), railing collision & jump-on-top OK\n",
            maxBankH5, minBankNy4, maxStepDelta, wRise, sRise);
    }

    // 34. 4-Pillar Realism Upgrade: N=56 terrain, shore props, 2-cascade CSM, PBR/flow/SSR shaders & memory budget
    {
        assert(ra::MESH_COUNT == 167);
        assert(gs.meshes.meshes[ra::MESH_TERRAIN_START].vertCount == 57u * 57u);

        auto checkShoreProps = [&](uint32_t realm) {
            gs.switchRealm(realm);
            assert(gs.world.shorePropCount >= 200u);
            for (uint32_t i = 0; i < gs.world.shorePropCount; ++i) {
                const ra::ShoreProp& sp = gs.world.shoreProps[i];
                float tm = ra::trailMask(sp.pos.x, sp.pos.z);
                if (tm > 0.145f) {
                    std::printf("[FAIL] Realm %u shoreProp %u on trail (tm=%.3f at %.1f,%.1f)\n",
                        realm, i, tm, sp.pos.x, sp.pos.z);
                    assert(false);
                }
                if (ra::bridgeDeckHeightAt(gs.world, sp.pos.x, sp.pos.z, -1e6f) > -1e8f) {
                    std::printf("[FAIL] Realm %u shoreProp %u under/on bridge (%.1f,%.1f)\n",
                        realm, i, sp.pos.x, sp.pos.z);
                    assert(false);
                }
                if (ra::dockDeckHeightAt(gs.world, sp.pos.x, sp.pos.z) > -1e8f) {
                    std::printf("[FAIL] Realm %u shoreProp %u under/on dock (%.1f,%.1f)\n",
                        realm, i, sp.pos.x, sp.pos.z);
                    assert(false);
                }
            }
            return gs.world.shorePropCount;
        };
        uint32_t r0Props = checkShoreProps(0u);
        uint32_t r1Props = checkShoreProps(1u);
        gs.switchRealm(0u);

        gs.buildRenderFrame(16.0f / 9.0f);
        float nearDiff = 0.0f;
        float nearAbsSum = 0.0f;
        for (int i = 0; i < 16; ++i) {
            float vn = gs.renderer.lightViewProjNear[i];
            float vf = gs.renderer.uniforms.lightViewProj[i];
            assert(std::isfinite(vn));
            nearAbsSum += std::fabs(vn);
            nearDiff += std::fabs(vn - vf);
        }
        assert(nearAbsSum > 1e-3f && nearDiff > 1e-3f);

        const ra::MeshData& river = gs.meshes.meshes[ra::MESH_WATER_RIVER];
        assert(river.vertCount > 0);
        for (uint32_t i = 0; i < river.vertCount; ++i) {
            const ra::Vertex& v = river.verts[i];
            float fx = v.r * 2.0f - 1.0f;
            float fz = v.g * 2.0f - 1.0f;
            float fl = std::sqrt(fx * fx + fz * fz);
            assert(fl >= 0.95f && fl <= 1.05f);
            assert(v.b > 0.15f);
        }

        const char* worldFS = get_shader(5);
        const char* waterFS = get_shader(9);
        const char* cotFS = get_shader(17);
        assert(std::strstr(worldFS, "uShadowMapNear") && std::strstr(worldFS, "uPbrAlbedo") && std::strstr(worldFS, "uPbrNormal"));
        assert(std::strstr(cotFS, "uShadowMapNear") && std::strstr(cotFS, "uPbrAlbedo") && std::strstr(cotFS, "uPbrNormal"));
        assert(std::strstr(waterFS, "uViewProj") && std::strstr(waterFS, "uQuality"));

        assert(gs.permArena.offset < 32u * 1024u * 1024u);
        double permMB = static_cast<double>(gs.permArena.offset) / (1024.0 * 1024.0);
        std::printf("[PASS] Realism upgrade: MESH_COUNT=167, N=56 (3249 verts/chunk), shoreProps R0=%u R1=%u, 2-cascade CSM, river flow-maps, PBR/SSR shaders, permArena=%.2f MB\n",
            r0Props, r1Props, permMB);
    }

    // 35. Water continuity, terminal lakes, organic waterfall hill, rock/fieldstone PBR, corner grass & optimizations
    {
        // a) Smooth river rapids (no hard binary block jump)
        const ra::MeshData& river = gs.meshes.meshes[ra::MESH_WATER_RIVER];
        assert(river.vertCount > 100u);
        // Average rapid (metaX) per longitudinal z-row (vertices are emitted across width per row)
        float prevZ = -1e9f;
        float rowSum = 0.0f;
        int rowCnt = 0;
        float prevAvg = -1.0f;
        float maxRapidStep = 0.0f;
        for (uint32_t i = 0; i < river.vertCount; ++i) {
            const ra::Vertex& v = river.verts[i];
            if (rowCnt > 0 && std::fabs(v.pz - prevZ) > 0.25f) {
                float avg = rowSum / static_cast<float>(rowCnt);
                if (prevAvg >= 0.0f) {
                    float step = std::fabs(avg - prevAvg);
                    if (step > maxRapidStep) maxRapidStep = step;
                }
                prevAvg = avg;
                rowSum = 0.0f;
                rowCnt = 0;
            }
            prevZ = v.pz;
            rowSum += v.matType;
            rowCnt++;
        }
        if (rowCnt > 0 && prevAvg >= 0.0f) {
            float avg = rowSum / static_cast<float>(rowCnt);
            float step = std::fabs(avg - prevAvg);
            if (step > maxRapidStep) maxRapidStep = step;
        }
        if (maxRapidStep >= 0.25f) {
            std::printf("[FAIL] River rapids jump too sharply: maxRapidStep=%.3f\n", maxRapidStep);
            assert(false);
        }

        // b) Both terminal lakes exist in R0 & R1, MESH_WATER_LAKES non-empty, 0 NPCs in water
        for (uint32_t r = 0; r < 2; ++r) {
            gs.switchRealm(r);
            for (int e = 0; e < 2; ++e) {
                float cx, cz, rx, rz, wy;
                ra::getRiverTerminalLake(r, e, cx, cz, rx, rz, wy);
                bool hasWater = false;
                float qWy = ra::waterLevelAt(cx, cz, hasWater);
                assert(hasWater);
                assert(std::fabs(qWy - wy) < 0.25f);
                float bed = ra::terrainHeight(cx, cz);
                if (bed >= wy - 1.8f) {
                    std::printf("[FAIL] Realm %u lake %d too shallow: bed=%.2f wy=%.2f\n", r, e, bed, wy);
                    assert(false);
                }
            }
            for (uint32_t i = 0; i < gs.world.npcCount; ++i) {
                const ra::Npc& npc = gs.world.npcs[i];
                bool hasWater = false;
                float wy = ra::waterLevelAt(npc.pos.x, npc.pos.z, hasWater);
                if (hasWater) {
                    if (ra::dockDeckHeightAt(gs.world, npc.pos.x, npc.pos.z) > -1e8f ||
                        ra::bridgeDeckHeightAt(gs.world, npc.pos.x, npc.pos.z, npc.pos.y) > -1e8f) {
                        continue;
                    }
                    float gh = ra::terrainHeight(npc.pos.x, npc.pos.z);
                    if (gh < wy - 0.12f) {
                        std::printf("[FAIL] Realm %u NPC %u (%s) in water at (%.1f,%.1f) gh=%.2f wy=%.2f\n",
                            r, i, npc.name, npc.pos.x, npc.pos.z, gh, wy);
                        assert(false);
                    }
                }
            }
        }
        gs.switchRealm(0u);
        assert(gs.meshes.meshes[ra::MESH_WATER_LAKES].vertCount > 0u);
        assert(gs.meshes.meshes[ra::MESH_WATER_LAKES].indexCount > 0u);

        // c) Smooth waterfall hill (no hard discontinuity across dSp=9.5..10.5 or dLag=17.5..18.5) & sculpted 3D waterfall
        auto sampleDiff = [&](float cx, float cz, float d0, float d1) {
            float maxJump = 0.0f;
            const int N = 16;
            for (int a = 0; a < 8; ++a) {
                float ang = a * (ra::TWO_PI / 8.0f);
                float dx = std::cos(ang), dz = std::sin(ang);
                float prev = ra::terrainHeight(cx + dx * d0, cz + dz * d0);
                for (int s = 1; s <= N; ++s) {
                    float d = d0 + (d1 - d0) * (static_cast<float>(s) / N);
                    float cur = ra::terrainHeight(cx + dx * d, cz + dz * d);
                    float j = std::fabs(cur - prev);
                    if (j > maxJump) maxJump = j;
                    prev = cur;
                }
            }
            return maxJump;
        };
        float spJump = sampleDiff(-205.0f, -185.0f, 9.5f, 10.5f);
        float lagJump = sampleDiff(-178.0f, -158.0f, 17.5f, 18.5f);
        if (spJump > 1.2f || lagJump > 1.2f) {
            std::printf("[FAIL] Waterfall hill jump too sharp: spJump=%.2f lagJump=%.2f\n", spJump, lagJump);
            assert(false);
        }
        assert(gs.meshes.meshes[ra::MESH_WATERFALL].vertCount > 700u);

        // d) Shader checks: triplanar axis-skip in kWorldFS & Layer 6 fieldstone in kCottageFS
        const char* worldFS = get_shader(5);
        const char* cotFS = get_shader(17);
        assert(std::strstr(worldFS, "w.x > 0.05") != nullptr);
        assert(std::strstr(cotFS, "samplePbr(6.0") != nullptr);

        // e) Zoomed-out corner grass coverage (camDist = 14.5m)
        float savedCamDist = gs.camDist;
        gs.camDist = 14.5f;
        gs.playerPos = {0.0f, ra::terrainHeight(0.0f, 0.0f), 0.0f};
        gs.buildRenderFrame(16.0f / 9.0f);
        ra::Vec3 camPos{gs.renderer.uniforms.camPos[0], gs.renderer.uniforms.camPos[1], gs.renderer.uniforms.camPos[2]};
        ra::Vec3 fwd = ra::normalize(ra::Vec3{gs.playerPos.x - camPos.x, 0.0f, gs.playerPos.z - camPos.z});
        ra::Vec3 right = ra::Vec3{-fwd.z, 0.0f, fwd.x};
        int leftCorner = 0, rightCorner = 0;
        for (uint32_t i = 0; i < gs.renderer.grassCount; ++i) {
            const ra::GrassInstance& g = gs.renderer.grass[i];
            float dx = g.x - camPos.x;
            float dz = g.z - camPos.z;
            float along = dx * fwd.x + dz * fwd.z;
            float side = dx * right.x + dz * right.z;
            if (along > 3.5f && along < 18.0f) {
                if (side < -5.5f) leftCorner++;
                if (side >  5.5f) rightCorner++;
            }
        }
        gs.camDist = savedCamDist;
        if (leftCorner == 0 || rightCorner == 0) {
            std::printf("[FAIL] Missing zoomed-out corner grass: left=%d right=%d total=%u\n",
                leftCorner, rightCorner, gs.renderer.grassCount);
            assert(false);
        }

        // f) Optimizations: sampleTerrainChunkFast accuracy, grassVersion dirty-cache, nearTerrainDrawCount, permArena
        float maxFastErr = 0.0f;
        for (int gz = -220; gz <= 220; gz += 44) {
            for (int gx = -220; gx <= 220; gx += 44) {
                float fx = static_cast<float>(gx) + 7.3f;
                float fz = static_cast<float>(gz) + 11.1f;
                float hFast = 0.0f;
                float nyFast = 1.0f;
                assert(ra::sampleTerrainChunkFast(gs.meshes, fx, fz, hFast, nyFast));
                float hRef = ra::terrainHeight(fx, fz);
                float err = std::fabs(hFast - hRef);
                if (err > maxFastErr) maxFastErr = err;
            }
        }
        if (maxFastErr >= 0.55f) {
            std::printf("[FAIL] sampleTerrainChunkFast error too large: %.3f m\n", maxFastErr);
            assert(false);
        }

        uint32_t gVerBefore = gs.renderer.grassVersion;
        gs.renderer.streamGrass(gs.world, gs.meshes, gs.playerPos, gs.world.cutGridVersion);
        if (gs.renderer.grassVersion != gVerBefore) {
            std::printf("[FAIL] grassVersion incremented on stationary cache hit: %u -> %u\n",
                gVerBefore, gs.renderer.grassVersion);
            assert(false);
        }

        assert(gs.renderer.nearTerrainDrawCount > 0u);
        assert(gs.renderer.nearTerrainDrawCount <= 8u);
        assert(gs.renderer.nearTerrainDrawCount < gs.renderer.terrainDrawCount);
        assert(gs.permArena.offset < 32u * 1024u * 1024u);

        std::printf("[PASS] Polish & Opt: maxRapidStep=%.3f, lakes+NPCs OK, wfVerts=%u (jumps %.2f/%.2f), cornerGrass L=%d R=%d, fastErr=%.2fm, nearTerrain=%u/%u, grassCache OK\n",
            maxRapidStep, gs.meshes.meshes[ra::MESH_WATERFALL].vertCount, spJump, lagJump,
            leftCorner, rightCorner, maxFastErr, gs.renderer.nearTerrainDrawCount, gs.renderer.terrainDrawCount);
    }

    std::printf("\nALL 35 TESTS PASSED!\n");
    return 0;
}
