# AGENTS.md — Roaming

Handover guide for future agent sessions working on **Roaming**. Read this before making edits so you understand the architecture, user requirements, build commands, and hard-won pitfalls that must not regress.

## 1. Project Overview
- **Name**: *Roaming* (Swedish UI & prose)
- **Genre**: Peaceful 3D open-world third-person adventure/exploration game (no enemies)
- **Stack**: Freestanding **C++20 → WebAssembly (`wasm32`)** compiled directly with `clang++` + `wasm-ld` (zero Emscripten) + custom renderer exporting zero-copy buffers to a thin **WebGL2** host in `web/`
- **Target Browsers**: Firefox and Chrome (fast build time ~2–3s, high performance & painterly visuals)

## 2. Non-Negotiable Game & Visual Requirements
- **World (`1280 × 1280 m` dual realms)**:
  - **Realm 0 (`Gröna dalen`)**: Expanded hillier rolling emerald terrain (`mer kuperat`) with elevated perimeter highland peaks (`~87 m`, strictly below Everest `106 m`), 3 open sunlit flat fields patrolling peaceful **Valheim-inspired Forest Trolls** (`NPC_VALHEIM_TROLL`, `~5.4 m`), **5 secluded forest cottages** (`BLD_FOREST_COTTAGE_A` thatched half-timber + koi pond, `BLD_FOREST_COTTAGE_B` mossy cobble + gnarled tree + stone steps, with variations & dense groves) connected by winding branch trails, **strictly ZERO rocks on any trail** (`addRock` + `onAnyTrail`), troll cottages (`BLD_TROLL_COTTAGE`), river/rapids with **occasional jumping fish** (`MESH_FISH`), natural waterfalls with splash droplets + mist, level-banked bridges with approach trails on both sides, mountain mine, **16 named discovery zones**, and transformed **Tvillingtopparna**:
    - Left/South (`-310, +4`): towering icy/snowy **Mount Everest (`Everesttoppen`, `106 m`)** with stronger summit glacier ice (`ice = 0.76`), 5 crystalline `BLD_GLACIER_SPIRE` formations, swirling spindrift snow crystals, and a walkable southern ridge switchback trail ascending to a collectible **Hang Glider** (`TOOL_GLIDER` / `ITEM_GLIDER`).
    - Right/North (`-312, -52`): **exact half-height smoking caldera Volcano (`Vulkanen`, `~59.8 m` rim / `35.6 m` crater over `15.6 m` ground → ratio `0.49` R0 / `0.53` R1 from ground level!)** with dark basalt strata, glowing magma channels, charcoal-grey smoke plume, **gentle periodic lava spurts**, **growing red atmospheric shimmer (`volcanoGlow`)** on approach, and glider thermal lift.
  - **Walk-Through Cave (`Tvillinggrottan`)**: Darker, mysterious, craggy, **winding S-curve** cavern tunnel (`caveLocalZ(lx)`, `MESH_CAVE_TUNNEL` buried inside a `34.0 m` mountain ridge with stalactites, stalagmites & dim cyan/amber crystals, `x ∈ [-286..-332]`) leading seamlessly with zero heap allocation into a full-size **second world**:
  - **Realm 1 (`Glöddalen`)**: Expanded `1280 × 1280 m` highland world sweeping smoothly **yellow (east) → red (center) → wine-red/burgundy (west)** (`realm1ColorBand`), elevated rim highlands (`~87.7 m`), 3 secluded forest cottages w/ branch trails, zero rocks on trails, 2 patrolling **Valheim Forest Trolls**, **22 peaceful Jurassic Park-inspired dinosaurs exclusively in Realm 1** (`6` Triceratops, `5` Stegosaurus, `4` moderate-height `6.0 m` Brachiosaurus, `7` Parasaurolophus; Tric/Stego/Para mountable `+60`), troll cottages, 10+ zones, 3 open flat updrafts + grand chests, wildlife, NPCs, 3 ember Giants, and return cave at `+308, -24`.
