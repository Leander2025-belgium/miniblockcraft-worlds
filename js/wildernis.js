// TERRANOVA 16 fase 2 — Wildernis: een nieuwe, volledig zelfgegenereerde natuurwereld van 8 × 8 km met een zaadgetal
// (seed). Zelfde zaadgetal = exact dezelfde wereld; een ander zaadgetal = een andere wereld.
// - continenten en zee, heuvels, bergketens met besneeuwde toppen;
// - rivieren die van het binnenland naar zee slingeren en in de bergen smaller worden;
// - biomen volgens temperatuur en vochtigheid: woestijn, steppe, grasland, loofbos, naaldbos (taiga), moeras, toendra,
//   gebergte, strand en zee — elk met eigen bodem, planten en bomen;
// - ondergrond in lagen (aarde, steen, diepsteen, bodemrots) met kolen, ijzer, goud en diamant, en grotten.
// Alles is deterministisch per tegel van 128 m (zoals de andere werelden): elke tegel past op zijn buren.
// De bestaande werelden veranderen niet: dit is een aparte wereld met eigen ID.
import { B } from './blocks.js';
import { hash, noise, placeTreeVariety } from './city.js';

export const T = 128, TILES = 64, SIZE = T * TILES, G = 80; // G: zeeniveau (water tot en met G − 1)
export const DEFAULT_SEED = 1616;
export const META = {
  id: 'wildernis', name: 'Wildernis', kind: 'proc', tile: T,
  tilesX: TILES, tilesZ: TILES, tiles: TILES,
  ground: G, version: 2, superTiles: 4, miniStep: 2, groundColor: [0.36, 0.5, 0.28], maxH: 520, wildernis: true, // 17.0: versie 2 (dorpen, wegen, bruggen, torens)
};
// ID met een eigen zaadgetal: 'wildernis' (standaard) of 'wildernis-<getal>'
export function seedFromId(id) { const m = /^wildernis-(\d{1,9})$/.exec(String(id || '')); return m ? +m[1] : DEFAULT_SEED; }
export function idForSeed(seed) { seed = Math.abs(Math.floor(+seed || 0)) % 1e9; return seed === DEFAULT_SEED ? 'wildernis' : 'wildernis-' + seed; }

// ---------- ruis ----------
const ROT = []; for (let i = 0; i < 8; i++) { const a = i * 0.91 + 0.3; ROT.push([Math.cos(a), Math.sin(a)]); }
function fbm(x, z, oct, s) {
  let a = 0, amp = 1, sum = 0, f = 1;
  for (let i = 0; i < oct; i++) { const [c, n] = ROT[i]; a += (noise((x * c - z * n) * f + 17.3 * i, (x * n + z * c) * f - 9.1 * i, s + i) * 2 - 1) * amp; sum += amp; amp *= 0.5; f *= 2.05; }
  return a / sum;
}
function ridged(x, z, oct, s) {
  let a = 0, amp = 1, sum = 0, f = 1, w = 1;
  for (let i = 0; i < oct; i++) { const [c, n] = ROT[i]; let v = 1 - Math.abs(noise((x * c - z * n) * f + 7.7 * i, (x * n + z * c) * f + 3.3 * i, s + i) * 2 - 1); v *= v; v *= w; w = Math.min(1, v * 1.8); a += v * amp; sum += amp; amp *= 0.5; f *= 2.1; }
  return a / sum;
}
const sstep = (a, b, x) => { const t = Math.max(0, Math.min(1, (x - a) / (b - a))); return t * t * (3 - 2 * t); };
const lerp = (a, b, t) => a + (b - a) * t;
// 3D-waardenruis voor grotten
function h3(x, y, z, s) { return hash(x * 7919 + y, z * 104729 - y * 31, s); }
function noise3(x, y, z, s) {
  const ix = Math.floor(x), iy = Math.floor(y), iz = Math.floor(z), fx = x - ix, fy = y - iy, fz = z - iz;
  const ux = fx * fx * (3 - 2 * fx), uy = fy * fy * (3 - 2 * fy), uz = fz * fz * (3 - 2 * fz);
  const c = (dx, dy, dz) => h3(ix + dx, iy + dy, iz + dz, s);
  const x00 = lerp(c(0, 0, 0), c(1, 0, 0), ux), x10 = lerp(c(0, 1, 0), c(1, 1, 0), ux), x01 = lerp(c(0, 0, 1), c(1, 0, 1), ux), x11 = lerp(c(0, 1, 1), c(1, 1, 1), ux);
  return lerp(lerp(x00, x10, uy), lerp(x01, x11, uy), uz);
}

