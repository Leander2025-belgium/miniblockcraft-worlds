// TERRANOVA 18.2, regressietest 'spitse objecten': bouwt de verre LOD van tegels in Munkbay met de echte code
// (generateTile → computeLod → FarView.buildSmooth) en zoekt schuine driehoeken die hoger dan 12 m reiken.
// Zo'n driehoek is een 'tent' of 'spits': het gladde verre oppervlak dat over een gebouw omhoog getrokken is.
// Rechte gevels (verticale driehoeken) en daken (horizontaal) zijn in orde. Torens moeten blijven bestaan.
// Gebruik: node tools/check-lod-spikes.mjs [--oud]   (--oud: zonder echte grond, zoals vóór 18.2, ter vergelijking)
import * as W from '../js/greenisland.js';
import { computeLod } from '../js/osm.js';
import { FarView } from '../js/lod.js';
const OLD = process.argv.includes('--oud'), T = 128;
// rond de benchmarkpositie (x 132100, z 26907, kijkrichting west) en het zakencentrum
const TILES = [];
for (let tz = 206; tz <= 216; tz += 2) for (let tx = 1015; tx <= 1031; tx += 2) TILES.push([tx, tz]);
const fv = Object.create(FarView.prototype); fv.T = T; fv.spec = { cityLod: true, smoothLod: true }; fv.G = W.G;
let bad = 0, tri = 0, maxTower = 0, boxes = 0; const where = [];
for (const [tx, tz] of TILES) {
  const t = W.generateTile(tx, tz), l = computeLod(t.vox, T, t.H, OLD ? undefined : t.gnd);
  for (let i = 0; i < l.h.length; i++) { l.h[i] += t.y0; l.g[i] += t.y0; }
  if (l.b) for (let i = 0; i < l.b.length; i++) if (l.b[i]) { boxes++; maxTower = Math.max(maxTower, l.h[i] - l.g[i]); }
  const g = fv.buildSmooth(tx, tz, l), P = g.attributes.position.array, I = g.index.array;
  for (let k = 0; k < I.length; k += 3) {
    const a = I[k] * 3, b = I[k + 1] * 3, c = I[k + 2] * 3; tri++;
    const ys = [P[a + 1], P[b + 1], P[c + 1]], dy = Math.max(...ys) - Math.min(...ys);
    if (dy <= 12) continue;
    const area = Math.abs((P[b] - P[a]) * (P[c + 2] - P[a + 2]) - (P[c] - P[a]) * (P[b + 2] - P[a + 2])) / 2; // oppervlak in bovenaanzicht
    if (area > 0.5) { bad++; if (where.length < 8) where.push(`(${Math.round(P[a])}, ${Math.round(P[a + 2])}) ${Math.round(dy)} m`); }
  }
}
console.log(`${TILES.length} tegels, ${tri} driehoeken, ${boxes} gebouwvakken, hoogste toren ${maxTower} m boven de grond`);
console.log(`schuine driehoeken > 12 m (spitsen/tenten): ${bad}${where.length ? ' — bv. ' + where.join(', ') : ''}`);
const ok = bad === 0 && (OLD || maxTower >= 60);
console.log(ok ? 'OK' : 'FOUT');
process.exit(OLD ? 0 : ok ? 0 : 1);
