// Hoofdmenu: stadskaart, gebied kiezen, downloaden, beheren en spelen.
import * as store from './storage.js';
import { topView } from './osm.js';
import { CITY, SPAWN, PLACES as CITY_PLACES, toBlocks } from './frankfurt.js';
import { makeMap, mapSize, spawnFor, keys as mapKeys, superCount, toBlocks as mapToBlocks } from './bigmap.js';
// eindpunt van de ICE Amsterdam uit Greenisland: Amsterdam Centraal (echte stad, OpenStreetMap)
const AMS = makeMap({ id: 'amsterdam-centraal', name: 'Amsterdam Centraal', lat: 52.3791, lon: 4.9003, km: 2.56 }); AMS.tiles = 20; AMS.superTiles = 4;
import { META as METRO, PLACES as METRO_PLACES, zoneAtExport as metroZone, zoneName as metroZoneName, MW as METRO_W, ML as METRO_L } from './metropolis.js';
import { META as BERG } from './alpen-meta.js';
// het Alpenlandschap pas laden als je die wereld opent (snelle start, ook op een telefoon)
let BERGW = null;
async function loadAlps() {
  if (BERGW) return BERGW;
  BERGW = await import('./alpen.js');
  Object.assign(PROC[BERG.id], { PLACES: BERGW.PLACES, zoneName: BERGW.zoneName, groundAt: BERGW.groundAt,
    spawn: { x: BERGW.SPAWN.x, y: BERGW.SPAWN.y, z: BERGW.SPAWN.z, yaw: 0, pitch: 0.3, fly: false } });
  return BERGW;
}
// Greenisland: ook pas laden als je die wereld opent
import { META as GREEN, COUNTRY as GI } from './greenisland-meta.js';
import { diag, diagText } from './diag.js';
let GREENW = null;
async function loadGreen() {
  if (GREENW) return GREENW;
  GREENW = await import('./greenisland.js');
  Object.assign(PROC[GREEN.id], { PLACES: GREENW.PLACES, zoneName: GREENW.zoneName, groundAt: GREENW.groundAt,
    spawn: { x: GREENW.SPAWN.x, y: GREENW.SPAWN.y, z: GREENW.SPAWN.z, yaw: Math.PI, pitch: 0.05, fly: false } });
  return GREENW;
}
// Megatower City (stad + toren van 1.000 m)
import { galleriaInterior } from './shopping.js';
import { META as MEGA, PLACES as MEGA_PLACES, zoneName as megaZoneName, SPAWN as MEGA_SPAWN, groundAt as megaGround } from './megacity.js';
import { PLACES as TOWER_PLACES, shellInside as towerInside, shellFill as towerShell, TOWER_TX, TOWER_TZ } from './megatower.js';
import { applyA11y } from './a11y.js';
import * as WILD from './wildernis.js';
import * as FLAT from './flatworld.js';
// TERRANOVA 16: tekstgrootte, contrast, kleurfilter … ook al in het menu, vóór een wereld geladen is
try { applyA11y(JSON.parse(localStorage.getItem('blokstad-settings') || '{}')); } catch { /* geen of kapotte instellingen */ }
// zelfgegenereerde werelden
const PROC = {
  [MEGA.id]: { META: MEGA, PLACES: [...TOWER_PLACES.map(([n, x, z, y]) => [n, x, z, y]), ...MEGA_PLACES.slice(1)], zoneName: megaZoneName, groundAt: megaGround,
    spawn: { ...MEGA_SPAWN, fly: false }, info: 'Fantasiestad · 10 × 10 km · The Megatower: 1.000 m hoog, 25 kelders tot -100 m' },
  [GREEN.id]: { META: GREEN, PLACES: [], zoneName: null, groundAt: null, spawn: null, info: `Fictief eilandland · ${GI.lengthKm} × ${GI.widthKm} km · hoofdstad ${GI.capital}` },
  [METRO.id]: { META: METRO, PLACES: METRO_PLACES, zoneName: metroZoneName, spawn: { x: 12500, y: METRO.ground + 160, z: 15200, yaw: 0, pitch: 0.12, fly: true }, info: 'Fantasiewereld · 25 × 30 km' },
  [BERG.id]: { META: BERG, PLACES: [], zoneName: null, groundAt: null, spawn: null, info: 'Alpenwereld · 50 × 50 km · Reuzenberg, Zugspitze, Matterhorn, Mont Blanc en de Hemelhoorn (5000 m)' },
};

// TERRANOVA 16 fase 2: Wildernis (js/wildernis.js), ook met een eigen zaadgetal ('wildernis-<getal>')
function wildProc(id) {
  if (PROC[id] || !/^wildernis(-\d+)?$/.test(String(id))) return PROC[id];
  const seed = WILD.seedFromId(id), meta = { ...WILD.META, id, name: seed === WILD.DEFAULT_SEED ? 'Wildernis' : `Wildernis · zaad ${seed}` };
  return (PROC[id] = { META: meta, PLACES: [], seed, zoneName: (x, z) => WILD.zoneName(x, z, seed), groundAt: (x, z) => WILD.groundAt(x, z, seed),
    spawn: { ...WILD.spawnFor(seed), fly: false }, info: `Natuurwereld · 8 × 8 km · zaadgetal ${seed} · zee, rivieren, bergen, 12 biomen, grotten en ertsen` });
}
wildProc('wildernis');
// TERRANOVA 16 fase 8: lege bouwwereld (js/flatworld.js)
PROC[FLAT.META.id] = { META: FLAT.META, PLACES: [], zoneName: FLAT.zoneName, groundAt: FLAT.groundAt, spawn: FLAT.SPAWN, info: 'Bouwwereld · 4 × 4 km vlak gras · bouwen met de bouwmodus (B) en de wereldbouwer' };

const $ = (s) => document.querySelector(s);
const MAP_SCALE = 5; // meter per pixel op de overzichtskaart

// Meerdere achtergrondwerkers: elk zet zijn eigen blokken van 500 m om (sneller op toestellen met meerdere kernen)
// toestellen met weinig geheugen (iPhone/iPad, ≤ 4 GB): twee werkers, want elke werker houdt zijn eigen kopie
// van de wereldgegevens in het geheugen (te veel geheugen = de browser sluit de pagina)
const LOW_MEM = /iPhone|iPad|iPod/.test(navigator.userAgent) || (navigator.platform === 'MacIntel' && navigator.maxTouchPoints > 1) || (navigator.deviceMemory && navigator.deviceMemory <= 4);
const POOL = Math.max(1, Math.min(LOW_MEM ? 2 : 4, (navigator.hardwareConcurrency || 4) - 1));
const workers = [];
let reqId = 0;
const pending = new Map(); // id -> { h, w }
const liveStatus = new Map(); // kaart-id -> laatste melding van de achtergrondwerker
function startWorker(i) {
  const w = new Worker(new URL('./worker.js', import.meta.url), { type: 'module' });
  workers[i] = w;
  w.onmessage = (e) => {
    const d = e.data;
    if (d.type === 'status') { liveStatus.set(d.map, d.text); if (game && game.meta && game.meta.map && game.meta.map.id === d.map) game.netStatus = d.text; if (prefetch.job) showPrefetch(prefetch.job); return; }
    const p = pending.get(d.id);
    if (p) {
      if (!['progress', 'areaProgress', 'mapRows', 'lodTile'].includes(d.type)) pending.delete(d.id);
      p.h(d);
    }
  };
  // vastgelopen (bv. te weinig geheugen): opnieuw starten en wachtende aanvragen laten weten dat het mislukte
  w.onerror = (e) => {
    e.preventDefault?.();
    const lost = [...pending].filter(([, p]) => p.w === i);
    for (const [id] of lost) pending.delete(id);
    try { w.terminate(); } catch { /* al weg */ }
    startWorker(i);
    for (const [, p] of lost) p.h({ type: 'error', message: 'achtergrondproces liep vast en is opnieuw gestart' });
  };
}
for (let i = 0; i < POOL; i++) startWorker(i);
function workerFor(map, tx, tz) {
  const sx = Math.floor(tx / map.superTiles), sz = Math.floor(tz / map.superTiles);
  return ((sx * 7 + sz * 13) % POOL + POOL) % POOL;
}
function ask(msg, handler, wi = 0) {
  const id = ++reqId;
  pending.set(id, { h: handler, w: wi });
  workers[wi].postMessage({ ...msg, id });
  return id;
}
// naar elke werker sturen (bv. de achtergrond-taak rond de speler)
function askAll(msg, handler) { for (let i = 0; i < POOL; i++) ask({ ...msg, pool: POOL, poolIndex: i }, handler, i); }

const state = { regions: [], busy: false };
let game = null;

// ---------- overzichtskaart van Nova Metropool ----------
const ZONE_COLORS = { 1: [50, 100, 190], 2: [220, 205, 150], 3: [60, 110, 200], 4: [201, 195, 178], 5: [140, 143, 148], 6: [110, 170, 90],
  7: [74, 79, 90], 8: [109, 115, 128], 9: [154, 143, 128], 10: [127, 174, 106], 11: [140, 143, 148] };
function drawMetroMap() {
  const c = $('#metro-map');
  if (!c || c.dataset.done) return;
  c.dataset.done = '1';
  const S = 25, W = Math.round(METRO_W / S), H = Math.round(METRO_L / S);
  c.width = W; c.height = H;
  const img = new ImageData(W, H);
  for (let y = 0; y < H; y++) for (let x = 0; x < W; x++) {
    const wx = x * S + S / 2, wz = y * S + S / 2;
    const zn = metroZone(wx, wz);
    let col = ZONE_COLORS[zn] || [90, 90, 90];
    // straten zichtbaar maken in de stad
    const road = (wx % 400 < 40 || wz % 400 < 40) && zn >= 7;
    if (road) col = col.map(v => v * 0.7);
    const i = (y * W + x) * 4;
    img.data[i] = col[0]; img.data[i + 1] = col[1]; img.data[i + 2] = col[2]; img.data[i + 3] = 255;
  }
  const ctx = c.getContext('2d');
  ctx.putImageData(img, 0, 0);
  ctx.font = 'bold 22px system-ui, sans-serif'; ctx.textAlign = 'center';
  for (const [name, x, z] of METRO_PLACES) {
    ctx.fillStyle = 'rgba(0,0,0,.55)'; ctx.fillText(name, x / S + 1, z / S + 1);
    ctx.fillStyle = '#fff'; ctx.fillText(name, x / S, z / S);
  }
  const pos = (e) => { const r = c.getBoundingClientRect(); return [(e.clientX - r.left) / r.width * METRO_W, (e.clientY - r.top) / r.height * METRO_L]; };
  c.addEventListener('mousemove', (e) => { const [x, z] = pos(e); $('#hover').textContent = `${metroZoneName(x, z)} · x ${Math.round(x)} · z ${Math.round(z)}`; });
  c.addEventListener('click', (e) => { const [x, z] = pos(e); playMap(METRO.id, { x, z }); });
}

function notify(t) {
  const el = $('#menu-msg'); el.textContent = t; el.hidden = false;
  clearTimeout(notify.t); notify.t = setTimeout(() => { el.hidden = true; }, 5000);
}

const regionMeters = (r) => Math.round(r.size / ((r.real && r.real.scale) || 1));

// ---------- mijn stukken ----------
function fmtBytes(n) { return n > 1e6 ? (n / 1e6).toFixed(1) + ' MB' : Math.round(n / 1e3) + ' kB'; }
async function refreshList() {
  try { state.regions = await store.listRegions(); } catch { state.regions = []; }
  for (const r of state.regions) wildProc(r.id); // eigen Wildernis-werelden herkennen
  drawSavedOnMap();
  updateResume();
  const list = $('#regions');
  list.innerHTML = '';
  if (!state.regions.length) {
    list.innerHTML = '<p class="muted">Nog niets gedownload. Kies een plek op de kaart en download een stuk stad.</p>';
    return;
  }
  for (const r of state.regions) {
    if (r.kind === 'map') { list.appendChild(mapCard(r)); continue; }
    const card = document.createElement('div');
    card.className = 'region';
    const edited = r.edited ? ' · bewerkt' : '';
    card.innerHTML = `
      <div class="r-title"></div>
      <div class="muted small">${regionMeters(r)}×${regionMeters(r)} m${r.real && r.real.scale > 1 ? ' (fijn detail)' : ''} · ${r.real ? `📍 ${r.real.lat.toFixed(4)}, ${r.real.lon.toFixed(4)}` : `x ${r.x0} · z ${r.z0}`}${r.bytes ? ' · ' + fmtBytes(r.bytes) : ''}${edited}</div>
      <div class="r-actions">
        <button class="btn primary" data-a="play">▶ Spelen</button>
        ${r.real ? '<button class="btn" data-a="show">Toon</button>' : ''}
        <button class="btn" data-a="export">Bestand</button>
        <button class="btn" data-a="prev" hidden title="De versie van vóór de laatste opslag terugzetten (omkeerbaar)">↶ Vorige versie</button>
        <button class="btn danger" data-a="del">✕</button>
      </div>`;
    card.querySelector('.r-title').textContent = r.name;
    // vorige versie (TERRANOVA 15, js/storage.js): bestaat er een, dan kan je ze terugzetten; de huidige wordt dan de vorige
    { const pb = card.querySelector('[data-a=prev]'); store.hasPrevious(r.id).then((h) => { pb.hidden = !h; }).catch(() => {});
      pb.onclick = async () => { if (!pb.dataset.sure) { pb.dataset.sure = '1'; pb.textContent = 'Zeker terugzetten?'; setTimeout(() => { delete pb.dataset.sure; pb.textContent = '↶ Vorige versie'; }, 3000); return; } await store.restorePrevious(r.id); notify('De vorige versie is teruggezet. Nog eens drukken zet de andere versie terug.'); refreshList(); }; }
    card.querySelector('[data-a=play]').onclick = () => play(r.id);
    if (r.real) card.querySelector('[data-a=show]').onclick = () => showReal(r);
    card.querySelector('[data-a=export]').onclick = () => exportRegion(r);
    const del = card.querySelector('[data-a=del]');
    del.onclick = async () => {
      if (!del.dataset.sure) {
        del.dataset.sure = '1'; del.textContent = 'Zeker verwijderen?';
        setTimeout(() => { delete del.dataset.sure; del.textContent = '✕'; }, 3000);
        return;
      }
      await store.deleteRegion(r.id); refreshList();
    };
    list.appendChild(card);
  }
}

async function exportRegion(r) {
  const vox = await store.loadRegionData(r.id);
  if (!vox) return notify('De gegevens van dit stuk zijn niet gevonden.');
  const blob = await store.exportFile(await store.getRegionMeta(r.id), vox);
  const a = document.createElement('a');
  a.href = URL.createObjectURL(blob);
  a.download = r.name.replace(/[^\w\- ()]+/g, '_') + '.blokstad';
  document.body.appendChild(a); a.click(); a.remove();
  setTimeout(() => URL.revokeObjectURL(a.href), 5000);
}

