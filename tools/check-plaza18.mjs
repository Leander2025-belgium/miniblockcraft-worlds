// TERRANOVA 18.0 — hybride renderer, Megatower Plaza (js/realism/), zonder browser. Controleert:
// - de indeling volgt de voxelgenerator: alle voxelbomen hebben een realistische boom op dezelfde plek, elke
//   voxel-plantenbak ligt onder een realistische plantenbak, bomen/lantaarns/banken staan op bestrating, niet op de
//   looplijnen, niet in de toren en niet in de fontein;
// - verbergen (hiddenCells) raakt alleen de bedoelde blokken (bestrating, oprit, fonteinwater, plantenbakken, bomen) en
//   na verbergen blijft er op het plein geen bestrating/water/plantenbak van voxels over die met de nieuwe laag zou overlappen;
// - de wereldgegevens veranderen niet (de generator geeft daarna exact dezelfde tegel; savegames blijven geldig);
// - botsing: lantaarnpalen, extra stammen, banken en de doorlopende plantenbakken zijn vast;
// - de procedurele geometrie is geldig: geen NaN, normalen met lengte 1, driehoeken per boom binnen het budget.
import { B } from '../js/blocks.js';
import * as MC from '../js/megacity.js';
import { buildPlaza, hiddenCells, S, N, X0, Z0, G, CX, CZ, FOUNTAIN } from '../js/realism/plaza-data.js';
import { makeTree, SPECIES } from '../js/realism/trees.js';
import { GB } from '../js/realism/geom.js';

const fails = [], ok = (c, m) => { if (!c) fails.push(m); }, R = {};
const T = 128;
const sum = (a) => { let h = 2166136261; for (let i = 0; i < a.length; i++) h = Math.imul(h ^ a[i], 16777619); return h >>> 0; };

// wereldgegevens vóór
const tiles = {};
for (const [tx, tz] of [[39, 39], [41, 40], [40, 39]]) tiles[tx + ',' + tz] = sum(MC.generateTile(tx, tz).vox);
const t0 = Date.now();
const P = buildPlaza();
R.opbouw_ms = Date.now() - t0;
const cnt = {}; for (const v of P.type) cnt[v] = (cnt[v] || 0) + 1;
R.vakken = { bestrating: cnt[S.PAVING], asfalt: (cnt[S.ASPHALT] || 0) + (cnt[S.LINE] || 0), water: cnt[S.WATER], plantenbak: cnt[S.PLANTER], behouden: cnt[S.KEEP] };
R.bomen = P.trees.length; R.voxelbomen = P.voxTrees.length; R.lantaarns = P.lamps.length; R.banken = P.benches.length; R.plantenbakken = P.planters.length;
ok(cnt[S.PAVING] > 90000, 'te weinig bestrating: ' + cnt[S.PAVING]);
ok(cnt[S.WATER] > 250, 'fontein niet gevonden');
ok(cnt[S.PLANTER] > 150, 'plantenbakken niet gevonden');
ok(P.trees.length >= 150 && P.trees.length <= 400, 'aantal bomen buiten 150..400: ' + P.trees.length);
ok(P.lamps.length >= 40, 'te weinig lantaarns: ' + P.lamps.length);
ok(P.benches.length >= 20, 'te weinig banken: ' + P.benches.length);
// generator ongewijzigd
for (const [k, h] of Object.entries(tiles)) { const [tx, tz] = k.split(',').map(Number); ok(sum(MC.generateTile(tx, tz).vox) === h, 'tegel ' + k + ' veranderd na buildPlaza'); }

