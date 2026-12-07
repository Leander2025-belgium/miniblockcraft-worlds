// TERRANOVA 18.1 fase 4–7 — Munkbay: groter centrum, Mega Mall, hotels, promenade, palmen, jachthaven, toerisme.
// Telt in de echte tegels (generateTile, zoals in het spel): winkelinrichting in de mall en de galerijen, bedden in de
// hotels, promenadetegels met lantaarns en palmen langs de baai, steigers en boten in de jachthaven.
globalThis.localStorage = { getItem: () => null, setItem() {} };
const A = await import('../js/greenisland.js'), { B } = await import('../js/blocks.js'), TO = await import('../js/greenisland-tourism.js');
let fail = 0; const bad = (m) => { fail++; console.log('FOUT:', m); }, out = {};
const T = 128, tiles = new Map(), tile = (tx, tz) => { const k = tx + ',' + tz; if (!tiles.has(k)) tiles.set(k, A.generateTile(tx, tz)); return tiles.get(k); };
const count = (x0, z0, x1, z1, set) => { let n = 0; for (let tz = Math.floor(z0 / T); tz <= Math.floor(z1 / T); tz++) for (let tx = Math.floor(x0 / T); tx <= Math.floor(x1 / T); tx++) { const t = tile(tx, tz);
  for (let z = Math.max(z0, tz * T); z <= Math.min(z1, tz * T + T - 1); z++) for (let x = Math.max(x0, tx * T); x <= Math.min(x1, tx * T + T - 1); x++) { const b = ((z - tz * T) * T + (x - tx * T)) * t.H; for (let y = 0; y < t.H; y++) if (set.has(t.vox[b + y])) n++; } } return n; };
const SHELF = new Set([B.FOOD_SHELF, B.TECH_SHELF, B.TOY_SHELF, B.PERFUME_SHELF, B.SHOE_SHELF, B.BOOKSHELF, B.SHELF]);
const bld = (n) => A.BLD.find(b => b.name === n);
const mall = bld('Munkbay Grand Mall'); if (!mall) bad('geen Mega Mall'); else { out.mallSchappen = count(mall.x0, mall.z0, mall.x1, mall.z1, SHELF); out.mallKassas = count(mall.x0, mall.z0, mall.x1, mall.z1, new Set([B.CASH_REGISTER])); out.mallFoodcourt = count(mall.x0, mall.z0, mall.x1, mall.z1, new Set([B.MENU_BOARD]));
  if (out.mallSchappen < 2000 || out.mallKassas < 20 || out.mallFoodcourt < 10) bad('Mega Mall niet ingericht'); }
const hotels = A.BLD.filter(b => b.kind === 'hotel'); out.hotels = hotels.length; if (hotels.length < 5) bad('minder dan 5 hotels');
out.hotelBedden = {}; for (const h of hotels) { const n = count(h.x0, h.z0, h.x1, h.z1, new Set([B.BED])); out.hotelBedden[h.name] = n; if (n < 50) bad(`${h.name}: ${n} bedden (niet gebouwd of niet ingericht)`); }
for (const n of ['Galerij Centraal', 'Passage Stationsplein']) { const b = bld(n); const k = b ? count(b.x0, b.z0, b.x1, b.z1, SHELF) : 0; out[n] = k; if (k < 50) bad(n + ' niet ingericht'); }
// promenade en jachthaven
out.promenadeTegels = count(135900, 30700, 136400, 31800, new Set([B.LIMESTONE]));
out.palmen = count(135900, 29000, 136500, 33500, new Set([B.BIRCH_LOG])) ; out.lantaarnsPromenade = count(135900, 30700, 136400, 31800, new Set([B.LAMP]));
const M = A.MARINA; out.steigers = count(M.x0, M.z0, M.x1, M.z1, new Set([B.PLANKS])); out.boten = count(M.x0, M.z0, M.x1, M.z1, new Set([B.PAINT_WHITE, B.PAINT_BLUE]));
if (out.promenadeTegels < 200) bad('promenade te kort'); if (out.palmen < 60) bad('te weinig palmen'); if (out.lantaarnsPromenade < 10) bad('promenade zonder lantaarns');
if (out.steigers < 2000) bad('jachthaven zonder steigers'); if (out.boten < 200) bad('jachthaven zonder boten');
out.trekpleisters = TO.TOURIST_SPOTS.length; for (const s of TO.TOURIST_SPOTS) if (!TO.touristSpotNear(s.x, s.z)) bad('trekpleister ' + s.name);
console.log(JSON.stringify(out));
console.log(fail ? `Munkbay 18.1 (centrum, mall, hotels, baai): ${fail} fout(en)` : 'Munkbay 18.1 (centrum, mall, hotels, baai): alles in orde');
process.exit(fail ? 1 : 0);