$('#import').addEventListener('change', async (e) => {
  const f = e.target.files[0];
  e.target.value = '';
  if (!f) return;
  try {
    const bytes = await store.readMaybeGzip(f);
    const bk = await store.restoreUserData(bytes);
    if (bk) { notify(`Back-up teruggezet: ${bk.stukken} stukken, ${bk.bouw} bouwwerken, ${bk.instellingen} instellingen.`); refreshList(); return; }
    const builds = await store.importBuilds(bytes);
    if (builds) {
      // bouwwerken voor een grote kaart: kaart aanmaken als die nog niet bestaat
      const m = builds.meta;
      if (!(await store.getRegionMeta(m.id))) { delete m.player; delete m.done; delete m.complete; await store.saveMeta(m); }
      notify(`${builds.entries.length} stukken met bouwwerken geïmporteerd in “${m.name}”.`);
      refreshList();
      return;
    }
    const { meta, vox } = await store.importFile(f, bytes);
    meta.id = 'r' + Date.now().toString(36) + Math.floor(Math.random() * 1e4).toString(36);
    meta.name = (meta.name || 'Geïmporteerd') + ' (import)';
    await store.saveRegion(meta, vox);
    refreshList();
  } catch (err) { notify('Importeren mislukt: ' + err.message); }
});

$('#btn-backup')?.addEventListener('click', async () => {
  try {
    const { blob, stukken, bouw, instellingen } = await store.backupUserData();
    const a = document.createElement('a'); a.href = URL.createObjectURL(blob);
    a.download = `terranova-backup-${new Date().toISOString().slice(0, 10)}.terranova-backup`;
    document.body.appendChild(a); a.click(); a.remove(); setTimeout(() => URL.revokeObjectURL(a.href), 5000);
    notify(`Back-up gemaakt: ${stukken} stukken, ${bouw} bouwwerken, ${instellingen} instellingen.`);
  } catch (err) { notify('Back-up mislukt: ' + err.message); }
});

// ---------- spelen ----------
// op telefoons: volledig scherm en liggend (waar de browser dat toestaat); moet meteen bij de tik gebeuren
function phoneFullscreen() {
  if (!matchMedia('(pointer: coarse)').matches) return;
  const el = document.documentElement;
  try {
    const r = el.requestFullscreen?.({ navigationUI: 'hide' });
    r?.then?.(() => screen.orientation?.lock?.('landscape').catch(() => {})).catch(() => {});
  } catch { /* niet ondersteund (bv. iPhone) */ }
}
document.addEventListener('click', (e) => {
  if (e.target.closest('#btn-city, .region [data-a=play]')) phoneFullscreen();
}, true);

async function ensureGame() {
  if (location.hash === '#debug') window.blokGame = () => game; // testhaak, ook voor opgeslagen stukken
  if (!game) {
    const { Game } = await import('./game.js');
    game = new Game({
      root: $('#game'), canvas: $('#game-canvas'), coords: $('#hud-coords'), place: $('#hud-place'),
      hotbar: $('#hotbar'), blockName: $('#block-name'), loading: $('#loading'), invGrid: $('#inv-grid'),
      overlays: { career: $('#ov-career'), start: $('#ov-start'), pause: $('#ov-pause'), inv: $('#ov-inv'), map: $('#ov-map'), rail: $('#ov-rail'), gnmi: $('#ov-gnmi'), vc: $('#ov-vc'), diag: $('#ov-diag'), mp: $('#ov-mp'), society: $('#ov-society'), localplan: $('#ov-localplan'), megaplan: $('#ov-megaplan'), ovmap: $('#ov-ovmap'), perf: $('#ov-perf') },
      minimap: $('#minimap'), bigmap: $('#bigmap'), btnMapClose: $('#btn-map-close'),
      btnResume: $('#btn-resume'), btnInvClose: $('#btn-inv-close'),
      viewRange: $('#set-view'), viewLabel: $('#set-view-label'), sens: $('#set-sens'),
      touch: {
        move: $('#t-move'), look: $('#t-look'), stick: $('#t-stick'), knob: $('#t-knob'), jump: $('#t-jump'), down: $('#t-down'),
        brk: $('#t-break'), put: $('#t-place'), fly: $('#t-fly'), speed: $('#t-speed'), inv: $('#t-inv'), menu: $('#t-menu'),
      },
      onSave: (quiet) => saveGame(quiet),
      // reizen met het vliegtuig naar een andere wereld
      travelList: () => {
        const cur = game && game.meta && game.meta.id, out = [];
        for (const P of Object.values(PROC)) if (P.META.id !== cur) out.push({ id: P.META.id, name: P.META.name + (P.META.id === METRO.id ? ' (Luchthaven West)' : ''), icon: P.META.id === METRO.id ? '🛬' : '⛰', at: P.META.id === METRO.id ? { x: 4000, z: 5600 } : null });
        if (cur !== CITY.id) out.push({ id: CITY.id, name: CITY.name, icon: '🏙' });
        for (const r of state.regions) if (r.kind === 'map' && r.id !== cur && !PROC[r.id] && r.id !== CITY.id) out.push({ id: r.id, name: r.name, icon: '🗺' });
        return out;
      },
      onTravel: async (d) => {
        await saveGame(true);
        // internationale trein naar een stad die nog geen wereld is (Amsterdam): de kaart maken (OpenStreetMap)
        if (d.city === 'Amsterdam') { d.id = AMS.id; if (!(await store.getRegionMeta(AMS.id))) await store.saveMeta(mapMeta(AMS)); }
        game.toast(d.byTrain ? `🚄 Aankomst in ${d.name}…` : `✈ Vlucht naar ${d.name}…`);
        await playMap(d.id, d.at || null);
        game.pendingArrival = { name: d.name, t: performance.now() };
      },
    });
  }
  return game;
}

// laatst gespeelde wereld onthouden (na een herstart van de pagina meteen verder)
function rememberLast(kind, id, name) { try { localStorage.setItem('blokstad-last', JSON.stringify({ kind, id, name })); } catch { /* geen opslag */ } }
function updateResume() {
  let last = null;
  try { last = JSON.parse(localStorage.getItem('blokstad-last') || 'null'); } catch { /* geen opslag */ }
  const ok = last && (PROC[last.id] || last.id === CITY.id || state.regions.some(r => r.id === last.id));
  $('#resume').hidden = !ok;
  if (!ok) return;
  $('#btn-resume-last').textContent = `▶ Verder spelen: ${last.name}`;
  { const tw = $('#tw-last'); if (tw) { tw.hidden = false; $('#tw-last-name').textContent = last.name; tw.onclick = () => $('#btn-resume-last').click(); } } // 17.0: wereldkiezer
  $('#btn-resume-last').onclick = () => { phoneFullscreen(); last.kind === 'map' ? playMap(last.id) : play(last.id); };
}

async function play(id) {
  if (resumeSuspended(id)) return;
  setInGame({ kind: 'region', id });
  // laden met controle (js/storage.js loadRegionSafe): beschadigd = vorige versie terug, beschadigde kopie apart
  const L = await store.loadRegionSafe(id), meta = L.meta, vox = L.vox;
  if (L.hersteld) notify('De laatste opslag van dit stuk was beschadigd (onvolledig geschreven). De vorige versie is teruggezet; de beschadigde kopie is apart bewaard.');
  if (!meta || !vox) return notify(L.beschadigd ? 'Dit stuk is beschadigd en er is geen goede vorige versie. De beschadigde gegevens zijn apart bewaard; zet een back-up terug via Opslag.' : 'Dit stuk kon niet geladen worden.');
  await ensureGame();
  $('#menu').hidden = true;
  $('#tp-wrap').hidden = true;
  $('#game-title').textContent = meta.name;
  rememberLast('region', id, meta.name);
  game.load(meta, vox);
  game.start();
}

