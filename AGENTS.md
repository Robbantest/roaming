# AGENTS.md — Roaming

Handover guide for future agent sessions working on **Roaming**. Read this before making edits so you understand the architecture, user requirements, build commands, and hard-won pitfalls that must not regress.

## 1. Project Overview
- **Name**: *Roaming* (Swedish UI & prose)
- **Genre**: Peaceful 3D open-world third-person adventure/exploration game (no enemies)
- **Stack**: Freestanding **C++20 → WebAssembly (`wasm32`)** compiled directly with `clang++` + `wasm-ld` (zero Emscripten) + custom renderer exporting zero-copy buffers to a thin **WebGL2** host in `web/`
- **Target Browsers**: Firefox and Chrome (fast build time ~2–3s, high performance & painterly visuals)

## 2. Non-Negotiable Game & Visual Requirements
- **World (`960 × 960 m` dual realms)**:
  - **Realm 0 (`Gröna dalen`)**: Rolling emerald hills, meadows, forests, river/rapids, waterfall, marsh, mountain mine, cottages, wells, bridges, ruins, mossy ancient relic, **16 named discovery zones**, and transformed **Tvillingtopparna**:
    - Left/South (`-312, +4`): towering icy/snowy **Mount Everest (`Everesttoppen`, `106 m`)** with organic snowline/glacier ice and a walkable southern ridge switchback trail ascending to a collectible **Hang Glider** (`TOOL_GLIDER` / `ITEM_GLIDER`).
    - Right/North (`-312, -52`): ~half-height **smoking caldera Volcano (`Vulkanen`, `~61.7 m` rim / `36 m` crater)** with dark basalt strata, glowing magma channels, charcoal-grey smoke plume, embers, and glider thermal lift.
  - **Walk-Through Cave (`Tvillinggrottan`)**: Descending cavern tunnel (`BLD_CAVE_TUNNEL` / `MESH_CAVE_TUNNEL`) between the Twin Peaks (`x ∈ [-289..-327]`) leading seamlessly with zero heap allocation into a full-size **second world**:
  - **Realm 1 (`Glöddalen`)**: Crimson-and-gold highland world (`Bärnstensfloden`, autumn crimson/amber/gold forests & bushes, red sandstone rocks, 10+ zones, 3 updrafts + grand chests, wildlife, NPCs, 3 ember Giants, and return cave at `+308, -24`).
- **Art Direction**: Smooth sculpted **Zelda: Breath of the Wild** painterly look, deeper cozy chiaroscuro (9-tap PCF shadows, baked 5-step long-range terrain shadows, cool-indigo SSAO, visible volumetric **god rays**), seamless feathered **Gladiator**-style grass blending into distant terrain & trails, 5 craggy cleaved rock archetypes with random pitch/roll, and soft valley mist/sunbeam motes.
- **Opening Scene**: Knight wakes up from a nap under the great oak on *Solängskullen* with a **3-stage knee-bending human rise** (supine → seated bent knees → deep crouch → standing tall with curious glance). Camera and knight face **west (`-X`, ~90° left: `camYaw = HALF_PI`, `playerYaw = -HALF_PI`)**.
- **Third-Person Knight**: Gleaming polished steel armor (dual-lobe specular + procedural sky/sun reflection), 2-segment articulated arms/forearms and thighs/shins, dynamic **Verlet cloth cape (`MESH_KNIGHT_CAPE`, 6×7 double-sided watertight)** with body/limb/mount/terrain/back-plane collision + velocity/ceiling clamps, and **strictly NO visible backpack mesh**.
- **Unlimited Stacking Bag (`Ryggsäck`)**: Opened easily (`B` / `Tab` / controller `Y` / HUD button), unlimited capacity, automatically stacks identical items and same-color items in the same slot (preserved across realm transitions).
- **Treasure Chests & Updrafts**:
  - Hidden and buried chests (1st click/interact digs them out, 2nd opens them) containing colored crystals, pinecones, jewelry, and curios.
  - **3 faintly glittering slow rising updrafts (`uppåtvindar`)** replaced the earlier 3 golden spire towers (`updraftCount == 3`, `towerCount == 0`). At the bottom of each updraft sits a **larger (`1.72×`) gold-sparking grand treasure chest**.
