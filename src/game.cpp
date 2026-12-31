#include "game.hpp"

namespace ra {

namespace {

inline Vec3 horseTint(uint8_t v) {
    switch (v & 7) {
        case 0: return {0.96f, 0.72f, 0.50f}; // Bay Pinto (warm chestnut w/ cream spots)
        case 1: return {0.42f, 0.38f, 0.36f}; // Black/Tobiano Pinto
        case 2: return {1.06f, 0.84f, 0.58f}; // Warm Chestnut
        case 3: return {1.26f, 1.27f, 1.30f}; // Dappled Grey/White
        case 4: return {1.28f, 1.08f, 0.66f}; // Golden Palomino
        case 5: return {0.44f, 0.37f, 0.32f}; // Dark Midnight Bay
        case 6: return {0.74f, 0.84f, 0.96f}; // Blue Roan Pinto
        default:return {1.14f, 0.96f, 0.70f}; // Buckskin / Dun
    }
}

inline Vec3 wolfTint(uint8_t v) {
    switch (v % 3) {
        case 0: return {0.94f, 0.90f, 0.84f}; // Timber Grey
        case 1: return {1.24f, 1.28f, 1.34f}; // Arctic Silver
        default:return {0.82f, 0.72f, 0.60f}; // Tawny Dark-Back
    }
}

inline Vec3 bearTint(uint8_t v) {
    switch (v % 3) {
        case 0: return {1.00f, 0.88f, 0.76f}; // Grizzly Brown
        case 1: return {0.58f, 0.56f, 0.58f}; // Black Bear
        default:return {1.18f, 0.78f, 0.52f}; // Cinnamon Bear
    }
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
        case ANIMAL_HORSE:             return "häst";
        case ANIMAL_WOLF:              return "varg";
        case ANIMAL_BEAR:              return "björn";
        case ANIMAL_DINO_TRICERATOPS:  return "triceratops";
        case ANIMAL_DINO_STEGOSAURUS:  return "stegosaurus";
        case ANIMAL_DINO_PARASAUROLOPHUS: return "parasaurolophus";
        default:                       return "djur";
    }
}

inline bool isMountable(AnimalKind k) {
    return k == ANIMAL_HORSE || k == ANIMAL_WOLF || k == ANIMAL_BEAR
        || k == ANIMAL_DINO_TRICERATOPS || k == ANIMAL_DINO_STEGOSAURUS || k == ANIMAL_DINO_PARASAUROLOPHUS;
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
        case ITEM_GLIDER:   return "Hängglidare";
        case ITEM_FISH:     return "Fisk";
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

    activeRealm = 0;
    setActiveRealm(0);
    worldMeshVersion = 1;
    realmFadeTimer = 0.0f;
    realmCooldown = 0.0f;
    caveFactor = 0.0f;
    memset(discoveredZones, 0, sizeof(discoveredZones));

    populateWorld(world);
    buildAllMeshes(meshes, permArena, &world);
    meshes.count = MESH_COUNT;
    renderer.init(permArena);

    bag.init(bagArena, 64);
    mode = MODE_MAIN_MENU;
    time = 0.0f;
    menuOrbitAngle = 0.42f;
    wakeTimer = 0.0f;
    wakeDuration = 3.6f;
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
    hasSword = hasAxe = hasMug = mugFilled = hasGlider = gliding = false;
    swimming = false;
    swimPhase = 0.0f;
    swimSplashTimer = 0.0f;
    airTime = 0.0f;
    equippedTool = TOOL_NONE;
    fishingDockIdx = -1;
    fishingPhase = 0;
    fishingTimer = 0.0f;
    fishingCastPower = 0.0f;
    fishingTension = 0.0f;
    fishingTensionPeak = 0.0f;
    fishingDist = 0.0f;
    fishingReelClickTimer = 0.0f;
    fishingPrevReel = 0.0f;
    rodBend = 0.0f;
    hookedFishIdx = -1;
    snowStorm = 0.0f;
    volcanoGlow = 0.0f;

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
    resetCape();
    initFish();
    initAmbientFish();

    memset(&hud, 0, sizeof(hud));
    hud.totalZones = world.zoneCount;
    hud.movementSpeed = 100;
    hud.mountSpurs = 3;
}

void GameState::startNewGame() {
    bagArena.reset();
    bag.init(bagArena, 64);

    uint32_t prevRealm = activeRealm;
    activeRealm = 0;
    setActiveRealm(0);
    realmFadeTimer = 0.0f;
    realmCooldown = 0.0f;
    caveFactor = 0.0f;
    memset(discoveredZones, 0, sizeof(discoveredZones));
    populateWorld(world);
    if (prevRealm != 0) {
        rebuildRealmTerrainAndWater(meshes, 0, &world);
        worldMeshVersion++;
    }

    hasSword = false;
    hasAxe = false;
    hasMug = false;
    mugFilled = false;
    hasGlider = false;
    gliding = false;
    swimming = false;
    swimPhase = 0.0f;
    swimSplashTimer = 0.0f;
    airTime = 0.0f;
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
    playerYaw = -HALF_PI;
    camYaw = HALF_PI;
    camPitch = 0.24f;
    camDist = 7.4f;
    smoothCamY = playerPos.y;
    smoothCamDist = camDist;
    landSquash = 0.0f;
    turnLean = 0.0f;
    grounded = true;
    prevGrounded = true;
    fishingPhase = 0;
    fishingDockIdx = -1;
    hookedFishIdx = -1;
    rodBend = 0.0f;
    resetCape();
    initFish();
    initAmbientFish();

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
    fishingPhase = 0;
    fishingDockIdx = -1;
    hookedFishIdx = -1;
    rodBend = 0.0f;
    if (activeRealm != 0) {
        switchRealm(0);
    }
    mountSpeed = 0.0f;
    buckTimer = 0.0f;
    mountSpurTimer = 0.0f;
    patAnimTimer = 0.0f;
    sneakAmount = 0.0f;
    gliding = false;
    swimming = false;
    swimPhase = 0.0f;
    swimSplashTimer = 0.0f;
    caveFactor = 0.0f;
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
    resetCape();
    showToast("Återvände till Solängskullen.", 2.5f);
}

void GameState::switchRealm(uint32_t targetRealm) {
    targetRealm = (targetRealm == 1u) ? 1u : 0u;
    if (targetRealm == activeRealm) return;

    // Preserve discovered zones per realm
    for (uint32_t i = 0; i < world.zoneCount && i < MAX_DISCOVERY_ZONES; ++i) {
        discoveredZones[activeRealm][i] = world.zones[i].discovered;
    }

    bool wasMounted = (mountedAnimalIdx >= 0);
    AnimalKind mountKind = ANIMAL_HORSE;
    uint8_t mountVar = 0;
    float mountBond = 1.0f;
    if (wasMounted) {
        mountKind = world.animals[mountedAnimalIdx].kind;
        mountVar = world.animals[mountedAnimalIdx].variant;
        mountBond = world.animals[mountedAnimalIdx].bond;
    }

    activeRealm = targetRealm;
    setActiveRealm(activeRealm);
    populateWorld(world);
    rebuildRealmTerrainAndWater(meshes, activeRealm, &world);
    worldMeshVersion++;

    for (uint32_t i = 0; i < world.zoneCount && i < MAX_DISCOVERY_ZONES; ++i) {
        world.zones[i].discovered = discoveredZones[activeRealm][i];
    }

    if (activeRealm == 1u) {
        float sz = -24.0f + caveLocalZ(288.0f - 308.0f);
        playerPos = {288.0f, terrainHeight(288.0f, sz), sz};
        playerYaw = -HALF_PI;
        camYaw = HALF_PI;
        showToast("Du kliver ut ur grottan i Glöddalen!", 4.5f);
    } else {
        float sz = -24.0f + caveLocalZ(-288.0f + 308.0f);
        playerPos = {-288.0f, terrainHeight(-288.0f, sz), sz};
        playerYaw = HALF_PI;
        camYaw = -HALF_PI;
        showToast("Du återvänder till Gröna dalen!", 4.2f);
    }
    playerVel = {0, 0, 0};
    grounded = true;
    prevGrounded = true;
    gliding = false;
    swimming = false;
    swimPhase = 0.0f;
    swimSplashTimer = 0.0f;
    airTime = 0.0f;
    caveFactor = 0.65f;
    realmFadeTimer = 0.90f;
    realmCooldown = 2.2f;
    smoothCamY = playerPos.y;
    mountedAnimalIdx = -1;
    lastTamedAnimalIdx = -1;
    fishingPhase = 0;
    fishingDockIdx = -1;
    hookedFishIdx = -1;
    rodBend = 0.0f;

    if (wasMounted) {
        for (uint32_t i = 0; i < world.animalCount; ++i) {
            if (world.animals[i].kind == mountKind) {
                Animal& a = world.animals[i];
                a.pos = playerPos;
                a.yaw = playerYaw;
                a.variant = mountVar;
                a.mounted = true;
                a.tamed = true;
                a.bond = m_maxf(0.8f, mountBond);
                mountedAnimalIdx = static_cast<int32_t>(i);
                lastTamedAnimalIdx = static_cast<int32_t>(i);
                break;
            }
        }
    }

    renderer.activeParticleCount = 0;
    resetCape();
    initFish();
    initAmbientFish();
    pushAudio(AUDIO_REALM_SHIFT);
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
    } else if (p.tool == TOOL_GLIDER) {
        hasGlider = true;
        addItem(ITEM_GLIDER, COL_RED, 1);
        showToast("Hittade Hängglidare! Tryck Mellanslag i luften för att glidflyga.", 5.0f);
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
            appendStr(msg, sizeof(msg), "! Tryck R upprepade gånger för att lugna!");
            showToast(msg, 3.6f);
        } else {
            tameProgress = 1.0f;
            buckTimer = 0.0f;
            lastTamedAnimalIdx = best;
            pushAudio(AUDIO_MOUNT);
            char msg[96];
            copyStr(msg, sizeof(msg), "Rider på ");
            appendStr(msg, sizeof(msg), animalMountName(a.kind));
            appendStr(msg, sizeof(msg), "! (+60 hastighet • Shift: Spurt • R: Klappa)");
            showToast(msg, 3.2f);
        }
        return true;
    }
    return false;
}

bool GameState::tryToggleFishing() {
    if (fishingPhase > 0) {
        if (hookedFishIdx >= 0 && hookedFishIdx < MAX_AMBIENT_FISH) {
            ambientFish[hookedFishIdx].hooked = false;
        }
        hookedFishIdx = -1;
        fishingPhase = 0;
        fishingDockIdx = -1;
        fishingTension = 0.0f;
        fishingTensionPeak = 0.0f;
        fishingCastPower = 0.0f;
        fishingDist = 0.0f;
        fishingPrevReel = 0.0f;
        rodBend = 0.0f;
        showToast("Du lade tillbaka fiskespöt på bryggan.", 2.4f);
        return true;
    }
    if (mountedAnimalIdx >= 0) return false;
    for (uint32_t i = 0; i < world.dockCount; ++i) {
        const FishingDock& d = world.docks[i];
        float dx = playerPos.x - d.rodPos.x;
        float dz = playerPos.z - d.rodPos.z;
        if (dx * dx + dz * dz < 3.0f * 3.0f) {
            fishingDockIdx = static_cast<int32_t>(i);
            fishingPhase = 1;
            fishingTimer = 0.0f;
            fishingCastPower = 0.0f;
            fishingTension = 0.0f;
            fishingTensionPeak = 0.0f;
            fishingDist = 0.0f;
            fishingPrevReel = 0.0f;
            hookedFishIdx = -1;
            rodBend = 0.0f;
            playerPos = {d.pos.x + d.waterDir.x * 5.2f, d.pos.y + 0.52f, d.pos.z + d.waterDir.z * 5.2f};
            playerVel = {0, 0, 0};
            playerYaw = m_atan2f(d.waterDir.x, d.waterDir.z);
            camYaw = m_atan2f(-d.waterDir.x, -d.waterDir.z);
            grounded = true;
            gliding = false;
            showToast("Håll Vänsterklick/RT för att ladda och kasta! (Spöt stannar på bryggan)", 3.8f);
            return true;
        }
    }
    return false;
}

