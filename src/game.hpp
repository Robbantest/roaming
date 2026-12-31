#pragma once
#include "core.hpp"
#include "math.hpp"
#include "world_gen.hpp"
#include "mesh_gen.hpp"
#include "renderer.hpp"

namespace ra {

enum GameMode : uint32_t {
    MODE_MAIN_MENU = 0,
    MODE_WAKEUP    = 1,
    MODE_PLAYING   = 2,
    MODE_PAUSED    = 3
};

enum AudioEventType : uint32_t {
    AUDIO_NONE = 0,
    AUDIO_STEP,
    AUDIO_GALLOP,
    AUDIO_JUMP,
    AUDIO_SWING_SWORD,
    AUDIO_CUT_GRASS,
    AUDIO_CHOP_TREE,
    AUDIO_TREE_FALL,
    AUDIO_DIG,
    AUDIO_CHEST_OPEN,
    AUDIO_MUG_FILL,
    AUDIO_MUG_DRINK,
    AUDIO_MOUNT,
    AUDIO_DISMOUNT,
    AUDIO_PICKUP,
    AUDIO_DISCOVER,
    AUDIO_NPC_WAVE,
    AUDIO_FROG,
    AUDIO_DENY,
    AUDIO_SOOTHE,
    AUDIO_BUCK,
    AUDIO_WHISTLE,
    AUDIO_SPUR,
    AUDIO_GLIDE_OPEN,
    AUDIO_REALM_SHIFT,
    AUDIO_FISH_CAST,
    AUDIO_FISH_BITE,
    AUDIO_FISH_REEL,
    AUDIO_FISH_CATCH,
    AUDIO_SWIM
};

struct BagSlot {
    uint8_t itemKind;
    uint8_t colorId;
    uint16_t flags; // bit0: mug filled
    uint32_t count;
};

struct InputState {
    float moveX = 0.0f;
    float moveZ = 0.0f;
    float lookDX = 0.0f;
    float lookDY = 0.0f;
    float zoomDelta = 0.0f;
    uint8_t jump = 0;
    uint8_t sprint = 0;
    uint8_t interact = 0;
    uint8_t useTool = 0;
    uint8_t mount = 0;
    uint8_t cycleTool = 0;
    uint8_t sneak = 0;
    uint8_t whistle = 0;
    uint8_t soothe = 0;
    uint8_t reel = 0;
};

struct HudSnapshot {
    uint32_t mode;
    uint32_t equippedTool;     // ToolId
    uint32_t hasSword;
    uint32_t hasAxe;
    uint32_t hasMug;
    uint32_t mugFilled;
    uint32_t mounted;
    uint32_t mountKind;        // AnimalKind
    uint32_t movementSpeed;    // 100 base, 160 mounted (+60!), +30 sprint
    uint32_t speedBonus;       // 0 or 60
    uint32_t discoveredCount;
    uint32_t totalZones;
    uint32_t currentZoneIdx;
    uint32_t bagSlotCount;
    uint32_t bagTotalItems;
    uint32_t promptKind;       // 0=none, 1=dig, 2=open, 3=pickup, 4=mount, 5=chop, 6=fill, 7=drink, 8=npc, 9=soothe, 10=fish
    int32_t  promptTarget;
    float    playerX, playerY, playerZ;
    float    playerYaw;
    float    camYaw;
    float    wakeProgress;     // 0..1
    float    discoverBannerTimer;
    uint32_t discoverBannerZone;
    float    npcBubbleTimer;
    uint32_t npcBubbleIdx;
    float    toastTimer;
    char     promptText[96];
    char     toastText[112];
    // Appended at byte offset 320 (preserves existing offsets 0..319!)
    uint32_t mountSpurs;       // byte 320: 0..3 golden spurs
    uint32_t mountTamed;       // byte 324: 0=wild/bucking, 1=tamed
    uint32_t sneaking;         // byte 328: 0/1 crouching
    uint32_t hasTamedMount;    // byte 332: 0/1 whistle available
    float    tameProgress;     // byte 336: 0..1 calm/tame meter
    float    spurCharge;       // byte 340: 0..1 recharge of next spur
    uint32_t mountGait;        // byte 344: 0=still, 1=skritt, 2=trav, 3=galopp, 4=spurt
    // Appended at byte offset 348 (preserves existing offsets 0..347!)
    uint32_t hasGlider;        // byte 348
    uint32_t gliding;          // byte 352
    uint32_t currentRealm;     // byte 356: 0=Gröna dalen, 1=Glöddalen
    uint32_t inCave;           // byte 360: 0/1 inside Tvillinggrottan
    // Appended at byte offset 364 (preserves existing offsets 0..363!)
    uint32_t fishingPhase;     // byte 364: 0=off, 1=ready/charge, 2=casting, 3=retrieving, 4=fight
    float    fishingTension;   // byte 368: 0..1 line tension
    float    fishingDist;      // byte 372: meters from dock
    float    fishingCastPower; // byte 376: 0..1 cast charge
    float    snowStorm;        // byte 380: 0..1 Everest blizzard intensity
    float    volcanoGlow;      // byte 384: 0..1 volcano glow/darkness intensity
};
static_assert(sizeof(HudSnapshot) == 388, "HudSnapshot must be 388 bytes");

static constexpr uint32_t MAX_AUDIO_EVENTS = 24;

struct GameState {
    static constexpr int CAPE_ROWS = 6;
    static constexpr int CAPE_COLS = 7;
    static constexpr int CAPE_NODES = CAPE_ROWS * CAPE_COLS;

