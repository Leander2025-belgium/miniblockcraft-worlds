// TERRANOVA 18.0 — Megatower Plaza als realistisch referentiegebied: de gegevens (zonder Three.js, ook in node te
// testen). Alles wordt afgeleid van de voxelgenerator (js/megacity.js), zodat de realistische laag precies op de
// voxels ligt waar de speler op loopt en tegen botst:
// - soort oppervlak per vak (bestrating, asfalt van de oprit, fonteinwater, plantenbak);
// - de bomen die de generator plant (stam = voxelstam, dus botsing klopt) plus extra bomen in een raster;
// - lantaarns, banken, plantenbakken en de fontein, met botsvakken voor wat geen voxel heeft;
// - welke voxels in de weergave verdwijnen (de wereldgegevens, opslag en botsing blijven ongewijzigd).
import { B } from '../blocks.js';
import { hash } from '../city.js';
import { columnInfo, landmark, META } from '../megacity.js';

export const T = 128;
export const G = META.ground;
export const CX = 5184, CZ = 5184;
export const X0 = 39 * T, Z0 = 39 * T, N = 3 * T; // de drie bij drie tegels van het plein
export const FOUNTAIN = { x: CX + 0.5, z: CZ - 150 + 0.5, r: 10 };
// soorten oppervlak
export const S = { NONE: 0, PAVING: 1, ASPHALT: 2, LINE: 3, WATER: 4, PLANTER: 5, KEEP: 6 };
const TREE_BLOCKS = new Set([B.LOG, B.LEAVES, B.BIRCH_LOG, B.BIRCH_LEAVES, B.SPRUCE, B.PINE_LEAVES].filter((b) => b != null));
const PAVE = new Set([B.MARBLE, B.GRANITE]);

const inTower = (x, z) => Math.abs(x + 0.5 - CX) < 48 && Math.abs(z + 0.5 - CZ) < 48;
const cheb = (x, z) => Math.max(Math.abs(x + 0.5 - CX), Math.abs(z + 0.5 - CZ));

