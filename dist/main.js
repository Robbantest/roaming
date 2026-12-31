import { GLB_SLOTS } from './gltf_loader.js';
import { GpuDriver } from './gpu_driver.js';
import { InputManager, prettyKey, prettyPad } from './input.js';
import { SoundEngine } from './audio.js';

const COLOR_HEX = {
  0: '#94a3b8', 1: '#ef4444', 2: '#3b82f6', 3: '#22c55e', 4: '#a855f7',
  5: '#eab308', 6: '#06b6d4', 7: '#ec4899', 8: '#92400e', 9: '#cbd5e1'
};
const ITEM_ICON = {
  1: '💎', 2: '🌲', 3: '💍', 4: '✨', 5: '⚔️', 6: '🪓', 7: '🍺', 8: '🪂', 9: '🐟'
};

const $ = (id) => document.getElementById(id);

function showError(err) {
  const box = $('error-box');
  const header = err?.name && err?.message ? `${err.name}: ${err.message}` : String(err);
  const stack = err?.stack ? String(err.stack) : '';
  let text = stack && stack.startsWith(header) ? stack : (stack ? `${header}\n${stack}` : header);
  const isBlob = location.protocol === 'blob:';
  if (/csp|content security policy|wasm|unsafe-eval|compileerror/i.test(header) || (isBlob && /boot@/i.test(stack))) {
    text += '\n\nTips: Förhandsvisningen i chatten blockerar WebAssembly av säkerhetsskäl (CSP). Ladda ner roaming_standalone.html och öppna den direkt i Firefox eller Chrome (eller kör via webbserver/GitHub Pages).';
  }
  box.textContent = 'Kunde inte starta spelet:\n' + text;
  box.classList.remove('hidden');
  console.error(err);
}

async function loadWasmBytes() {
  if (window.__WASM_BASE64__) {
    const bin = atob(window.__WASM_BASE64__);
    const bytes = new Uint8Array(bin.length);
    for (let i = 0; i < bin.length; ++i) bytes[i] = bin.charCodeAt(i);
    return bytes;
  }
  const resp = await fetch('game.wasm');
  if (!resp.ok) throw new Error(`HTTP ${resp.status} när game.wasm hämtades`);
  return new Uint8Array(await resp.arrayBuffer());
}

function makeCStrReader(wasm) {
  const dec = new TextDecoder('utf-8');
  return (ptr) => {
    if (!ptr) return '';
    const bytes = new Uint8Array(wasm.memory.buffer);
    let end = ptr;
    while (end < bytes.length && bytes[end] !== 0) ++end;
    return dec.decode(bytes.subarray(ptr, end));
  };
}

function readFixedCStr(bytes, offset, maxLen) {
  let end = offset;
  const limit = offset + maxLen;
  while (end < limit && bytes[end] !== 0) ++end;
  return new TextDecoder('utf-8').decode(bytes.subarray(offset, end));
}