// ---------- grote kaarten (kilometers, in tegels) ----------
// Kant-en-klare tegels op de website (gemaakt met tools/bake-frankfurt.mjs)?
const bakedCache = new Map();
async function bakedBase(map) {
  if (map.id !== CITY.id) return null;
  if (bakedCache.has(map.id)) return bakedCache.get(map.id);
  let base = null;
  try {
    const url = new URL(`data/${map.id}/v${map.version}/`, location.href).href;
    const res = await fetch(url + 'manifest.json', { cache: 'no-cache' });
    if (res.ok) base = url;
  } catch { /* geen voorbereide data */ }
  bakedCache.set(map.id, base);
  return base;
}
function mapMeta(map) {
  return { id: map.id, kind: 'map', name: map.name, map, size: mapSize(map), ground: map.ground,
    real: { lat: map.lat, lon: map.lon, scale: 1 }, created: Date.now() };
}
async function playMap(id, at) {
  try { navigator.storage?.persist?.(); } catch { /* niet ondersteund */ } // bezochte tegels blijvend bewaren
  if (at && at.spawn && game && game.suspended && game.tiled && game.meta && game.meta.id === id && PROC[id] && PROC[id].spawn) {
    const sp = PROC[id].spawn; game.player.pos.set(sp.x, sp.y, sp.z); Object.assign(game.player, { fly: false, yaw: sp.yaw, pitch: sp.pitch }); game.player.vel.set(0, 0, 0); game.tiled.aheadKey = null;
  } else if (at && game && game.suspended && game.tiled && game.meta && game.meta.id === id) {
    // zelfde wereld, andere plek: niets opnieuw laden, gewoon erheen vliegen
    const P = PROC[id], gy = P && P.groundAt ? P.groundAt(at.x, at.z) + 40 : game.meta.ground + 90;
    Object.assign(game.player, { fly: true, pitch: -0.15 }); game.player.pos.set(at.x, gy, at.z); game.player.vel.set(0, 0, 0);
    game.tiled.aheadKey = null;
  }
  if (resumeSuspended(id)) { if (at) game.updateTiles(true); return; }
  setInGame({ kind: 'map', id });
  if (location.hash === '#debug') window.blokGame = () => game;
  let meta = await store.getRegionMeta(id);
  if (!meta && id === CITY.id) { meta = mapMeta(CITY); await store.saveMeta(meta); }
  const P = wildProc(id);
  if (!meta && P) { meta = { id, kind: 'map', name: P.META.name, map: { ...P.META }, size: P.META.tilesX * P.META.tile, ground: P.META.ground, proc: true, created: Date.now() }; await store.saveMeta(meta); }
  if (!meta) return notify('Deze kaart bestaat niet meer.');
  if (id === BERG.id && !meta.alps) meta = await migrateToAlps(meta);
  if (id === BERG.id) { $('#loading') && ($('#loading').hidden = false); await loadAlps(); }
  if (id === GREEN.id) await loadGreen();
  if (at && at.spawn) { delete meta.player; at = null; } // 'Spelen': opnieuw beginnen in Munkbay Central
  await ensureGame();
  const map = meta.map, T = map.tile;
  if (map.kind === 'proc') Object.assign(map, (PROC[map.id] || PROC[METRO.id]).META);
  else {
    map.superTiles = 4;
    map.version = CITY.version;
    map.baked = await bakedBase(map);
  }
  // basisversie van elk bewerkt stuk (TERRANOVA 16.1): op welke versie van de generator steunen de blokken? Een stuk
  // dat vóór 16.1 bewerkt werd (geen v) blijft op versie 6 staan, ook als je er nu verder aan bouwt (zie js/migrate161.js)
  const baseV = new Map();
  const provider = (tx, tz) => new Promise((resolve, reject) => {
    store.cacheGet(mapKeys.edit(map, tx, tz)).then(async (ed) => {
      baseV.set(tx + ',' + tz, ed && ed.rle ? (ed.v ?? (map.id === 'megatower' ? 6 : map.id === 'greenisland' ? 11 : map.version)) : map.version);
      let mine = null;
      // eigen bouwwerken: controleren voor gebruik (lengte en, sinds 15.0, controlegetal); beschadigd = apart bewaren
      // (niet weggooien) en de vorige versie van dit stuk terugzetten, of anders het gewone landschap tonen
      const good = (e) => e && e.rle && store.rleLength(e.rle) === T * T * e.H && (e.crc === undefined || store.fnv(e.rle) === e.crc);
      if (ed && ed.rle && !good(ed)) {
        const prev = await store.cacheGet(mapKeys.edit(map, tx, tz) + store.PREV).catch(() => null);
        await store.cachePut(mapKeys.edit(map, tx, tz) + '-beschadigd', ed).catch(() => {});
        if (good(prev)) { await store.cachePut(mapKeys.edit(map, tx, tz), prev).catch(() => {}); ed = prev; flash('Een bebouwd stuk was beschadigd: de vorige versie is teruggezet (de beschadigde is apart bewaard)'); }
        else { await store.cacheDelete(mapKeys.edit(map, tx, tz)).catch(() => {}); ed = null; flash('Een bebouwd stuk was beschadigd en is apart bewaard'); }
      }
      if (good(ed)) mine = { vox: store.rleDecode(ed.rle, T * T * ed.H), H: ed.H, y0: ed.y0 || 0, edge: ed.edge || null };
      // ook voor zelf bebouwde stukken de paden voor het verkeer ophalen
      ask({ type: 'cityTile', tx, tz, map }, (m) => {
        if (m.type === 'cityTile' && mine && ed.alpsPartial) { mine = mergePartial(map, tx, tz, mine, m); saveTile(tx, tz, mine.vox, mine.H, mine.y0, mine.edge); }
        if (m.type === 'cityTile') resolve(mine ? { ...mine, paths: m.paths || [], tunnels: m.tunnels || null } : m);
        else if (m.type === 'error' && mine) resolve(mine);
        else if (m.type === 'error') reject(new Error(m.message));
      }, workerFor(map, tx, tz));
    });
  });
  // oude randtegel met bouwwerken: binnen de oude wereld je eigen blokken, daarbuiten het nieuwe landschap
  function mergePartial(map, tx, tz, mine, gen) {
    const A = map.alps, X0 = tx * T - A.ox, Z0 = tz * T - A.oz;
    const y0 = Math.min(mine.y0, gen.y0 || 0), top = Math.max(mine.y0 + mine.H, (gen.y0 || 0) + gen.H), H = Math.ceil((top - y0) / 8) * 8;
    const vox = new Uint8Array(T * T * H);
    for (let z = 0; z < T; z++) for (let x = 0; x < T; x++) {
      const inside = X0 + x < 14000 && Z0 + z < 14000, src = inside ? mine : gen, sy0 = src.y0 || 0, i = z * T + x;
      vox.set(src.vox.subarray(i * src.H, (i + 1) * src.H), i * H + (sy0 - y0));
    }
    return { vox, H, y0, edge: gen.edge || mine.edge };
  }
  // bewerkte tegel bewaren: met controlegetal; de vorige versie blijft als '@vorige' (alleen als die zelf in orde was)
  const saveTile = async (tx, tz, vox, H, y0, edge) => {
    const k = mapKeys.edit(map, tx, tz), rle = store.rleEncode(vox), old = await store.cacheGet(k).catch(() => null);
    if (old && old.rle && store.rleLength(old.rle) === T * T * old.H && (old.crc === undefined || store.fnv(old.rle) === old.crc)) await store.cachePut(k + store.PREV, old).catch(() => {});
    return store.cachePut(k, { rle, H, y0: y0 || 0, edge: edge || null, crc: store.fnv(rle), saved: Date.now(), v: baseV.get(tx + ',' + tz) ?? map.version });
  };
  // TERRANOVA 18.1: Greenisland generator 11 → 12 (Munkbay Grand Central); 18.2: 12 → 13 (Munkbay megastad, verre LOD);
  // 19.0: 13 → 14 (gevarieerde winkels in de Grand Mall, hotelkamertypes; gestapelde bergtunnels over het hele eiland).
  // Een bewerkt stuk blijft altijd zoals jij het bewaard hebt (er wordt niets overschreven); van elk bewerkt stuk in het
  // vernieuwde gebied wordt eenmalig een herstelbare kopie '<sleutel>@v<oude versie>' gemaakt, zodat een latere
  // (optionele) migratie altijd terug te draaien is.
  if (map.id === 'greenisland') (async () => {
    const GCm = await import('./greenisland-gc.js'), R = GCm.REGION;
    const MIG = [{ v: 12, tag: '@v11', x0: R.x0, x1: R.x1, z0: R.z0, z1: R.z1, msg: 'Munkbay Grand Central' }, { v: 13, tag: '@v12', x0: 122000, x1: 139000, z0: 19000, z1: 36000, msg: 'Munkbay' }, { v: 14, tag: '@v13', x0: 0, x1: 1e9, z0: 0, z1: 1e9, msg: 'Greenisland (Grand Mall, hotels, bergtunnels)' }];
    const rows = (await store.cacheGetPrefix('greenisland-edit-').catch(() => [])).filter(r => /-edit-\d+-\d+$/.test(r.key) && r.value && r.value.rle);
    const done = new Map();
    for (const m of MIG) for (const r of rows) {
      const [tx, tz] = r.key.match(/-edit-(\d+)-(\d+)$/).slice(1).map(Number), v = r.value.v ?? 11;
      if (v >= m.v || (tx + 1) * T < m.x0 || tx * T > m.x1 || (tz + 1) * T < m.z0 || tz * T > m.z1) continue;
      if (!(await store.cacheHas(r.key + m.tag).catch(() => true))) { await store.cachePut(r.key + m.tag, r.value).catch(() => {}); done.set(m.msg, (done.get(m.msg) || 0) + 1); }
    }
    for (const [msg, n] of done) flash(`${msg} is vernieuwd. Je ${n} eigen bouwstuk(ken) daar blijven zoals ze waren; er is een back-up gemaakt.`);
  })().catch(() => {});
  const isCity = map.id === CITY.id, isMetro = map.kind === 'proc', PR = PROC[map.id] || PROC[METRO.id];
  $('#menu').hidden = true;
  const isBE = map.id === BELGIE.id;
  $('#tp-wrap').hidden = !isCity && !isMetro && !isBE;
  { const ab = $('#btn-area-dl'); if (ab) ab.hidden = !(map.bigWorld || isBE); }
  fillTeleports(isMetro ? PR.PLACES.map(([n, x, z, y]) => [n, null, null, x, z, null, y]) : isBE ? BE_PLACES.map(([n, la, lo, h]) => { const [x, z] = mapToBlocks(map, la, lo); return [n, null, null, x, z, h]; }) : CITY_PLACES);
  $('#game-title').textContent = meta.name;
  const onLod = (m) => { if (m.type === 'lodTile' && game && game.lod) game.lod.add(m.tx, m.tz, m.lod); };
  const areaProg = new Map();
  const prefetchArea = (tx, tz, radius) => { areaProg.clear(); askAll({ type: 'area', map, tx, tz, radius }, (m) => {
    if (m.type === 'areaProgress' && game && game.tiled) {
      areaProg.set(m.id, m);
      let done = 0, total = 0;
      for (const v of areaProg.values()) { done += v.done; total += v.total; }
      game.aheadProgress = { done, total };
    }
    onLod(m);
  }); };
  const requestLods = (tx, tz, radius) => ask({ type: 'lods', map, tx, tz, radius }, onLod);
  let spawn = isMetro ? { ...PR.spawn } : isCity ? SPAWN : spawnFor(map);
  if (at) { spawn = { x: at.x, y: (isMetro && PR.groundAt ? PR.groundAt(at.x, at.z) + 40 : map.ground + 90 + (isBE ? 80 : 0)), z: at.z, yaw: 0, pitch: -0.15, fly: true }; delete meta.player; }
  rememberLast('map', id, meta.name);
  const interiorFor = map.id === MEGA.id ? (tx, tz) => (tx === TOWER_TX && tz === TOWER_TZ ? { x0: 16, z0: 16, x1: 112, z1: 112, fill: towerShell, inside: towerInside } : galleriaInterior(tx, tz)) : null;
  // TERRANOVA 16.1: bewerkte stukken van Megatower City (vóór de vernieuwing) desgewenst vernieuwen, met back-up
  { const box = $('#mig-box'); if (box) { box.hidden = map.id !== 'megatower'; const list = $('#mig-list'), btn = $('#mig-scan');
    if (btn && !btn.dataset.bound) { btn.dataset.bound = '1'; btn.addEventListener('click', async () => {
      const M = await import('./migrate161.js'); list.textContent = 'Zoeken…';
      const rows = await M.scan('megatower', (i, n) => { list.textContent = `Zoeken… ${i}/${n}`; });
      if (!rows.length) { list.textContent = 'Je hebt in Megatower City nog niets gebouwd: er is niets te doen.'; return; }
      list.innerHTML = rows.map(r => `<div>Stuk ${r.tx},${r.tz} · ${r.v >= M.CURRENT ? 'al nieuw' : r.veranderd ? `versie ${r.v} (stad hier vernieuwd)` : `versie ${r.v} (stad hier niet veranderd)`}
        ${r.v < M.CURRENT && r.veranderd ? `<button data-mig="${r.tx},${r.tz}">Vernieuwen</button>` : ''}${r.backup ? ` <button data-res="${r.tx},${r.tz}">Back-up terugzetten</button>` : ''}</div>`).join('');
      list.querySelectorAll('[data-mig],[data-res]').forEach(el => el.addEventListener('click', async () => {
        const [tx, tz] = (el.dataset.mig || el.dataset.res).split(',').map(Number);
        const r = el.dataset.mig ? await M.migrate('megatower', tx, tz) : await M.restore('megatower', tx, tz);
        el.replaceWith(document.createTextNode(r.ok ? (el.dataset.mig ? ` vernieuwd (${r.eigenBlokken} eigen blokken behouden, back-up bewaard) — open de wereld opnieuw` : ' teruggezet — open de wereld opnieuw') : ' niet gelukt: ' + r.waarom));
      }));
    }); } } }
  game.loadTiled(meta, { ...map, spawn, prefetchArea, requestLods, interiorFor, zoneName: isMetro ? PR.zoneName : null, groundAt: isMetro ? PR.groundAt : null }, provider, saveTile);
  game.start();
}
$('#btn-city').addEventListener('click', () => playMap(CITY.id));
// de hele vaste Frankfurt-kaart vooraf downloaden
$('#btn-city-dl')?.addEventListener('click', async () => {
  let meta = await store.getRegionMeta(CITY.id);
  if (!meta) { meta = mapMeta(CITY); await store.saveMeta(meta); }
  const b = $('#btn-city-dl');
  if (prefetch.job && prefetch.job.id === CITY.id && !prefetch.job.stop) { stopPrefetch(); b.textContent = '⬇ Verder downloaden'; return; }
  b.textContent = '⏸ Pauzeren';
  await startPrefetch(meta);
  b.textContent = prefetch.job ? '⬇ Verder downloaden' : '✓ Gedownload';
});
$('#btn-metro').addEventListener('click', () => { phoneFullscreen(); playMap(METRO.id); });
$('#btn-berg').addEventListener('click', () => { phoneFullscreen(); playMap(BERG.id); });
// Wildernis (TERRANOVA 16): standaardwereld of een eigen zaadgetal; de biomenkaart volgt het gekozen getal
function drawWildMap() {
  const c = $('#wild-map'); if (!c) return; const seed = Math.abs(Math.floor(+$('#wild-seed').value || 0)) % 1e9, x = c.getContext('2d'), n = c.width, img = x.createImageData(n, n);
  for (let j = 0; j < n; j++) for (let i = 0; i < n; i++) { const col = WILD.overviewColor((i + 0.5) / n * WILD.SIZE, (j + 0.5) / n * WILD.SIZE, seed), k = (j * n + i) * 4; img.data[k] = col[0]; img.data[k + 1] = col[1]; img.data[k + 2] = col[2]; img.data[k + 3] = 255; }
  x.putImageData(img, 0, 0); c.dataset.seed = String(seed);
}
$('#btn-wild')?.addEventListener('click', () => { phoneFullscreen(); playMap('wildernis'); });
$('#btn-flat')?.addEventListener('click', () => { phoneFullscreen(); playMap('bouwwereld'); });
$('#btn-wild-seed')?.addEventListener('click', () => { const id = WILD.idForSeed($('#wild-seed').value); wildProc(id); phoneFullscreen(); playMap(id); });
$('#btn-wild-random')?.addEventListener('click', () => { $('#wild-seed').value = String(1 + Math.floor(Math.random() * 999999)); drawWildMap(); });
$('#wild-seed')?.addEventListener('change', drawWildMap);
setTimeout(drawWildMap, 300);
$('#btn-mega')?.addEventListener('click', () => { phoneFullscreen(); playMap(MEGA.id); });
// voorbeeld van Megatower City in het menu: stadskaart links, silhouet van de toren rechts (met hoogteschaal)
function drawMegaPreview() {
  const c = $('#mega-map'); if (!c) return;
  c.width = 800; c.height = 500;
  const ctx = c.getContext('2d'), S = 500, k = S / MEGA.tilesX / MEGA.tile;
  const col = { 'The Megatower': '#e8b830', 'Rivier en kades': '#2f63b8', 'Centraal Park': '#4c8f3c', 'Stadspark': '#4c8f3c', 'Megatower Stadion': '#c45a3a', 'Luchthaven': '#8a8f96', 'Universiteitscampus': '#a0584a',
    'Industriegebied': '#7b6f60', 'Ziekenhuis Sint-Elisabeth': '#e6e6e6', 'Busstation Centraal': '#5a6fa0', 'Winkelcentrum': '#d08a3a', 'Centrum': '#3c4250', 'Zakendistrict': '#4d5566', 'Stadswijk': '#6b6a66', 'Woonwijk': '#8b7a68', 'Buitenwijk': '#7f8f6a', 'Station Megatower Centraal': '#fff' };
  const step = 32;
  for (let z = 0; z < MEGA.tilesZ * MEGA.tile; z += step) for (let x = 0; x < MEGA.tilesX * MEGA.tile; x += step) { ctx.fillStyle = col[megaZoneName(x + 16, z + 16)] || '#666'; ctx.fillRect(x * k, z * k, step * k + 0.6, step * k + 0.6); }
  ctx.strokeStyle = 'rgba(20,20,24,.55)'; ctx.lineWidth = 1;
  for (let i = 0; i <= MEGA.tilesX; i++) { ctx.beginPath(); ctx.moveTo(i * MEGA.tile * k, 0); ctx.lineTo(i * MEGA.tile * k, S); ctx.stroke(); ctx.beginPath(); ctx.moveTo(0, i * MEGA.tile * k); ctx.lineTo(S, i * MEGA.tile * k); ctx.stroke(); }
  ctx.fillStyle = '#ddd'; ctx.fillRect(0, 47 * MEGA.tile * k - 1.5, 70 * MEGA.tile * k, 3); // spoorviaduct
  ctx.fillStyle = '#e8b830'; ctx.beginPath(); ctx.arc(40.5 * MEGA.tile * k, 40.5 * MEGA.tile * k, 7, 0, 7); ctx.fill();
  ctx.font = 'bold 13px system-ui'; ctx.fillStyle = '#fff'; ctx.textAlign = 'center';
  for (const [n, x, z] of [['Megatower', 40.5, 39.2], ['Luchthaven', 74, 40], ['Stadion', 31, 49.4], ['Park', 45.5, 32.6], ['Rivier', 17.5, 10], ['Universiteit', 23.5, 29.4], ['Industrie', 62, 7]]) ctx.fillText(n, x * MEGA.tile * k, z * MEGA.tile * k);
  // silhouet: toren van 1.000 m naast de andere torens en de Eiffeltoren (330 m) als maat
  const x0 = 520, base = 470, hk = 440 / 1000;
  const sky = ctx.createLinearGradient(0, 0, 0, S); sky.addColorStop(0, '#1b2a4a'); sky.addColorStop(1, '#5c7aa8');
  ctx.fillStyle = sky; ctx.fillRect(S, 0, 300, S);
  ctx.fillStyle = '#2a3140';
  for (const [dx, h, w] of [[10, 420, 22], [36, 300, 18], [210, 520, 24], [240, 260, 20], [262, 380, 16]]) ctx.fillRect(x0 + dx - 20, base - h * hk, w, h * hk);
  const tw = [[0, 46], [10, 42], [30, 40], [80, 36], [120, 32], [150, 28], [200, 24], [230, 20]];
  ctx.fillStyle = '#9fb7d8';
  tw.forEach(([f0, a], i) => { const f1 = i + 1 < tw.length ? tw[i + 1][0] : 250; ctx.fillRect(x0 + 120 - a * 0.9, base - f1 * 4 * hk, a * 1.8, (f1 - f0) * 4 * hk); });
  ctx.fillStyle = '#ffd36a'; ctx.fillRect(x0 + 120 - 18, base - 1000 * hk, 36, 3);
  ctx.fillStyle = '#3a2f22'; ctx.fillRect(S, base, 300, 30);
  ctx.fillStyle = 'rgba(255,255,255,.75)'; ctx.font = '11px system-ui'; ctx.textAlign = 'left';
  for (const m of [0, 250, 500, 750, 1000]) { const y = base - m * hk; ctx.fillRect(S + 6, y, 10, 1); ctx.fillText(m + ' m', S + 18, y + 4); }
  ctx.fillText('-100 m (B25)', S + 18, base + 24);
  ctx.textAlign = 'center'; ctx.font = 'bold 13px system-ui'; ctx.fillStyle = '#fff'; ctx.fillText('The Megatower · 1.000 m', x0 + 120, base - 1000 * hk - 8);
}
drawMegaPreview();
// ---------- Greenisland in het menu: kaart, zoeken, favorieten, locatie kiezen ----------
let giImg = null, giLab = null;
async function giData() {
  if (!giImg) { giImg = new Image(); giImg.src = './assets/greenisland-map.jpg?v=' + APP_VERSION; await new Promise(r => { giImg.onload = r; giImg.onerror = r; }); }
  if (!giLab) giLab = await fetch('./assets/greenisland-labels.json?v=' + APP_VERSION).then(r => r.json()).catch(() => ({ places: [], provinces: [] }));
  return { img: giImg, lab: giLab };
}
const giW = GREEN.tilesX * GREEN.tile, giH = GREEN.tilesZ * GREEN.tile;
let giHeightImg = null, giShowHeight = false, giRoute = null;
function giDraw(c, big) {
  giData().then(async ({ img, lab }) => {
    if (big && giShowHeight && !giHeightImg) { giHeightImg = new Image(); giHeightImg.src = './assets/greenisland-height.jpg?v=' + APP_VERSION; await new Promise(r => { giHeightImg.onload = r; giHeightImg.onerror = r; }); }
    c.width = big ? 1450 : 725; c.height = Math.round(c.width * giH / giW);
    const ctx = c.getContext('2d'), k = c.width / giW;
    const base = big && giShowHeight && giHeightImg && giHeightImg.width ? giHeightImg : img;
    if (base.width) ctx.drawImage(base, 0, 0, c.width, c.height);
    if (big && giRoute) { // de berekende route
      ctx.lineJoin = 'round'; ctx.lineCap = 'round';
      for (const [w, col] of [[7, 'rgba(0,0,0,.55)'], [4, giRoute.color]]) { ctx.lineWidth = w; ctx.strokeStyle = col; ctx.beginPath(); giRoute.pts.forEach(([x, z], i) => i ? ctx.lineTo(x * k, z * k) : ctx.moveTo(x * k, z * k)); ctx.stroke(); }
      for (const [x, z, t] of [[...giRoute.pts[0], 'A'], [...giRoute.pts[giRoute.pts.length - 1], 'B']]) { ctx.fillStyle = '#fff'; ctx.beginPath(); ctx.arc(x * k, z * k, 9, 0, 7); ctx.fill(); ctx.fillStyle = '#111'; ctx.font = 'bold 12px system-ui'; ctx.textAlign = 'center'; ctx.fillText(t, x * k, z * k + 4); }
    }
    ctx.textAlign = 'center';
    for (const p of lab.places) {
      const main = p.kind === 'capital' || p.kind === 'city' || (big && p.kind === 'town') || (big && p.named);
      if (!main && !(big && p.kind !== 'hamlet')) continue;
      ctx.font = `${p.kind === 'capital' ? 'bold 15' : main ? 'bold 11' : '9'}px system-ui, sans-serif`;
      const t = p.kind === 'capital' ? '★ ' + p.name : p.name;
      ctx.fillStyle = 'rgba(0,0,0,.65)'; ctx.fillText(t, p.x * k + 1, p.z * k - 5);
      ctx.fillStyle = p.kind === 'capital' ? '#ffe28a' : '#fff'; ctx.fillText(t, p.x * k, p.z * k - 6);
    }
    if (big) for (const d of lab.districts || []) { if (d.kind === 'airport' || d.kind === 'beach') continue; ctx.font = 'italic 9px system-ui'; ctx.fillStyle = 'rgba(255,240,200,.9)'; ctx.fillText(d.name.replace('Munkbay ', '').replace('Munkbay-', ''), d.x * k, d.z * k + 10); }
    if (big) for (const pk of lab.peaks || []) { ctx.font = 'bold 10px system-ui'; ctx.fillStyle = '#ffe9a8'; ctx.fillText('▲ ' + pk[0], pk[1] * k, pk[2] * k); }
  });
}
// ---------- routeplanner over het nationale wegennet (auto, fiets, te voet) ----------
// auto: alle wegen (snelweg 110, N-weg 80, lokale weg 60 km/u); fiets en te voet: geen snelwegen, extra tijd voor klimmen
const GI_MODES = {
  car: { name: 'met de auto', color: '#3b82f6', speed: (e) => ({ A: 110, N: 80, L: 60 })[e.kind], climb: 0 },
  bike: { name: 'met de fiets', color: '#22c55e', speed: () => 18, climb: 1 / 12, noA: true },  // + 1 min per 12 m klimmen
  walk: { name: 'te voet', color: '#f59e0b', speed: () => 4.8, climb: 1 / 10, noA: true },     // regel van Naismith
};
function giPlanRoute(lab, fromName, toName, mode) {
  const M = GI_MODES[mode], nodes = new Map(), placeXZ = new Map(lab.places.map(p => [p.name, p]));
  for (const e of lab.roads) { if (M.noA && e.kind === 'A') continue; for (const n of [e.a, e.b]) if (!nodes.has(n)) nodes.set(n, []); nodes.get(e.a).push({ e, to: e.b, fwd: true }); nodes.get(e.b).push({ e, to: e.a, fwd: false }); }
  // een plaats zonder eigen weg: naar de dichtstbijzijnde plaats op het net (te voet)
  const snap = (name) => { if (nodes.has(name)) return { node: name, extra: 0 }; const p = placeXZ.get(name); if (!p) return null; let best = null, bd = 1e18; for (const n of nodes.keys()) { const q = placeXZ.get(n); if (!q) continue; const d = Math.hypot(q.x - p.x, q.z - p.z); if (d < bd) { bd = d; best = n; } } return best ? { node: best, extra: bd } : null; };
  const A = snap(fromName), Bn = snap(toName); if (!A || !Bn) return null;
  const cost = (e, fwd) => e.len / 1000 / M.speed(e) * 60 + (fwd ? e.climb : e.desc) * M.climb; // minuten
  const dist = new Map([[A.node, 0]]), prev = new Map(), done = new Set();
  for (;;) {
    let u = null, du = Infinity; for (const [n, d] of dist) if (!done.has(n) && d < du) { du = d; u = n; }
    if (u === null || u === Bn.node) break; done.add(u);
    for (const ed of nodes.get(u) || []) { const d = du + cost(ed.e, ed.fwd); if (d < (dist.get(ed.to) ?? Infinity)) { dist.set(ed.to, d); prev.set(ed.to, { from: u, ed }); } }
  }
  if (!dist.has(Bn.node)) return null;
  const legs = []; for (let n = Bn.node; n !== A.node; n = prev.get(n).from) legs.unshift(prev.get(n).ed);
  const pts = [], via = [A.node]; let km = 0, mins = 0, up = 0;
  for (const { e, fwd } of legs) { const q = fwd ? e.pts : [...e.pts].reverse(); pts.push(...q); via.push(fwd ? e.b : e.a); km += e.len / 1000; mins += cost(e, fwd); up += fwd ? e.climb : e.desc; }
  const extraKm = (A.extra + Bn.extra) / 1000; km += extraKm; mins += extraKm / GI_MODES.walk.speed() * 60;
  if (!pts.length) { const p = placeXZ.get(fromName), q = placeXZ.get(toName); pts.push([p.x, p.z], [q.x, q.z]); }
  return { pts, via, km, mins, up, color: M.color, mode, kinds: [...new Set(legs.map(l => l.e.kind))] };
}
function giFavs() { try { return JSON.parse(localStorage.getItem('gi-favs') || '[]'); } catch { return []; } }
function giSetFavs(f) { try { localStorage.setItem('gi-favs', JSON.stringify(f)); } catch { /* geen opslag */ } }
async function giOpenModal(pick) {
  const m = $('#gi-modal'); m.hidden = false;
  const c = $('#gi-bigmap'); giDraw(c, true);
  const { lab } = await giData();
  $('#gi-legend').innerHTML = (pick ? '<b>Tik op de kaart of kies een plaats om daar te beginnen.</b> ' : '') + (lab.provinces || []).map(p => `<span style="color:${p.color}">■</span> ${p.name}`).join(' · ') + ' · <span style="color:#9b4ad6">━</span> buslijnen · <span style="color:#a05050">■</span> grote gebouwen · <span style="color:#60a850">■</span> parken · <span style="color:#d6262b">━</span> spoor · <span style="color:#f0e3c0">━</span> wegen';
  const all = [...(lab.places || []).map(p => ({ ...p, icon: p.kind === 'capital' ? '★' : p.kind === 'hamlet' ? '·' : '🏘' })), ...(lab.stations || []).map(s => ({ ...s, icon: '🚉' })), ...(lab.sights || []).map(s => ({ ...s, icon: '📍' }))];
  const render = () => {
    const q = ($('#gi-search').value || '').trim().toLowerCase(), favs = giFavs();
    const list = q ? all.filter(p => p.name.toLowerCase().includes(q)).slice(0, 40) : all.filter(p => favs.includes(p.name)).concat(all.filter(p => p.named && !favs.includes(p.name)));
    const box = $('#gi-results'); box.innerHTML = '';
    for (const p of list) {
      const b = document.createElement('div'); b.className = 'row';
      const go = document.createElement('button'); go.className = 'btn'; go.textContent = `${p.icon} ${p.name}${p.postcode ? ' · ' + p.postcode : ''}${p.prov ? ' · ' + p.prov : ''}`;
      go.onclick = () => { m.hidden = true; phoneFullscreen(); playMap(GREEN.id, { x: p.x, z: p.z }); };
      const st = document.createElement('button'); st.className = 'btn'; st.textContent = favs.includes(p.name) ? '★' : '☆'; st.title = 'Favoriet';
      st.onclick = () => { const f = giFavs(); const i = f.indexOf(p.name); if (i >= 0) f.splice(i, 1); else f.push(p.name); giSetFavs(f); render(); };
      b.append(go, st); box.appendChild(b);
    }
  };
  $('#gi-search').oninput = render; render();
  // hoogtekaart en routeplanner
  $('#gi-places').innerHTML = (lab.places || []).map(p => `<option value="${p.name}">`).join('');
  const hb = $('#gi-height'); hb.classList.toggle('primary', giShowHeight);
  hb.onclick = () => { giShowHeight = !giShowHeight; hb.classList.toggle('primary', giShowHeight); giDraw(c, true); $('#gi-hleg').textContent = giShowHeight ? 'Hoogtekaart: blauw = zee · groen = laagland · geel en bruin = heuvels en bergen · grijs en wit = boven 1800 m · hoogtelijnen om de 100 m (dikker om de 500 m)' : ''; };
  for (const b of document.querySelectorAll('[data-rmode]')) b.onclick = () => {
    const from = $('#gi-from').value.trim(), to = $('#gi-to').value.trim(), out = $('#gi-route-out');
    if (!from || !to) { out.textContent = 'Kies een vertrek- en een aankomstplaats.'; return; }
    const r = giPlanRoute(lab, from, to, b.dataset.rmode);
    if (!r) { giRoute = null; giDraw(c, true); out.textContent = 'Geen route gevonden (onbekende plaats of geen verbinding).'; return; }
    giRoute = r; giDraw(c, true);
    const h = Math.floor(r.mins / 60), m = Math.round(r.mins % 60);
    out.innerHTML = `<b>${from} → ${to} ${GI_MODES[r.mode].name}</b>: ${r.km.toFixed(1)} km · ${h ? h + ' u ' : ''}${m} min · ${Math.round(r.up)} m klimmen`
      + `<br>Via: ${r.via.join(' → ')}`
      + (r.mode === 'car' ? '' : `<br><span class="muted">Zonder snelwegen; langs N-wegen liggen fietspaden aan beide kanten, langs andere wegen één fietspad in twee richtingen.</span>`)
      + `<br><span class="muted">Routes over het nationale wegennet (snelwegen, N-wegen, lokale wegen); in de stad zelf telt de afstand tot het centrum niet mee.</span>`;
    for (const x of document.querySelectorAll('[data-rmode]')) x.classList.toggle('primary', x === b);
  };
  c.onclick = (e) => { const r = c.getBoundingClientRect(); m.hidden = true; phoneFullscreen(); playMap(GREEN.id, { x: (e.clientX - r.left) / r.width * giW, z: (e.clientY - r.top) / r.height * giH }); };
}
$('#btn-gi-play')?.addEventListener('click', () => { phoneFullscreen(); playMap(GREEN.id, { spawn: true }); });
$('#btn-gi-resume')?.addEventListener('click', () => { phoneFullscreen(); playMap(GREEN.id); });
$('#btn-gi-map')?.addEventListener('click', () => giOpenModal(false));
$('#btn-gi-pick')?.addEventListener('click', () => giOpenModal(true));
$('#gi-close')?.addEventListener('click', () => { $('#gi-modal').hidden = true; });
$('#gi-map')?.addEventListener('click', (e) => { const c = e.currentTarget, r = c.getBoundingClientRect(); phoneFullscreen(); playMap(GREEN.id, { x: (e.clientX - r.left) / r.width * giW, z: (e.clientY - r.top) / r.height * giH }); });
async function giMenu() { giDraw($('#gi-map'), false); const meta = await store.getRegionMeta(GREEN.id); const b = $('#btn-gi-resume'); if (b) b.hidden = !(meta && meta.player); }
// Oude Reuzenberg-saves (14 × 14 km) naar de Alpenwereld: de berg ligt nu 17 920 m verder naar het oosten en het zuiden.
// Bouwwerken (per tegel), de ondergrond (per stuk van 16³) en de plek van de speler schuiven precies mee,
// zodat alles op dezelfde plek ten opzichte van de berg blijft.
async function migrateToAlps(meta) {
  const A = BERG.alps, pre = `${BERG.id}-edit-`, ug = `${BERG.id}-ug-`;
  const edits = await store.cacheGetPrefix(pre);
  for (const { key, value } of edits) {
    const [tx, tz] = key.slice(pre.length).split('-').map(Number);
    if (!Number.isFinite(tx) || tx >= A.tiles) continue; // al verschoven
    const partial = tx === 109 || tz === 109; // deze oude tegels lagen half buiten de oude wereld
    await store.cachePut(`${pre}${tx + A.tiles}-${tz + A.tiles}`, partial ? { ...value, alpsPartial: true } : value);
    await store.cacheDelete(key);
  }
  const subs = await store.cacheGetPrefix(ug), S = A.ox / 16;
  for (const { key, value } of subs) {
    const [sx, sy, sz] = key.slice(ug.length).split('_').map(Number);
    if (!Number.isFinite(sx) || sx >= S) continue;
    await store.cachePut(`${ug}${sx + S}_${sy}_${sz + S}`, value);
    await store.cacheDelete(key);
  }
  const m = { ...meta, alps: true, map: { ...BERG }, size: BERG.tilesX * BERG.tile, name: BERG.name };
  if (m.player) m.player = { ...m.player, x: m.player.x + A.ox, z: m.player.z + A.oz };
  await store.saveMeta(m);
  if (edits.length || subs.length) notify(`De Reuzenberg ligt nu in de Alpenwereld van 50 × 50 km. Je ${edits.length} bebouwde stukken en ${subs.length} gegraven stukken zijn mee verhuisd.`);
  return m;
}
// overzichtskaart van de Alpenwereld (50 × 50 km): terrein, spoorlijnen, stations, liften, toppen; stap voor stap getekend
function drawBergMap() {
  const c = $('#berg-map');
  if (!c || c.dataset.done) return;
  c.dataset.done = '1';
  // kant-en-klaar overzicht (tools/render-alpen.mjs): terrein, spoorlijnen, liften en stations
  const img = new Image();
  img.onload = () => {
    c.width = img.width; c.height = img.height;
    const ctx = c.getContext('2d'); ctx.drawImage(img, 0, 0);
    fetch('./assets/alpen-labels.json').then(r => r.json()).then((lab) => {
      const k = img.width / BERG.tilesX / BERG.tile;
      ctx.font = 'bold 10px system-ui, sans-serif'; ctx.textAlign = 'center';
      const label = (t, x, z, col = '#fff') => { ctx.fillStyle = 'rgba(0,0,0,.65)'; ctx.fillText(t, x * k + 1, z * k + 1); ctx.fillStyle = col; ctx.fillText(t, x * k, z * k); };
      for (const [n, x, z] of lab.towns) label(n, x, z - 260);
      for (const [n, x, z] of lab.peaks) label('▲ ' + n, x, z, '#ffe9a8');
    }).catch(() => {});
  };
  img.src = './assets/alpen-map.jpg?v=' + APP_VERSION;
  c.addEventListener('click', (e) => { const r = c.getBoundingClientRect(); phoneFullscreen(); playMap(BERG.id, { x: (e.clientX - r.left) / r.width * BERG.tilesX * BERG.tile, z: (e.clientY - r.top) / r.height * BERG.tilesZ * BERG.tile }); });
}
// ---------- heel België: één grote echte kaart die laadt waar je komt ----------
const BELGIE = { id: 'belgie', name: 'België', lat: 50.50, lon: 4.47, km: 300 };
// steden en plekken om naartoe te springen: [naam, breedte, lengte, hoogte boven zee (m)]
const BE_PLACES = [
  ['Brussel – Grote Markt', 50.8467, 4.3525, 60], ['Atomium', 50.8949, 4.3415, 50], ['Antwerpen', 51.2194, 4.4025, 10], ['Haven van Antwerpen', 51.28, 4.35, 5],
  ['Gent', 51.0543, 3.7174, 10], ['Brugge', 51.2093, 3.2247, 10], ['Oostende', 51.2154, 2.9286, 5], ['Knokke', 51.35, 3.29, 5], ['De Panne', 51.1, 2.5917, 5],
  ['Leuven', 50.8798, 4.7005, 30], ['Mechelen', 51.0259, 4.4776, 10], ['Hasselt', 50.9307, 5.3325, 40], ['Genk', 50.965, 5.5, 80], ['Kortrijk', 50.828, 3.2649, 20],
  ['Aalst', 50.9378, 4.0403, 15], ['Zottegem', 50.869, 3.81, 30], ['Sint-Niklaas', 51.1648, 4.1437, 15], ['Turnhout', 51.3227, 4.9447, 30], ['Roeselare', 50.9461, 3.1239, 20],
  ['Ieper', 50.8503, 2.885, 20], ['Luchthaven Zaventem', 50.901, 4.4844, 55], ['Charleroi', 50.4108, 4.4446, 130], ['Namen', 50.4674, 4.8718, 85], ['Luik', 50.6326, 5.5797, 70],
  ['Bergen (Mons)', 50.4542, 3.9523, 40], ['Doornik', 50.6055, 3.3875, 35], ['Waver', 50.7171, 4.6086, 60], ['Nijvel', 50.598, 4.3285, 100], ['Dinant', 50.2606, 4.9122, 100],
  ['Durbuy', 50.3523, 5.4563, 180], ['Spa', 50.4919, 5.8638, 250], ['Eupen', 50.6304, 6.0315, 260], ['Signaal van Botrange', 50.5011, 6.0933, 694],
  ['Bastenaken', 50.0, 5.7167, 500], ['La Roche-en-Ardenne', 50.1833, 5.5833, 250], ['Bouillon', 49.7934, 5.0679, 220], ['Aarlen', 49.6833, 5.8167, 400],
];
async function playBelgie(placeIdx = 0) {
  let meta = await store.getRegionMeta(BELGIE.id);
  if (!meta) { meta = mapMeta(makeMap(BELGIE)); meta.streamOnly = true; await store.saveMeta(meta); }
  const [, la, lo] = BE_PLACES[placeIdx], [x, z] = mapToBlocks(meta.map, la, lo);
  phoneFullscreen(); await playMap(BELGIE.id, meta.player ? null : { x, z });
}
$('#btn-belgie')?.addEventListener('click', () => playBelgie(0));
// in het pauzemenu: de streek rond de speler (10 × 10 km) volledig op dit toestel bewaren
$('#btn-area-dl')?.addEventListener('click', async () => {
  if (!game || !game.meta || !game.meta.map) return;
  const meta = await store.getRegionMeta(game.meta.id); if (!meta) return;
  startPrefetch(meta, { x: game.player.pos.x, z: game.player.pos.z, km: 10 });
  flash('⬇ De streek rond je wordt gedownload (zie het menu voor de voortgang)');
});
function fillTeleports(list) {
  const box = $('#tp-list');
  box.innerHTML = '';
  for (const [name, lat, lon, bx, bz, hm, ey] of list) {
    const b = document.createElement('button');
    b.className = 'chip'; b.textContent = name;
    b.onclick = () => {
      if (!game || !game.tiled) return;
      const [x, z] = bx != null ? [bx, bz] : toBlocks(lat, lon);
      const p = game.player, G0 = game.meta.ground ?? 12;
      if (ey != null) { // precieze plek (in de Megatower): op de vloer zetten, niet vliegen
        game.teleportTo?.(x, ey, z) ?? (p.pos.set(x, ey + 0.02, z), p.vel.set(0, 0, 0));
        p.fly = false; p.pitch = 0; game.tiled.aheadKey = null; game.updateTiles(true); game.resume(); return;
      }
      p.pos.set(x, G0 + (hm != null ? hm + 70 : bx != null ? 120 : 40), z + 60); p.vel.set(0, 0, 0); p.fly = true; p.yaw = 0; p.pitch = bx != null ? -0.1 : 0.15;
      game.tiled.aheadKey = null;
      game.updateTiles(true);
      game.resume();
    };
    box.appendChild(b);
  }
}