- **Art Direction**: Smooth sculpted **Zelda: Breath of the Wild** painterly look, deeper cozy chiaroscuro (9-tap PCF shadows, baked 5-step long-range terrain shadows, cool-indigo SSAO, visible volumetric **god rays**), **seamless mountain-to-grass transition** (`mat = 9 + bs.rock` noise-blended in `kWorldFS`), feathered **Gladiator**-style grass blending into distant terrain & trails, 5 craggy asymmetric 10-plane cleaved rock archetypes with random pitch/roll (**solid collision on ALL rocks + jump-on-top**), clearer buried dirt mounds (larger mound, pebbles, peeking chest corner & ground glint), extra dust/pollen & synchronized 3-puff wind-gust wisps.
- **Opening Scene**: Knight wakes up from a nap under the great oak on *Solängskullen* with a **3-stage knee-bending human rise** (supine → seated bent knees → deep crouch → standing tall with curious glance). Camera and knight face **west (`-X`, ~90° left: `camYaw = HALF_PI`, `playerYaw = -HALF_PI`)**.
- **Third-Person Knight**: Gleaming polished steel armor (dual-lobe specular + procedural sky/sun reflection), 2-segment articulated arms/forearms and thighs/shins, **inward curve leaning** for both rider and mount (`+turnLean` right turn, lateral saddle pivot offset), dynamic **Verlet cloth cape (`MESH_KNIGHT_CAPE`, 6×7 double-sided watertight)** with body/limb/mount/terrain/back-plane collision + velocity/ceiling clamps, and **strictly NO visible backpack mesh**.
- **Unlimited Stacking Bag (`Ryggsäck`)**: Opened easily (`B` / `Tab` / controller `Y` / HUD button), unlimited capacity, automatically stacks identical items and same-color items in the same slot (preserved across realm transitions).
- **Treasure Chests & Updrafts**:
  - Hidden and buried chests (1st click/interact digs them out, 2nd opens them) containing colored crystals, pinecones, jewelry, and curios; buried mounds show pebbles, peeking wood-and-gold chest corner & subtle glint particles.
  - **3 faintly glittering slow rising updrafts (`uppåtvindar`)** placed on open sunlit flat fields (`getUpdraftSite`, `towerCount == 0`). At the bottom of each updraft sits a **larger (`1.72×`) gold-sparking grand treasure chest**.
- **Wildlife & Riding**:
  - **BotW Horses**: 8 coat colors (`horseTint`), solid (`MESH_HORSE_BODY`) & pinto/spotted (`MESH_HORSE_BODY_PINTO`), fetlock feathering, continuous mane crest, 2-joint legs, grazing head.
  - **Realistic Non-Horse Fauna**: Wolves (diagonal trot/rotary lope, low head `MESH_WOLF_HEAD`, bushy tail, 3 coats), Bears (heavy same-side lumbering pace, rolling sway, grizzly hump, `MESH_BEAR_HEAD`, plantigrade paws, 3 coats), Frogs (crouched posture, throat breathing pulse, pre-leap crouch squash, pitched parabolic leaps), Butterflies (clap-and-fling wingbeat bursts alternating with banking V-dihedral glides, scalloped patterned wings), jumping fish (`MESH_FISH`) breaching streams/marsh/lagoon with splashes, and **Jurassic Park Dinosaurs** (Realm 1 only: Triceratops, Stegosaurus, moderate `6.0 m` Brachiosaurus, Parasaurolophus). Horses, wolves, bears, Triceratops, Stegosaurus, and Parasaurolophus are mountable and grant exact **`+60` movement speed** (`100` → `160`).