// een hele plein-indeling berekenen (± 0,2–0,5 s; eenmalig bij het laden van Megatower City)
export function buildPlaza() {
  const type = new Uint8Array(N * N);
  const voxTrees = [];
  for (let lz = 0; lz < N; lz++) for (let lx = 0; lx < N; lx++) {
    const x = X0 + lx, z = Z0 + lz;
    const L = landmark(Math.floor(x / T), Math.floor(z / T));
    if (!L || (L.id !== 'tower' && L.id !== 'towerplaza' && L.group !== 'towerplaza')) continue;
    if (inTower(x, z)) continue;
    const { top, kind, col } = columnInfo(x, z);
    const g1 = col[G - 1], g0 = col[G];
    let t = S.NONE;
    if (g0 === B.PLANTER) t = cheb(x, z) >= 49 && cheb(x, z) < 51 ? S.PLANTER : S.NONE; // alleen de ring rond het voorplein (bakken langs de lanen blijven voxels)
    else if (col[G + 1] === B.SIGN || (g0 === B.MARBLE && top > G - 1)) t = S.KEEP;
    else if (top === G - 1 && PAVE.has(g1) && (((x % T) + (z % T)) % 8 < 4 ? g1 === B.MARBLE : g1 === B.GRANITE)) t = S.PAVING;
    else if (top === G - 1 && g1 === B.WATER && Math.hypot(x - CX, z - (CZ - 150)) < 10) t = S.WATER;
    else if (top === G - 1 && (g1 === B.ASPHALT || g1 === B.LINE_WHITE) && z >= CZ + 12 && z <= CZ + 18 && x >= CX + 48) t = g1 === B.LINE_WHITE ? S.LINE : S.ASPHALT;
    type[lz * N + lx] = t;
    // dezelfde boomkeuze als generateTile (js/megacity.js): alleen bomen van het plein zelf (kind 2)
    if (kind === 2 && t === S.PAVING) {
      const ok = ((x % 9) === Math.floor(hash(Math.floor(x / 9), Math.floor(z / 9), 41) * 9)) && ((z % 9) === Math.floor(hash(Math.floor(x / 9), Math.floor(z / 9), 42) * 9)) && hash(x, z, 43) < 0.3;
      if (ok) voxTrees.push({ x: x + 0.5, z: z + 0.5, vox: true });
    }
  }
  const at = (x, z) => (x < X0 || z < Z0 || x >= X0 + N || z >= Z0 + N) ? S.NONE : type[(z - Z0) * N + (x - X0)];
  // vrij plaveisel in een straal rond (x, z)?
  const free = (x, z, r) => {
    for (let dz = -r; dz <= r; dz++) for (let dx = -r; dx <= r; dx++) if (at(Math.floor(x + dx), Math.floor(z + dz)) !== S.PAVING) return false;
    return true;
  };
  const axis = (x, z) => Math.abs(x - CX) < 12 || Math.abs(z - CZ) < 12; // de vier grote looplijnen naar de toren
  const nearFountain = (x, z, r) => Math.hypot(x - FOUNTAIN.x, z - FOUNTAIN.z) < r;

  // ---- bomen: de voxelbomen + een raster van 18 m buiten het voorplein ----
  const trees = voxTrees.slice();
  for (let gz = -9; gz <= 9; gz++) for (let gx = -9; gx <= 9; gx++) {
    const x = CX + 9 + gx * 18 + 0.5, z = CZ + 9 + gz * 18 + 0.5;
    if (cheb(x, z) < 66 || axis(x, z) || nearFountain(x, z, 24)) continue;
    if (!free(x, z, 2)) continue;
    if (trees.some((t) => Math.hypot(t.x - x, t.z - z) < 7)) continue;
    trees.push({ x, z, vox: false });
  }
  trees.forEach((t, i) => { t.v = Math.floor(hash(Math.floor(t.x), Math.floor(t.z), 1801) * 3); t.rot = hash(Math.floor(t.x), Math.floor(t.z), 1802) * Math.PI * 2; t.s = 0.88 + hash(Math.floor(t.x), Math.floor(t.z), 1803) * 0.3; t.i = i; });

  // ---- lantaarns: langs de looplijnen (beide kanten, elke 18 m), rond het voorplein en rond de fontein ----
  const lamps = [];
  const addLamp = (x, z, yaw) => { if (at(Math.floor(x), Math.floor(z)) === S.PAVING && !lamps.some((l) => Math.hypot(l.x - x, l.z - z) < 6) && !trees.some((t) => Math.hypot(t.x - x, t.z - z) < 3)) lamps.push({ x, z, yaw }); };
  for (let s = 60; s < 190; s += 18) for (const o of [-10.5, 10.5]) {
    addLamp(CX + o + 0.5, CZ + s + 0.5, Math.PI / 2 * Math.sign(-o)); addLamp(CX + o + 0.5, CZ - s + 0.5, Math.PI / 2 * Math.sign(-o));
    addLamp(CX + s + 0.5, CZ + o + 0.5, 0); addLamp(CX - s + 0.5, CZ + o + 0.5, Math.PI);
  }
  for (let s = -45; s <= 45; s += 18) for (const sg of [-1, 1]) {
    if (Math.abs(s) < 10) continue;
    addLamp(CX + s + 0.5, CZ + sg * 56 + 0.5, 0); addLamp(CX + sg * 56 + 0.5, CZ + s + 0.5, 0);
  }
  for (let k = 0; k < 6; k++) { const a = k / 6 * Math.PI * 2 + 0.26; addLamp(FOUNTAIN.x + Math.cos(a) * 17, FOUNTAIN.z + Math.sin(a) * 17, a); }

  // ---- banken: langs de buitenkant van de plantenbakken (kijken naar het plein) en rond de fontein ----
  const benches = [];
  const addBench = (x, z, yaw) => {
    if (!free(x, z, 1) || trees.some((t) => Math.hypot(t.x - x, t.z - z) < 2.6) || lamps.some((l) => Math.hypot(l.x - x, l.z - z) < 2)) return;
    benches.push({ x, z, yaw });
  };
  for (let s = -42; s <= 42; s += 12) {
    if (Math.abs(s) < 12) continue;
    addBench(CX + s + 0.5, CZ - 53 + 0.5, Math.PI); addBench(CX + s + 0.5, CZ + 53 + 0.5, 0);
    addBench(CX - 53 + 0.5, CZ + s + 0.5, -Math.PI / 2); addBench(CX + 53 + 0.5, CZ + s + 0.5, Math.PI / 2);
  }
  for (let k = 0; k < 8; k++) { const a = k / 8 * Math.PI * 2 + 0.2; addBench(FOUNTAIN.x + Math.cos(a) * 13.5, FOUNTAIN.z + Math.sin(a) * 13.5, -a + Math.PI / 2); }

  // ---- plantenbakken: doorlopende bakken over de hele band 49..51 (de voxels zijn een stippelpatroon) ----
  const planters = [];
  for (const sg of [-1, 1]) for (const [a, b] of [[-51, -8], [9, 51]]) {
    const o0 = sg > 0 ? 49 : -51, o1 = o0 + 2;
    planters.push({ x0: CX + a, x1: CX + b, z0: CZ + o0, z1: CZ + o1 }); // noord/zuid
    if (a === -51) planters.push({ x0: CX + o0, x1: CX + o1, z0: CZ - 49, z1: CZ - 8 }); else planters.push({ x0: CX + o0, x1: CX + o1, z0: CZ + 9, z1: CZ + 49 }); // oost/west zonder de hoeken dubbel
  }

  // ---- botsing: wat geen voxel heeft (extra stammen, lantaarnpalen, banken, doorlopende plantenbakken) ----
  const solid = new Set();
  const key = (x, y, z) => (x * 4096 + z) * 2048 + (y + 1024);
  for (const t of trees) if (!t.vox) for (let y = G; y < G + 4; y++) solid.add(key(Math.floor(t.x), y, Math.floor(t.z)));
  for (const l of lamps) for (let y = G; y < G + 5; y++) solid.add(key(Math.floor(l.x), y, Math.floor(l.z)));
  for (const b of benches) solid.add(key(Math.floor(b.x), G, Math.floor(b.z)));
  for (const p of planters) for (let z = p.z0; z < p.z1; z++) for (let x = p.x0; x < p.x1; x++) solid.add(key(x, G, z));

  // ---- welke voxels de weergave verbergt (vak → regel) ----
  const treeMask = new Uint8Array(N * N);
  for (const t of voxTrees) for (let dz = -4; dz <= 4; dz++) for (let dx = -4; dx <= 4; dx++) {
    const x = Math.floor(t.x) + dx - X0, z = Math.floor(t.z) + dz - Z0;
    if (x >= 0 && z >= 0 && x < N && z < N && dx * dx + dz * dz <= 18) treeMask[z * N + x] = 1;
  }
  // TERRANOVA 19.0: vakken die de speler bewerkt heeft (bouwmodus): daar tekent de laag niets meer en blijven de voxels
  const edited = new Uint8Array(N * N);
  return { type, at, trees, lamps, benches, planters, solid, key, treeMask, voxTrees, edited, dirty: false };
}