// Alles downloaden: elke tegel ophalen en omzetten, zodat de kaart volledig op dit toestel staat.
const prefetch = { job: null };
function stopPrefetch() { if (prefetch.job) prefetch.job.stop = true; }
async function startPrefetch(meta, area = null) {
  if (prefetch.job && prefetch.job.id === meta.id && !prefetch.job.stop) return;
  stopPrefetch();
  try { await navigator.storage?.persist?.(); } catch { /* niet ondersteund */ }
  meta.map.superTiles = 4;
  meta.map.version = CITY.version;
  meta.map.baked = await bakedBase(meta.map);
  const map = meta.map, n = map.tiles, sc = superCount(map);
  const job = { id: meta.id, stop: false, done: 0, total: n * n, failed: 0, bytes: 0, cached: 0, area: !!area };
  try { const e = await navigator.storage?.estimate?.(); if (e) { job.quota = e.quota; job.usage = e.usage; } } catch { /* onbekend */ }
  prefetch.job = job;
  refreshList(); // andere kaart toont nu 'gepauzeerd'
  // superblokken van het midden naar buiten
  const supers = [];
  for (let sz = 0; sz < sc; sz++) for (let sx = 0; sx < sc; sx++) supers.push([sx, sz, (sx - sc / 2 + 0.5) ** 2 + (sz - sc / 2 + 0.5) ** 2]);
  supers.sort((a, b) => a[2] - b[2]);
  // alleen een streek (heel België): de superblokken binnen een vierkant rond de speler, dichtste eerst
  if (area) {
    const B = map.tile * map.superTiles, half = area.km * 500;
    const keep = supers.filter(([sx, sz]) => Math.abs((sx + 0.5) * B - area.x) <= half + B / 2 && Math.abs((sz + 0.5) * B - area.z) <= half + B / 2);
    keep.sort((a, b) => ((a[0] + 0.5) * B - area.x) ** 2 + ((a[1] + 0.5) * B - area.z) ** 2 - (((b[0] + 0.5) * B - area.x) ** 2 + ((b[1] + 0.5) * B - area.z) ** 2));
    supers.length = 0; supers.push(...keep);
    job.total = keep.length * map.superTiles * map.superTiles;
  }
  const one = (tx, tz) => new Promise((resolve) => {
    ask({ type: 'cityTile', tx, tz, map, prefetch: true }, (m) => {
      if (m.type === 'cityTile') { job.bytes += m.bytes || 0; if (m.from === 'cache') job.cached++; resolve(true); }
      else if (m.type === 'error') { job.lastError = m.message; resolve(false); }
    }, workerFor(map, tx, tz));
  });
  showPrefetch(job);
  const doSuper = async (sx, sz) => {
    const tiles = [];
    for (let tz = sz * map.superTiles; tz < Math.min(n, (sz + 1) * map.superTiles); tz++)
      for (let tx = sx * map.superTiles; tx < Math.min(n, (sx + 1) * map.superTiles); tx++) tiles.push([tx, tz]);
    let ok = true;
    for (let i = 0; i < tiles.length && !job.stop; i += 2) {
      const res = await Promise.all(tiles.slice(i, i + 2).map(([tx, tz]) => one(tx, tz)));
      for (const r of res) { if (r) job.done++; else { job.failed++; ok = false; } }
      showPrefetch(job);
      if (job.done % 16 === 0) { const m3 = await store.getRegionMeta(meta.id); if (m3) { m3.done = Math.max(m3.done || 0, job.done); await store.saveMeta(m3); } }
    }
    // ruwe kaartdata weggooien als alle tegels klaar zijn: spaart veel opslag
    if (ok && !job.stop) await new Promise(res => ask({ type: 'dropSuper', map, sx, sz }, res, workerFor(map, sx * map.superTiles, sz * map.superTiles)));
    if (!ok) await new Promise(r => setTimeout(r, 4000));
  };
  // meerdere blokken tegelijk: terwijl het ene wordt omgezet, wordt het volgende al gedownload
  let next = 0;
  const lanes = Math.max(2, Math.min(POOL + 1, 4));
  await Promise.all(Array.from({ length: lanes }, async () => {
    while (!job.stop && next < supers.length) { const [sx, sz] = supers[next++]; await doSuper(sx, sz); }
  }));
  const m2 = await store.getRegionMeta(meta.id);
  if (m2) { m2.done = area ? (m2.done || 0) + job.done : job.done; m2.complete = !area && job.done >= job.total; m2.bytes = (m2.bytes || 0) + job.bytes; await store.saveMeta(m2); }
  job.finished = true;
  showPrefetch(job);
  if (prefetch.job === job) prefetch.job = null;
  refreshList();
}
function showPrefetch(job) {
  const el = document.getElementById('prog-' + job.id);
  if (!el) return;
  const pct = Math.floor(job.done / job.total * 100);
  el.querySelector('.bar > div').style.width = pct + '%';
  // geschatte opslag: wat er al staat, en wat het geheel ongeveer wordt
  const mb = (b) => (b / 1e6).toLocaleString('nl-BE', { maximumFractionDigits: 0 });
  const per = job.done ? job.bytes / job.done : 0, est = per * job.total;
  const store2 = job.quota ? ` · vrije ruimte op dit toestel: ${mb(job.quota - job.usage)} MB` : '';
  el.querySelector('.ptext').textContent = job.finished
    ? (job.done >= job.total ? `Volledig gedownload ✓ · ${job.total} stukken · ± ${mb(job.bytes)} MB · speelbaar zonder internet` : job.stop ? `Gepauzeerd bij ${pct}% (${job.done} van ${job.total} stukken klaar)` : `Klaar met fouten: ${job.failed} stukken mislukt (${job.lastError || 'onbekend'}). Probeer opnieuw.`)
    : `Downloaden… ${job.done} van ${job.total} stukken klaar (${pct}%)${job.cached ? ` · ${job.cached} stonden er al` : ''} · ± ${mb(job.bytes)} van ~${mb(est || 0)} MB${store2}${job.failed ? ` · ${job.failed} mislukt` : ''}${liveStatus.get(job.id) ? ' · ' + liveStatus.get(job.id) : ''}`;
}
function mapCard(r) {
  if (r.map && r.map.kind === 'proc') return procCard(r);
  const card = document.createElement('div');
  card.className = 'region';
  const map = r.map, km = (mapSize(map) / 1000).toLocaleString('nl-BE', { maximumFractionDigits: 1 });
  const running = prefetch.job && prefetch.job.id === r.id && !prefetch.job.stop;
  const pct = Math.floor(((r.done || 0) / (map.tiles * map.tiles)) * 100);
  card.innerHTML = `
    <div class="r-title"></div>
    <div class="muted small">Grote kaart · ${km} × ${km} km · 📍 ${map.lat.toFixed(4)}, ${map.lon.toFixed(4)}</div>
    <div class="prefetch" id="prog-${r.id}">
      <div class="bar"><div style="width:${r.complete ? 100 : pct}%"></div></div>
      <div class="ptext small muted">${r.complete ? 'Volledig gedownload ✓' : running ? 'Downloaden…' : r.done ? `Gepauzeerd bij ${pct}%` : 'Nog niet gedownload: laadt tijdens het spelen, of download alles vooraf.'}</div>
    </div>
    <div class="r-actions">
      <button class="btn primary" data-a="play">▶ Spelen</button>
      ${r.complete ? '' : `<button class="btn" data-a="dl">${running ? '⏸ Pauzeren' : r.done ? '⬇ Verder downloaden' : '⬇ Alles downloaden'}</button>`}
      <button class="btn" data-a="show">Toon</button>
      <button class="btn" data-a="share" title="Bewaar je bouwwerken als bestand om te delen">Delen</button>
      <button class="btn danger" data-a="del">✕</button>
    </div>`;
  card.querySelector('.r-title').textContent = r.name;
  card.querySelector('[data-a=play]').onclick = () => playMap(r.id);
  card.querySelector('[data-a=share]').onclick = async () => {
    const meta = await store.getRegionMeta(r.id);
    const { blob, count } = await store.exportBuilds(meta);
    if (!count) return notify('Je hebt in deze kaart nog niets gebouwd. Bouw iets en probeer opnieuw.');
    const a = document.createElement('a');
    a.href = URL.createObjectURL(blob);
    a.download = r.name.replace(/[^\w\- ()]+/g, '_') + '.blokstad-bouw';
    document.body.appendChild(a); a.click(); a.remove();
    setTimeout(() => URL.revokeObjectURL(a.href), 5000);
    notify(`Bestand met ${count} stukken bouwwerk gemaakt. Stuur het door; de ander opent het met “Bestand importeren…”.`);
  };
  const dl = card.querySelector('[data-a=dl]');
  if (dl) dl.onclick = () => {
    if (prefetch.job && prefetch.job.id === r.id && !prefetch.job.stop) { stopPrefetch(); dl.textContent = '⬇ Verder downloaden'; }
    else { startPrefetch(r); dl.textContent = '⏸ Pauzeren'; }
  };
  card.querySelector('[data-a=show]').onclick = () => { setMode('real'); state.rsize = mapSize(map); setPlace(r.name, map.lat, map.lon); };
  const del = card.querySelector('[data-a=del]');
  del.onclick = async () => {
    if (!del.dataset.sure) {
      del.dataset.sure = '1'; del.textContent = 'Zeker verwijderen?';
      setTimeout(() => { delete del.dataset.sure; del.textContent = '✕'; }, 3000);
      return;
    }
    if (prefetch.job && prefetch.job.id === r.id) stopPrefetch();
    await store.cacheDeletePrefix(mapKeys.prefix(map));
    await store.deleteRegion(r.id); refreshList();
  };
  if (running) setTimeout(() => showPrefetch(prefetch.job), 0);
  return card;
}
// zelfgegenereerde wereld (Nova Metropool): spelen, kaart tonen, bouwwerken delen
function procCard(r) {
  const card = document.createElement('div');
  card.className = 'region';
  card.innerHTML = `
    <div class="r-title"></div>
    <div class="muted small"></div>
    <div class="r-actions">
      <button class="btn primary" data-a="play">▶ Spelen</button>
      <button class="btn" data-a="show">Kaart</button>
      <button class="btn" data-a="share" title="Bewaar je bouwwerken als bestand om te delen">Delen</button>
    </div>`;
  card.querySelector('.r-title').textContent = r.name;
  card.querySelector('.muted').textContent = `${(PROC[r.id] || PROC[METRO.id]).info} · wordt gemaakt terwijl je speelt`;
  card.querySelector('[data-a=play]').onclick = () => { phoneFullscreen(); playMap(r.id); };
  card.querySelector('[data-a=show]').onclick = () => setMode('fantasy');
  card.querySelector('[data-a=share]').onclick = () => shareBuilds(r);
  return card;
}
async function shareBuilds(r) {
  const meta = await store.getRegionMeta(r.id);
  const { blob, count } = await store.exportBuilds(meta);
  if (!count) return notify('Je hebt in deze wereld nog niets gebouwd. Bouw iets en probeer opnieuw.');
  const a = document.createElement('a');
  a.href = URL.createObjectURL(blob);
  a.download = r.name.replace(/[^\w\- ()]+/g, '_') + '.blokstad-bouw';
  document.body.appendChild(a); a.click(); a.remove();
  setTimeout(() => URL.revokeObjectURL(a.href), 5000);
  notify(`Bestand met ${count} stukken bouwwerk gemaakt. Stuur het door; de ander opent het met “Bestand importeren…”.`);
}