bool GameState::tryInteract() {
    if (fishingPhase > 0) return tryToggleFishing();
    if (mountedAnimalIdx >= 0 && !world.animals[mountedAnimalIdx].tamed) return false;

    // 0. Check nearby fishing dock rod (starts fishing without adding rod to bag!)
    if (mountedAnimalIdx < 0 && tryToggleFishing()) return true;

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
    if (fishingPhase > 0) return false; // Left-click reels/casts via in.reel while fishing!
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
    // World boundary softly keeps player inside expanded mountain/highland ring
    if (activeRealm == 1u) {
        pos.x = m_clampf(pos.x, -520.0f, 342.0f);
    } else {
        pos.x = m_clampf(pos.x, -342.0f, 520.0f);
    }
    pos.z = m_clampf(pos.z, -490.0f, 490.0f);

    // Buildings & Wells
    for (uint32_t i = 0; i < world.buildingCount; ++i) {
        const Building& b = world.buildings[i];
        if (b.kind == BLD_CAVE_TUNNEL) continue;
        if (b.kind == BLD_BRIDGE_WOOD || b.kind == BLD_BRIDGE_STONE) {
            // Solid side collision against arched bridge railings (jump above railTopY - 0.22m to stand on top!)
            float dx = pos.x - b.pos.x;
            float dz = pos.z - b.pos.z;
            float sa, ca; m_sincosf(b.yaw, sa, ca);
            float lx = dx * ca - dz * sa;
            float lz = dx * sa + dz * ca;
            float halfLen = bridgeHalfSpanLocal(b.kind) * b.scale;
            if (m_fabsf(lx) < halfLen + radius * 0.45f) {
                float u = m_clampf(lx / halfLen, -1.0f, 1.0f);
                float deckY = b.pos.y + bridgeDeckTopYLocal(b.kind, u) * b.scale;
                float railTopY = b.pos.y + bridgeRailTopYLocal(b.kind, u) * b.scale;
                if (pos.y >= deckY - 1.4f && pos.y < railTopY - 0.22f) {
                    float railZ = bridgeRailCenterZLocal(b.kind) * b.scale;
                    float minZ = bridgeRailHalfThickLocal(b.kind) * b.scale + radius;
                    bool pushed = false;
                    for (int side = -1; side <= 1; side += 2) {
                        float rz = side * railZ;
                        if (m_fabsf(lz - rz) < minZ) {
                            lz = (lz <= rz) ? (rz - minZ) : (rz + minZ);
                            pushed = true;
                        }
                    }
                    if (pushed) {
                        pos.x = b.pos.x + lx * ca + lz * sa;
                        pos.z = b.pos.z - lx * sa + lz * ca;
                    }
                }
            }
            continue;
        }
        if (b.kind == BLD_RUIN_ARCH) {
            // Walk-through Viking Dolmen Arch: collide solidly with the two monolith pillars at local x = ±2.55 * scale
            float sa, ca; m_sincosf(b.yaw, sa, ca);
            float pOff = 2.55f * b.scale;
            float pRad = 0.95f * b.scale;
            float minR = radius + pRad;
            for (int side = -1; side <= 1; side += 2) {
                float lx = side * pOff;
                float px = b.pos.x + ca * lx;
                float pz = b.pos.z - sa * lx;
                float dx = pos.x - px;
                float dz = pos.z - pz;
                float d2 = dx * dx + dz * dz;
                if (d2 < minR * minR && d2 > 1e-5f) {
                    float d = m_sqrtf(d2);
                    float push = minR - d;
                    pos.x += (dx / d) * push;
                    pos.z += (dz / d) * push;
                }
            }
            continue;
        }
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

    // Solid yaw-rotated elliptical collision on ALL rocks (jump on top to stand on them!)
    for (uint32_t i = 0; i < world.rockCount; ++i) {
        const Rock& r = world.rocks[i];
        float rockTopY = r.pos.y + r.sy * 1.10f;
        if (pos.y >= rockTopY - 0.24f) continue;
        float dx = pos.x - r.pos.x;
        float dz = pos.z - r.pos.z;
        float rx = m_maxf(0.28f, r.sx * 0.94f) + radius;
        float rz = m_maxf(0.28f, r.sz * 0.94f) + radius;
        float maxR = m_maxf(rx, rz);
        if (m_fabsf(dx) > maxR || m_fabsf(dz) > maxR) continue;
        float ca, sa; m_sincosf(r.yaw, sa, ca);
        float lx = dx * ca - dz * sa;
        float lz = dx * sa + dz * ca;
        float e2 = (lx * lx) / (rx * rx) + (lz * lz) / (rz * rz);
        if (e2 < 1.0f) {
            if (e2 < 1e-6f) {
                lx = rx;
                lz = 0.0f;
            } else {
                float invE = 1.0f / m_sqrtf(e2);
                lx *= invE;
                lz *= invE;
            }
            pos.x = r.pos.x + (lx * ca + lz * sa);
            pos.z = r.pos.z + (-lx * sa + lz * ca);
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
    if (in.interact && !prevInput.interact && fishingPhase > 0) {
        tryToggleFishing();
        return;
    }
    if (fishingPhase > 0) {
        playerVel = {0, 0, 0};
        grounded = true;
        gliding = false;
        hud.movementSpeed = 100u;
        hud.speedBonus = 0u;
        hud.mounted = 0u;
        updateFishing(dt, in);
        return;
    }
    if (in.mount && !prevInput.mount) tryToggleMount();
    if (in.whistle && !prevInput.whistle) tryWhistle();
    if (in.soothe && !prevInput.soothe && mountedAnimalIdx >= 0) trySootheMount();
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

    if (grounded || isMounted) {
        airTime = 0.0f;
        gliding = false;
    } else {
        airTime += dt;
    }

    if (isMounted) {
        sneakAmount = 0.0f;
        Animal& a = world.animals[mountedAnimalIdx];

        if (!a.tamed) {
            // Wild bucking taming phase! R (or Space secondary) calms the creature.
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
                showToast("Djuret kastade av dig! Smyg närmare och tryck R snabbare för att lugna.", 3.6f);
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

            // Realistic steering & gentle inward banking (+turnLean = RIGHT turn)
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
    } else if (swimming) {
        sneakAmount = 0.0f;
        gliding = false;
        airTime = 0.0f;
        float swimSpd = (in.sprint && wishLen > 0.1f) ? 5.8f : 4.4f;
        Vec3 targetVel = wishDir * swimSpd;
        playerVel.x = m_lerp(playerVel.x, targetVel.x, m_clampf(5.5f * dt, 0.0f, 1.0f));
        playerVel.z = m_lerp(playerVel.z, targetVel.z, m_clampf(5.5f * dt, 0.0f, 1.0f));
        if (wishLen > 0.08f) {
            float desiredYaw = m_atan2f(wishDir.x, wishDir.z);
            float yawDiff = desiredYaw - playerYaw;
            while (yawDiff > PI) yawDiff -= TWO_PI;
            while (yawDiff < -PI) yawDiff += TWO_PI;
            turnLean = m_lerp(turnLean, m_clampf(-yawDiff * 1.1f, -0.16f, 0.16f), m_clampf(6.5f * dt, 0.0f, 1.0f));
            playerYaw = m_lerpAngle(playerYaw, desiredYaw, m_clampf(7.5f * dt, 0.0f, 1.0f));
        } else {
            turnLean = m_lerp(turnLean, 0.0f, m_clampf(6.0f * dt, 0.0f, 1.0f));
        }
        if (in.jump && !prevInput.jump) {
            playerVel.y = 6.2f;
            pushAudio(AUDIO_SWIM);
        }
        hud.mountGait = 0;
    } else {
        // Unmounted knight movement + sneak crouch + Hang Glider flight
        if (!grounded && hasGlider && in.jump && !prevInput.jump && airTime > 0.12f) {
            gliding = !gliding;
            if (gliding) {
                pushAudio(AUDIO_GLIDE_OPEN);
                if (playerVel.y < -1.8f) playerVel.y = -1.8f;
            }
        }

        if (gliding) {
            sneakAmount = 0.0f;
            Vec3 glideDir = (wishLen > 0.08f) ? wishDir : Vec3{m_sinf(playerYaw), 0.0f, m_cosf(playerYaw)};
            float desiredYaw = m_atan2f(glideDir.x, glideDir.z);
            float yawDiff = desiredYaw - playerYaw;
            while (yawDiff > PI) yawDiff -= TWO_PI;
            while (yawDiff < -PI) yawDiff += TWO_PI;
            turnLean = m_lerp(turnLean, m_clampf(-yawDiff * 1.6f, -0.32f, 0.32f), m_clampf(5.5f * dt, 0.0f, 1.0f));
            playerYaw = m_lerpAngle(playerYaw, desiredYaw, m_clampf(4.5f * dt, 0.0f, 1.0f));
            float glideSpd = 11.2f;
            Vec3 fwd{m_sinf(playerYaw), 0.0f, m_cosf(playerYaw)};
            playerVel.x = m_lerp(playerVel.x, fwd.x * glideSpd, m_clampf(3.8f * dt, 0.0f, 1.0f));
            playerVel.z = m_lerp(playerVel.z, fwd.z * glideSpd, m_clampf(3.8f * dt, 0.0f, 1.0f));
            if (rng.next01() < dt * 14.0f) {
                Vec3 rSide{m_cosf(playerYaw), 0.0f, -m_sinf(playerYaw)};
                float side = (rng.next01() < 0.5f) ? -1.75f : 1.75f;
                renderer.spawnParticle(playerPos + rSide * side + Vec3{0, 2.25f, 0},
                    {-fwd.x * 4.0f, 0.1f, -fwd.z * 4.0f},
                    0.28f, 0.25f, {0.95f, 0.98f, 1.0f}, 0.36f);
            }
        } else {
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
                turnLean = m_lerp(turnLean, m_clampf(-yawDiff * 1.8f, -0.22f, 0.22f), m_clampf(9.0f * dt, 0.0f, 1.0f));
                playerYaw = m_lerpAngle(playerYaw, desiredYaw, m_clampf(11.0f * dt, 0.0f, 1.0f));
            } else {
                turnLean = m_lerp(turnLean, 0.0f, m_clampf(8.0f * dt, 0.0f, 1.0f));
            }

            if (in.jump && !prevInput.jump && grounded) {
                playerVel.y = 8.4f;
                grounded = false;
                pushAudio(AUDIO_JUMP);
            }
        }
        hud.mountGait = 0;
    }

    if (gliding) {
        playerVel.y = m_maxf(-1.65f, playerVel.y - 4.2f * dt);
    } else if (swimming) {
        // Gentle vertical damping while buoyancy handles water surface equilibrium below
        playerVel.y = m_lerp(playerVel.y, 0.0f, m_clampf(4.5f * dt, 0.0f, 1.0f));
    } else {
        playerVel.y -= 21.5f * dt;
    }

    // Updraft buoyancy & Realm 0 volcano thermal lift!
    if (!grounded && !swimming) {
        bool lifted = false;
        for (uint32_t u = 0; u < world.updraftCount; ++u) {
            const Updraft& up = world.updrafts[u];
            float dx = playerPos.x - up.pos.x;
            float dz = playerPos.z - up.pos.z;
            float maxH = gliding ? 52.0f : 22.0f;
            if (dx * dx + dz * dz < up.radius * up.radius && playerPos.y < up.pos.y + maxH) {
                if (gliding) playerVel.y = m_minf(9.5f, playerVel.y + 22.0f * dt);
                else playerVel.y = m_minf(6.5f, playerVel.y + 14.5f * dt);
                lifted = true;
                break;
            }
        }
        if (!lifted && gliding && activeRealm == 0u && playerPos.y < 145.0f) {
            float dxV = playerPos.x - world.volcanoPos.x;
            float dzV = playerPos.z - world.volcanoPos.z;
            if (dxV * dxV + dzV * dzV < 22.0f * 22.0f) {
                playerVel.y = m_minf(9.2f, playerVel.y + 20.0f * dt);
            }
        }
    }
    playerPos += playerVel * dt;
    resolveCollisions(playerPos, isMounted ? 0.72f : 0.45f);

    float groundY = terrainHeight(playerPos.x, playerPos.z);
    groundY = m_maxf(groundY, bridgeDeckHeightAt(world, playerPos.x, playerPos.z, playerPos.y));
    groundY = m_maxf(groundY, dockDeckHeightAt(world, playerPos.x, playerPos.z));
    groundY = m_maxf(groundY, rockTopHeightAt(world, playerPos.x, playerPos.z, playerPos.y));

    bool hasW = false;
    float waterY = waterLevelAt(playerPos.x, playerPos.z, hasW);
    float waterDepth = hasW ? (waterY - groundY) : 0.0f;

    if (!isMounted) {
        if (!swimming) {
            if (hasW && waterDepth > 0.82f && playerPos.y <= waterY - 0.55f) {
                swimming = true;
                grounded = false;
                gliding = false;
                airTime = 0.0f;
                swimSplashTimer = 0.12f;
                pushAudio(AUDIO_SWIM);
                for (int k = 0; k < 6; ++k) {
                    renderer.spawnParticle(
                        Vec3{playerPos.x + rng.range(-0.35f, 0.35f), waterY + 0.08f, playerPos.z + rng.range(-0.35f, 0.35f)},
                        {rng.range(-1.4f, 1.4f), rng.range(1.2f, 2.5f), rng.range(-1.4f, 1.4f)},
                        0.22f, 0.48f, {0.86f, 0.95f, 1.0f}, 0.72f, 8.0f, 0.04f);
                }
            }
        } else {
            if (!hasW || waterDepth < 0.62f || (playerPos.y > waterY - 0.22f && playerVel.y > 1.0f)) {
                swimming = false;
            }
        }
    } else {
        swimming = false;
        // Keep mounted animals swimming smoothly with head above deep water
        if (hasW && waterDepth > 1.35f && playerPos.y < waterY - 1.35f) {
            playerPos.y = m_lerp(playerPos.y, waterY - 1.35f, m_clampf(6.5f * dt, 0.0f, 1.0f));
            if (playerVel.y < 0.0f) playerVel.y = 0.0f;
        }
    }

    if (swimming) {
        float targetY = waterY - 0.95f + m_sinf(time * 2.6f) * 0.05f;
        if (playerVel.y < 1.2f) {
            playerPos.y = m_lerp(playerPos.y, targetY, m_clampf(6.2f * dt, 0.0f, 1.0f));
        }
        if (playerPos.y < groundY) playerPos.y = groundY;
        grounded = false;
        gliding = false;
        airTime = 0.0f;
        float hSpdSw = m_sqrtf(playerVel.x * playerVel.x + playerVel.z * playerVel.z);
        swimPhase += dt * (2.6f + hSpdSw * 0.85f);
        swimSplashTimer -= dt;
        if (swimSplashTimer <= 0.0f) {
            swimSplashTimer = (hSpdSw > 0.6f) ? 0.58f : 1.35f;
            if (hSpdSw > 0.6f) pushAudio(AUDIO_SWIM);
            int nDrop = (hSpdSw > 0.6f) ? 4 : 2;
            for (int k = 0; k < nDrop; ++k) {
                renderer.spawnParticle(
                    Vec3{playerPos.x + rng.range(-0.42f, 0.42f), waterY + 0.06f, playerPos.z + rng.range(-0.42f, 0.42f)},
                    {rng.range(-0.9f, 0.9f), rng.range(0.6f, 1.4f), rng.range(-0.9f, 0.9f)},
                    0.18f, 0.42f, {0.88f, 0.96f, 1.0f}, 0.55f, 6.0f, 0.03f);
            }
        }
    } else if (playerPos.y <= groundY) {
        playerPos.y = groundY;
        if (!prevGrounded && playerVel.y < -3.5f) {
            landSquash = 1.0f;
            pushAudio(isMounted ? AUDIO_GALLOP : AUDIO_STEP);
        }
        playerVel.y = 0.0f;
        grounded = true;
        gliding = false;
        airTime = 0.0f;
    } else if (playerPos.y > groundY + 0.14f) {
        grounded = false;
    }
    prevGrounded = grounded;
    if (landSquash > 0.0f) landSquash = m_maxf(0.0f, landSquash - dt * 4.5f);

    // Winding covered cave corridor clamp & seamless dual-realm switch through Tvillinggrottan
    bool inCaveX = (activeRealm == 0u)
        ? (playerPos.x < -286.0f && playerPos.x > -332.0f)
        : (playerPos.x >  286.0f && playerPos.x <  332.0f);
    float lxCave = (activeRealm == 0u) ? (playerPos.x + 308.0f) : (playerPos.x - 308.0f);
    float cCenterZ = -24.0f + caveLocalZ(lxCave);
    bool inCaveZ = (m_fabsf(playerPos.z - cCenterZ) < 6.2f);
    if (inCaveX && inCaveZ) {
        playerPos.z = m_clampf(playerPos.z, cCenterZ - 3.0f, cCenterZ + 3.0f);
        float depth = (activeRealm == 0u) ? (-286.0f - playerPos.x) : (playerPos.x - 286.0f);
        float targetCave = m_smoothstep(0.0f, 7.5f, depth);
        caveFactor = m_lerp(caveFactor, targetCave, m_clampf(dt * 8.0f, 0.0f, 1.0f));
        if (realmCooldown <= 0.0f) {
            if (activeRealm == 0u && playerPos.x < -324.0f) {
                switchRealm(1u);
                return;
            }
            if (activeRealm == 1u && playerPos.x > 324.0f) {
                switchRealm(0u);
                return;
            }
        }
    } else {
        caveFactor = m_lerp(caveFactor, 0.0f, m_clampf(dt * 8.0f, 0.0f, 1.0f));
    }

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
        a.speed = hSpeed;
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
            float burst = m_sinf(time * 2.1f + static_cast<float>(i) * 2.7f);
            bool fluttering = (burst > -0.25f);
            a.animPhase += dt * (fluttering ? 22.0f : 3.0f);
            a.stateTimer -= dt;
            if (a.stateTimer <= 0.0f) {
                a.stateTimer = rng.range(1.1f, 3.0f);
                Vec3 toHome = a.home - a.pos;
                if (toHome.lenXZ() > a.wanderRadius) {
                    a.targetYaw = m_atan2f(toHome.x, toHome.z) + rng.range(-0.6f, 0.6f);
                } else {
                    a.targetYaw = rng.range(0.0f, TWO_PI);
                }
            }
            a.yaw = m_lerpAngle(a.yaw, a.targetYaw, dt * (fluttering ? 2.8f : 1.6f));
            float bSpd = fluttering ? 1.55f : 0.92f;
            a.pos.x += m_sinf(a.yaw) * bSpd * dt;
            a.pos.z += m_cosf(a.yaw) * bSpd * dt;
            float baseH = terrainHeight(a.pos.x, a.pos.z) + 1.35f + 0.55f * m_sinf(time * 1.4f + i) + (fluttering ? 0.14f : -0.06f);
            a.pos.y = m_lerp(a.pos.y, baseH, dt * 3.0f);
            a.moving = fluttering ? 1 : 0;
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
                a.speed = (a.kind == ANIMAL_HORSE) ? 2.4f
                        : (a.kind == ANIMAL_WOLF)  ? 2.7f
                        : (a.kind == ANIMAL_BEAR)  ? 1.6f
                        : (a.kind == ANIMAL_DINO_TRICERATOPS)  ? 1.5f
                        : (a.kind == ANIMAL_DINO_STEGOSAURUS)  ? 1.3f
                        : (a.kind == ANIMAL_DINO_BRACHIOSAURUS)? 1.1f
                        : (a.kind == ANIMAL_DINO_PARASAUROLOPHUS)? 2.4f : 1.6f;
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
        if (n.kind == NPC_GIANT || n.kind == NPC_VALHEIM_TROLL) {
            float stopDist = (n.kind == NPC_VALHEIM_TROLL) ? 18.0f : 16.0f;
            float greetDist = (n.kind == NPC_VALHEIM_TROLL) ? 16.0f : 14.5f;
            if (d < stopDist && mode == MODE_PLAYING) {
                float targetYaw = m_atan2f(diff.x, diff.z);
                n.yaw = m_lerpAngle(n.yaw, targetYaw, dt * 3.0f);
                float prevWave = n.waveAmount;
                n.waveAmount = m_minf(1.0f, n.waveAmount + dt * 2.2f);
                n.wavePhase += dt * 4.5f;
                if (prevWave < 0.1f && d < greetDist && hud.npcBubbleTimer <= 0.2f) {
                    hud.npcBubbleIdx = i;
                    hud.npcBubbleTimer = 5.2f;
                    pushAudio(AUDIO_NPC_WAVE);
                }
            } else {
                n.waveAmount = m_maxf(0.0f, n.waveAmount - dt * 1.8f);
                float rad = m_maxf(6.0f, n.patrolRadius);
                n.patrolAngle += (n.moveSpeed / rad) * dt;
                float tx = n.home.x + m_cosf(n.patrolAngle) * rad;
                float tz = n.home.z + m_sinf(n.patrolAngle) * rad;
                float dx = tx - n.pos.x;
                float dz = tz - n.pos.z;
                float td = m_sqrtf(dx * dx + dz * dz);
                if (td > 0.1f) {
                    float baseAng = m_atan2f(dx, dz);
                    float step = m_minf(td, n.moveSpeed * dt);
                    bool moved = false;
                    const float tryOffs[7] = {0.0f, 0.45f, -0.45f, 0.90f, -0.90f, 1.35f, -1.35f};
                    for (int t = 0; t < 7; ++t) {
                        float ang = baseAng + tryOffs[t];
                        float nx = n.pos.x + m_sinf(ang) * step;
                        float nz = n.pos.z + m_cosf(ang) * step;
                        bool ok = false;
                        if (n.kind == NPC_GIANT) {
                            ok = isValidYetiSpot(nx, nz);
                        } else {
                            bool hw = false;
                            waterLevelAt(nx, nz, hw);
                            ok = !hw;
                        }
                        if (ok) {
                            n.pos.x = nx;
                            n.pos.z = nz;
                            n.pos.y = terrainHeight(nx, nz);
                            n.yaw = m_lerpAngle(n.yaw, ang, dt * 2.6f);
                            n.walkPhase += dt * 2.6f;
                            moved = true;
                            break;
                        }
                    }
                    if (!moved) {
                        // Gentle return step toward home anchor
                        float hx = n.home.x - n.pos.x, hz = n.home.z - n.pos.z;
                        float hd = m_sqrtf(hx * hx + hz * hz);
                        if (hd > 0.25f) {
                            float nx = n.pos.x + (hx / hd) * step;
                            float nz = n.pos.z + (hz / hd) * step;
                            bool ok = (n.kind == NPC_GIANT) ? isValidYetiSpot(nx, nz) : true;
                            if (n.kind != NPC_GIANT) {
                                bool hw = false; waterLevelAt(nx, nz, hw); ok = !hw;
                            }
                            if (ok) {
                                n.pos.x = nx; n.pos.z = nz; n.pos.y = terrainHeight(nx, nz);
                                n.yaw = m_lerpAngle(n.yaw, m_atan2f(hx, hz), dt * 2.6f);
                                n.walkPhase += dt * 2.6f;
                            }
                        }
                    }
                }
            }
            continue;
        }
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

    if (fishingPhase > 0) {
        hud.promptKind = 10;
        hud.promptTarget = fishingDockIdx;
        copyStr(hud.promptText, sizeof(hud.promptText), "Lägg tillbaka spöt");
        return;
    }

    // 0. Fishing dock rod nearby (non-collectible)
    if (mountedAnimalIdx < 0) {
        for (uint32_t i = 0; i < world.dockCount; ++i) {
            const FishingDock& d = world.docks[i];
            float dx = playerPos.x - d.rodPos.x;
            float dz = playerPos.z - d.rodPos.z;
            if (dx * dx + dz * dz < 3.0f * 3.0f) {
                hud.promptKind = 10;
                hud.promptTarget = static_cast<int32_t>(i);
                copyStr(hud.promptText, sizeof(hud.promptText), "Fiska med spöt (spöt stannar på bryggan)");
                return;
            }
        }
    }

    // 1. World pickup
    for (uint32_t i = 0; i < world.pickupCount; ++i) {
        if (world.pickups[i].collected) continue;
        if ((world.pickups[i].pos - playerPos).lenSq() < 3.6f * 3.6f) {
            hud.promptKind = 3;
            hud.promptTarget = static_cast<int32_t>(i);
            const char* tn = (world.pickups[i].tool == TOOL_SWORD) ? "Svärd"
                           : (world.pickups[i].tool == TOOL_AXE)   ? "Yxa"
                           : (world.pickups[i].tool == TOOL_GLIDER)? "Hängglidare"
                                                                   : "Mugg";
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

void GameState::initFish() {
    for (int i = 0; i < MAX_FISH; ++i) {
        FishJump& f = fish[i];
        f = {};
        f.cooldown = rng.range(2.5f + static_cast<float>(i) * 3.0f, 7.0f + static_cast<float>(i) * 4.5f);
    }
}

void GameState::updateFish(float dt) {
    Vec3 refPos = (mode == MODE_MAIN_MENU) ? renderer.camPos : playerPos;
    auto spawnSplash = [&](const Vec3& p, int count) {
        for (int k = 0; k < count; ++k) {
            renderer.spawnParticle(p + Vec3{rng.range(-0.22f, 0.22f), 0.12f, rng.range(-0.22f, 0.22f)},
                {rng.range(-1.6f, 1.6f), rng.range(2.2f, 4.4f), rng.range(-1.6f, 1.6f)},
                rng.range(0.18f, 0.34f), rng.range(0.45f, 0.85f), {0.84f, 0.96f, 1.0f}, 0.86f, 10.5f, 0.05f);
        }
    };

    for (int i = 0; i < MAX_FISH; ++i) {
        FishJump& f = fish[i];
        if (f.active) {
            if (!f.splashedOut) {
                f.splashedOut = true;
                spawnSplash(f.startPos + Vec3{0.0f, 0.18f, 0.0f}, 7);
            }
            f.timer += dt;
            if (f.timer >= f.duration) {
                Vec3 endPos = f.startPos + Vec3{m_sinf(f.yaw) * f.span, 0.18f, m_cosf(f.yaw) * f.span};
                spawnSplash(endPos, 8);
                f.active = false;
                f.cooldown = rng.range(9.0f, 22.0f);
            }
        } else {
            f.cooldown -= dt;
            if (f.cooldown <= 0.0f) {
                bool launched = false;
                for (int attempt = 0; attempt < 6; ++attempt) {
                    float cx = 0.0f, cz = 0.0f;
                    if (attempt < 4 || world.waterBodyCount == 0) {
                        float zMin = m_clampf(refPos.z - 55.0f, -240.0f, 220.0f);
                        float zMax = m_clampf(refPos.z + 55.0f, -240.0f, 220.0f);
                        if (zMax <= zMin + 4.0f) { zMin = -120.0f; zMax = 120.0f; }
                        cz = rng.range(zMin, zMax);
                        cx = riverCenterX(cz) + rng.range(-3.0f, 3.0f);
                    } else {
                        const WaterBody& wb = world.waterBodies[rng.rangeInt(0, static_cast<int>(world.waterBodyCount) - 1)];
                        cx = wb.pos.x + rng.range(-wb.rx * 0.55f, wb.rx * 0.55f);
                        cz = wb.pos.z + rng.range(-wb.rz * 0.55f, wb.rz * 0.55f);
                    }
                    bool hasW = false;
                    float wy = waterLevelAt(cx, cz, hasW);
                    float d2 = (cx - refPos.x) * (cx - refPos.x) + (cz - refPos.z) * (cz - refPos.z);
                    if (hasW && d2 < 95.0f * 95.0f) {
                        f.startPos = {cx, wy - 0.18f, cz};
                        f.yaw = rng.range(0.0f, TWO_PI);
                        f.duration = rng.range(0.88f, 1.15f);
                        f.peakH = rng.range(1.15f, 1.85f);
                        f.span = rng.range(2.2f, 3.4f);
                        f.timer = 0.0f;
                        f.active = true;
                        f.splashedOut = false;
                        launched = true;
                        break;
                    }
                }
                if (!launched) f.cooldown = 3.0f;
            }
        }
    }
}

namespace {
struct FishSpec {
    const char* name;
    const char* nameR1;
    const char* diffLabel;
    float size;
    float lenScale;
    float widScale;
    float swimSpd;
    float chaseSpd;
    float pull;
    float pullFreq;
    float tensRate;
    float reelSpd;
    Vec3 colorR0;
    Vec3 colorR1;
    ColorId bagColR0;
    ColorId bagColR1;
};

static const FishSpec kFishSpecs[6] = {
    {"Abborre",     "Abborre",     "Lätt",        0.68f, 0.92f, 1.10f, 0.72f, 1.95f, 0.45f, 2.6f, 0.42f, 2.65f, {0.62f, 0.98f, 0.48f}, {0.68f, 0.94f, 0.44f}, COL_GREEN,  COL_GREEN},
    {"Silversik",   "Silversik",   "Medel",       0.88f, 1.12f, 0.86f, 1.58f, 3.35f, 0.60f, 4.2f, 0.52f, 2.35f, {0.84f, 0.98f, 1.20f}, {0.92f, 0.98f, 1.18f}, COL_SILVER, COL_SILVER},
    {"Bäcköring",   "Bäcköring",   "Medel",       1.08f, 1.06f, 0.98f, 1.24f, 2.85f, 0.72f, 3.4f, 0.58f, 2.20f, {1.18f, 0.78f, 0.48f}, {1.22f, 0.72f, 0.40f}, COL_BROWN,  COL_BROWN},
    {"Fjällröding", "Fjällröding", "Svår",        1.32f, 1.10f, 1.04f, 1.36f, 3.05f, 0.86f, 3.9f, 0.68f, 2.05f, {1.34f, 0.40f, 0.32f}, {1.40f, 0.36f, 0.28f}, COL_RED,    COL_RED},
    {"Guldgädda",   "Guldgädda",   "Mycket svår", 1.68f, 1.34f, 0.86f, 0.96f, 2.55f, 1.00f, 2.9f, 0.76f, 1.90f, {1.40f, 1.12f, 0.30f}, {1.46f, 1.08f, 0.24f}, COL_GOLD,   COL_GOLD},
    {"Safirkarp",   "Glödfisk",    "Svår",        1.44f, 0.96f, 1.24f, 1.82f, 3.60f, 0.92f, 4.6f, 0.72f, 1.98f, {0.34f, 0.72f, 1.44f}, {1.22f, 0.46f, 1.40f}, COL_BLUE,   COL_PURPLE},
};
} // namespace

void GameState::initAmbientFish() {
    for (int i = 0; i < MAX_AMBIENT_FISH; ++i) {
        AmbientFish& f = ambientFish[i];
        f = {};
        float cx = 0.0f, cz = 0.0f, wy = 8.4f;
        uint8_t sp = static_cast<uint8_t>(i % 6);
        if (i < static_cast<int>(world.dockCount) * 4 && world.dockCount > 0) {
            int dIdx = i / 4;
            int slot = i % 4;
            const FishingDock& dk = world.docks[dIdx];
            Vec3 lat = {-dk.waterDir.z, 0.0f, dk.waterDir.x};
            float fwd = 7.4f + static_cast<float>(slot) * 1.95f;
            float side = (static_cast<float>(slot) - 1.5f) * 2.15f;
            cx = dk.pos.x + dk.waterDir.x * fwd + lat.x * side;
            cz = dk.pos.z + dk.waterDir.z * fwd + lat.z * side;
            sp = static_cast<uint8_t>((dIdx * 2 + slot) % 6);
        } else if (i % 3 == 0) {
            float a = static_cast<float>(i) * 1.1f;
            cx = -178.0f + m_cosf(a) * 9.5f;
            cz = -158.0f + m_sinf(a) * 9.0f;
            sp = static_cast<uint8_t>((i % 2 == 0) ? 3 : 4); // deep lagoon char & gold pike
        } else if (i % 3 == 1) {
            float a = static_cast<float>(i) * 1.3f;
            cx = -132.0f + m_cosf(a) * 10.0f;
            cz = 122.0f + m_sinf(a) * 9.0f;
            sp = static_cast<uint8_t>((i % 2 == 0) ? 0 : 5); // marsh perch & carp/emberfish
        } else {
            cz = -48.0f + static_cast<float>(i) * 7.5f;
            cx = riverCenterX(cz);
            sp = static_cast<uint8_t>((i % 2 == 0) ? 1 : 2); // river whitefish & trout
        }
        const FishSpec& spec = kFishSpecs[sp];
        bool hasW = false;
        wy = waterLevelAt(cx, cz, hasW);
        if (!hasW) wy = riverWaterHeight(cz);
        float bed = terrainHeight(cx, cz);
        float depth = m_clampf((wy - bed) * 0.45f, 0.40f, 1.25f);
        f.home = {cx, wy - depth, cz};
        f.pos = f.home;
        f.yaw = static_cast<float>(i) * 1.37f;
        f.speed = spec.swimSpd * rng.range(0.92f, 1.08f);
        f.depthOffset = depth;
        f.phase = static_cast<float>(i) * 0.9f;
        f.scale = spec.size * rng.range(0.92f, 1.10f);
        f.species = sp;
        f.hooked = false;
    }
}

void GameState::updateAmbientFish(float dt) {
    for (int i = 0; i < MAX_AMBIENT_FISH; ++i) {
        AmbientFish& f = ambientFish[i];
        const FishSpec& spec = kFishSpecs[f.species % 6];
        f.phase += dt * (f.hooked ? (14.0f + spec.pullFreq * 1.8f) : (3.0f + f.speed * 1.8f));
        if (f.hooked && fishingPhase == 4) {
            float dart = m_sinf(time * (7.0f + spec.pullFreq) + static_cast<float>(i)) * (0.35f + spec.pull * 0.18f);
            f.pos = jigPos + Vec3{dart, -0.22f, m_cosf(time * (5.5f + spec.pullFreq) + static_cast<float>(i)) * 0.28f};
            f.yaw = m_atan2f(jigPos.x - playerPos.x, jigPos.z - playerPos.z) + m_sinf(time * 11.0f) * 0.6f;
            continue;
        }
        f.hooked = false;
        // Chase jig when player is actively retrieving/jigging underwater!
        if (fishingPhase == 3) {
            float dxJ = jigPos.x - f.pos.x;
            float dzJ = jigPos.z - f.pos.z;
            float dj2 = dxJ * dxJ + dzJ * dzJ;
            if (dj2 < 9.5f * 9.5f) {
                float dj = m_sqrtf(m_maxf(dj2, 1e-4f));
                float chaseSpd = spec.chaseSpd;
                f.pos.x += (dxJ / dj) * chaseSpd * dt;
                f.pos.z += (dzJ / dj) * chaseSpd * dt;
                f.yaw = m_atan2f(dxJ, dzJ);
                bool hasW = false;
                float wy = waterLevelAt(f.pos.x, f.pos.z, hasW);
                if (hasW) {
                    float bed = terrainHeight(f.pos.x, f.pos.z);
                    f.pos.y = m_lerp(f.pos.y, m_clampf(wy - 0.55f, bed + 0.22f, wy - 0.22f), dt * 3.0f);
                }
                if (dj < 0.85f && fishingTimer <= 0.0f) {
                    fishingPhase = 4;
                    hookedFishIdx = i;
                    f.hooked = true;
                    fishingTension = 0.22f;
                    fishingTensionPeak = 0.22f;
                    fishingTimer = 0.0f;
                    pushAudio(AUDIO_FISH_BITE);
                    char msg[128] = "NAPP! ";
                    appendStr(msg, sizeof(msg), (world.realm == 1u) ? spec.nameR1 : spec.name);
                    appendStr(msg, sizeof(msg), " (");
                    appendStr(msg, sizeof(msg), spec.diffLabel);
                    appendStr(msg, sizeof(msg), ") — släpp när spänningen blir röd!");
                    showToast(msg, 3.4f);
                    for (int k = 0; k < 8; ++k) {
                        renderer.spawnParticle(jigPos + Vec3{rng.range(-0.2f, 0.2f), 0.1f, rng.range(-0.2f, 0.2f)},
                            {rng.range(-1.8f, 1.8f), rng.range(2.2f, 4.2f), rng.range(-1.8f, 1.8f)},
                            rng.range(0.16f, 0.30f), rng.range(0.35f, 0.72f), {0.88f, 0.96f, 1.0f}, 0.86f, 10.0f, 0.04f);
                    }
                }
                continue;
            }
        }
        // Calm figure-8 underwater cruise staying strictly inside water bounds
        float rx = 2.6f, rz = 1.9f;
        float tx = f.home.x + m_sinf(f.phase * 0.14f) * rx;
        float tz = f.home.z + m_sinf(f.phase * 0.28f) * rz;
        float dx = tx - f.pos.x, dz = tz - f.pos.z;
        float d = m_sqrtf(dx * dx + dz * dz);
        if (d > 0.05f) {
            bool hasW = false;
            float wy = waterLevelAt(tx, tz, hasW);
            if (hasW) {
                f.pos.x += (dx / d) * f.speed * dt;
                f.pos.z += (dz / d) * f.speed * dt;
                f.yaw = m_atan2f(dx, dz);
                float bed = terrainHeight(f.pos.x, f.pos.z);
                f.pos.y = m_clampf(wy - f.depthOffset, bed + 0.22f, wy - 0.25f);
            }
        }
    }
}

void GameState::updateFishing(float dt, const InputState& in) {
    if (fishingDockIdx < 0 || static_cast<uint32_t>(fishingDockIdx) >= world.dockCount) {
        fishingPhase = 0;
        return;
    }
    const FishingDock& dk = world.docks[fishingDockIdx];
    // Always keep angler cleanly perched at pier end facing open water!
    playerPos = {dk.pos.x + dk.waterDir.x * 5.2f, dk.pos.y + 0.52f, dk.pos.z + dk.waterDir.z * 5.2f};
    playerYaw = m_atan2f(dk.waterDir.x, dk.waterDir.z);
    bool reelHeld = (in.reel != 0);
    bool reelPrev = (fishingPrevReel > 0.5f);
    fishingPrevReel = reelHeld ? 1.0f : 0.0f;

    auto rodTipWorld = [&]() -> Vec3 {
        float s, c; m_sincosf(playerYaw, s, c);
        return playerPos + Vec3{s * 2.4f, 1.95f - rodBend * 0.72f, c * 2.4f};
    };

    if (fishingPhase == 1) {
        // Ready on pier — hold Left Click / RT to charge cast!
        rodBend = m_lerp(rodBend, 0.0f, dt * 6.0f);
        jigPos = rodTipWorld() + Vec3{0, -0.55f, 0};
        if (reelHeld && !reelPrev) {
            fishingPhase = 2;
            fishingCastPower = 0.08f;
            fishingTimer = 0.0f;
        }
    } else if (fishingPhase == 2) {
        // Charging cast power smoothly back and forth
        fishingTimer += dt;
        fishingCastPower = 0.15f + 0.85f * (0.5f + 0.5f * m_sinf(fishingTimer * 2.4f - HALF_PI));
        rodBend = m_lerp(rodBend, -0.25f * fishingCastPower, dt * 8.0f);
        jigPos = rodTipWorld() + Vec3{0, -0.35f, 0};
        if (!reelHeld) {
            // Launch jig out into deep water along dock direction!
            float castDist = 4.5f + fishingCastPower * 11.5f;
            float tx = dk.pos.x + dk.waterDir.x * (5.2f + castDist);
            float tz = dk.pos.z + dk.waterDir.z * (5.2f + castDist);
            bool hasW = false;
            float wy = waterLevelAt(tx, tz, hasW);
            if (!hasW) {
                castDist = 6.0f;
                tx = dk.pos.x + dk.waterDir.x * (5.2f + castDist);
                tz = dk.pos.z + dk.waterDir.z * (5.2f + castDist);
                wy = waterLevelAt(tx, tz, hasW);
                if (!hasW) wy = dk.pos.y - 0.08f;
            }
            jigStart = rodTipWorld();
            jigTarget = {tx, wy - 0.05f, tz};
            jigPos = jigTarget;
            fishingDist = castDist;
            fishingPhase = 3;
            fishingTimer = rng.range(1.6f, 3.2f);
            fishingReelClickTimer = 0.0f;
            rodBend = 0.18f;
            pushAudio(AUDIO_FISH_CAST);
            for (int k = 0; k < 6; ++k) {
                renderer.spawnParticle(jigTarget + Vec3{rng.range(-0.18f, 0.18f), 0.12f, rng.range(-0.18f, 0.18f)},
                    {rng.range(-1.4f, 1.4f), rng.range(1.8f, 3.6f), rng.range(-1.4f, 1.4f)},
                    rng.range(0.14f, 0.28f), rng.range(0.35f, 0.65f), {0.88f, 0.96f, 1.0f}, 0.85f, 10.0f, 0.04f);
            }
        }
    } else if (fishingPhase == 3) {
        // Retrieving jig through transparent water — fish chase & strike!
        fishingTimer -= dt;
        float bob = m_sinf(time * 3.8f) * 0.08f;
        if (reelHeld) {
            fishingDist -= 2.6f * dt;
            bob = m_sinf(time * 9.5f) * 0.14f;
            rodBend = m_lerp(rodBend, 0.34f, dt * 8.0f);
            fishingReelClickTimer -= dt;
            if (fishingReelClickTimer <= 0.0f) {
                fishingReelClickTimer = 0.24f;
                pushAudio(AUDIO_FISH_REEL);
            }
        } else {
            rodBend = m_lerp(rodBend, 0.10f, dt * 6.0f);
        }
        float wx = dk.pos.x + dk.waterDir.x * (5.2f + m_maxf(fishingDist, 1.2f));
        float wz = dk.pos.z + dk.waterDir.z * (5.2f + m_maxf(fishingDist, 1.2f));
        bool hasW = false;
        float wy = waterLevelAt(wx, wz, hasW);
        if (!hasW) wy = dk.pos.y - 0.08f;
        jigPos = {wx, wy - 0.10f + bob, wz};

        // Fallback strike if jig sits near fish & timer completes
        if (fishingTimer <= 0.0f && fishingDist > 2.4f) {
            int32_t best = 0;
            float bestD2 = 1e9f;
            for (int i = 0; i < MAX_AMBIENT_FISH; ++i) {
                float d2 = (ambientFish[i].pos - jigPos).lenSq();
                if (d2 < bestD2) { bestD2 = d2; best = i; }
            }
            if (bestD2 < 24.0f * 24.0f) {
                const FishSpec& spec = kFishSpecs[ambientFish[best].species % 6];
                fishingPhase = 4;
                hookedFishIdx = best;
                ambientFish[best].hooked = true;
                fishingTension = 0.24f;
                fishingTensionPeak = 0.24f;
                pushAudio(AUDIO_FISH_BITE);
                char msg[128] = "NAPP! ";
                appendStr(msg, sizeof(msg), (world.realm == 1u) ? spec.nameR1 : spec.name);
                appendStr(msg, sizeof(msg), " (");
                appendStr(msg, sizeof(msg), spec.diffLabel);
                appendStr(msg, sizeof(msg), ") — släpp när spänningen blir röd!");
                showToast(msg, 3.4f);
            } else {
                fishingTimer = 1.4f;
            }
        }
        if (fishingDist < 1.8f && fishingPhase == 3) {
            fishingPhase = 1;
            fishingDist = 0.0f;
            showToast("Jiggen är inne. Håll Vänsterklick/RT för nytt kast!", 2.4f);
        }
    } else if (fishingPhase == 4) {
        // Fight the hooked fish using species-specific pull strength, frequency & tension rate!
        const uint8_t sp = (hookedFishIdx >= 0 && hookedFishIdx < MAX_AMBIENT_FISH) ? (ambientFish[hookedFishIdx].species % 6) : 0;
        const FishSpec& spec = kFishSpecs[sp];
        float fishPull = spec.pull * (0.65f + 0.35f * (m_sinf(time * spec.pullFreq) * 0.5f + 0.5f));
        if (reelHeld) {
            fishingDist -= spec.reelSpd * dt;
            fishingTension += (spec.tensRate + fishPull * 0.16f) * dt;
            fishingReelClickTimer -= dt;
            if (fishingReelClickTimer <= 0.0f) {
                fishingReelClickTimer = 0.16f;
                pushAudio(AUDIO_FISH_REEL);
            }
        } else {
            fishingTension -= 0.78f * dt;
            fishingDist += 0.62f * dt * fishPull;
        }
        fishingTension = m_clampf(fishingTension, 0.0f, 1.0f);
        fishingTensionPeak = m_maxf(fishingTensionPeak, fishingTension);
        rodBend = m_lerp(rodBend, 0.35f + fishingTension * 0.85f, dt * 10.0f);

        float wx = dk.pos.x + dk.waterDir.x * (5.2f + m_maxf(fishingDist, 1.0f));
        float wz = dk.pos.z + dk.waterDir.z * (5.2f + m_maxf(fishingDist, 1.0f));
        float sideFight = m_sinf(time * (spec.pullFreq + 1.4f)) * (0.42f + fishingTension * 0.68f);
        Vec3 lat = {-dk.waterDir.z, 0.0f, dk.waterDir.x};
        bool hasW = false;
        float wy = waterLevelAt(wx, wz, hasW);
        if (!hasW) wy = dk.pos.y - 0.08f;
        jigPos = {wx + lat.x * sideFight, wy - 0.06f + m_sinf(time * 12.0f) * 0.12f, wz + lat.z * sideFight};

        if (fishingTension >= 1.0f) {
            if (hookedFishIdx >= 0 && hookedFishIdx < MAX_AMBIENT_FISH) ambientFish[hookedFishIdx].hooked = false;
            hookedFishIdx = -1;
            fishingPhase = 1;
            fishingTension = 0.0f;
            fishingDist = 0.0f;
            rodBend = 0.0f;
            showToast("Linan gick av! Släpp knappen ibland när fisken rycker.", 3.4f);
        } else if (fishingDist <= 1.65f) {
            ColorId fc = (world.realm == 1u) ? spec.bagColR1 : spec.bagColR0;
            addItem(ITEM_FISH, fc, 1u);
            if (hookedFishIdx >= 0 && hookedFishIdx < MAX_AMBIENT_FISH) ambientFish[hookedFishIdx].hooked = false;
            hookedFishIdx = -1;
            fishingPhase = 1;
            fishingTension = 0.0f;
            fishingDist = 0.0f;
            rodBend = 0.0f;
            pushAudio(AUDIO_FISH_CATCH);
            char msg[128] = "Fångade en ";
            appendStr(msg, sizeof(msg), (world.realm == 1u) ? spec.nameR1 : spec.name);
            appendStr(msg, sizeof(msg), "! (Lades i ryggsäcken)");
            showToast(msg, 3.6f);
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
    if (realmFadeTimer > 0.0f) realmFadeTimer = m_maxf(0.0f, realmFadeTimer - dt);
    if (realmCooldown > 0.0f) realmCooldown = m_maxf(0.0f, realmCooldown - dt);

    if (mode == MODE_MAIN_MENU) {
        menuOrbitAngle += dt * 0.065f;
        updateAnimals(dt);
        updateNpcs(dt);
        updateFish(dt);
        updateAmbientFish(dt);
        updateCape(dt);
        rebuildCapeMesh();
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
        updateFish(dt);
        updateAmbientFish(dt);
        updateCape(dt);
        rebuildCapeMesh();
        renderer.updateParticles(dt, world);
    } else {
        updatePlayer(dt, in);
        updateAnimals(dt);
        updateNpcs(dt);
        updateFish(dt);
        updateAmbientFish(dt);
        updateTreesAndChests(dt);
        updateDiscoveries(dt);
        updateContextPrompt();
        updateCape(dt);
        rebuildCapeMesh();
        renderer.updateParticles(dt, world);
    }

    // Update volcano proximity darkness & progressive Everest snowstorm (BOTH realms!)
    volcanoGlow = 0.0f;
    if (world.volcanoPos.y > 0.0f) {
        float dv = (playerPos - world.volcanoPos).lenXZ();
        volcanoGlow = (1.0f - m_smoothstep(42.0f, 145.0f, dv)) * (1.0f - caveFactor * 0.85f);
    }
    snowStorm = 0.0f;
    if (world.everestSummit.y > 0.0f) {
        float dxE = playerPos.x - twinPeakEverestCenterX();
        float dzE = playerPos.z - 4.0f;
        float distEvXZ = m_sqrtf(dxE * dxE + dzE * dzE);
        float evProx = 1.0f - m_smoothstep(38.0f, 108.0f, distEvXZ);
        float evAlt = m_smoothstep(40.0f, 102.0f, playerPos.y);
        snowStorm = evProx * evAlt * (1.0f - caveFactor);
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
    hud.hasGlider = hasGlider ? 1u : 0u;
    hud.gliding = gliding ? 1u : 0u;
    hud.currentRealm = activeRealm;
    hud.inCave = (caveFactor > 0.35f) ? 1u : 0u;
    hud.fishingPhase = fishingPhase;
    hud.fishingTension = fishingTension;
    hud.fishingDist = fishingDist;
    hud.fishingCastPower = fishingCastPower;
    hud.snowStorm = snowStorm;
    hud.volcanoGlow = volcanoGlow;

    prevInput = in;
}

static Vec3 pushOutCapsule(const Vec3& p, const Vec3& a, const Vec3& b, float r) {
    Vec3 ab = b - a;
    float ab2 = dot(ab, ab);
    float t = (ab2 > 1e-6f) ? m_clampf(dot(p - a, ab) / ab2, 0.0f, 1.0f) : 0.0f;
    Vec3 c = a + ab * t;
    Vec3 d = p - c;
    float d2 = dot(d, d);
    if (d2 < r * r) {
        if (d2 > 1e-8f) {
            float len = m_sqrtf(d2);
            return c + d * (r / len);
        }
        return c + Vec3{0.0f, 0.0f, -r};
    }
    return p;
}

void GameState::computeKnightTransforms(Mat4& outRoot, Mat4& outTorso, Mat4& outHead,
    Mat4& outLArm, Mat4& outLFore, Mat4& outRArm, Mat4& outRFore,
    Mat4& outLThigh, Mat4& outLShin, Mat4& outRThigh, Mat4& outRShin) {
    float rawWake = (mode == MODE_WAKEUP) ? m_clampf(wakeTimer / wakeDuration, 0.0f, 1.0f) : 1.0f;
    bool isMounted = (mountedAnimalIdx >= 0);
    Vec3 kBase = playerPos;
    float seatY = 0.0f;
    if (isMounted) {
        AnimalKind mk = world.animals[mountedAnimalIdx].kind;
        seatY = (mk == ANIMAL_HORSE) ? 1.12f
              : (mk == ANIMAL_BEAR)  ? 1.18f
              : (mk == ANIMAL_DINO_TRICERATOPS)  ? 1.65f
              : (mk == ANIMAL_DINO_STEGOSAURUS)  ? 1.75f
              : (mk == ANIMAL_DINO_PARASAUROLOPHUS)? 1.55f : 0.62f;
        float mBob = world.animals[mountedAnimalIdx].moving ? m_fabsf(m_sinf(world.animals[mountedAnimalIdx].animPhase)) * 0.08f : m_sinf(time * 2.1f) * 0.02f;
        kBase.y += seatY + mBob;
    }

    float hSpeed = m_sqrtf(playerVel.x * playerVel.x + playerVel.z * playerVel.z);
    float moveAmt = m_clampf(hSpeed / 7.0f, 0.0f, 1.0f);
    bool isSprinting = (hud.movementSpeed > (isMounted ? 165u : 105u));
    bool isBucking = (isMounted && !world.animals[mountedAnimalIdx].tamed);
    bool airborne = (!grounded && !isMounted);

    float breath = m_sinf(time * 2.2f) * 0.022f;
    float walkBob = (grounded && !isMounted) ? m_fabsf(m_sinf(walkPhase)) * 0.085f * moveAmt : 0.0f;
    float sneakDrop = !isMounted ? sneakAmount * 0.24f : 0.0f;
    float buckLift = isBucking ? m_fabsf(m_sinf(buckPhase)) * 0.24f : 0.0f;
    float squashY = 1.0f - m_sinf(landSquash * PI) * 0.12f;
    float squashXZ = 1.0f + m_sinf(landSquash * PI) * 0.06f;
    float fwdLean = !isMounted
        ? (gliding ? 0.22f : (moveAmt * (isSprinting ? 0.18f : 0.08f) + sneakAmount * 0.30f))
        : (isBucking ? -0.18f + m_sinf(buckPhase) * 0.16f : moveAmt * 0.12f);
    float torsoTwist = gliding ? (turnLean * 0.45f) : (m_sinf(walkPhase) * 0.09f * moveAmt);
    float headIdleYaw = (1.0f - moveAmt) * m_sinf(time * 0.85f) * 0.14f;

    if (actionAnimTimer > 0.0f && (actionKind == 1 || actionKind == 2)) {
        float p = 1.0f - (actionAnimTimer / 0.4f);
        torsoTwist += m_sinf(p * TWO_PI) * 0.34f;
    }

    float pelvisDrop = sneakDrop;
    float torsoLean = fwdLean;
    float headPitch = 0.0f;
    float lThighX = 0.0f, rThighX = 0.0f, lShinX = 0.0f, rShinX = 0.0f;
    float lArmX = 0.0f, rArmX = 0.0f, lForeX = -0.22f, rForeX = -0.22f;
    float lArmZ = 0.0f, rArmZ = 0.0f;
    float legXOff = 0.14f;
    float lLegZRoll = 0.0f, rLegZRoll = 0.0f;

    if (mode == MODE_WAKEUP) {
        // Natural 3-stage knee-bending rise: supine -> sit up (0..0.38) -> deep crouch (0.38..0.72) -> stand tall (0.72..1.0)
        float t1 = m_smoothstep(0.0f, 0.38f, rawWake);
        float t2 = m_smoothstep(0.38f, 0.72f, rawWake);
        float t3 = m_smoothstep(0.72f, 1.0f, rawWake);

        pelvisDrop = m_lerp(m_lerp(m_lerp(0.50f, 0.46f, t1), 0.30f, t2), 0.0f, t3);
        torsoLean  = m_lerp(m_lerp(m_lerp(-1.28f, -0.06f, t1), 0.50f, t2), 0.0f, t3);
        lThighX = m_lerp(m_lerp(m_lerp(-0.95f, -1.18f, t1), -1.08f, t2), 0.0f, t3);
        rThighX = m_lerp(m_lerp(m_lerp(-0.62f, -0.92f, t1), -0.98f, t2), 0.0f, t3);
        lShinX  = m_lerp(m_lerp(m_lerp( 0.85f,  1.15f, t1),  1.38f, t2), 0.0f, t3);
        rShinX  = m_lerp(m_lerp(m_lerp( 0.65f,  0.98f, t1),  1.26f, t2), 0.0f, t3);
        lArmX   = m_lerp(m_lerp(m_lerp( 0.28f, -0.45f, t1), -0.78f, t2), 0.0f, t3);
        rArmX   = m_lerp(m_lerp(m_lerp( 0.22f, -0.38f, t1), -0.72f, t2), 0.0f, t3);
        lForeX  = m_lerp(m_lerp(-0.35f, -0.58f, t2), -0.22f, t3);
        rForeX  = m_lerp(m_lerp(-0.32f, -0.55f, t2), -0.22f, t3);
        headIdleYaw += m_sinf(t3 * PI) * 0.44f;
        outRoot = Mat4::translate(kBase + Vec3{0.0f, breath * 0.4f, 0.0f}) * Mat4::rotateY(playerYaw) * Mat4::scale(squashXZ, squashY, squashXZ);
    } else {
        if (isMounted) {
            float mLean = turnLean * 0.72f;
            outRoot = Mat4::translate(kBase + Vec3{0.0f, walkBob + breath * 0.5f + buckLift, 0.0f})
                    * Mat4::rotateY(playerYaw)
                    * Mat4::translate(-seatY * m_sinf(mLean), seatY * (m_cosf(mLean) - 1.0f), 0.0f)
                    * Mat4::rotateZ(turnLean * 1.05f)
                    * Mat4::scale(squashXZ, squashY, squashXZ);
        } else {
            outRoot = Mat4::translate(kBase + Vec3{0.0f, walkBob + breath * 0.5f + buckLift, 0.0f})
                    * Mat4::rotateY(playerYaw)
                    * Mat4::rotateZ(turnLean)
                    * Mat4::scale(squashXZ, squashY, squashXZ);
        }

        if (isMounted) {
            legXOff = 0.34f; // Wide natural saddle straddle for bulkier horses!
            lLegZRoll = -0.34f;
            rLegZRoll =  0.34f;
            lThighX = -0.82f;
            rThighX = -0.82f;
            lShinX  =  0.98f;
            rShinX  =  0.98f;
            lArmX = -0.52f; lForeX = -0.48f;
            rArmX = (patAnimTimer > 0.0f) ? (-1.25f + m_sinf(patAnimTimer * 28.0f) * 0.18f) : -0.42f;
            rForeX = (patAnimTimer > 0.0f) ? -0.35f : -0.44f;
        } else if (swimming) {
            float swMove = m_clampf(hSpeed / 4.2f, 0.0f, 1.0f);
            torsoLean = m_lerp(0.32f, 1.18f, swMove);
            headPitch = -torsoLean * 0.72f;
            pelvisDrop = m_lerp(0.14f, 0.08f, swMove);
            headIdleYaw = 0.0f;
            float stroke = m_sinf(swimPhase);
            float kick = m_sinf(swimPhase * 2.1f);
            if (swMove > 0.12f) {
                // Smooth forward breaststroke/crawl arms + flutter kick
                lArmX = -1.65f + stroke * 0.75f;
                rArmX = -1.65f - stroke * 0.75f;
                lArmZ = -0.55f - m_cosf(swimPhase) * 0.38f;
                rArmZ =  0.55f + m_cosf(swimPhase) * 0.38f;
                lForeX = -0.35f - m_maxf(0.0f, -stroke) * 0.45f;
                rForeX = -0.35f - m_maxf(0.0f,  stroke) * 0.45f;
                lThighX = 0.85f + kick * 0.28f;
                rThighX = 0.85f - kick * 0.28f;
                lShinX  = 0.38f + m_maxf(0.0f, -kick) * 0.32f;
                rShinX  = 0.38f + m_maxf(0.0f,  kick) * 0.32f;
            } else {
                // Treading water gently
                float tr = m_sinf(swimPhase * 0.8f);
                lArmX = -0.68f + tr * 0.20f;
                rArmX = -0.68f - tr * 0.20f;
                lArmZ = -0.58f - m_cosf(swimPhase * 0.8f) * 0.22f;
                rArmZ =  0.58f + m_cosf(swimPhase * 0.8f) * 0.22f;
                lForeX = -0.52f; rForeX = -0.52f;
                lThighX = -0.35f + tr * 0.25f;
                rThighX = -0.35f - tr * 0.25f;
                lShinX  = 0.65f; rShinX = 0.65f;
            }
        } else if (fishingPhase > 0) {
            // Angler stands facing straight out over open water holding rod forward with both hands
            headIdleYaw = 0.0f;
            torsoLean = 0.12f - rodBend * 0.14f;
            lArmX = -0.92f - rodBend * 0.12f;
            lArmZ = 0.22f;
            lForeX = -0.44f;
            rArmX = -0.98f - rodBend * 0.22f;
            rArmZ = -0.20f;
            rForeX = -0.48f;
            lThighX = -0.06f; rThighX = 0.06f;
            lShinX = 0.08f;   rShinX = 0.04f;
        } else if (gliding) {
            lArmX = -2.45f; rArmX = -2.45f;
            lArmZ = -0.42f; rArmZ =  0.42f;
            lForeX = -0.28f; rForeX = -0.28f;
            lThighX = 0.24f; rThighX = 0.34f;
            lShinX  = 0.42f; rShinX  = 0.54f;
        } else if (airborne) {
            lArmX = -0.58f; rArmX = -0.58f;
            lArmZ = -0.28f; rArmZ =  0.28f;
            lForeX = -0.55f; rForeX = -0.55f;
            lThighX = -0.44f; lShinX = 0.62f;
            rThighX =  0.24f; rShinX = 0.28f;
        } else {
            float swing = m_sinf(walkPhase) * 0.54f * moveAmt;
            float sneakKnee = sneakAmount * 0.58f;
            lThighX =  swing - sneakKnee;
            rThighX = -swing - sneakKnee * 0.85f;
            lShinX = m_maxf(0.06f * moveAmt,  m_sinf(walkPhase - 0.85f) * 0.58f * moveAmt) + sneakAmount * 0.86f;
            rShinX = m_maxf(0.06f * moveAmt, -m_sinf(walkPhase - 0.85f) * 0.58f * moveAmt) + sneakAmount * 0.78f;

            float armSwing = -m_sinf(walkPhase) * 0.48f * moveAmt;
            lArmX = -armSwing - sneakAmount * 0.25f;
            rArmX =  armSwing - sneakAmount * 0.25f;
            lForeX = -0.22f - moveAmt * 0.42f - m_maxf(0.0f, -lArmX) * 0.36f;
            rForeX = -0.22f - moveAmt * 0.42f - m_maxf(0.0f, -rArmX) * 0.36f;

            bool brushingGrass = (grounded && equippedTool == TOOL_NONE && actionAnimTimer <= 0.0f &&
                                  moveAmt > 0.15f && isGrassAllowed(playerPos.x, playerPos.z) &&
                                  getCutFactor(world, playerPos.x, playerPos.z) < 0.5f);
            if (brushingGrass) {
                rArmZ = 0.52f + m_sinf(walkPhase * 0.5f) * 0.06f;
                rArmX = -0.34f;
                rForeX = -0.26f;
            }
        }

        if (actionAnimTimer > 0.0f && !gliding && !swimming && fishingPhase == 0) {
            float p = 1.0f - (actionAnimTimer / 0.4f);
            if (actionKind == 1 || actionKind == 2) {
                float swingCurve = (p < 0.25f) ? m_lerp(-0.35f, -2.0f, p / 0.25f) : m_lerp(-2.0f, 0.95f, m_smoothstep(0.25f, 0.82f, p));
                rArmX = swingCurve;
                rForeX = -0.30f;
            } else if (actionKind == 5) {
                rArmX = -1.65f; rForeX = -0.75f;
            } else if (actionKind == 4) {
                rArmX = -0.90f; rForeX = -0.45f;
            }
        }
    }

    // Pivot pelvis cleanly at y=0.68 so standing boots rest right at y=0.00!
    Mat4 hipBase = outRoot * Mat4::translate(0.0f, 0.68f - pelvisDrop, 0.0f);
    outTorso = hipBase * Mat4::rotateX(torsoLean) * Mat4::rotateY(torsoTwist) * Mat4::translate(0.0f, -0.68f, 0.0f) * Mat4::scale(1.0f, 1.0f + breath * 0.8f, 1.0f);
    outHead  = outTorso * Mat4::translate(0.0f, 1.38f + breath * 0.4f, 0.0f) * Mat4::rotateY(headIdleYaw) * Mat4::rotateX(headPitch);

    outLArm  = outTorso * Mat4::translate(-0.34f, 1.26f, 0.0f) * Mat4::rotateZ(lArmZ) * Mat4::rotateX(lArmX);
    outLFore = outLArm  * Mat4::translate( 0.00f, -0.24f, 0.0f) * Mat4::rotateX(lForeX);
    outRArm  = outTorso * Mat4::translate( 0.34f, 1.26f, 0.0f) * Mat4::rotateZ(rArmZ) * Mat4::rotateX(rArmX);
    outRFore = outRArm  * Mat4::translate( 0.00f, -0.24f, 0.0f) * Mat4::rotateX(rForeX);

    outLThigh = hipBase * Mat4::translate(-legXOff, 0.0f, 0.0f) * Mat4::rotateZ(lLegZRoll) * Mat4::rotateX(lThighX);
    outLShin  = outLThigh * Mat4::translate(0.0f, -0.32f, 0.0f) * Mat4::rotateX(lShinX);
    outRThigh = hipBase * Mat4::translate( legXOff, 0.0f, 0.0f) * Mat4::rotateZ(rLegZRoll) * Mat4::rotateX(rThighX);
    outRShin  = outRThigh * Mat4::translate(0.0f, -0.32f, 0.0f) * Mat4::rotateX(rShinX);

    // Cache world-space skeleton landmarks for tight Verlet cape collision
    kPelvisW     = outTorso.transformPoint({0.0f, 0.56f, 0.0f});
    kChestW      = outTorso.transformPoint({0.0f, 1.26f, 0.0f});
    kHeadW       = outHead.transformPoint({0.0f, 0.20f, 0.0f});
    kTorsoRightW = normalize(outTorso.transformDir({1.0f, 0.0f, 0.0f}));
    kTorsoUpW    = normalize(outTorso.transformDir({0.0f, 1.0f, 0.0f}));
    kTorsoFwdW   = normalize(outTorso.transformDir({0.0f, 0.0f, 1.0f}));
    for (int c = 0; c < CAPE_COLS; ++c) {
        float u = static_cast<float>(c) / (CAPE_COLS - 1);
        float lx = (u - 0.5f) * 2.0f * 0.28f;
        kPinAnchorW[c] = outTorso.transformPoint({lx, 1.30f, -0.21f});
    }
    kHipL  = outLThigh.transformPoint({0, 0, 0});
    kKneeL = outLShin.transformPoint({0, 0, 0});
    kFootL = outLShin.transformPoint({0, -0.30f, 0.03f});
    kHipR  = outRThigh.transformPoint({0, 0, 0});
    kKneeR = outRShin.transformPoint({0, 0, 0});
    kFootR = outRShin.transformPoint({0, -0.30f, 0.03f});
}

void GameState::resetCape() {
    Mat4 r, t, h, la, lf, ra, rf, lt, ls, rt, rs;
    computeKnightTransforms(r, t, h, la, lf, ra, rf, lt, ls, rt, rs);
    for (int row = 0; row < CAPE_ROWS; ++row) {
        float tv = static_cast<float>(row) / (CAPE_ROWS - 1);
        for (int col = 0; col < CAPE_COLS; ++col) {
            float u = static_cast<float>(col) / (CAPE_COLS - 1);
            float lx = (u - 0.5f) * 2.0f * m_lerp(0.28f, 0.45f, tv);
            float ly = m_lerp(1.30f, 0.30f, tv);
            float lz = -0.21f - tv * 0.28f;
            Vec3 wp = t.transformPoint({lx, ly, lz});
            float gy = terrainHeight(wp.x, wp.z) + 0.08f;
            if (wp.y < gy) wp.y = gy;
            int idx = row * CAPE_COLS + col;
            capePos[idx] = wp;
            capePrev[idx] = wp;
        }
    }
    capeReady = true;
}

void GameState::updateCape(float dt) {
    Mat4 r, t, h, la, lf, ra, rf, lt, ls, rt, rs;
    computeKnightTransforms(r, t, h, la, lf, ra, rf, lt, ls, rt, rs);
    if (!capeReady || (kPinAnchorW[CAPE_COLS / 2] - capePos[CAPE_COLS / 2]).lenSq() > 9.0f) {
        resetCape();
        return;
    }

    float dt2 = dt * dt;
    bool isMounted = (mountedAnimalIdx >= 0);
    Vec3 mountA{}, mountB{};
    float mountR = 0.0f;
    if (isMounted) {
        const Animal& a = world.animals[mountedAnimalIdx];
        Vec3 fwd{m_sinf(a.yaw), 0.0f, m_cosf(a.yaw)};
        float mH = (a.kind == ANIMAL_HORSE) ? 1.04f
                 : (a.kind == ANIMAL_BEAR)  ? 1.06f
                 : (a.kind == ANIMAL_DINO_TRICERATOPS)  ? 1.55f
                 : (a.kind == ANIMAL_DINO_STEGOSAURUS)  ? 1.65f
                 : (a.kind == ANIMAL_DINO_PARASAUROLOPHUS)? 1.45f : 0.60f;
        mountR = (a.kind == ANIMAL_HORSE) ? 0.45f
               : (a.kind == ANIMAL_BEAR)  ? 0.54f
               : (a.kind == ANIMAL_DINO_TRICERATOPS)  ? 0.72f
               : (a.kind == ANIMAL_DINO_STEGOSAURUS)  ? 0.68f
               : (a.kind == ANIMAL_DINO_PARASAUROLOPHUS)? 0.52f : 0.28f;
        mountA = a.pos - fwd * 0.60f + Vec3{0.0f, mH, 0.0f};
        mountB = a.pos + fwd * 0.52f + Vec3{0.0f, mH + 0.08f, 0.0f};
    }

    // Wind + movement wake forces pushing the cape gracefully behind the knight
    Vec3 baseWind{m_cosf(time * 0.9f) * 1.4f - 1.2f, 0.35f, m_sinf(time * 0.7f) * 1.2f};
    Vec3 wakeWind = (playerVel * -1.45f) + kTorsoFwdW * (gliding ? -7.2f : -1.8f);

    for (int col = 0; col < CAPE_COLS; ++col) {
        capePos[col] = kPinAnchorW[col];
        capePrev[col] = kPinAnchorW[col];
    }

    for (int row = 1; row < CAPE_ROWS; ++row) {
        float tv = static_cast<float>(row) / (CAPE_ROWS - 1);
        for (int col = 0; col < CAPE_COLS; ++col) {
            int idx = row * CAPE_COLS + col;
            Vec3 p = capePos[idx];
            Vec3 vel = (p - capePrev[idx]) * 0.90f;
            float v2 = vel.lenSq();
            if (v2 > 0.13f * 0.13f) vel *= (0.13f / m_sqrtf(v2));
            float flutter = m_sinf(time * 6.8f + row * 0.95f + col * 0.75f) * (0.9f + tv * 2.2f);
            Vec3 acc = Vec3{0.0f, -13.5f, 0.0f} + (baseWind + wakeWind) * (0.55f + tv * 0.95f) - kTorsoFwdW * m_fabsf(flutter) * 0.65f;
            capePrev[idx] = p;
            capePos[idx] = p + vel + acc * dt2;
        }
    }

    auto solveLink = [&](int i0, int i1, float rest) {
        Vec3 d = capePos[i1] - capePos[i0];
        float len = d.len();
        if (len < 1e-5f) return;
        float diff = (len - rest) / len;
        bool p0 = (i0 < CAPE_COLS);
        bool p1 = (i1 < CAPE_COLS);
        if (p0 && !p1) capePos[i1] -= d * diff;
        else if (!p0 && p1) capePos[i0] += d * diff;
        else if (!p0 && !p1) {
            capePos[i0] += d * (diff * 0.5f);
            capePos[i1] -= d * (diff * 0.5f);
        }
    };

    const float restV = 1.00f / (CAPE_ROWS - 1);
    const float spineMaxH = 0.80f;
    const bool uprightBackPlane = (kTorsoUpW.y > 0.35f);

    for (int iter = 0; iter < 5; ++iter) {
        for (int col = 0; col < CAPE_COLS; ++col) capePos[col] = kPinAnchorW[col];

        for (int row = 0; row < CAPE_ROWS; ++row) {
            float tv = static_cast<float>(row) / (CAPE_ROWS - 1);
            float restH = (2.0f * m_lerp(0.28f, 0.45f, tv)) / (CAPE_COLS - 1);
            for (int col = 0; col < CAPE_COLS; ++col) {
                int idx = row * CAPE_COLS + col;
                if (col + 1 < CAPE_COLS) solveLink(idx, idx + 1, restH);
                if (row + 1 < CAPE_ROWS) solveLink(idx, idx + CAPE_COLS, restV);
                if (col + 1 < CAPE_COLS && row + 1 < CAPE_ROWS) {
                    float restD = m_sqrtf(restH * restH + restV * restV);
                    solveLink(idx, idx + CAPE_COLS + 1, restD);
                    solveLink(idx + 1, idx + CAPE_COLS, restD);
                }
                if (col + 2 < CAPE_COLS) solveLink(idx, idx + 2, restH * 2.0f);
                if (row + 2 < CAPE_ROWS) solveLink(idx, idx + CAPE_COLS * 2, restV * 2.0f);
            }
        }

        // Strict body, limb, mount, terrain, and back-plane collision so cape never clips through knight!
        for (int idx = CAPE_COLS; idx < CAPE_NODES; ++idx) {
            int col = idx % CAPE_COLS;
            Vec3 p = capePos[idx];
            p = pushOutCapsule(p, kPelvisW, kChestW, 0.30f);
            p = pushOutCapsule(p, kHeadW, kHeadW, 0.25f);
            p = pushOutCapsule(p, kHipL, kKneeL, 0.145f);
            p = pushOutCapsule(p, kKneeL, kFootL, 0.135f);
            p = pushOutCapsule(p, kHipR, kKneeR, 0.145f);
            p = pushOutCapsule(p, kKneeR, kFootR, 0.135f);
            if (isMounted) p = pushOutCapsule(p, mountA, mountB, mountR);

            float gy = terrainHeight(p.x, p.z) + 0.08f;
            if (swimming) {
                bool hasWc = false;
                float wc = waterLevelAt(p.x, p.z, hasWc);
                if (hasWc) gy = m_maxf(gy, wc - 0.14f);
            }
            if (p.y < gy) p.y = gy;
            if (!gliding && playerVel.y > -4.0f) {
                float maxY = kPinAnchorW[col].y + 0.04f;
                if (p.y > maxY) p.y = maxY;
            }

            if (uprightBackPlane) {
                Vec3 rel = p - kPelvisW;
                float sh = m_clampf(dot(rel, kTorsoUpW), -0.25f, spineMaxH);
                Vec3 spine = kPelvisW + kTorsoUpW * sh;
                float dFwd = dot(p - spine, kTorsoFwdW);
                float minBack = (idx < CAPE_COLS * 2) ? -0.225f : -0.265f;
                if (dFwd > minBack) {
                    p -= kTorsoFwdW * (dFwd - minBack);
                }
            } else {
                // While lying nearly flat on back at start of wake-up, keep cape spread over meadow underneath
                float gy2 = terrainHeight(p.x, p.z) + 0.06f;
                if (p.y < gy2) p.y = gy2;
            }
            capePos[idx] = p;
        }
    }
}

void GameState::rebuildCapeMesh() {
    MeshData& cm = meshes.meshes[MESH_KNIGHT_CAPE];
    if (!cm.verts || cm.vertCount < static_cast<uint32_t>(CAPE_NODES * 2)) return;

    Vec3 norms[CAPE_NODES]{};
    Vec3 minB{1e9f, 1e9f, 1e9f}, maxB{-1e9f, -1e9f, -1e9f};

    for (int row = 0; row < CAPE_ROWS; ++row) {
        for (int col = 0; col < CAPE_COLS; ++col) {
            int idx = row * CAPE_COLS + col;
            Vec3 pL = capePos[row * CAPE_COLS + (col > 0 ? col - 1 : col)];
            Vec3 pR = capePos[row * CAPE_COLS + (col + 1 < CAPE_COLS ? col + 1 : col)];
            Vec3 pU = capePos[(row > 0 ? row - 1 : row) * CAPE_COLS + col];
            Vec3 pD = capePos[(row + 1 < CAPE_ROWS ? row + 1 : row) * CAPE_COLS + col];
            Vec3 n = cross(pR - pL, pD - pU);
            float l = n.len();
            norms[idx] = (l > 1e-5f) ? (n * (1.0f / l)) : (kTorsoFwdW * -1.0f);

            const Vec3& p = capePos[idx];
            if (p.x < minB.x) minB.x = p.x; if (p.y < minB.y) minB.y = p.y; if (p.z < minB.z) minB.z = p.z;
            if (p.x > maxB.x) maxB.x = p.x; if (p.y > maxB.y) maxB.y = p.y; if (p.z > maxB.z) maxB.z = p.z;
        }
    }

    constexpr float halfThick = 0.015f;
    for (int row = 0; row < CAPE_ROWS; ++row) {
        for (int col = 0; col < CAPE_COLS; ++col) {
            int i = row * CAPE_COLS + col;
            Vec3 eOut{0, 0, 0};
            if (row == 0)             eOut += (capePos[i] - capePos[i + CAPE_COLS]);
            if (row == CAPE_ROWS - 1) eOut += (capePos[i] - capePos[i - CAPE_COLS]);
            if (col == 0)             eOut += (capePos[i] - capePos[i + 1]);
            if (col == CAPE_COLS - 1) eOut += (capePos[i] - capePos[i - 1]);
            Vec3 oN = norms[i];
            Vec3 iN = norms[i] * -1.0f;
            float eLen = eOut.len();
            if (eLen > 1e-5f) {
                Vec3 ed = eOut * (0.42f / eLen);
                oN = normalize(oN + ed);
                iN = normalize(iN + ed);
            }

            Vec3 oP = capePos[i] + norms[i] * halfThick;
            Vec3 iP = capePos[i] - norms[i] * halfThick;
            Vertex& vo = cm.verts[i];
            vo.px = oP.x; vo.py = oP.y; vo.pz = oP.z;
            vo.nx = oN.x; vo.ny = oN.y; vo.nz = oN.z;

            Vertex& vi = cm.verts[CAPE_NODES + i];
            vi.px = iP.x; vi.py = iP.y; vi.pz = iP.z;
            vi.nx = iN.x; vi.ny = iN.y; vi.nz = iN.z;
        }
    }
    cm.boundCenter = (minB + maxB) * 0.5f;
    cm.boundRadius = m_maxf(0.8f, (maxB - minB).len() * 0.5f + 0.1f);
}

void GameState::submitWorldVisuals() {
    bool isRealm1 = (world.realm == 1u);

    // Buildings
    for (uint32_t i = 0; i < world.buildingCount; ++i) {
        const Building& b = world.buildings[i];
        uint16_t mid = MESH_COTTAGE;
        Vec3 tint{1, 1, 1};
        float bSeed = 0.0f;
        switch (b.kind) {
            case BLD_COTTAGE:       mid = MESH_COTTAGE; tint = (b.variant == 2) ? Vec3{0.96f, 0.88f, 0.78f} : Vec3{1,1,1}; bSeed = m_fract(static_cast<float>(i) * 0.371f + static_cast<float>(b.variant) * 0.29f); break;
            case BLD_MILL_CABIN:    mid = MESH_MILL_CABIN; bSeed = m_fract(static_cast<float>(i) * 0.371f + static_cast<float>(b.variant) * 0.29f); break;
            case BLD_WELL:          mid = MESH_WELL; break;
            case BLD_BRIDGE_WOOD:   mid = MESH_BRIDGE_WOOD; break;
            case BLD_BRIDGE_STONE:  mid = MESH_BRIDGE_STONE; break;
            case BLD_RUIN_PILLAR:   mid = MESH_RUIN_PILLAR; tint = isRealm1 ? Vec3{1.10f, 0.86f, 0.72f} : Vec3{1,1,1}; break;
            case BLD_RUIN_ARCH:     mid = MESH_RUIN_ARCH;   tint = isRealm1 ? Vec3{1.10f, 0.86f, 0.72f} : Vec3{1,1,1}; break;
            case BLD_MINE_ENTRANCE: mid = MESH_MINE_ENTRANCE; break;
            case BLD_STONE_ARCH:    mid = MESH_STONE_ARCH;  tint = isRealm1 ? Vec3{1.10f, 0.86f, 0.72f} : Vec3{1,1,1}; break;
            case BLD_LANTERN_POST:  mid = MESH_LANTERN_POST; break;
            case BLD_CHOPPING_BLOCK:mid = MESH_CHOPPING_BLOCK; break;
            case BLD_SHRINECAIRN:   mid = MESH_SHRINE_CAIRN; tint = isRealm1 ? Vec3{1.10f, 0.86f, 0.72f} : Vec3{1,1,1}; break;
            case BLD_FENCE:         mid = MESH_FENCE; break;
            case BLD_ANCIENT_TOWER: continue; // Replaced by translucent rising updrafts!
            case BLD_ANCIENT_RELIC: mid = MESH_ANCIENT_RELIC; tint = isRealm1 ? Vec3{1.10f, 0.86f, 0.72f} : Vec3{1,1,1}; break;
            case BLD_BUSH:
                mid = MESH_BUSH;
                if (isRealm1) {
                    float bnd = realm1ColorBand(b.pos.x, b.pos.z);
                    Vec3 gCol = (bnd < 0.5f)
                        ? lerp({1.22f, 0.94f, 0.28f}, {1.16f, 0.38f, 0.22f}, bnd * 2.0f)
                        : lerp({1.16f, 0.38f, 0.22f}, {0.68f, 0.14f, 0.24f}, (bnd - 0.5f) * 2.0f);
                    tint = (b.variant == 1) ? gCol * 1.08f : gCol * 0.94f;
                } else {
                    tint = (b.variant == 1) ? Vec3{0.82f, 0.95f, 0.80f} : Vec3{1,1,1};
                }
                break;
            case BLD_CAVE_TUNNEL:   mid = MESH_CAVE_TUNNEL; break;
            case BLD_TROLL_COTTAGE: mid = MESH_TROLL_COTTAGE; bSeed = m_fract(static_cast<float>(i) * 0.371f + static_cast<float>(b.variant) * 0.29f); break;
            case BLD_GLACIER_SPIRE: mid = MESH_GLACIER_SPIRE; break;
            case BLD_FISHING_DOCK:  mid = MESH_FISHING_DOCK; break;
            case BLD_VIKING_MENHIR: mid = MESH_VIKING_MENHIR; tint = isRealm1 ? Vec3{1.10f, 0.86f, 0.72f} : Vec3{1,1,1}; break;
            case BLD_FOREST_COTTAGE_A:
                mid = MESH_FOREST_COTTAGE_A;
                tint = (b.variant == 1) ? Vec3{1.06f, 0.96f, 0.86f} : (b.variant == 2 ? Vec3{0.90f, 0.96f, 0.92f} : Vec3{1,1,1});
                bSeed = m_fract(static_cast<float>(i) * 0.371f + static_cast<float>(b.variant) * 0.29f);
                break;
            case BLD_FOREST_COTTAGE_B:
                mid = MESH_FOREST_COTTAGE_B;
                tint = (b.variant == 1) ? Vec3{1.05f, 0.97f, 0.88f} : (b.variant == 2 ? Vec3{0.88f, 0.94f, 0.92f} : Vec3{1,1,1});
                bSeed = m_fract(static_cast<float>(i) * 0.371f + static_cast<float>(b.variant) * 0.29f);
                break;
        }
        renderer.submitInstance(mid, trs(b.pos, b.yaw, b.scale), tint, bSeed);
    }

    // Resting non-collectible fishing rods perched on each dock (hidden on active dock while player holds it)
    for (uint32_t d = 0; d < world.dockCount; ++d) {
        if (fishingPhase > 0 && static_cast<int32_t>(d) == fishingDockIdx) continue;
        const FishingDock& dk = world.docks[d];
        float rYaw = m_atan2f(dk.waterDir.x, dk.waterDir.z);
        Mat4 rm = Mat4::translate(dk.rodPos + Vec3{0.0f, 0.42f, 0.0f}) * Mat4::rotateY(rYaw + 0.35f) * Mat4::rotateX(0.32f);
        renderer.submitInstance(MESH_FISHING_ROD, rm);
    }

    // Craggy Random Rocks (5 archetypes + pitch/roll variation!)
    for (uint32_t i = 0; i < world.rockCount; ++i) {
        const Rock& r = world.rocks[i];
        if ((r.pos - renderer.camPos).lenSq() > 480.0f * 480.0f) continue;
        static constexpr uint16_t kRockMeshes[5] = {MESH_ROCK_0, MESH_ROCK_1, MESH_ROCK_2, MESH_ROCK_3, MESH_ROCK_4};
        Mat4 rm = Mat4::translate(r.pos) * Mat4::rotateY(r.yaw) * Mat4::rotateX(r.pitch) * Mat4::rotateZ(r.roll) * Mat4::scale(r.sx, r.sy, r.sz);
        Vec3 rTint = isRealm1 ? Vec3{1.14f, 0.78f, 0.62f} : Vec3{1, 1, 1};
        renderer.submitInstance(kRockMeshes[r.variant % 5], rm, rTint);
    }

    // Trees & Stumps
    for (uint32_t i = 0; i < world.treeCount; ++i) {
        const Tree& t = world.trees[i];
        if ((t.pos - renderer.camPos).lenSq() > 460.0f * 460.0f) continue;
        if (t.state == 2) {
            renderer.submitInstance(MESH_STUMP, trs(t.pos, t.yaw, t.scale));
        } else {
            uint16_t mid = MESH_TREE_OAK;
            if (t.kind == TREE_PINE) mid = MESH_TREE_PINE;
            else if (t.kind == TREE_HERO_OAK) mid = MESH_TREE_HERO_OAK;
            else if (t.kind == TREE_BIRCH) mid = MESH_TREE_BIRCH;
            else if (t.kind == TREE_ANCIENT_PINE) mid = MESH_TREE_ANCIENT_PINE;
            Mat4 m = Mat4::translate(t.pos) * Mat4::rotateY(t.yaw);
            if (t.state == 1) {
                m = m * Mat4::rotateZ(t.fallAngle);
                renderer.submitInstance(MESH_STUMP, trs(t.pos, t.yaw, t.scale));
            } else if (t.shakeTimer > 0.0f) {
                m = m * Mat4::rotateZ(m_sinf(t.shakeTimer * 48.0f) * 0.07f * t.shakeTimer);
            }
            m = m * Mat4::scale(t.scale);
            Vec3 treeTint{1, 1, 1};
            if (isRealm1) {
                float bnd = realm1ColorBand(t.pos.x, t.pos.z);
                Vec3 bandCol = (bnd < 0.5f)
                    ? lerp({1.26f, 0.96f, 0.26f}, {1.18f, 0.36f, 0.20f}, bnd * 2.0f)
                    : lerp({1.18f, 0.36f, 0.20f}, {0.64f, 0.12f, 0.24f}, (bnd - 0.5f) * 2.0f);
                float vMod = ((i & 3u) == 0u) ? 1.07f : ((i & 3u) == 1u) ? 0.94f : ((i & 3u) == 2u) ? 1.02f : 0.88f;
                treeTint = bandCol * vMod;
            }
            renderer.submitInstance(mid, m, treeTint);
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

    // Glowing World Tool Pickups (Sword, Axe, Mug, Hang Glider)
    for (uint32_t i = 0; i < world.pickupCount; ++i) {
        const WorldPickup& p = world.pickups[i];
        if (p.collected) continue;
        uint16_t mid = (p.tool == TOOL_SWORD) ? MESH_TOOL_SWORD
                     : (p.tool == TOOL_AXE)   ? MESH_TOOL_AXE
                     : (p.tool == TOOL_GLIDER)? MESH_GLIDER
                                              : MESH_TOOL_MUG_EMPTY;
        float bob = m_sinf(time * 2.8f + i) * 0.14f;
        float sc = (p.tool == TOOL_GLIDER) ? 0.85f : 1.25f;
        Mat4 m = Mat4::translate(p.pos + Vec3{0, (p.tool == TOOL_GLIDER ? 1.15f : 0.65f) + bob, 0})
               * Mat4::rotateY(time * 0.85f + p.yaw)
               * Mat4::rotateZ((p.tool == TOOL_MUG || p.tool == TOOL_GLIDER) ? 0.0f : 0.35f)
               * Mat4::scale(sc);
        renderer.submitInstance(mid, m, {1.05f, 1.02f, 0.96f}, p.tool == TOOL_GLIDER ? 1.25f : 0.95f);
    }

    // Articulated Third-Person Knight + Dynamic Verlet Cloth Cape (NO backpack!)
    {
        Mat4 kRoot, kTorso, kHead, kLArm, kLFore, kRArm, kRFore, kLThigh, kLShin, kRThigh, kRShin;
        computeKnightTransforms(kRoot, kTorso, kHead, kLArm, kLFore, kRArm, kRFore, kLThigh, kLShin, kRThigh, kRShin);
        renderer.submitInstance(MESH_KNIGHT_TORSO, kTorso);
        renderer.submitInstance(MESH_KNIGHT_HEAD, kHead);
        renderer.submitInstance(MESH_KNIGHT_ARM, kLArm);
        renderer.submitInstance(MESH_KNIGHT_FOREARM, kLFore);
        renderer.submitInstance(MESH_KNIGHT_ARM, kRArm);
        renderer.submitInstance(MESH_KNIGHT_FOREARM, kRFore);
        renderer.submitInstance(MESH_KNIGHT_LEG, kLThigh);
        renderer.submitInstance(MESH_KNIGHT_SHIN, kLShin);
        renderer.submitInstance(MESH_KNIGHT_LEG, kRThigh);
        renderer.submitInstance(MESH_KNIGHT_SHIN, kRShin);
        renderer.submitInstance(MESH_KNIGHT_CAPE, Mat4::identity());

        if (fishingPhase > 0) {
            float sY, cY; m_sincosf(playerYaw, sY, cY);
            Vec3 grip = playerPos + Vec3{sY * 0.42f + cY * 0.22f, 1.32f, cY * 0.42f - sY * 0.22f};
            Mat4 rodM = Mat4::translate(grip) * Mat4::rotateY(playerYaw) * Mat4::rotateX(-0.32f + rodBend * 0.38f);
            renderer.submitInstance(MESH_FISHING_ROD, rodM);
            Vec3 tip = rodM.transformPoint({0.0f, 0.36f, 2.86f});
            Vec3 lDiff = jigPos - tip;
            float lLen = lDiff.len();
            if (lLen > 0.05f) {
                float lYaw = m_atan2f(lDiff.x, lDiff.z);
                float hDist = m_sqrtf(lDiff.x * lDiff.x + lDiff.z * lDiff.z);
                float lPitch = -m_atan2f(lDiff.y, hDist);
                Mat4 lineM = Mat4::translate(tip) * Mat4::rotateY(lYaw) * Mat4::rotateX(lPitch) * Mat4::scale(1.0f, 1.0f, lLen);
                renderer.submitInstance(MESH_FISHING_LINE, lineM, {1, 1, 1}, 0.0f, false);
            }
            renderer.submitInstance(MESH_FISHING_JIG, Mat4::translate(jigPos) * Mat4::scale(1.25f), {1, 1, 1}, 0.35f, false);
        } else if (gliding) {
            Mat4 gm = kTorso * Mat4::translate(0.0f, 1.98f, -0.05f) * Mat4::rotateX(-0.08f) * Mat4::rotateZ(turnLean * 0.25f);
            renderer.submitInstance(MESH_GLIDER, gm);
        } else if (equippedTool != TOOL_NONE) {
            Mat4 hand = kRFore * Mat4::translate(0.0f, -0.22f, 0.06f) * Mat4::rotateX(equippedTool == TOOL_MUG ? 0.0f : HALF_PI);
            if (equippedTool == TOOL_SWORD) renderer.submitInstance(MESH_TOOL_SWORD, hand);
            else if (equippedTool == TOOL_AXE) renderer.submitInstance(MESH_TOOL_AXE, hand);
            else if (equippedTool == TOOL_MUG) renderer.submitInstance(mugFilled ? MESH_TOOL_MUG_WATER : MESH_TOOL_MUG_EMPTY, hand);
        }
    }

    // Swaying submerged seabed seaweed visible through crystal-clear refracted water!
    for (uint32_t s = 0; s < world.seaweedCount; ++s) {
        const Seaweed& sw = world.seaweeds[s];
        if ((sw.pos - renderer.camPos).lenSq() > 120.0f * 120.0f) continue;
        Vec3 swTint = isRealm1 ? Vec3{1.10f, 0.92f, 0.56f} : Vec3{0.82f, 1.12f, 0.88f};
        renderer.submitInstance(MESH_SEAWEED, trs(sw.pos, sw.yaw, sw.scale), swTint, 0.0f, false);
    }

    // Lush riverside ferns and smooth mossy river boulders along banks, coves, marsh & lagoon
    for (uint32_t p = 0; p < world.shorePropCount; ++p) {
        const ShoreProp& sp = world.shoreProps[p];
        float maxD = (sp.kind == 0) ? 115.0f : 140.0f;
        if ((sp.pos - renderer.camPos).lenSq() > maxD * maxD) continue;
        if (sp.kind == 0) {
            Vec3 fernTint = isRealm1 ? Vec3{1.10f, 0.86f, 0.50f} : Vec3{0.88f, 1.06f, 0.82f};
            renderer.submitInstance(MESH_SHORE_FERN, trs(sp.pos, sp.yaw, sp.scale), fernTint, 0.0f, false);
        } else {
            Vec3 rockTint = isRealm1 ? Vec3{1.06f, 0.90f, 0.78f} : Vec3{0.94f, 0.98f, 0.96f};
            renderer.submitInstance(MESH_RIVER_PEBBLE, trs(sp.pos, sp.yaw, sp.scale), rockTint, 0.0f, true);
        }
    }

    // Underwater cruising ambient fish (6 species varying in size, proportions, speed & color!)
    for (int i = 0; i < MAX_AMBIENT_FISH; ++i) {
        const AmbientFish& f = ambientFish[i];
        if ((f.pos - renderer.camPos).lenSq() > 110.0f * 110.0f) continue;
        const FishSpec& spec = kFishSpecs[f.species % 6];
        float wag = m_sinf(f.phase * (2.2f + f.speed * 0.6f)) * (f.hooked ? 0.34f : 0.14f);
        Vec3 fTint = isRealm1 ? spec.colorR1 : spec.colorR0;
        Mat4 fm = Mat4::translate(f.pos) * Mat4::rotateY(f.yaw + wag) * Mat4::scale(f.scale * spec.widScale, f.scale, f.scale * spec.lenScale);
        renderer.submitInstance(MESH_FISH, fm, fTint, f.hooked ? 0.25f : 0.0f, false);
    }

    // Wildlife (BotW Horses, Realistic Wolves/Bears/Frogs/Butterflies & Jurassic Park Dinosaurs)
    for (uint32_t i = 0; i < world.animalCount; ++i) {
        const Animal& a = world.animals[i];
        bool isDino = (a.kind >= ANIMAL_DINO_TRICERATOPS && a.kind <= ANIMAL_DINO_PARASAUROLOPHUS);
        float maxD = isDino ? 380.0f : 210.0f;
        if ((a.pos - renderer.camPos).lenSq() > maxD * maxD) continue;

        bool bucking = (a.mounted && !a.tamed);
        float mLean = a.mounted ? (turnLean * 0.72f) : 0.0f;
        float aBreath = 1.0f + m_sinf(time * 2.0f + static_cast<float>(i) * 1.7f) * 0.02f;
        float p = a.animPhase;
        Mat4 root = Mat4::translate(a.pos) * Mat4::rotateY(a.yaw);
        if (a.kind == ANIMAL_HORSE) {
            float fi = static_cast<float>(i);
            float fl = bucking ? (-0.75f + m_sinf(buckPhase) * 0.45f) : (a.moving ? m_sinf(p) * 0.58f : 0.0f);
            float fr = bucking ? (-0.65f - m_sinf(buckPhase) * 0.45f) : (a.moving ? m_sinf(p + 0.55f) * 0.58f : 0.0f);
            float hl = bucking ? ( 0.35f + m_sinf(buckPhase) * 0.25f) : (a.moving ? m_sinf(p + PI) * 0.55f : 0.0f);
            float hr = bucking ? ( 0.35f - m_sinf(buckPhase) * 0.25f) : (a.moving ? m_sinf(p + PI + 0.55f) * 0.55f : 0.0f);
            float bob = bucking ? m_fabsf(m_sinf(buckPhase)) * 0.26f : (a.moving ? m_fabsf(m_sinf(p)) * 0.10f : m_sinf(time * 2.0f + fi) * 0.015f);
            float pitch = bucking ? (-0.32f + m_sinf(buckPhase) * 0.28f) : (a.moving ? m_sinf(p) * 0.06f : 0.0f);
            uint8_t coat = a.variant & 7;
            uint16_t bodyMesh = (coat == 0 || coat == 1 || coat == 6) ? MESH_HORSE_BODY_PINTO : MESH_HORSE_BODY;
            Vec3 t = horseTint(a.variant);
            Mat4 bodyM = root * Mat4::translate(0, bob, 0) * Mat4::rotateX(pitch) * Mat4::rotateZ(mLean) * Mat4::scale(1.0f, aBreath, 1.0f);
            renderer.submitInstance(bodyMesh, bodyM, t);

            float headYaw = 0.0f;
            float headPitch = 0.0f;
            if (bucking) {
                headPitch = -0.28f + m_sinf(buckPhase * 1.2f) * 0.26f;
                headYaw = m_cosf(buckPhase) * 0.22f;
            } else if (a.moving) {
                headPitch = m_sinf(p - 0.6f) * 0.14f;
                headYaw = a.mounted ? (-turnLean * 0.9f) : 0.0f;
            } else if (!a.mounted) {
                headYaw = m_sinf(time * 0.7f + fi * 1.9f) * 0.24f;
                float grazeWave = m_smoothstep(0.55f, 0.92f, m_sinf(time * 0.35f + fi * 2.3f) * 0.5f + 0.5f);
                headPitch = grazeWave * (0.48f + m_sinf(time * 5.0f + fi) * 0.04f);
            }
            renderer.submitInstance(MESH_HORSE_HEAD, bodyM * Mat4::translate(0.0f, 2.02f, 0.96f) * Mat4::rotateY(headYaw) * Mat4::rotateX(headPitch), t);

            // Sturdy widened shoulder/hip spacing for bulkier BotW horse proportions
            const float frontX[2] = {-0.28f, 0.28f};
            const float frontAng[2] = {fl, fr};
            for (int k = 0; k < 2; ++k) {
                float upperF = frontAng[k];
                float kneeBend = bucking ? 1.05f : (a.moving ? m_maxf(0.0f, -upperF) * 1.15f + 0.06f : 0.0f);
                Mat4 upperM = bodyM * Mat4::translate(frontX[k], 1.08f, 0.49f) * Mat4::rotateX(upperF);
                renderer.submitInstance(MESH_HORSE_LEG, upperM, t);
                renderer.submitInstance(MESH_HORSE_FRONT_LOWER, upperM * Mat4::translate(0.0f, -0.52f, 0.02f) * Mat4::rotateX(kneeBend), t);
            }

            const float hindX[2] = {-0.29f, 0.29f};
            const float hindAng[2] = {hl, hr};
            for (int k = 0; k < 2; ++k) {
                float upperH = hindAng[k];
                float hockBend = a.moving ? (-m_maxf(0.0f, -upperH) * 0.55f) : 0.0f;
                Mat4 upperM = bodyM * Mat4::translate(hindX[k], 1.08f, -0.57f) * Mat4::rotateX(upperH);
                renderer.submitInstance(MESH_HORSE_HIND_UPPER, upperM, t);
                renderer.submitInstance(MESH_HORSE_HIND_LOWER, upperM * Mat4::translate(0.0f, -0.56f, -0.14f) * Mat4::rotateX(hockBend), t);
            }
        } else if (a.kind == ANIMAL_WOLF) {
            bool loping = (a.moving && a.speed > 5.5f);
            float fl = bucking ? (-0.65f + m_sinf(buckPhase) * 0.35f) : (a.moving ? m_sinf(p) * (loping ? 0.65f : 0.56f) : 0.0f);
            float fr = bucking ? (-0.55f - m_sinf(buckPhase) * 0.35f) : (a.moving ? (loping ? m_sinf(p + 0.50f) * 0.65f : m_sinf(p + PI) * 0.56f) : 0.0f);
            float hl = bucking ? 0.30f : (a.moving ? (loping ? m_sinf(p + PI) * 0.62f : m_sinf(p + PI) * 0.56f) : 0.0f);
            float hr = bucking ? 0.30f : (a.moving ? (loping ? m_sinf(p + PI + 0.50f) * 0.62f : m_sinf(p) * 0.56f) : 0.0f);
            float bob = bucking ? m_fabsf(m_sinf(buckPhase)) * 0.22f : (a.moving ? m_fabsf(m_sinf(p)) * (loping ? 0.09f : 0.055f) : m_sinf(time * 2.4f + i) * 0.012f);
            float pitch = bucking ? (-0.28f + m_sinf(buckPhase) * 0.24f) : (a.moving ? (loping ? m_sinf(p) * 0.07f : 0.03f) : 0.0f);
            Vec3 t = wolfTint(a.variant);
            Mat4 bodyM = root * Mat4::translate(0, bob, 0) * Mat4::rotateX(pitch) * Mat4::rotateZ(mLean) * Mat4::scale(1.0f, aBreath, 1.0f);
            renderer.submitInstance(MESH_WOLF_BODY, bodyM, t);
            float tailWag = m_sinf(time * (a.tamed ? 6.5f : 2.6f) + static_cast<float>(i) * 1.4f) * (a.tamed ? 0.36f : 0.16f);
            renderer.submitInstance(MESH_WOLF_TAIL, bodyM * Mat4::translate(0.0f, 0.87f, -0.58f) * Mat4::rotateY(tailWag) * Mat4::rotateX(a.moving ? 0.20f : 0.0f), t);
            float headYaw = a.mounted ? (-turnLean * 0.8f) : (a.moving ? 0.0f : m_sinf(time * 0.8f + static_cast<float>(i) * 1.7f) * 0.18f);
            float headPitch = bucking ? (-0.20f + m_sinf(buckPhase) * 0.20f) : (a.moving ? 0.12f : m_sinf(time * 1.1f + static_cast<float>(i)) * 0.08f);
            renderer.submitInstance(MESH_WOLF_HEAD, bodyM * Mat4::translate(0.0f, 1.00f, 0.68f) * Mat4::rotateY(headYaw) * Mat4::rotateX(headPitch), t);
            auto emitWolfLeg = [&](float lx, float lz, float swing, float kneeSign) {
                Mat4 uM = bodyM * Mat4::translate(lx, 0.66f, lz) * Mat4::rotateX(swing);
                float bend = a.moving ? m_maxf(0.0f, -swing * kneeSign) * 0.72f : 0.06f;
                renderer.submitInstance(MESH_WOLF_LEG, uM, t);
                renderer.submitInstance(MESH_WOLF_LOWER_LEG, uM * Mat4::translate(0.0f, -0.32f, -0.01f) * Mat4::rotateX(kneeSign * bend), t);
            };
            emitWolfLeg(-0.18f,  0.42f, fl,  1.0f);
            emitWolfLeg( 0.18f,  0.42f, fr,  1.0f);
            emitWolfLeg(-0.18f, -0.42f, hl, -1.0f);
            emitWolfLeg( 0.18f, -0.42f, hr, -1.0f);
        } else if (a.kind == ANIMAL_BEAR) {
            // Real bears lumber in a heavy ambling pace (same-side legs together) with rolling shoulder/hip sway!
            bool canter = (a.moving && a.speed > 6.0f);
            float fl = bucking ? (-0.55f + m_sinf(buckPhase) * 0.30f) : (a.moving ? m_sinf(p) * (canter ? 0.52f : 0.42f) : 0.0f);
            float hl = bucking ? 0.25f : (a.moving ? (canter ? m_sinf(p + PI) * 0.50f : m_sinf(p + 0.15f) * 0.42f) : 0.0f);
            float fr = bucking ? (-0.45f - m_sinf(buckPhase) * 0.30f) : (a.moving ? (canter ? m_sinf(p + 0.45f) * 0.52f : m_sinf(p + PI) * 0.42f) : 0.0f);
            float hr = bucking ? 0.25f : (a.moving ? (canter ? m_sinf(p + PI + 0.45f) * 0.50f : m_sinf(p + PI + 0.15f) * 0.42f) : 0.0f);
            float bob = bucking ? m_fabsf(m_sinf(buckPhase)) * 0.20f : (a.moving ? m_fabsf(m_sinf(p)) * (canter ? 0.10f : 0.065f) : m_sinf(time * 1.6f + i) * 0.018f);
            float pitch = bucking ? (-0.26f + m_sinf(buckPhase) * 0.22f) : (a.moving ? m_sinf(p) * 0.045f : 0.0f);
            float rollSway = a.moving ? m_sinf(p) * (canter ? 0.055f : 0.095f) : 0.0f;
            Vec3 t = bearTint(a.variant);
            Mat4 bodyM = root * Mat4::translate(0, bob, 0) * Mat4::rotateX(pitch) * Mat4::rotateZ(mLean + rollSway) * Mat4::scale(1.0f, aBreath, 1.0f);
            renderer.submitInstance(MESH_BEAR_BODY, bodyM, t);
            float headYaw = a.mounted ? (-turnLean * 0.7f) : (a.moving ? (-m_sinf(p) * 0.08f) : m_sinf(time * 0.65f + static_cast<float>(i) * 1.3f) * 0.22f);
            float headPitch = bucking ? (-0.22f + m_sinf(buckPhase) * 0.18f) : (a.moving ? 0.10f : m_sinf(time * 0.9f + static_cast<float>(i)) * 0.06f);
            renderer.submitInstance(MESH_BEAR_HEAD, bodyM * Mat4::translate(0.0f, 1.30f, 0.90f) * Mat4::rotateY(headYaw) * Mat4::rotateX(headPitch), t);
            auto emitBearLeg = [&](float lx, float lz, float swing, float kneeSign) {
                Mat4 uM = bodyM * Mat4::translate(lx, 0.78f, lz) * Mat4::rotateX(swing);
                float bend = a.moving ? m_maxf(0.0f, -swing * kneeSign) * 0.55f : 0.04f;
                renderer.submitInstance(MESH_BEAR_LEG, uM, t);
                renderer.submitInstance(MESH_BEAR_LOWER_LEG, uM * Mat4::translate(0.0f, -0.40f, 0.0f) * Mat4::rotateX(kneeSign * bend), t);
            };
            emitBearLeg(-0.42f,  0.56f, fl,  1.0f);
            emitBearLeg( 0.42f,  0.56f, fr,  1.0f);
            emitBearLeg(-0.42f, -0.56f, hl, -1.0f);
            emitBearLeg( 0.42f, -0.56f, hr, -1.0f);
        } else if (a.kind == ANIMAL_FROG) {
            Vec3 ft = (a.variant == 0) ? Vec3{1,1,1} : (a.variant == 1 ? Vec3{0.82f, 1.15f, 0.72f} : Vec3{1.15f, 1.05f, 0.65f});
            Mat4 fM = root;
            float kick = m_clampf(a.hopHeight * 2.2f, 0.0f, 1.0f);
            if (a.hopHeight >= 0.01f) {
                float leapPitch = -m_cosf(a.animPhase) * 0.58f;
                fM = fM * Mat4::rotateX(leapPitch) * Mat4::scale(0.90f, 0.88f, 1.24f);
            } else {
                float throat = 1.0f + m_sinf(time * 7.0f + static_cast<float>(i)) * 0.05f;
                float crouch = (a.stateTimer < 0.25f) ? 0.78f : 1.0f;
                float crouchXZ = (a.stateTimer < 0.25f) ? 1.12f : 1.0f;
                fM = fM * Mat4::scale(crouchXZ * throat, crouch, crouchXZ);
            }
            renderer.submitInstance(MESH_FROG, fM, ft, 0.0f, false);
            // Articulated kicking hind legs extend backward during frog leaps (positive determinant — no backface culling!)
            Mat4 legR = fM * Mat4::translate( 0.17f, 0.14f, -0.06f) * Mat4::rotateY( 0.28f) * Mat4::rotateX(kick * 1.15f) * Mat4::scale(1.0f, 1.0f, 1.0f + kick * 0.35f);
            Mat4 legL = fM * Mat4::translate(-0.17f, 0.14f, -0.06f) * Mat4::rotateY(-0.28f) * Mat4::rotateX(kick * 1.15f) * Mat4::scale(1.0f, 1.0f, 1.0f + kick * 0.35f);
            renderer.submitInstance(MESH_FROG_LEG, legR, ft, 0.0f, false);
            renderer.submitInstance(MESH_FROG_LEG, legL, ft, 0.0f, false);
        } else if (a.kind == ANIMAL_BUTTERFLY) {
            bool fluttering = (a.moving != 0);
            float flap = fluttering ? (0.15f + m_sinf(a.animPhase) * 0.95f) : 0.52f;
            float bank = fluttering ? (m_sinf(a.animPhase * 0.5f) * 0.08f) : (m_sinf(time * 2.4f + static_cast<float>(i)) * 0.16f);
            Mat4 bRoot = root * Mat4::rotateZ(bank);
            Vec3 bt = butterflyTint(a.variant);
            renderer.submitInstance(MESH_BUTTERFLY_BODY, bRoot, {1,1,1}, 0.0f, false);
            renderer.submitInstance(MESH_BUTTERFLY_WING_L, bRoot * Mat4::rotateZ( flap), bt, 0.25f, false);
            renderer.submitInstance(MESH_BUTTERFLY_WING_R, bRoot * Mat4::rotateZ(-flap), bt, 0.25f, false);
        } else if (a.kind == ANIMAL_DINO_TRICERATOPS) {
            float fi = static_cast<float>(i);
            float fl = a.moving ? m_sinf(p) * 0.34f : 0.0f;
            float fr = a.moving ? m_sinf(p + PI) * 0.34f : 0.0f;
            float hl = a.moving ? m_sinf(p + PI) * 0.32f : 0.0f;
            float hr = a.moving ? m_sinf(p) * 0.32f : 0.0f;
            float bob = a.moving ? m_fabsf(m_sinf(p)) * 0.07f : m_sinf(time * 1.4f + fi) * 0.015f;
            Vec3 dtint = (a.variant == 0) ? Vec3{0.96f, 0.90f, 0.80f}
                       : (a.variant == 1) ? Vec3{1.06f, 0.86f, 0.72f}
                                          : Vec3{0.84f, 0.94f, 0.80f};
            Mat4 bM = root * Mat4::translate(0, bob, 0) * Mat4::rotateZ(mLean) * Mat4::scale(1.0f, aBreath, 1.0f);
            renderer.submitInstance(MESH_DINO_TRIC_BODY, bM, dtint);
            float hYaw = a.mounted ? (-turnLean * 0.6f) : m_sinf(time * 0.75f + fi) * 0.16f;
            float hPitch = m_sinf(time * 1.1f + fi * 1.3f) * 0.07f;
            renderer.submitInstance(MESH_DINO_TRIC_HEAD, bM * Mat4::translate(0.0f, 1.24f, 1.88f) * Mat4::rotateY(hYaw) * Mat4::rotateX(hPitch), dtint);
            renderer.submitInstance(MESH_DINO_LEG, bM * Mat4::translate(-0.62f, 1.08f,  0.85f) * Mat4::rotateX(fl), dtint);
            renderer.submitInstance(MESH_DINO_LEG, bM * Mat4::translate( 0.62f, 1.08f,  0.85f) * Mat4::rotateX(fr), dtint);
            renderer.submitInstance(MESH_DINO_LEG, bM * Mat4::translate(-0.64f, 1.08f, -0.82f) * Mat4::rotateX(hl), dtint);
            renderer.submitInstance(MESH_DINO_LEG, bM * Mat4::translate( 0.64f, 1.08f, -0.82f) * Mat4::rotateX(hr), dtint);
        } else if (a.kind == ANIMAL_DINO_STEGOSAURUS) {
            float fi = static_cast<float>(i);
            float fl = a.moving ? m_sinf(p) * 0.30f : 0.0f;
            float fr = a.moving ? m_sinf(p + PI) * 0.30f : 0.0f;
            float hl = a.moving ? m_sinf(p + PI) * 0.30f : 0.0f;
            float hr = a.moving ? m_sinf(p) * 0.30f : 0.0f;
            float bob = a.moving ? m_fabsf(m_sinf(p)) * 0.06f : m_sinf(time * 1.3f + fi) * 0.015f;
            Vec3 dtint = (a.variant == 0) ? Vec3{0.92f, 0.96f, 0.78f}
                       : (a.variant == 1) ? Vec3{1.05f, 0.88f, 0.68f}
                                          : Vec3{0.82f, 0.88f, 0.76f};
            Mat4 bM = root * Mat4::translate(0, bob, 0) * Mat4::rotateZ(mLean) * Mat4::scale(1.0f, aBreath, 1.0f);
            renderer.submitInstance(MESH_DINO_STEGO_BODY, bM, dtint);
            renderer.submitInstance(MESH_DINO_LEG, bM * Mat4::translate(-0.50f, 0.94f,  0.86f) * Mat4::rotateX(fl) * Mat4::scale(0.88f, 0.84f, 0.88f), dtint);
            renderer.submitInstance(MESH_DINO_LEG, bM * Mat4::translate( 0.50f, 0.94f,  0.86f) * Mat4::rotateX(fr) * Mat4::scale(0.88f, 0.84f, 0.88f), dtint);
            renderer.submitInstance(MESH_DINO_LEG, bM * Mat4::translate(-0.56f, 1.18f, -0.68f) * Mat4::rotateX(hl) * Mat4::scale(1.00f, 1.08f, 1.00f), dtint);
            renderer.submitInstance(MESH_DINO_LEG, bM * Mat4::translate( 0.56f, 1.18f, -0.68f) * Mat4::rotateX(hr) * Mat4::scale(1.00f, 1.08f, 1.00f), dtint);
        } else if (a.kind == ANIMAL_DINO_BRACHIOSAURUS) {
            float fi = static_cast<float>(i);
            float fl = a.moving ? m_sinf(p) * 0.22f : 0.0f;
            float fr = a.moving ? m_sinf(p + PI) * 0.22f : 0.0f;
            float hl = a.moving ? m_sinf(p + PI) * 0.22f : 0.0f;
            float hr = a.moving ? m_sinf(p) * 0.22f : 0.0f;
            float bob = a.moving ? m_fabsf(m_sinf(p)) * 0.08f : m_sinf(time * 0.95f + fi) * 0.02f;
            Vec3 dtint = (a.variant == 0) ? Vec3{0.96f, 0.92f, 0.84f}
                       : (a.variant == 1) ? Vec3{0.84f, 0.88f, 0.82f}
                                          : Vec3{1.06f, 0.88f, 0.74f};
            Mat4 bM = root * Mat4::translate(0, bob, 0) * Mat4::scale(1.0f, aBreath, 1.0f);
            renderer.submitInstance(MESH_DINO_BRACH_BODY, bM, dtint);
            float nYaw = m_sinf(time * 0.48f + fi) * 0.14f;
            float nPitch = m_sinf(time * 0.65f + fi * 1.4f) * 0.09f;
            renderer.submitInstance(MESH_DINO_BRACH_NECK, bM * Mat4::translate(0.0f, 2.52f, 1.72f) * Mat4::rotateY(nYaw) * Mat4::rotateX(nPitch), dtint);
            renderer.submitInstance(MESH_DINO_LEG, bM * Mat4::translate(-0.66f, 1.94f,  1.10f) * Mat4::rotateX(fl) * Mat4::scale(1.12f, 1.72f, 1.12f), dtint);
            renderer.submitInstance(MESH_DINO_LEG, bM * Mat4::translate( 0.66f, 1.94f,  1.10f) * Mat4::rotateX(fr) * Mat4::scale(1.12f, 1.72f, 1.12f), dtint);
            renderer.submitInstance(MESH_DINO_LEG, bM * Mat4::translate(-0.62f, 1.56f, -0.92f) * Mat4::rotateX(hl) * Mat4::scale(1.05f, 1.38f, 1.05f), dtint);
            renderer.submitInstance(MESH_DINO_LEG, bM * Mat4::translate( 0.62f, 1.56f, -0.92f) * Mat4::rotateX(hr) * Mat4::scale(1.05f, 1.38f, 1.05f), dtint);
        } else if (a.kind == ANIMAL_DINO_PARASAUROLOPHUS) {
            float fi = static_cast<float>(i);
            float legL = a.moving ? m_sinf(p) * 0.52f : 0.0f;
            float legR = a.moving ? m_sinf(p + PI) * 0.52f : 0.0f;
            float bob = a.moving ? m_fabsf(m_sinf(p)) * 0.09f : m_sinf(time * 1.8f + fi) * 0.02f;
            float pitch = a.moving ? m_sinf(p) * 0.05f : m_sinf(time * 0.9f + fi) * 0.03f;
            Vec3 dtint = (a.variant == 0) ? Vec3{1.02f, 0.92f, 0.72f}
                       : (a.variant == 1) ? Vec3{0.84f, 0.94f, 0.76f}
                                          : Vec3{1.08f, 0.80f, 0.62f};
            Mat4 bM = root * Mat4::translate(0, bob, 0) * Mat4::rotateX(pitch) * Mat4::rotateZ(mLean) * Mat4::scale(1.0f, aBreath, 1.0f);
            renderer.submitInstance(MESH_DINO_PARA_BODY, bM, dtint);
            renderer.submitInstance(MESH_DINO_PARA_LEG, bM * Mat4::translate(-0.42f, 1.32f, -0.18f) * Mat4::rotateX(legL), dtint);
            renderer.submitInstance(MESH_DINO_PARA_LEG, bM * Mat4::translate( 0.42f, 1.32f, -0.18f) * Mat4::rotateX(legR), dtint);
        }
    }

    // Occasional jumping fish breaching streams, marsh & lagoon!
    for (int i = 0; i < MAX_FISH; ++i) {
        const FishJump& f = fish[i];
        if (!f.active) continue;
        float u = m_clampf(f.timer / m_maxf(0.1f, f.duration), 0.0f, 1.0f);
        float d = f.span * u;
        float h = 4.0f * f.peakH * u * (1.0f - u);
        float dh = 4.0f * f.peakH * (1.0f - 2.0f * u) / m_maxf(0.1f, f.span);
        float pitch = -m_atan2f(dh, 1.0f);
        float wiggle = m_sinf(f.timer * 24.0f) * 0.18f;
        Vec3 fp = f.startPos + Vec3{m_sinf(f.yaw) * d, h, m_cosf(f.yaw) * d};
        Mat4 fm = Mat4::translate(fp) * Mat4::rotateY(f.yaw + wiggle) * Mat4::rotateX(pitch) * Mat4::scale(1.15f);
        renderer.submitInstance(MESH_FISH, fm, {1.0f, 1.0f, 1.0f});
    }

    // Friendly NPCs (Gnomes, Humans, Trolls, Peaceful ~3.9m WoW-style Giants & ~5.4m Valheim Forest Trolls!)
    // Right arm attached on local +X: POSITIVE rotateZ (+2.42..+2.45 rad) raises it UP & OUTWARD away from head!
    for (uint32_t i = 0; i < world.npcCount; ++i) {
        const Npc& n = world.npcs[i];
        if (n.kind == NPC_GIANT) {
            float stride = m_sinf(n.walkPhase) * 0.34f * (1.0f - n.waveAmount * 0.8f);
            float gBob = m_fabsf(m_sinf(n.walkPhase)) * 0.12f * (1.0f - n.waveAmount * 0.8f);
            float armLift = m_lerp(0.10f - stride * 0.8f, 2.45f, n.waveAmount);
            float armWave = m_sinf(n.wavePhase) * 0.28f * n.waveAmount;
            Vec3 tint = (n.variant == 0) ? Vec3{1.24f, 1.30f, 1.38f}
                      : (n.variant == 2) ? Vec3{1.14f, 0.78f, 0.58f}
                                         : Vec3{1.06f, 1.14f, 1.24f};
            Mat4 gRoot = Mat4::translate(n.pos + Vec3{0.0f, gBob, 0.0f}) * Mat4::rotateY(n.yaw);
            renderer.submitInstance(MESH_GIANT_BODY, gRoot, tint);
            renderer.submitInstance(MESH_GIANT_ARM, gRoot * Mat4::translate( 1.08f, 2.86f, 0.14f) * Mat4::rotateZ(armLift + armWave), tint);
            renderer.submitInstance(MESH_GIANT_ARM, gRoot * Mat4::translate(-1.08f, 2.86f, 0.14f) * Mat4::rotateX(stride * 0.75f), tint);
            renderer.submitInstance(MESH_GIANT_LEG, gRoot * Mat4::translate(-0.44f, 1.48f, 0.0f) * Mat4::rotateX(-stride), tint);
            renderer.submitInstance(MESH_GIANT_LEG, gRoot * Mat4::translate( 0.44f, 1.48f, 0.0f) * Mat4::rotateX( stride), tint);
            continue;
        }
        if (n.kind == NPC_VALHEIM_TROLL) {
            float stride = m_sinf(n.walkPhase) * 0.30f * (1.0f - n.waveAmount * 0.8f);
            float tBob = m_fabsf(m_sinf(n.walkPhase)) * 0.16f * (1.0f - n.waveAmount * 0.8f);
            float armLift = m_lerp(0.12f - stride * 0.75f, 2.45f, n.waveAmount);
            float armWave = m_sinf(n.wavePhase) * 0.28f * n.waveAmount;
            Vec3 tint = (n.variant == 1) ? Vec3{0.76f, 1.18f, 1.08f}
                      : (n.variant == 2) ? Vec3{0.92f, 1.06f, 1.22f}
                      : (n.variant == 3) ? Vec3{1.42f, 0.58f, 0.52f}
                                         : Vec3{1.0f, 1.0f, 1.0f};
            Mat4 tRoot = Mat4::translate(n.pos + Vec3{0.0f, tBob, 0.0f}) * Mat4::rotateY(n.yaw);
            renderer.submitInstance(MESH_VTROLL_BODY, tRoot, tint);
            renderer.submitInstance(MESH_VTROLL_ARM, tRoot * Mat4::translate( 1.34f, 3.82f, 0.22f) * Mat4::rotateZ(armLift + armWave), tint);
            renderer.submitInstance(MESH_VTROLL_ARM, tRoot * Mat4::translate(-1.34f, 3.82f, 0.22f) * Mat4::rotateX(stride * 0.75f), tint);
            renderer.submitInstance(MESH_VTROLL_LEG, tRoot * Mat4::translate(-0.54f, 1.82f, 0.0f) * Mat4::rotateX(-stride), tint);
            renderer.submitInstance(MESH_VTROLL_LEG, tRoot * Mat4::translate( 0.54f, 1.82f, 0.0f) * Mat4::rotateX( stride), tint);
            continue;
        }

        float idleBob = m_sinf(time * 2.1f + static_cast<float>(i) * 1.3f) * 0.025f;
        float idleSway = (1.0f - n.waveAmount) * m_sinf(time * 1.1f + static_cast<float>(i) * 2.1f) * 0.06f;
        float waveBounce = m_fabsf(m_sinf(n.wavePhase)) * 0.07f * n.waveAmount;
        Mat4 root = Mat4::translate(n.pos + Vec3{0.0f, idleBob + waveBounce, 0.0f}) * Mat4::rotateY(n.yaw) * Mat4::rotateZ(idleSway);
        float armLift = m_lerp(0.12f, 2.42f, n.waveAmount);
        float armWave = m_sinf(n.wavePhase) * 0.28f * n.waveAmount;

        if (n.kind == NPC_GNOME) {
            Vec3 tint = (n.variant == 1) ? Vec3{0.82f, 1.0f, 1.25f} : Vec3{1, 1, 1};
            renderer.submitInstance(MESH_GNOME_BODY, root, tint);
            renderer.submitInstance(MESH_NPC_ARM, root * Mat4::translate(0.28f, 0.56f, 0) * Mat4::rotateZ(armLift + armWave) * Mat4::scale(0.85f));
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
        // Breathtaking sweeping vista over Solängskullen, cottage, horse & Twin Peaks (Everest + Volcano)!
        float oa = menuOrbitAngle;
        camPos = {m_sinf(oa) * 16.5f + 2.0f, terrainHeight(0, 0) + 5.8f, m_cosf(oa) * 14.5f + 6.0f};
        camTarget = {-16.0f, terrainHeight(-16.0f, -32.0f) + 3.2f, -32.0f};
        smoothCamY = playerPos.y;
        smoothCamDist = camDist;
    } else if (mode == MODE_WAKEUP) {
        float t = m_smoothstep(0.0f, 1.0f, wakeTimer / wakeDuration);
        fade = m_smoothstep(0.0f, 0.45f, wakeTimer / wakeDuration);
        // 3/4 side-front sweep showing the knee-bending rise, flowing cape, sturdy horse & Twin Peaks beyond!
        Vec3 startCam = playerPos + Vec3{4.4f, 1.9f, 4.2f};
        Vec3 endCam = playerPos + Vec3{7.2f, 3.6f, 0.0f};
        camPos = lerp(startCam, endCam, t);
        camTarget = playerPos + lerp(Vec3{-0.4f, 0.85f, 0.0f}, Vec3{0.0f, 2.2f, 0.0f}, t);
        smoothCamY = playerPos.y;
        smoothCamDist = camDist;
    } else if (fishingPhase > 0 && fishingDockIdx >= 0 && static_cast<uint32_t>(fishingDockIdx) < world.dockCount) {
        // Elevated Ultimate Fishing Simulator-style view angled cleanly down into the clear water, seaweed & fish!
        const FishingDock& dk = world.docks[fishingDockIdx];
        Vec3 lat = {-dk.waterDir.z, 0.0f, dk.waterDir.x};
        camPos = playerPos - dk.waterDir * 4.6f + lat * 2.2f + Vec3{0.0f, 5.4f, 0.0f};
        Vec3 lookWater = (fishingPhase >= 3) ? jigPos : (playerPos + dk.waterDir * 7.5f + Vec3{0.0f, -0.4f, 0.0f});
        camTarget = lerp(playerPos + dk.waterDir * 4.8f + Vec3{0.0f, 0.2f, 0.0f}, lookWater, 0.55f);
        smoothCamY = playerPos.y;
        smoothCamDist = camDist;
    } else {
        float sy, cy; m_sincosf(camYaw, sy, cy);
        float sp, cp; m_sincosf(camPitch, sp, cp);
        float mountRaise = (mountedAnimalIdx >= 0) ? 1.0f : 0.0f;
        float hSpeed = m_sqrtf(playerVel.x * playerVel.x + playerVel.z * playerVel.z);
        bool isSprinting = (hud.movementSpeed > (mountedAnimalIdx >= 0 ? 165u : 105u));
        float targetDist = camDist + (mountedAnimalIdx >= 0 ? 1.25f : 0.0f) + (gliding ? 2.2f : 0.0f) + (isSprinting ? 0.55f : 0.0f);
        smoothCamY = m_lerp(smoothCamY, playerPos.y, 0.16f);
        smoothCamDist = m_lerp(smoothCamDist, targetDist, 0.14f);
        float camSway = grounded ? m_sinf(walkPhase) * 0.035f * m_clampf(hSpeed / 7.5f, 0.0f, 1.0f) : 0.0f;
        Vec3 pivot = Vec3{playerPos.x, smoothCamY + 1.85f + mountRaise + camSway, playerPos.z};
        camPos = pivot + Vec3{sy * cp * smoothCamDist, sp * smoothCamDist, cy * cp * smoothCamDist};
        // Keep camera strictly outside solid buildings/stump-houses so walls never clip or turn inside-out!
        Vec3 ray = camPos - pivot;
        float rayLen = ray.len();
        if (rayLen > 0.25f) {
            float bestT = 1.0f;
            float rx = ray.x, rz = ray.z;
            float a = rx * rx + rz * rz;
            for (uint32_t bi = 0; bi < world.buildingCount; ++bi) {
                const Building& b = world.buildings[bi];
                if (b.collRadius < 1.4f || b.kind == BLD_CAVE_TUNNEL || b.kind == BLD_FISHING_DOCK
                    || b.kind == BLD_BRIDGE_WOOD || b.kind == BLD_BRIDGE_STONE || b.kind == BLD_RUIN_ARCH) continue;
                float br = b.collRadius + 0.42f;
                float minY = b.pos.y - 0.5f;
                float maxY = b.pos.y + 6.5f * b.scale;
                float ox = pivot.x - b.pos.x, oz = pivot.z - b.pos.z;
                if (a > 1e-5f) {
                    float hb = ox * rx + oz * rz;
                    float c = ox * ox + oz * oz - br * br;
                    float disc = hb * hb - a * c;
                    if (disc >= 0.0f) {
                        float sq = m_sqrtf(disc);
                        float t0 = (-hb - sq) / a;
                        float t1 = (-hb + sq) / a;
                        if (t0 >= 0.0f && t0 < bestT) {
                            float hy = pivot.y + ray.y * t0;
                            if (hy >= minY && hy <= maxY) bestT = t0;
                        } else if (t0 < 0.0f && t1 >= 0.0f && bestT > 0.0f) {
                            float hy = pivot.y + ray.y * 0.5f;
                            if (hy >= minY && hy <= maxY) bestT = m_minf(bestT, 1.8f / rayLen);
                        }
                    }
                }
            }
            if (bestT < 1.0f) {
                float hitDist = m_maxf(1.8f, bestT * rayLen - 0.35f);
                camPos = pivot + ray * (hitDist / rayLen);
            }
        }
        float cGround = terrainHeight(camPos.x, camPos.z) + 0.85f;
        if (camPos.y < cGround) camPos.y = cGround;
        if (caveFactor > 0.15f) {
            float cLx = (activeRealm == 0u) ? (camPos.x + 308.0f) : (camPos.x - 308.0f);
            float cCenterZ = -24.0f + caveLocalZ(cLx);
            float ceilY = terrainHeight(playerPos.x, playerPos.z) + 4.15f;
            if (camPos.y > ceilY) camPos.y = ceilY;
            camPos.z = m_clampf(camPos.z, cCenterZ - 2.85f, cCenterZ + 2.85f);
        }
        camTarget = pivot + Vec3{0, 0.35f, 0};
    }

    float realmDip = (realmFadeTimer > 0.0f) ? (1.0f - m_smoothstep(0.0f, 0.90f, realmFadeTimer) * 0.92f) : 1.0f;
    float realmBlend = (activeRealm == 1u) ? 1.0f : 0.0f;

    // Keep volcanoGlow & snowStorm synchronized with current playerPos/realm even if buildRenderFrame is called directly
    volcanoGlow = 0.0f;
    if (world.volcanoPos.y > 0.0f) {
        float dv = (playerPos - world.volcanoPos).lenXZ();
        volcanoGlow = (1.0f - m_smoothstep(42.0f, 145.0f, dv)) * (1.0f - caveFactor * 0.85f);
    }
    snowStorm = 0.0f;
    if (world.everestSummit.y > 0.0f) {
        float dxE = playerPos.x - twinPeakEverestCenterX();
        float dzE = playerPos.z - 4.0f;
        float distEvXZ = m_sqrtf(dxE * dxE + dzE * dzE);
        float evProx = 1.0f - m_smoothstep(38.0f, 108.0f, distEvXZ);
        float evAlt = m_smoothstep(40.0f, 102.0f, playerPos.y);
        snowStorm = evProx * evAlt * (1.0f - caveFactor);
    }

    // Collect up to 8 closest warm flickering golden-amber point lights (lanterns, cottages, volcano caldera)
    struct CandLight { float d2; Vec3 pos; float radius; };
    constexpr int kMaxLights = static_cast<int>(Renderer::MAX_POINT_LIGHTS);
    CandLight cands[Renderer::MAX_POINT_LIGHTS]{};
    int lCount = 0;
    auto pushCand = [&](const Vec3& lp, float rad) {
        float d2 = (lp - playerPos).lenSq();
        if (d2 > 140.0f * 140.0f) return;
        if (lCount < kMaxLights) {
            cands[lCount++] = {d2, lp, rad};
        } else {
            int worst = 0;
            for (int k = 1; k < kMaxLights; ++k) if (cands[k].d2 > cands[worst].d2) worst = k;
            if (d2 < cands[worst].d2) cands[worst] = {d2, lp, rad};
        }
    };
    for (uint32_t b = 0; b < world.buildingCount; ++b) {
        const Building& bld = world.buildings[b];
        if (bld.kind == BLD_LANTERN_POST) pushCand(bld.pos + Vec3{0.0f, 2.9f, 0.0f}, 14.0f);
        else if (bld.kind == BLD_COTTAGE || bld.kind == BLD_MILL_CABIN || bld.kind == BLD_TROLL_COTTAGE) {
            Vec3 fwd{m_sinf(bld.yaw), 0.0f, m_cosf(bld.yaw)};
            pushCand(bld.pos + fwd * 2.8f + Vec3{0.0f, 2.0f, 0.0f}, 11.5f);
        } else if (bld.kind == BLD_FOREST_COTTAGE_A || bld.kind == BLD_FOREST_COTTAGE_B) {
            Vec3 fwd{m_sinf(bld.yaw), 0.0f, m_cosf(bld.yaw)};
            pushCand(bld.pos + fwd * 2.8f + Vec3{0.0f, 2.0f, 0.0f}, 11.5f);
        } else if (bld.kind == BLD_SHRINECAIRN) {
            pushCand(bld.pos + Vec3{0.0f, 1.5f, 0.0f}, 14.0f);
        } else if (bld.kind == BLD_RUIN_ARCH) {
            pushCand(bld.pos + Vec3{0.0f, 1.2f, 0.0f}, 15.0f);
        }
    }
    if (world.volcanoPos.y > 0.0f && volcanoGlow > 0.05f) {
        pushCand(world.volcanoPos + Vec3{0.0f, 4.0f, 0.0f}, 42.0f);
    }
    renderer.pointLightCount = static_cast<uint32_t>(lCount);
    for (int k = 0; k < lCount; ++k) {
        renderer.pointLights[k * 4 + 0] = cands[k].pos.x;
        renderer.pointLights[k * 4 + 1] = cands[k].pos.y;
        renderer.pointLights[k * 4 + 2] = cands[k].pos.z;
        renderer.pointLights[k * 4 + 3] = cands[k].radius;
    }

    // Update interactive water ripple bobber/jig position
    renderer.waterBobber[0] = jigPos.x;
    renderer.waterBobber[1] = jigPos.y;
    renderer.waterBobber[2] = jigPos.z;
    renderer.waterBobber[3] = (fishingPhase == 4) ? 1.0f : (fishingPhase == 3 ? 0.55f : 0.0f);

    renderer.beginFrame(camPos, camTarget, playerPos, aspect, time, qualityLevel, m_minf(fade, realmDip), realmBlend, caveFactor, volcanoGlow, snowStorm);
    renderer.cullTerrain(meshes);
    submitWorldVisuals();
    renderer.finalizeBatches();
    renderer.streamGrass(world, meshes, playerPos, world.cutGridVersion);
    renderer.buildParticleOutput();
}

} // namespace ra
