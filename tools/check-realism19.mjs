// TERRANOVA 19.0 — herbruikbare realistische laag (js/realism/surface.js) op Greenisland, zonder browser.
// Controleert met echte tegels van de Grand Shopping Boulevard (Munkbay):
// - er wordt een flink deel van de straat vervangen (tegels, asfalt, fietspad, markering), rails en meubilair niet;
// - alleen vervangbare blokken worden verborgen, elk verborgen blok heeft lucht erboven (of is boom);
// - bouwmodus: een weggehaald blok of een blok erbovenop → die kolom wordt NIET meer vervangen (geen spookbestrating);
//   een neergezet tegelblok elders wordt wél vervangen;
// - de wereldgegevens veranderen niet door het scannen;
// - bewonersoverzicht Greenisland: bewoners verdeeld over minstens 8 wijken;
// - Megatower Plaza: een weggehaalde plaveisteen wordt niet meer verborgen/bedekt (hiddenCells + edited-masker).
import { B } from '../js/blocks.js';
import * as GI from '../js/greenisland.js';
import { scanChunk, SURF } from '../js/realism/surface.js';
import { REGIONS_GREEN, REGIONS_MEGA } from '../js/realism/regions.js';

const fails = [], ok = (c, m) => { if (!c) fails.push(m); }, R = {};
const T = 128;
const sum = (a) => { let h = 2166136261; for (let i = 0; i < a.length; i++) h = Math.imul(h ^ a[i], 16777619); return h >>> 0; };
{ const b = REGIONS_GREEN[0], BV = GI.BOULEVARD; ok(b.x0 === BV.x0 && b.x1 === BV.x1 + 1 && b.z0 === BV.z0 - 14 && b.z1 === BV.z1 + 14, 'gebied wijkt af van BOULEVARD'); }
const inR = (x, z) => REGIONS_GREEN.some((r) => x >= r.x0 && x < r.x1 && z >= r.z0 && z < r.z1);

const tx = Math.floor(130000 / T), tz = Math.floor(27930 / T);
const tile = GI.generateTile(tx, tz), w = { vox: tile.vox, H: tile.H, size: T, y0: tile.y0 };
const ox = tx * T, oz = tz * T, before = sum(tile.vox);
let cells = 0, hid = 0, trees = 0, lamps = 0, perB = {}; const rest = {};
const all = [];
for (let cz = 0; cz < 8; cz++) for (let cx = 0; cx < 8; cx++) {
  const r = scanChunk(w, ox, oz, cx * 16, cz * 16, cx * 16 + 16, cz * 16 + 16, inR, null);
  cells += r.cells.length; hid += r.hid.length; trees += r.trees.length; lamps += r.lamps.length;
  for (const l of r.lamps) ok(tile.vox[((l.z - 0.5 - oz) * T + (l.x - 0.5 - ox)) * tile.H + Math.floor(l.y - tile.y0)] === B.LAMP, 'lantaarn zonder LAMP-blok');
  for (const c of r.cells) { perB[c.b] = (perB[c.b] || 0) + 1; all.push(c); }
  if (process.env.REST) { const seen = new Set(r.cells.map((c) => c.x + ',' + c.z)); for (let z = cz * 16; z < cz * 16 + 16; z++) for (let x = cx * 16; x < cx * 16 + 16; x++) { if (!inR(ox + x, oz + z) || seen.has(ox + x + ',' + (oz + z))) continue; let t = tile.H - 1; while (t > 0 && !tile.vox[(z * T + x) * tile.H + t]) t--; const b = tile.vox[(z * T + x) * tile.H + t]; rest[b] = (rest[b] || 0) + 1; } }
  for (const i of r.hid) {
    const v = tile.vox[i];
    ok(v === B.LOG || v === B.LEAVES || v === B.BIRCH_LOG || v === B.BIRCH_LEAVES || v === B.PINE_LEAVES, 'verkeerd blok verborgen: ' + v);
  }
}
if (process.env.REST) console.log('rest', Object.fromEntries(Object.entries(rest).map(([k, v]) => [Object.keys(B).find((n) => B[n] === +k), v])));
ok(sum(tile.vox) === before, 'scannen veranderde de wereldgegevens');
let streetCols = 0; for (let z = 0; z < T; z++) for (let x = 0; x < T; x++) if (inR(ox + x, oz + z)) streetCols++;
R.tegel = [tx, tz]; R.kolommen_in_gebied = streetCols; R.vervangen = cells; R.verborgen = hid; R.bomen = trees; R.lantaarns = lamps;
R.per_blok = Object.fromEntries(Object.entries(perB).map(([k, v]) => [Object.keys(B).find((n) => B[n] === +k), v]));
ok(cells > 3000, `te weinig vervangen: ${cells}/${streetCols} (rest = gevels, rails, terrassen, binnenplaatsen)`);
ok(perB[B.SIDEWALK] > 100 && perB[B.ASPHALT] > 100, 'stoep of asfalt ontbreekt');
ok(!all.some((c) => c.b === B.METAL), 'rails vervangen');
ok(lamps >= 4, 'boulevard bij nacht: te weinig lantaarns gevonden: ' + lamps);