// ---------- landschap ----------
// hoogte t.o.v. zeeniveau (m) en of hier een rivier loopt
export function terrain(x, z, seed = DEFAULT_SEED) {
  const s = (seed * 131) % 100003;
  // rand van de wereld: zee
  const edge = Math.min(x, z, SIZE - x, SIZE - z), edgeK = sstep(0, 900, edge);
  const cont = fbm(x / 2600, z / 2600, 3, s + 1) * 0.9 + 0.25;
  let h = lerp(-30, cont * 60 + 10, edgeK);
  h += fbm(x / 520, z / 520, 4, s + 11) * 16 * edgeK;
  const mmask = sstep(0.1, 0.5, fbm(x / 2100, z / 2100, 2, s + 21)) * edgeK;
  if (mmask > 0) h += Math.pow(ridged(x / 820, z / 820, 5, s + 31), 1.5) * 260 * mmask;
  // rivieren: smalle dalen waar een trage ruis door nul gaat; in de bergen smaller, in zee verdwenen
  const rv = Math.abs(fbm(x / 1700, z / 1700, 3, s + 41) + fbm(x / 260, z / 260, 1, s + 43) * 0.04);
  let river = 0;
  if (h > -3) {
    const width = 0.012 + 0.018 * (1 - sstep(30, 160, h));
    river = 1 - sstep(width, width * 2.6, rv);
    if (river > 0) h = lerp(h, Math.min(h, -3.5 + rv * 40), river);
  }
  return { h, river };
}
// temperatuur en vochtigheid (0..1); hoogte maakt kouder
export function climate(x, z, h, seed = DEFAULT_SEED) {
  const s = (seed * 131) % 100003;
  const temp = 0.5 + fbm(x / 3400, z / 3400, 3, s + 51) * 0.75 - Math.max(0, h - 40) / 260;
  const moist = 0.5 + fbm(x / 2600, z / 2600, 3, s + 61) * 0.75;
  return { temp, moist };
}
export const BIOMES = {
  zee: 'Zee', strand: 'Strand', rivier: 'Rivier', woestijn: 'Woestijn', steppe: 'Steppe', grasland: 'Grasland', loofbos: 'Loofbos',
  taiga: 'Naaldbos (taiga)', moeras: 'Moeras', toendra: 'Toendra', gebergte: 'Gebergte', toppen: 'Besneeuwde toppen',
};
export function biomeAt(x, z, seed = DEFAULT_SEED) {
  const { h, river } = terrain(x, z, seed);
  return biomeOf(x, z, h, river, seed);
}
function biomeOf(x, z, h, river, seed) {
  if (h < -1.5) return river > 0.5 ? 'rivier' : 'zee';
  if (h < 2.5 && river < 0.3) return 'strand';
  if (h > 190) return 'toppen';
  if (h > 120) return 'gebergte';
  const { temp, moist } = climate(x, z, h, seed);
  if (temp < 0.22) return 'toendra';
  if (temp < 0.4) return 'taiga';
  if (moist > 0.7 && h < 25) return 'moeras';
  if (temp > 0.68 && moist < 0.32) return 'woestijn';
  if (temp > 0.6 && moist < 0.45) return 'steppe';
  if (moist > 0.52) return 'loofbos';
  return 'grasland';
}
export function groundAt(x, z, seed = DEFAULT_SEED) { return G + Math.max(-1, Math.round(terrain(x, z, seed).h)); }
export function zoneName(x, z, seed = DEFAULT_SEED) { const v = villageNear(x, z, seed, 60); if (v) return 'Dorp ' + v.name; const t = towerNear(x, z, seed, 20); if (t) return 'Uitkijktoren ' + t.name; return BIOMES[biomeAt(x, z, seed)]; }