    // Arenas
    Arena permArena;
    Arena bagArena;

    // Subsystems
    WorldData world;
    MeshLibrary meshes;
    Renderer renderer;

    // Game mode
    GameMode mode = MODE_MAIN_MENU;
    float time = 0.0f;
    float menuOrbitAngle = 0.55f;
    float wakeTimer = 0.0f;
    float wakeDuration = 3.6f;

    // Dual-realm & cave state
    uint32_t activeRealm = 0;
    uint32_t worldMeshVersion = 1;
    float realmFadeTimer = 0.0f;
    float realmCooldown = 0.0f;
    float caveFactor = 0.0f;
    bool discoveredZones[2][MAX_DISCOVERY_ZONES]{};

    // Player knight
    Vec3 playerPos{0, 18.2f, 0};
    Vec3 playerVel{0, 0, 0};
    float playerYaw = PI; // Faces -Z (toward sweeping sunlit valley vista!)
    bool grounded = true;
    float walkPhase = 0.0f;
    float stepTimer = 0.0f;
    float airTime = 0.0f;

    // Camera
    float camYaw = 0.0f; // 0 => camera behind knight at +Z looking toward -Z
    float camPitch = 0.24f;
    float camDist = 7.6f;
    float smoothCamY = 18.2f;
    float smoothCamDist = 7.6f;
    float landSquash = 0.0f;
    float turnLean = 0.0f;
    bool prevGrounded = true;

    // Mount state (+60 movement speed!)
    int32_t mountedAnimalIdx = -1;
    int32_t lastTamedAnimalIdx = -1;
    float mountSpeed = 0.0f;
    float mountSpurTimer = 0.0f;
    float mountSpurRecharge = 0.0f;
    uint32_t mountSpurs = 3;
    float tameProgress = 0.0f;
    float buckTimer = 0.0f;
    float buckPhase = 0.0f;
    float patAnimTimer = 0.0f;
    float sneakAmount = 0.0f;
    float wildDriftTimer = 0.0f;
    float wildDriftDir = 0.0f;

    // Tools & actions
    ToolId equippedTool = TOOL_NONE;
    bool hasSword = false;
    bool hasAxe = false;
    bool hasMug = false;
    bool mugFilled = false;
    bool hasGlider = false;
    bool gliding = false;
    bool swimming = false;
    float swimPhase = 0.0f;
    float swimSplashTimer = 0.0f;
    float actionAnimTimer = 0.0f;
    float actionCooldown = 0.0f;
    uint8_t actionKind = 0; // 1=sword, 2=axe, 3=dig, 4=fill, 5=drink

    // Dynamic Verlet cloth cape state & cached knight skeleton for tight collision
    Vec3 capePos[CAPE_NODES]{};
    Vec3 capePrev[CAPE_NODES]{};
    bool capeReady = false;
    Vec3 kPelvisW{}, kChestW{}, kHeadW{}, kTorsoFwdW{0, 0, -1};
    Vec3 kTorsoRightW{1, 0, 0}, kTorsoUpW{0, 1, 0};
    Vec3 kPinAnchorW[CAPE_COLS]{};
    Vec3 kHipL{}, kKneeL{}, kFootL{};
    Vec3 kHipR{}, kKneeR{}, kFootR{};

