// TERRANOVA 19.0 — bouwmodus: gebogen onderdelen (js/worldtools.js) en kopiëren/plakken (js/build.js), zonder browser.
// - ronde muur: elke laag een gesloten ring (4-buren) op de rand van de ellips, binnen leeg, symmetrisch;
// - boog: begint in hoek 1, eindigt in hoek 2, aaneengesloten, ligt op de kwartcirkel;
// Kopiëren/plakken en Shift+K/Shift+L in het spel: tests/browser/bouwmodus.cjs.
import * as WT from '../js/worldtools.js';
const fails = [], ok = (c, m) => { if (!c) fails.push(m); }, R = {};
// ronde muur 15×15, 3 hoog
const lo = [0, 10, 0], hi = [14, 12, 14], ring = [...WT.roundWallCells(lo, hi)];
const S = new Set(ring.map((c) => c.join(',')));
R.ronde_muur = ring.length;
for (let y = 10; y <= 12; y++) {
  ok(!S.has(`7,${y},7`), 'ronde muur: midden niet leeg');
  // gesloten: vanuit het midden kom je via 4-buren niet buiten de muur
  const seen = new Set(['7,7']), q = [[7, 7]]; let leak = false;
  while (q.length) { const [x, z] = q.pop(); if (x < 0 || z < 0 || x > 14 || z > 14) { leak = true; break; } for (const [dx, dz] of [[1, 0], [-1, 0], [0, 1], [0, -1]]) { const k = (x + dx) + ',' + (z + dz); if (seen.has(k) || S.has(`${x + dx},${y},${z + dz}`)) continue; seen.add(k); q.push([x + dx, z + dz]); } }
  ok(!leak, 'ronde muur: ring niet gesloten op laag ' + y);
  ok(S.has(`0,${y},7`) && S.has(`14,${y},7`) && S.has(`7,${y},0`) && S.has(`7,${y},14`), 'ronde muur raakt de selectie niet aan vier kanten');
}
// boog van (0,10,0) naar (12,16,12)
const a = [0, 10, 0], b = [12, 16, 12], arc = WT.arcCells(a, b);
R.boog = arc.length;
ok(arc[0].join() === a.join() && arc[arc.length - 1].join() === b.join(), 'boog begint/eindigt niet in de hoeken');
for (let i = 1; i < arc.length; i++) { const d = Math.abs(arc[i][0] - arc[i - 1][0]) + Math.abs(arc[i][2] - arc[i - 1][2]); ok(d <= 1, 'boog niet aaneengesloten bij ' + i); }
for (const [x, , z] of arc) { const r = Math.hypot(x - 0, z - 12); ok(Math.abs(r - 12) < 1.2, 'boog wijkt af van de cirkel: ' + r.toFixed(2)); }
// kopiëren/draaien/plakken en de knoppen zelf: tests/browser/bouwmodus.cjs (echte browser)
console.log(JSON.stringify(R));
if (fails.length) { console.log('FOUT:\n- ' + [...new Set(fails)].slice(0, 10).join('\n- ')); process.exit(1); }
console.log('OK bouwmodus 19.0 (ronde muur, boog)');