// ---------- TERRANOVA 17.0: dorpen, wegen, bruggen en uitkijktorens ----------
// Per vak van 1024 m hoogstens één dorp, op vlak genoeg grasland, bos of steppe boven zeeniveau; dorpen zijn met hun
// buur naar het oosten en het zuiden verbonden door een grindweg (houten brug over water). Uitkijktorens op een
// heuveltop per vak van 512 m (ontdekkingsplekken). Alles deterministisch per zaadgetal.
const VC = 1024, VILLAGE_NAMES = ['Eikendal', 'Beekhoven', 'Heiderode', 'Veldhem', 'Lindegem', 'Rotsbeek', 'Varenwoud', 'Molenrode', 'Kreekdorp', 'Berkenhout', 'Zandhoven', 'Hoogveld', 'Dennenrode', 'Wilgenbroek', 'Klaverdam', 'Steenwijk'];
const vCache = new Map();
export function villages(seed = DEFAULT_SEED) {
  if (vCache.has(seed)) return vCache.get(seed);
  const n = SIZE / VC, out = new Map();
  for (let cz = 0; cz < n; cz++) for (let cx = 0; cx < n; cx++) {
    const x = Math.round((cx + 0.25 + 0.5 * hash(cx, cz, seed + 301)) * VC), z = Math.round((cz + 0.25 + 0.5 * hash(cz, cx, seed + 302)) * VC);
    const b = biomeAt(x, z, seed); if (!['grasland', 'loofbos', 'taiga', 'steppe'].includes(b)) continue;
    let lo = 1e9, hi = -1e9; for (const [dx, dz] of [[0, 0], [-30, 0], [30, 0], [0, -30], [0, 30], [-22, -22], [22, 22], [-22, 22], [22, -22]]) { const g = groundAt(x + dx, z + dz, seed); lo = Math.min(lo, g); hi = Math.max(hi, g); }
    if (lo < G + 2 || hi - lo > 6 || hi > G + 70) continue;
    out.set(cx + ',' + cz, { cx, cz, x, z, y: groundAt(x, z, seed), name: VILLAGE_NAMES[(cx * 7 + cz * 3 + seed) % VILLAGE_NAMES.length] });
  }
  vCache.set(seed, out); return out;
}
export function villageNear(x, z, seed = DEFAULT_SEED, r = 60) { for (const v of villages(seed).values()) if (Math.hypot(v.x - x, v.z - z) < r) return v; return null; }
export function roadsOf(seed = DEFAULT_SEED) { const V = villages(seed), R = []; for (const v of V.values()) for (const [dx, dz] of [[1, 0], [0, 1]]) { const w = V.get((v.cx + dx) + ',' + (v.cz + dz)); if (w) R.push([v, w]); } return R; }
const tCache = new Map();
export function towers(seed = DEFAULT_SEED) {
  if (tCache.has(seed)) return tCache.get(seed);
  const out = [], C = 512, n = SIZE / C;
  for (let cz = 0; cz < n; cz++) for (let cx = 0; cx < n; cx++) {
    if (hash(cx, cz, seed + 401) > 0.3) continue;
    let best = null; for (let i = 0; i < 9; i++) { const x = cx * C + 60 + Math.floor(hash(i, cx * 31 + cz, seed + 402) * (C - 120)), z = cz * C + 60 + Math.floor(hash(cz * 31 + cx, i, seed + 403) * (C - 120)), g = groundAt(x, z, seed); if (!best || g > best.y) best = { x, z, y: g }; }
    const b = biomeAt(best.x, best.z, seed); if (best.y < G + 25 || b === 'toppen' || b === 'zee' || b === 'rivier') continue;
    let lo = 1e9, hi = -1e9; for (const [dx, dz] of [[-2, -2], [2, 2], [-2, 2], [2, -2]]) { const g = groundAt(best.x + dx, best.z + dz, seed); lo = Math.min(lo, g); hi = Math.max(hi, g); }
    if (hi - lo > 3) continue;
    out.push({ ...best, name: ['Arendsnest', 'Valkenhorst', 'Wolkenwacht', 'Zonnekop', 'Stormberg', 'Uilenhoek'][(cx + cz * 5) % 6] });
  }
  tCache.set(seed, out); return out;
}
export function towerNear(x, z, seed = DEFAULT_SEED, r = 20) { for (const t of towers(seed)) if (Math.hypot(t.x - x, t.z - z) < r) return t; return null; }
// op een tegel zetten (na de bomen): wegen eerst, dan dorpen en torens; set(x, y, z, b, force) in tegelcoördinaten
function settlements(X0, Z0, set, seed, st) {
  const inT = (x, z) => x >= X0 - 40 && x < X0 + T + 40 && z >= Z0 - 40 && z < Z0 + T + 40;
  // grindwegen tussen dorpen (3 m breed), brug over water
  for (const [a, b] of roadsOf(seed)) {
    const x0 = Math.min(a.x, b.x) - 4, x1 = Math.max(a.x, b.x) + 4, z0 = Math.min(a.z, b.z) - 4, z1 = Math.max(a.z, b.z) + 4;
    if (x1 < X0 || x0 >= X0 + T || z1 < Z0 || z0 >= Z0 + T) continue;
    const L = Math.hypot(b.x - a.x, b.z - a.z), ux = (b.x - a.x) / L, uz = (b.z - a.z) / L;
    for (let s = 0; s <= L; s += 0.7) {
      const cx = a.x + ux * s, cz = a.z + uz * s; if (!inT(cx, cz)) continue;
      if (Math.hypot(cx - a.x, cz - a.z) < 34 || Math.hypot(cx - b.x, cz - b.z) < 34) continue; // in het dorp: het dorpsplein neemt het over
      for (let w = -1.5; w <= 1.5; w += 0.7) {
        const x = Math.floor(cx - uz * w), z = Math.floor(cz + ux * w), lx = x - X0, lz = z - Z0; if (lx < 0 || lz < 0 || lx >= T || lz >= T) continue;
        const g = groundAt(x, z, seed);
        if (g < G) { set(lx, G, lz, B.PLANKS, true); for (let y = G + 1; y <= G + 4; y++) set(lx, y, lz, 0, true); if (Math.abs(w) > 1.2 && (Math.floor(s) % 3 === 0)) set(lx, G + 1, lz, B.POST, true); st.brug++; }
        else { set(lx, g, lz, B.GRAVEL, true); for (let y = g + 1; y <= g + 5; y++) set(lx, y, lz, 0, true); st.weg++; }
      }
    }
  }
  // dorpen: plein met waterput, een kring huizen
  for (const v of villages(seed).values()) {
    if (!inT(v.x, v.z)) continue;
    for (let dz = -9; dz <= 9; dz++) for (let dx = -9; dx <= 9; dx++) { const r = Math.hypot(dx, dz); if (r > 9) continue; const lx = v.x + dx - X0, lz = v.z + dz - Z0; if (lx < 0 || lz < 0 || lx >= T || lz >= T) continue;
      for (let y = v.y - 3; y < v.y; y++) set(lx, y, lz, B.STONE, true); set(lx, v.y, lz, r < 1.6 ? B.WATER : r < 2.6 ? B.COBBLE : B.GRAVEL, true); for (let y = v.y + 1; y <= v.y + 8; y++) set(lx, y, lz, 0, true);
      if (r >= 1.6 && r < 2.6) set(lx, v.y + 1, lz, B.COBBLE, true); }
    const nh = 6 + Math.floor(hash(v.cx, v.cz, seed + 311) * 5);
    for (let i = 0; i < nh; i++) {
      const ang = (i / nh) * Math.PI * 2 + hash(i, v.cx, seed + 312) * 0.3, rr = 18 + hash(i, v.cz, seed + 313) * 10;
      const hx = Math.round(v.x + Math.cos(ang) * rr), hz = Math.round(v.z + Math.sin(ang) * rr), gy = groundAt(hx, hz, seed);
      if (gy < G + 1) continue;
      const wall = [B.PLANKS, B.BRICK, B.PLASTER_BEIGE, B.LIMESTONE][Math.floor(hash(hx, hz, seed + 314) * 4)], roof = hash(hz, hx, seed + 315) < 0.5 ? B.ROOF_RED : B.CLAY_ROOF;
      const face = Math.abs(Math.cos(ang)) > Math.abs(Math.sin(ang)) ? (Math.cos(ang) > 0 ? 'w' : 'o') : (Math.sin(ang) > 0 ? 'n' : 'z'); // deur naar het plein
      for (let dz = -3; dz <= 3; dz++) for (let dx = -3; dx <= 3; dx++) {
        const lx = hx + dx - X0, lz = hz + dz - Z0; if (lx < 0 || lz < 0 || lx >= T || lz >= T) continue;
        const edge = Math.abs(dx) === 3 || Math.abs(dz) === 3;
        for (let y = gy - 4; y < gy; y++) set(lx, y, lz, B.STONE, true); set(lx, gy, lz, edge ? B.COBBLE : B.PLANKS, true);
        for (let y = gy + 1; y <= gy + 9; y++) set(lx, y, lz, 0, true);
        const door = (face === 'w' && dx === -3 && dz === 0) || (face === 'o' && dx === 3 && dz === 0) || (face === 'n' && dz === -3 && dx === 0) || (face === 'z' && dz === 3 && dx === 0);
        if (edge) for (let y = gy + 1; y <= gy + 3; y++) set(lx, y, lz, door ? (y === gy + 1 ? B.DOOR_SHUT : y === gy + 2 ? B.DOOR_SHUT_TOP : wall) : (y === gy + 2 && (dx === 0 || dz === 0) ? B.GLASS : wall), true);
        const k = Math.max(Math.abs(dx), Math.abs(dz)); set(lx, gy + 4 + (3 - k), lz, roof, true); // piramidedak
        if (!edge && dx === 1 && dz === 1) set(lx, gy + 1, lz, B.BED, true);
        if (!edge && dx === -1 && dz === -1) set(lx, gy + 1, lz, B.TABLE, true);
      }
      st.huizen++;
    }
    st.dorpen++;
  }
  // uitkijktorens: 3 × 3 natuursteen, 12 m hoog, ladder binnen, platform met borstwering
  for (const t of towers(seed)) {
    if (!inT(t.x, t.z)) continue;
    for (let dz = -2; dz <= 2; dz++) for (let dx = -2; dx <= 2; dx++) {
      const lx = t.x + dx - X0, lz = t.z + dz - Z0; if (lx < 0 || lz < 0 || lx >= T || lz >= T) continue;
      const ring = Math.max(Math.abs(dx), Math.abs(dz));
      for (let y = t.y - 3; y <= t.y; y++) set(lx, y, lz, B.STONE, true);
      if (ring <= 1) for (let y = t.y + 1; y <= t.y + 12; y++) set(lx, y, lz, dx === 0 && dz === 0 ? B.LADDER : (ring === 1 && !(dx === 0 && dz === 1 && y <= t.y + 2)) ? B.ASHLAR : 0, true);
      set(lx, t.y + 13, lz, dx === 0 && dz === 0 ? B.LADDER : B.PLANKS, true);
      if (ring === 2) set(lx, t.y + 14, lz, B.ASHLAR, true);
      if (ring <= 1) for (let y = t.y + 14; y <= t.y + 16; y++) set(lx, y, lz, 0, true);
    }
    st.torens++;
  }
}
// begin op droog grasland of bos zo dicht mogelijk bij het midden
export function spawnFor(seed = DEFAULT_SEED) {
  for (let r = 0; r < 3000; r += 40) for (let a = 0; a < 16; a++) {
    const x = SIZE / 2 + Math.cos(a / 16 * Math.PI * 2) * r, z = SIZE / 2 + Math.sin(a / 16 * Math.PI * 2) * r;
    const b = biomeAt(x, z, seed); if (['grasland', 'loofbos', 'steppe', 'taiga'].includes(b)) return { x: Math.floor(x) + 0.5, y: groundAt(x, z, seed) + 2, z: Math.floor(z) + 0.5, yaw: 0, pitch: 0.15 };
  }
  return { x: SIZE / 2, y: G + 60, z: SIZE / 2, yaw: 0, pitch: 0.2 };
}

