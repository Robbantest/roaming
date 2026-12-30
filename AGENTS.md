# AGENTS.md — Roaming

Handover guide for future agent sessions working on **Roaming**. Read this before making edits so you understand the architecture, user requirements, build commands, and hard-won pitfalls that must not regress.

## 1. Project Overview
- **Name**: *Roaming* (Swedish UI & prose)
- **Genre**: Peaceful 3D open-world third-person adventure/exploration game (no enemies)
- **Stack**: Freestanding **C++20 → WebAssembly (`wasm32`)** compiled directly with `clang++` + `wasm-ld` (zero Emscripten) + custom renderer exporting zero-copy buffers to a thin **WebGL2** host in `web/`
- **Target Browsers**: Firefox and Chrome (fast build time ~2–3s, high performance & painterly visuals)

## 2. Non-Negotiable Game & Visual Requirements
- **World (`960 × 960 m`)**: Rolling hilly terrain with *Tvillingtopparna* (Dueling Peaks), meadows, forests, river/rapids, waterfall, marsh, mountain mine, cottages, wells, bridges, ruins, mossy ancient relic, winding sunlit ochre trails, and **14 named Swedish discovery zones**.
- **Art Direction**: Smooth sculpted **Zelda: Breath of the Wild** painterly look, rose-apricot/slate-blue sky and clouds, dramatic moving cloud shadows, 9-tier dark alpine pines, valley mist banks, fireflies, vivid double-blossom wildflowers, dense **Gladiator**-style swaying golden-emerald grass waves, and real **depth-buffer Screen-Space Ambient Occlusion (SSAO)**.
- **Opening Scene**: Knight wakes up from a nap under the great oak on *Solängskullen*. Camera and knight face **west (`-X`, ~90° left: `camYaw = HALF_PI`, `playerYaw = -HALF_PI`)** so the oak trunk does not block the camera.
- **Third-Person Knight**: **Strictly NO visible backpack mesh** on the 3D knight model.
- **Unlimited Stacking Bag (`Ryggsäck`)**: Opened easily (`B` / `Tab` / controller `Y` / HUD button), unlimited capacity, automatically stacks identical items and same-color items in the same slot.
- **Treasure Chests & Updrafts**:
  - Hidden and buried chests (1st click/interact digs them out, 2nd opens them) containing colored crystals, pinecones, jewelry, and curios.
  - **3 faintly glittering slow rising updrafts (`uppåtvindar`)** replaced the earlier 3 golden spire towers (`updraftCount == 3`, `towerCount == 0`). At the bottom of each updraft sits a **larger (`1.72×`) gold-sparking grand treasure chest**.
- **Wildlife & Riding**: Horses, wolves, bears, frogs (streams/marsh), butterflies (meadows/gardens/glades). Horses, wolves, and bears are mountable and grant exact **`+60` movement speed** (`100` → `160`).
- **No Enemies & Friendly NPCs**: Gnomes, humans, and trolls near cottages/landmarks wave and greet the knight in Swedish on approach.
- **Tools**:
  - **Axe (`Yxa`)**: Chops down trees (fall animation → stump + pinecone).
  - **Sword (`Svärd`)**: Slashes tall grass down into the persistent `cutGrid` (`256 × 256` covering `512 × 512 m` center).
  - **Mug (`Mugg`)**: Fill at wells or clear water sources, then drink (must be refilled before drinking again).
- **Controls & Menus**: Simple Keyboard + Mouse **and** Gamepad/Controller support, rebindable in both Main Menu and Pause Menu (`Esc` / `Start`). Bindings persist in `localStorage` under `roaming_controls_v1`.

