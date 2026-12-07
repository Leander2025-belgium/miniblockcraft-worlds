// TERRANOVA 19.0 — savegamemigratie Greenisland v13 → v14 (js/app.js MIG), zonder browser.
// De MIG-tabel en de lus worden letterlijk uit app.js gehaald en op een opslag in het geheugen uitgevoerd:
// - een bewerkte tegel van v13 (in Munkbay én in de bergen) krijgt eenmalig een back-up '<sleutel>@v13';
// - de bewerkte tegel zelf blijft ongewijzigd (niets overschreven); tegels van v14 krijgen geen back-up;
// - een tweede start maakt geen nieuwe back-ups; de greenisland-meta-versie is 14.
import fs from 'node:fs';
import { META as GREEN_META } from '../js/greenisland-meta.js';
const src = fs.readFileSync(new URL('../js/app.js', import.meta.url), 'utf8');
const a = src.indexOf("if (map.id === 'greenisland') (async () => {"), b = src.indexOf('})().catch(() => {});', a);
let body = src.slice(src.indexOf('{', a + 30) + 1, b).replace(/const GCm = await import\([^)]*\), R = GCm.REGION;/, 'const R = { x0: 129000, x1: 131000, z0: 27000, z1: 29000 };');
const fails = [], ok = (c, m) => { if (!c) fails.push(m); };
const db = new Map(), flashes = [];
const store = { cacheGetPrefix: async (p) => [...db].filter(([k]) => k.startsWith(p)).map(([key, value]) => ({ key, value })), cacheHas: async (k) => db.has(k), cachePut: async (k, v) => { db.set(k, v); } };
const T = 128, row = (tx, tz, v) => db.set(`greenisland-edit-${tx}-${tz}`, { rle: [1, 2, 3], H: 200, y0: 0, crc: 7, v });
row(1015, 218, 13); // Munkbay boulevard
row(530, 222, 13);  // bergweg R41
row(1016, 218, 14); // al nieuw
row(10, 10, 11);    // heel oud
const before = JSON.stringify([...db]);
const run = new Function('store', 'T', 'flash', `return (async () => {${body}})();`);
await run(store, T, (m) => flashes.push(m));
ok(GREEN_META.version === 14, 'greenisland-meta niet op versie 14: ' + GREEN_META.version);
ok(db.has('greenisland-edit-1015-218@v13'), 'geen back-up @v13 voor Munkbay');
ok(db.has('greenisland-edit-530-222@v13'), 'geen back-up @v13 voor bergtegel');
ok(!db.has('greenisland-edit-1016-218@v13'), 'onnodige back-up van v14-tegel');
ok(db.has('greenisland-edit-10-10@v13'), 'v11-tegel niet meegenomen');
for (const k of ['1015-218', '530-222', '1016-218', '10-10']) ok(JSON.stringify(db.get('greenisland-edit-' + k)) === JSON.stringify(new Map(JSON.parse(before)).get('greenisland-edit-' + k)), 'bewerkte tegel gewijzigd: ' + k);
const n1 = db.size; await run(store, T, () => {}); ok(db.size === n1, 'tweede start maakte opnieuw back-ups');
console.log({ sleutels: [...db.keys()].filter((k) => k.includes('@')).sort(), meldingen: flashes });
if (fails.length) { console.log('FOUT:\n- ' + fails.join('\n- ')); process.exit(1); }
console.log('OK savegamemigratie Greenisland v13 → v14');