// bouwmodus: blok weghalen, blok erop, tegel neerzetten
const H = tile.H, idx = (x, y, z) => (z * T + x) * H + (y - tile.y0);
const c0 = all.find((c) => c.b === B.SIDEWALK), lx = c0.x - ox, lz = c0.z - oz;
const scanCol = (x, z) => scanChunk(w, ox, oz, x, z, x + 1, z + 1, inR, null).cells;
ok(scanCol(lx, lz).length === 1, 'kolom wordt eerst wel vervangen');
const keep = tile.vox[idx(lx, c0.y, lz)];
tile.vox[idx(lx, c0.y, lz)] = 0; // weghalen
const after = scanCol(lx, lz);
ok(!after.length || after[0].y < c0.y, 'weggehaald blok nog steeds als bestrating getekend');
R.weghalen = after.length ? `vervangen door laag eronder (y ${after[0].y})` : 'niet meer vervangen';
tile.vox[idx(lx, c0.y, lz)] = keep;
tile.vox[idx(lx, c0.y + 1, lz)] = B.BRICK; // blok erop: de stoep is daar niet meer zichtbaar → voxels laten
ok(!scanCol(lx, lz).length, 'stoep onder een neergezet blok toch vervangen');
tile.vox[idx(lx, c0.y + 1, lz)] = 0; tile.vox[idx(lx, c0.y + 3, lz)] = B.AWNING_RED; // luifel met lucht eronder
ok(scanCol(lx, lz).length === 1 && scanCol(lx, lz)[0].y === c0.y, 'onder een luifel wordt het oppervlak niet vervangen');
tile.vox[idx(lx, c0.y + 3, lz)] = 0; tile.vox[idx(lx, c0.y + 1, lz)] = B.BRICK;
tile.vox[idx(lx, c0.y + 2, lz)] = B.BRICK; tile.vox[idx(lx, c0.y + 3, lz)] = B.BRICK; // hoge muur: binnen = niet vervangen
ok(!scanCol(lx, lz).length, 'onder een muur van 3 blokken wordt het oppervlak toch vervangen');
for (const d of [1, 2, 3]) tile.vox[idx(lx, c0.y + d, lz)] = 0;
// tegel neerzetten bovenop asfalt
const a0 = all.find((c) => c.b === B.ASPHALT), ax = a0.x - ox, az = a0.z - oz;
tile.vox[idx(ax, a0.y + 1, az)] = B.SIDEWALK;
const na = scanCol(ax, az);
ok(na.length === 1 && na[0].y === a0.y + 1 && na[0].b === B.SIDEWALK, 'neergezette stoeptegel niet vervangen');
tile.vox[idx(ax, a0.y + 1, az)] = 0;
ok(sum(tile.vox) === before, 'testbewerkingen niet hersteld');

// Megatower Plaza: weggehaalde plaveisteen
{
  const MC = await import('../js/megacity.js');
  const PD = await import('../js/realism/plaza-data.js');
  const P = PD.buildPlaza();
  const t2 = MC.generateTile(40, 39), w2 = { size: T, H: t2.H, vox: t2.vox, y0: t2.y0 || 0 };
  const src = { ox: 40 * T, oz: 39 * T, w: w2 };
  // een plaveisteen ver van bomen
  let px = -1, pz = -1;
  for (let z = 20; z < 100 && px < 0; z++) for (let x = 20; x < 100; x++) { const wx = src.ox + x - PD.X0, wz = src.oz + z - PD.Z0; if (P.type[wz * PD.N + wx] === PD.S.PAVING && !P.treeMask[wz * PD.N + wx]) { px = x; pz = z; break; } }
  const i = (pz * T + px) * w2.H + (PD.G - 1 - w2.y0);
  const h0 = PD.hiddenCells(P, src, px, pz, px + 1, pz + 1).includes(i);
  const old = w2.vox[i]; w2.vox[i] = 0;
  PD.hiddenCells(P, src, px, pz, px + 1, pz + 1);
  const wx = src.ox + px - PD.X0, wz = src.oz + pz - PD.Z0;
  ok(h0, 'plaza: plaveisteen eerst verborgen');
  ok(P.edited && P.edited[wz * PD.N + wx] === 1, 'plaza: weggehaalde plaveisteen niet als bewerkt gemarkeerd');
  ok(P.dirty, 'plaza: laag niet als vuil gemarkeerd na bewerking');
  w2.vox[i] = old;
  R.plaza_bewerking = 'gemarkeerd: ' + !!(P.edited && P.edited[wz * PD.N + wx]);
}