## 3. Directory & File Map
| Path | Purpose |
| --- | --- |
| `build.sh` | Parallel freestanding `clang++ --target=wasm32 -std=c++20 -O2 -nostdlib` build → `dist/game.wasm` and copies `web/*` into `dist/`. |
| `Makefile` | Targets: `wasm` (default), `test` (native C++20 unit tests), `standalone` (single-file HTML), `clean`. |
| `tools/make_standalone.py` | Inlines `style.css`, JS modules (stripping `import`/`export`), and base64-encoded `dist/game.wasm` into `dist/roaming_standalone.html`. |
| `src/core.hpp` | Arenas, `GrowArray`, RNG, export macro, core helpers. |
| `src/math.hpp` | Vec/Mat/Quat/Frustum math (no libc dependency). |
| `src/world_gen.hpp`, `src/world_gen.cpp` | Analytic heightfield, rivers/waterfall/lagoon/marsh, trails, biomes, 14 zones, trees, rocks, buildings, wells, 3 updrafts + grand chests, regular/buried chests, pickups, animals, NPCs, `cutGrid`. |
| `src/mesh_gen.hpp`, `src/mesh_gen.cpp` | Procedural smooth meshes (`MESH_COUNT = 119`), `Vertex` = 48 bytes. |
| `src/renderer.hpp`, `src/renderer.cpp` | Frustum culling, counting-sorted instanced batches, 2-ring concentric grass streaming (up to 30,000 tufts), particle simulation. |
| `src/shaders.hpp` | All GLSL ES 3.00 shaders (`kShadow*`, `kWorld*`, `kGrass*`, `kWater*`, `kSky*`, `kParticle*`, `kPost*` incl. SSAO). |
| `src/game.hpp`, `src/game.cpp` | Core loop, wake-up intro, movement/riding (`+60`), tools, chests, bag stacking, NPC waves, prompts, discovery banners, audio queue. |
| `src/exports.cpp` | C ABI Wasm exports, `#ifdef __wasm__` `memcpy`/`memset`/`memmove`, raw zero-init static arenas & state storage. |
| `src/tests/test_native.cpp` | Native C++ unit test suite (11 tests covering world invariants, updrafts/no towers, riding `+60`, tools, bag stacking, digging/opening chests, discovery zones). |
| `web/index.html` | Swedish UI markup, overlays, modals, inline SVG favicon. |
| `web/style.css` | Styling for frosted menus, HUD, bag grid, rebind table, error box. |
| `web/gpu_driver.js` | Thin WebGL2 driver executing C++ render streams (shadow pass, scene FBO w/ `DEPTH_COMPONENT24` texture, SSAO/bloom/ACES post pass). |
| `web/input.js` | Unified Keyboard/Mouse/Gamepad input, rebinding UI, `localStorage`. |
| `web/audio.js` | Procedural Web Audio API soundscape (wind + 18 SFX events). |
| `web/main.js` | Wasm loader (base64 inline or `fetch('game.wasm')`), HUD/bag/zone DOM sync, Firefox/Chrome `showError` with CSP detection. |
| `dist/` | Built web deliverables (`game.wasm`, `index.html`, `roaming_standalone.html`, JS/CSS). `dist/.obj/` and `dist/test_native` are gitignored. |
| `.github/workflows/pages.yml` | CI workflow that installs `clang` + `lld`, builds Wasm + standalone HTML, and deploys `./dist` to GitHub Pages. |

## 4. Build, Test & Verification Commands
Prerequisites on Ubuntu/Debian: `clang++` (18+), `lld` (`wasm-ld`), `python3`, `node` (for syntax checks). If `wasm-ld` is missing: `sudo apt-get install -y lld`.

```bash
# 1. Compile C++20 -> dist/game.wasm (~2-3s) & copy web/* to dist/
./build.sh

# 2. Build standalone single-file HTML (dist/roaming_standalone.html)
python3 tools/make_standalone.py
# Or both together: make standalone

# 3. Compile and run all 11 native C++ unit tests
make test

# 4. Syntax-check JS modules
node --check web/main.js && node --check web/gpu_driver.js && node --check web/input.js && node --check web/audio.js

# 5. Verify zero unexpected Wasm imports (must print: imports: [])
node -e 'const fs=require("fs");const m=new WebAssembly.Module(fs.readFileSync("dist/game.wasm"));console.log("imports:",WebAssembly.Module.imports(m));'
```

To verify visually in a browser, serve `dist/` over a normal HTTP server (e.g. `python3 -m http.server 8765 --directory dist`) and check console output for zero JS/Wasm/WebGL2 errors or warnings.