async function createBigMap() {
  const lat = parseFloat($('#lat').value), lon = parseFloat($('#lon').value);
  if (!(Math.abs(lat) <= 85) || !(Math.abs(lon) <= 180)) return;
  const km = state.rsize / 1000;
  const name = $('#real-name').value.trim() || `Kaart ${lat.toFixed(3)}, ${lon.toFixed(3)}`;
  const map = makeMap({ id: 'map' + Date.now().toString(36), name, lat, lon, km });
  const meta = mapMeta(map);
  await store.saveMeta(meta);
  await refreshList();
  $('#real-progress').hidden = false;
  $('#real-bar').style.width = '0%';
  $('#real-text').textContent = `Grote kaart gemaakt (${map.tiles * map.tiles} stukken). Het downloaden loopt hieronder bij “Mijn stukken”. Je kan nu al spelen.`;
  startPrefetch(meta);
}

let saving = null;
let saveAgain = false;
async function saveGame(quiet) {
  if (!game || !game.meta) return;
  if (saving) { saveAgain = true; return saving; } // bezig: daarna nog eens (met de nieuwste positie)
  if (game.tiled) {
    game.saveDirtyTiles();
    game.dirty = false;
    const meta = { ...game.meta, player: game.playerState() };
    game.meta = meta;
    saving = store.saveMeta(meta)
      .then(() => { if (!quiet) flash('Opgeslagen ✓'); }).catch(err => flash('Opslaan mislukt: ' + err.message)).finally(() => { saving = null; if (saveAgain) { saveAgain = false; saveGame(true); } });
    return saving;
  }
  const meta = { ...game.meta, player: game.playerState() };
  if (game.dirty) meta.edited = true;
  const vox = game.dirty ? game.world.vox : null;
  saving = store.saveRegion(meta, vox).then(() => {
    game.meta = meta;
    if (vox) game.dirty = false;
    flash('Opgeslagen ✓');
  }).catch(err => flash('Opslaan mislukt: ' + err.message)).finally(() => { saving = null; });
  return saving;
}
function flash(t) {
  const el = $('#toast'); el.textContent = t; el.hidden = false;
  clearTimeout(flash.t); flash.t = setTimeout(() => { el.hidden = true; }, 1600);
}