async function boot() {
  const canvas = $('gl-canvas');
  const wasmBytes = await loadWasmBytes();
  const { instance } = await WebAssembly.instantiate(wasmBytes, { env: {} });
  const wasm = instance.exports;
  const readCStr = makeCStrReader(wasm);

  wasm.game_init();

  const gpu = new GpuDriver(canvas, wasm, readCStr);
  const sound = new SoundEngine();

  let quality = 1;
  let mode = 0; // 0=main, 1=wakeup, 2=playing, 3=paused
  let bagOpen = false;
  let modalOpen = null; // 'controls' | 'graphics' | 'zones' | null
  let returnToMenu = 'main';

  const setQuality = (q) => {
    quality = q;
    wasm.game_set_quality(q);
    document.querySelectorAll('.quality-opt').forEach((b) => {
      b.classList.toggle('active', Number(b.dataset.quality) === q);
    });
  };

  const syncOverlays = () => {
    $('main-menu').classList.toggle('hidden', mode !== 0 || modalOpen !== null);
    $('pause-menu').classList.toggle('hidden', mode !== 3 || modalOpen !== null);
    $('controls-modal').classList.toggle('hidden', modalOpen !== 'controls');
    $('graphics-modal').classList.toggle('hidden', modalOpen !== 'graphics');
    $('zones-modal').classList.toggle('hidden', modalOpen !== 'zones');
    $('bag-modal').classList.toggle('hidden', !bagOpen);
    $('hud').classList.toggle('hidden', mode === 0 || mode === 3);
  };

  const FISH_NAME_BY_COLOR = {
    1: 'Fjällröding',
    2: 'Safirkarp',
    3: 'Abborre',
    4: 'Glödfisk',
    5: 'Guldgädda',
    8: 'Bäcköring',
    9: 'Silversik'
  };

  const renderBag = () => {
    const grid = $('bag-grid');
    grid.innerHTML = '';
    const count = wasm.get_bag_count();
    const ptr = wasm.get_bag_ptr();
    const view = new DataView(wasm.memory.buffer, ptr, count * 8);
    let total = 0;
    let toolsTotal = 0;
    let treasuresTotal = 0;
    let fishTotal = 0;

    if (count === 0) {
      const empty = document.createElement('div');
      empty.className = 'bag-empty';
      empty.textContent = 'Ryggsäcken är tom ännu. Leta efter gömda skattkistor, fiskebryggor och verktyg!';
      grid.appendChild(empty);
    } else {
      for (let i = 0; i < count; ++i) {
        const kind = view.getUint8(i * 8 + 0);
        const col = view.getUint8(i * 8 + 1);
        const flags = view.getUint16(i * 8 + 2, true);
        const stack = view.getUint32(i * 8 + 4, true);
        total += stack;
        if (kind >= 5 && kind <= 8) toolsTotal += stack;
        else if (kind === 9) fishTotal += stack;
        else treasuresTotal += stack;

        const el = document.createElement('div');
        el.className = 'bag-slot';
        let name = readCStr(wasm.get_item_name(kind));
        const colName = readCStr(wasm.get_color_name(col));
        const hex = COLOR_HEX[col] || '#c9a356';
        el.style.setProperty('--slot-accent', hex);
        const icon = ITEM_ICON[kind] || '✨';
        let sub = colName;
        if (kind === 7) sub = (flags & 1) ? 'Fylld med vatten' : 'Tom (fyll vid brunn)';
        else if (kind === 9) {
          name = FISH_NAME_BY_COLOR[col] || 'Fisk';
          sub = 'Fångad fisk';
        }

        el.innerHTML = `
          <span class="stack-count">×${stack}</span>
          <div class="item-orb" style="background: radial-gradient(circle at 35% 30%, ${hex}55, rgba(12, 11, 10, 0.90) 78%); box-shadow: inset 0 0 12px ${hex}44, 0 2px 8px rgba(0,0,0,0.55); border-color: ${hex}88;">${icon}</div>
          <div class="item-name">${name}</div>
          <div class="item-color">${sub}</div>
        `;
        if (kind === 5 || kind === 6 || kind === 7) {
          el.classList.add('equippable');
          el.title = 'Klicka för att utrusta';
          el.addEventListener('click', () => {
            const toolId = kind === 5 ? 1 : (kind === 6 ? 2 : 3);
            wasm.game_equip_tool(toolId);
            bagOpen = false;
            syncOverlays();
          });
        }
        grid.appendChild(el);
      }
    }
    if ($('bag-cat-tools')) $('bag-cat-tools').textContent = String(toolsTotal);
    if ($('bag-cat-treasure')) $('bag-cat-treasure').textContent = String(treasuresTotal);
    if ($('bag-cat-fish')) $('bag-cat-fish').textContent = String(fishTotal);
    $('bag-stats').textContent = `${count} olika högar • ${total} föremål totalt`;
  };

  const renderZones = () => {
    const list = $('zones-list');
    list.innerHTML = '';
    const n = wasm.get_zone_count();
    for (let i = 0; i < n; ++i) {
      const found = !!wasm.get_zone_discovered(i);
      const item = document.createElement('div');
      item.className = `zone-item ${found ? 'found' : ''}`;
      item.innerHTML = found
        ? `✓ <strong>${readCStr(wasm.get_zone_name(i))}</strong><small>${readCStr(wasm.get_zone_subtitle(i))}</small>`
        : `• <strong>Oupptäckt område</strong><small>Utforska världen för att hitta platsen</small>`;
      list.appendChild(item);
    }
  };

  const renderRebindTable = () => {
    const tbody = $('rebind-tbody');
    tbody.innerHTML = '';
    for (const [action, b] of Object.entries(input.bindings)) {
      const tr = document.createElement('tr');
      const keyBtn = document.createElement('button');
      keyBtn.className = 'bind-btn';
      keyBtn.textContent = prettyKey(b.key);
      keyBtn.addEventListener('click', () => {
        document.querySelectorAll('.bind-btn.listening').forEach((x) => x.classList.remove('listening'));
        keyBtn.classList.add('listening');
        keyBtn.textContent = 'Tryck tangent...';
        input.startRebind(action, 'key', () => renderRebindTable());
      });

      const padBtn = document.createElement('button');
      padBtn.className = 'bind-btn';
      padBtn.textContent = prettyPad(b.pad);
      padBtn.addEventListener('click', () => {
        document.querySelectorAll('.bind-btn.listening').forEach((x) => x.classList.remove('listening'));
        padBtn.classList.add('listening');
        padBtn.textContent = 'Tryck knapp...';
        input.startRebind(action, 'pad', () => renderRebindTable());
      });

      tr.innerHTML = `<td>${b.label}</td><td></td><td></td>`;
      tr.children[1].appendChild(keyBtn);
      tr.children[2].appendChild(padBtn);
      tbody.appendChild(tr);
    }
  };

  const togglePause = () => {
    sound.unlock();
    if (input.rebindTarget) {
      input.cancelRebind();
      renderRebindTable();
      return;
    }
    if (modalOpen) {
      modalOpen = null;
      syncOverlays();
      return;
    }
    if (bagOpen) {
      bagOpen = false;
      syncOverlays();
      return;
    }
    if (mode === 2 || mode === 1) {
      mode = 3;
      wasm.game_set_mode(3);
      if (document.pointerLockElement === canvas) document.exitPointerLock();
      syncOverlays();
    } else if (mode === 3) {
      mode = 2;
      wasm.game_set_mode(2);
      syncOverlays();
    }
  };

  const toggleBag = () => {
    if (mode !== 2 || modalOpen) return;
    sound.unlock();
    sound.playUi('bag');
    bagOpen = !bagOpen;
    if (bagOpen) {
      if (document.pointerLockElement === canvas) document.exitPointerLock();
      renderBag();
    }
    syncOverlays();
  };

  const input = new InputManager(canvas, {
    onPauseToggle: togglePause,
    onBagToggle: toggleBag,
    onEquipTool: (t) => wasm.game_equip_tool(t),
    onClickRay: (ndcX, ndcY) => {
      sound.unlock();
      if (mode === 2 && !bagOpen && !modalOpen) {
        wasm.game_click_ray(ndcX, ndcY);
      }
    }
  });

  // UI Button click ember-pulse animation
  document.addEventListener('click', (ev) => {
    const b = ev.target && ev.target.closest ? ev.target.closest('.btn, .bag-btn') : null;
    if (!b) return;
    b.classList.remove('btn-clicked');
    void b.offsetWidth;
    b.classList.add('btn-clicked');
    setTimeout(() => b.classList.remove('btn-clicked'), 320);
  });

  // UI Button wiring
  $('btn-start').addEventListener('click', () => {
    sound.unlock();
    wasm.game_start_new();
    mode = 1;
    bagOpen = false;
    modalOpen = null;
    syncOverlays();
  });
  $('btn-resume').addEventListener('click', () => {
    sound.unlock();
    mode = 2;
    wasm.game_set_mode(2);
    syncOverlays();
  });
  $('btn-main-controls').addEventListener('click', () => { returnToMenu = 'main'; modalOpen = 'controls'; renderRebindTable(); syncOverlays(); });
  $('btn-pause-controls').addEventListener('click', () => { returnToMenu = 'pause'; modalOpen = 'controls'; renderRebindTable(); syncOverlays(); });
  $('btn-close-controls').addEventListener('click', () => { input.cancelRebind(); modalOpen = null; syncOverlays(); });
  $('btn-save-controls').addEventListener('click', () => { input.cancelRebind(); modalOpen = null; syncOverlays(); });
  $('btn-reset-controls').addEventListener('click', () => { input.resetDefaults(); renderRebindTable(); });

  $('opt-mouse-sens').addEventListener('input', (e) => {
    input.settings.mouseSens = Number(e.target.value);
    $('val-mouse-sens').textContent = input.settings.mouseSens.toFixed(1);
    input.save();
  });
  $('opt-pad-sens').addEventListener('input', (e) => {
    input.settings.padSens = Number(e.target.value);
    $('val-pad-sens').textContent = input.settings.padSens.toFixed(1);
    input.save();
  });
  $('opt-invert-y').addEventListener('change', (e) => { input.settings.invertY = e.target.checked; input.save(); });
  $('opt-mute').addEventListener('change', (e) => { sound.unlock(); sound.setMuted(e.target.checked); });

  $('btn-main-graphics').addEventListener('click', () => { modalOpen = 'graphics'; syncOverlays(); });
  $('btn-pause-graphics').addEventListener('click', () => { modalOpen = 'graphics'; syncOverlays(); });
  $('btn-close-graphics').addEventListener('click', () => { modalOpen = null; syncOverlays(); });
  $('btn-done-graphics').addEventListener('click', () => { modalOpen = null; syncOverlays(); });
  document.querySelectorAll('.quality-opt').forEach((btn) => {
    btn.addEventListener('click', () => setQuality(Number(btn.dataset.quality)));
  });

  // Live glTF 2.0 / .glb model importer in graphics modal
  const glbSelect = $('glb-slot-select');
  const glbInput = $('glb-file-input');
  const glbStatus = $('glb-status');
  if (glbSelect) {
    glbSelect.innerHTML = GLB_SLOTS.map((s) => `<option value="${s.id}">${s.label} (#${s.id})</option>`).join('');
  }
  const getSelectedGlbSlot = () => {
    const id = Number(glbSelect?.value);
    return GLB_SLOTS.find((s) => s.id === id) || GLB_SLOTS[0];
  };
  $('btn-import-glb')?.addEventListener('click', async () => {
    const file = glbInput?.files?.[0];
    if (!file) {
      if (glbStatus) glbStatus.textContent = 'Välj först en .glb-fil.';
      return;
    }
    const slot = getSelectedGlbSlot();
    try {
      const buf = await file.arrayBuffer();
      const parsed = gpu.replaceMeshFromGlb(slot.id, buf, {
        targetHeight: slot.targetHeight,
        defaultMat: slot.defaultMat,
        centerXZ: true,
        groundToZero: true,
      });
      if (glbStatus) glbStatus.textContent = `Laddade "${file.name}" → ${slot.label} (${parsed.vertCount} hörn, ${Math.round(parsed.indexCount / 3)} tri).`;
    } catch (err) {
      if (glbStatus) glbStatus.textContent = `Fel: ${err?.message || err}`;
    }
  });
  $('btn-reset-glb')?.addEventListener('click', () => {
    const slot = getSelectedGlbSlot();
    const ok = gpu.restoreDefaultMesh(slot.id);
    if (glbStatus) glbStatus.textContent = ok ? `Återställde ${slot.label} till standardmodellen.` : `${slot.label} använder redan standardmodellen.`;
  });

  $('btn-pause-zones').addEventListener('click', () => { renderZones(); modalOpen = 'zones'; syncOverlays(); });
  $('btn-close-zones').addEventListener('click', () => { modalOpen = null; syncOverlays(); });
  $('btn-done-zones').addEventListener('click', () => { modalOpen = null; syncOverlays(); });

  $('btn-respawn').addEventListener('click', () => {
    wasm.game_respawn_hilltop();
    mode = 2;
    wasm.game_set_mode(2);
    syncOverlays();
  });
  $('btn-to-main').addEventListener('click', () => {
    mode = 0;
    wasm.game_set_mode(0);
    syncOverlays();
  });

  $('btn-open-bag').addEventListener('click', toggleBag);
  $('btn-close-bag').addEventListener('click', () => { bagOpen = false; syncOverlays(); });
  $('btn-done-bag').addEventListener('click', () => { bagOpen = false; syncOverlays(); });

  document.querySelectorAll('.tool-slot').forEach((el) => {
    el.addEventListener('click', () => { wasm.game_equip_tool(Number(el.dataset.tool)); });
  });

  $('btn-orbit-hint').addEventListener('click', () => {
    if (canvas.requestPointerLock) canvas.requestPointerLock();
  });

  // Protect against accidental Ctrl+W closing the tab while playing
  window.addEventListener('beforeunload', (e) => {
    if (mode === 2) {
      e.preventDefault();
      e.returnValue = '';
    }
  });

  // Subtle click sound for all menu/modal buttons
  document.addEventListener('click', (e) => {
    if (e.target.closest('.btn, .icon-btn, .quality-opt, .tool-slot')) {
      sound.unlock();
      sound.playUi('click');
    }
  });

  // Sync control sliders with loaded values
  $('opt-mouse-sens').value = input.settings.mouseSens;
  $('val-mouse-sens').textContent = input.settings.mouseSens.toFixed(1);
  $('opt-pad-sens').value = input.settings.padSens;
  $('val-pad-sens').textContent = input.settings.padSens.toFixed(1);
  $('opt-invert-y').checked = input.settings.invertY;

  setQuality(1);
  syncOverlays();

  // Main animation loop
  let lastT = performance.now();
  let fpsFrames = 0;
  let fpsAcc = 0;
  const CARDINALS = ['N', 'NÖ', 'Ö', 'SÖ', 'S', 'SV', 'V', 'NV'];

  const GAIT_LABELS = ['Stilla', 'Skritt', 'Trav', 'Galopp', 'Spurt'];

  const updateHudFromWasm = () => {
    const ptr = wasm.get_hud_ptr();
    const dv = new DataView(wasm.memory.buffer, ptr, 388);
    const bytes = new Uint8Array(wasm.memory.buffer);
    mode = dv.getUint32(0, true);
    const eqTool = dv.getUint32(4, true);
    const hasSword = !!dv.getUint32(8, true);
    const hasAxe = !!dv.getUint32(12, true);
    const hasMug = !!dv.getUint32(16, true);
    const mugFilled = !!dv.getUint32(20, true);
    const mounted = !!dv.getUint32(24, true);
    const moveSpeed = dv.getUint32(32, true);
    const speedBonus = dv.getUint32(36, true);
    const discCount = dv.getUint32(40, true);
    const totalZones = dv.getUint32(44, true);
    const curZone = dv.getUint32(48, true);
    const bagTotal = dv.getUint32(56, true);
    const promptKind = dv.getUint32(60, true);
    const camYaw = dv.getFloat32(84, true);
    const discTimer = dv.getFloat32(92, true);
    const discZone = dv.getUint32(96, true);
    const npcTimer = dv.getFloat32(100, true);
    const npcIdx = dv.getUint32(104, true);
    const toastTimer = dv.getFloat32(108, true);

    const mountSpurs = dv.getUint32(320, true);
    const mountTamed = !!dv.getUint32(324, true);
    const sneaking = !!dv.getUint32(328, true);
    const hasTamedMount = !!dv.getUint32(332, true);
    const tameProgress = dv.getFloat32(336, true);
    const spurCharge = dv.getFloat32(340, true);
    const mountGait = dv.getUint32(344, true);
    const hasGlider = !!dv.getUint32(348, true);
    const gliding = !!dv.getUint32(352, true);
    const currentRealm = dv.getUint32(356, true);
    const inCave = !!dv.getUint32(360, true);
    const fishingPhase = dv.getUint32(364, true);
    const fishingTension = dv.getFloat32(368, true);
    const fishingDist = dv.getFloat32(372, true);
    const fishingCastPower = dv.getFloat32(376, true);
    const snowStorm = dv.getFloat32(380, true);
    const volcanoGlow = dv.getFloat32(384, true);

    sound.setAtmosphere(snowStorm, volcanoGlow);

    const promptText = readFixedCStr(bytes, ptr + 112, 96);
    const toastText = readFixedCStr(bytes, ptr + 208, 112);

    // camYaw=0 looks -Z (North=0°), +HALF_PI looks -X (West=270°)
    const deg = (((-camYaw * 180 / Math.PI) % 360) + 360) % 360;
    const cIdx = Math.round(deg / 45) % 8;
    $('compass-dir').textContent = CARDINALS[cIdx];
    $('compass-deg').textContent = `${Math.round(deg)}°`;

    $('hud-zone-name').textContent = readCStr(wasm.get_zone_name(curZone));
    $('hud-zone-count').textContent = `${discCount}/${totalZones}`;
    $('pause-zones-count').textContent = `${discCount}/${totalZones}`;
    const realmPill = $('realm-pill');
    if (realmPill) {
      realmPill.textContent = inCave ? 'Tvillinggrottan' : (currentRealm === 1 ? 'Glöddalen' : 'Gröna dalen');
      realmPill.classList.toggle('ember', currentRealm === 1);
    }
    $('bag-badge').textContent = bagTotal;
    $('active-device').textContent = input.activeDevice;

    $('slot-sword').classList.toggle('locked', !hasSword);
    $('slot-sword').classList.toggle('equipped', eqTool === 1);
    $('slot-axe').classList.toggle('locked', !hasAxe);
    $('slot-axe').classList.toggle('equipped', eqTool === 2);
    $('slot-mug').classList.toggle('locked', !hasMug);
    $('slot-mug').classList.toggle('equipped', eqTool === 3);
    $('mug-label').textContent = hasMug ? (mugFilled ? 'Fylld' : 'Tom') : 'Mugg';
    $('mug-icon').textContent = mugFilled ? '💧' : '🍺';

    $('speed-val').textContent = moveSpeed;
    $('speed-bonus').classList.toggle('hidden', speedBonus === 0);

    // BotW Mount HUD (taming bar when wild, 3 golden spurs + gait when tamed)
    $('mount-hud').classList.toggle('hidden', !mounted);
    if (mounted) {
      $('tame-wrap').classList.toggle('hidden', mountTamed);
      $('spur-wrap').classList.toggle('hidden', !mountTamed);
      if (!mountTamed) {
        $('tame-fill').style.width = `${Math.round(Math.max(0, Math.min(1, tameProgress)) * 100)}%`;
      } else {
        for (let i = 0; i < 3; ++i) {
          const el = $(`spur-${i}`);
          el.classList.toggle('ready', i < mountSpurs);
          el.classList.toggle('charging', i === mountSpurs && spurCharge > 0.05);
        }
        $('mount-gait').textContent = GAIT_LABELS[mountGait] || 'Stilla';
      }
    }
    $('sneak-pill').classList.toggle('hidden', !sneaking || mounted);
    const gliderPill = $('glider-pill');
    if (gliderPill) {
      gliderPill.classList.toggle('hidden', !hasGlider);
      gliderPill.classList.toggle('active', gliding);
      gliderPill.textContent = gliding ? '🪂 Glidflyger' : '🪂 Hängglidare (Mellanslag i luften)';
    }
    $('whistle-hint').classList.toggle('hidden', !hasTamedMount || mounted);

    // Fishing dock mini-game HUD
    const fHud = $('fishing-hud');
    if (fHud) {
      fHud.classList.toggle('hidden', fishingPhase === 0 || bagOpen || modalOpen);
      if (fishingPhase > 0) {
        const fill = $('fish-bar-fill');
        const label = $('fish-bar-label');
        const distEl = $('fish-dist');
        const title = $('fish-phase-text');
        fill.classList.remove('warn');
        if (fishingPhase === 1) {
          title.textContent = 'Håll Vänsterklick / RT för att kasta';
          label.textContent = 'Redo';
          fill.style.width = '0%';
          distEl.textContent = '';
        } else if (fishingPhase === 2) {
          title.textContent = 'Släpp för att kasta jiggen!';
          label.textContent = 'Kraft';
          fill.style.width = `${Math.round(Math.max(0, Math.min(1, fishingCastPower)) * 100)}%`;
          distEl.textContent = '';
        } else if (fishingPhase === 3) {
          title.textContent = 'Veva in jiggen (Vänsterklick / RT) — se fiskarna under ytan!';
          label.textContent = 'Lina';
          fill.style.width = `${Math.round(Math.max(0, Math.min(1, fishingDist / 16)) * 100)}%`;
          distEl.textContent = `${fishingDist.toFixed(1)} m`;
        } else if (fishingPhase === 4) {
          title.textContent = 'NAPP! Veva in — släpp när linspänningen blir röd!';
          label.textContent = 'Spänning';
          fill.style.width = `${Math.round(Math.max(0, Math.min(1, fishingTension)) * 100)}%`;
          fill.classList.toggle('warn', fishingTension > 0.65);
          distEl.textContent = `${fishingDist.toFixed(1)} m`;
        }
      }
    }

    const banner = $('discovery-banner');
    banner.classList.toggle('hidden', discTimer <= 0);
    if (discTimer > 0) {
      $('disc-name').textContent = readCStr(wasm.get_zone_name(discZone));
      $('disc-sub').textContent = readCStr(wasm.get_zone_subtitle(discZone));
    }

    const nb = $('npc-bubble');
    nb.classList.toggle('hidden', npcTimer <= 0);
    if (npcTimer > 0) {
      $('npc-name').textContent = readCStr(wasm.get_npc_name(npcIdx)) + ':';
      $('npc-text').textContent = readCStr(wasm.get_npc_greeting(npcIdx));
    }

    const tEl = $('toast');
    tEl.classList.toggle('hidden', toastTimer <= 0 || !toastText);
    if (toastTimer > 0) tEl.textContent = toastText;

    const pEl = $('prompt');
    pEl.classList.toggle('hidden', promptKind === 0 || !promptText || bagOpen || modalOpen);
    if (promptKind > 0) {
      $('prompt-key').textContent = promptKind === 4 ? prettyKey(input.bindings.mount.key)
        : (promptKind === 5 ? prettyKey(input.bindings.useTool.key)
        : (promptKind === 9 ? prettyKey(input.bindings.soothe.key)
        : prettyKey(input.bindings.interact.key)));
      $('prompt-text').textContent = promptText;
    }
    const tameKey = $('tame-key');
    if (tameKey) tameKey.textContent = prettyKey(input.bindings.soothe.key);

    syncOverlays();
  };

  const frame = (now) => {
    const dt = Math.min(0.05, Math.max(0.001, (now - lastT) / 1000));
    lastT = now;

    const qScale = quality === 0 ? 0.72 : (quality === 1 ? 0.90 : Math.min(window.devicePixelRatio || 1, 1.25));
    const aspect = gpu.resize(window.innerWidth, window.innerHeight, qScale);

    const inState = (bagOpen || modalOpen) ? { moveX:0, moveZ:0, lookDX:0, lookDY:0, zoomDelta:0, jump:0, sprint:0, interact:0, useTool:0, mount:0, cycleTool:0, sneak:0, whistle:0, soothe:0, reel:0 } : input.sample(dt);

    wasm.game_set_input(
      inState.moveX, inState.moveZ, inState.lookDX, inState.lookDY, inState.zoomDelta,
      inState.jump, inState.sprint, inState.interact, inState.useTool, inState.mount, inState.cycleTool
    );
    if (wasm.game_set_extra_input) {
      wasm.game_set_extra_input(inState.sneak, inState.whistle, inState.soothe, inState.reel);
    }
    wasm.game_update(dt);
    wasm.game_render(aspect);
    gpu.render();

    // Drain procedural audio events from Wasm
    const evCount = wasm.get_audio_event_count();
    if (evCount > 0) {
      const evs = new Uint32Array(wasm.memory.buffer, wasm.get_audio_events_ptr(), evCount);
      for (let i = 0; i < evCount; ++i) sound.play(evs[i]);
    }

    updateHudFromWasm();

    fpsFrames++;
    fpsAcc += dt;
    if (fpsAcc >= 0.45) {
      $('hud-fps').textContent = `${Math.round(fpsFrames / fpsAcc)} FPS`;
      fpsFrames = 0;
      fpsAcc = 0;
    }

    requestAnimationFrame(frame);
  };

  requestAnimationFrame(frame);
}

boot().catch(showError);