    // Unlimited stacking bag (NO backpack mesh on knight!)
    GrowArray<BagSlot> bag;

    // Current prompt & feedback
    HudSnapshot hud{};
    uint32_t audioQueue[MAX_AUDIO_EVENTS];
    uint32_t audioQueueCount = 0;

    // Settings
    float qualityLevel = 1.0f; // 0=low, 1=med, 2=high

    struct FishJump {
        Vec3 startPos{};
        float yaw = 0.0f;
        float timer = 0.0f;
        float duration = 1.0f;
        float cooldown = 8.0f;
        float peakH = 1.35f;
        float span = 2.6f;
        bool active = false;
        bool splashedOut = false;
    };
    static constexpr int MAX_FISH = 5;
    FishJump fish[MAX_FISH]{};

    struct AmbientFish {
        Vec3 pos{};
        Vec3 home{};
        float yaw = 0.0f;
        float speed = 0.8f;
        float depthOffset = 0.8f;
        float phase = 0.0f;
        float scale = 1.0f;
        uint8_t species = 0; // 0=Abborre, 1=Silversik, 2=Bäcköring, 3=Fjällröding, 4=Guldgädda, 5=Safirkarp/Glödfisk
        bool hooked = false;
    };
    static constexpr int MAX_AMBIENT_FISH = 24;
    AmbientFish ambientFish[MAX_AMBIENT_FISH]{};

    // Ultimate Fishing Simulator-style mini-game state
    int32_t fishingDockIdx = -1;
    uint32_t fishingPhase = 0; // 0=off, 1=ready/charge, 2=casting, 3=retrieving, 4=fight
    float fishingTimer = 0.0f;
    float fishingCastPower = 0.0f;
    float fishingTension = 0.0f;
    float fishingTensionPeak = 0.0f;
    float fishingDist = 0.0f;
    float fishingReelClickTimer = 0.0f;
    float fishingPrevReel = 0.0f;
    Vec3 jigPos{};
    Vec3 jigStart{};
    Vec3 jigTarget{};
    float rodBend = 0.0f;
    int32_t hookedFishIdx = -1;
    float snowStorm = 0.0f;
    float volcanoGlow = 0.0f;

    // Edge detection
    InputState prevInput{};
    Rng rng{};

    void init(uint8_t* permMem, size_t permCap, uint8_t* bagMem, size_t bagCap);
    void startNewGame();
    void setMode(GameMode m);
    void respawnHilltop();
    void switchRealm(uint32_t targetRealm);
    void update(float dt, const InputState& in);
    void buildRenderFrame(float aspect);

    // Actions (callable directly from clicks, keys, or native tests)
    bool tryInteract();
    bool tryClickRay(float ndcX, float ndcY);
    bool tryUseTool();
    bool tryToggleMount();
    bool trySootheMount();
    bool tryWhistle();
    bool tryToggleFishing();
    bool equipTool(ToolId t);
    void addItem(ItemKind kind, ColorId color, uint32_t count);
    void pushAudio(AudioEventType ev);
    void showToast(const char* msg, float dur = 3.0f);
    void resetCape();
    void updateCape(float dt);
    void rebuildCapeMesh();

private:
    void initFish();
    void updateFish(float dt);
    void initAmbientFish();
    void updateAmbientFish(float dt);
    void updateFishing(float dt, const InputState& in);
    void computeKnightTransforms(Mat4& outRoot, Mat4& outTorso, Mat4& outHead,
        Mat4& outLArm, Mat4& outLFore, Mat4& outRArm, Mat4& outRFore,
        Mat4& outLThigh, Mat4& outLShin, Mat4& outRThigh, Mat4& outRShin);
    void updatePlayer(float dt, const InputState& in);
    void updateAnimals(float dt);
    void updateNpcs(float dt);
    void updateTreesAndChests(float dt);
    void updateDiscoveries(float dt);
    void updateContextPrompt();
    void resolveCollisions(Vec3& pos, float radius);
    void openChest(Chest& c);
    void digChest(Chest& c);
    void collectPickup(WorldPickup& p);
    void submitWorldVisuals();
};

const char* itemKindName(ItemKind k);
const char* colorIdName(ColorId c);

} // namespace ra