$('#btn-save').addEventListener('click', () => saveGame());
$('#btn-exit').addEventListener('click', async () => {
  await saveGame();
  // de wereld blijft klaar in het geheugen: opnieuw spelen gaat meteen verder waar je was
  game.suspend();
  setInGame(null);
  $('#menu').hidden = false;
  refreshList();
  if (pendingUpdate) reloadForUpdate(); // nieuwe versie klaar: nu (in het menu) bijwerken
});
window.addEventListener('beforeunload', () => { if (game && game.running && game.dirty) saveGame(); });
// gsm: naar een andere app = de pagina kan zomaar gesloten worden, dus nu bewaren
document.addEventListener('visibilitychange', () => { diag(document.hidden ? 'naar de achtergrond' : 'terug op de voorgrond'); if (document.hidden) { try { sessionStorage.setItem('blokstad-clean', '1'); } catch { /* geen opslag */ } } if (document.hidden && game && game.running) saveGame(true); }); // naar de achtergrond: geen crash als de browser de pagina daarna sluit
window.addEventListener('pagehide', () => { diag('pagina verlaten (pagehide)'); try { sessionStorage.setItem('blokstad-clean', '1'); } catch { /* geen opslag */ } if (game && game.running) saveGame(true); });
// elke 30 s een momentopname van het geheugengebruik in het logboek (alleen tijdens het spelen)
setInterval(() => { if (!game || !game.running || document.hidden) return; try { const r = game.renderer && game.renderer.info; diag('spel', { tegels: game.world && game.world.tiles ? game.world.tiles.size : 0, geparkeerd: game.tiled && game.tiled.parked ? game.tiled.parked.size : 0, heapMB: performance.memory ? Math.round(performance.memory.usedJSHeapSize / 1e6) : null, geometrie: r ? r.memory.geometries : null, kijk: game.settings.view, x: Math.round(game.player.pos.x), z: Math.round(game.player.pos.z) }); } catch { /* niets */ } }, 30000);
// hartslag tijdens het spelen (om na een herstart te weten of de pagina zomaar wegviel)
setInterval(() => { if (game && game.running && !document.hidden) try { sessionStorage.setItem('blokstad-alive', String(Date.now())); sessionStorage.removeItem('blokstad-clean'); } catch { /* geen opslag */ } }, 3000);

// welke wereld open stond (blijft bewaard als de browser de pagina op de achtergrond herlaadt)
function setInGame(v) { if (v) setTimeout(trapHistory, 0); try { v ? sessionStorage.setItem('blokstad-ingame', JSON.stringify(v)) : sessionStorage.removeItem('blokstad-ingame'); } catch { /* geen opslag */ } }
// Safari (iPhone): het veeggebaar vanaf de linkerrand (daar zit de joystick) gaat een pagina terug en laadt de
// game opnieuw. Daarom zet de game in een wereld een eigen stap in de geschiedenis: 'terug' blijft dan binnen
// de pagina, de game vangt hem op en je blijft gewoon spelen.
let historyTrap = false;
function trapHistory() {
  if (historyTrap) return;
  try { history.pushState({ blokstad: 'spel' }, ''); historyTrap = true; } catch { /* niet ondersteund */ }
}
window.addEventListener('popstate', () => {
  if (!historyTrap) return;
  historyTrap = false;
  if (game && game.running) { diag('terug-gebaar opgevangen (in het spel gebleven)'); trapHistory(); game.toast?.('↩ Terug-gebaar genegeerd: gebruik ☰ om de wereld te verlaten'); }
});
// dezelfde wereld staat nog klaar in het geheugen?
function resumeSuspended(id) {
  if (!game || !game.suspended || !game.meta || game.meta.id !== id) return false;
  $('#menu').hidden = true;
  setInGame({ kind: game.tiled ? 'map' : 'region', id });
  game.start();
  return true;
}

// ---------- echte wereld ----------
function setMode(mode) {
  state.mode = mode;
  document.querySelectorAll('[data-mode]').forEach(b => b.classList.toggle('on', b.dataset.mode === mode));
  $('#real-panel').hidden = mode !== 'real';
  $('#fantasy-panel').hidden = mode !== 'fantasy';
  $('#real-col').hidden = mode !== 'real';
  $('#map-col').hidden = mode !== 'fantasy';
  if (mode === 'fantasy') { drawMetroMap(); drawBergMap(); giMenu(); }
  if (mode === 'real') initMap();
  try { localStorage.setItem('blokstad-mode', mode); } catch { /* geen opslag */ }
}
document.querySelectorAll('[data-mode]').forEach(b => b.addEventListener('click', () => setMode(b.dataset.mode)));

state.rsize = 256;
state.rscale = 1;
document.querySelectorAll('[data-rscale]').forEach(b => b.addEventListener('click', () => {
  state.rscale = +b.dataset.rscale;
  document.querySelectorAll('[data-rscale]').forEach(o => o.classList.toggle('on', o === b));
  const fine = state.rscale > 1;
  document.querySelectorAll('[data-rsize]').forEach(o => { o.disabled = fine && +o.dataset.rsize > 128; });
  if (fine && state.rsize > 128) document.querySelector('[data-rsize="128"]').click();
  $('#scale-help').textContent = fine
    ? 'Fijn detail: gebouwen lijken meer op het echte gebouw, maar het stuk is zwaarder. Daarom maximaal 128 m.'
    : 'Normaal detail: snel, ook op een telefoon. 256 m is een goede keuze.';
}));
function updateRealButton() {
  const big = state.rsize >= 1000;
  const km = (state.rsize / 1000).toLocaleString('nl-BE');
  $('#btn-real').textContent = big ? `⬇ Grote kaart maken (${km} × ${km} km)` : '⬇ Download echte gebouwen';
  document.querySelectorAll('[data-rscale="2"]').forEach(o => { o.disabled = big; });
  if (big && state.rscale > 1) document.querySelector('[data-rscale="1"]').click();
  if (big) $('#scale-help').textContent = 'Grote kaarten gebruiken altijd 1 blok = 1 m.';
  else if (state.rscale === 1) $('#scale-help').textContent = 'Normaal detail: snel, ook op een telefoon. 256 m is een goede keuze.';
  const tiles = Math.ceil(state.rsize / 128) ** 2;
  $('#size-help').textContent = big
    ? `Grote kaart zonder randen: ${tiles.toLocaleString('nl-BE')} stukken van 128 m. Alles downloaden duurt ongeveer ${state.rsize >= 10000 ? '30 tot 90 minuten' : state.rsize >= 5000 ? '10 tot 30 minuten' : state.rsize >= 2500 ? '3 tot 10 minuten' : '1 tot 3 minuten'} (hangt af van de OpenStreetMap-server) en neemt ${state.rsize >= 5000 ? 'honderden MB' : 'tientallen MB'} in. Je kan al spelen terwijl het downloadt.`
    : 'Eén los stuk met een rand. Wolkenkrabbers maken het hoger en zwaarder.';
}
document.querySelectorAll('[data-rsize]').forEach(b => b.addEventListener('click', () => {
  state.rsize = +b.dataset.rsize;
  document.querySelectorAll('[data-rsize]').forEach(o => o.classList.toggle('on', o === b));
  updateRealButton();
  updateRect(true);
}));

const PLACES = [
  ['Frankfurt – Skyline', 50.1113, 8.6718], ['Frankfurt – Römerberg', 50.1104, 8.6821],
  ['Frankfurt – Messeturm', 50.1123, 8.6527], ['Frankfurt – Hauptbahnhof', 50.1070, 8.6633],
  ['Brussel – Grote Markt', 50.8467, 4.3525], ['Brugge – Markt', 51.2088, 3.2242],
  ['Antwerpen – Centraal', 51.2172, 4.4211], ['Parijs – Eiffeltoren', 48.8583, 2.2945],
  ['New York – Times Square', 40.7580, -73.9855], ['Londen – The Shard', 51.5045, -0.0865],
  // steden met een echte metro (OpenStreetMap: railway=subway)
  ['Metro Brussel – De Brouckère', 50.8510, 4.3524], ['U-Bahn Frankfurt – Hauptwache', 50.1139, 8.6787],
  ['Métro Parijs – Châtelet', 48.8586, 2.3470], ['Underground Londen – Bank', 51.5133, -0.0890], ['U-Bahn Berlijn – Alexanderplatz', 52.5219, 13.4132],
  ['Luchthaven Frankfurt', 50.0379, 8.5622], ['Luchthaven Brussel', 50.9010, 4.4844], ['Haven Rotterdam – Maasvlakte', 51.9530, 4.0480],
];
function setPlace(name, lat, lon, fly = true) {
  $('#lat').value = (+lat).toFixed(5); $('#lon').value = (+lon).toFixed(5); $('#real-name').value = name;
  $('#real-where').textContent = `${name} · ${(+lat).toFixed(4)}, ${(+lon).toFixed(4)}`;
  updateRect(fly);
}