// ---------- bomen en planten ----------
function spruce(x, z, gy, h, set, leaf = B.PINE_LEAVES) {
  for (let y = gy + 1; y <= gy + h; y++) set(x, y, z, B.SPRUCE, true);
  for (let y = gy + 3; y <= gy + h + 1; y++) {
    const r = Math.max(0, Math.round((gy + h + 1 - y) / 3.2)) + ((y - gy) % 2 ? 0 : -1);
    for (let dx = -r; dx <= r; dx++) for (let dz = -r; dz <= r; dz++) if (dx * dx + dz * dz <= r * r + 0.5 && (dx || dz || y > gy + h)) set(x + dx, y, z + dz, leaf);
  }
}
function cactus(x, z, gy, h, set) { for (let y = gy + 1; y <= gy + h; y++) set(x, y, z, B.HEDGE, true); }

// ---------- een tegel van 128 × 128 m ----------
const ORES = [[B.COAL_ORE, 0.014, 0, 999], [B.IRON_ORE, 0.009, 0, G - 10], [B.GOLD_ORE, 0.004, 0, G - 40], [B.DIAMOND_ORE, 0.0018, 0, G - 60]];
export function generateTile(tx, tz, seed = DEFAULT_SEED) {
  const X0 = tx * T, Z0 = tz * T, P = 3, N = T + 2 * P;
  const hs = new Float32Array(N * N), rv = new Float32Array(N * N);
  for (let z = 0; z < N; z++) for (let x = 0; x < N; x++) { const t = terrain(X0 + x - P, Z0 + z - P, seed); hs[z * N + x] = t.h; rv[z * N + x] = t.river; }
  const H0 = (x, z) => hs[(z + P) * N + (x + P)];
  let lo = 1e9, hi = 0;
  const top = new Int16Array(T * T), bio = new Array(T * T);
  for (let z = 0; z < T; z++) for (let x = 0; x < T; x++) {
    const h = H0(x, z), surf = G + Math.max(-40, Math.round(h)), i = z * T + x;
    top[i] = surf; bio[i] = biomeOf(X0 + x, Z0 + z, h, rv[(z + P) * N + (x + P)], seed);
    if (surf < lo) lo = surf; if (Math.max(surf, G) > hi) hi = Math.max(surf, G);
  }
  const Y0 = Math.max(0, Math.min(lo, G) - 56);
  const H = Math.min(1024 - Y0, Math.ceil((hi + 28 - Y0) / 8) * 8);
  const vox = new Uint8Array(T * T * H);
  const set = (x, y, z, b, force) => { y -= Y0; if (x < 0 || z < 0 || x >= T || z >= T || y < 0 || y >= H) return; const k = (z * T + x) * H + y; if (!vox[k] || force) vox[k] = b; };
  const trees = [], stats = { grot: 0, erts: 0, bomen: 0, dorpen: 0, huizen: 0, weg: 0, brug: 0, torens: 0 };
  const caveSeed = (seed * 7) % 9973;
  for (let z = 0; z < T; z++) for (let x = 0; x < T; x++) {
    const i = z * T + x, surf = top[i], b = bio[i], gx = X0 + x, gz = Z0 + z, base = i * H;
    const slope = Math.max(Math.abs(H0(x + 1, z) - H0(x, z)), Math.abs(H0(x, z + 1) - H0(x, z)), Math.abs(H0(x - 1, z) - H0(x, z)), Math.abs(H0(x, z - 1) - H0(x, z)));
    const r = hash(gx, gz, seed + 7);
    // bovenlaag per bioom
    let topB = B.GRASS, sub = B.DIRT, subN = 3;
    if (b === 'zee' || b === 'rivier') { topB = surf < G - 6 ? B.GRAVEL : B.SAND; sub = B.SAND; }
    else if (b === 'strand') { topB = B.SAND; sub = B.SAND; subN = 4; }
    else if (b === 'woestijn') { topB = B.SAND; sub = B.RED_SANDSTONE; subN = 6; }
    else if (b === 'steppe') { topB = r < 0.18 ? B.GRAVEL : B.GRASS; }
    else if (b === 'moeras') { topB = r < 0.25 ? B.CLAY : r < 0.32 ? B.MOSSY_STONE : B.GRASS; sub = B.CLAY; }
    else if (b === 'toendra') { topB = B.SNOW; }
    else if (b === 'toppen') { topB = slope > 3 ? B.STONE : B.SNOW; sub = B.STONE; }
    else if (b === 'gebergte') { topB = slope > 2.2 ? (r < 0.3 ? B.GRAVEL : B.STONE) : B.GRASS; sub = slope > 2.2 ? B.STONE : B.DIRT; }
    else if (b === 'grasland' && fbm(gx / 40, gz / 40, 1, seed + 71) > 0.35) topB = B.FLOWERS;
    // grotten alleen in streken waar een trage ruis het toelaat (± 40 % van de kolommen): sneller en afwisselender
    const caveCol = noise(gx / 90, gz / 90, caveSeed + 5) > 0.45;
    for (let y = Y0; y <= surf; y++) {
      let blk;
      if (y === 0) blk = B.BEDROCK;
      else if (y === surf) blk = topB;
      else if (y > surf - subN) blk = sub;
      else if (y < G - 40) blk = B.DEEPSLATE;
      else blk = B.STONE;
      // ertsen in steen en diepsteen
      if (blk === B.STONE || blk === B.DEEPSLATE) {
        // één trekking per blok, opeenvolgende kansvakken: kolen, ijzer, goud, diamant (dieper = zeldzamer erts mogelijk)
        const o = h3(gx, y, gz, seed + 91); let acc = 0;
        for (const [ore, p, , maxY] of ORES) { if (o < acc + p) { if (y <= maxY) blk = ore; break; } acc += p; }
        if (blk !== B.STONE && blk !== B.DEEPSLATE) stats.erts++;
        // grotten: twee ruisvelden die tegelijk dicht bij hun midden zijn = lange slingerende gangen
        if (y > Y0 + 2 && y < surf - 7) {
          // eerst een goedkope grove toets per kolom (caveCol), dan pas de dure 3D-ruis
          if (caveCol) {
            const a = noise3(gx / 26, y / 13, gz / 26, caveSeed);
            if (Math.abs(a - 0.5) < 0.045 && Math.abs(noise3(gx / 26 + 50, y / 13 + 20, gz / 26, caveSeed + 1) - 0.5) < 0.045) { blk = 0; stats.grot++; }
          }
        }
      }
      if (blk) vox[base + (y - Y0)] = blk;
    }
    // water tot zeeniveau; ijs in de toendra
    for (let y = surf + 1; y < G; y++) vox[base + (y - Y0)] = b === 'toendra' && y === G - 1 ? B.ICE : B.WATER;
    // moeraspoeltjes
    if (b === 'moeras' && surf >= G && fbm(gx / 18, gz / 18, 2, seed + 81) > 0.25) vox[base + (surf - Y0)] = B.WATER;
    // planten en bomen (niet op steile hellingen, niet in het water)
    if (surf < G || slope > 2.5 || x < 2 || z < 2 || x > T - 3 || z > T - 3) continue;
    const t = hash(gx, gz, seed + 13);
    if (b === 'loofbos' && t < 0.045) trees.push(x, z, surf, 1);
    else if (b === 'taiga' && t < 0.055) trees.push(x, z, surf, 2);
    else if (b === 'toendra' && t < 0.006) trees.push(x, z, surf, 2);
    else if (b === 'grasland' && t < 0.004) trees.push(x, z, surf, 1);
    else if (b === 'steppe' && t < 0.0025) trees.push(x, z, surf, 1);
    else if (b === 'moeras' && t < 0.02 && vox[base + (surf - Y0)] !== B.WATER) trees.push(x, z, surf, 3);
    else if (b === 'woestijn' && t < 0.004) trees.push(x, z, surf, 4);
    else if (b === 'gebergte' && t < 0.012 && surf < G + 160) trees.push(x, z, surf, 2);
  }
  for (let k = 0; k < trees.length; k += 4) {
    const x = trees[k], z = trees[k + 1], gy = trees[k + 2], kind = trees[k + 3], r = hash(x + X0, z + Z0, seed + 17);
    if (kind === 1) placeTreeVariety(x, z, gy, (x + X0) * 131 + (z + Z0), set, false);
    else if (kind === 2) spruce(x, z, gy, 7 + Math.floor(r * 8), set);
    else if (kind === 3) placeTreeVariety(x, z, gy, (x + X0) * 77 + (z + Z0) * 3 + 1, set, true);
    else if (kind === 4) cactus(x, z, gy, 2 + Math.floor(r * 3), set);
  }
  settlements(X0, Z0, set, seed, stats); // 17.0: dorpen, wegen, bruggen, uitkijktorens
  const edge = new Int16Array(4 * T);
  for (let i = 0; i < T; i++) {
    edge[i] = groundAt(X0 - 1, Z0 + i, seed); edge[T + i] = groundAt(X0 + T, Z0 + i, seed);
    edge[2 * T + i] = groundAt(X0 + i, Z0 - 1, seed); edge[3 * T + i] = groundAt(X0 + i, Z0 + T, seed);
  }
  stats.bomen = trees.length / 4;
  return { vox, H, y0: Y0, edge, ground: G, paths: [], stats };
}
// kleur voor de overzichtskaart
const MAPCOL = { zee: [40, 90, 160], rivier: [60, 120, 190], strand: [220, 205, 150], woestijn: [228, 200, 130], steppe: [170, 170, 90], grasland: [110, 170, 70], loofbos: [60, 130, 50], taiga: [50, 100, 70], moeras: [80, 110, 70], toendra: [225, 232, 240], gebergte: [130, 130, 125], toppen: [245, 248, 252] };
export function overviewColor(x, z, seed = DEFAULT_SEED) { return MAPCOL[biomeAt(x, z, seed)]; }