- **Wildlife & Riding**: Bulkier, muscular horses (~24–28% thicker frame, continuous mane crest, 2-joint legs, grazing head), wolves, bears, frogs (streams/marsh), butterflies (meadows/gardens/glades). Horses, wolves, and bears are mountable and grant exact **`+60` movement speed** (`100` → `160`).
- **No Enemies & Friendly NPCs**: Gnomes, humans, trolls, and **peaceful patrolling Giants (`NPC_GIANT`: 5 in Realm 0, 3 in Realm 1)** who turn and wave slowly on approach.
- **Tools**:
  - **Axe (`Yxa`)**: Chops down trees (fall animation → stump + pinecone).
  - **Sword (`Svärd`)**: Slashes tall grass down into the persistent `cutGrid` (`256 × 256` covering `512 × 512 m` center).
  - **Mug (`Mugg`)**: Fill at wells or clear water sources, then drink (must be refilled before drinking again).
  - **Hang Glider (`Hängglidare`)**: Found at Everesttoppen summit; press `Space` in mid-air to deploy/fold, ride updrafts and volcano thermals, auto-folds on landing.
- **Controls & Menus**: Simple Keyboard + Mouse **and** Gamepad/Controller support, rebindable in both Main Menu and Pause Menu (`Esc` / `Start`). Bindings persist in `localStorage` under `roaming_controls_v1`.

## 3. Directory & File Map
| Path | Purpose |
| --- | --- |
| `build.sh` | Parallel freestanding `clang++ --target=wasm32 -std=c++20 -O2 -nostdlib` build → `dist/game.wasm` and copies `web/*` into `dist/`. |
| `Makefile` | Targets: `wasm` (default), `test` (native C++20 unit tests), `standalone` (single-file HTML), `clean`. |
| `tools/make_standalone.py` | Inlines `style.css`, JS modules (stripping `import`/`export`), and base64-encoded `dist/game.wasm` into `dist/roaming_standalone.html`. |
| `src/core.hpp` | Arenas, `GrowArray`, RNG, export macro, core helpers. |
| `src/math.hpp` | Vec/Mat/Quat/Frustum math (no libc dependency). |
| `src/world_gen.hpp`, `src/world_gen.cpp` | Analytic dual-realm heightfield (`Gröna dalen` / `Glöddalen`), Everest + trail, Volcano caldera, cave ramp, rivers/waterfall/lagoon/marsh, `grassDensityAt`, 16 zones, trees, 5 rock variants w/ pitch/roll, buildings, wells, 3 updrafts + grand chests, pickups (`TOOL_GLIDER`), wildlife, NPCs + Giants, `cutGrid`. |
| `src/mesh_gen.hpp`, `src/mesh_gen.cpp` | Procedural smooth meshes (`MESH_COUNT = 133`), `Vertex` = 48 bytes, in-place `rebuildRealmTerrainAndWater`. |
| `src/renderer.hpp`, `src/renderer.cpp` | Frustum culling, counting-sorted instanced batches, feathered 2-ring grass streaming (up to 30,000 tufts), volcano smoke/embers, sunbeam pollen motes. |
| `src/shaders.hpp` | All GLSL ES 3.00 shaders (`kShadow*`, `kWorld*`, `kGrass*`, `kWater*`, `kSky*`, `kParticle*`, `kPost*` incl. 9-tap PCF, SSAO, volumetric god rays, realm tint & cave glow). |
| `src/game.hpp`, `src/game.cpp` | Core loop, 3-stage knee-bending wake-up, articulated 2-segment knight + Verlet cape solver, Hang Glider, dual-realm cave transition, movement/riding (`+60`), tools, chests, bag stacking, NPC/Giant patrol & waves, prompts, audio queue. |
| `src/exports.cpp` | C ABI Wasm exports (`get_world_mesh_version`, `get_dynamic_cape_mesh_id`), `#ifdef __wasm__` `memcpy`/`memset`/`memmove`/`strlen`, raw zero-init static arenas & state storage. |
| `src/tests/test_native.cpp` | Native C++ unit test suite (**18 tests** covering world invariants, 40 solid meshes outward winding, BotW riding, Twin Peaks, Giants, Hang Glider, Verlet cape collision, dual-realm cave transition). |
| `web/index.html` | Swedish UI markup, overlays, modals, Realm pill, Glider pill, inline SVG favicon. |
| `web/style.css` | Styling for frosted menus, HUD, Realm/Glider pills, bag grid, rebind table, error box. |
| `web/gpu_driver.js` | Thin WebGL2 driver executing C++ render streams (dynamic `MESH_KNIGHT_CAPE` upload before shadow pass, `worldMeshVersion` terrain/water re-upload, shadow pass, scene FBO w/ `DEPTH_COMPONENT24` texture, SSAO/god-ray/bloom/ACES post pass). |
| `web/input.js` | Unified Keyboard/Mouse/Gamepad input, rebinding UI, `localStorage`. |
| `web/audio.js` | Procedural Web Audio API soundscape (wind + birdsong + Lydian harp + 24 SFX events incl. glider & realm shift). |
| `web/main.js` | Wasm loader (base64 inline or `fetch('game.wasm')`), 364-byte HUD sync, bag/zone DOM sync, Firefox/Chrome `showError` with CSP detection. |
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