// ---------- wereldkaart (Leaflet + OpenStreetMap) ----------
let lmap = null, selRect = null, savedLayer = null;
function squareBounds(lat, lon, size) {
  const dLat = size / 2 / 110574, dLon = size / 2 / (111320 * Math.cos(lat * Math.PI / 180));
  return [[lat - dLat, lon - dLon], [lat + dLat, lon + dLon]];
}
function updateRect(fly) {
  if (!lmap) return;
  const lat = +$('#lat').value, lon = +$('#lon').value;
  if (!Number.isFinite(lat) || !Number.isFinite(lon)) return;
  selRect.setBounds(squareBounds(lat, lon, state.rsize));
  if (fly) {
    const z = state.rsize >= 10000 ? 12 : state.rsize >= 5000 ? 13 : state.rsize >= 2500 ? 14 : state.rsize >= 1000 ? 15 : state.rsize > 256 ? 16 : 17;
    lmap.setView([lat, lon], z);
  }
}
let nameReq = 0;
async function nameFor(lat, lon) {
  const my = ++nameReq;
  const fallback = `Plek ${lat.toFixed(4)}, ${lon.toFixed(4)}`;
  $('#real-name').value = fallback;
  try {
    const r = await fetch(`https://nominatim.openstreetmap.org/reverse?format=jsonv2&zoom=17&accept-language=nl&lat=${lat}&lon=${lon}`);
    const j = await r.json();
    const a = j.address || {};
    const street = a.road || a.pedestrian || a.square || a.neighbourhood || a.suburb;
    const city = a.city || a.town || a.village || a.municipality;
    const name = [city, street].filter(Boolean).join(' – ');
    if (name && my === nameReq) { $('#real-name').value = name; $('#real-where').textContent = `${name} · ${lat.toFixed(4)}, ${lon.toFixed(4)}`; }
  } catch { /* zonder internet blijft de coördinaat de naam */ }
}
function pickOnMap(lat, lon) {
  $('#lat').value = lat.toFixed(5); $('#lon').value = lon.toFixed(5);
  $('#real-where').textContent = `${lat.toFixed(4)}, ${lon.toFixed(4)}`;
  updateRect(false);
}
function initMap() {
  if (lmap) { lmap.invalidateSize(); return; }
  if (!window.L) { $('#map-note').hidden = false; $('#map-note').textContent = 'De kaart kon niet geladen worden. Je kan nog steeds coördinaten invullen.'; return; }
  const lat = +$('#lat').value, lon = +$('#lon').value;
  lmap = L.map('realmap', { worldCopyJump: true }).setView([lat, lon], 16);
  const tiles = L.tileLayer('https://tile.openstreetmap.org/{z}/{x}/{y}.png', {
    maxZoom: 19, attribution: '© <a href="https://www.openstreetmap.org/copyright" target="_blank" rel="noopener">OpenStreetMap</a>',
  }).addTo(lmap);
  let errs = 0, oks = 0;
  tiles.on('tileerror', () => { if (++errs >= 3 && !oks) $('#map-note').hidden = false; });
  tiles.on('tileload', () => { oks++; $('#map-note').hidden = true; });
  savedLayer = L.layerGroup().addTo(lmap);
  selRect = L.rectangle(squareBounds(lat, lon, state.rsize), { color: '#ffd34d', weight: 3, fillColor: '#ffd34d', fillOpacity: 0.15 }).addTo(lmap);
  selRect.bindTooltip('Dit stuk wordt gedownload', { direction: 'top' });
  let drag = null, justDragged = false;
  selRect.on('mousedown', (e) => {
    const c = selRect.getBounds().getCenter();
    drag = { dLat: c.lat - e.latlng.lat, dLon: c.lng - e.latlng.lng, moved: false };
    lmap.dragging.disable();
    L.DomEvent.stop(e);
  });
  lmap.on('mousemove', (e) => {
    if (!drag) return;
    drag.moved = true;
    pickOnMap(e.latlng.lat + drag.dLat, e.latlng.lng + drag.dLon);
  });
  const endDrag = () => {
    if (!drag) return;
    if (drag.moved) { justDragged = true; setTimeout(() => { justDragged = false; }, 50); nameFor(+$('#lat').value, +$('#lon').value); }
    drag = null; lmap.dragging.enable();
  };
  lmap.on('mouseup', endDrag);
  document.addEventListener('mouseup', endDrag);
  lmap.on('click', (e) => {
    if (justDragged) return;
    const w = e.latlng.wrap();
    pickOnMap(w.lat, w.lng);
    nameFor(w.lat, w.lng);
    $('#real-result').hidden = true;
  });
  drawSavedOnMap();
}
function drawSavedOnMap() {
  if (!savedLayer) return;
  savedLayer.clearLayers();
  for (const r of state.regions) {
    if (!r.real) continue;
    L.rectangle(squareBounds(r.real.lat, r.real.lon, r.kind === 'map' ? mapSize(r.map) : regionMeters(r)), { color: '#5fd27a', weight: 2, fillOpacity: 0.2, interactive: true })
      .bindTooltip(`${r.name} (gedownload)`).addTo(savedLayer);
  }
}
$('#lat').addEventListener('change', () => updateRect(true));
$('#lon').addEventListener('change', () => updateRect(true));
for (const [name, lat, lon] of PLACES) {
  const b = document.createElement('button');
  b.className = 'chip'; b.textContent = name;
  b.onclick = () => setPlace(name, lat, lon);
  $('#real-jumps').appendChild(b);
}

$('#search').addEventListener('submit', async (e) => {
  e.preventDefault();
  const q = $('#search-q').value.trim();
  const box = $('#search-results');
  if (!q) return;
  box.innerHTML = '<span class="help">Zoeken…</span>';
  try {
    const res = await fetch('https://nominatim.openstreetmap.org/search?format=jsonv2&limit=6&accept-language=nl&q=' + encodeURIComponent(q));
    if (!res.ok) throw new Error(res.status);
    const list = await res.json();
    box.innerHTML = list.length ? '' : '<span class="help">Niets gevonden. Probeer een andere naam.</span>';
    for (const r of list) {
      const b = document.createElement('button');
      b.type = 'button';
      b.textContent = r.display_name;
      b.onclick = () => { setPlace(r.display_name.split(',').slice(0, 2).join(',').trim(), r.lat, r.lon); box.innerHTML = ''; };
      box.appendChild(b);
    }
  } catch {
    box.innerHTML = '<span class="help">Zoeken lukt hier niet (geen verbinding met OpenStreetMap). Kies een plek hieronder of vul coördinaten in.</span>';
  }
});

document.querySelectorAll('[data-move]').forEach(b => b.addEventListener('click', () => {
  const lat = +$('#lat').value, lon = +$('#lon').value, s = state.rsize;
  const dLat = s / 110574, dLon = s / (111320 * Math.cos(lat * Math.PI / 180));
  const d = b.dataset.move;
  const nl = lat + (d === 'n' ? dLat : d === 's' ? -dLat : 0), no = lon + (d === 'e' ? dLon : d === 'w' ? -dLon : 0);
  const base = $('#real-name').value.replace(/ \((noord|zuid|oost|west)\)$/, '');
  setPlace(`${base} (${{ n: 'noord', s: 'zuid', e: 'oost', w: 'west' }[d]})`, nl, no);
  $('#real-result').hidden = true;
}));

function drawRealPreview(data, size) {
  const c = $('#real-preview');
  c.width = c.height = size;
  c.getContext('2d').putImageData(new ImageData(data, size, size), 0, 0);
  $('#real-result').hidden = false;
}

function realJob(msg, name) {
  if (state.busy) return;
  state.busy = true;
  $('#btn-real').disabled = true;
  const wrap = $('#real-progress'), bar = $('#real-bar'), txt = $('#real-text');
  wrap.hidden = false; bar.style.width = '2%'; txt.textContent = 'Starten…';
  const done = () => { state.busy = false; $('#btn-real').disabled = false; };
  ask(msg, async (m) => {
    if (m.type === 'progress') { bar.style.width = Math.round(m.p * 100) + '%'; txt.textContent = m.text; }
    else if (m.type === 'error') { txt.textContent = m.message + ' Probeer het opnieuw, of gebruik een OSM-bestand.'; bar.style.width = '0%'; done(); }
    else if (m.type === 'osmDone') {
      drawRealPreview(m.preview, m.size);
      setPlace(name || `${m.lat.toFixed(4)}, ${m.lon.toFixed(4)}`, m.lat, m.lon);
      const meta = {
        id: 'r' + Date.now().toString(36) + Math.floor(Math.random() * 1e4).toString(36),
        name: name || `Plek ${m.lat.toFixed(4)}, ${m.lon.toFixed(4)}`, x0: 0, z0: 0, size: m.size, H: m.H, ground: m.ground,
        real: { lat: m.lat, lon: m.lon, scale: m.scale }, created: Date.now(), wijk: name || 'Echte wereld', type: 'Echte wereld',
      };
      try {
        await store.saveRegion(meta, m.vox);
        bar.style.width = '100%';
        txt.textContent = `Klaar: ${m.buildings} gebouwen. Je vindt het bij “Mijn stukken”.`;
        $('#real-info').textContent = `${meta.name} · ${m.meters}×${m.meters} m · ${m.buildings} gebouwen · tot ${Math.round((m.H - m.ground) / m.scale)} m hoog.`;
      } catch (err) { txt.textContent = 'Opslaan mislukt: ' + err.message; }
      done();
      refreshList();
    }
  });
}

$('#btn-real').addEventListener('click', () => {
  const lat = parseFloat($('#lat').value), lon = parseFloat($('#lon').value);
  if (!(Math.abs(lat) <= 85) || !(Math.abs(lon) <= 180)) { $('#real-text').textContent = 'Vul een geldige breedte- en lengtegraad in.'; $('#real-progress').hidden = false; return; }
  if (state.rsize >= 1000) return createBigMap();
  realJob({ type: 'osm', lat, lon, size: state.rsize, scale: state.rscale }, $('#real-name').value.trim());
});
$('#osm-file').addEventListener('change', async (e) => {
  const f = e.target.files[0];
  e.target.value = '';
  if (!f) return;
  const text = await f.text();
  realJob({ type: 'osm', text, size: state.rsize, scale: state.rscale }, f.name.replace(/\.(osm|xml|json)$/i, '') === 'map' ? '' : f.name.replace(/\.(osm|xml|json)$/i, ''));
});

async function showReal(r) {
  setMode('real');
  setPlace(r.name, r.real.lat, r.real.lon);
  const vox = await store.loadRegionData(r.id);
  if (vox) drawRealPreview(topView(vox, r.size, r.H), r.size);
  $('#real-info').textContent = `${r.name} · ${regionMeters(r)}×${regionMeters(r)} m`;
}

// ---------- altijd de nieuwste versie ----------
const APP_VERSION = '2026-12-07a';
if ('serviceWorker' in navigator) navigator.serviceWorker.register('./sw.js').catch(() => {});
// Alleen herladen als de server een NIEUWERE versie heeft (de cache van GitHub Pages kan na een publicatie
// een paar minuten nog een oudere version.json geven: dan niet telkens herladen). Speel je op dat moment,
// dan wacht het herladen tot je terug in het menu bent: nooit midden in het spel naar de startpagina.
let pendingUpdate = false;
function checkVersion() {
  fetch('./version.json', { cache: 'no-store' }).then(r => r.json()).then(({ version }) => {
    if (!version || !(version > APP_VERSION)) return;
    if (game && game.running) { pendingUpdate = true; return; }
    reloadForUpdate();
  }).catch(() => {});
}
function reloadForUpdate() {
  diag('herladen voor update');
  let last = 0;
  try { last = +sessionStorage.getItem('blokstad-reload') || 0; } catch { /* geen opslag */ }
  if (Date.now() - last > 60000) { try { sessionStorage.setItem('blokstad-reload', String(Date.now())); } catch { /* geen opslag */ } location.reload(); }
}
checkVersion();
setInterval(() => { if (pendingUpdate && !(game && game.running)) reloadForUpdate(); }, 5000);

// start
let startMode = 'real';
try { startMode = localStorage.getItem('blokstad-mode') || 'real'; } catch { /* geen opslag */ }
setPlace('Frankfurt – Skyline', 50.1113, 8.6718);
refreshList().then(() => {
  setMode(startMode);
  // de browser herlaadde de pagina terwijl je speelde (bv. na een andere app op de gsm): meteen terug in je wereld
  let ing = null;
  try { ing = JSON.parse(sessionStorage.getItem('blokstad-ingame') || 'null'); } catch { /* geen opslag */ }
  // was de pagina tijdens het spelen weggevallen zonder dat ze netjes werd afgesloten? (de browser had geheugen nodig)
  // dan zuiniger verder: kijkafstand en verre gebouwen een stap lager, en het zeggen
  let crashed = false;
  try { const alive = +sessionStorage.getItem('blokstad-alive') || 0; const nav = performance.getEntriesByType && performance.getEntriesByType('navigation')[0]?.type; crashed = !!(ing && ing.id && alive && nav !== 'back_forward' && sessionStorage.getItem('blokstad-clean') !== '1' && Date.now() - alive < 120000); /* terug/vooruit in de geschiedenis is geen crash */ sessionStorage.removeItem('blokstad-clean'); } catch { /* geen opslag */ }
  diag('pagina geladen', { herstart: !!(ing && ing.id), crash: crashed, versie: APP_VERSION, navigatie: performance.getEntriesByType && performance.getEntriesByType('navigation')[0]?.type });
  if (crashed) {
    try {
      const st = JSON.parse(localStorage.getItem('blokstad-settings') || '{}'), before = st.view || 96;
      st.view = Math.max(48, (st.view || 96) - 32); st.lod = Math.max(400, Math.round((st.lod || 1000) * 0.7));
      localStorage.setItem('blokstad-settings', JSON.stringify(st));
      const n = (+localStorage.getItem('blokstad-crashes') || 0) + 1; localStorage.setItem('blokstad-crashes', String(n));
      setTimeout(() => game && game.toast && game.toast(`⚠ De browser had te weinig geheugen en startte de pagina opnieuw. Kijkafstand verlaagd (${before} → ${st.view} m) om dit te voorkomen.`), 4000);
    } catch { /* geen opslag */ }
  }
  if (ing && ing.id && location.hash !== '#prestatietest') { $('#menu').hidden = true; (ing.kind === 'map' ? playMap(ing.id) : play(ing.id)).catch(() => { setInGame(null); $('#menu').hidden = false; }); } // niet eerst de startpagina tonen
});

