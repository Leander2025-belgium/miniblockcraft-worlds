// TERRANOVA 16.2 — controles zonder browser voor de open punten uit 16.1:
// - unieke, vaste winkelnamen in de hele stad (stationshal, boulevard, Galleria)
// - twee treinlijnen (Intercity, Sprinter) met een vast spoor per vertrek, alleen op de sporen van de lijn, afwisselend
// - vertrekbord van Grand Central toont per trein een spoor; de planner geeft het spoor van het vertrek
// - bewoners hebben de winkels met een naam als bestemming (en het reisdoel noemt de winkel)
// - de Galleria heeft een schil voor van ver (vier tegels, hele chunks)
import { boulevardShops, galleriaShops, galleriaInterior, GAL } from '../js/shopping.js';
import { HALL_SHOPS } from '../js/grandcentral.js';
import { SHOP_KINDS } from '../js/shops.js';
import { TRAIN_LINES, plannedTrack, trackDir, lineOfTrack } from '../js/raillines.js';
import { centraalBoard, departures, plan } from '../js/megaplan.js';
import * as M from '../js/megacity.js';
import { Society, megaPlaces } from '../js/society.js';
const fails = [], ok = (c, m) => { if (!c) fails.push(m); };
// winkelnamen
const all = [...HALL_SHOPS.west, ...HALL_SHOPS.east, ...boulevardShops(), ...galleriaShops()].filter(S => !SHOP_KINDS[S.kind].dienst);
const names = new Set(all.map(S => S.name));
ok(names.size === all.length, `winkelnamen niet uniek: ${all.length} winkels, ${names.size} namen`);
ok(all.filter(S => /^(.*\D) \d+$/.test(S.name) && S.name !== 'Grill 1000').length === 0, 'winkelnamen met een volgnummer');
// treinlijnen en sporen
ok(TRAIN_LINES.length >= 2, 'minder dan twee treinlijnen');
const seen = new Set();
for (const L of TRAIN_LINES) for (const dir of [0, 1]) {
  const g = L.tracks[dir], got = new Set();
  for (let k = 0; k < g.length * 2; k++) { const t = plannedTrack(L.id, dir, k); got.add(t); ok(g.includes(t), `${L.id} ${dir}: spoor ${t} hoort niet bij de lijn`); ok(trackDir(t) === dir, `${L.id}: spoor ${t} in de verkeerde richting`); ok(lineOfTrack(t) === L.id, `spoor ${t}: lijn`); if (k) ok(plannedTrack(L.id, dir, k) !== plannedTrack(L.id, dir, k - 1) || g.length === 1, `${L.id}: twee keer na elkaar hetzelfde spoor`); }
  ok(got.size === g.length, `${L.id} ${dir}: niet alle sporen gebruikt`); for (const t of g) { ok(!seen.has(t), `spoor ${t} bij twee lijnen`); seen.add(t); }
}
ok(seen.size === 22, `sporen met een lijn: ${seen.size}/22`);
const board = centraalBoard(8.2), boardRows = board.split('\n').filter(r => /Intercity|Sprinter/.test(r));
ok(boardRows.length >= 6 && boardRows.every(r => /spoor \d+$/.test(r)), 'vertrekbord: treinen zonder spoor\n' + board);
const dep = departures('Megatower Grand Central', 8.2, 6).filter(r => r.mode === 'trein');
ok(dep.length >= 2 && dep.every(r => Number.isInteger(r.perron)), 'vertrekken zonder spoornummer');
ok(new Set(dep.map(r => r.line)).size >= 2, 'maar één treinlijn op het bord');
const r = plan({ x: 5180, z: 6000, name: 'A' }, { x: 70 * 128 + 64, z: 6016, name: 'B' }, 8.2), tr = r.legs && r.legs.find(l => l.mode === 'trein');
ok(tr && Number.isInteger(tr.perron), 'planner: treinrit zonder spoor');
// bewoners en winkels
const P = megaPlaces(M), named = P.winkel.filter(w => w.soort);
ok(named.length >= 500, `winkelplekken met naam: ${named.length}`);
const S = new Society(P, { n: 12000 }), withShop = S.people.filter(p => p.shop && p.shop.soort);
ok(withShop.length >= 500, `bewoners met een winkel met naam: ${withShop.length}`);
let doel = null; for (const p of withShop) { const pl = S.plan(p, 6); const s = pl.find((q, i) => q.act === 'onderweg' && pl[i + 1] && pl[i + 1].act === 'winkelen'); if (s) { doel = S.purpose(pl, s); break; } }
ok(doel && /bij /.test(doel), 'reisdoel noemt de winkel niet: ' + doel);
// Galleria-schil
let tiles = 0; for (let tx = GAL.tx0; tx <= GAL.tx1; tx++) for (let tz = GAL.tz0; tz <= GAL.tz1; tz++) { const I = galleriaInterior(tx, tz); if (I) { tiles++; ok(I.x0 % 16 === 0 && I.x1 % 16 === 0 && I.z0 % 16 === 0 && I.z1 % 16 === 0, 'schil niet op chunks'); } }
ok(tiles === 4, `Galleria-schil op ${tiles}/4 tegels`);
console.log(`winkels ${all.length} (uniek ${names.size}); treinlijnen ${TRAIN_LINES.map(L => L.id).join(', ')}; bewoners met winkel ${withShop.length}; reisdoel: ${doel}`);
console.log(boardRows.slice(0, 4).join('\n'));
if (fails.length) { console.log('FOUT:\n' + fails.slice(0, 20).join('\n')); process.exit(1); }
console.log('alles goed');