# 3. Compile and run all 18 native C++ unit tests
make test

# 4. Syntax-check JS modules
node --check web/main.js && node --check web/gpu_driver.js && node --check web/input.js && node --check web/audio.js

# 5. Verify zero unexpected Wasm imports (must print: imports: [])
node -e 'const fs=require("fs");const m=new WebAssembly.Module(fs.readFileSync("dist/game.wasm"));console.log("imports:",WebAssembly.Module.imports(m));'
```

To verify visually in a browser, serve `dist/` over a normal HTTP server (e.g. `python3 -m http.server 8765 --directory dist`) and check console output for zero JS/Wasm/WebGL2 errors or warnings.

## 5. Renderer & Wasm ABI Contract
- **Zero-copy Wasm buffers** (linear memory: initial 96 MB, max 256 MB, stack 1 MB):
  - `FrameUniforms`: **80 floats** (320 bytes, `static_assert` in `src/renderer.hpp`) — read via `new Float32Array(mem, uPtr, 80)` in `web/gpu_driver.js` (`sunScreen[4]` at 72..75, `realmBlend` at 76, `caveFactor` at 77).
  - `Vertex`: **48 bytes** (`static_assert` in `src/mesh_gen.hpp`), `MESH_COUNT = 133`.
  - Dynamic GPU uploads (`gl.DYNAMIC_DRAW` + `bufferSubData`): `MESH_KNIGHT_CAPE` (`130`, uploaded before shadow pass so cape casts real-time shadows), and terrain/water/updraft meshes (`0..67`, `116`) re-uploaded whenever `get_world_mesh_version()` changes.
  - `InstanceData`: **80 bytes** (`mat4` + `vec4 tint`), max `4096`.
  - `GrassInstance`: **32 bytes**, max `30000` (mesh id `113`).
  - `ParticleInstance`: **32 bytes**, max `1600` (mesh id `114`).
  - `BagSlot`: **8 bytes** (`kind`, `colorId`, `flags`, `count`).
  - `HudSnapshot`: **364 bytes** (`static_assert` in `src/game.hpp`). Byte offsets hardcoded in `web/main.js` (`mountSpurs..mountGait` at `320..344`, `hasGlider` at `348`, `gliding` at `352`, `currentRealm` at `356`, `inCave` at `360`). Always update `web/main.js` whenever `HudSnapshot` changes!
- **3-Pass WebGL2 Pipeline** (`web/gpu_driver.js` + `src/shaders.hpp`):
  1. **Shadow Pass**: `2048 × 2048` `DEPTH_COMPONENT24` shadow map (`shadowFbo`, 9-tap PCF).
  2. **Main Scene Pass**: `sceneFbo` (`RGBA16F` via `EXT_color_buffer_float` with automatic `RGBA8` fallback) + readable `DEPTH_COMPONENT24` `sceneDepthTex`. Draws sky dome → terrain chunks (`0..63`) → instanced objects → double-sided feathered grass/wildflowers (`113`) → blended water/waterfall/updraft ribbons (`64, 65, 66, 67, 116`) → soft particles (`114`).
  3. **Post-Process Pass (`kPostFS`)**: Real depth-buffer SSAO (`4 / 6 / 10` taps for `Låg / Medel / Hög`, early-out at `165m`, cool-indigo tint) → screen-space volumetric **god rays** (`8 / 14` taps) → 5-tap highlight bloom → ACES tone mapping → gamma `2.2` → saturation/cozy vignette → `uWakeFade`.
- **Shader IDs** (`get_shader(id)` in `src/exports.cpp`): `0..15`.

## 6. Critical Pitfalls — Do Not Regress
1. **No static C++ objects with non-trivial constructors in Wasm**: Adding `.init_array` entries causes `lld-18` with `-Wl,--no-entry` to wrap exported functions with `__wasm_call_ctors()`, which silently **wipes global game state on every export call**. Keep raw `alignas(...) static uint8_t` storage initialized inside `game_init()` (in `src/exports.cpp`) and keep `-Wl,--stack-first` in `build.sh`.
2. **Keep non-inline `extern "C"` `memcpy`/`memset`/`memmove`/`strlen`** in `src/exports.cpp` under `#ifdef __wasm__` (with `-fno-builtin-memcpy -fno-builtin-memset -fno-builtin-strlen` in `build.sh` so `clang-21` / `wasm-ld-21` never emits undefined `strlen` imports) and never re-add `-Wl,--allow-undefined`. `WebAssembly.Module.imports` must stay `[]`.
3. **Sync ABI offsets on both sides**: Any field added/reordered in `HudSnapshot` or `FrameUniforms` must be mirrored in `web/main.js` and `web/gpu_driver.js`.
4. **Pause menu state sync**: `GameState::setMode()` and `GameState::startNewGame()` must update `hud.mode` immediately because `GameState::update()` returns early when `mode == MODE_PAUSED`.
5. **WebGL2 SSAO & Firefox compatibility**:
   - `sceneDepthTex` must remain a `TEXTURE_2D` (`DEPTH_COMPONENT24`, `NEAREST`, `CLAMP_TO_EDGE`), **not** a renderbuffer.
   - Keep `gl.checkFramebufferStatus` fallback from `RGBA16F` to `RGBA8`.
   - Keep unbinding `TEXTURE1` and `TEXTURE0` at the end of `render()` to prevent Firefox texture feedback-loop warnings on the next frame.
   - Keep `showError()` in `web/main.js` displaying `err.name` and `err.message` (Firefox omits them from `err.stack`).