// voxels in de weergave verbergen: lijst van indexen in de tegel-voxels voor een chunk (met een rand van 1);
// src = { ox, oz, w: { size, H, vox, y0 } }. Verandert niets: game.js zet ze even op 0 tijdens het meshen.
export function hiddenCells(P, src, x0, z0, x1, z1) {
  const w = src.w, size = w.size, H = w.H, vox = w.vox, y0 = w.y0 || 0, out = [];
  const gx0 = src.ox + x0, gz0 = src.oz + z0;
  if (gx0 + (x1 - x0) < X0 - 1 || gz0 + (z1 - z0) < Z0 - 1 || gx0 > X0 + N || gz0 > Z0 + N) return out;
  for (let z = Math.max(0, z0 - 1); z < Math.min(size, z1 + 1); z++) for (let x = Math.max(0, x0 - 1); x < Math.min(size, x1 + 1); x++) {
    const wx = src.ox + x - X0, wz = src.oz + z - Z0;
    if (wx < 0 || wz < 0 || wx >= N || wz >= N) continue;
    const t = P.type[wz * N + wx], base = (z * size + x) * H - y0, k = wz * N + wx;
    if (P.edited && P.edited[k]) continue;
    // TERRANOVA 19.0 — bouwmodus: staat er niet meer wat de generator er legde (weggehaald, vervangen of iets erop
    // gebouwd), dan dit vak voorgoed aan de voxels laten en de laag opnieuw opbouwen zonder dit vak
    const g1 = y0 <= G - 1 && G - 1 - y0 < H ? vox[base + G - 1] : -1, g0 = G - y0 < H ? vox[base + G] : 0, g2 = G + 1 - y0 < H ? vox[base + G + 1] : 0;
    const changed = (t === S.PAVING && (!PAVE.has(g1) || (g0 && !TREE_BLOCKS.has(g0)))) || ((t === S.ASPHALT || t === S.LINE) && ((g1 !== B.ASPHALT && g1 !== B.LINE_WHITE) || g0)) ||
      (t === S.PLANTER && (g0 !== B.PLANTER || (g2 && !TREE_BLOCKS.has(g2))));
    if (changed && P.edited && x >= x0 && x < x1 && z >= z0 && z < z1) { P.edited[k] = 1; P.dirty = true; continue; }
    const hide = (y, ok) => { const i = base + y; if (y - y0 >= 0 && y - y0 < H && ok(vox[i])) out.push(i); };
    if (t === S.PAVING) hide(G - 1, (b) => PAVE.has(b));
    else if (t === S.ASPHALT || t === S.LINE) hide(G - 1, (b) => b === B.ASPHALT || b === B.LINE_WHITE);
    else if (t === S.WATER) { hide(G - 1, (b) => b === B.WATER); hide(G - 2, (b) => b === B.WATER); }
    else if (t === S.PLANTER) hide(G, (b) => b === B.PLANTER);
    if (P.treeMask[wz * N + wx]) for (let y = G; y < G + 16; y++) hide(y, (b) => TREE_BLOCKS.has(b));
  }
  return out;
}
