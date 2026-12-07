// TERRANOVA 18.2 — Munkbay megastad: hoeveel is bebouwd en waarom staat er ergens geen gebouw; architectuurvariatie;
// Grand Mall (6 lagen, units, bioscoop, dakterras); Grand Shopping Boulevard (terrassen, fonteinen); strandhotels met
// dakzwembad; bewoners (plekken en spits). Telt in de echte tegels (generateTile) waar dat kan.
// Steekproef om de 6 m in vierkanten rond het centrum en de benchmarkpositie (x 132100, z 26907, kijkrichting west).
import * as W from '../js/greenisland.js';
import { B } from '../js/blocks.js';
import { Society } from '../js/society.js';
let fail = 0; const bad = (m) => { fail++; console.log('FOUT:', m); };
const AREAS = [['centrum (r 1,3 km)', 130500, 27500, 1300], ['benchmarkzicht (2 km west van x 132100)', 131100, 26907, 1000], ['Munkbay 4 km', 130500, 27500, 4000]];
const out = {};
for (const [name, cx, cz, r] of AREAS) {
  const c = {}, why = {}, fam = new Map(); let n = 0;
  const step = r > 2000 ? 24 : 6;
  for (let z = cz - r; z <= cz + r; z += step) for (let x = cx - r; x <= cx + r; x += step) {
    const i = W._lotInfo(x, z); c[i.k] = (c[i.k] || 0) + 1; n++;
    if (i.why) why[i.why] = (why[i.why] || 0) + 1;
    if (i.k === 'gebouw') fam.set(i.fam, (fam.get(i.fam) || 0) + 1);
  }
  const land = n - (c.water || 0) - (c.buiten || 0), pct = (k) => +(100 * (c[k] || 0) / land).toFixed(1);
  out[name] = { gebouw: pct('gebouw'), erf: pct('erf'), straat: pct('straat'), park: pct('park'), tuin: pct('tuin'), 'geen-gebouw': pct('geen-gebouw'), landmark: pct('landmark'), redenen: why, families: fam.size };
}
const cen = out['centrum (r 1,3 km)'];
if (cen.gebouw < 50) bad(`centrum maar ${cen.gebouw} % bebouwd (doel ≥ 50 %)`);
if (cen.families < 12) bad(`centrum maar ${cen.families} gebouwfamilies (doel ≥ 12)`);
// tegels tellen
const T = 128, tiles = new Map(), tile = (tx, tz) => { const k = tx + ',' + tz; if (!tiles.has(k)) tiles.set(k, W.generateTile(tx, tz)); return tiles.get(k); };
const count = (x0, z0, x1, z1, set, yMin = 0) => { let n = 0; for (let tz = Math.floor(z0 / T); tz <= Math.floor(z1 / T); tz++) for (let tx = Math.floor(x0 / T); tx <= Math.floor(x1 / T); tx++) { const t = tile(tx, tz);
  for (let z = Math.max(z0, tz * T); z <= Math.min(z1, tz * T + T - 1); z++) for (let x = Math.max(x0, tx * T); x <= Math.min(x1, tx * T + T - 1); x++) { const b = ((z - tz * T) * T + (x - tx * T)) * t.H; for (let y = 0; y < t.H; y++) if (y + t.y0 >= yMin && set.has(t.vox[b + y])) n++; } } return n; };
const mall = W.BLD.find(b => b.name === 'Munkbay Grand Mall');
if (!mall) bad('geen Grand Mall'); else {
  out.mall = { verdiepingen: mall.floors, kassas: count(mall.x0, mall.z0, mall.x1, mall.z1, new Set([B.CASH_REGISTER])), bioscoopstoelen: count(mall.x0, mall.z0, mall.x1, mall.z1, new Set([B.CHAIR])), dakterras: count(mall.x0, mall.z0, mall.x1, mall.z1, new Set([B.PLANTER, B.BENCH]), 58 + mall.floors * 6 - 2) };
  if (mall.floors < 6 || out.mall.kassas < 300 || out.mall.bioscoopstoelen < 100 || out.mall.dakterras < 20) bad('Grand Mall: ' + JSON.stringify(out.mall));
}
const BV = W.BOULEVARD;
out.boulevard = { terrastafels: count(BV.x0, BV.z0 - 10, BV.x1, BV.z1 + 10, new Set([B.TABLE])), fonteinwater: count(BV.x0, BV.z0 - 10, BV.x1, BV.z1 + 10, new Set([B.WATER])), parasols: count(BV.x0, BV.z0 - 10, BV.x1, BV.z1 + 10, new Set([B.AWNING_RED, B.AWNING_BLUE])) };
if (out.boulevard.terrastafels < 100 || out.boulevard.fonteinwater < 20) bad('boulevard zonder terrassen of fonteinen: ' + JSON.stringify(out.boulevard));
out.zwembaden = {};
for (const b of W.BLD.filter(q => q.pool)) { const n = count(b.x0, b.z0, b.x1, b.z1, new Set([B.WATER])); out.zwembaden[b.name] = n; if (n < 30) bad(b.name + ': geen dakzwembad'); }
// bewoners
const P = W.greenPlaces(), soc = new Society(P, { n: 12000, seed: 1822 });
out.bewoners = { woningen: P.home.length, kantoren: P.kantoor.length, winkels: P.winkel.length, hotels: P.hotel.length, spits17u: +soc.busyFactor(17, 2).toFixed(2), nacht3u: +soc.busyFactor(3, 2).toFixed(2) };
if (P.home.length < 5000 || P.kantoor.length < 300 || out.bewoners.spits17u < out.bewoners.nacht3u * 5) bad('bewoners: ' + JSON.stringify(out.bewoners));
console.log(JSON.stringify(out, null, 1));
console.log(fail ? `Munkbay 18.2: ${fail} fout(en)` : 'Munkbay 18.2 (dichtheid, variatie, mall, boulevard, strand, bewoners): alles in orde');
process.exit(fail ? 1 : 0);
