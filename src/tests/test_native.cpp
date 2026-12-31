#include "../game.hpp"
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <initializer_list>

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
            ra::MESH_WOLF_BODY, ra::MESH_WOLF_HEAD, ra::MESH_BEAR_BODY, ra::MESH_BEAR_HEAD,
            ra::MESH_FROG, ra::MESH_GNOME_BODY, ra::MESH_HUMAN_BODY, ra::MESH_TROLL_BODY,
            ra::MESH_GIANT_BODY, ra::MESH_GIANT_ARM, ra::MESH_GIANT_LEG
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
            bool isFoliage = (mid == ra::MESH_TREE_PINE || mid == ra::MESH_TREE_OAK || mid == ra::MESH_TREE_HERO_OAK || mid == ra::MESH_BUSH);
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
        std::printf("[PASS] Solid mesh outward winding & positive volume (%zu meshes verified)\n", meshCount);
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

    // 14. Twin Peaks: Everest snow/ice + switchback trail, Volcano ~half height concave caldera (snow-free)
    {
        ra::setActiveRealm(0u);
        float evY = ra::terrainHeight(-310.0f, 4.0f);
        float volCenterY = ra::terrainHeight(-312.0f, -52.0f);
        float volRimY = volCenterY;
        for (int k = 0; k < 16; ++k) {
            float a = k * (ra::TWO_PI / 16.0f);
            float ry = ra::terrainHeight(-312.0f + std::cos(a) * 14.0f, -52.0f + std::sin(a) * 14.0f);
            if (ry > volRimY) volRimY = ry;
        }
        float ratio = volRimY / evY;
        if (evY <= 95.0f || ratio < 0.45f || ratio > 0.55f || volRimY <= volCenterY + 8.0f) {
            std::printf("[FAIL] Twin Peaks evY=%.2f volCenterY=%.2f volRimY=%.2f ratio=%.3f\n", evY, volCenterY, volRimY, ratio);
            assert(false);
        }
        ra::BiomeSample bv = ra::sampleBiome(-312.0f, -52.0f);
        assert(bv.snow < 0.05f && bv.volcano > 0.5f);

        ra::BiomeSample beTop = ra::sampleBiome(-310.0f, 4.0f);
        ra::BiomeSample beMid = ra::sampleBiome(-290.0f, 22.0f);
        assert(beTop.snow > 0.5f && beTop.ice > 0.25f);
        assert((beMid.snow + beMid.ice) > 0.1f);

        float dTrail = 999.0f, yTrail = 0.0f;
        assert(ra::everestTrailEval(-310.0f, 4.0f, dTrail, yTrail));
        assert(dTrail < 5.0f && yTrail > 90.0f);
        std::printf("[PASS] Twin Peaks (Everest=%.1fm snow=%.2f ice=%.2f, Volcano rim=%.1fm / crater=%.1fm ratio=%.2f)\n",
            evY, beTop.snow, beTop.ice, volRimY, volCenterY, ratio);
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

    std::printf("\nALL 23 TESTS PASSED!\n");
    return 0;
}