// diagnose in het pauzemenu
$('#btn-diag')?.addEventListener('click', () => { $('#diag-text').value = diagText(); game && game.showOverlay('diag'); });
// reisplanner Megatower City
// carrièremodus (js/career.js): diensten, bouwopdrachten, levels, prestaties
const careerRender = () => { if (!game || !game.career) return; $('#career-body').innerHTML = game.career.html(); };
$('#btn-career')?.addEventListener('click', () => { if (!game || !game.career) return; careerRender(); game.showOverlay('career'); });
$('#career-close')?.addEventListener('click', () => game && game.resume());
$('#career-body')?.addEventListener('click', (e) => {
  const b = e.target.closest('[data-cr]'); if (!b || !game || !game.career) return;
  const k = b.dataset.cr, C = game.career;
  if (k === 'start') { if (C.startShift()) game.resume(); else careerRender(); return; }
  if (k === 'stop') { C.endShift('afgebroken'); careerRender(); return; }
  if (k === 'wallet') { game.showWallet(); return; }
  if (k.startsWith('buy:')) { C.buyItem(k.slice(4)); careerRender(); return; } // TERRANOVA 16: winkel
  if (k.startsWith('wear:')) { C.wearItem(k.slice(5)); careerRender(); return; }
  if (k.startsWith('check:')) { const id = k.slice(6), r = C.check(id); careerRender(); const el = document.getElementById('cr-res-' + id); if (el && r) el.textContent = r.ok ? '✅ Klopt! Opdracht voltooid.' : '❌ ' + r.waarom.join(' · '); }
});
$('#btn-megaplan')?.addEventListener('click', async () => {
  if (!game || !game.mega) return;
  const m = await import('./megaplan.js'), from = $('#mp-from'), to = $('#mp-to'), hr = $('#mp-hour'), pf = $('#mp-pref');
  if (!from.options.length) {
    from.innerHTML = `<option value="me">📍 Mijn positie</option>` + m.PLACES.map(p => `<option value="${p.id}">${p.name}</option>`).join('');
    to.innerHTML = m.PLACES.map(p => `<option value="${p.id}">${p.name}</option>`).join(''); to.value = 'P:luchthaven';
    hr.innerHTML = `<option value="now">nu</option>` + Array.from({ length: 24 }, (_, h) => `<option value="${h}">${String(h).padStart(2, '0')}:00</option>`).join('');
    pf.innerHTML = Object.entries(m.PREFS).map(([k, v]) => `<option value="${k}">${v.naam}</option>`).join('');
    const run = () => {
      const P = Object.fromEntries(m.PLACES.map(p => [p.id, p])), pp = game.player.pos;
      const a = from.value === 'me' ? { id: 'me', name: 'je positie', x: pp.x, z: pp.z } : P[from.value], b = P[to.value];
      const h = hr.value === 'now' ? (game.settings.hour ?? 12) : +hr.value;
      const r = m.plan(a, b, h, pf.value); game.mega.lastPlan = r; game.mega.lastPref = pf.value;
      $('#mp-result').innerHTML = m.planHtml(r);
      // alternatieve verbindingen (andere voorkeuren die een andere route geven)
      const sig = (x) => x.legs.map(l => l.mode === 'wandelen' ? 'w' : l.line).join('>'), mins = (s) => Math.max(1, Math.round(s / 60));
      const alts = m.alternatives(a, b, h).filter(x => sig(x) !== sig(r));
      game.mega.alts = alts;
      $('#mp-alts').innerHTML = alts.length ? '<b>Andere verbindingen</b><br>' + alts.map((x, i) => `<div>${x.voorkeuren.join(' / ')}: aankomst ${m.fmtTime(x.arr)} · ${mins(x.arr - x.dep)} min · ${x.overstappen} overstap${x.overstappen === 1 ? '' : 'pen'} · ${x.wandelen} m wandelen · ${x.legs.filter(l => l.mode !== 'wandelen').map(l => l.line).join(' → ')} <button class="btn small" data-alt="${i}">Kies</button></div>`).join('') : '<span class="muted">Geen andere verbinding: elke voorkeur geeft dezelfde route.</span>';
    };
    for (const el of [from, to, hr, pf]) el.addEventListener('change', run);
    $('#mp-alts').addEventListener('click', (e) => { const bt = e.target.closest('[data-alt]'); if (!bt) return; const x = game.mega.alts[+bt.dataset.alt]; if (!x) return; game.mega.lastPlan = x; $('#mp-result').innerHTML = m.planHtml(x); });
    $('#mp-close').addEventListener('click', () => game.resume());
    // routebegeleiding stap voor stap (js/routeguide.js): lopen, wachten, instappen, overstappen, aankomen
    $('#mp-nav').addEventListener('click', async () => { const r = game.mega.lastPlan; if (r && r.legs.length) { const G = await import('./routeguide.js'), P = Object.fromEntries(m.PLACES.map(p => [p.id, p])), b = P[to.value];
      game.mega.navTo = null; game.mega.guide = new G.RouteGuide(game, r, b, (f) => m.plan(f, b, game.settings.hour ?? 12, game.mega.lastPref || 'snelste')); game.toast(`🧭 Begeleiding naar ${b.name} · ${r.overstappen} overstap${r.overstappen === 1 ? '' : 'pen'} · aankomst volgens dienstregeling`); game.resume(); return; }
      const r0 = r; const first = r && (r.legs.find(l => l.mode !== 'wandelen')?.from || r.legs[r.legs.length - 1].to); if (first) { const ride = r.legs.find(l => l.mode !== 'wandelen'), pp = game.player.pos, hm = (t) => `${String(Math.floor(t / 3600) % 24).padStart(2, '0')}:${String(Math.floor(t / 60) % 60).padStart(2, '0')}`;
      if (Math.hypot(first.x - pp.x, first.z - pp.z) < 25) game.toast(ride ? `🚉 Je staat al bij ${first.name}: neem de ${ride.line} richting ${ride.dir} (${ride.perron ? `perron ${ride.perron}, ` : ''}vertrek ${hm(ride.dep)})` : `Je bent er al`);
      else { game.mega.navTo = { name: first.name, x: first.x, z: first.z }; game.toast(`🧭 Navigatie naar ${first.name}${ride ? ` · daar de ${ride.line} richting ${ride.dir} (${hm(ride.dep)})` : ''}`); } } game.resume(); });
    game.mega.planRun = run;
  }
  game.mega.planRun(); game.showOverlay('megaplan');
});
// ---------- prestatietest op dit toestel (js/perftest.js) ----------
// Start: eigen instellingen bewaren (sessionStorage), vast profiel zetten, herladen met #prestatietest (schoon geheugen).
// Na de test: instellingen terug, resultaat tonen en kopiëren.
$('#btn-perftest')?.addEventListener('click', async () => {
  const m = await import('./perftest.js');
  const cur = localStorage.getItem('blokstad-settings');
  try { sessionStorage.setItem('tn-perf-restore', cur === null ? '__none__' : cur); } catch { /* geen opslag */ }
  const st = (() => { try { return JSON.parse(cur || '{}') || {}; } catch { return {}; } })();
  localStorage.setItem('blokstad-settings', JSON.stringify({ ...st, ...m.PROFILE }));
  location.hash = 'prestatietest'; location.reload();
});
async function perfTestRun() {
  const m = await import('./perftest.js'), hud = $('#perf-hud');
  const restore = () => { try { const r = sessionStorage.getItem('tn-perf-restore'); if (r !== null) { if (r === '__none__') localStorage.removeItem('blokstad-settings'); else localStorage.setItem('blokstad-settings', r); sessionStorage.removeItem('tn-perf-restore'); } } catch { /* geen opslag */ } };
  history.replaceState(null, '', location.pathname + location.search);
  try {
    hud.hidden = false; hud.textContent = '📊 Prestatietest: Megatower City laden…';
    $('#menu').hidden = true;
    await playMap(MEGA.id);
    for (let i = 0; i < 600 && !(game && game.running && game.mega); i++) await new Promise(r => setTimeout(r, 200));
    const res = await m.runPerfTest(game, (i, S) => { hud.textContent = `📊 Prestatietest ${i + 1}/${m.SCENES.length}: ${S.naam} (niet bewegen)`; });
    res.versie = APP_VERSION;
    restore(); hud.hidden = true;
    $('#perf-result').innerHTML = m.resultHtml(res);
    $('#perf-json').value = JSON.stringify(res);
    window.__perfResult = res;
    game.setPaused?.(true); game.showOverlay('perf');
  } catch (e) { restore(); hud.textContent = '📊 Prestatietest mislukt: ' + (e && e.message || e); diag('prestatietest mislukt', String(e && e.message || e)); }
}
$('#perf-copy')?.addEventListener('click', async () => { const t = $('#perf-json'); t.hidden = false; t.select(); try { await navigator.clipboard.writeText(t.value); flash('Gekopieerd ✓'); } catch { document.execCommand && document.execCommand('copy'); flash('Gekopieerd ✓'); } });
$('#perf-close')?.addEventListener('click', () => { location.reload(); });
if (location.hash === '#prestatietest') setTimeout(perfTestRun, 300);
// live OV-kaart Megatower City (pauzemenu en grote kaart)
const openOvMap = async () => { if (!game || !game.mega) return; const m = await import('./ovmap.js'); m.openOvMap(game); };
$('#btn-ovmap')?.addEventListener('click', openOvMap);
$('#btn-map-ov')?.addEventListener('click', openOvMap);
$('#btn-ovdiag')?.addEventListener('click', async () => { if (!game) return; $('#diag-text').value = 'OV-diagnose loopt…'; game.showOverlay('diag'); const m = await import('./ovdiag.js'); const r = await m.runOvDiag(game); $('#diag-text').value = m.ovDiagText(r); });
// ---------- samen spelen (proef, js/multiplayer.js + server/mp-server.mjs) ----------
const mpRoom = () => 'w:' + String(game?.meta?.id || 'wereld').replace(/[^\w:.-]/g, '_').slice(0, 44);
function mpRender() {
  const M = game?.mp, on = M && M.status === 'verbonden';
  $('#sp-status').textContent = M ? `${M.status}${on ? ` als ${M.myName} · wereld ${M.room}` : ''}` : 'Niet verbonden.';
  $('#sp-connect').hidden = !!on; $('#sp-leave').hidden = !on;
  $('#sp-players').textContent = on ? `Andere spelers: ${[...M.others.values()].map(o => o.name).join(', ') || 'nog niemand'}` : '';
  $('#sp-chat').innerHTML = (M?.chat || []).slice(-30).map(c => `<div>${c.text.replace(/[&<>]/g, ch => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;' }[ch]))}</div>`).join('');
}
$('#btn-mp')?.addEventListener('click', () => {
  if (!game) return;
  let st = {}; try { st = JSON.parse(localStorage.getItem('terranova-mp') || '{}') || {}; } catch { /* */ }
  $('#sp-url').value = st.url || 'ws://localhost:8787'; $('#sp-name').value = st.name || '';
  mpRender(); game.showOverlay('mp');
  clearInterval(game.mpTimer); game.mpTimer = setInterval(() => { if ($('#ov-mp').hidden) return clearInterval(game.mpTimer); mpRender(); }, 1000);
});
$('#sp-connect')?.addEventListener('click', async () => {
  const url = $('#sp-url').value.trim(), name = $('#sp-name').value.trim();
  if (!/^wss?:\/\//.test(url)) return flash('Adres moet beginnen met ws:// of wss://');
  if (name.length < 2) return flash('Kies een naam (minstens 2 tekens)');
  try { localStorage.setItem('terranova-mp', JSON.stringify({ url, name })); } catch { /* */ }
  game.mp?.close();
  const m = await import('./multiplayer.js');
  game.mp = new m.Multiplayer(game, { url, name, token: $('#sp-token').value, buildToken: $('#sp-build')?.value || '', room: mpRoom() });
  mpRender(); await game.mp.connect(); mpRender();
});
$('#sp-leave')?.addEventListener('click', () => { game?.mp?.close(); if (game) game.mp = null; mpRender(); });
const mpSend = () => { const t = $('#sp-say').value.trim(); if (!t || !game?.mp) return; game.mp.sendChat(t); $('#sp-say').value = ''; };
$('#sp-send')?.addEventListener('click', mpSend);
$('#sp-say')?.addEventListener('keydown', (e) => { e.stopPropagation(); if (e.key === 'Enter') mpSend(); });
$('#sp-share')?.addEventListener('click', () => {
  const M = game?.mp; if (!M) return;
  const p = game.player.pos; let best = game.drive?.a || null, bd = 80;
  if (!best) for (const a of game.traffic?.agents || []) { if (a.dead || a.kind === 'walk') continue; const h = game.traffic.behind(a, 0, {}); const d = Math.hypot(h.x - p.x, h.z - p.z); if (d < bd) { bd = d; best = a; } }
  if (!best) return flash('Geen voertuig in de buurt');
  const h = game.traffic.behind(best, 0, {});
  M.shareLook(`${{ bus: 'bus', tram: 'tram', metro: 'metro', train: 'trein', car: 'auto' }[best.kind] || best.kind}${best.line ? ' ' + best.line : ''}`, h.x, h.z); flash('Gedeeld ✓');
});
$('#sp-close')?.addEventListener('click', () => game && game.resume());
// TERRANOVA 16 fase 6: reisplanner over het geladen OV-net (werelden zonder eigen planner)
$('#btn-localplan')?.addEventListener('click', async () => {
  // 19.0: Greenisland heeft metro, tram en bussen buiten het verkeersnet → planner over de echte lijnen (js/greenplan.js)
  if (game && game.isGreen && game.isGreen()) {
    const P = await import('./greenplan.js'), W = await import('./greenisland.js');
    game.greenPlan ||= P.buildGreenGraph(W.LINES, W.BUS_LINES);
    const names = [...new Set(game.greenPlan.nodes.filter(n => n.kind !== 'bus').map(n => n.name))].sort();
    $('#lp-to').innerHTML = names.map(n => `<option>${n.replace(/[&<>"]/g, c => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;' }[c]))}</option>`).join('');
    $('#lp-out').textContent = `${names.length} stations (trein, metro, tram) op Greenisland.`; game.showOverlay('localplan'); return;
  }
  if (!game || !game.traffic) return; const m = await import('./localplan.js'), G = m.buildGraph(game.traffic.net); game.localGraph = G;
  $('#lp-to').innerHTML = G.names.map(n => `<option>${n.replace(/[&<>"]/g, c => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;' }[c]))}</option>`).join('') || '<option value="">(geen haltes in de buurt)</option>';
  $('#lp-out').textContent = G.names.length ? `${G.stops.length} haltes geladen.` : 'Geen OV-haltes in het geladen gebied.'; game.showOverlay('localplan');
});
$('#lp-go')?.addEventListener('click', async () => {
  if (game && game.greenPlan && game.isGreen && game.isGreen()) { const P = await import('./greenplan.js'), n = game.greenPlan.nodes.find(q => q.name === $('#lp-to').value); if (!n) return; const r = P.planGreen(game.greenPlan, { x: game.player.pos.x, z: game.player.pos.z }, n); window.__localPlan = r; $('#lp-out').textContent = P.planGreenText(r); return; }
  if (!game || !game.localGraph) return; const m = await import('./localplan.js'), r = m.planLocal(game.traffic.net, { x: game.player.pos.x, z: game.player.pos.z }, $('#lp-to').value, game.localGraph); window.__localPlan = r; $('#lp-out').textContent = m.planText(r); });
$('#lp-close')?.addEventListener('click', () => game && game.showOverlay('pause'));
// TERRANOVA 16 fase 5: scherm Bewoners
async function showSociety() { if (!game) return; const m = await import('./societyview.js'); $('#soc-dow').value = Number.isInteger(game.settings.dag) ? String(game.settings.dag) : ''; window.__society = await m.renderSociety(game, $('#soc-body')); }
$('#btn-society')?.addEventListener('click', async () => { if (!game) return; game.showOverlay('society'); await showSociety(); });
$('#soc-dow')?.addEventListener('change', () => { if (game) { const d = $('#soc-dow').value; if (d === '') delete game.settings.dag; else game.settings.dag = +d; try { localStorage.setItem('blokstad-settings', JSON.stringify(game.settings)); } catch { /* geen opslag */ } } showSociety(); }); // de stad volgt de gekozen dag
$('#soc-close')?.addEventListener('click', () => game && game.showOverlay('pause'));
$('#btn-memdiag')?.addEventListener('click', async () => { if (!game) return; const m = await import('./memdiag.js'); const r = m.memReport(game); window.__memReport = r; $('#diag-text').value = m.memText(r); game.showOverlay('diag'); });
$('#diag-copy')?.addEventListener('click', async () => { const t = $('#diag-text'); t.select(); try { await navigator.clipboard.writeText(t.value); flash('Gekopieerd ✓'); } catch { document.execCommand && document.execCommand('copy'); flash('Gekopieerd ✓'); } });
$('#diag-close')?.addEventListener('click', () => game && game.resume());
window.addEventListener('error', (e) => diag('fout', String(e.message || e).slice(0, 200)));
window.addEventListener('unhandledrejection', (e) => diag('fout (belofte)', String(e.reason && e.reason.message || e.reason).slice(0, 200)));

// TERRANOVA 17.0: wereldkiezer bovenaan het menu: elke kaart start de wereld via de bestaande knop (zelfde gedrag)
for (const el of document.querySelectorAll('.tn-world[data-world]')) el.addEventListener('click', () => { const b = document.getElementById(el.dataset.world); if (b) b.click(); });