## 5. Renderer & Wasm ABI Contract
- **Zero-copy Wasm buffers** (linear memory: initial 96 MB, max 256 MB, stack 1 MB):
  - `FrameUniforms`: **72 floats** (288 bytes) — read via `new Float32Array(mem, uPtr, 72)` in `web/gpu_driver.js`.
  - `Vertex`: **48 bytes** (`static_assert` in `src/mesh_gen.hpp`), `MESH_COUNT = 119`.
  - `InstanceData`: **80 bytes** (`mat4` + `vec4 tint`), max `4096`.
  - `GrassInstance`: **32 bytes**, max `30000` (mesh id `113`).
  - `ParticleInstance`: **32 bytes**, max `1600` (mesh id `114`).
  - `BagSlot`: **8 bytes** (`kind`, `colorId`, `flags`, `count`).
  - `HudSnapshot`: byte offsets are hardcoded in `web/main.js` (e.g. `wakeProgress` is at byte `88`). Always update `web/main.js` whenever `HudSnapshot` changes!
- **3-Pass WebGL2 Pipeline** (`web/gpu_driver.js` + `src/shaders.hpp`):
  1. **Shadow Pass**: `2048 × 2048` `DEPTH_COMPONENT24` shadow map (`shadowFbo`).
  2. **Main Scene Pass**: `sceneFbo` (`RGBA16F` via `EXT_color_buffer_float` with automatic `RGBA8` fallback) + readable `DEPTH_COMPONENT24` `sceneDepthTex`. Draws sky dome → terrain chunks (`0..63`) → instanced objects → double-sided grass/wildflowers (`113`) → blended water/waterfall/updraft ribbons (`64, 65, 66, 67, 116`) → soft particles (`114`).
  3. **Post-Process Pass (`kPostFS`)**: Real depth-buffer SSAO (`4 / 6 / 10` taps for `Låg / Medel / Hög`, early-out at `155m`, tinted cool slate-blue) → 5-tap highlight bloom → ACES tone mapping → gamma `2.2` → saturation/vignette → `uWakeFade`.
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
7. **Software WebGL2 performance**: Keep SSAO tap counts lean (`4 / 6 / 10` with `155m` cutoff) so software rendering and headless captures do not time out. (Note: `backdrop-filter` on the main menu card can slow software screenshot capture in SwiftShader, though gameplay captures cleanly.)
8. **Asset cleanup**: Keep inline SVG favicon in `web/index.html` to avoid `/favicon.ico` 404 console errors.

## 7. Current Status
- All core gameplay features, Zelda/Gladiator visual overhaul, western camera rotation (`~90°` left), real depth-buffer SSAO, 3 updrafts + gold-sparking grand chests, Firefox/CSP error handling, and `sceneDepthTex` + texture-unbind fixes are implemented and verified.
- **Current Test Suite**: **13/13** native C++ tests (`make test`), including Test #12 (100% outward triangle winding & positive signed volume on solid meshes, >0.90 & positive volume on radial-normal foliage) and Test #13 (BotW horse taming, 3 golden spurs `3->2`, and whistle summon).
- **BotW Riding Controls**: `C`/`L3` **toggles** sneak/crouch (auto-stands on sprint/jump/mount; **never bind `Ctrl` in browsers because `Ctrl+W` closes the tab!**); `F` mount/dismount; `E` (or `Space` while bucking) soothe/tame wild mount or pat bonded mount; `Shift` triggers golden spur burst (3 spurs recharge); `G`/`D-pad Down` whistles to summon the last tamed mount. `HudSnapshot` appended fields live at byte offsets `320..344` (`mountSpurs`, `mountTamed`, `sneaking`, `hasTamedMount`, `tameProgress`, `spurCharge`, `mountGait`).
- Note on `tools/make_standalone.py`: Strips lines starting with `import ` or `export ` — keep module imports/exports at the start of single lines in `web/*.js` so bundling continues to work cleanly.

## 8. Potential Next Extensions
- Save/load game progress (bag, opened chests, cut grass, discovered zones) to `localStorage`.
- Interactive minimap / compass HUD showing discovered zones, nearby updrafts, and cottages.
- Day/night cycle or dynamic weather (gentle rain, fireflies intensifying at dusk).
- Additional mount types, NPC mini-quests/riddles, or gliding inside the 3 rising updrafts (`uppåtvindar`).