- **No Enemies & Friendly NPCs**: Gnomes, humans, trolls, **peaceful patrolling WoW-style Mountain Giants (`NPC_GIANT`: ~`3.85 m`)**, and **peaceful Valheim-inspired Forest Trolls (`NPC_VALHEIM_TROLL`: ~`5.4 m` hunched blue/teal/frost/crimson variants patrolling open fields; 3 in R0, 2 in R1)** who stop, turn, and wave outward on approach.
- **Tools**:
  - **Axe (`Yxa`)**: Chops down trees (fall animation → stump + pinecone).
  - **Sword (`Svärd`)**: Slashes tall grass down into the persistent `cutGrid` (`256 × 256` covering `512 × 512 m` center).
  - **Mug (`Mugg`)**: Fill at wells or clear water sources, then drink (must be refilled before drinking again).
  - **Hang Glider (`Hängglidare`)**: Found at Everesttoppen summit; press `Space` in mid-air to deploy/fold, ride updrafts and volcano thermals, auto-folds on landing.
- **Controls & Menus**: Simple Keyboard + Mouse **and** Gamepad/Controller support, rebindable in both Main Menu and Pause Menu (`Esc` / `Start`). Bindings persist in `localStorage` under `roaming_controls_v1` (auto-migrating older `cycleTool=KeyR` saves to `cycleTool=KeyQ`, `soothe=KeyR`).