// 19.0: stationsplein Munkbay Grand Central: buiten wel vervangen, in de hal (onder het spoordek) niets
{
  const GCm = await import('../js/greenisland-gc.js');
  let n = 0, inside = 0;
  for (const [gx, gz] of [[1018, 213], [1020, 213], [1018, 218]]) {
    const t3 = GI.generateTile(gx, gz), w3 = { vox: t3.vox, H: t3.H, size: T, y0: t3.y0 };
    for (let cz = 0; cz < 8; cz++) for (let cx = 0; cx < 8; cx++) for (const c of scanChunk(w3, gx * T, gz * T, cx * 16, cz * 16, cx * 16 + 16, cz * 16 + 16, inR, null).cells) { n++; if (GCm.inStation(c.x, c.z) && c.y < GCm.Y) inside++; }
  }
  R.stationsplein = { vervangen: n, in_de_hal: inside };
  ok(n > 500, 'stationsplein Grand Central: te weinig vervangen (' + n + ')');
  ok(inside === 0, 'realistische laag vervangt vloer in de stationshal: ' + inside);
}

// 19.0: Megatower City — Grand Boulevard en Galleria-voorplein (zelfde laag, andere wereld)
{
  const MC = await import('../js/megacity.js'), SH = await import('../js/shopping.js');
  const inM = (x, z) => REGIONS_MEGA.some((r) => x >= r.x0 && x < r.x1 && z >= r.z0 && z < r.z1);
  const res = {};
  for (const [nm, gx, gz] of [['boulevard', 40, 34], ['boulevard_zuid', 40, 43], ['galleria', 41, 43], ['galleria_oost', 42, 44]]) {
    const t4 = MC.generateTile(gx, gz), w4 = { vox: t4.vox, H: t4.H, size: T, y0: t4.y0 || 0 }, before4 = sum(t4.vox);
    let n = 0, inGal = 0; const per = {};
    for (let cz = 0; cz < 8; cz++) for (let cx = 0; cx < 8; cx++) for (const c of scanChunk(w4, gx * T, gz * T, cx * 16, cz * 16, cx * 16 + 16, cz * 16 + 16, inM, null).cells) {
      n++; per[c.b] = (per[c.b] || 0) + 1;
      const G4 = SH.GAL; if (c.x >= G4.x0 + 2 && c.x < G4.x0 + G4.N - 2 && c.z >= G4.z0 + 2 && c.z < G4.z0 + G4.N - 2 && c.y > 121) inGal++;
    }
    ok(sum(t4.vox) === before4, 'megatower: scannen veranderde de wereld');
    res[nm] = { vervangen: n, in_galerij_boven_straat: inGal, blokken: Object.fromEntries(Object.entries(per).map(([k, v]) => [Object.keys(B).find((q) => B[q] === +k), v])) };
  }
  R.megatower = res;
  ok(res.boulevard.vervangen > 1000, 'Grand Boulevard: te weinig vervangen ' + res.boulevard.vervangen);
  ok(res.galleria.vervangen + res.galleria_oost.vervangen > 300, 'Galleria-voorplein: te weinig vervangen');
  ok(res.galleria.in_galerij_boven_straat + res.galleria_oost.in_galerij_boven_straat === 0, 'laag vervangt vloeren binnen in de Galleria');
}

// 19.0: bewonersoverzicht Greenisland per wijk
{
  const S = await import('../js/society.js');
  const soc = new S.Society(GI.greenPlaces(), { n: 12000, zoneName: GI.zoneName, seed: 1822 });
  const m = new Map(); for (const p of soc.people) { const z = GI.districtName(p.home.x, p.home.z); m.set(z, (m.get(z) || 0) + 1); }
  R.bewoners = soc.people.length; R.wijken = m.size; R.grootste_wijk = [...m].sort((a, b) => b[1] - a[1])[0];
  ok(m.size >= 8, 'te weinig wijken in het bewonersoverzicht: ' + m.size);
  ok([...m.values()].every((v) => v < soc.people.length * 0.4), 'één wijk bevat bijna alle bewoners');
}
console.log(JSON.stringify(R, null, 1));
if (fails.length) { console.log('FOUT:\n- ' + [...new Set(fails)].slice(0, 20).join('\n- ')); process.exit(1); }
console.log('OK realistische laag 19.0');
