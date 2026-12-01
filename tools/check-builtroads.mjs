// TERRANOVA 17.0 — zelfgebouwde wegen (js/builtroads.js) zonder browser, op een nagebootste tegel:
// - kruispunt van twee wegen (asfalt met onderbroken middenstreep): vier armen, elk twee rijstroken in tegengestelde
//   richting, rechts van de as; elke strook die naar het kruispunt rijdt, kan daar rechtdoor of afslaan
// - een helling (as stijgt één blok per 4 m): rijstroken volgen de hoogte
// - een middenstreep op gras: geen rijstroken, wel een melding met de plek
// - te korte strepen (< 6 m) en losse blokjes: niets
// - het verkeersnet (js/traffic.js Network) koppelt de stroken op het kruispunt
import { builtRoadPaths } from '../js/builtroads.js';
import { B } from '../js/blocks.js';
const fails = [], ok = (c, m) => { if (!c) fails.push(m); }, R = {};
const N = 128, G = 64, vox = new Map(), k = (x, y, z) => x + ',' + y + ',' + z;
const get = (x, y, z) => vox.get(k(x, y, z)) || (y <= G - 1 ? B.GRASS : 0), set = (x, y, z, b) => vox.set(k(x, y, z), b);
for (let x = 0; x < N; x++) for (let z = 0; z < N; z++) set(x, G - 1, z, B.GRASS);
// weg langs x op z = 40 (asfalt 37..43, streep onderbroken 2 aan / 1 uit), x 10..110; weg langs z op x = 60, z 5..100
for (let x = 10; x <= 110; x++) for (let z = 37; z <= 43; z++) set(x, G - 1, z, z === 40 && x % 3 !== 2 ? B.LINE_WHITE : B.ASPHALT);
for (let z = 5; z <= 100; z++) for (let x = 57; x <= 63; x++) if (get(x, G - 1, z) !== B.LINE_WHITE) set(x, G - 1, z, x === 60 && z % 3 !== 2 && Math.abs(z - 40) > 3 ? B.LINE_WHITE : B.ASPHALT);
// helling: langs x op z = 80, x 70..110, stijgt elke 4 m één blok
for (let x = 70; x <= 110; x++) { const y = G - 1 + Math.floor((x - 70) / 4); for (let z = 77; z <= 83; z++) { for (let yy = G - 1; yy < y; yy++) set(x, yy, z, B.CONCRETE); set(x, y, z, z === 80 ? B.LINE_WHITE : B.ASPHALT); } }
// streep op gras (fout) en een kort stukje
for (let z = 110; z <= 125; z++) set(20, G - 1, z, B.LINE_WHITE);
for (let x = 100; x <= 103; x++) set(x, G - 1, 120, B.LINE_WHITE);
const r = builtRoadPaths(get, N, G - 4, G + 30);
R.stukken = r.segments; R.rijstroken = r.paths.length; R.fouten = r.errors.map(e => `${Math.round(e.x)},${Math.round(e.z)}`);
ok(r.paths.length === 10, `rijstroken: ${r.paths.length} (verwacht 10: kruispunt met vier armen = 8, plus de helling = 2)`);
// richting en kant: oostwaarts op +z van de as (z 41,5), westwaarts op -z (38,5)
const east = r.paths.find(p => p.pts[2] === G - 1 && p.pts[1] > 40.5 && p.pts[3] > p.pts[0] && Math.abs(p.pts[1] - 42) < 0.01);
const west = r.paths.find(p => Math.abs(p.pts[1] - 39) < 0.01 && p.pts[3] < p.pts[0]);
ok(east && west, 'geen rijstroken aan beide kanten in de juiste richting op de weg langs x');
const slope = r.paths.filter(p => p.pts[1] > 78.5 && p.pts[1] < 82.5 && p.pts[0] > 68);
const ys = slope.flatMap(p => p.pts.filter((_, i) => i % 3 === 2));
R.helling = { stroken: slope.length, laag: Math.min(...ys), hoog: Math.max(...ys) };
ok(slope.length === 2 && R.helling.hoog - R.helling.laag >= 8, 'helling: stroken volgen de hoogte niet ' + JSON.stringify(R.helling));
ok(r.errors.length === 1 && Math.abs(r.errors[0].x - 20.5) < 1, 'streep op gras: geen of verkeerde melding ' + JSON.stringify(r.errors));
// verkeersnet: tegel met deze paden, kruispunt gekoppeld
const { Network } = await import('../js/traffic.js').catch(() => ({}));
if (Network) {
  const net = new Network(); net.build(new Map([[0, { key: 't0', ox: 0, oz: 0, paths: r.paths }]]), N);
  const roads = [...net.edges.values()].filter(e => e.net === 'road' && !e.conn);
  const linked = roads.filter(e => e.next[1].length > 0), keuzes = linked.map(e => e.next[1].length);
  R.net = { stroken: roads.length, verbindingen: [...net.edges.values()].filter(e => e.conn).length, naarKruispunt: linked.length, keuzes };
  ok(roads.length === 10 && linked.length === 4 && keuzes.every(n => n >= 2), 'verkeersnet: kruispunt niet gekoppeld (elke strook naar het kruispunt moet rechtdoor of afslaan kunnen) ' + JSON.stringify(R.net));
} else R.net = 'Network niet geëxporteerd';
// zelfgebouwd spoor (wereldbouwer: gereedschap 'spoor'): rechte stukken worden een spoor in het net; een blok boven het
// spoor (vrijprofiel) geeft een melding en geen spoor
{ const WT = await import('../js/worldtools.js'), { builtRailPaths } = await import('../js/builtroads.js');
  const v2 = new Map(), get2 = (x, y, z) => v2.has(k(x, y, z)) ? v2.get(k(x, y, z)) : (y <= G ? B.GRASS : 0);
  for (const [x, y, z, bl] of WT.railCells([10, G, 20], [110, G, 20], get2)) v2.set(k(x, y, z), bl);
  for (const [x, y, z, bl] of WT.railCells([40, G, 40], [40, G, 120], get2)) v2.set(k(x, y, z), bl);
  v2.set(k(40, G + 4, 80), B.STONE);
  const rr = builtRailPaths(get2, N, G - 4, G + 30);
  R.spoor = { stukken: rr.segments, sporen: rr.paths.length, fouten: rr.errors.map(e => e.why) };
  ok(rr.paths.length === 1 && rr.paths[0].type === 'train' && rr.paths[0].pts[0] <= 10 && rr.paths[0].pts.at(-3) >= 110, 'spoor langs x niet herkend ' + JSON.stringify(R.spoor));
  ok(rr.errors.length === 1 && /vrijprofiel/.test(rr.errors[0].why), 'vrijprofiel niet gecontroleerd ' + JSON.stringify(R.spoor)); }
console.log(JSON.stringify(R, null, 1));
if (fails.length) { console.log('FOUT:\n' + fails.join('\n')); process.exit(1); }
console.log('alles goed');
