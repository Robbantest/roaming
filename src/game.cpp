#include "game.hpp"

namespace ra {

namespace {

inline Vec3 horseTint(uint8_t v) {
    switch (v & 3) {
        case 0: return {1.00f, 0.96f, 0.92f}; // Chestnut bay
        case 1: return {1.38f, 1.38f, 1.40f}; // Dappled grey/white
        case 2: return {1.35f, 1.18f, 0.80f}; // Palomino gold
        default:return {0.58f, 0.54f, 0.52f}; // Dark midnight bay
    }
}

inline Vec3 wolfTint(uint8_t v) {
    return (v & 1) ? Vec3{1.22f, 1.26f, 1.30f} : Vec3{0.85f, 0.82f, 0.78f};
}

inline Vec3 bearTint(uint8_t v) {
    return (v & 1) ? Vec3{0.78f, 0.72f, 0.68f} : Vec3{1.05f, 0.96f, 0.88f};
}

inline Vec3 butterflyTint(uint8_t v) {
    switch (v & 3) {
        case 0: return {1.0f, 0.58f, 0.16f}; // Monarch orange
        case 1: return {0.35f, 0.80f, 1.0f}; // Azure blue
        case 2: return {1.0f, 0.94f, 0.28f}; // Brimstone yellow
        default:return {1.0f, 0.52f, 0.82f}; // Meadow pink
    }
}

inline void appendStr(char* dst, uint32_t cap, const char* s) {
    uint32_t len = cstrLen(dst);
    uint32_t i = 0;
    while (len + 1 < cap && s[i]) {
        dst[len++] = s[i++];
    }
    dst[len] = '\0';
}

inline void appendU32(char* dst, uint32_t cap, uint32_t v) {
    char tmp[16];
    int n = 0;
    if (v == 0) tmp[n++] = '0';
    else {
        while (v > 0 && n < 15) {
            tmp[n++] = static_cast<char>('0' + (v % 10));
            v /= 10;
        }
    }
    uint32_t len = cstrLen(dst);
    while (n > 0 && len + 1 < cap) dst[len++] = tmp[--n];
    dst[len] = '\0';
}

inline const char* animalMountName(AnimalKind k) {
    switch (k) {
        case ANIMAL_HORSE: return "häst";
        case ANIMAL_WOLF:  return "varg";
        case ANIMAL_BEAR:  return "björn";
        default:           return "djur";
    }
}

inline bool isMountable(AnimalKind k) {
    return k == ANIMAL_HORSE || k == ANIMAL_WOLF || k == ANIMAL_BEAR;
}

} // namespace

const char* itemKindName(ItemKind k) {
    switch (k) {
        case ITEM_CRYSTAL:  return "Kristall";
        case ITEM_PINECONE: return "Kotte";
        case ITEM_JEWELRY:  return "Smycke";
        case ITEM_CURIO:    return "Kuriositet";
        case ITEM_SWORD:    return "Svärd";
        case ITEM_AXE:      return "Yxa";
        case ITEM_MUG:      return "Mugg";
        default:            return "Sak";
    }
}

const char* colorIdName(ColorId c) {
    switch (c) {
        case COL_RED:    return "Röd";
        case COL_BLUE:   return "Blå";
        case COL_GREEN:  return "Grön";
        case COL_PURPLE: return "Lila";
        case COL_GOLD:   return "Guld";
        case COL_CYAN:   return "Turkos";
        case COL_PINK:   return "Rosa";
        case COL_BROWN:  return "Brun";
        case COL_SILVER: return "Silver";
        default:         return "";
    }
}

void GameState::init(uint8_t* permMem, size_t permCap, uint8_t* bagMem, size_t bagCap) {
    permArena.init(permMem, permCap);
    bagArena.init(bagMem, bagCap);
    rng.seed(77315u);

    populateWorld(world);
    buildAllMeshes(meshes, permArena);
    meshes.count = MESH_COUNT;
    renderer.init(permArena);

    bag.init(bagArena, 64);
    mode = MODE_MAIN_MENU;
    time = 0.0f;
    menuOrbitAngle = 0.42f;
    wakeTimer = 0.0f;
    wakeDuration = 3.2f;
    qualityLevel = 1.0f;
    mountedAnimalIdx = -1;
    lastTamedAnimalIdx = -1;
    mountSpeed = 0.0f;
    mountSpurTimer = 0.0f;
    mountSpurRecharge = 0.0f;
    mountSpurs = 3;
    tameProgress = 0.0f;
    buckTimer = 0.0f;
    buckPhase = 0.0f;
    patAnimTimer = 0.0f;
    sneakAmount = 0.0f;
    wildDriftTimer = 0.0f;
    wildDriftDir = 0.0f;
    hasSword = hasAxe = hasMug = mugFilled = false;
    equippedTool = TOOL_NONE;

    playerPos = {world.spawnPos.x, world.spawnPos.y, world.spawnPos.z};
    playerVel = {0, 0, 0};
    playerYaw = -HALF_PI;
    camYaw = HALF_PI;
    camPitch = 0.22f;
    camDist = 7.4f;
    smoothCamY = playerPos.y;
    smoothCamDist = camDist;
    landSquash = 0.0f;
    turnLean = 0.0f;
    grounded = true;
    prevGrounded = true;
    audioQueueCount = 0;

    memset(&hud, 0, sizeof(hud));
    hud.totalZones = world.zoneCount;
    hud.movementSpeed = 100;
    hud.mountSpurs = 3;
}

void GameState::startNewGame() {
    bagArena.reset();
    bag.init(bagArena, 64);
    populateWorld(world);

    hasSword = false;
    hasAxe = false;
    hasMug = false;
    mugFilled = false;
    equippedTool = TOOL_NONE;
    mountedAnimalIdx = -1;
    lastTamedAnimalIdx = -1;
    mountSpeed = 0.0f;
    mountSpurTimer = 0.0f;
    mountSpurRecharge = 0.0f;
    mountSpurs = 3;
    tameProgress = 0.0f;
    buckTimer = 0.0f;
    buckPhase = 0.0f;
    patAnimTimer = 0.0f;
    sneakAmount = 0.0f;
    wildDriftTimer = 0.0f;
    wildDriftDir = 0.0f;
    actionAnimTimer = 0.0f;
    actionCooldown = 0.0f;
    actionKind = 0;

    playerPos = {world.spawnPos.x, world.spawnPos.y, world.spawnPos.z};
    playerVel = {0, 0, 0};
    playerYaw = -HALF_PI; // Facing ~90 degrees left (-X) so the oak trunk stays clear of camera!
    camYaw = HALF_PI;
    camPitch = 0.24f;
    camDist = 7.4f;
    smoothCamY = playerPos.y;
    smoothCamDist = camDist;
    landSquash = 0.0f;
    turnLean = 0.0f;
    grounded = true;
    prevGrounded = true;

    mode = MODE_WAKEUP;
    hud.mode = static_cast<uint32_t>(mode);
    wakeTimer = 0.0f;
    hud.discoverBannerTimer = 0.0f;
    hud.npcBubbleTimer = 0.0f;
    hud.toastTimer = 0.0f;
    showToast("Du vaknar efter en tupplur under trädet på Solängskullen...", 4.5f);
}

void GameState::setMode(GameMode m) {
    mode = m;
    hud.mode = static_cast<uint32_t>(m);
}

void GameState::respawnHilltop() {
    if (mountedAnimalIdx >= 0) world.animals[mountedAnimalIdx].mounted = false;
    mountedAnimalIdx = -1;
    mountSpeed = 0.0f;
    buckTimer = 0.0f;
    mountSpurTimer = 0.0f;
    patAnimTimer = 0.0f;
    sneakAmount = 0.0f;
    playerPos = {world.spawnPos.x, world.spawnPos.y + 0.1f, world.spawnPos.z};
    playerVel = {0, 0, 0};
    grounded = true;
    prevGrounded = true;
    smoothCamY = playerPos.y;
    smoothCamDist = camDist;
    landSquash = 0.0f;
    turnLean = 0.0f;
    playerYaw = -HALF_PI;
    camYaw = HALF_PI;
    showToast("Återvände till Solängskullen.", 2.5f);
}

void GameState::pushAudio(AudioEventType ev) {
    if (audioQueueCount < MAX_AUDIO_EVENTS) {
        audioQueue[audioQueueCount++] = static_cast<uint32_t>(ev);
    }
}

void GameState::showToast(const char* msg, float dur) {
    copyStr(hud.toastText, sizeof(hud.toastText), msg);
    hud.toastTimer = dur;
}

void GameState::addItem(ItemKind kind, ColorId color, uint32_t count) {
    if (kind == ITEM_NONE || count == 0) return;

    // Unlimited stacking: identical itemKind + colorId always stack in the same slot!
    for (uint32_t i = 0; i < bag.count; ++i) {
        BagSlot& s = bag[i];
        if (s.itemKind == static_cast<uint8_t>(kind) && s.colorId == static_cast<uint8_t>(color)) {
            s.count += count;
            if (kind == ITEM_MUG) s.flags = mugFilled ? 1u : 0u;
            return;
        }
    }
    BagSlot ns{};
    ns.itemKind = static_cast<uint8_t>(kind);
    ns.colorId = static_cast<uint8_t>(color);
    ns.flags = (kind == ITEM_MUG && mugFilled) ? 1u : 0u;
    ns.count = count;
    bag.push(bagArena, ns);
}

bool GameState::equipTool(ToolId t) {
    if (t == TOOL_NONE) { equippedTool = TOOL_NONE; return true; }
    if (t == TOOL_SWORD && hasSword) { equippedTool = TOOL_SWORD; return true; }
    if (t == TOOL_AXE   && hasAxe)   { equippedTool = TOOL_AXE;   return true; }
    if (t == TOOL_MUG   && hasMug)   { equippedTool = TOOL_MUG;   return true; }
    return false;
}

void GameState::digChest(Chest& c) {
    if (c.state != CHEST_BURIED) return;
    c.state = CHEST_CLOSED;
    actionKind = 3;
    actionAnimTimer = 0.45f;
    pushAudio(AUDIO_DIG);
    for (int i = 0; i < 22; ++i) {
        renderer.spawnParticle(
            c.pos + Vec3{rng.range(-0.5f, 0.5f), 0.2f, rng.range(-0.5f, 0.5f)},
            {rng.range(-2.6f, 2.6f), rng.range(2.2f, 5.2f), rng.range(-2.6f, 2.6f)},
            rng.range(0.28f, 0.55f), rng.range(0.45f, 0.9f), {0.42f, 0.30f, 0.18f}, 0.92f, 11.5f
        );
    }
    showToast("Du grävde fram en skattkista! Öppna den för att se innehållet.", 3.2f);
}

void GameState::openChest(Chest& c) {
    if (c.state != CHEST_CLOSED) return;
    c.state = CHEST_OPEN;
    pushAudio(AUDIO_CHEST_OPEN);

    char msg[112];
    copyStr(msg, sizeof(msg), "Hittade: ");
    for (uint32_t i = 0; i < c.lootCount; ++i) {
        const LootEntry& le = c.loot[i];
        addItem(le.kind, le.color, le.count);
        if (i > 0) appendStr(msg, sizeof(msg), ", ");
        appendU32(msg, sizeof(msg), le.count);
        appendStr(msg, sizeof(msg), "x ");
        const char* cn = colorIdName(le.color);
        if (cn[0]) {
            appendStr(msg, sizeof(msg), cn);
            appendStr(msg, sizeof(msg), " ");
        }
        appendStr(msg, sizeof(msg), itemKindName(le.kind));
    }
    showToast(msg, 4.2f);

    for (int i = 0; i < 32; ++i) {
        float ang = rng.range(0.0f, TWO_PI);
        float sp = rng.range(1.0f, 3.6f);
        renderer.spawnParticle(
            c.pos + Vec3{0, 0.65f, 0},
            {m_cosf(ang) * sp, rng.range(2.5f, 6.0f), m_sinf(ang) * sp},
            rng.range(0.22f, 0.48f), rng.range(0.7f, 1.4f), {1.0f, 0.88f, 0.34f}, 0.95f, 3.0f
        );
    }
}

void GameState::collectPickup(WorldPickup& p) {
    if (p.collected) return;
    p.collected = true;
    pushAudio(AUDIO_PICKUP);

    if (p.tool == TOOL_SWORD) {
        hasSword = true;
        addItem(ITEM_SWORD, COL_SILVER, 1);
        equipTool(TOOL_SWORD);
        showToast("Hittade Svärd! Använd för att hugga ner högt gräs.", 4.2f);
    } else if (p.tool == TOOL_AXE) {
        hasAxe = true;
        addItem(ITEM_AXE, COL_BROWN, 1);
        equipTool(TOOL_AXE);
        showToast("Hittade Yxa! Använd nära ett träd för att hugga ner det.", 4.2f);
    } else if (p.tool == TOOL_MUG) {
        hasMug = true;
        mugFilled = false;
        addItem(ITEM_MUG, COL_BROWN, 1);
        equipTool(TOOL_MUG);
        showToast("Hittade Mugg! Fyll den vid en brunn eller vattenkälla.", 4.2f);
    }

    for (int i = 0; i < 20; ++i) {
        renderer.spawnParticle(p.pos + Vec3{0, 0.8f, 0},
            {rng.range(-2.2f, 2.2f), rng.range(1.5f, 4.2f), rng.range(-2.2f, 2.2f)},
            0.35f, 0.85f, {0.95f, 0.92f, 0.45f}, 0.9f, 1.5f);
    }
}

bool GameState::trySootheMount() {
    if (mountedAnimalIdx < 0) return false;
    Animal& a = world.animals[mountedAnimalIdx];
    patAnimTimer = 0.35f;
    pushAudio(AUDIO_SOOTHE);

    // Warm pink-gold heart/sparkle particles rising around the mount's neck
    Vec3 neck = playerPos + Vec3{m_sinf(playerYaw) * 0.9f, 1.85f, m_cosf(playerYaw) * 0.9f};
    for (int i = 0; i < 8; ++i) {
        Vec3 pc = (i & 1) ? Vec3{1.0f, 0.56f, 0.76f} : Vec3{1.0f, 0.88f, 0.45f};
        renderer.spawnParticle(neck + Vec3{rng.range(-0.45f, 0.45f), rng.range(-0.2f, 0.3f), rng.range(-0.45f, 0.45f)},
            {rng.range(-0.45f, 0.45f), rng.range(1.1f, 2.2f), rng.range(-0.45f, 0.45f)},
            rng.range(0.24f, 0.38f), rng.range(0.7f, 1.25f), pc, 0.95f, -0.35f);
    }

    if (!a.tamed) {
        tameProgress += (a.variant == 0) ? 0.32f : 0.25f;
        buckTimer = m_minf(6.5f, buckTimer + 1.2f);
        if (tameProgress >= 1.0f) {
            tameProgress = 1.0f;
            a.tamed = true;
            a.bond = 0.35f;
            lastTamedAnimalIdx = mountedAnimalIdx;
            buckTimer = 0.0f;
            pushAudio(AUDIO_CHEST_OPEN);
            for (int i = 0; i < 18; ++i) {
                Vec3 pc = (i & 1) ? Vec3{1.0f, 0.56f, 0.76f} : Vec3{1.0f, 0.88f, 0.45f};
                renderer.spawnParticle(neck + Vec3{rng.range(-0.7f, 0.7f), rng.range(0.0f, 0.5f), rng.range(-0.7f, 0.7f)},
                    {rng.range(-1.4f, 1.4f), rng.range(1.4f, 3.2f), rng.range(-1.4f, 1.4f)},
                    rng.range(0.26f, 0.44f), rng.range(0.85f, 1.55f), pc, 0.96f, -0.25f);
            }
            showToast("Du tämjde djuret! Tryck G för att vissla på det.", 3.6f);
        }
        return true;
    }

    a.bond = m_minf(1.0f, a.bond + 0.25f);
    wildDriftTimer = 0.0f;
    showToast("Djuret gillar dig! (Band stärkt)", 2.0f);
    return true;
}

bool GameState::tryWhistle() {
    pushAudio(AUDIO_WHISTLE);
    // Expanding white-gold sound-ring particles around player
    for (int i = 0; i < 16; ++i) {
        float ang = (static_cast<float>(i) / 16.0f) * TWO_PI;
        float sa, ca; m_sincosf(ang, sa, ca);
        renderer.spawnParticle(playerPos + Vec3{ca * 0.6f, 1.35f, sa * 0.6f},
            {ca * 4.5f, rng.range(0.2f, 0.6f), sa * 4.5f},
            0.34f, 0.55f, {1.0f, 0.95f, 0.72f}, 0.85f, 0.0f, 0.45f);
    }

    if (mountedAnimalIdx < 0) {
        if (lastTamedAnimalIdx >= 0 && lastTamedAnimalIdx < static_cast<int32_t>(world.animalCount)) {
            world.animals[lastTamedAnimalIdx].calledByWhistle = true;
            showToast("Du visslar — ditt riddjur kommer springande!", 2.8f);
            return true;
        }
        showToast("Tämj en häst, varg eller björn först för att kunna vissla på den.", 3.0f);
    }
    return false;
}

bool GameState::tryToggleMount() {
    if (mountedAnimalIdx >= 0) {
        // Dismount gently to the right of the creature
        Animal& a = world.animals[mountedAnimalIdx];
        a.mounted = false;
        Vec3 right{m_cosf(playerYaw), 0.0f, -m_sinf(playerYaw)};
        playerPos = a.pos + right * 1.35f;
        playerPos.y = terrainHeight(playerPos.x, playerPos.z);
        mountedAnimalIdx = -1;
        mountSpeed = 0.0f;
        buckTimer = 0.0f;
        mountSpurTimer = 0.0f;
        pushAudio(AUDIO_DISMOUNT);
        showToast("Du steg av.", 1.6f);
        return true;
    }

    int32_t best = -1;
    float bestD2 = 4.2f * 4.2f;
    for (uint32_t i = 0; i < world.animalCount; ++i) {
        const Animal& a = world.animals[i];
        if (!isMountable(a.kind)) continue;
        float d2 = (a.pos - playerPos).lenSq();
        if (d2 < bestD2) {
            bestD2 = d2;
            best = static_cast<int32_t>(i);
        }
    }
    if (best >= 0) {
        mountedAnimalIdx = best;
        Animal& a = world.animals[best];
        a.mounted = true;
        a.calledByWhistle = false;
        mountSpeed = 0.0f;
        mountSpurs = 3;
        mountSpurTimer = 0.0f;
        mountSpurRecharge = 0.0f;
        sneakAmount = 0.0f;
        wildDriftTimer = 0.0f;
        if (!a.tamed) {
            tameProgress = (a.variant == 0) ? 0.35f : 0.15f;
            buckTimer = 6.5f;
            buckPhase = 0.0f;
            pushAudio(AUDIO_BUCK);
            char msg[96];
            copyStr(msg, sizeof(msg), "Vild ");
            appendStr(msg, sizeof(msg), animalMountName(a.kind));
            appendStr(msg, sizeof(msg), "! Tryck E upprepade gånger för att lugna!");
            showToast(msg, 3.6f);
        } else {
            tameProgress = 1.0f;
            buckTimer = 0.0f;
            lastTamedAnimalIdx = best;
            pushAudio(AUDIO_MOUNT);
            char msg[96];
            copyStr(msg, sizeof(msg), "Rider på ");
            appendStr(msg, sizeof(msg), animalMountName(a.kind));
            appendStr(msg, sizeof(msg), "! (+60 hastighet • Shift: Spurt • E: Klappa)");
            showToast(msg, 3.2f);
        }
        return true;
    }
    return false;
}

bool GameState::tryInteract() {
    if (mountedAnimalIdx >= 0) return trySootheMount();

    // 1. Check nearby pickups first
    for (uint32_t i = 0; i < world.pickupCount; ++i) {
        WorldPickup& p = world.pickups[i];
        if (p.collected) continue;
        if ((p.pos - playerPos).lenSq() < 3.6f * 3.6f) {
            collectPickup(p);
            return true;
        }
    }

    // 2. Check nearby chests (dig buried or open closed)
    int32_t bestChest = -1;
    float bestD2 = 4.8f * 4.8f;
    for (uint32_t i = 0; i < world.chestCount; ++i) {
        const Chest& c = world.chests[i];
        if (c.state == CHEST_OPEN) continue;
        float d2 = (c.pos - playerPos).lenSq();
        if (d2 < bestD2) {
            bestD2 = d2;
            bestChest = static_cast<int32_t>(i);
        }
    }
    if (bestChest >= 0) {
        Chest& c = world.chests[bestChest];
        if (c.state == CHEST_BURIED) digChest(c);
        else openChest(c);
        return true;
    }

    // 3. Mug refill at well or clear water source (even if another tool is equipped!)
    bool isWell = false;
    if (hasMug && !mugFilled && isNearWaterSource(world, playerPos.x, playerPos.z, isWell)) {
        equipTool(TOOL_MUG);
        return tryUseTool();
    }

    // 4. Nearby NPC friendly reply
    for (uint32_t i = 0; i < world.npcCount; ++i) {
        if ((world.npcs[i].pos - playerPos).lenSq() < 5.5f * 5.5f) {
            hud.npcBubbleIdx = i;
            hud.npcBubbleTimer = 5.0f;
            world.npcs[i].waveAmount = 1.0f;
            pushAudio(AUDIO_NPC_WAVE);
            return true;
        }
    }

    // 5. Fallback: try mount if next to rideable creature
    if (mountedAnimalIdx < 0 && tryToggleMount()) return true;
    return false;
}

bool GameState::tryClickRay(float ndcX, float ndcY) {
    if (mode != MODE_PLAYING) return false;
    Ray ray = Ray::fromNdc(renderer.invViewProj, ndcX, ndcY);

    // Clicking on a buried/closed chest within generous adventure reach digs or opens it!
    int32_t bestChest = -1;
    float bestT = 22.0f;
    for (uint32_t i = 0; i < world.chestCount; ++i) {
        const Chest& c = world.chests[i];
        if (c.state == CHEST_OPEN) continue;
        if ((c.pos - playerPos).lenSq() > 14.0f * 14.0f) continue;
        float sc = c.scale > 0.1f ? c.scale : 1.0f;
        float t = 0.0f;
        if (ray.hitSphere(c.pos + Vec3{0, 0.45f * sc, 0}, 1.35f * sc, t) && t < bestT) {
            bestT = t;
            bestChest = static_cast<int32_t>(i);
        }
    }
    if (bestChest >= 0) {
        Chest& c = world.chests[bestChest];
        if (c.state == CHEST_BURIED) digChest(c);
        else openChest(c);
        return true;
    }

    // Clicking a world tool pickup grabs it
    for (uint32_t i = 0; i < world.pickupCount; ++i) {
        WorldPickup& p = world.pickups[i];
        if (p.collected) continue;
        if ((p.pos - playerPos).lenSq() > 12.0f * 12.0f) continue;
        float t = 0.0f;
        if (ray.hitSphere(p.pos + Vec3{0, 0.8f, 0}, 1.15f, t)) {
            collectPickup(p);
            return true;
        }
    }

    // Otherwise use equipped tool
    return tryUseTool();
}

bool GameState::tryUseTool() {
    if (actionCooldown > 0.0f) return false;
    if (equippedTool == TOOL_NONE) return false;

    Vec3 fwd{m_sinf(playerYaw), 0.0f, m_cosf(playerYaw)};

    if (equippedTool == TOOL_SWORD && hasSword) {
        actionKind = 1;
        actionAnimTimer = 0.36f;
        actionCooldown = 0.32f;
        pushAudio(AUDIO_SWING_SWORD);

        uint32_t cutCells = 0;
        cutGrassCone(world, playerPos + fwd * 0.9f, fwd, 3.6f, 0.0f, cutCells);
        if (cutCells > 0) {
            pushAudio(AUDIO_CUT_GRASS);
            for (int i = 0; i < 18; ++i) {
                Vec3 sp = playerPos + fwd * rng.range(0.8f, 2.8f) + Vec3{rng.range(-1.2f, 1.2f), 0.45f, rng.range(-1.2f, 1.2f)};
                renderer.spawnParticle(sp, {rng.range(-2.2f, 2.2f), rng.range(1.6f, 4.0f), rng.range(-2.2f, 2.2f)},
                    rng.range(0.18f, 0.34f), rng.range(0.45f, 0.85f), {0.36f, 0.78f, 0.18f}, 0.95f, 9.5f);
            }
        }
        // Subtle luminous slash arc particles
        for (int i = -4; i <= 4; ++i) {
            float a = playerYaw + i * 0.24f;
            Vec3 p = playerPos + Vec3{m_sinf(a) * 1.9f, 1.05f, m_cosf(a) * 1.9f};
            renderer.spawnParticle(p, {0, 0.3f, 0}, 0.35f, 0.20f, {0.92f, 0.98f, 1.0f}, 0.75f);
        }
        return true;
    }

    if (equippedTool == TOOL_AXE && hasAxe) {
        actionKind = 2;
        actionAnimTimer = 0.42f;
        actionCooldown = 0.44f;

        // Find closest standing choppable tree
        int32_t bestTree = -1;
        float bestD2 = 4.4f * 4.4f;
        for (uint32_t i = 0; i < world.treeCount; ++i) {
            const Tree& t = world.trees[i];
            if (t.state != 0 || t.kind == TREE_HERO_OAK) continue;
            float d2 = (t.pos - playerPos).lenSq();
            if (d2 < bestD2) {
                bestD2 = d2;
                bestTree = static_cast<int32_t>(i);
            }
        }
        if (bestTree >= 0) {
            Tree& tr = world.trees[bestTree];
            tr.shakeTimer = 0.35f;
            pushAudio(AUDIO_CHOP_TREE);
            for (int i = 0; i < 14; ++i) {
                renderer.spawnParticle(tr.pos + Vec3{0, 1.2f, 0},
                    {rng.range(-2.4f, 2.4f), rng.range(1.6f, 4.2f), rng.range(-2.4f, 2.4f)},
                    rng.range(0.18f, 0.32f), rng.range(0.4f, 0.8f), {0.60f, 0.42f, 0.22f}, 0.95f, 11.0f);
            }
            if (tr.hp > 0) tr.hp--;
            if (tr.hp == 0) {
                tr.state = 1; // falling!
                tr.fallTimer = 0.0f;
                pushAudio(AUDIO_TREE_FALL);
                addItem(ITEM_PINECONE, COL_BROWN, 1);
                showToast("Trädet faller! Du hittade en kotte.", 2.8f);
            } else {
                showToast("Hugg! Ett hugg till...", 1.5f);
            }
        } else {
            pushAudio(AUDIO_SWING_SWORD);
        }
        return true;
    }

    if (equippedTool == TOOL_MUG && hasMug) {
        actionCooldown = 0.45f;
        bool isWell = false;
        bool nearWater = isNearWaterSource(world, playerPos.x, playerPos.z, isWell);

        // If empty and near a well or clear spring/stream -> fill it!
        if (!mugFilled) {
            if (nearWater) {
                mugFilled = true;
                actionKind = 4;
                actionAnimTimer = 0.55f;
                pushAudio(AUDIO_MUG_FILL);
                for (uint32_t i = 0; i < bag.count; ++i) {
                    if (bag[i].itemKind == ITEM_MUG) bag[i].flags = 1u;
                }
                for (int i = 0; i < 16; ++i) {
                    renderer.spawnParticle(playerPos + Vec3{rng.range(-0.4f, 0.4f), 0.9f, rng.range(-0.4f, 0.4f)},
                        {rng.range(-1.6f, 1.6f), rng.range(1.5f, 3.8f), rng.range(-1.6f, 1.6f)},
                        0.22f, 0.55f, {0.32f, 0.82f, 1.0f}, 0.9f, 8.5f);
                }
                showToast(isWell ? "Fyllde muggen med klart brunnsvatten!" : "Fyllde muggen med klart källvatten!", 3.0f);
                return true;
            } else {
                pushAudio(AUDIO_DENY);
                showToast("Muggen är tom — fyll den vid en brunn eller vattenkälla!", 3.2f);
                return false;
            }
        }

        // Otherwise mug is filled -> drink! (must refill before drinking again!)
        mugFilled = false;
        actionKind = 5;
        actionAnimTimer = 0.65f;
        pushAudio(AUDIO_MUG_DRINK);
        for (uint32_t i = 0; i < bag.count; ++i) {
            if (bag[i].itemKind == ITEM_MUG) bag[i].flags = 0u;
        }
        for (int i = 0; i < 14; ++i) {
            renderer.spawnParticle(playerPos + Vec3{rng.range(-0.3f, 0.3f), 1.6f, rng.range(-0.3f, 0.3f)},
                {rng.range(-0.8f, 0.8f), rng.range(0.8f, 2.2f), rng.range(-0.8f, 0.8f)},
                0.24f, 0.7f, {0.48f, 0.92f, 1.0f}, 0.82f, -0.5f);
        }
        showToast("Uppfriskande! Muggen är nu tom och måste fyllas på igen.", 3.2f);
        return true;
    }
    return false;
}

void GameState::resolveCollisions(Vec3& pos, float radius) {
    // World boundary softly keeps player inside mountain ring
    pos.x = m_clampf(pos.x, -360.0f, 360.0f);
    pos.z = m_clampf(pos.z, -360.0f, 360.0f);

    // Buildings & Wells
    for (uint32_t i = 0; i < world.buildingCount; ++i) {
        const Building& b = world.buildings[i];
        if (b.collRadius <= 0.1f) continue;
        float dx = pos.x - b.pos.x;
        float dz = pos.z - b.pos.z;
        float minR = radius + b.collRadius;
        float d2 = dx * dx + dz * dz;
        if (d2 < minR * minR && d2 > 1e-5f) {
            float d = m_sqrtf(d2);
            float push = minR - d;
            pos.x += (dx / d) * push;
            pos.z += (dz / d) * push;
        }
    }

    // Standing trees & hero oak
    for (uint32_t i = 0; i < world.treeCount; ++i) {
        const Tree& t = world.trees[i];
        if (t.state != 0) continue;
        float tr = (t.kind == TREE_HERO_OAK ? 0.85f : 0.48f) * t.scale;
        float dx = pos.x - t.pos.x;
        float dz = pos.z - t.pos.z;
        float minR = radius + tr;
        float d2 = dx * dx + dz * dz;
        if (d2 < minR * minR && d2 > 1e-5f) {
            float d = m_sqrtf(d2);
            pos.x += (dx / d) * (minR - d);
            pos.z += (dz / d) * (minR - d);
        }
    }

    // Rocks (allow climbing low flat rocks lightly)
    for (uint32_t i = 0; i < world.rockCount; ++i) {
        const Rock& r = world.rocks[i];
        if (r.sy < 1.1f) continue;
        float rr = m_minf(r.sx, r.sz) * 0.72f;
        float dx = pos.x - r.pos.x;
        float dz = pos.z - r.pos.z;
        float minR = radius + rr;
        float d2 = dx * dx + dz * dz;
        if (d2 < minR * minR && d2 > 1e-5f) {
            float d = m_sqrtf(d2);
            pos.x += (dx / d) * (minR - d);
            pos.z += (dz / d) * (minR - d);
        }
    }
}

void GameState::updatePlayer(float dt, const InputState& in) {
    // Camera orbit
    camYaw -= in.lookDX;
    camPitch = m_clampf(camPitch + in.lookDY, -0.22f, 1.05f);
    camDist = m_clampf(camDist + in.zoomDelta, 4.4f, 14.5f);

    // One-shot actions
    if (patAnimTimer > 0.0f) patAnimTimer = m_maxf(0.0f, patAnimTimer - dt);
    if (in.mount && !prevInput.mount) tryToggleMount();
    if (in.whistle && !prevInput.whistle) tryWhistle();
    if (in.interact && !prevInput.interact) tryInteract();
    if (in.useTool && !prevInput.useTool) tryUseTool();
    if (in.cycleTool && !prevInput.cycleTool) {
        ToolId order[3] = {TOOL_SWORD, TOOL_AXE, TOOL_MUG};
        int cur = 0;
        for (int i = 0; i < 3; ++i) if (order[i] == equippedTool) cur = i;
        for (int step = 1; step <= 3; ++step) {
            ToolId cand = order[(cur + step) % 3];
            if (equipTool(cand)) break;
        }
    }

    // Camera-relative horizontal movement
    float sy, cy; m_sincosf(camYaw, sy, cy);
    Vec3 camFwd{-sy, 0.0f, -cy};
    Vec3 camRight{cy, 0.0f, -sy};
    Vec3 wishDir = camFwd * in.moveZ + camRight * in.moveX;
    float wishLen = wishDir.len();
    if (wishLen > 1.0f) wishDir *= (1.0f / wishLen);

    bool isMounted = (mountedAnimalIdx >= 0);
    // Speed calculation: Base = 100 (7.5 m/s), Mounted = 160 (+60 exact bonus!), Sprint/Spur = +30
    uint32_t speedUnits = 100u + (isMounted ? 60u : 0u) + (((isMounted && mountSpurTimer > 0.0f) || (in.sprint && wishLen > 0.1f)) ? 30u : 0u);
    hud.movementSpeed = speedUnits;
    hud.speedBonus = isMounted ? 60u : 0u;
    hud.mounted = isMounted ? 1u : 0u;
    hud.mountKind = isMounted ? static_cast<uint32_t>(world.animals[mountedAnimalIdx].kind) : 0u;

    if (isMounted) {
        sneakAmount = 0.0f;
        Animal& a = world.animals[mountedAnimalIdx];

        if (!a.tamed) {
            // Wild bucking taming phase! Either E or Space calms the creature.
            if (in.jump && !prevInput.jump) trySootheMount();
            buckPhase += dt * 11.5f;
            buckTimer -= dt;
            mountSpeed = 0.0f;
            playerVel.x = m_lerp(playerVel.x, 0.0f, m_clampf(10.0f * dt, 0.0f, 1.0f));
            playerVel.z = m_lerp(playerVel.z, 0.0f, m_clampf(10.0f * dt, 0.0f, 1.0f));
            playerYaw += m_sinf(buckPhase * 0.7f) * 1.4f * dt;
            turnLean = m_sinf(buckPhase) * 0.16f;
            hud.mountGait = 0;

            if (rng.next01() < dt * 12.0f) {
                renderer.spawnParticle(playerPos + Vec3{rng.range(-0.6f, 0.6f), 0.18f, rng.range(-0.6f, 0.6f)},
                    {rng.range(-0.8f, 0.8f), rng.range(0.4f, 1.2f), rng.range(-0.8f, 0.8f)},
                    0.75f, 0.55f, {0.74f, 0.68f, 0.54f}, 0.36f);
            }

            if (buckTimer <= 0.0f) {
                tryToggleMount();
                playerVel.y = 4.2f;
                grounded = false;
                pushAudio(AUDIO_BUCK);
                showToast("Djuret kastade av dig! Smyg närmare och tryck E snabbare för att lugna.", 3.6f);
                return;
            }
        } else {
            // Bonded BotW riding: momentum, 3 spurs, trail auto-follow & subtle low-bond drift!
            if (mountSpurTimer > 0.0f) {
                mountSpurTimer = m_maxf(0.0f, mountSpurTimer - dt);
                if (rng.next01() < dt * 16.0f) {
                    Vec3 rSide{m_cosf(playerYaw), 0.0f, -m_sinf(playerYaw)};
                    Vec3 pOff = rSide * rng.range(-0.8f, 0.8f) + Vec3{0, rng.range(0.8f, 1.8f), 0};
                    renderer.spawnParticle(playerPos + pOff,
                        {-m_sinf(playerYaw) * 4.5f, 0.2f, -m_cosf(playerYaw) * 4.5f},
                        0.26f, 0.28f, {0.96f, 0.98f, 1.0f}, 0.58f);
                }
            }
            if (in.sprint && !prevInput.sprint && mountSpurs > 0) {
                mountSpurs--;
                mountSpurTimer = 2.1f;
                mountSpurRecharge = 0.0f;
                pushAudio(AUDIO_SPUR);
                for (int i = 0; i < 10; ++i) {
                    renderer.spawnParticle(playerPos + Vec3{rng.range(-0.6f, 0.6f), 0.22f, rng.range(-0.6f, 0.6f)},
                        {-m_sinf(playerYaw) * rng.range(2.0f, 4.5f), rng.range(0.5f, 1.5f), -m_cosf(playerYaw) * rng.range(2.0f, 4.5f)},
                        0.68f, 0.55f, {0.82f, 0.76f, 0.62f}, 0.40f);
                }
            } else if (mountSpurs < 3 && mountSpurTimer <= 0.0f) {
                mountSpurRecharge += dt / 3.0f;
                if (mountSpurRecharge >= 1.0f) {
                    mountSpurRecharge -= 1.0f;
                    mountSpurs++;
                }
            }

            // Realistic steering & gentle banking
            float steerRate = (mountSpeed > 3.0f) ? 2.4f : 3.2f;
            float steer = -in.moveX;
            if (m_fabsf(steer) > 0.05f) {
                playerYaw += steer * steerRate * dt;
                turnLean = m_lerp(turnLean, m_clampf(-steer * 0.20f, -0.22f, 0.22f), m_clampf(8.0f * dt, 0.0f, 1.0f));
            } else {
                turnLean = m_lerp(turnLean, 0.0f, m_clampf(6.5f * dt, 0.0f, 1.0f));
            }

            // Subtle wild drift when bond is still low
            if (a.bond < 0.8f && mountSpeed > 4.0f) {
                wildDriftTimer -= dt;
                if (wildDriftTimer <= -2.6f && rng.next01() < dt * 0.8f) {
                    wildDriftTimer = 0.8f;
                    wildDriftDir = (rng.next01() < 0.5f) ? -1.0f : 1.0f;
                }
                if (wildDriftTimer > 0.0f) {
                    playerYaw += wildDriftDir * 0.35f * dt;
                }
            } else {
                wildDriftTimer = 0.0f;
            }

            // BotW Trail Auto-Follow when rider isn't manually steering
            if (m_fabsf(in.moveX) < 0.08f && mountSpeed > 3.5f && trailMask(playerPos.x, playerPos.z) > 0.35f) {
                float lookDist = 5.5f;
                float aL = playerYaw + 0.38f;
                float aR = playerYaw - 0.38f;
                float tL = trailMask(playerPos.x + m_sinf(aL) * lookDist, playerPos.z + m_cosf(aL) * lookDist);
                float tR = trailMask(playerPos.x + m_sinf(aR) * lookDist, playerPos.z + m_cosf(aR) * lookDist);
                if (tL > tR + 0.08f) playerYaw += 0.65f * dt;
                else if (tR > tL + 0.08f) playerYaw -= 0.65f * dt;
            }

            // Momentum & gait acceleration
            float maxMountSpd = (mountSpurTimer > 0.0f) ? 14.8f : 12.0f;
            if (in.moveZ > 0.1f) {
                mountSpeed = m_lerp(mountSpeed, maxMountSpd, m_clampf(3.8f * dt, 0.0f, 1.0f));
            } else if (in.moveZ < -0.1f) {
                mountSpeed = m_maxf(0.0f, mountSpeed - 11.0f * dt);
            } else {
                // Gentle coast/cruise momentum feel
                mountSpeed = m_maxf(0.0f, mountSpeed - 1.35f * dt);
            }

            float mFwdX = m_sinf(playerYaw);
            float mFwdZ = m_cosf(playerYaw);
            playerVel.x = m_lerp(playerVel.x, mFwdX * mountSpeed, m_clampf(8.5f * dt, 0.0f, 1.0f));
            playerVel.z = m_lerp(playerVel.z, mFwdZ * mountSpeed, m_clampf(8.5f * dt, 0.0f, 1.0f));

            if (mountSpurTimer > 0.0f) hud.mountGait = 4;
            else if (mountSpeed < 0.6f) hud.mountGait = 0;
            else if (mountSpeed < 4.5f) hud.mountGait = 1;
            else if (mountSpeed < 8.5f) hud.mountGait = 2;
            else hud.mountGait = 3;

            if (in.jump && !prevInput.jump && grounded) {
                playerVel.y = 9.8f;
                grounded = false;
                pushAudio(AUDIO_JUMP);
            }
        }
    } else {
        // Unmounted knight movement + sneak crouch
        bool isSneaking = (in.sneak != 0 && grounded);
        sneakAmount = m_lerp(sneakAmount, isSneaking ? 1.0f : 0.0f, m_clampf(10.0f * dt, 0.0f, 1.0f));
        float moveSpeed = static_cast<float>(speedUnits) * 0.075f * (isSneaking ? 0.55f : 1.0f);
        Vec3 targetVel = wishDir * moveSpeed;
        float accel = grounded ? 14.0f : 5.5f;
        playerVel.x = m_lerp(playerVel.x, targetVel.x, m_clampf(accel * dt, 0.0f, 1.0f));
        playerVel.z = m_lerp(playerVel.z, targetVel.z, m_clampf(accel * dt, 0.0f, 1.0f));

        if (wishLen > 0.08f) {
            float desiredYaw = m_atan2f(wishDir.x, wishDir.z);
            float yawDiff = desiredYaw - playerYaw;
            while (yawDiff > PI) yawDiff -= TWO_PI;
            while (yawDiff < -PI) yawDiff += TWO_PI;
            turnLean = m_lerp(turnLean, m_clampf(yawDiff * 1.8f, -0.22f, 0.22f), m_clampf(9.0f * dt, 0.0f, 1.0f));
            playerYaw = m_lerpAngle(playerYaw, desiredYaw, m_clampf(11.0f * dt, 0.0f, 1.0f));
        } else {
            turnLean = m_lerp(turnLean, 0.0f, m_clampf(8.0f * dt, 0.0f, 1.0f));
        }

        if (in.jump && !prevInput.jump && grounded) {
            playerVel.y = 8.4f;
            grounded = false;
            pushAudio(AUDIO_JUMP);
        }
        hud.mountGait = 0;
    }

    playerVel.y -= 21.5f * dt;
    // Gentle slow updraft buoyancy if jumping inside one of the 3 rising wind columns!
    if (!grounded) {
        for (uint32_t u = 0; u < world.updraftCount; ++u) {
            const Updraft& up = world.updrafts[u];
            float dx = playerPos.x - up.pos.x;
            float dz = playerPos.z - up.pos.z;
            if (dx * dx + dz * dz < up.radius * up.radius && playerPos.y < up.pos.y + 22.0f) {
                playerVel.y = m_minf(6.5f, playerVel.y + 14.5f * dt);
                break;
            }
        }
    }
    playerPos += playerVel * dt;
    resolveCollisions(playerPos, isMounted ? 0.72f : 0.45f);

    float groundY = terrainHeight(playerPos.x, playerPos.z);
    // Keep player elevated nicely when walking across bridges
    for (uint32_t i = 0; i < world.buildingCount; ++i) {
        const Building& b = world.buildings[i];
        if (b.kind != BLD_BRIDGE_WOOD && b.kind != BLD_BRIDGE_STONE) continue;
        float dx = playerPos.x - b.pos.x;
        float dz = playerPos.z - b.pos.z;
        float ca = m_cosf(-b.yaw), sa = m_sinf(-b.yaw);
        float lx = dx * ca - dz * sa;
        float lz = dx * sa + dz * ca;
        float hw = 6.8f * b.scale, hd = 2.6f * b.scale;
        if (m_fabsf(lx) < hw && m_fabsf(lz) < hd) {
            float t = lx / hw;
            float arch = (b.kind == BLD_BRIDGE_WOOD) ? (1.0f - t * t) * 1.25f * b.scale : 0.9f * b.scale;
            groundY = m_maxf(groundY, b.pos.y + arch + 0.14f);
        }
    }

    if (playerPos.y <= groundY) {
        playerPos.y = groundY;
        if (!prevGrounded && playerVel.y < -3.5f) {
            landSquash = 1.0f;
            pushAudio(isMounted ? AUDIO_GALLOP : AUDIO_STEP);
        }
        playerVel.y = 0.0f;
        grounded = true;
    }
    prevGrounded = grounded;
    if (landSquash > 0.0f) landSquash = m_maxf(0.0f, landSquash - dt * 4.5f);

    float hSpeed = m_sqrtf(playerVel.x * playerVel.x + playerVel.z * playerVel.z);
    if (grounded && hSpeed > 0.5f) {
        walkPhase += dt * hSpeed * (isMounted ? 1.05f : 1.65f);
        stepTimer -= dt;
        if (stepTimer <= 0.0f) {
            float sneakSlow = (sneakAmount > 0.3f) ? 1.45f : 1.0f;
            stepTimer = (isMounted ? (0.34f / m_maxf(0.8f, hSpeed / 11.0f)) : (0.44f / m_maxf(0.8f, hSpeed / 7.5f))) * sneakSlow;
            pushAudio(isMounted ? AUDIO_GALLOP : AUDIO_STEP);
            if (isMounted && hSpeed > 8.0f) {
                renderer.spawnParticle(playerPos + Vec3{rng.range(-0.3f, 0.3f), 0.18f, rng.range(-0.3f, 0.3f)},
                    {rng.range(-0.6f, 0.6f), 0.65f, rng.range(-0.6f, 0.6f)}, 0.65f, 0.55f, {0.72f, 0.68f, 0.55f}, 0.32f);
            }
        }
    }

    if (mountedAnimalIdx >= 0) {
        Animal& a = world.animals[mountedAnimalIdx];
        a.pos = playerPos;
        a.yaw = playerYaw;
        a.animPhase = walkPhase;
        a.moving = hSpeed > 0.5f ? 1 : 0;
    }
}

void GameState::updateAnimals(float dt) {
    float pHSpeed = m_sqrtf(playerVel.x * playerVel.x + playerVel.z * playerVel.z);
    for (uint32_t i = 0; i < world.animalCount; ++i) {
        Animal& a = world.animals[i];
        if (a.mounted) continue;

        if (a.kind == ANIMAL_BUTTERFLY) {
            a.animPhase += dt * 16.0f;
            a.stateTimer -= dt;
            if (a.stateTimer <= 0.0f) {
                a.stateTimer = rng.range(1.2f, 3.2f);
                Vec3 toHome = a.home - a.pos;
                if (toHome.lenXZ() > a.wanderRadius) {
                    a.targetYaw = m_atan2f(toHome.x, toHome.z) + rng.range(-0.6f, 0.6f);
                } else {
                    a.targetYaw = rng.range(0.0f, TWO_PI);
                }
            }
            a.yaw = m_lerpAngle(a.yaw, a.targetYaw, dt * 2.5f);
            a.pos.x += m_sinf(a.yaw) * 1.4f * dt;
            a.pos.z += m_cosf(a.yaw) * 1.4f * dt;
            float baseH = terrainHeight(a.pos.x, a.pos.z) + 1.4f + 0.6f * m_sinf(a.animPhase * 0.14f + i);
            a.pos.y = m_lerp(a.pos.y, baseH, dt * 3.0f);
            continue;
        }

        if (a.kind == ANIMAL_FROG) {
            a.stateTimer -= dt;
            if (a.hopHeight > 0.0f || a.speed > 0.05f) {
                a.pos.x += m_sinf(a.yaw) * a.speed * dt;
                a.pos.z += m_cosf(a.yaw) * a.speed * dt;
                a.animPhase += dt * 6.0f;
                if (a.animPhase >= PI) {
                    a.animPhase = 0.0f;
                    a.hopHeight = 0.0f;
                    a.speed = 0.0f;
                } else {
                    a.hopHeight = m_sinf(a.animPhase) * 0.62f;
                }
            } else if (a.stateTimer <= 0.0f) {
                a.stateTimer = rng.range(1.4f, 4.2f);
                Vec3 toHome = a.home - a.pos;
                a.yaw = (toHome.lenXZ() > a.wanderRadius) ? m_atan2f(toHome.x, toHome.z) : rng.range(0.0f, TWO_PI);
                a.speed = 2.0f;
                a.animPhase = 0.01f;
                if ((a.pos - playerPos).lenSq() < 16.0f * 16.0f && rng.next01() < 0.35f) pushAudio(AUDIO_FROG);
            }
            float gy = terrainHeight(a.pos.x, a.pos.z);
            bool hasW = false;
            float wl = waterLevelAt(a.pos.x, a.pos.z, hasW);
            if (hasW) gy = m_maxf(gy, wl + 0.04f);
            a.pos.y = gy + a.hopHeight;
            continue;
        }

        // Whistle summon: briskly gallop straight to the player!
        if (a.calledByWhistle) {
            Vec3 toPlayer = playerPos - a.pos;
            float dist = toPlayer.lenXZ();
            if (dist <= 4.2f) {
                a.calledByWhistle = false;
                a.moving = 0;
                a.speed = 0.0f;
                a.stateTimer = 4.0f;
            } else {
                a.targetYaw = m_atan2f(toPlayer.x, toPlayer.z);
                a.yaw = m_lerpAngle(a.yaw, a.targetYaw, dt * 6.0f);
                a.speed = 9.5f;
                a.moving = 1;
                a.pos.x += m_sinf(a.yaw) * a.speed * dt;
                a.pos.z += m_cosf(a.yaw) * a.speed * dt;
                a.animPhase += dt * a.speed * 1.4f;
                a.home = a.pos;
            }
            a.pos.y = terrainHeight(a.pos.x, a.pos.z);
            continue;
        }

        // Wild horse spook if player approaches loudly without sneaking
        if (a.kind == ANIMAL_HORSE && !a.tamed && mode == MODE_PLAYING) {
            Vec3 away = a.pos - playerPos;
            float d = away.lenXZ();
            if (d < 9.5f && pHSpeed > 4.8f && sneakAmount < 0.35f) {
                a.spookTimer += dt;
                if (a.spookTimer > 0.25f) {
                    a.targetYaw = m_atan2f(away.x, away.z) + rng.range(-0.4f, 0.4f);
                    a.speed = 6.2f;
                    a.moving = 1;
                    a.stateTimer = 2.4f;
                    a.spookTimer = 0.0f;
                }
            } else {
                a.spookTimer = 0.0f;
            }
        }

        // Horse, Wolf, Bear gentle wandering
        a.stateTimer -= dt;
        if (a.stateTimer <= 0.0f) {
            a.stateTimer = rng.range(2.2f, 6.0f);
            if (rng.next01() < 0.42f) {
                a.moving = 0;
                a.speed = 0.0f;
            } else {
                a.moving = 1;
                a.speed = (a.kind == ANIMAL_HORSE) ? 2.4f : (a.kind == ANIMAL_WOLF ? 2.7f : 1.6f);
                Vec3 toHome = a.home - a.pos;
                if (toHome.lenXZ() > a.wanderRadius) {
                    a.targetYaw = m_atan2f(toHome.x, toHome.z);
                } else {
                    a.targetYaw = rng.range(0.0f, TWO_PI);
                }
            }
        }
        if (a.moving) {
            a.yaw = m_lerpAngle(a.yaw, a.targetYaw, dt * 2.2f);
            a.pos.x += m_sinf(a.yaw) * a.speed * dt;
            a.pos.z += m_cosf(a.yaw) * a.speed * dt;
            a.animPhase += dt * a.speed * 2.4f;
        }
        a.pos.y = terrainHeight(a.pos.x, a.pos.z);
    }
}

void GameState::updateNpcs(float dt) {
    for (uint32_t i = 0; i < world.npcCount; ++i) {
        Npc& n = world.npcs[i];
        Vec3 diff = playerPos - n.pos;
        float d = diff.lenXZ();
        if (d < 10.5f && mode == MODE_PLAYING) {
            float targetYaw = m_atan2f(diff.x, diff.z);
            n.yaw = m_lerpAngle(n.yaw, targetYaw, dt * 4.5f);
            float prevWave = n.waveAmount;
            n.waveAmount = m_minf(1.0f, n.waveAmount + dt * 3.5f);
            n.wavePhase += dt * 7.5f;
            // Auto greet once when approaching closely!
            if (prevWave < 0.1f && d < 9.5f && hud.npcBubbleTimer <= 0.2f) {
                hud.npcBubbleIdx = i;
                hud.npcBubbleTimer = 4.6f;
                pushAudio(AUDIO_NPC_WAVE);
            }
        } else {
            n.yaw = m_lerpAngle(n.yaw, n.homeYaw, dt * 2.0f);
            n.waveAmount = m_maxf(0.0f, n.waveAmount - dt * 2.5f);
        }
    }
}

void GameState::updateTreesAndChests(float dt) {
    for (uint32_t i = 0; i < world.treeCount; ++i) {
        Tree& t = world.trees[i];
        if (t.shakeTimer > 0.0f) t.shakeTimer = m_maxf(0.0f, t.shakeTimer - dt);
        if (t.state == 1) {
            t.fallTimer += dt;
            t.fallAngle = m_minf(HALF_PI, t.fallTimer * t.fallTimer * 1.9f);
            if (t.fallAngle >= HALF_PI - 0.02f) {
                t.state = 2; // Becomes stump
                for (int p = 0; p < 16; ++p) {
                    renderer.spawnParticle(t.pos + Vec3{rng.range(-2.0f, 2.0f), 0.6f, rng.range(-2.0f, 2.0f)},
                        {rng.range(-1.2f, 1.2f), rng.range(1.0f, 2.4f), rng.range(-1.2f, 1.2f)},
                        1.1f, 1.2f, {0.74f, 0.72f, 0.56f}, 0.42f);
                }
            }
        }
    }

    for (uint32_t i = 0; i < world.chestCount; ++i) {
        Chest& c = world.chests[i];
        if (c.state >= CHEST_CLOSED && c.digProgress < 1.0f) {
            c.digProgress = m_minf(1.0f, c.digProgress + dt * 2.8f);
        }
        if (c.state == CHEST_OPEN && c.lidAngle < 1.85f) {
            c.lidAngle = m_minf(1.85f, c.lidAngle + dt * 4.2f);
        }
    }
}

void GameState::updateDiscoveries(float dt) {
    uint32_t discovered = 0;
    uint32_t current = 0;
    float bestD = 1e9f;

    for (uint32_t i = 0; i < world.zoneCount; ++i) {
        DiscoveryZone& z = world.zones[i];
        float dx = playerPos.x - z.x;
        float dz = playerPos.z - z.z;
        float d = m_sqrtf(dx * dx + dz * dz);
        if (d < bestD) { bestD = d; current = i; }
        if (!z.discovered && d < z.radius && mode == MODE_PLAYING) {
            z.discovered = true;
            hud.discoverBannerZone = i;
            hud.discoverBannerTimer = 4.5f;
            pushAudio(AUDIO_DISCOVER);
        }
        if (z.discovered) ++discovered;
    }

    hud.discoveredCount = discovered;
    hud.totalZones = world.zoneCount;
    hud.currentZoneIdx = current;
    if (hud.discoverBannerTimer > 0.0f) hud.discoverBannerTimer = m_maxf(0.0f, hud.discoverBannerTimer - dt);
    if (hud.npcBubbleTimer > 0.0f) hud.npcBubbleTimer = m_maxf(0.0f, hud.npcBubbleTimer - dt);
    if (hud.toastTimer > 0.0f) hud.toastTimer = m_maxf(0.0f, hud.toastTimer - dt);
}

void GameState::updateContextPrompt() {
    hud.promptKind = 0;
    hud.promptTarget = -1;
    hud.promptText[0] = '\0';
    if (mode != MODE_PLAYING) return;

    // 0. Mounted soothe / pat prompt
    if (mountedAnimalIdx >= 0) {
        const Animal& a = world.animals[mountedAnimalIdx];
        if (!a.tamed) {
            hud.promptKind = 9;
            hud.promptTarget = mountedAnimalIdx;
            copyStr(hud.promptText, sizeof(hud.promptText), "Lugna djuret!");
            return;
        }
        if (a.bond < 0.95f) {
            hud.promptKind = 9;
            hud.promptTarget = mountedAnimalIdx;
            copyStr(hud.promptText, sizeof(hud.promptText), "Klappa djuret");
            return;
        }
    }

    // 1. World pickup
    for (uint32_t i = 0; i < world.pickupCount; ++i) {
        if (world.pickups[i].collected) continue;
        if ((world.pickups[i].pos - playerPos).lenSq() < 3.6f * 3.6f) {
            hud.promptKind = 3;
            hud.promptTarget = static_cast<int32_t>(i);
            const char* tn = (world.pickups[i].tool == TOOL_SWORD) ? "Svärd" : (world.pickups[i].tool == TOOL_AXE ? "Yxa" : "Mugg");
            copyStr(hud.promptText, sizeof(hud.promptText), "Plocka upp ");
            appendStr(hud.promptText, sizeof(hud.promptText), tn);
            return;
        }
    }
    // 2. Treasure chest
    for (uint32_t i = 0; i < world.chestCount; ++i) {
        const Chest& c = world.chests[i];
        if (c.state == CHEST_OPEN) continue;
        if ((c.pos - playerPos).lenSq() < 4.5f * 4.5f) {
            hud.promptKind = (c.state == CHEST_BURIED) ? 1 : 2;
            hud.promptTarget = static_cast<int32_t>(i);
            copyStr(hud.promptText, sizeof(hud.promptText), (c.state == CHEST_BURIED) ? "Gräv fram skattkista" : "Öppna skattkista");
            return;
        }
    }
    // 3. Mountable animal nearby
    if (mountedAnimalIdx < 0) {
        for (uint32_t i = 0; i < world.animalCount; ++i) {
            const Animal& a = world.animals[i];
            if (!isMountable(a.kind)) continue;
            if ((a.pos - playerPos).lenSq() < 4.2f * 4.2f) {
                hud.promptKind = 4;
                hud.promptTarget = static_cast<int32_t>(i);
                copyStr(hud.promptText, sizeof(hud.promptText), "Rid på ");
                appendStr(hud.promptText, sizeof(hud.promptText), animalMountName(a.kind));
                appendStr(hud.promptText, sizeof(hud.promptText), " (+60 hastighet)");
                return;
            }
        }
    }
    // 4. Mug near water
    bool isWell = false;
    if (hasMug && !mugFilled && isNearWaterSource(world, playerPos.x, playerPos.z, isWell)) {
        hud.promptKind = 6;
        copyStr(hud.promptText, sizeof(hud.promptText), isWell ? "Fyll muggen i brunnen" : "Fyll muggen i vattenkällan");
        return;
    }
    // 5. Tree chopping hint
    if (equippedTool == TOOL_AXE && hasAxe) {
        for (uint32_t i = 0; i < world.treeCount; ++i) {
            const Tree& t = world.trees[i];
            if (t.state == 0 && t.kind != TREE_HERO_OAK && (t.pos - playerPos).lenSq() < 4.4f * 4.4f) {
                hud.promptKind = 5;
                hud.promptTarget = static_cast<int32_t>(i);
                copyStr(hud.promptText, sizeof(hud.promptText), "Hugg ner träd med yxan");
                return;
            }
        }
    }
    // 6. Friendly NPC greeting hint
    for (uint32_t i = 0; i < world.npcCount; ++i) {
        if ((world.npcs[i].pos - playerPos).lenSq() < 5.5f * 5.5f) {
            hud.promptKind = 8;
            hud.promptTarget = static_cast<int32_t>(i);
            copyStr(hud.promptText, sizeof(hud.promptText), "Prata med ");
            appendStr(hud.promptText, sizeof(hud.promptText), world.npcs[i].name);
            return;
        }
    }
}

void GameState::update(float dt, const InputState& in) {
    dt = m_clampf(dt, 0.0001f, 0.05f);
    audioQueueCount = 0;
    if (mode == MODE_PAUSED) {
        prevInput = in;
        return;
    }

    time += dt;
    if (actionAnimTimer > 0.0f) actionAnimTimer = m_maxf(0.0f, actionAnimTimer - dt);
    if (actionCooldown > 0.0f) actionCooldown = m_maxf(0.0f, actionCooldown - dt);

    if (mode == MODE_MAIN_MENU) {
        menuOrbitAngle += dt * 0.065f;
        updateAnimals(dt);
        updateNpcs(dt);
        renderer.updateParticles(dt, world);
    } else if (mode == MODE_WAKEUP) {
        wakeTimer += dt;
        // Allow skipping wake-up animation immediately by moving or jumping
        if (wakeTimer >= wakeDuration || m_fabsf(in.moveX) > 0.25f || m_fabsf(in.moveZ) > 0.25f || in.jump) {
            mode = MODE_PLAYING;
            wakeTimer = wakeDuration;
        }
        updateAnimals(dt);
        updateNpcs(dt);
        renderer.updateParticles(dt, world);
    } else {
        updatePlayer(dt, in);
        updateAnimals(dt);
        updateNpcs(dt);
        updateTreesAndChests(dt);
        updateDiscoveries(dt);
        updateContextPrompt();
        renderer.updateParticles(dt, world);
    }

    // Update HUD snapshot
    hud.mode = static_cast<uint32_t>(mode);
    hud.equippedTool = static_cast<uint32_t>(equippedTool);
    hud.hasSword = hasSword ? 1u : 0u;
    hud.hasAxe = hasAxe ? 1u : 0u;
    hud.hasMug = hasMug ? 1u : 0u;
    hud.mugFilled = mugFilled ? 1u : 0u;
    hud.bagSlotCount = bag.count;
    uint32_t tot = 0;
    for (uint32_t i = 0; i < bag.count; ++i) tot += bag[i].count;
    hud.bagTotalItems = tot;
    hud.playerX = playerPos.x; hud.playerY = playerPos.y; hud.playerZ = playerPos.z;
    hud.playerYaw = playerYaw;
    hud.camYaw = camYaw;
    hud.wakeProgress = m_clampf(wakeTimer / wakeDuration, 0.0f, 1.0f);
    hud.mountSpurs = mountSpurs;
    hud.mountTamed = (mountedAnimalIdx >= 0 && world.animals[mountedAnimalIdx].tamed) ? 1u : 0u;
    hud.sneaking = (mountedAnimalIdx < 0 && sneakAmount > 0.35f) ? 1u : 0u;
    hud.hasTamedMount = (lastTamedAnimalIdx >= 0) ? 1u : 0u;
    hud.tameProgress = m_clampf(tameProgress, 0.0f, 1.0f);
    hud.spurCharge = m_clampf(mountSpurRecharge, 0.0f, 1.0f);

    prevInput = in;
}

void GameState::submitWorldVisuals() {
    // Buildings
    for (uint32_t i = 0; i < world.buildingCount; ++i) {
        const Building& b = world.buildings[i];
        uint16_t mid = MESH_COTTAGE;
        Vec3 tint{1, 1, 1};
        switch (b.kind) {
            case BLD_COTTAGE:       mid = MESH_COTTAGE; tint = (b.variant == 2) ? Vec3{0.96f, 0.88f, 0.78f} : Vec3{1,1,1}; break;
            case BLD_MILL_CABIN:    mid = MESH_MILL_CABIN; break;
            case BLD_WELL:          mid = MESH_WELL; break;
            case BLD_BRIDGE_WOOD:   mid = MESH_BRIDGE_WOOD; break;
            case BLD_BRIDGE_STONE:  mid = MESH_BRIDGE_STONE; break;
            case BLD_RUIN_PILLAR:   mid = MESH_RUIN_PILLAR; break;
            case BLD_RUIN_ARCH:     mid = MESH_RUIN_ARCH; break;
            case BLD_MINE_ENTRANCE: mid = MESH_MINE_ENTRANCE; break;
            case BLD_STONE_ARCH:    mid = MESH_STONE_ARCH; break;
            case BLD_LANTERN_POST:  mid = MESH_LANTERN_POST; break;
            case BLD_CHOPPING_BLOCK:mid = MESH_CHOPPING_BLOCK; break;
            case BLD_SHRINECAIRN:   mid = MESH_SHRINE_CAIRN; break;
            case BLD_FENCE:         mid = MESH_FENCE; break;
            case BLD_ANCIENT_TOWER: continue; // Replaced by translucent rising updrafts!
            case BLD_ANCIENT_RELIC: mid = MESH_ANCIENT_RELIC; break;
            case BLD_BUSH:          mid = MESH_BUSH; tint = (b.variant == 1) ? Vec3{0.82f, 0.95f, 0.80f} : Vec3{1,1,1}; break;
        }
        renderer.submitInstance(mid, trs(b.pos, b.yaw, b.scale), tint);
    }

    // Rocks
    for (uint32_t i = 0; i < world.rockCount; ++i) {
        const Rock& r = world.rocks[i];
        if ((r.pos - renderer.camPos).lenSq() > 420.0f * 420.0f) continue;
        renderer.submitInstance(MESH_ROCK_0 + (r.variant % 3), trs(r.pos, r.yaw, r.sx, r.sy, r.sz));
    }

    // Trees & Stumps
    for (uint32_t i = 0; i < world.treeCount; ++i) {
        const Tree& t = world.trees[i];
        if ((t.pos - renderer.camPos).lenSq() > 390.0f * 390.0f) continue;
        if (t.state == 2) {
            renderer.submitInstance(MESH_STUMP, trs(t.pos, t.yaw, t.scale));
        } else {
            uint16_t mid = (t.kind == TREE_PINE) ? MESH_TREE_PINE : (t.kind == TREE_HERO_OAK ? MESH_TREE_HERO_OAK : MESH_TREE_OAK);
            Mat4 m = Mat4::translate(t.pos) * Mat4::rotateY(t.yaw);
            if (t.state == 1) {
                m = m * Mat4::rotateZ(t.fallAngle);
                renderer.submitInstance(MESH_STUMP, trs(t.pos, t.yaw, t.scale));
            } else if (t.shakeTimer > 0.0f) {
                m = m * Mat4::rotateZ(m_sinf(t.shakeTimer * 48.0f) * 0.07f * t.shakeTimer);
            }
            m = m * Mat4::scale(t.scale);
            renderer.submitInstance(mid, m);
        }
    }

    // Treasure Chests (including grand gold-sparking updraft chests!)
    for (uint32_t i = 0; i < world.chestCount; ++i) {
        const Chest& c = world.chests[i];
        float maxD = c.goldSparkle ? 360.0f : 210.0f;
        if ((c.pos - renderer.camPos).lenSq() > maxD * maxD) continue;
        float sc = c.scale > 0.1f ? c.scale : 1.0f;
        float digPop = (c.digProgress > 0.2f && c.digProgress < 0.95f) ? m_sinf((c.digProgress - 0.2f) / 0.75f * PI) * 0.14f : 0.0f;
        float drawSc = sc * (1.0f + digPop);
        float buriedOff = (1.0f - c.digProgress) * -0.44f * sc;
        Vec3 cp = c.pos + Vec3{0, buriedOff, 0};
        float pulse = 0.45f + 0.35f * m_sinf(time * 3.5f + c.shimmerPhase);
        float shimmer = (c.state != CHEST_OPEN) ? (c.goldSparkle ? pulse * 2.1f : pulse) : 0.0f;
        Vec3 tint = c.goldSparkle ? Vec3{1.15f, 1.02f, 0.78f} : Vec3{1, 1, 1};
        if (c.state == CHEST_BURIED) {
            renderer.submitInstance(MESH_DIRT_MOUND, trs(c.pos, c.yaw, sc), {1, 1, 1}, shimmer * 0.6f);
        }
        renderer.submitInstance(MESH_CHEST_BASE, trs(cp, c.yaw, drawSc), tint, shimmer * 0.55f);
        Mat4 lidM = Mat4::translate(cp) * Mat4::rotateY(c.yaw) * Mat4::translate(0, 0.58f * drawSc, -0.44f * drawSc) * Mat4::rotateX(-c.lidAngle) * Mat4::scale(drawSc);
        renderer.submitInstance(MESH_CHEST_LID, lidM, tint, shimmer * 0.6f);
    }

    // Glowing World Tool Pickups
    for (uint32_t i = 0; i < world.pickupCount; ++i) {
        const WorldPickup& p = world.pickups[i];
        if (p.collected) continue;
        uint16_t mid = (p.tool == TOOL_SWORD) ? MESH_TOOL_SWORD : (p.tool == TOOL_AXE ? MESH_TOOL_AXE : MESH_TOOL_MUG_EMPTY);
        float bob = m_sinf(time * 2.8f + i) * 0.14f;
        Mat4 m = Mat4::translate(p.pos + Vec3{0, 0.65f + bob, 0}) * Mat4::rotateY(time * 1.1f + p.yaw) * Mat4::rotateZ(p.tool == TOOL_MUG ? 0.0f : 0.35f) * Mat4::scale(1.25f);
        renderer.submitInstance(mid, m, {1.05f, 1.02f, 0.96f}, 0.95f);
    }

    // Knight (Third-Person, NO backpack!)
    {
        float rawWake = (mode == MODE_WAKEUP) ? m_clampf(wakeTimer / wakeDuration, 0.0f, 1.0f) : 1.0f;
        Vec3 kBase = playerPos;
        float seatY = 0.0f;
        if (mountedAnimalIdx >= 0) {
            AnimalKind mk = world.animals[mountedAnimalIdx].kind;
            seatY = (mk == ANIMAL_HORSE) ? 1.16f : (mk == ANIMAL_BEAR ? 1.18f : 0.62f);
            float mBob = world.animals[mountedAnimalIdx].moving ? m_fabsf(m_sinf(world.animals[mountedAnimalIdx].animPhase)) * 0.08f : m_sinf(time * 2.1f) * 0.02f;
            kBase.y += seatY + mBob;
        }

        float hSpeed = m_sqrtf(playerVel.x * playerVel.x + playerVel.z * playerVel.z);
        float moveAmt = m_clampf(hSpeed / 7.0f, 0.0f, 1.0f);
        bool isSprinting = (hud.movementSpeed > (mountedAnimalIdx >= 0 ? 165u : 105u));
        bool isBucking = (mountedAnimalIdx >= 0 && !world.animals[mountedAnimalIdx].tamed);
        float breath = m_sinf(time * 2.2f) * 0.025f;
        float walkBob = (grounded && mountedAnimalIdx < 0) ? m_fabsf(m_sinf(walkPhase)) * 0.09f * moveAmt : 0.0f;
        float sneakDrop = (mountedAnimalIdx < 0) ? sneakAmount * 0.34f : 0.0f;
        float buckLift = isBucking ? m_fabsf(m_sinf(buckPhase)) * 0.24f : 0.0f;
        float squashY = 1.0f - m_sinf(landSquash * PI) * 0.12f;
        float squashXZ = 1.0f + m_sinf(landSquash * PI) * 0.06f;
        float fwdLean = (mountedAnimalIdx < 0) ? (moveAmt * (isSprinting ? 0.18f : 0.08f) + sneakAmount * 0.34f) : (isBucking ? -0.18f + m_sinf(buckPhase) * 0.16f : moveAmt * 0.12f);
        float torsoTwist = m_sinf(walkPhase) * 0.09f * moveAmt;
        float headIdleYaw = (1.0f - moveAmt) * m_sinf(time * 0.85f) * 0.14f;

        if (actionAnimTimer > 0.0f && (actionKind == 1 || actionKind == 2)) {
            float p = 1.0f - (actionAnimTimer / 0.4f);
            torsoTwist += m_sinf(p * TWO_PI) * 0.34f;
        }

        Mat4 root = Mat4::translate(kBase + Vec3{0.0f, walkBob + breath * 0.6f - sneakDrop + buckLift, 0.0f}) * Mat4::rotateY(playerYaw);
        if (mode == MODE_WAKEUP) {
            // 2-stage wake-up: reclining -> sitting up (0..0.55) -> standing tall with curious glance (0.55..1.0)
            float sitT = m_smoothstep(0.0f, 0.55f, rawWake);
            float standT = m_smoothstep(0.55f, 1.0f, rawWake);
            float lean = m_lerp(m_lerp(-1.35f, -0.25f, sitT), 0.0f, standT);
            float lift = m_lerp(m_lerp(0.28f, 0.10f, sitT), 0.0f, standT);
            headIdleYaw += m_sinf(standT * PI) * 0.42f;
            root = root * Mat4::translate(0, lift, 0) * Mat4::rotateX(lean);
        } else {
            root = root * Mat4::rotateZ(-turnLean) * Mat4::rotateX(fwdLean);
        }
        root = root * Mat4::scale(squashXZ, squashY, squashXZ);

        Mat4 torsoM = root * Mat4::rotateY(torsoTwist) * Mat4::scale(1.0f, 1.0f + breath * 0.8f, 1.0f);
        renderer.submitInstance(MESH_KNIGHT_TORSO, torsoM);
        renderer.submitInstance(MESH_KNIGHT_HEAD, torsoM * Mat4::translate(0, 1.38f + breath * 0.4f, 0) * Mat4::rotateY(headIdleYaw));

        bool airborne = (!grounded && mountedAnimalIdx < 0);
        float legSwing = (mountedAnimalIdx >= 0) ? 0.55f : (airborne ? 0.38f : m_sinf(walkPhase) * 0.55f * moveAmt);
        float armSwing = airborne ? -0.58f : (-m_sinf(walkPhase) * 0.48f * moveAmt);

        if (actionAnimTimer > 0.0f) {
            float p = 1.0f - (actionAnimTimer / 0.4f);
            if (actionKind == 1 || actionKind == 2) {
                // Crisp wind-up -> decisive slash/chop -> follow-through
                float swingCurve = (p < 0.25f) ? m_lerp(-0.35f, -2.0f, p / 0.25f) : m_lerp(-2.0f, 0.95f, m_smoothstep(0.25f, 0.82f, p));
                armSwing = swingCurve;
            } else if (actionKind == 5) armSwing = -1.9f; // raise mug to drink!
            else if (actionKind == 4) armSwing = -0.9f;   // dip mug to fill!
        }

        // Left & right arms (subtle Gladiator hand-brushing-grass pose when walking unarmed through tall grass!)
        bool brushingGrass = (grounded && mountedAnimalIdx < 0 && equippedTool == TOOL_NONE && actionAnimTimer <= 0.0f &&
                              moveAmt > 0.15f && isGrassAllowed(playerPos.x, playerPos.z) &&
                              getCutFactor(world, playerPos.x, playerPos.z) < 0.5f);
        float brushZ = brushingGrass ? 0.52f + m_sinf(walkPhase * 0.5f) * 0.06f : 0.0f;
        float brushX = brushingGrass ? -0.34f : armSwing;
        float lArmZ = airborne ? -0.28f : 0.0f;
        float rArmX = (mountedAnimalIdx >= 0) ? ((patAnimTimer > 0.0f) ? (-1.25f + m_sinf(patAnimTimer * 28.0f) * 0.18f) : -0.35f) : (brushX - sneakAmount * 0.25f);

        renderer.submitInstance(MESH_KNIGHT_ARM, torsoM * Mat4::translate(-0.34f, 1.26f, 0) * Mat4::rotateZ(lArmZ) * Mat4::rotateX(mountedAnimalIdx >= 0 ? -0.5f : (airborne ? -0.42f : -armSwing - sneakAmount * 0.25f)));
        Mat4 rArm = torsoM * Mat4::translate(0.34f, 1.26f, 0) * Mat4::rotateZ(airborne ? 0.28f : brushZ) * Mat4::rotateX(rArmX);
        renderer.submitInstance(MESH_KNIGHT_ARM, rArm);
        // Legs
        if (mountedAnimalIdx >= 0) {
            renderer.submitInstance(MESH_KNIGHT_LEG, root * Mat4::translate(-0.28f, 0.62f, 0.05f) * Mat4::rotateZ(-0.45f) * Mat4::rotateX(-0.35f));
            renderer.submitInstance(MESH_KNIGHT_LEG, root * Mat4::translate( 0.28f, 0.62f, 0.05f) * Mat4::rotateZ( 0.45f) * Mat4::rotateX(-0.35f));
        } else if (airborne) {
            renderer.submitInstance(MESH_KNIGHT_LEG, root * Mat4::translate(-0.14f, 0.68f, 0.04f) * Mat4::rotateX(-0.42f));
            renderer.submitInstance(MESH_KNIGHT_LEG, root * Mat4::translate( 0.14f, 0.68f, -0.02f) * Mat4::rotateX( 0.28f));
        } else {
            float sneakKnee = sneakAmount * 0.34f;
            renderer.submitInstance(MESH_KNIGHT_LEG, root * Mat4::translate(-0.14f, 0.64f + sneakAmount * 0.14f, 0.06f * sneakAmount) * Mat4::rotateX(legSwing - sneakKnee));
            renderer.submitInstance(MESH_KNIGHT_LEG, root * Mat4::translate( 0.14f, 0.64f + sneakAmount * 0.14f, -0.04f * sneakAmount) * Mat4::rotateX(-legSwing + sneakKnee * 0.6f));
        }

        // Held tool in knight's right hand
        if (equippedTool != TOOL_NONE) {
            Mat4 hand = rArm * Mat4::translate(0.0f, -0.44f, 0.08f) * Mat4::rotateX(equippedTool == TOOL_MUG ? 0.0f : HALF_PI);
            if (equippedTool == TOOL_SWORD) renderer.submitInstance(MESH_TOOL_SWORD, hand);
            else if (equippedTool == TOOL_AXE) renderer.submitInstance(MESH_TOOL_AXE, hand);
            else if (equippedTool == TOOL_MUG) renderer.submitInstance(mugFilled ? MESH_TOOL_MUG_WATER : MESH_TOOL_MUG_EMPTY, hand);
        }
    }

    // Wildlife (Horses, Wolves, Bears, Frogs, Butterflies)
    for (uint32_t i = 0; i < world.animalCount; ++i) {
        const Animal& a = world.animals[i];
        if ((a.pos - renderer.camPos).lenSq() > 210.0f * 210.0f) continue;

        bool bucking = (a.mounted && !a.tamed);
        float aBreath = 1.0f + m_sinf(time * 2.0f + static_cast<float>(i) * 1.7f) * 0.02f;
        float p = a.animPhase;
        Mat4 root = Mat4::translate(a.pos) * Mat4::rotateY(a.yaw);
        if (a.kind == ANIMAL_HORSE) {
            float fl = bucking ? (-0.75f + m_sinf(buckPhase) * 0.45f) : (a.moving ? m_sinf(p) * 0.62f : 0.0f);
            float fr = bucking ? (-0.65f - m_sinf(buckPhase) * 0.45f) : (a.moving ? m_sinf(p + 0.55f) * 0.62f : 0.0f);
            float hl = bucking ? ( 0.35f + m_sinf(buckPhase) * 0.25f) : (a.moving ? m_sinf(p + PI) * 0.62f : 0.0f);
            float hr = bucking ? ( 0.35f - m_sinf(buckPhase) * 0.25f) : (a.moving ? m_sinf(p + PI + 0.55f) * 0.62f : 0.0f);
            float bob = bucking ? m_fabsf(m_sinf(buckPhase)) * 0.26f : (a.moving ? m_fabsf(m_sinf(p)) * 0.10f : m_sinf(time * 2.0f + i) * 0.015f);
            float pitch = bucking ? (-0.32f + m_sinf(buckPhase) * 0.28f) : (a.moving ? m_sinf(p) * 0.06f : 0.0f);
            Vec3 t = horseTint(a.variant);
            Mat4 bodyM = root * Mat4::translate(0, bob, 0) * Mat4::rotateX(pitch) * Mat4::scale(1.0f, aBreath, 1.0f);
            renderer.submitInstance(MESH_HORSE_BODY, bodyM, t);
            renderer.submitInstance(MESH_HORSE_LEG, root * Mat4::translate(-0.26f, 0.98f + bob * 0.6f,  0.62f) * Mat4::rotateX(fl), t);
            renderer.submitInstance(MESH_HORSE_LEG, root * Mat4::translate( 0.26f, 0.98f + bob * 0.6f,  0.62f) * Mat4::rotateX(fr), t);
            renderer.submitInstance(MESH_HORSE_LEG, root * Mat4::translate(-0.26f, 0.98f, -0.62f) * Mat4::rotateX(hl), t);
            renderer.submitInstance(MESH_HORSE_LEG, root * Mat4::translate( 0.26f, 0.98f, -0.62f) * Mat4::rotateX(hr), t);
        } else if (a.kind == ANIMAL_WOLF) {
            float fl = bucking ? (-0.65f + m_sinf(buckPhase) * 0.35f) : (a.moving ? m_sinf(p) * 0.58f : 0.0f);
            float fr = bucking ? (-0.55f - m_sinf(buckPhase) * 0.35f) : (a.moving ? m_sinf(p + 0.55f) * 0.58f : 0.0f);
            float hl = bucking ? 0.30f : (a.moving ? m_sinf(p + PI) * 0.58f : 0.0f);
            float hr = bucking ? 0.30f : (a.moving ? m_sinf(p + PI + 0.55f) * 0.58f : 0.0f);
            float bob = bucking ? m_fabsf(m_sinf(buckPhase)) * 0.22f : (a.moving ? m_fabsf(m_sinf(p)) * 0.07f : m_sinf(time * 2.4f + i) * 0.012f);
            float pitch = bucking ? (-0.28f + m_sinf(buckPhase) * 0.24f) : (a.moving ? m_sinf(p) * 0.06f : 0.0f);
            Vec3 t = wolfTint(a.variant);
            Mat4 bodyM = root * Mat4::translate(0, bob, 0) * Mat4::rotateX(pitch) * Mat4::scale(1.0f, aBreath, 1.0f);
            renderer.submitInstance(MESH_WOLF_BODY, bodyM, t);
            renderer.submitInstance(MESH_WOLF_LEG, root * Mat4::translate(-0.18f, 0.66f + bob * 0.5f,  0.42f) * Mat4::rotateX(fl), t);
            renderer.submitInstance(MESH_WOLF_LEG, root * Mat4::translate( 0.18f, 0.66f + bob * 0.5f,  0.42f) * Mat4::rotateX(fr), t);
            renderer.submitInstance(MESH_WOLF_LEG, root * Mat4::translate(-0.18f, 0.66f, -0.42f) * Mat4::rotateX(hl), t);
            renderer.submitInstance(MESH_WOLF_LEG, root * Mat4::translate( 0.18f, 0.66f, -0.42f) * Mat4::rotateX(hr), t);
        } else if (a.kind == ANIMAL_BEAR) {
            float fl = bucking ? (-0.55f + m_sinf(buckPhase) * 0.30f) : (a.moving ? m_sinf(p) * 0.44f : 0.0f);
            float fr = bucking ? (-0.45f - m_sinf(buckPhase) * 0.30f) : (a.moving ? m_sinf(p + 0.55f) * 0.44f : 0.0f);
            float hl = bucking ? 0.25f : (a.moving ? m_sinf(p + PI) * 0.44f : 0.0f);
            float hr = bucking ? 0.25f : (a.moving ? m_sinf(p + PI + 0.55f) * 0.44f : 0.0f);
            float bob = bucking ? m_fabsf(m_sinf(buckPhase)) * 0.20f : (a.moving ? m_fabsf(m_sinf(p)) * 0.08f : m_sinf(time * 1.6f + i) * 0.018f);
            float pitch = bucking ? (-0.26f + m_sinf(buckPhase) * 0.22f) : (a.moving ? m_sinf(p) * 0.05f : 0.0f);
            Vec3 t = bearTint(a.variant);
            Mat4 bodyM = root * Mat4::translate(0, bob, 0) * Mat4::rotateX(pitch) * Mat4::scale(1.0f, aBreath, 1.0f);
            renderer.submitInstance(MESH_BEAR_BODY, bodyM, t);
            renderer.submitInstance(MESH_BEAR_LEG, root * Mat4::translate(-0.42f, 0.78f + bob * 0.5f,  0.56f) * Mat4::rotateX(fl), t);
            renderer.submitInstance(MESH_BEAR_LEG, root * Mat4::translate( 0.42f, 0.78f + bob * 0.5f,  0.56f) * Mat4::rotateX(fr), t);
            renderer.submitInstance(MESH_BEAR_LEG, root * Mat4::translate(-0.42f, 0.78f, -0.56f) * Mat4::rotateX(hl), t);
            renderer.submitInstance(MESH_BEAR_LEG, root * Mat4::translate( 0.42f, 0.78f, -0.56f) * Mat4::rotateX(hr), t);
        } else if (a.kind == ANIMAL_FROG) {
            float hopStretch = 1.0f + a.hopHeight * 0.45f;
            float hopSq = 1.0f / m_sqrtf(hopStretch);
            Vec3 ft = (a.variant == 0) ? Vec3{1,1,1} : (a.variant == 1 ? Vec3{0.82f, 1.15f, 0.72f} : Vec3{1.15f, 1.05f, 0.65f});
            renderer.submitInstance(MESH_FROG, root * Mat4::scale(hopSq, hopStretch, hopSq), ft, 0.0f, false);
        } else if (a.kind == ANIMAL_BUTTERFLY) {
            float flap = m_sinf(a.animPhase) * 0.95f;
            Vec3 bt = butterflyTint(a.variant);
            renderer.submitInstance(MESH_BUTTERFLY_BODY, root, {1,1,1}, 0.0f, false);
            renderer.submitInstance(MESH_BUTTERFLY_WING_L, root * Mat4::rotateZ( flap), bt, 0.25f, false);
            renderer.submitInstance(MESH_BUTTERFLY_WING_R, root * Mat4::rotateZ(-flap), bt, 0.25f, false);
        }
    }

    // Friendly NPCs (Gnomes, Humans, Trolls — idle breathing & cheerful waving bounce!)
    for (uint32_t i = 0; i < world.npcCount; ++i) {
        const Npc& n = world.npcs[i];
        float idleBob = m_sinf(time * 2.1f + static_cast<float>(i) * 1.3f) * 0.025f;
        float idleSway = (1.0f - n.waveAmount) * m_sinf(time * 1.1f + static_cast<float>(i) * 2.1f) * 0.06f;
        float waveBounce = m_fabsf(m_sinf(n.wavePhase)) * 0.07f * n.waveAmount;
        Mat4 root = Mat4::translate(n.pos + Vec3{0.0f, idleBob + waveBounce, 0.0f}) * Mat4::rotateY(n.yaw) * Mat4::rotateZ(idleSway);
        float armLift = m_lerp(0.15f, -2.55f, n.waveAmount);
        float armWave = m_sinf(n.wavePhase) * 0.42f * n.waveAmount;

        if (n.kind == NPC_GNOME) {
            Vec3 tint = (n.variant == 1) ? Vec3{0.82f, 1.0f, 1.25f} : Vec3{1, 1, 1};
            renderer.submitInstance(MESH_GNOME_BODY, root, tint);
            renderer.submitInstance(MESH_NPC_ARM, root * Mat4::translate(0.28f, 0.56f, 0) * Mat4::rotateZ(armLift * 0.8f + armWave) * Mat4::scale(0.85f));
            renderer.submitInstance(MESH_NPC_ARM, root * Mat4::translate(-0.28f, 0.56f, 0) * Mat4::scale(0.85f));
        } else if (n.kind == NPC_HUMAN) {
            Vec3 tint = (n.variant == 1) ? Vec3{1.15f, 0.94f, 0.82f} : (n.variant == 2 ? Vec3{0.85f, 1.05f, 1.15f} : Vec3{1,1,1});
            renderer.submitInstance(MESH_HUMAN_BODY, root, tint);
            renderer.submitInstance(MESH_NPC_ARM, root * Mat4::translate(0.32f, 1.28f, 0) * Mat4::rotateZ(armLift + armWave));
            renderer.submitInstance(MESH_NPC_ARM, root * Mat4::translate(-0.32f, 1.28f, 0));
        } else {
            renderer.submitInstance(MESH_TROLL_BODY, root);
            renderer.submitInstance(MESH_NPC_ARM, root * Mat4::translate(0.95f, 2.05f, 0) * Mat4::rotateZ(armLift + armWave) * Mat4::scale(1.65f, 1.9f, 1.65f), {0.46f, 0.55f, 0.40f});
            renderer.submitInstance(MESH_NPC_ARM, root * Mat4::translate(-0.95f, 2.05f, 0) * Mat4::scale(1.65f, 1.9f, 1.65f), {0.46f, 0.55f, 0.40f});
        }
    }
}

void GameState::buildRenderFrame(float aspect) {
    Vec3 camPos, camTarget;
    float fade = 1.0f;

    if (mode == MODE_MAIN_MENU) {
        // Breathtaking sweeping vista over Solängskullen, cottage, horse & distant peaks!
        float oa = menuOrbitAngle;
        camPos = {m_sinf(oa) * 16.5f + 2.0f, terrainHeight(0, 0) + 5.8f, m_cosf(oa) * 14.5f + 6.0f};
        camTarget = {-16.0f, terrainHeight(-16.0f, -32.0f) + 3.2f, -32.0f};
        smoothCamY = playerPos.y;
        smoothCamDist = camDist;
    } else if (mode == MODE_WAKEUP) {
        float t = m_smoothstep(0.0f, 1.0f, wakeTimer / wakeDuration);
        fade = m_smoothstep(0.0f, 0.45f, wakeTimer / wakeDuration);
        Vec3 startCam = playerPos + Vec3{4.8f, 2.3f, -4.6f};
        Vec3 endCam = playerPos + Vec3{7.2f, 3.6f, 0.0f};
        camPos = lerp(startCam, endCam, t);
        camTarget = playerPos + lerp(Vec3{0.0f, 0.8f, 0.0f}, Vec3{0.0f, 2.2f, 0.0f}, t);
        smoothCamY = playerPos.y;
        smoothCamDist = camDist;
    } else {
        float sy, cy; m_sincosf(camYaw, sy, cy);
        float sp, cp; m_sincosf(camPitch, sp, cp);
        float mountRaise = (mountedAnimalIdx >= 0) ? 1.0f : 0.0f;
        float hSpeed = m_sqrtf(playerVel.x * playerVel.x + playerVel.z * playerVel.z);
        bool isSprinting = (hud.movementSpeed > (mountedAnimalIdx >= 0 ? 165u : 105u));
        float targetDist = camDist + (mountedAnimalIdx >= 0 ? 1.15f : 0.0f) + (isSprinting ? 0.55f : 0.0f);
        smoothCamY = m_lerp(smoothCamY, playerPos.y, 0.16f);
        smoothCamDist = m_lerp(smoothCamDist, targetDist, 0.14f);
        float camSway = grounded ? m_sinf(walkPhase) * 0.035f * m_clampf(hSpeed / 7.5f, 0.0f, 1.0f) : 0.0f;
        Vec3 pivot = Vec3{playerPos.x, smoothCamY + 1.85f + mountRaise + camSway, playerPos.z};
        camPos = pivot + Vec3{sy * cp * smoothCamDist, sp * smoothCamDist, cy * cp * smoothCamDist};
        float cGround = terrainHeight(camPos.x, camPos.z) + 1.15f;
        if (camPos.y < cGround) camPos.y = cGround;
        camTarget = pivot + Vec3{0, 0.35f, 0};
    }

    renderer.beginFrame(camPos, camTarget, playerPos, aspect, time, qualityLevel, fade);
    renderer.cullTerrain(meshes);
    submitWorldVisuals();
    renderer.finalizeBatches();
    renderer.streamGrass(world, playerPos);
    renderer.buildParticleOutput();
}

} // namespace ra