## 3. Directory & File Map
| Path | Purpose |
| --- | --- |
| `build.sh` | Parallel freestanding `clang++ --target=wasm32 -std=c++20 -O2 -nostdlib` build → `dist/game.wasm` and copies `web/*` into `dist/`. |
| `Makefile` | Targets: `wasm` (default), `test` (native C++20 unit tests), `standalone` (single-file HTML), `clean`. |
| `tools/make_standalone.py` | Inlines `style.css`, JS modules (stripping `import`/`export`), and base64-encoded `dist/game.wasm` into `dist/roaming_standalone.html`. |
| `src/core.hpp` | Arenas, `GrowArray`, RNG, export macro, core helpers. |
| `src/math.hpp` | Vec/Mat/Quat/Frustum math (no libc dependency). |
| `src/world_gen.hpp`, `src/world_gen.cpp` | Analytic dual-realm heightfield (`Gröna dalen` / `Glöddalen`), domain warp, Everest + trail + glacier spires, `53 m` Volcano caldera, winding `caveLocalZ`, level bridge banks/trails (`bridgeDeckHeightAt`), solid rock tops (`rockTopHeightAt`), open flat updraft pads (`getUpdraftSite`), `grassHeightScaleAt`, troll cottages, wildlife, NPCs + WoW Giants, `cutGrid`. |
| `src/mesh_gen.hpp`, `src/mesh_gen.cpp` | Procedural smooth meshes (`MESH_COUNT = 164`, incl. `MESH_VIKING_MENHIR = 150`, `MESH_FOREST_COTTAGE_A/B = 151..152`, `MESH_VTROLL_BODY/ARM/LEG = 153..155`, `MESH_DINO_TRIC/STEGO/BRACH/PARA = 156..163`), `N=44` subdivided terrain chunks, **Valheim-inspired Viking megalithic stone structures**, `Vertex` = 48 bytes, subdivided river/marsh/lagoon water grids, flared `MESH_CAVE_TUNNEL`, in-place `rebuildRealmTerrainAndWater`. |
| `src/renderer.hpp`, `src/renderer.cpp` | Frustum culling (`1050 m` far plane, `460 m` trees, `380 m` dinos), counting-sorted instanced batches, feathered 2-ring grass streaming scaled by `grassHeightScaleAt`, dynamic BotW sun drift, progressive Everest snowstorm (`14..105/s` streaks), volcano smoke/lava spurts/quadratically scaling sparks & ash (both realms), warm lantern & forest cottage halo motes, **Viking altar/arch crimson-amber embers**, waterfall splash & mist, buried chest glints, dust & 3-puff wind wisps. |
| `src/shaders.hpp` | All GLSL ES 3.00 shaders (`kShadow*`, `kWorld*`, `kGrass*`, `kWater*`, `kSky*`, `kParticle*`, `kPost*` incl. `120..620 m` fog, `1050.0` far linearization, Glöddalen yellow→red→wine-red grass/terrain gradient, seamless `mat > 8.5` blend, anisotropic fur + velvet sheen, 8 flickering golden point lights, ominous volcano darkening, progressive blizzard fog/haze, **custom realistic water engine** w/ 4 Gerstner waves, player/bobber ripples, `waterBgFbo` screen-space refraction, animated seabed caustics, Beer–Lambert absorption, Schlick Fresnel, dual-lobe sun specular, shoreline/rapids/bobber contact foam). |
| `src/game.hpp`, `src/game.cpp` | Core loop, 3-stage knee-bending wake-up, articulated 2-segment knight + Verlet cape solver, inward curve lean (rider & mount), Hang Glider on Everest summit plateau, mirrored Twin Peaks + winding dual-realm cave, `R` pat/soothe, solid rock collision + jump-on-top, **two-pillar walk-through collision on `BLD_RUIN_ARCH`**, secluded forest cottages A/B + warm point lights, **Valheim Forest Trolls** + outward wave, **Jurassic Park dinosaurs** (Realm 1, 3 mountable `+60`), jumping fish + `AmbientFish[18]`, **fishing docks**, outward NPC/Giant wave (`+2.42/+2.45 rad`), BotW riding (`+60`), tools, chests, bag stacking, prompts, audio queue. |
| `src/exports.cpp` | C ABI Wasm exports (`game_set_extra_input(sneak, whistle, soothe, reel)`, `get_point_lights_ptr`, `get_point_light_count`, `get_bobber_ptr`, `get_world_mesh_version`, `get_dynamic_cape_mesh_id`), `#ifdef __wasm__` `memcpy`/`memset`/`memmove`/`strlen`, raw zero-init static arenas & state storage. |
| `src/tests/test_native.cpp` | Native C++ unit test suite (**30 tests** covering world invariants, **73** solid meshes outward winding, BotW riding, ground-level Twin Peaks ratio `0.49` R0 / `0.53` R1, Giants, Hang Glider, Verlet cape collision, dual-realm cave transition, `R` vs `E` soothe, solid rock collision, level bridge banks & flat updrafts, inward curve lean, winding cave `34.0 m`, `volcanoGlow`, WoW Giant height, jumping fish, outward NPC/Giant/Troll wave, deep lagoon & seaweed R0+R1, Everest plateau/snowstorm, cozy point lights & 4-species tree variety, end-to-end fishing dock loop, Valheim Viking stones & circles, and **Test #30: `1280 m` expansion, cottages w/ branch trails, zero rocks on trails, Valheim Trolls, Glöddalen yellow→red→wine-red gradient, R1-only dinosaurs & rim highlands `87.1/87.7 m`**). |
| `web/index.html` | Swedish UI markup, overlays, modals, `#fishing-hud`, Realm pill, Glider pill, `#tame-key` (`R`), inline SVG favicon. |
| `web/style.css` | Styling for frosted menus, HUD, `#fishing-hud`, Realm/Glider pills, bag grid, rebind table, error box. |
| `web/gpu_driver.js` | Thin WebGL2 driver executing C++ render streams (dynamic `MESH_KNIGHT_CAPE` upload before shadow pass, `worldMeshVersion` terrain/water re-upload, `waterBgFbo` color+depth blit before Pass 2e for feedback-free water refraction, `uPointLights[8]`, `uBobber`, `uSnowStorm`, `uVolcanoGlow` / `uTime` uniforms, shadow pass, scene FBO w/ `DEPTH_COMPONENT24` texture, SSAO/god-ray/bloom/ACES post pass). |
| `web/input.js` | Unified Keyboard/Mouse/Gamepad input, `reel` (Left Click / Gamepad RT), `soothe` (`KeyR`) & `cycleTool` (`KeyQ`), auto-migration, rebinding UI, `localStorage`. |
| `web/audio.js` | Procedural Web Audio API soundscape (wind + birdsong + Lydian harp + 28 SFX events incl. `AUDIO_FISH_*` + `setAtmosphere(snowStorm, volcanoGlow)`). |
| `web/main.js` | Wasm loader (base64 inline or `fetch('game.wasm')`), 388-byte `HudSnapshot` sync, `promptKind === 10` fishing dock, `#fishing-hud`, `ITEM_ICON[9]='🐟'`, `promptKind === 9` & `#tame-key` bound to `soothe`, `game_set_extra_input(sneak, whistle, soothe, reel)`, bag/zone DOM sync, Firefox/Chrome `showError` with CSP detection. |
| `dist/` | Built web deliverables (`game.wasm`, `index.html`, `roaming_standalone.html`, JS/CSS). `dist/.obj/` and `dist/test_native` are gitignored. |
| `.github/workflows/pages.yml` | CI workflow that installs `clang` + `lld`, builds Wasm + standalone HTML, and deploys `./dist` to GitHub Pages. |

## 4. Build, Test & Verification Commands
Prerequisites on Ubuntu/Debian: `clang++` (18+), `lld` (`wasm-ld`), `python3`, `node` (for syntax checks). If `wasm-ld` is missing: `sudo apt-get install -y lld`.

```bash
# 1. Compile C++20 -> dist/game.wasm (~4s) & copy web/* to dist/
./build.sh

# 2. Build standalone single-file HTML (dist/roaming_standalone.html)
python3 tools/make_standalone.py
# Or both together: make standalone

# 3. Compile and run all 30 native C++ unit tests
make test

# 4. Syntax-check JS modules
node --check web/main.js && node --check web/gpu_driver.js && node --check web/input.js && node --check web/audio.js

# 5. Verify zero unexpected Wasm imports (must print: imports: [])
node -e 'const fs=require("fs");const m=new WebAssembly.Module(fs.readFileSync("dist/game.wasm"));console.log("imports:",WebAssembly.Module.imports(m));'
```

To verify visually in a browser, serve `dist/` over a normal HTTP server (e.g. `python3 -m http.server 8765 --directory dist`) and check console output for zero JS/Wasm/WebGL2 errors or warnings.

## 5. Renderer & Wasm ABI Contract
- **Zero-copy Wasm buffers** (linear memory: initial 96 MB, max 256 MB, stack 1 MB):
  - `FrameUniforms`: **80 floats** (320 bytes, `static_assert` in `src/renderer.hpp`) — read via `new Float32Array(mem, uPtr, 80)` in `web/gpu_driver.js` (`sunScreen[4]` at 72..75, `realmBlend` at 76, `caveFactor` at 77, `volcanoGlow` at 78, `snowStorm` at 79).
  - `PointLights`: up to `8` closest warm flickering lights (`vec4[8]`, xyz + radius) via `get_point_lights_ptr` / `get_point_light_count`.
  - `WaterBobber`: `vec4` (xyz + ripple intensity) via `get_bobber_ptr`.
  - `Vertex`: **48 bytes** (`static_assert` in `src/mesh_gen.hpp`), `MESH_COUNT = 164`.
  - Dynamic GPU uploads (`gl.DYNAMIC_DRAW` + `bufferSubData`): `MESH_KNIGHT_CAPE` (`130`, uploaded before shadow pass so cape casts real-time shadows), and terrain/water/updraft meshes (`0..67`, `116`) re-uploaded whenever `get_world_mesh_version()` changes.
  - `InstanceData`: **80 bytes** (`mat4` + `vec4 tint`), max `4096`.
  - `GrassInstance`: **32 bytes**, max `30000` (mesh id `113`).
  - `ParticleInstance`: **32 bytes**, max `1600` (mesh id `114`).
  - `BagSlot`: **8 bytes** (`itemKind`, `colorId`, `flags`, `count`).
  - `HudSnapshot`: **388 bytes** (`static_assert` in `src/game.hpp`). Byte offsets hardcoded in `web/main.js` (`mountSpurs..mountGait` at `320..344`, `hasGlider` at `348`, `gliding` at `352`, `currentRealm` at `356`, `inCave` at `360`, fishing fields + `snowStorm` + `volcanoGlow` at `364..384`). Always update `web/main.js` whenever `HudSnapshot` changes!
- **3-Pass WebGL2 Pipeline w/ Water Refraction Blit** (`web/gpu_driver.js` + `src/shaders.hpp`):
  1. **Shadow Pass**: `2048 × 2048` `DEPTH_COMPONENT24` shadow map (`shadowFbo`, 9-tap PCF).
  2. **Main Scene Pass**: `sceneFbo` (`RGBA16F` via `EXT_color_buffer_float` with automatic `RGBA8` fallback) + readable `DEPTH_COMPONENT24` `sceneDepthTex`. Draws sky dome → terrain chunks (`0..63`) → instanced objects (incl. Viking stone circles/arches, seaweed, docks, trees, wildlife) → double-sided feathered grass/wildflowers (`113`) → **blit `sceneFbo` → `waterBgFbo` (`COLOR_BUFFER_BIT | DEPTH_BUFFER_BIT`, `NEAREST`)** → blended realistic Gerstner water/waterfall/updraft ribbons (`64, 65, 66, 67, 116`) sampling `waterBgColor`/`waterBgDepth` → soft particles (`114`).
  3. **Post-Process Pass (`kPostFS`)**: Real depth-buffer SSAO (`4 / 6 / 10` taps for `Låg / Medel / Hög`, early-out at `165m`, cool-indigo tint) → screen-space volumetric **god rays** (`8 / 14` taps) → 5-tap highlight bloom → ACES tone mapping → gamma `2.2` → saturation → red volcano shimmer (`uVolcanoGlow` + `uTime`) → frosty blizzard haze (`uSnowStorm`) → cozy/cave vignette → `uWakeFade`.
- **Shader IDs** (`get_shader(id)` in `src/exports.cpp`): `0..15`.

## 6. Critical Pitfalls — Do Not Regress
1. **No static C++ objects with non-trivial constructors in Wasm**: Adding `.init_array` entries causes `lld-18` with `-Wl,--no-entry` to wrap exported functions with `__wasm_call_ctors()`, which silently **wipes global game state on every export call**. Keep raw `alignas(...) static uint8_t` storage initialized inside `game_init()` (in `src/exports.cpp`) and keep `-Wl,--stack-first` in `build.sh`.
2. **Keep non-inline `extern "C"` `memcpy`/`memset`/`memmove`/`strlen`** in `src/exports.cpp` under `#ifdef __wasm__` (with `-fno-builtin-memcpy -fno-builtin-memset -fno-builtin-strlen` in `build.sh` so `clang-21` / `wasm-ld-21` never emits undefined `strlen` imports) and never re-add `-Wl,--allow-undefined`. `WebAssembly.Module.imports` must stay `[]`.
3. **Sync ABI offsets on both sides**: Any field added/reordered in `HudSnapshot` or `FrameUniforms` must be mirrored in `web/main.js` and `web/gpu_driver.js`.
4. **Pause menu state sync**: `GameState::setMode()` and `GameState::startNewGame()` must update `hud.mode` immediately because `GameState::update()` returns early when `mode == MODE_PAUSED`.
5. **WebGL2 SSAO, Water Refraction & Firefox compatibility**:
   - `sceneDepthTex` and `waterBgDepth` must remain `TEXTURE_2D` (`DEPTH_COMPONENT24`, `NEAREST`, `CLAMP_TO_EDGE`), **not** renderbuffers.
   - Always blit `sceneFbo` → `waterBgFbo` right before Pass 2e to avoid WebGL texture feedback loops.
   - Keep `gl.checkFramebufferStatus` fallback from `RGBA16F` to `RGBA8`.
   - Keep unbinding `TEXTURE2`, `TEXTURE1`, and `TEXTURE0` at the end of `render()` to prevent Firefox texture feedback-loop warnings on the next frame.
   - Keep `showError()` in `web/main.js` displaying `err.name` and `err.message` (Firefox omits them from `err.stack`).
6. **Positive determinant on mirrored limbs**: Never use negative X scale for left limbs (flips winding under `gl.CULL_FACE`). Center the limb mesh (e.g. `MESH_FROG_LEG`) and use positive scale + `rotateY(±angle)`.
7. **CSP Sandbox Limitation**: Built-in chat HTML preview iframes (`blob:https://*.scf.usercontent.goog/...`) block `WebAssembly.instantiate` via Content-Security-Policy (no `'wasm-unsafe-eval'`). Always test and play by opening `dist/roaming_standalone.html` directly in Firefox/Chrome, serving over HTTP, or using GitHub Pages.
8. **Software WebGL2 performance**: Keep SSAO tap counts lean (`4 / 6 / 10`) and omit full-screen `backdrop-filter` on `.menu-backdrop` so software rendering and headless captures do not time out.
9. **Asset cleanup**: Keep inline SVG favicon in `web/index.html` to avoid `/favicon.ico` 404 console errors.

## 7. Current Status
- All core gameplay features, the 12-point overhaul, the 21-point overhaul, the 13-point upgrade, the Valheim-inspired Viking stone architecture overhaul, and the **`1280 × 1280 m` world expansion** (secluded forest cottages A/B w/ winding branch trails & dense groves, strictly zero rocks on trails, ground-level half-height volcano ratio `0.49` R0 / `0.53` R1, hillier terrain + elevated perimeter highlands `87.1/87.7 m`, peaceful Valheim Forest Trolls on open fields w/ outward wave, yellow→red→wine-red Glöddalen gradient, and 22 Jurassic Park dinosaurs exclusively in Realm 1 w/ 3 mountable `+60` species & moderate `6.0 m` Brachiosaurus) are implemented and verified (`game.wasm`: 661 KB, `roaming_standalone.html`: 984 KB, `imports: []`, `permArena`: `16.46 / 48.0 MB`).
- **Current Test Suite**: **30/30** native C++ tests (`make test`), including Test #12 (**73** solid meshes outward winding & positive volume), Test #28 (fishing dock end-to-end: non-collectible rod, 2 stacked catches), Test #29 (Valheim Viking rune/stone/moss materials, R0 `M=16 P=14` & R1 `M=11 P=9`, walk-through `BLD_RUIN_ARCH` pillar collision), and Test #30 (`1280 m` world expansion: cottages `R0=5 R1=3`, `0` rocks on trails, Trolls `R0=3 R1=2`, dinos `22 [T=6 S=5 B=4(6.0m) P=7]`, rim highlands `87.1/87.7 m`).
- **Controls**: `C`/`L3` **toggles** sneak/crouch (auto-stands on sprint/jump/mount; **never bind `Ctrl` in browsers because `Ctrl+W` closes the tab!**); `F` mount/dismount; `R` (or `Space` secondary while bucking) soothe/tame wild mount or pat bonded mount (`E` does NOT soothe/pat while riding); `E` interacts with chests/tools/fishing docks; Left Click / Gamepad `RT` casts & reels while fishing; `Q` cycles tool; `Shift` triggers golden spur burst (3 spurs recharge); `G`/`D-pad Down` whistles to summon the last tamed mount; `Space` in mid-air toggles Hang Glider once collected at *Everesttoppen*.
- Note on `tools/make_standalone.py`: Strips lines starting with `import ` or `export ` — keep module imports/exports at the start of single lines in `web/*.js` so bundling continues to work cleanly.

## 8. Potential Next Extensions
- Save/load game progress (bag, opened chests, cut grass, discovered zones per realm, Hang Glider) to `localStorage`.
- Interactive minimap / compass HUD showing discovered zones, `Tvillinggrottan`, nearby updrafts, and cottages.
- Day/night cycle or dynamic weather (gentle rain, fireflies intensifying at dusk).
- Additional mount types, NPC/Giant mini-quests/riddles, or a second cave leading to an icy fjord realm.
