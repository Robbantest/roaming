#include "../game.hpp"
#include <cassert>
#include <cmath>
#include <cstdio>

ra::GameState& debug_get_game_state();
extern "C" void game_init();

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
    assert(gs.world.zoneCount == 14);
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
            ra::MESH_ROCK_0, ra::MESH_ROCK_1, ra::MESH_ROCK_2,
            ra::MESH_TREE_PINE, ra::MESH_TREE_OAK, ra::MESH_TREE_HERO_OAK, ra::MESH_STUMP,
            ra::MESH_COTTAGE, ra::MESH_WELL, ra::MESH_STONE_ARCH, ra::MESH_ANCIENT_RELIC, ra::MESH_BUSH,
            ra::MESH_CHEST_BASE, ra::MESH_DIRT_MOUND, ra::MESH_KNIGHT_HEAD,
            ra::MESH_HORSE_BODY, ra::MESH_HORSE_LEG, ra::MESH_WOLF_BODY, ra::MESH_BEAR_BODY,
            ra::MESH_FROG, ra::MESH_GNOME_BODY, ra::MESH_HUMAN_BODY, ra::MESH_TROLL_BODY
        };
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
            bool isFoliage = (mid == ra::MESH_TREE_PINE || mid == ra::MESH_TREE_OAK || mid == ra::MESH_TREE_HERO_OAK || mid == ra::MESH_BUSH);
            double minRatio = isFoliage ? 0.90 : 0.999;
            if (ratio < minRatio) {
                std::printf("[FAIL] Mesh %u outward ratio = %.3f (%u/%u), signedVol = %.3f\n",
                    static_cast<unsigned>(mid), ratio, outTris, totalTris, signedVol);
                assert(false);
            }
            if (signedVol <= 0.0) {
                std::printf("[FAIL] Mesh %u signedVol = %.4f (expected > 0)\n", static_cast<unsigned>(mid), signedVol);
                assert(false);
            }
        }
        std::printf("[PASS] Solid mesh outward winding & positive volume (23 meshes verified)\n");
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

    std::printf("\nALL TESTS PASSED!\n");
    return 0;
}