6. **CSP Sandbox Limitation**: Built-in chat HTML preview iframes (`blob:https://*.scf.usercontent.goog/...`) block `WebAssembly.instantiate` via Content-Security-Policy (no `'wasm-unsafe-eval'`). Always test and play by opening `dist/roaming_standalone.html` directly in Firefox/Chrome, serving over HTTP, or using GitHub Pages.
7. **Software WebGL2 performance**: Keep SSAO tap counts lean (`4 / 6 / 10`) and omit full-screen `backdrop-filter` on `.menu-backdrop` so software rendering and headless captures do not time out.
8. **Asset cleanup**: Keep inline SVG favicon in `web/index.html` to avoid `/favicon.ico` 404 console errors.

## 7. Current Status
- All core gameplay features and the full 12-point world/visual/physics overhaul are implemented and passing tests (`game.wasm`: 438 KB, `roaming_standalone.html`: 679 KB, `imports: []`, `permArena`: `12.24 / 48.0 MB`).
- **Current Test Suite**: **18/18** native C++ tests (`make test`), including Test #12 (**40** solid meshes outward winding & positive volume), Test #13 (BotW horse taming, spurs, whistle), Test #14 (Twin Peaks: Everest `106 m` vs Volcano rim `61.7 m` / crater `36.0 m`), Test #15 (5 peaceful patrolling Giants), Test #16 (Hang Glider pickup/deploy/updraft lift/auto-fold), Test #17 (Verlet cloth cape collision), and Test #18 (dual-realm `Tvillinggrottan` transition `0 → Glöddalen → 0` with `0 B` allocation).
- **Controls**: `C`/`L3` **toggles** sneak/crouch (auto-stands on sprint/jump/mount; **never bind `Ctrl` in browsers because `Ctrl+W` closes the tab!**); `F` mount/dismount; `E` (or `Space` while bucking) soothe/tame wild mount or pat bonded mount; `Shift` triggers golden spur burst (3 spurs recharge); `G`/`D-pad Down` whistles to summon the last tamed mount; `Space` in mid-air toggles Hang Glider once collected at *Everesttoppen*.
- Note on `tools/make_standalone.py`: Strips lines starting with `import ` or `export ` — keep module imports/exports at the start of single lines in `web/*.js` so bundling continues to work cleanly.

## 8. Potential Next Extensions
- Save/load game progress (bag, opened chests, cut grass, discovered zones per realm, Hang Glider) to `localStorage`.
- Interactive minimap / compass HUD showing discovered zones, `Tvillinggrottan`, nearby updrafts, and cottages.
- Day/night cycle or dynamic weather (gentle rain, fireflies intensifying at dusk).
- Additional mount types, NPC/Giant mini-quests/riddles, or a second cave leading to an icy fjord realm.