// plaatsing
const inTower = (x, z) => Math.abs(x - CX) < 48.5 && Math.abs(z - CZ) < 48.5;
for (const v of P.voxTrees) ok(P.trees.includes(v), 'voxelboom zonder realistische boom');
for (const t of P.trees) {
  ok(P.at(Math.floor(t.x), Math.floor(t.z)) === S.PAVING, `boom niet op bestrating (${t.x}, ${t.z})`);
  ok(!inTower(t.x, t.z), 'boom in de toren');
  if (!t.vox) ok(Math.abs(t.x - CX) >= 12 && Math.abs(t.z - CZ) >= 12, `boom op een looplijn (${t.x}, ${t.z})`);
  ok(Math.hypot(t.x - FOUNTAIN.x, t.z - FOUNTAIN.z) > 15, 'boom in de fontein');
}
for (const l of P.lamps) ok(P.at(Math.floor(l.x), Math.floor(l.z)) === S.PAVING, `lantaarn niet op bestrating (${l.x}, ${l.z})`);
for (const b of P.benches) ok(P.at(Math.floor(b.x), Math.floor(b.z)) === S.PAVING, `bank niet op bestrating (${b.x}, ${b.z})`);
// elke voxel-plantenbak onder een realistische bak, en vast
let uncovered = 0;
for (let lz = 0; lz < N; lz++) for (let lx = 0; lx < N; lx++) if (P.type[lz * N + lx] === S.PLANTER) {
  const x = X0 + lx, z = Z0 + lz;
  if (!P.planters.some((p) => x >= p.x0 && x < p.x1 && z >= p.z0 && z < p.z1)) uncovered++;
}
ok(uncovered === 0, uncovered + ' voxel-plantenbakken zonder realistische bak');
for (const p of P.planters) ok(P.solid.has(P.key(p.x0, G, p.z0)), 'plantenbak niet vast');
for (const l of P.lamps) ok(P.solid.has(P.key(Math.floor(l.x), G + 2, Math.floor(l.z))), 'lantaarnpaal niet vast');
ok(!P.solid.has(P.key(CX + 0, G, CZ - 100)), 'vrij plein is vast');

// verbergen: alle chunks van twee pleintegels (één met fontein, één met oprit en plantenbakken)
const ALLOWED = new Set([B.MARBLE, B.GRANITE, B.ASPHALT, B.LINE_WHITE, B.WATER, B.PLANTER, B.LOG, B.LEAVES, B.BIRCH_LOG, B.BIRCH_LEAVES, B.SPRUCE, B.PINE_LEAVES].filter((b) => b != null));
R.verborgen = {};
for (const [tx, tz] of [[40, 39], [41, 40]]) {
  const t = MC.generateTile(tx, tz), w = { size: T, H: t.H, vox: t.vox, y0: t.y0 }, src = { ox: tx * T, oz: tz * T, w };
  const before = sum(t.vox), hidden = new Set();
  for (let cz = 0; cz < 8; cz++) for (let cx = 0; cx < 8; cx++) for (const i of hiddenCells(P, src, cx * 16, cz * 16, cx * 16 + 16, cz * 16 + 16)) hidden.add(i);
  ok(sum(t.vox) === before, 'hiddenCells veranderde voxels');
  let bad = 0, left = 0;
  for (const i of hidden) if (!ALLOWED.has(t.vox[i])) bad++;
  // overgebleven voxels op plein-vakken die met de nieuwe laag zouden overlappen
  for (let z = 0; z < T; z++) for (let x = 0; x < T; x++) {
    const ty = P.at(tx * T + x, tz * T + z); if (!ty || ty === S.KEEP) continue;
    const base = (z * T + x) * t.H - t.y0;
    for (const y of [G - 1, G]) { const i = base + y, b = t.vox[i]; if (!hidden.has(i) && (b === B.MARBLE || b === B.GRANITE || b === B.WATER || b === B.PLANTER || b === B.ASPHALT) && (y === G - 1 || b === B.PLANTER)) left++; }
  }
  R.verborgen[tx + ',' + tz] = hidden.size;
  ok(bad === 0, `tegel ${tx},${tz}: ${bad} verborgen voxels van een verkeerde soort`);
  ok(left === 0, `tegel ${tx},${tz}: ${left} voxels blijven zichtbaar onder de realistische laag`);
  ok(hidden.size > 5000, `tegel ${tx},${tz}: te weinig verborgen (${hidden.size})`);
}

// geometrie
const bad3 = (gb) => { let nan = 0, nrm = 0; for (const v of gb.p) if (!Number.isFinite(v)) nan++; for (let i = 0; i < gb.n.length; i += 3) { const l = Math.hypot(gb.n[i], gb.n[i + 1], gb.n[i + 2]); if (Math.abs(l - 1) > 0.02) nrm++; } return { nan, nrm }; };
R.boomDriehoeken = [];
for (let sp = 0; sp < SPECIES.length; sp++) {
  const tr = makeTree(sp, 17 + sp);
  for (const [k, gb] of Object.entries(tr)) { const b = bad3(gb); ok(!b.nan, `boom ${sp} ${k}: NaN`); ok(!b.nrm, `boom ${sp} ${k}: ${b.nrm} normalen niet genormaliseerd`); }
  const tris = tr.wood.tris + tr.leaves.tris;
  R.boomDriehoeken.push(tris);
  ok(tris < 2500, `boom ${sp}: ${tris} zichtbare driehoeken (budget 2500)`);
  let top = 0; for (let i = 1; i < tr.leaves.p.length; i += 3) top = Math.max(top, tr.leaves.p[i]);
  ok(top > 6 && top < 13, `boom ${sp}: hoogte ${top.toFixed(1)} m buiten 6..13`);
}
// afgeschuind blok: normalen wijzen naar buiten
{ const gb = new GB(); gb.box(0, 0, 0, 2, 1, 1, [0, 0.5], [1, 1, 1], 0.1); let wrong = 0;
  for (let i = 0; i < gb.idx.length; i += 3) {
    const [a, b, c] = [gb.idx[i], gb.idx[i + 1], gb.idx[i + 2]].map((k) => [gb.p[k * 3], gb.p[k * 3 + 1], gb.p[k * 3 + 2]]);
    const e1 = [b[0] - a[0], b[1] - a[1], b[2] - a[2]], e2 = [c[0] - a[0], c[1] - a[1], c[2] - a[2]];
    const cr = [e1[1] * e2[2] - e1[2] * e2[1], e1[2] * e2[0] - e1[0] * e2[2], e1[0] * e2[1] - e1[1] * e2[0]];
    const m = [(a[0] + b[0] + c[0]) / 3 - 1, (a[1] + b[1] + c[1]) / 3 - 0.5, (a[2] + b[2] + c[2]) / 3 - 0.5];
    if (cr[0] * m[0] + cr[1] * m[1] + cr[2] * m[2] <= 0) wrong++;
  }
  ok(wrong === 0, `afgeschuind blok: ${wrong} driehoeken naar binnen`); R.blokDriehoeken = gb.tris; }

// draairichting: elke driehoek wijst met zijn voorkant naar dezelfde kant als zijn normaal (anders binnenstebuiten)
{ const wind = (gb) => { let bad = 0; for (let i = 0; i < gb.idx.length; i += 3) { const k = [gb.idx[i], gb.idx[i + 1], gb.idx[i + 2]], P = k.map((j) => gb.p.slice(j * 3, j * 3 + 3)), n = gb.n.slice(k[0] * 3, k[0] * 3 + 3);
    const e1 = P[1].map((v, q) => v - P[0][q]), e2 = P[2].map((v, q) => v - P[0][q]), c = [e1[1] * e2[2] - e1[2] * e2[1], e1[2] * e2[0] - e1[0] * e2[2], e1[0] * e2[1] - e1[1] * e2[0]];
    if (c[0] * n[0] + c[1] * n[1] + c[2] * n[2] < -1e-9) bad++; } return bad; };
  const L = new GB(); L.lathe(0, 0, 0, [[1, 0], [1, 2], [0.4, 2.2], [0.001, 2.2]], 12, [0, 0], [1, 1, 1]); ok(!wind(L), 'draaiprofiel binnenstebuiten');
  const F = new GB(); F.lathe(0, 0, 0, [[5, 0], [0.001, 0]], 12, [0, 0], [1, 1, 1]); ok(!wind(F), 'vlak draaiprofiel (water, bodem) naar beneden gericht');
  const Tb = new GB(); Tb.tube([[0, 0, 0], [0, 1, 0], [0.3, 2, 0.1]], [0.2, 0.15, 0.1], 8, [0, 0], [1, 1, 1], true); ok(!wind(Tb), 'buis binnenstebuiten');
  const W = makeTree(0, 17).wood; ok(!wind(W), 'boomstam binnenstebuiten'); }
console.log(JSON.stringify(R, null, 1));
if (fails.length) { console.log('FOUTEN:\n- ' + fails.slice(0, 30).join('\n- ')); process.exit(1); }
console.log('alles goed');
